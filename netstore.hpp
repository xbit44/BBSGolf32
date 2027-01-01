#pragma once
// Separate installation state. No schema changes to local play or regular rounds.
namespace net {
inline string visible(const string& utf8,size_t width){
    auto s=od::from_utf8(utf8,od::encoding::cp437,od::encoding_errors::replace);
    for(char& c:s)if((unsigned char)c<32||c==127)c=' ';
    return s.substr(0,width);
}
struct Store {
    std::unique_ptr<sqlite3,decltype(&sqlite3_close)> handle{nullptr,sqlite3_close};
    DbRef db;
    template<class... A>void run(const char* sql,const A&... a){Statement(db,sql,a...).row();}
    template<class... A>string get(const char* sql,const A&... a){
        Statement q(db,sql,a...);return q.row()?q.text(0):"";
    }
    explicit Store(const fs::path& dir){
        fs::create_directories(dir);
        auto name=(dir/"golf-net.sqlite3").u8string();
        int rc=sqlite3_open_v2(reinterpret_cast<const char*>(name.c_str()),&db.sql,
            SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE,nullptr);
        handle.reset(db);
        if(rc!=SQLITE_OK)fail("Cannot open network data");
        sqlite3_busy_timeout(db,2000);
        sqlite3_db_config(db,SQLITE_DBCONFIG_TRUSTED_SCHEMA,0,nullptr);
        if(get("PRAGMA user_version")=="0"){
            Transaction tx(db);
            run("CREATE TABLE IF NOT EXISTS meta(k TEXT PRIMARY KEY,v TEXT NOT NULL)");
            run("CREATE TABLE IF NOT EXISTS finishes(game INTEGER PRIMARY KEY,event TEXT UNIQUE NOT NULL)");
            run("CREATE TABLE IF NOT EXISTS daily(account TEXT,day TEXT,course TEXT,hole INTEGER,x REAL,y REAL,lie TEXT,"
                "rng TEXT,swings INTEGER,penalties INTEGER,event TEXT,PRIMARY KEY(account,day))");
            run("CREATE TABLE IF NOT EXISTS events(id TEXT PRIMARY KEY,mode TEXT,day TEXT,player TEXT,score INTEGER,"
                "earned INTEGER,status TEXT DEFAULT 'pending',reason TEXT DEFAULT '')");
            run("CREATE INDEX IF NOT EXISTS uploads ON events(status,earned)");
            run("CREATE INDEX IF NOT EXISTS records ON events(mode,score)");
            run("CREATE TABLE IF NOT EXISTS board(mode TEXT,day TEXT,pos INTEGER,rank INTEGER,bbs TEXT,player TEXT,"
                "score INTEGER,PRIMARY KEY(mode,day,pos))");
            run("PRAGMA user_version=7");
            tx.commit();
        }
        if(get("PRAGMA user_version")!="7")fail("Unsupported Golf network file");
    }
    string meta(const string& key){return get("SELECT v FROM meta WHERE k=?",key);}
    void set(const string& key,const string& value){run("INSERT OR REPLACE INTO meta VALUES(?,?)",key,value);}
    string count(const string& status){return get("SELECT count(*) FROM events WHERE status=?",status);}
    string submit(const string& mode,const string& day,const string& alias,int strokes,long long now){
        string id=eventKey();
        run("INSERT INTO events(id,mode,day,player,score,earned) VALUES(?,?,?,?,?,?)",id,mode,day,alias,strokes,now);
        return id;
    }
    // RC7 is prospective. Only the final-stroke callback can enqueue a course
    // result. A sync, a registration or a BBS login cannot publish past rounds.
    bool finish(Records& records,const string& code,const string& alias,const string& bbs){
        if(!records.finishedRound||records.game<=0||alias.empty())return false;
        string mode=modeFor(code);
        if(mode.empty())return false;
        // Consult previous totals only to decide whether the new finish beats
        // every eligible record. Ties leave the original holder in place.
        int total=records.value("SELECT coalesce((SELECT r.total FROM rounds r WHERE r.id=? "
            "AND r.player=? AND r.course=? AND r.status='done' AND r.route=0 AND r.total BETWEEN 18 AND 180 "
            "AND NOT EXISTS(SELECT 1 FROM rounds p WHERE p.id<>r.id AND p.status='done' AND p.route=0 "
            "AND p.course=r.course AND p.total BETWEEN 18 AND r.total)),0)",
            records.game,records.player,code);
        if(!total)return false;
        Transaction tx(db);
        if(!get("SELECT 1 FROM events JOIN finishes ON id=event WHERE mode=? AND score<=? LIMIT 1",mode,total).empty()||
           !get("SELECT 1 FROM board WHERE mode=? AND bbs=? COLLATE NOCASE AND score<=? LIMIT 1",mode,bbs,total).empty()||
           !get("SELECT 1 FROM finishes WHERE game=?",records.game).empty())return false;
        auto id=submit(mode,"",alias,total,std::time(nullptr));
        run("INSERT INTO finishes(game,event) VALUES(?,?)",records.game,id);
        tx.commit();
        return true;
    }
    std::unique_ptr<Round> resume(const Courses& courses,const string& key,const Challenge& c){
        auto found=std::find_if(courses.begin(),courses.end(),[&](const Pines& p){return p.code==c.course;});
        if(found==courses.end())return {};
        auto r=std::make_unique<Round>(*found,100);
        r->active=true;r->index=c.index;r->startHole();r->shot.wind=c.wind;r->shot.rng.seed(c.seed);
        Statement q(db,"SELECT course,hole,x,y,lie,rng,swings,penalties,event FROM daily WHERE account=? AND day=?",key,c.day);
        if(q.row()){
            if(!q.text(8).empty())return {};
            requireRecord(q.text(0)==c.course&&q.num(1)==c.index&&q.text(4).size()==1);
            r->pos={q.real(2),q.real(3),q.text(4)[0]};
            requireRecord(std::abs(r->pos.x)<=600&&std::abs(r->pos.y)<=400);
            auto at=r->pos.fieldCell(r->hole());
            requireRecord(inside(at));
            auto lie=r->hole().field.at(at);
            requireRecord(lie!='w'&&(r->pos.lie==(lie==','?'.':lie)||(r->pos.lie=='t'&&at==r->hole().field.tee)));
            auto& s=r->scores[c.index];s.swings=q.num(6);s.penalties=q.num(7);
            std::istringstream input(q.text(5));input>>r->shot.rng;
            requireRecord(bool(input)&&!s.finished()&&s.swings>0&&s.penalties>=0);
            r->address();
        }
        return r;
    }
    // Commit the resolved lie and any earned submission BEFORE animating the shot.
    bool stroke(const Round& active,const string& key,const string& player,const string& day){
        Round next=active;
        next.shot.phase=Result;next.settle();
        const auto& score=next.score();
        const auto now=std::time(nullptr);
        if(day!=utc(now,true))return false;
        Transaction tx(db);
        string id=score.finished()?submit("daily",day,player,score.strokes(),now):"";
        std::ostringstream rng;rng<<next.shot.rng;
        run("INSERT INTO daily VALUES(?,?,?,?,?,?,?,?,?,?,?) ON CONFLICT(account,day) DO UPDATE SET "
            "x=excluded.x,y=excluded.y,lie=excluded.lie,rng=excluded.rng,swings=excluded.swings,"
            "penalties=excluded.penalties,event=excluded.event WHERE daily.event='' AND daily.swings=excluded.swings-1",
            key,day,next.course.code,next.index,next.pos.x,next.pos.y,string(1,next.pos.lie),rng.str(),score.swings,score.penalties,id);
        requireRecord(sqlite3_changes(db)==1);
        tx.commit();
        return score.finished();
    }
};
}
