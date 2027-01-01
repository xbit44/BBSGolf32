// DOORDROP.INI 1.0 (Rob Swindell). Included inside namespace golf.
// The adapter supplies only the fields needed by OpenDoors, in process.
extern "C" void GolfOpenDoorsSession(const char* text);

Launch doorDrop(const std::vector<string>& lines,const string& path){
    std::map<string,string> fields;
    for(auto& line:lines){
        const auto end=line.find('\x1a');
        string_view row=string_view(line).substr(0,end);
        if(row.size()>255)fail("Oversize DOORDROP.INI line.");
        auto eq=row.find('=');
        if(eq!=row.npos && eq>0 && eq<=32 && row.front()!=';' && row.front()!='#'){
            auto value=row.substr(eq+1);
            if(std::any_of(value.begin(),value.end(),[](unsigned char c){return c<32||c==127;}))
                fail("Control character in DOORDROP.INI.");
            fields.try_emplace(string(row.substr(0,eq)),string(value));
        }
        if(end!=line.npos)break;
    }
    auto get=[&](const char* key)->const string&{
        auto it=fields.find(key);
        if(it==fields.end()||it->second.empty())fail(string("Missing DOORDROP.INI ")+key+".");
        return it->second;
    };
    auto integer=[&](const char* key,unsigned limit){
        return number(get(key),limit,key);
    };
    bool utf=fields.contains("FILE_UTF8") && integer("FILE_UTF8",2147483647u)!=0;
    auto text=[&](const char* key){
        const auto& s=get(key);
        return od::to_utf8(s,utf?od::encoding::utf8:od::encoding::cp437);
    };
    get("FILE_TIME");
    auto sys=text("SYS_SOFTWARE"),board=text("SYS_NAME"),op=text("SYS_OP");
    unsigned node=integer("SYS_NODE_NUM",65535);
    if(!node)fail("DOORDROP.INI needs a positive node.");
    // A local host invocation must never inherit another caller's identity.
    if(get("COMM_TYPE")=="local")return {"Local console","",true};
    if(get("COMM_TYPE")!="socket")fail("DOORDROP.INI requires a native socket or local console.");
    unsigned handle=integer("COMM_HANDLE",2147483647u);
    if(!handle)fail("Missing DOORDROP.INI socket.");
    const auto& cs=get("COMM_CHARSET");
    if(cs!="CP437" && cs!="IBM437" && cs!="UTF-8")fail("Use CP437 or UTF-8 for the caller connection.");
    auto columns=integer("TERM_COLS",65535),rows=integer("TERM_ROWS",65535);
    if(get("TERM_TYPE")!="ansi"||columns<80||rows<24)fail("BBS Golf needs ANSI and at least 80x24.");
    auto uid=integer("USER_NUMBER",2147483647u);
    const auto& key=get("USER_KEY");
    auto alnum=[](char c){return (c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9');};
    if(key.size()>64 || !alnum(key.front()) || !std::all_of(key.begin(),key.end(),
        [&](char c){return alnum(c)||c=='-'||c=='_'||c=='.';}))fail("Invalid DOORDROP.INI user key.");
    Launch out{"DOORDROP.INI",path,false,true};
    out.alias=text("USER_ALIAS");
    golfer::checked(golfer::cells(out.alias),true);
    // These are the exact IDs the same hosts supplied to the older formats.
    // Never infer a link from a matching alias or merge unrelated accounts.
    out.id=key;
    if(fields["SYS_VENDOR"]=="SFX"){
        out.accountSource="BBSDEV.DRP";
    }else if(fields["SYS_VENDOR"]=="SBBS" && uid){
        out.accountSource="DOOR32.SYS";
        out.id=std::to_string(uid);
        if(!fields["USER_REALNAME"].empty()){
            try{out.real=golfer::checked(golfer::cells(text("USER_REALNAME")),true);}
            catch(const StorageError&){out.real.clear();}
        }
    }
    string deadline;
    if(fields.contains("TIME_LEFT")){
        unsigned seconds=integer("TIME_LEFT",2147483647u);
        if(!seconds)fail("No caller time remaining.");
        std::time_t t=std::time(nullptr)+seconds;
        std::tm utc{};
#ifdef _WIN32
        if(gmtime_s(&utc,&t))fail("Invalid caller time limit.");
#else
        if(!gmtime_r(&t,&utc))fail("Invalid caller time limit.");
#endif
        char buf[21]{};
        if(!std::strftime(buf,sizeof buf,"%Y-%m-%dT%H:%M:%SZ",&utc))fail("Invalid caller deadline.");
        deadline=buf;
    }
    // Do not copy personal profile fields, passwords or access privileges.
    out.session="1.0\nsocket\n"+std::to_string(handle)+"\n"+out.alias+"\n"+key+"\n"
        +std::to_string(columns)+"\n"+std::to_string(rows)+"\nY\nN\n\n"+deadline+"\n"
        +(cs=="UTF-8"?"UTF-8":"IBM437")+"\nund\n"+sys+"\n"+board+"\n"+op+"\n0\n"
        +std::to_string(node)+"\nN\n";
    return out;
}
