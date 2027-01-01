#pragma once
// POSIX adapter, included in namespace golf::net.
// The Unix launcher restricts new files with umask 0077.
inline string hex(const unsigned char* p,size_t n){
    constexpr char digits[]="0123456789abcdef";
    string out;
    for(size_t i=0;i<n;++i){out+=digits[p[i]>>4];out+=digits[p[i]&15];}
    return out;
}
inline string eventKey(){
    unsigned char bytes[16];
    if(RAND_bytes(bytes,sizeof bytes)!=1)fail("Cannot create event ID");
    return hex(bytes,sizeof bytes);
}
inline string mac(const string& secret,const string& body){
    unsigned char bytes[EVP_MAX_MD_SIZE];unsigned int n=0;
    if(!HMAC(EVP_sha256(),secret.data(),int(secret.size()),
        reinterpret_cast<const unsigned char*>(body.data()),body.size(),bytes,&n)||n!=32)
        fail("Cannot sign score");
    return hex(bytes,n);
}
inline string registration(const fs::path& file){
    Handle fd;
    fd.h=::open(file.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    struct stat info{};
    if(fd.h<0||fstat(fd.h,&info)||!S_ISREG(info.st_mode)||info.st_uid!=geteuid()||
       (info.st_mode&077)||info.st_size<1||info.st_size>65536)
        fail("Check BBSGOLF32.NET ownership and mode 600.");
    string data(size_t(info.st_size),'\0');
    for(size_t off=0;off<data.size();){
        auto n=::read(fd.h,data.data()+off,data.size()-off);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)fail("Cannot read BBSGOLF32.NET");
        off+=size_t(n);
    }
    return data;
}
inline void saveRegistration(const fs::path& file,const string& data){
    Handle fd;
    auto tmp=file.parent_path()/(eventKey()+".tmp");
    fd.h=::open(tmp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600);
    if(fd.h<0)fail("Cannot create private BBSGOLF32.NET");
    struct Cleanup{const fs::path& p;~Cleanup(){::unlink(p.c_str());}} cleanup{tmp};
    for(size_t off=0;off<data.size();){
        auto n=::write(fd.h,data.data()+off,data.size()-off);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)fail("Cannot write BBSGOLF32.NET");
        off+=size_t(n);
    }
    if(fsync(fd.h)||::link(tmp.c_str(),file.c_str()))fail("Cannot publish BBSGOLF32.NET");
}
inline size_t collectBody(char* bytes,size_t size,size_t count,void* out) noexcept{
    auto& text=*static_cast<string*>(out);
    if(!size||count>(256*1024-text.size())/size)return 0;
    try{text.append(bytes,size*count);return size*count;}catch(...){return 0;}
}
inline Reply request(const Config& cfg,const string& path,const string& body={},const string& secret={}){
    if(!cfg.port()||!path.starts_with("/v1/")||(cfg.live()&&cfg.header!="X-A-Net-Signature"))
        fail("Invalid score hub or API path");
    static const bool initialized=[](){
        unsetenv("SSLKEYLOGFILE");
        return curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK;
    }();
    if(!initialized)fail("Cannot initialize HTTPS");
    struct Headers{
        curl_slist* first=nullptr;
        void add(const string& line){
            auto next=curl_slist_append(first,line.c_str());
            if(!next)fail("Cannot prepare HTTPS headers");
            first=next;
        }
        ~Headers(){curl_slist_free_all(first);}
    } headers;
    headers.add("Content-Type: application/json");headers.add("Accept: application/json");
    if(!secret.empty())headers.add(cfg.header+": "+mac(secret,body));
    string url=cfg.hub+path,data;
    std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> http(curl_easy_init(),curl_easy_cleanup);
    if(!http)fail("Cannot start HTTPS");
    auto set=[&](CURLoption opt,auto value){
        if(curl_easy_setopt(http.get(),opt,value)!=CURLE_OK)fail("Cannot configure HTTPS");
    };
    set(CURLOPT_URL,url.c_str());set(CURLOPT_PROXY,"");
    set(CURLOPT_FOLLOWLOCATION,0L);set(CURLOPT_NOSIGNAL,1L);
    set(CURLOPT_CONNECTTIMEOUT_MS,2000L);set(CURLOPT_TIMEOUT_MS,5500L);
    set(CURLOPT_SSL_VERIFYPEER,1L);set(CURLOPT_SSL_VERIFYHOST,2L);
    set(CURLOPT_SSLVERSION,long(CURL_SSLVERSION_TLSv1_2));
    set(CURLOPT_HTTPHEADER,headers.first);set(CURLOPT_USERAGENT,"BBSGolf32/3.1");
    set(CURLOPT_WRITEFUNCTION,&collectBody);set(CURLOPT_WRITEDATA,&data);
    if(!body.empty()){set(CURLOPT_POSTFIELDSIZE,long(body.size()));set(CURLOPT_POSTFIELDS,body.data());}
    long code=0;
    auto rc=curl_easy_perform(http.get());
    if(rc!=CURLE_OK||curl_easy_getinfo(http.get(),CURLINFO_RESPONSE_CODE,&code)!=CURLE_OK)
        fail("Hub connection failed (curl "+to_string(int(rc))+"). Scores remain queued.");
    return {int(code),std::move(data)};
}
// Detach before exec and close all inherited node, drop, lock and database handles.
inline void launchWorker(const Office& office){
    auto file=office.root/"bbsgolf32";
    const char* exe=file.c_str();
    pid_t pid=fork();
    if(pid==0){
        if(setsid()<0)_exit(1);
        auto worker=fork();
        if(worker!=0)_exit(worker<0?1:0);
        int fd=::open("/dev/null",O_RDWR);
        if(fd<0)_exit(1);
        for(int i=0;i<3;++i)if(dup2(fd,i)<0)_exit(1);
        closefrom(3);
        execl(exe,exe,"--net-worker",static_cast<char*>(nullptr));
        _exit(1);
    }
    int status=0;
    if(pid>0){
        pid_t reaped;
        do{reaped=waitpid(pid,&status,0);}while(reaped<0&&errno==EINTR);
        if(reaped==pid&&WIFEXITED(status)&&!WEXITSTATUS(status))return;
    }
    office.report("Golf sync: use --sync to retry.");
}

