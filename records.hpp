#pragma once
#include "sqlite/sqlite3.h"
#include <opendoors/text.hpp>
#include "round.hpp"
#include <memory>
#include <mutex>
#include <thread>
#include <sstream>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#endif

namespace golf {
namespace sound {
// Low two bits retain the legacy color preference. Extended options
// use a tag with a graphics bit, two enable bits and independent levels. Use the same atomic settings word on SQLite and PostgreSQL.
struct Flags {
    bool music=false,fx=false;
    int musicLevel=3,fxLevel=7;
    bool operator==(const Flags&)const=default;
    int pack(int color)const{
        // Keep RC1-3 color and volume words intact. HD uses a distinct
        // tagged preference; its low two bits encode TrueColor.
        if(color==4)return 0x311002|(int(music)<<2)|(int(fx)<<3)|(musicLevel<<4)|(fxLevel<<8);
        if(*this==Flags{})return color;
        return 0x310000|color|(int(music)<<2)|(int(fx)<<3)|(musicLevel<<4)|(fxLevel<<8);
    }
    static bool valid(int n){
        return ((n&~0xfff)==0x310000||(n&~0xffc)==0x311002)&&((n>>4)&15)>0&&((n>>4)&15)<=10&&
               ((n>>8)&15)>0&&((n>>8)&15)<=10;
    }
    static Flags unpack(int n){
        if(!valid(n))return {};
        return {bool(n&4),bool(n&8),(n>>4)&15,(n>>8)&15};
    }
    static int mode(int n){if(valid(n)&&(n&0x1000))return 4;return (n>=0&&n<4)||valid(n)?n&3:3;}
};
}
using namespace practice;
using std::string;
namespace fs=std::filesystem;
struct StorageError:std::runtime_error{using runtime_error::runtime_error;};
inline void requireRecord(bool ok){
    if(!ok)throw StorageError("Invalid or conflicting golf record. Ask your Sysop to check the database.");
}
// The game uses single-cell CP437 names. Never bind those bytes as
// SQLite TEXT. Stable BBS account identifiers are opaque UTF-8, not labels.
namespace golfer {
inline string cells(std::string_view text){
    try{return opendoors::from_utf8(text,opendoors::encoding::cp437);}
    catch(const opendoors::error&){
        throw StorageError("Use a CP437-compatible golfer name. Check your handle with the Sysop.");
    }
}
inline string checked(string s,bool allowTrim=false){
    if(std::any_of(s.begin(),s.end(),[](unsigned char c){return c<32||c==127;}))
        throw StorageError("Control characters are not allowed in golfer names.");
    while(!s.empty() && s.back()==' ')s.pop_back();
    if(allowTrim && s.size()>31){
        s.resize(31);
        while(!s.empty() && s.back()==' ')s.pop_back();
    }
    if(s.empty() || s.size()>31 || s.find_first_not_of(" \xff")==string::npos)
        throw StorageError("Use a nonblank golfer name of at most 31 CP437 characters.");
    return s;
}
inline string stored(const string& name){
    return opendoors::to_utf8(checked(name),opendoors::encoding::cp437);
}
inline string account(const string& key){
    if(key.starts_with("name/"))return "name/"+stored(key.substr(5));
    if(key.empty() || key.find('\0')!=string::npos)throw StorageError("Invalid caller ID.");
    try{return opendoors::to_utf8(key,opendoors::encoding::utf8);}
    catch(const opendoors::error&){throw StorageError("Invalid UTF-8 caller ID.");}
}
}
}
#include "postgres.hpp"
namespace golf {
struct Statement {
    PgRows rows;
    bool remote=false;
    sqlite3_stmt* stmt=nullptr;
    Statement(const Statement&)=delete;
    void check(int rc){
        if(rc!=SQLITE_OK)throw StorageError(sqlite3_errstr(rc));
    }
    void bind(int i,int v){check(sqlite3_bind_int(stmt,i,v));}
    void bind(int i,long long v){check(sqlite3_bind_int64(stmt,i,v));}
    void bind(int i,double v){check(sqlite3_bind_double(stmt,i,v));}
    void bind(int i,const string& v){check(sqlite3_bind_text(stmt,i,v.data(),int(v.size()),SQLITE_TRANSIENT));}
    template<class... Args> Statement(DbRef db,const char* sql,const Args&... args){
        if(db.pg){
            rows=db.pg->query(postgresSql(sql),{parameter(args)...});
            remote=true;
            return;
        }
        check(sqlite3_prepare_v2(db,sql,-1,&stmt,nullptr));
        try{
            if constexpr(sizeof...(args)){int i=1;(bind(i++,args),...);}
        }catch(...){sqlite3_finalize(stmt);throw;}
    }
    ~Statement(){sqlite3_finalize(stmt);}
    bool row(){
        if(remote)return rows.next();
        int rc=sqlite3_step(stmt);
        if(rc==SQLITE_ROW)return true;
        if(rc!=SQLITE_DONE)check(rc);
        return false;
    }
    int num(int i=0){if(!remote)return sqlite3_column_int(stmt,i);
        auto v=rows.get(i);return v=="t"?1:v=="f"||v.empty()?0:std::stoi(v);}
    double real(int i){return remote?std::stod(rows.get(i)):sqlite3_column_double(stmt,i);}
    string bytes(int i){
        if(remote)return rows.get(i);
        auto p=static_cast<const char*>(sqlite3_column_blob(stmt,i));
        requireRecord(p!=nullptr);
        return string(p,sqlite3_column_bytes(stmt,i));
    }
    string text(int i){
        if(remote)return rows.get(i);
        auto p=sqlite3_column_text(stmt,i);
        return p?reinterpret_cast<const char*>(p):"";
    }
};
struct Transaction {
    DbRef db;
    bool done=false;
    explicit Transaction(DbRef d):db(d){Statement(db,db.pg?"BEGIN":"BEGIN IMMEDIATE").row();}
    ~Transaction(){if(!done){if(db.pg)db.pg->rollback();else sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr);}}
    void commit(){Statement(db,"COMMIT").row();done=true;}
};
struct PlayerLock {
#ifdef _WIN32
    HANDLE file=INVALID_HANDLE_VALUE;
    void acquire(const fs::path& path){
        file=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file==INVALID_HANDLE_VALUE){
            if(GetLastError()==ERROR_SHARING_VIOLATION)throw StorageError("This golfer is already playing on another node.");
            throw StorageError("Cannot lock this golfer. Check the data directory.");
        }
        SetHandleInformation(file,HANDLE_FLAG_INHERIT,0);
    }
    ~PlayerLock(){if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);}
