#pragma once
// Included in namespace golf. A dedicated golf schema represents a single
// competition. Identity is scoped by BoardID, drop format and opaque user ID.
inline void Pg::create(const string& rules){
    query("BEGIN");
    try{
        query("SELECT pg_advisory_xact_lock(27003,0)");
        if(!exists()){
            if(one("SELECT count(*) FROM pg_class WHERE relnamespace='golf'::regnamespace")!="0")
                throw StorageError("Use an empty, dedicated golf schema.");
            query("CREATE TABLE golf.settings (id int PRIMARY KEY CHECK(id=1),version int NOT NULL,rules text NOT NULL,zone text NOT NULL,last_day date)");
            query("CREATE TABLE golf.players (id serial PRIMARY KEY,account text UNIQUE NOT NULL,name text NOT NULL,"
                  "use_real int DEFAULT -1,enhanced int DEFAULT 0,cash bigint NOT NULL DEFAULT 0 CHECK(cash>=0),"
                  "board_id text GENERATED ALWAYS AS (split_part(account,':',1)) STORED,"
                  "provider text GENERATED ALWAYS AS (split_part(split_part(account,'/',1),':',2)) STORED,"
                  "caller_id text GENERATED ALWAYS AS (substr(account,strpos(account,'/')+1)) STORED,"
                  "UNIQUE(board_id,provider,caller_id),CHECK(board_id<>'' AND provider<>'' AND caller_id<>''))");
            query("CREATE TABLE golf.rounds(id serial PRIMARY KEY,player int NOT NULL REFERENCES players(id),"
                  "course text NOT NULL,rev int DEFAULT 0,status text NOT NULL DEFAULT 'open',hole int,x double precision,"
                  "y double precision,lie text,wind int,mph int,rng text,card text,total int,relative int,updated text,"
                  "wager int NOT NULL DEFAULT 0 CHECK(wager>=0),earned int NOT NULL DEFAULT 0,fees int NOT NULL DEFAULT 0,"
                  "started text,route int NOT NULL DEFAULT 0 CHECK(route IN (0,1,2)))");
            query("CREATE UNIQUE INDEX one_round ON golf.rounds(player) WHERE status='open'");
            query("CREATE INDEX route_scores ON golf.rounds(course,route,status,total,updated)");
            query("CREATE TABLE golf.allowance(player int REFERENCES players(id),day text,starts int DEFAULT 0,seconds int DEFAULT 0,PRIMARY KEY(player,day))");
            query("CREATE TABLE golf.daily_extra(player int REFERENCES players(id),day text,rounds int,seconds int,PRIMARY KEY(player,day))");
            query("CREATE TABLE golf.ledger(player int REFERENCES players(id),stamp text,reason text,delta bigint,balance bigint)");
            query("CREATE TABLE golf.retired(id int PRIMARY KEY)");
            query("CREATE TABLE golf.profiles(player int PRIMARY KEY REFERENCES players(id),alias text,real text)");
            query("CREATE TABLE golf.snapshots(id bigserial PRIMARY KEY,stamp timestamptz DEFAULT now(),kind text NOT NULL,content jsonb NOT NULL,digest bytea NOT NULL)");
            query("INSERT INTO golf.settings VALUES(1,1,$1,current_setting('TimeZone'),NULL)",{rules});
        }
        verify(rules);
        query("COMMIT");
    }catch(...){rollback();throw;}
}
inline void Pg::verify(const string& rules){
    if(one("SELECT version=1 AND rules=$1 AND zone=current_setting('TimeZone') FROM golf.settings WHERE id=1",{rules})!="t")
        throw StorageError("PostgreSQL version, board clock or shared rules differ. Check settings.");
    if(one("SELECT has_table_privilege('golf.players','TRUNCATE') AND has_sequence_privilege('golf.players_id_seq','USAGE') AND has_sequence_privilege('golf.rounds_id_seq','USAGE') AND has_sequence_privilege('golf.snapshots_id_seq','USAGE')")!="t")
        throw StorageError("Check PostgreSQL sequence and restore privileges.");
    if(one("SELECT count(*) FROM pg_tables WHERE schemaname='golf' AND tablename IN "
           "('settings','players','rounds','allowance','daily_extra','ledger','retired','profiles','snapshots') "
           "AND has_table_privilege('golf.'||quote_ident(tablename),'SELECT') "
           "AND has_table_privilege('golf.'||quote_ident(tablename),'UPDATE') "
           "AND has_table_privilege('golf.'||quote_ident(tablename),'INSERT') "
           "AND has_table_privilege('golf.'||quote_ident(tablename),'DELETE')")!="9")
        throw StorageError("Check PostgreSQL schema and game role privileges.");
    query("SELECT board_id,caller_id,provider,route,rev,card FROM golf.players,golf.rounds LIMIT 0");
}
constexpr const char* pgTables[]={"players","rounds","allowance","daily_extra","ledger","retired","profiles"};
inline string snapshotSql(){
    string sql="jsonb_build_object('format',1";
    for(string table:pgTables)
        sql+=",'"+table+"',(SELECT coalesce(jsonb_agg(to_jsonb(t) ORDER BY to_jsonb(t)),'[]'::jsonb) FROM golf."+table+" t)";
    return sql+")";
}
inline string Pg::snapshot(const string& kind,int keep){
    // All callers are excluded. A single statement reads one database snapshot.
    auto id=one("WITH b AS (SELECT "+snapshotSql()+" AS payload) INSERT INTO snapshots(kind,content,digest) "
                "SELECT $1,payload,sha256(convert_to(payload::text,'UTF8')) FROM b RETURNING id",{kind});
    if(one("SELECT digest=sha256(convert_to(content::text,'UTF8')) AND content="+snapshotSql()+" FROM snapshots WHERE id=$1",{id})!="t")
        throw StorageError("Snapshot verification failed.");
    if(kind=="daily")query("DELETE FROM snapshots WHERE id IN (SELECT id FROM snapshots WHERE kind='daily' ORDER BY id DESC OFFSET $1)",{std::to_string(keep)});
    return id;
}
inline void Pg::restore(const string& id){
    query("BEGIN");
    try{
        if(one("SELECT digest=sha256(convert_to(content::text,'UTF8')) AND content->>'format'='1' FROM snapshots WHERE id=$1 FOR UPDATE",{id})!="t")
            throw StorageError("Damaged or unsupported backup. No changes saved.");
        query("TRUNCATE golf.ledger,golf.profiles,golf.allowance,golf.rounds,golf.daily_extra,golf.players,golf.retired");
        for(string t:pgTables){
            string cols=t=="players"?"id,account,name,use_real,enhanced,cash":"";
            query("INSERT INTO golf."+t+(cols.empty()?"":"("+cols+")")+" SELECT "+(cols.empty()?"*":cols)+
                  " FROM jsonb_populate_recordset(NULL::golf."+t+",(SELECT content->'"+t+"' FROM snapshots WHERE id=$1))",{id});
        }
        if(one("SELECT content="+snapshotSql()+" FROM snapshots WHERE id=$1",{id})!="t")
            throw StorageError("Restore did not verify. No changes saved.");
        query("COMMIT");
    }catch(...){rollback();throw;}
}
inline void Pg::maintain(bool daily,int keep){
    query("BEGIN");
    try{
        if(due()){
            if(daily)snapshot("daily",keep);
            query("UPDATE settings SET last_day=CURRENT_DATE WHERE id=1");
        }
        query("COMMIT");
    }catch(...){rollback();throw;}
}
inline string commonRules(const Settings& c){
    auto& r=c.rules;std::ostringstream s;
    s<<c.speed<<' '<<c.disabled<<' '<<c.keep<<' '<<c.automatic<<c.daily<<c.choice<<r.economy<<r.wagers<<r.multiple;
    for(int x:{r.minutes,r.rounds,r.initial,r.fee,r.daily,r.minimum,r.maximum,r.ace,r.albatross,r.eagle,r.birdie,
               r.finish,r.close,r.even,r.sub,r.perStroke})s<<' '<<x;
    return s.str();
}
inline void openBoard(Pg& pg,const Settings& cfg){
    auto common=commonRules(cfg);
    if(pg.exists())pg.verify(common);
    else pg.create(common);
}
