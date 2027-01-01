#pragma once
// Win32 adapter for A-Net HTTPS and explicit loopback tests only.
namespace net {
struct Reply { int code; string data; };
#ifdef _WIN32
struct RequestHandle {
    HINTERNET h;
    explicit RequestHandle(HINTERNET v):h(v){if(!h)fail("Score hub unavailable");}
    ~RequestHandle(){WinHttpCloseHandle(h);}
    RequestHandle(const RequestHandle&)=delete;
};
inline string hex(const BYTE* p,size_t count){
    string s;static constexpr char digits[]="0123456789abcdef";
    for(size_t i=0;i<count;++i){s+=digits[p[i]>>4];s+=digits[p[i]&15];}
    return s;
}
inline string eventKey(){
    BYTE id[16];
    if(BCryptGenRandom(nullptr,id,sizeof id,BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)fail("Cannot create event ID");
    return hex(id,sizeof id);
}
inline string mac(const string& key,const string& body){
    struct Alg {
        BCRYPT_ALG_HANDLE a=nullptr;
        BCRYPT_HASH_HANDLE h=nullptr;
        ~Alg(){if(h)BCryptDestroyHash(h);if(a)BCryptCloseAlgorithmProvider(a,0);}
    } ctx;
    auto bytes=[](const string& v){return reinterpret_cast<PUCHAR>(const_cast<char*>(v.data()));};
    BYTE digest[32]{};
    if(BCryptOpenAlgorithmProvider(&ctx.a,BCRYPT_SHA256_ALGORITHM,nullptr,BCRYPT_ALG_HANDLE_HMAC_FLAG)<0||
       BCryptCreateHash(ctx.a,&ctx.h,nullptr,0,bytes(key),ULONG(key.size()),0)<0||
       BCryptHashData(ctx.h,bytes(body),ULONG(body.size()),0)<0||
       BCryptFinishHash(ctx.h,digest,sizeof digest,0)<0)fail("Cannot sign score");
    return hex(digest,sizeof digest);
}
inline string protect(const string& data,bool encrypt){
    DATA_BLOB src{DWORD(data.size()),reinterpret_cast<BYTE*>(const_cast<char*>(data.data()))},out{};
    if(!(encrypt?CryptProtectData(&src,L"BBS Golf private registration",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out):
         CryptUnprotectData(&src,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out)))
        fail("Registration locked. Check the Windows account.");
    string result(reinterpret_cast<char*>(out.pbData),out.cbData);
    SecureZeroMemory(out.pbData,out.cbData);
    LocalFree(out.pbData);
    return result;
}
inline Reply request(const Config& cfg,const string& path,const string& body={},const string& secret={}){
    if(!cfg.port()||!path.starts_with("/v1/"))fail("Invalid score hub or API path");
    RequestHandle app(WinHttpOpen(L"BBSGolf32/3.1",WINHTTP_ACCESS_TYPE_NO_PROXY,nullptr,nullptr,0));
    if(!WinHttpSetTimeouts(app.h,1000,1500,2500,3000))fail("Cannot set request timeout");
    if(cfg.live()){
        DWORD tls=WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
#ifdef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
        tls|=WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
#endif
        if(!WinHttpSetOption(app.h,WINHTTP_OPTION_SECURE_PROTOCOLS,&tls,sizeof tls)){
            tls=WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
            if(!WinHttpSetOption(app.h,WINHTTP_OPTION_SECURE_PROTOCOLS,&tls,sizeof tls))
                fail("WinHTTP needs TLS 1.2 or later.");
        }
        if(cfg.header!="X-A-Net-Signature")fail("Use X-A-Net-Signature for A-Net.");
    }
    // WinHTTP validates the server identity and trust chain. No redirects,
    // ambient credentials, client certificates, proxy or certificate exceptions.
    RequestHandle conn(WinHttpConnect(app.h,cfg.live()?L"scores.a-net.online":L"127.0.0.1",INTERNET_PORT(cfg.port()),0));
    std::wstring uri(path.begin(),path.end());
    RequestHandle req(WinHttpOpenRequest(conn.h,body.empty()?L"GET":L"POST",uri.c_str(),nullptr,nullptr,nullptr,
        cfg.hub.starts_with("https:")?WINHTTP_FLAG_SECURE:0));
    DWORD flags=WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_AUTHENTICATION;
    if(!WinHttpSetOption(req.h,WINHTTP_OPTION_DISABLE_FEATURE,&flags,sizeof flags))fail("Cannot enforce private HTTP policy");
    string headers="Accept: application/json\r\nContent-Type: application/json\r\n";
    if(!secret.empty())headers+=cfg.header+": "+mac(secret,body)+"\r\n";
    std::wstring wh(headers.begin(),headers.end());
    DWORD code=0,n=sizeof code;
    if(!WinHttpSendRequest(req.h,wh.c_str(),DWORD(wh.size()),body.empty()?nullptr:const_cast<char*>(body.data()),DWORD(body.size()),DWORD(body.size()),0)||
       !WinHttpReceiveResponse(req.h,nullptr)||
       !WinHttpQueryHeaders(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&code,&n,nullptr))
        fail("Hub connection failed (WinHTTP "+to_string(GetLastError())+"). Scores remain queued.");
    string response;
    auto stop=Clock::now()+5s;
    for(;;){
        char chunk[4096];DWORD got=0;
        if(Clock::now()>stop||!WinHttpReadData(req.h,chunk,sizeof chunk,&got))fail("Hub response interrupted");
        if(!got)break;
        if(response.size()+got>256*1024)fail("Oversize hub response");
        response.append(chunk,got);
    }
    return {int(code),std::move(response)};
}
inline string registration(const fs::path& file){
    std::ifstream f(file,std::ios::binary);
    if(!f||fs::file_size(file)>65536)fail("Cannot read registration");
    return protect(string(std::istreambuf_iterator<char>(f),{}),false);
}
inline void saveRegistration(const fs::path& file,const string& data){
    atomicText(file,protect(data,true),false);
}
#else
#include "netunix.hpp"
#endif
}
