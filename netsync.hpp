#pragma once
namespace net {
struct Peer {string bbs,secret;};
inline string readSmall(const fs::path& file){
    if(fs::file_size(file)>65536)fail("Unexpected registration size");
    std::ifstream in(file,std::ios::binary);
    if(!in)fail("Cannot read registration");
    return string(std::istreambuf_iterator<char>(in),{});
}
struct Sync {
    Office& office;
    Config cfg;
    Store store;
    Peer peer;
    explicit Sync(Office& o):office(o),cfg(o.cfg.network),store(cfg.folder(o.cfg.data)){}
    string field(const string& doc,const string& path){
        return store.get("SELECT json_extract(?,?)",doc,"$."+path);
    }
    void delay(){store.set("after",to_string(std::time(nullptr)+3600));}
    void identify(bool importing,const fs::path& source){
        auto file=cfg.folder(office.cfg.data)/"BBSGOLF32.NET";
        bool exists=fs::exists(file);
        if(exists&&importing)fail("A registration is already installed.");
        string data;
        if(exists)data=registration(file);
        else if(importing){
            data=readSmall(source.empty()?office.cfg.data/"golf-import.json":source);
            if(data.starts_with("\xef\xbb\xbf"))data.erase(0,3);
        }
        else{
            if(!store.meta("registered").empty())fail("Missing BBSGOLF32.NET. Restore the saved registration.");
            auto body=store.get("SELECT json_object('game','bbs-golf','bbs',?)",cfg.bbs);
            auto result=request(cfg,"/v1/enroll/auto",body);
            if(result.code==409)fail("BBS name taken. Restore registration or import your existing BBS key.");
            if(result.code==429){delay();fail("Registration busy. Retry in one hour.");}
            if((result.code!=201&&result.code!=200)||(!field(result.data,"game").empty()&&field(result.data,"game")!="bbs-golf"))fail("Enrollment failed HTTP "+to_string(result.code));
            data=result.data;
            if(field(data,"bbs").empty())data=store.get("SELECT json_set(?, '$.bbs', ?)",data,cfg.bbs);
        }
        peer={field(data,"bbs"),field(data,"secret")};
        if(peer.bbs.empty()||peer.bbs.size()>20||peer.secret.size()<32||peer.secret.size()>512||
           peer.secret.find_first_of("\r\n")!=string::npos)fail("Invalid registration");
        if(exists){
            if(field(data,"hub")!=cfg.hub)fail("Restore the original hub address for this registration.");
            if(peer.bbs!=cfg.bbs)office.report("Network: rename unavailable. Using registered BBS name "+peer.bbs);
        }else{
            if(peer.bbs!=cfg.bbs)fail("BBSName must match the registration exactly.");
            if(importing){
                auto enable=store.get("SELECT json_object('game','bbs-golf','bbs',?,'timestamp',?)",peer.bbs,(long long)std::time(nullptr));
                auto reply=request(cfg,"/v1/games/enable",enable,peer.secret);
                if(reply.code!=200||field(reply.data,"ok")!="1")fail("Game enable failed HTTP "+to_string(reply.code));
            }
            auto saved=store.get("SELECT json_object('bbs',?,'secret',?,'hub',?)",peer.bbs,peer.secret,cfg.hub);
            saveRegistration(file,saved);
            office.report("Network: registered "+peer.bbs+" for bbs-golf");
        }
        store.set("registered",peer.bbs);
    }
    void push(){
        // A course upload must originate from an RC7 finish, never a historical scan.
        store.run("UPDATE events SET status='held' WHERE status='pending' AND mode<>'daily' "
                  "AND NOT EXISTS(SELECT 1 FROM finishes WHERE event=events.id)");
        for(int i=0;i<500;++i){
            string id,mode,day,player;int score=0;long long earned=0;
            {
                Statement q(store.db,"SELECT id,mode,day,player,score,earned FROM events e WHERE status='pending' "
                    "AND ((mode='daily' AND day<>'') OR (mode IN ('goldenpines','grandrapids','angelcity','osomunicipal') "
                    "AND day='' AND EXISTS(SELECT 1 FROM finishes WHERE event=e.id))) "
                    "ORDER BY (mode='daily') DESC,earned,rowid LIMIT 1");
                if(!q.row())break;
                id=q.text(0);mode=q.text(1);day=q.text(2);player=q.text(3);score=q.num(4);earned=std::stoll(q.text(5));
            }
            string rejection;
            auto stamp=uploadTime(day,earned,std::time(nullptr));
            if(!stamp)rejection="UTC day closed. Score was not sent.";
            else{
                auto body=store.get("SELECT json_object('game','bbs-golf','bbs',?,'player',?,'mode',?,'score',?,'timestamp',?,'event_id',?)",
                                    peer.bbs,player,mode,score,stamp,id);
                auto reply=request(cfg,"/v1/score",body,peer.secret);
                if(reply.code==429){delay();fail("Score rate limited. Retry in one hour.");}
                if(reply.code==400||reply.code==403||reply.code==422){
                    string why="Invalid score";
                    try{why=visible(field(reply.data,"error"),80);}catch(...){}
                    rejection="HTTP "+to_string(reply.code)+" "+why;
                }else if(reply.code!=200||field(reply.data,"ok")!="1")fail("Upload pending. Check hub or credentials. HTTP "+to_string(reply.code));
            }
            if(!rejection.empty())office.report("Network "+mode+" "+id+" Submission rejected: "+rejection);
            store.run("UPDATE events SET status=?,reason=? WHERE id=?",string(rejection.empty()?"confirmed":"rejected"),rejection,id);
        }
    }
    void retrieve(const string& mode,const string& day=""){
        struct Entry{string bbs,player;int score;};
        std::vector<Entry> rows;
        std::set<std::pair<string,string>> seen;
        string path="/v1/leaderboard?game=bbs-golf&mode="+mode+(day.empty()?"":"&day="+day);
        for(int offset=0;;offset+=100){
            if(offset>=100000)fail("Leaderboard too large.");
            auto reply=request(cfg,path+"&limit=100&offset="+to_string(offset));
            auto& data=reply.data;
            if(reply.code!=200||field(data,"game")!="bbs-golf"||field(data,"mode")!=mode||
               (!day.empty()&&field(data,"day")!=day)||store.get("SELECT json_type(?,'$.scores')",data)!="array")
                fail("Cannot refresh "+mode+" HTTP "+to_string(reply.code));
            Statement q(store.db,"SELECT json_extract(value,'$.bbs'),json_extract(value,'$.player'),json_extract(value,'$.score'),"
                "json_type(value,'$.score') FROM json_each(?,'$.scores')",data);
            int count=0,added=0;
            while(q.row()){
                auto b=q.text(0),p=q.text(1);int score=q.num(2);
                if(++count>100||b.empty()||b.size()>256||p.empty()||p.size()>128||q.text(3)!="integer"||
                    score<1||score>(day.empty()?180:10))fail("Invalid leaderboard data.");
                if(!seen.emplace(b,p).second)continue;
                rows.push_back({b,p,score});++added;
            }
            auto total=field(data,"total");
            if(!total.empty()){
                auto n=number(total,100000,"Leaderboard total");
                if(n==unsigned(offset+count)&&rows.size()==n)break;
                if(count<100||n<unsigned(offset+count))fail("Standings changed while paging. Retry sync.");
            }else if(count<100)break;
            if(!added)fail("Hub did not advance pages.");
        }
        std::stable_sort(rows.begin(),rows.end(),[](auto& a,auto& b){return a.score<b.score;});
        Transaction tx(store.db);
        store.run("DELETE FROM board WHERE mode=? AND day=?",mode,day);
        int pos=0,last=-1,rank=0;
        std::set<string> boards;
        for(const auto& e:rows){
            if(day.empty()&&!boards.insert(upper(e.bbs)).second)continue;
            if(last!=e.score){last=e.score;rank=pos+1;}
            store.run("INSERT INTO board VALUES(?,?,?,?,?,?,?)",mode,day,++pos,rank,e.bbs,e.player,e.score);
        }
        store.set("sync/"+mode+day,utc());
        tx.commit();
    }
    void go(bool importing,const fs::path& source){
        auto until=store.meta("after");
        if(!until.empty()&&std::stoll(until)>std::time(nullptr)&&!importing)fail("Rate limited until "+utc(std::stoll(until)));
        identify(importing,source);
        push();
        const auto now=std::time(nullptr);
        retrieve("daily",utc(now,true));retrieve("daily",utc(now-86400,true));
        for(auto& c:catalog)retrieve(modeFor(c.code));
        store.run("DELETE FROM daily WHERE day<?",utc(now-86400,true));
        store.run("DELETE FROM board WHERE mode='daily' AND day<?",utc(now-86400,true));
        store.run("DELETE FROM meta WHERE k LIKE 'sync/daily%' AND k<?","sync/daily"+utc(now-86400,true));
        store.set("last",utc());
        store.set("message",cfg.bbs==peer.bbs?"OK":"Using registered name "+peer.bbs);
    }
};
// This diagnostic uses only an anonymous GET. It can run before networking
// is enabled, without loading registration, creating files or touching a queue.
inline int checkHub(const Config& cfg){
    DbRef db;
    auto rc=sqlite3_open(":memory:",&db.sql);
    std::unique_ptr<sqlite3,decltype(&sqlite3_close)> guard(db.sql,sqlite3_close);
    if(rc!=SQLITE_OK)fail("Cannot initialize leaderboard check.");
    auto day=utc(std::time(nullptr),true);
    auto response=request(cfg,"/v1/leaderboard?game=bbs-golf&mode=daily&day="+day+"&limit=100&offset=0");
    if(response.code!=200)fail("Daily board HTTP "+to_string(response.code));
    Statement q(db,"SELECT json_extract(?1,'$.game'),json_extract(?1,'$.mode'),json_extract(?1,'$.day'),"
                   "json_type(?1,'$.scores'),json_type(?1,'$.total'),json_extract(?1,'$.total')",response.data);
    if(!q.row()||q.text(0)!="bbs-golf"||q.text(1)!="daily"||q.text(2)!=day||q.text(3)!="array"||
        q.text(4)!="integer"||q.num(5)<0)fail("Unexpected daily leaderboard response.");
    std::cout<<cfg.hub<<" | bbs-golf daily "<<day<<" UTC | HTTP 200 | "<<q.num(5)<<" entries\n"
             <<"Read only. No registration or scores sent.\n";
    return 0;
}
inline int sync(Office& office,bool worker=false,bool importing=false,const fs::path& source={}){
    if(!office.cfg.network.ready()||office.cfg.postgres){std::cout<<"Network unavailable. Check SQLite and [Network].\n";return 1;}
    Gate guard(office.cfg.data/"net-sync.loc");
    if(!guard.acquire(true)){
        if(worker){Store(office.cfg.network.folder(office.cfg.data)).set("again","1");if(!guard.acquire(true))return 0;}
        else{std::cout<<"Sync already active.\n";return 2;}
    }
    Sync client(office);
    try{
        do{
            client.store.set("again","0");
            client.go(importing,source);
            importing=false;
            guard.release();
        }while(client.store.meta("again")=="1"&&guard.acquire(true));
        std::cout<<"BBS Golf sync "<<client.store.meta("last")<<" | pending "<<client.store.count("pending")
                 <<" | rejected "<<client.store.count("rejected")<<"\n";
        return 0;
    }catch(const std::exception& e){
        office.report("Golf sync: "+string(e.what()));client.store.set("message",e.what());
        std::cerr<<e.what()<<"\n";return 1;
    }
}
inline void kick(const Office& office) noexcept{
#ifdef _WIN32
    try{
        auto exe=office.root/L"BBSGOLF32.exe";
        std::wstring cmd=L"\""+exe.wstring()+L"\" --net-worker";
        STARTUPINFOW start{};start.cb=sizeof(start);PROCESS_INFORMATION child{};
        if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,
                           office.root.c_str(),&start,&child)){office.report("Golf sync: use --sync to retry.");return;}
        CloseHandle(child.hThread);CloseHandle(child.hProcess);
    }catch(...){office.report("Golf sync: unable to start worker.");}
#else
    try{launchWorker(office);}catch(...){office.report("Golf sync: unable to start worker.");}
#endif
}
}
