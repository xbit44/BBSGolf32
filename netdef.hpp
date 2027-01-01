#pragma once
namespace net {
using std::to_string;
struct Config {
    bool enabled=false;
    static constexpr auto official="https://scores.a-net.online";
    string bbs,hub=official,header="X-A-Net-Signature";
    bool live()const{return hub==official;}
    // Never open the RC6 scratch queue or its key, even on an in-place upgrade.
    fs::path folder(const fs::path& data)const{return data/(live()?"anet":"rc7-loopback");}
    int port()const{
        if(live())return 443;
        auto i=hub.rfind(':');
        if(i==string::npos||(hub.substr(0,i)!="http://127.0.0.1"&&hub.substr(0,i)!="https://127.0.0.1"))return 0;
        int v=0;
        auto end=hub.data()+hub.size();
        auto result=std::from_chars(hub.data()+i+1,end,v);
        return result.ec==std::errc{}&&result.ptr==end&&v>0&&v<=65535?v:0;
    }
    bool ready()const{return enabled&&!bbs.empty()&&port();}
    void set(const string& key,const string& value){
        if(key=="ENABLED"){
            if(upper(value)!="YES"&&upper(value)!="NO")fail("Use Yes or No.");
            enabled=upper(value)=="YES";
        }else if(key=="BBSNAME"){
            if(value.size()>20||std::any_of(value.begin(),value.end(),[](unsigned char c){return c<32||c>126;}))
                fail("Use up to 20 printable ASCII characters.");
            bbs=value;
        }else if(key=="HUB"){
            hub=value;
            if(!port())fail("Use https://scores.a-net.online or an explicit loopback test port.");
        }else if(key=="SIGNATUREHEADER"){
            if(value!="X-Hub-Signature"&&value!="X-A-Net-Signature")fail("Unknown signature header.");
            header=value;
        }else fail("Unknown network setting.");
    }
};
inline string utc(long long now=std::time(nullptr),bool date=false){
    const auto t=std::time_t(now);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm,&t);
#else
    gmtime_r(&t,&tm);
#endif
    char s[32]{};std::strftime(s,sizeof s,date?"%Y%m%d":"%Y-%m-%d %H:%M:%S UTC",&tm);
    return s;
}
inline const char* modeFor(const string& course){
    if(course=="GP")return "goldenpines";
    if(course=="GR")return "grandrapids";
    if(course=="AC")return "angelcity";
    if(course=="OM")return "osomunicipal";
    return "";
}
// Fixed catalog order. Explicit Fisher-Yates draws avoid library-specific
// shuffle and uniform distribution changes between compilers.
struct Challenge {
    string day,course;
    int index=0;
    Wind wind{};
    uint32_t seed=0;
    explicit Challenge(long long when=std::time(nullptr)):day(utc(when,true)){
        const auto ordinal=uint32_t(when/86400);
        std::mt19937 rng(0x42425347u ^ (ordinal/72));
        unsigned order[72];
        for(unsigned i=0;i<72;i++)order[i]=i;
        for(unsigned i=71;i;i--)std::swap(order[i],order[rng()%(i+1)]);
        unsigned selected=order[ordinal%72];
        course=catalog[selected/18].code;
        index=int(selected%18);
        rng.seed(ordinal^0x476f6c66u);
        wind=Wind{Direction(rng()%8),int(rng()%19)};
        seed=uint32_t(rng());
    }
};
inline long long uploadTime(const string& date,long long earned,long long now){
    if(date.empty()||date==utc(now,true))return now;
    return earned<=now&&now-earned<300&&date==utc(earned,true)?earned:0;
}
}
