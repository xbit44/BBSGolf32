#pragma once
// Included inside namespace golf after the game and configuration types.
using std::to_string;
string timestamp(){
    std::time_t now=std::time(nullptr);
#ifdef _WIN32
    std::tm local{};localtime_s(&local,&now);
#else
    std::tm local{};localtime_r(&now,&local);
#endif
    char t[32]{};std::strftime(t,sizeof(t),"%Y-%m-%d_%H%M%S",&local);
    return t;
}
string today(){return timestamp().substr(0,10);}
string uniqueName(){
#ifdef _WIN32
    return timestamp()+"-"+to_string(GetTickCount64())+"-"+to_string(GetCurrentProcessId());
#else
    return timestamp()+"-"+to_string(Clock::now().time_since_epoch().count())+"-"+to_string(getpid());
#endif
}
string lineOf(const fs::path& f){
    string s;std::ifstream in(f);std::getline(in,s);if(s.ends_with('\r'))s.pop_back();return s;
}
#ifndef _WIN32
bool publish(const fs::path& src,const fs::path& dst,bool replace){
    int fd=::open(src.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    if(fd<0)return false;
    bool ok=fsync(fd)==0;
    ::close(fd);
    if(!ok)return false;
    if(replace)return ::rename(src.c_str(),dst.c_str())==0;
    if(::link(src.c_str(),dst.c_str())!=0)return false;
    ::unlink(src.c_str());
    return true;
}
#endif
void atomicText(const fs::path& f,const string& s,bool replace=true){
    auto tmp=f.parent_path()/(uniqueName()+".tmp");
    std::ofstream out(tmp,std::ios::binary);
    out<<s;out.close();
#ifdef _WIN32
    if(!out||!MoveFileExW(tmp.c_str(),f.c_str(),MOVEFILE_WRITE_THROUGH|(replace?MOVEFILE_REPLACE_EXISTING:0))){
#else
    if(!out||!publish(tmp,f,replace)){
#endif
        std::error_code ec;fs::remove(tmp,ec);
        if(!replace&&fs::is_regular_file(f))return;
        fail("Cannot save "+f.filename().string()+". Check disk space and permissions.");
    }
}
void ensureConfig(const fs::path& root){
    const auto f=root/iniName;
    if(!fs::exists(f))atomicText(f,defaultsIni,false);
}
void validatePaths(const fs::path& root,const Settings& cfg){
    auto key=[](const fs::path& p){
        auto path=fs::weakly_canonical(p);
#ifdef _WIN32
        if(path.native().starts_with(L"\\\\")||GetDriveTypeW(path.root_path().c_str())==DRIVE_REMOTE)
            fail("Use local storage for this installation.");
#else
        auto existing=path;
        while(!fs::exists(existing)&&existing.has_relative_path())existing=existing.parent_path();
        struct statfs info{};
#ifdef __FreeBSD__
        if(statfs(existing.c_str(),&info) || !(info.f_flags & MNT_LOCAL))
#else
        if(statfs(existing.c_str(),&info)||info.f_type==0x6969||info.f_type==0xff534d42||info.f_type==0xfe534d42)
#endif
            fail("Use accessible local storage for SQLite.");
#endif
        if(fs::exists(path)&&!fs::is_directory(path))fail("Expected directory: "+path.string());
#ifdef _WIN32
        auto name=upper(path.string());
        if(name.back()!='\\')name+='\\';
#else
        auto name=path.string();if(name.back()!='/')name+='/';
#endif
        return name;
    };
    std::set<string> used;
    for(auto dir:{cfg.data,cfg.backups,root/"local",root/"courses",root/"logs"}){
        string name=key(dir);
        for(auto& prev:used)if(name.starts_with(prev)||prev.starts_with(name))
            fail("Use separate data, local, courses, logs and backup directories.");
        used.insert(name);
    }
}
#ifdef _WIN32
struct Handle {
    HANDLE h=INVALID_HANDLE_VALUE;
    Handle()=default;
    Handle(const Handle&)=delete;
    ~Handle(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
};
// Open handle owns the byte-range lock. A stale directory entry never blocks a call.
struct Gate:Handle {
    OVERLAPPED region{};
    bool held=false;
    explicit Gate(const fs::path& path){
        h=CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,
                      nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(h==INVALID_HANDLE_VALUE)fail("Cannot open maint.loc. Check local storage permissions.");
    }
    bool acquire(bool exclusive){
        if(LockFileEx(h,LOCKFILE_FAIL_IMMEDIATELY|(exclusive?LOCKFILE_EXCLUSIVE_LOCK:0),0,1,0,&region))
            return held=true;
        if(GetLastError()!=ERROR_LOCK_VIOLATION)fail("Cannot lock maint.loc.");
        return false;
    }
    void release(){
        if(held&&!UnlockFileEx(h,0,1,0,&region))fail("Cannot release maint.loc.");
        held=false;
    }
};
#else
struct Handle {
    int h=-1;
    Handle()=default;
    Handle(const Handle&)=delete;
    ~Handle(){if(h>=0)::close(h);}
};
// Keep the inode stable. A crash releases the kernel lock.
struct Gate:Handle {
    explicit Gate(const fs::path& path){
        h=::open(path.c_str(),O_CREAT|O_RDWR|O_NOFOLLOW|O_CLOEXEC,0600);
        if(h<0)fail("Cannot open maint.loc. Check local storage permissions.");
    }
    bool acquire(bool exclusive){
        if(!flock(h,(exclusive?LOCK_EX:LOCK_SH)|LOCK_NB))return true;
        if(errno!=EWOULDBLOCK)fail("Cannot lock maint.loc.");
        return false;
    }
    void release(){if(flock(h,LOCK_UN))fail("Cannot release maint.loc.");}
};
#endif
struct Database {
    std::unique_ptr<sqlite3,decltype(&sqlite3_close)> owner{nullptr,sqlite3_close};
    DbRef db;
    Database(fs::path path,bool write=false,Pg* pg=nullptr){
        if(pg){db.pg=pg;return;}
        if(!fs::is_regular_file(path)||!fs::file_size(path))fail("Missing or empty database: "+path.string());
        const auto name=path.u8string();
        int rc=sqlite3_open_v2(reinterpret_cast<const char*>(name.c_str()),&db.sql,
            write?SQLITE_OPEN_READWRITE:SQLITE_OPEN_READONLY,nullptr);
        owner.reset(db);
        if(rc!=SQLITE_OK)fail("Cannot open "+path.string());
        sqlite3_db_config(db,SQLITE_DBCONFIG_TRUSTED_SCHEMA,0,nullptr);
        sqlite3_busy_timeout(db,2500);
        exec("PRAGMA foreign_keys=ON");
        if(!write)exec("PRAGMA query_only=ON");
    }
    template<class... A>void exec(const char* sql,const A&... a){Statement(db,sql,a...).row();}
    template<class... A>string one(const char* sql,const A&... a){
        Statement q(db,sql,a...);return q.row()?q.text(0):"";
    }
    void copyTo(sqlite3* target){
        auto job=sqlite3_backup_init(target,"main",db,"main");
        if(!job)fail("Cannot start database copy.");
        int step=sqlite3_backup_step(job,-1);
        if(sqlite3_backup_finish(job)!=SQLITE_OK||step!=SQLITE_DONE)
            fail("Database copy failed. Check available space and close other database tools.");
    }
    void saveNew(const fs::path& target){
#ifdef _WIN32
        HANDLE f=CreateFileW(target.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f==INVALID_HANDLE_VALUE)fail("Cannot create database snapshot.");
        CloseHandle(f);
#else
        int fd=::open(target.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);
        if(fd<0)fail("Cannot create database snapshot.");
        ::close(fd);
#endif
        try{
            auto name=target.u8string();
            sqlite3* raw=nullptr;
            int rc=sqlite3_open_v2(reinterpret_cast<const char*>(name.c_str()),&raw,SQLITE_OPEN_READWRITE,nullptr);
            std::unique_ptr<sqlite3,decltype(&sqlite3_close)> own(raw,sqlite3_close);
            if(rc!=SQLITE_OK)fail("Cannot open new database snapshot.");
            copyTo(raw);
        }catch(...){std::error_code ec;fs::remove(target,ec);throw;}
    }
    void verify(bool full=true){
        if(one(full?"PRAGMA integrity_check":"PRAGMA quick_check")!="ok"||Statement(db,"PRAGMA foreign_key_check").row())
            fail("Damaged database. Preserve the folder and see SYSOP.txt.");
        auto v=one("PRAGMA user_version");
        if(v!="1"&&v!="2"&&v!="3"&&v!="4")fail("Unsupported database version. See SYSOP.txt.");
        exec("SELECT id,account,name FROM players LIMIT 0");
        exec("SELECT id,player,course,card,status,hole FROM rounds LIMIT 0");
        if(v=="4"&&one("SELECT count(*) FROM rounds WHERE route IS NULL OR route NOT IN (0,1,2)")!="0")
            fail("Invalid round length.");
        if(v=="3"||v=="4"){
            exec("SELECT cash,enhanced,use_real FROM players LIMIT 0");
            exec("SELECT starts,seconds FROM allowance LIMIT 0");
            exec("SELECT fees,wager,started,earned FROM rounds LIMIT 0");
        }
    }
};
struct Office {
    fs::path root,logs;
    Settings cfg;
    Pg* pg;
    Office(fs::path path,const Settings& prefs,Pg* shared=nullptr):root(path),logs(path/"logs"),cfg(prefs),pg(shared){
        fs::create_directories(cfg.data);
        fs::create_directories(logs);
    }
    fs::path lock()const{return cfg.data/"maint.loc";}
    fs::path stamp()const{return cfg.data/"last-maint.txt";}
    void log(string msg)const{
        std::replace_if(msg.begin(),msg.end(),[](unsigned char c){return c<32||c==127;},' ');
        string s=timestamp()+" "+msg+"\r\n";
        Handle file;
#ifdef _WIN32
        file.h=CreateFileW((logs/("golf-"+today()+".log")).c_str(),FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,
                          nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        DWORD n{};
        if(file.h==INVALID_HANDLE_VALUE||!WriteFile(file.h,s.data(),DWORD(s.size()),&n,nullptr)||n!=s.size())
#else
        file.h=::open((logs/("golf-"+today()+".log")).c_str(),O_WRONLY|O_CREAT|O_APPEND|O_CLOEXEC|O_NOFOLLOW,0600);
        if(file.h<0||::write(file.h,s.data(),s.size())!=ssize_t(s.size()))
#endif
            fail("Cannot write daily log.");
    }
    void report(const string& s)const noexcept{try{log(s);}catch(...){std::cerr<<"Log unavailable.\n";}}
    void busy()const{
        std::cout<<"Exclusive access unavailable. Close the editor or wait for golfers.\n";
        int count=0;
        for(auto& f:fs::directory_iterator(cfg.data)){
            auto p=f.path();
            if(p.extension()==".playing"){
                Handle view;
#ifdef _WIN32
                view.h=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                             nullptr,OPEN_EXISTING,0,nullptr);
                char buf[100]{};DWORD n{};
                if(view.h!=INVALID_HANDLE_VALUE&&ReadFile(view.h,buf,99,&n,nullptr)){std::cout<<buf<<"\n";++count;}
#else
                view.h=::open(p.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
                if(view.h<0)continue;
                if(!flock(view.h,LOCK_EX|LOCK_NB))continue;
                char buf[100]{};
                if(::read(view.h,buf,99)>0){std::cout<<buf<<"\n";++count;}
#endif
            }
        }
        if(count)std::cout<<"Active golfers: "<<count<<"\n";
    }
    // Only prune our own fully published daily snapshots. Never recurse into foreign files.
    void rotate(const fs::path& base)const{
        std::vector<fs::path> sets;
        for(auto& entry:fs::directory_iterator(base)){
            auto p=entry.path();
            if(p.filename().string().starts_with("golf-")&&entry.is_directory()&&
#ifdef _WIN32
               !(GetFileAttributesW(p.c_str())&FILE_ATTRIBUTE_REPARSE_POINT)&&lineOf(p/"complete.txt")=="BBSGolf32 daily")
#else
               !entry.is_symlink()&&lineOf(p/"complete.txt")=="BBSGolf32 daily")
#endif
                sets.push_back(p);
        }
        std::sort(sets.begin(),sets.end());
        for(size_t i=cfg.keep;i<sets.size();i++){
            auto p=sets[sets.size()-1-i];
            for(auto f:{"complete.txt","board.sqlite3","local.sqlite3",iniName})fs::remove(p/f);
            if(fs::is_empty(p))fs::remove(p);
        }
    }
    fs::path snapshot(const string& kind,bool localOnly=false)const{
        if(pg&&!localOnly){
            auto id=pg->snapshot(kind,cfg.keep);
            log(kind+" PostgreSQL backup verified #"+id);
            return "PG-"+id;
        }
        auto base=cfg.backups/kind;
        fs::create_directories(base);
        auto dest=base/("golf-"+uniqueName());
        for(int i=1;fs::exists(dest);++i)dest=base/("golf-"+uniqueName()+"-"+to_string(i));
        if(!fs::create_directory(dest))fail("Cannot create backup directory.");
        try{
            for(bool local:{false,true}){
                if(pg&&!local)continue;
                auto from=(local?root/"local":cfg.data)/"golf.sqlite3";
                if(!fs::exists(from))continue;
                Database src(from);src.verify(false);
                auto to=dest/(local?"local.sqlite3":"board.sqlite3");
                src.saveNew(to);
                Database(to).verify();
            }
            fs::copy_file(root/iniName,dest/iniName);
            Settings check;readSpeed(dest/iniName,check);
            atomicText(dest/"complete.txt","BBSGolf32 "+kind+"\n"+version+"\n");
            log(kind+" backup verified "+dest.filename().string());
            if(kind=="daily")rotate(base);
            return dest;
        }catch(...){report(kind+" backup failed");throw;}
    }
    bool due()const{return pg?pg->due():lineOf(stamp())!=today();}
    void maintain()const{
        if(pg){
            pg->maintain(cfg.daily,cfg.keep);
            report("Shared maintenance complete");
            return;
        }
        auto day=today();
        if(lineOf(stamp())==day)return;
        auto begin=Clock::now();
        for(auto& dir:{cfg.data,root/"local"}){
            if(fs::exists(dir/"golf.sqlite3"))Database(dir/"golf.sqlite3").verify(false);
            if(fs::exists(dir))for(auto& e:fs::directory_iterator(dir)){
#ifndef _WIN32
                // Under the exclusive maintenance gate no player is active.
                auto name=e.path().stem().string();
                if(e.path().extension()==".playing"&&name.size()>20&&name[10]=='_'&&name[17]=='-'&&
                   name.find_first_not_of("0123456789-_")==string::npos&&e.is_regular_file()&&!e.is_symlink()){
                    fs::remove(e.path());
                    continue;
                }
#endif
                if(e.path().extension()!=".lock")continue;
                Handle probe;
#ifdef _WIN32
                probe.h=CreateFileW(e.path().c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
                if(probe.h==INVALID_HANDLE_VALUE)fail("A golfer lock is busy or inaccessible.");
#else
                probe.h=::open(e.path().c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
                if(probe.h<0||flock(probe.h,LOCK_EX|LOCK_NB))fail("A golfer lock is busy or inaccessible.");
#endif
            }
        }
        if(cfg.daily){
            if(fs::exists(cfg.data/"golf.sqlite3")||fs::exists(root/"local/golf.sqlite3"))snapshot("daily");
            else log("No saved golfers yet. First snapshot due next maintenance.");
        }
        for(auto& e:fs::directory_iterator(logs)){
            string f=e.path().filename().string();
            if(f.size()==19&&f[9]=='-'&&f[12]=='-'&&f.substr(5,10).find_first_not_of("0123456789-")==string::npos
                &&f.starts_with("golf-")&&f.ends_with(".log")&&e.is_regular_file()
                &&fs::file_time_type::clock::now()-e.last_write_time()>std::chrono::hours(720))
                fs::remove(e.path());
        }
        log("Maintenance complete "+to_string(std::chrono::duration_cast<Ms>(Clock::now()-begin).count())+" ms");
        atomicText(stamp(),day+"\n");
    }
};
struct Presence:Handle {
    const Office& office;
    string label;
    Presence(const Office& o,int node,const string& name):office(o),label("Node "+to_string(node)+"  "+name){
#ifdef _WIN32
        h=CreateFileW((o.cfg.data/(uniqueName()+".playing")).c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_DELETE,
                      nullptr,CREATE_NEW,FILE_FLAG_DELETE_ON_CLOSE,nullptr);
        if(h==INVALID_HANDLE_VALUE)fail("Cannot register golfer session.");
#else
        marker=o.cfg.data/(uniqueName()+".playing");
        auto temp=marker;temp+=".tmp";
        h=::open(temp.c_str(),O_CREAT|O_EXCL|O_WRONLY|O_CLOEXEC,0600);
        if(h<0||flock(h,LOCK_EX|LOCK_NB)||::rename(temp.c_str(),marker.c_str()))
            fail("Cannot register golfer session.");
#endif
        office.report(label+" entered");
    }
    void update(const Round& r){
        string s=label+(r.active?"  "+r.course.title+"  Hole "+to_string(r.index+1):"  Clubhouse");
#ifdef _WIN32
        DWORD n{};SetFilePointer(h,0,nullptr,FILE_BEGIN);WriteFile(h,s.data(),DWORD(s.size()),&n,nullptr);SetEndOfFile(h);
#else
        if(::pwrite(h,s.data(),s.size(),0)==ssize_t(s.size())&&::ftruncate(h,s.size())!=0)
            office.report("Could not shorten session marker.");
#endif
    }
#ifdef _WIN32
    ~Presence(){office.report(label+" session closed");}
#else
    fs::path marker;
    ~Presence(){::unlink(marker.c_str());office.report(label+" session closed");}
#endif
};
bool admitShared(const Office& office,od::door& d){
    auto& pg=*office.pg;
    bool waiting=false;
    auto deadline=Clock::now()+30s;
    for(;;){
        if(office.cfg.automatic&&pg.due()&&pg.gate(true)){
            if(pg.due()){
                d.println("Daily maintenance in progress. Please stand by.");
                office.maintain();
            }
            pg.release();
        }
        if(pg.gate(false)){
            if(office.cfg.automatic&&pg.due())office.report("Shared maintenance deferred until next empty game");
            return true;
        }
        if(Clock::now()>=deadline){
            d.println("Maintenance is still running. Please try again later.");
            d.println("If this continues, contact your Sysop.");
            d.sleep(1200ms);return false;
        }
        if(!waiting)d.println("Maintenance in progress. Q returns to the BBS.");
        waiting=true;
        auto check=std::min(deadline,Clock::now()+5s);
        while(Clock::now()<check){
            d.poll();
            if(d.connection()==od::connection::disconnected)return false;
            if(d.key_pending()){
                auto evt=d.read_event_for(50ms);
                if(evt&&command(*evt)=='Q')return false;
            }
            d.sleep(30ms);
        }
    }
}
bool admit(const Office& office,Gate& lock,od::door& d,bool local){
    auto deadline=Clock::now()+30s;
    bool waiting=false;
    for(;;){
        if(!local&&office.cfg.automatic&&office.due()&&lock.acquire(true)){
            try{
                if(office.due()){
                    d.println("Daily maintenance in progress. Please stand by.");
                    office.maintain();
                }
            }catch(...){office.report("Automatic maintenance failed");throw;}
            lock.release();
        }
        if(lock.acquire(false)){
            if(!local&&office.cfg.automatic&&office.due()){
                auto f=office.cfg.data/"pending.txt";
                if(lineOf(f)!=today()){
                    atomicText(f,today());
                    office.report("Daily maintenance deferred until next empty game");
                }
            }
            return true;
        }
        if(Clock::now()>=deadline){
            office.report("Maintenance wait timed out");
            d.println("Daily maintenance is still running.");
            d.println("Please try again later. If this is an");
            d.println("ongoing issue, please contact your Sysop.");
            d.println("Returning to the BBS...");d.sleep(1200ms);return false;
        }
        if(!waiting)d.println("Maintenance in progress. Q returns to the BBS.");
        waiting=true;
        auto check=std::min(deadline,Clock::now()+5s);
        while(Clock::now()<check){
            d.poll();
            if(d.connection()==od::connection::disconnected)return false;
            if(d.key_pending()){
                auto evt=d.read_event_for(50ms);
                if(evt&&command(*evt)=='Q')return false;
            }
            d.sleep(30ms);
        }
    }
}