#else
    int file=-1;
    void acquire(const fs::path& path){
        file=::open(path.c_str(),O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW,0600);
        if(file>=0 && flock(file,LOCK_EX|LOCK_NB)==0)return;
        if(file>=0 && errno==EWOULDBLOCK)throw StorageError("This golfer is already playing on another node.");
        throw StorageError("Cannot lock this golfer. Check the data directory.");
    }
    ~PlayerLock(){if(file>=0)::close(file);}
#endif
};
inline string cardText(const Round& r){
    std::ostringstream out;
    for(auto& h:r.scores)out<<h.swings<<' '<<h.penalties<<' '<<h.holed<<' ';
    return out.str();
}
struct Rules {
    int rounds=0,minutes=0;
    bool multiple=false,exemptLocal=true;
    bool economy=true,wagers=false;
    int initial=5000,fee=1000,daily=100,minimum=100,maximum=1000;
    int ace=50000,albatross=5000,eagle=1000,birdie=50;
    int finish=2000,close=5000,even=10000,sub=40000,perStroke=10000;
    int holePay(int strokes,int par)const{
        int diff=strokes-par;
        return (strokes==1?ace:0)+(diff==-3?albatross:diff==-2?eagle:diff==-1?birdie:0);
    }
    int finishPay(int score)const{
        return finish+(score<0?sub-score*perStroke:score==0?even:score<=3?close:0);
    }
};
inline void addRoutes(sqlite3* db){
    Statement(db,"ALTER TABLE rounds ADD COLUMN route INTEGER NOT NULL DEFAULT 0 CHECK(route IN (0,1,2))").row();
    Statement(db,"CREATE INDEX route_scores ON rounds(course,route,status,total,updated)").row();
    Statement(db,"PRAGMA user_version=4").row();
}
inline RoundLength savedRoute(int n){
    requireRecord(n>=0&&n<=2);return RoundLength(n);
}
inline void supportTables(sqlite3* db){
    Statement(db,"CREATE TABLE IF NOT EXISTS daily_extra(player INTEGER,day TEXT,rounds INTEGER,seconds INTEGER,PRIMARY KEY(player,day))").row();
    Statement(db,"CREATE TABLE IF NOT EXISTS ledger(player INTEGER,stamp TEXT,reason TEXT,delta INTEGER,balance INTEGER)").row();
    Statement(db,"CREATE TABLE IF NOT EXISTS retired(id INTEGER PRIMARY KEY)").row();
    Statement(db,"CREATE TABLE IF NOT EXISTS profiles(player INTEGER PRIMARY KEY,alias TEXT,real TEXT)").row();
}
// One connection per door process. Hold the local file lock only during
// record operations, never while waiting on a player. WSL1 may allow
// overlapping SQLite journal writes despite BEGIN IMMEDIATE. Keep SQLite
// transactions and FULL sync, and serialize the door's own access too.
// Borrowed handles are already exclusive under the Sysop gate.
class RecordAccess {
#ifndef _WIN32
    int fd=-1,depth=0;
public:
    RecordAccess()=default;
    RecordAccess(const RecordAccess&)=delete;
    ~RecordAccess(){if(fd>=0)::close(fd);}
    void open(const fs::path& dir){
        fd=::open((dir/"records.loc").c_str(),O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW,0600);
        if(fd<0)throw StorageError("Cannot open records.loc.");
    }
    void lock(){
        if(fd<0)return;
        if(!depth){
            auto end=std::chrono::steady_clock::now()+std::chrono::seconds(4);
            while(flock(fd,LOCK_EX|LOCK_NB)){
                if(errno!=EWOULDBLOCK||std::chrono::steady_clock::now()>=end)
                    throw StorageError("Golfer records unavailable. Please try again.");
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
        }
        ++depth;
    }
    void unlock() noexcept {if(fd>=0&&!--depth)flock(fd,LOCK_UN);}
#else
public:
    void open(const fs::path&){}
    void lock(){}
    void unlock(){}
#endif
};
struct Records {
    RecordAccess access;
    Records(DbRef borrowed,int golferId):db(borrowed),player(golferId){}
    Rules rules;
    int stake=0;
    long long cash(){
        std::lock_guard guard(access);
        Statement q(db,"SELECT cash FROM players WHERE id=?",player);
        requireRecord(q.row());return db.pg?std::stoll(q.text(0)):sqlite3_column_int64(q.stmt,0);
    }
    void configure(){
        run("ALTER TABLE players ADD COLUMN cash INTEGER NOT NULL DEFAULT 0 CHECK(cash>=0)");
        run("UPDATE players SET cash=?",rules.initial);
        run("ALTER TABLE rounds ADD COLUMN wager INTEGER NOT NULL DEFAULT 0 CHECK(wager>=0)");
        run("ALTER TABLE rounds ADD COLUMN earned INTEGER NOT NULL DEFAULT 0");
        run("ALTER TABLE rounds ADD COLUMN fees INTEGER NOT NULL DEFAULT 0");
        run("ALTER TABLE rounds ADD COLUMN started TEXT");
        run("CREATE TABLE allowance(player INTEGER REFERENCES players(id),day TEXT,starts INTEGER DEFAULT 0,"
            "seconds INTEGER DEFAULT 0,PRIMARY KEY(player,day))");
        run("CREATE INDEX scores ON rounds(course,status,total,updated)");
    }
    void backup(const fs::path& dir,int version){
        // BEGIN IMMEDIATE already excludes other writers. Read a snapshot
        // through a separate connection before any schema change.
        auto path=(dir/"golf.sqlite3").u8string();
        sqlite3* source=nullptr;
        auto rc=sqlite3_open_v2(reinterpret_cast<const char*>(path.c_str()),&source,SQLITE_OPEN_READONLY,nullptr);
        std::unique_ptr<sqlite3,decltype(&sqlite3_close)> owner(source,sqlite3_close);
        requireRecord(rc==SQLITE_OK);
        auto target=(dir/("golf-v"+std::to_string(version)+"-"+std::to_string(std::chrono::system_clock::now().time_since_epoch().count())+".bak")).u8string();
        Statement copy(source,"VACUUM INTO ?",reinterpret_cast<const char*>(target.c_str()));
        copy.row();
    }

