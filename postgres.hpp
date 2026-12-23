#pragma once
#include <array>
#include <charconv>
#include <limits>
#include <string_view>
#ifndef _WIN32
#include <dlfcn.h>
#endif
namespace golf {
// libpq has a stable C ABI. Bind only in PostgreSQL mode so a standalone
// SQLite installation doesn't need a database client or its dependencies.
struct pg_conn;
struct pg_result;
struct PgApi {
#ifdef _WIN32
    HMODULE lib=LoadLibraryExW(L"libpq.dll",nullptr,LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto sym(const char* name){return lib?GetProcAddress(lib,name):nullptr;}
#else
    void* lib=dlopen("libpq.so.5",RTLD_NOW|RTLD_LOCAL);
    void* sym(const char* name){return lib?dlsym(lib,name):nullptr;}
#endif
    pg_conn* (*connectdbParams)(const char*const*,const char*const*,int);
    int (*status)(const pg_conn*);
    void (*finish)(pg_conn*);
    pg_result* (*execParams)(pg_conn*,const char*,int,const unsigned*,const char*const*,const int*,const int*,int);
    int (*resultStatus)(const pg_result*);
    char* (*resultErrorField)(const pg_result*,int);
    void (*clear)(pg_result*);
    int (*ntuples)(const pg_result*);
    int (*nfields)(const pg_result*);
    char* (*getvalue)(const pg_result*,int,int);
    char* (*cmdTuples)(pg_result*);
    PgApi(){
#define GOLF_PQ(fn) fn=reinterpret_cast<decltype(fn)>(sym("PQ" #fn)); if(!fn)throw StorageError("PostgreSQL client unavailable. See SYSOP.txt.")
        GOLF_PQ(connectdbParams); GOLF_PQ(status); GOLF_PQ(finish); GOLF_PQ(execParams);
        GOLF_PQ(resultStatus); GOLF_PQ(resultErrorField); GOLF_PQ(clear);
        GOLF_PQ(ntuples); GOLF_PQ(nfields); GOLF_PQ(getvalue); GOLF_PQ(cmdTuples);
#undef GOLF_PQ
    }
    static PgApi& instance(){static PgApi api;return api;}
};
struct PgRows {
    std::unique_ptr<pg_result,void(*)(pg_result*)> result{nullptr,nullptr};
    int pos=-1;
    bool next(){return ++pos<PgApi::instance().ntuples(result.get());}
    string get(int col=0)const{
        auto& a=PgApi::instance();
        requireRecord(pos>=0 && pos<a.ntuples(result.get()) && col>=0 && col<a.nfields(result.get()));
        return a.getvalue(result.get(),pos,col);
    }
};
struct Pg {
    PgApi& api=PgApi::instance();
    std::unique_ptr<pg_conn,void(*)(pg_conn*)> conn{nullptr,api.finish};
    int affected=0;
    string service;
    explicit Pg(const string& name):service(name){
        const char* keys[]={"service","application_name","client_encoding","connect_timeout",
            "keepalives","keepalives_idle","keepalives_interval","keepalives_count","options",nullptr};
        const char* vals[]={name.c_str(),"BBSGolf32","UTF8","5","1","15","5","3",
            "-c DateStyle=ISO,YMD -c search_path=pg_catalog,golf -c statement_timeout=15000 -c lock_timeout=4000",nullptr};
        conn.reset(api.connectdbParams(keys,vals,0));
        if(!conn||api.status(conn.get())!=0)
            throw StorageError("PostgreSQL unavailable. Check service, login and network.");
        if(one("SELECT current_setting('server_version_num')::int>=140000 AND current_setting('server_encoding')='UTF8'")!="t")throw StorageError("Use PostgreSQL 14+ with a UTF8 database.");
    }
    PgRows query(const string& sql,const std::vector<string>& args={}){
        std::vector<const char*> params;
        for(auto& v:args){requireRecord(v.find('\0')==string::npos);params.push_back(v.c_str());}
        PgRows rows;
        rows.result={api.execParams(conn.get(),sql.c_str(),int(args.size()),nullptr,params.data(),nullptr,nullptr,0),api.clear};
        auto q=rows.result.get();
        if(!q || (api.resultStatus(q)!=1 && api.resultStatus(q)!=2)){
            auto state=q?api.resultErrorField(q,'C'):nullptr;
            throw StorageError("PostgreSQL operation failed ("+string(state?state:"connection lost")+"). Reconnect to check the last save.");
        }
        affected=std::atoi(api.cmdTuples(q));
        return rows;
    }
    string one(const string& sql,const std::vector<string>& args={}){
        auto r=query(sql,args);requireRecord(r.next());return r.get();
    }
    void rollback()noexcept{try{query("ROLLBACK");}catch(...){}}
    // A single physical connection owns both the shared gate and golfer
    // lock. Never reset it transparently after an ambiguous commit.
    bool gate(bool exclusive){
        return one(exclusive?"SELECT pg_try_advisory_lock(27001,0)":
                             "SELECT pg_try_advisory_lock_shared(27001,0)")=="t";
    }
    void release(){requireRecord(one("SELECT pg_advisory_unlock(27001,0)")=="t");}
    void playerLock(int id){
        if(one("SELECT pg_try_advisory_lock(27002,$1::integer)",{std::to_string(id)})!="t")
            throw StorageError("This golfer is already playing on another node.");
    }
    string day(){return one("SELECT current_date::text");}
    bool due(){return one("SELECT last_day IS DISTINCT FROM CURRENT_DATE FROM settings")=="t";}
    bool exists(){return one("SELECT to_regclass('golf.settings') IS NOT NULL")=="t";}
    void verify(const string& rules);
    void create(const string& rules);
    string snapshot(const string& kind,int keep);
    void restore(const string& id);
    void maintain(bool daily,int keep);
};
struct DbRef {
    sqlite3* sql=nullptr;
    Pg* pg=nullptr;
    DbRef(sqlite3* db=nullptr):sql(db){}
    operator sqlite3*()const{return sql;}
    void changed(){requireRecord((pg?pg->affected:sqlite3_changes(sql))==1);}
};
inline string parameter(const string& s){return s;}
inline string parameter(double d){
    char text[64];auto r=std::to_chars(text,text+sizeof text,d,std::chars_format::general,std::numeric_limits<double>::max_digits10);
    requireRecord(r.ec==std::errc{});return string(text,r.ptr);
}
inline string parameter(int n){return std::to_string(n);}
inline string parameter(long long n){return std::to_string(n);}
// Only internal query templates pass through here. Values are always
// bound separately. Use the database clock on every participating host.
inline string postgresSql(string sql){
    auto replace=[&](std::string_view key,const string& text){
        for(size_t pos=0;(pos=sql.find(key,pos))!=string::npos;pos+=text.size())sql.replace(pos,key.size(),text);
    };
    replace("date('now','localtime')","CURRENT_DATE::text");
    replace("datetime('now','localtime')","to_char(localtimestamp,'YYYY-MM-DD HH24:MI:SS')");
    replace("datetime('now')","to_char(current_timestamp AT TIME ZONE 'UTC','YYYY-MM-DD HH24:MI:SS')");
    size_t n=0;
    for(size_t i=0;(i=sql.find('?',i))!=string::npos;++i)sql.replace(i,1,"$"+std::to_string(++n));
    return sql;
}
}