    void upgradeNames(){
        // Versions 1 and 2 wrote raw CP437 even when the byte sequence also
        // happened to be valid UTF-8. Never guess the encoding from the bytes.
        // Stage keys separately so a converted key can equal a still-old key.
        run("CREATE TEMP TABLE converted(id INTEGER PRIMARY KEY,account TEXT UNIQUE,name TEXT)");
        {
            Statement q(db,"SELECT id,CAST(account AS BLOB),CAST(name AS BLOB) FROM players");
            while(q.row()){
                run("INSERT INTO converted VALUES(?,?,?)",q.num(),
                    golfer::account(q.bytes(1)),golfer::stored(q.bytes(2)));
            }
        }
        run("UPDATE players SET account=char(1)||id WHERE CAST(substr(CAST(account AS BLOB),1,5) AS TEXT)='name/'");
        run("UPDATE players SET (account,name)=(SELECT account,name FROM converted WHERE id=players.id)");
        run("DROP TABLE temp.converted");
    }
    std::unique_ptr<sqlite3,decltype(&sqlite3_close)> file{nullptr,sqlite3_close};
    DbRef db;
    PlayerLock lock;
    int player=0,game=0,revision=0;
    int colorMode=3;
    sound::Flags sounds{};
    bool ask=false,started=false,finishedRound=false;
    string name;
    template<class... Args> void run(const char* sql,const Args&... args){
        std::lock_guard guard(access);
        Statement q(db,sql,args...);q.row();
    }
    template<class... Args> int value(const char* sql,const Args&... args){
        std::lock_guard guard(access);
        Statement q(db,sql,args...);requireRecord(q.row());return q.num();
    }
    void changed(){db.changed();}
    Records(const fs::path& dir,const string& key,const string& alias,const string& real,bool choice,Rules settings={},Pg* pg=nullptr,bool hasAlias=true):rules(settings){
#ifdef _WIN32
        if(dir.native().starts_with(L"\\\\")||GetDriveTypeW(dir.root_path().c_str())==DRIVE_REMOTE)
            throw StorageError("Use local disk storage for SQLite.");
#endif
        const auto account=golfer::account(key);
        const auto display=golfer::stored(alias);
        if(!real.empty())golfer::checked(real);
        if(pg){
            db.pg=pg;
            Transaction tx(db);
            run("INSERT INTO players(account,name,cash,enhanced) VALUES(?,?,?,3) ON CONFLICT(account) DO NOTHING",account,display,rules.initial);
            player=value("SELECT id FROM players WHERE account=?",account);
            pg->playerLock(player);
            profile(hasAlias?display:string{},real,alias,choice);
            tx.commit();
            return;
        }
        fs::create_directories(dir);
        access.open(dir);
        std::lock_guard guard(access);
        auto path=(dir/"golf.sqlite3").u8string();
        int rc=sqlite3_open_v2(reinterpret_cast<const char*>(path.c_str()),&db.sql,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE,nullptr);
        file.reset(db);
        if(rc!=SQLITE_OK)throw StorageError("Cannot open golf.sqlite3. Check data directory permissions.");
        sqlite3_busy_timeout(db,4000);
        run("PRAGMA foreign_keys=ON");
        run("PRAGMA synchronous=FULL");
        Transaction tx(db);
        int v=value("PRAGMA user_version");
        if(v==0){
            requireRecord(value("SELECT count(*) FROM sqlite_master")==0);
            run("CREATE TABLE players(id INTEGER PRIMARY KEY,account TEXT UNIQUE NOT NULL,name TEXT NOT NULL,"
                "use_real INTEGER DEFAULT -1,enhanced INTEGER DEFAULT 0)");
            run("CREATE TABLE rounds(id INTEGER PRIMARY KEY,player INTEGER NOT NULL REFERENCES players(id),"
                "course TEXT NOT NULL,rev INTEGER DEFAULT 0,status TEXT NOT NULL DEFAULT 'open',"
                "hole INTEGER,x REAL,y REAL,lie TEXT,wind INTEGER,mph INTEGER,rng TEXT,card TEXT,"
                "total INTEGER,relative INTEGER,updated TEXT)");
            run("CREATE UNIQUE INDEX one_round ON rounds(player) WHERE status='open'");
            configure();
        }else if(v==1||v==2){
            backup(dir,v);
            if(v==1)configure();
            upgradeNames();
        }else if(v==3)backup(dir,v);
        else if(v!=4)throw StorageError("Unsupported golf database version. Preserve this file.");
        if(v!=4)addRoutes(db);
        supportTables(db);
        run("INSERT INTO players(id,account,name,cash,enhanced) SELECT max(coalesce((SELECT max(id) FROM players),0),"
            "coalesce((SELECT max(id) FROM retired),0))+1,?,?,?,3 WHERE NOT EXISTS(SELECT 1 FROM players WHERE account=?)",
            account,display,rules.initial,account);
        player=value("SELECT id FROM players WHERE account=?",account);
        lock.acquire(dir/(std::to_string(player)+".lock"));
        profile(hasAlias?display:string{},real,alias,choice);
        tx.commit();
    }
    void profile(const string& display,const string& real,const string& alias,bool choice){
        run("INSERT INTO profiles VALUES(?,?,?) ON CONFLICT(player) DO UPDATE SET alias=excluded.alias,real=excluded.real",
            player,display,real.empty()?string{}:golfer::stored(real));
        int selected=value("SELECT use_real FROM players WHERE id=?",player);
        ask=selected==-1&&choice&&!real.empty()&&real!=alias;
        colorMode=value("SELECT enhanced FROM players WHERE id=?",player);
        sounds=sound::Flags::unpack(colorMode);
        colorMode=sound::Flags::mode(colorMode);
        name=selected==1&&!real.empty()?real:alias;
        run("UPDATE players SET name=?,use_real=? WHERE id=?",golfer::stored(name),ask?-1:int(selected==1),player);
    }
    void selectName(bool useReal,const string& real){
        if(useReal)name=real;
        run("UPDATE players SET name=?,use_real=? WHERE id=?",golfer::stored(name),int(useReal),player);
        ask=false;
    }
    void options(int mode,sound::Flags flags){
        if(mode!=colorMode||flags!=sounds)
            run("UPDATE players SET enhanced=? WHERE id=?",flags.pack(mode),player);
        colorMode=mode;sounds=flags;
    }
    void color(int mode){options(mode,sounds);}
    string currentCourse(){
        std::lock_guard guard(access);
        Statement q(db,"SELECT course FROM rounds WHERE player=? AND status='open'",player);
        return q.row()?q.text(0):"";
    }
    struct History {
        int rounds=0,best=0,aces=0,strokes=0;
    };
    History stats(const string& code,RoundLength route=RoundLength::All){
        std::lock_guard guard(access);
        Statement q(db,"SELECT total,card FROM rounds WHERE player=? AND course=? AND route=? AND status IN ('done','excluded')",player,code,int(route));
        History result;
        while(q.row()){
            int total=q.num();
            if(!result.rounds||total<result.best)result.best=total;
            ++result.rounds;result.strokes+=total;
            std::istringstream in(q.text(1));
            for(int i=0;i<18;i++){
                Score h;
                requireRecord(bool(in>>h.swings>>h.penalties>>h.holed));
                if(h.holed&&h.strokes()==1)++result.aces;
            }
        }
        return result;
    }
    void load(Round& r){
        std::lock_guard guard(access);
        Statement q(db,"SELECT id,rev,hole,x,y,lie,wind,mph,rng,card,course,route FROM rounds WHERE player=? AND status='open'",player);
        if(!q.row())return;
        game=q.num();revision=q.num(1);started=value("SELECT started IS NOT NULL OR rev>0 FROM rounds WHERE id=?",game)!=0;stake=value("SELECT wager FROM rounds WHERE id=?",game);
        r.route=savedRoute(q.num(11));r.index=q.num(2);
        requireRecord(r.includes(r.index)&&q.text(10)==r.course.code&&q.text(5).size()==1);
        r.pos={q.real(3),q.real(4),q.text(5)[0]};
        requireRecord(std::abs(r.pos.x)<=600&&std::abs(r.pos.y)<=400&&q.num(6)>=0&&q.num(6)<8&&q.num(7)>=0&&q.num(7)<=18);
        auto pt=r.pos.fieldCell(r.hole());
        char tile=r.hole().field.at(pt);
        requireRecord(inside(pt)&&tile!='w'&&(r.pos.lie==(tile==','?'.':tile)||(r.pos.lie=='t'&&pt==r.hole().field.tee)));
        r.shot.wind={Direction(q.num(6)),q.num(7)};
        std::istringstream seed(q.text(8)),card(q.text(9));
        requireRecord(bool(seed>>r.shot.rng));
        int swings=0;
        for(int i=0;i<18;i++){
            auto& h=r.scores[i];
            requireRecord(bool(card>>h.swings>>h.penalties>>h.holed)&&h.swings>=0&&h.swings<=10&&
                h.penalties>=0&&h.penalties<=h.swings&&(!h.holed||h.swings>0)&&h.finished()==(r.includes(i)&&i<r.index)&&((r.includes(i)&&i<=r.index)||!h.swings));
            swings+=h.swings;
        }
        requireRecord(swings==revision);
        r.active=true;r.address();
    }
    bool limit(bool newStart){
        std::lock_guard guard(access);
        if(!rules.minutes&&(!newStart||!rules.rounds))return false;
        Statement q(db,"SELECT a.starts-coalesce(e.rounds,0),a.seconds-coalesce(e.seconds,0) FROM allowance a LEFT JOIN daily_extra e USING(player,day) WHERE player=? AND day=date('now','localtime')",player);
        if(!q.row())return false;
        return (newStart&&rules.rounds&&q.num()>=rules.rounds)||(rules.minutes&&q.num(1)>=rules.minutes*60);
    }
    void chargeTime(int elapsed){
        if(elapsed>0&&rules.minutes)
            run("INSERT INTO allowance(player,day,seconds) VALUES(?,date('now','localtime'),?) "
                "ON CONFLICT(player,day) DO UPDATE SET seconds=allowance.seconds+excluded.seconds",player,elapsed);
    }
    struct Leader {int id;string name,amount,date;};
    std::vector<Leader> top(const string& code,RoundLength route=RoundLength::All){
        std::lock_guard guard(access);
        std::vector<Leader> list;
        auto collect=[&](Statement& q){
            while(q.row())list.push_back({q.num(),golfer::checked(golfer::cells(q.bytes(1))),q.text(2),q.text(3)});
        };
        if(code.empty()){
            Statement q(db,"SELECT p.id,p.name,'$'||p.cash,max(date(r.updated)) FROM players p "
                "JOIN rounds r ON r.player=p.id WHERE r.status='done' GROUP BY p.id "
                "ORDER BY p.cash DESC,p.id LIMIT 10");
            collect(q);
        }else{
            Statement q(db,"WITH scores AS (SELECT *,row_number() OVER (PARTITION BY player ORDER BY total,updated,id) AS n "
                "FROM rounds WHERE course=? AND route=? AND status='done') "
                "SELECT p.id,p.name,s.total,date(s.updated) FROM scores s JOIN players p ON p.id=s.player "
                "WHERE n=1 OR ?=1 ORDER BY total,updated,s.id LIMIT 10",code,int(route),int(rules.multiple));
            collect(q);
        }
        return list;
    }
    int due(RoundLength route=RoundLength::All){
        if(!rules.economy)return 0;
        int prior=value("SELECT coalesce(sum(starts),0) FROM allowance WHERE player=? AND day=date('now','localtime')",player);
        return amountFor(route,rules.fee)+(prior?0:rules.daily);
    }
    void pay(const Round& r,int prize){
        int fees=0;
        if(!started){
            fees=due(r.route);
            if(rules.economy&&cash()-stake<=fees)fees=0; // sponsored entry when broke
            requireRecord(cash()>=fees+stake);
            run("INSERT INTO allowance(player,day,starts) VALUES(?,date('now','localtime'),1) "
                "ON CONFLICT(player,day) DO UPDATE SET starts=allowance.starts+1",player);
            run("UPDATE rounds SET started=date('now','localtime'),fees=? WHERE id=?",fees,game);
        }
        if(r.complete){
            if(rules.economy)prize+=amountFor(r.route,rules.finishPay(r.relative()));
            if(r.relative()<=0)prize+=2*stake;
        }
        auto post=[&](int amount,const string& why){
            if(!amount)return;
            run("UPDATE players SET cash=cash+? WHERE id=?",amount,player);
            run("INSERT INTO ledger VALUES(?,datetime('now'),?,?,?)",player,why,amount,cash());
        };
        post(-fees,"Entry");
        if(!started)post(-stake,"Wager");
        post(prize,"Prize");
        run("UPDATE rounds SET earned=earned+? WHERE id=?",prize,game);
    }
    void persist(const Round& r,bool start,int prize=0){
        std::lock_guard guard(access);
        Transaction tx(db);
        if(start){
            requireRecord(!stake||(rules.economy&&rules.wagers&&stake>=rules.minimum&&stake<=rules.maximum&&cash()>=stake+due(r.route)));
            if(db.pg)game=value("INSERT INTO rounds(player,course,wager,route) VALUES(?,?,?,?) RETURNING id",player,r.course.code,stake,int(r.route));
            else{
                run("INSERT INTO rounds(player,course,wager,route) VALUES(?,?,?,?)",player,r.course.code,stake,int(r.route));
                game=int(sqlite3_last_insert_rowid(db));
            }
            revision=0;
        }
        std::ostringstream seed;seed<<r.shot.rng;
        int total=0;
        for(auto& h:r.scores)total+=h.strokes();
        run("UPDATE rounds SET rev=?,status=?,hole=?,x=?,y=?,lie=?,wind=?,mph=?,rng=?,card=?,total=?,relative=?,"
            "updated=datetime('now','localtime') WHERE id=? AND player=? AND rev=? AND route=? AND status='open'",
            revision+int(!start),r.complete?"done":"open",r.index,r.pos.x,r.pos.y,string(1,r.pos.lie),
            int(r.shot.wind.from),r.shot.wind.mph,seed.str(),cardText(r),total,r.relative(),game,player,revision,int(r.route));
        changed();
        if(!start)pay(r,prize);
        tx.commit();
        finishedRound=r.complete;
        started=!start;
        if(!start)++revision;
    }
    void launch(const Round& r){
        // Resolve once before displaying the flight. The visible round can
        // still show its original result screen until Enter is pressed.
        Round next=r;
        next.shot.phase=Result;
        next.settle();
        int prize=rules.economy&&next.score().holed?rules.holePay(next.score().strokes(),next.hole().par):0;
        next.advance();
        persist(next,false,amountFor(next.route,prize));
    }
    void abandon(){
        run("UPDATE rounds SET status='abandoned' WHERE id=? AND player=? AND rev=? AND status='open'",game,player,revision);
        changed();
    }
};
}
