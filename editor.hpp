#pragma once
// Local console only. No OpenDoors caller receives an editor panel.
constexpr int playLocal=100;
struct Checks {
    std::vector<std::pair<int,string>> lines;
    int warnings=0,errors=0;
    void result(int ink,string text){
        if(ink==12)++errors;
        if(ink==14)++warnings;
        lines.emplace_back(ink,(ink==12?"FAIL  ":ink==14?"WARN  ":"PASS  ")+text);
    }
    string summary()const{
        return to_string(int(lines.size())-warnings-errors)+" passed   "+to_string(warnings)+" warnings   "+to_string(errors)+" failed";
    }
    void directory(fs::path p,string label){
        bool missing=!fs::exists(p);
        while(!fs::exists(p)&&p!=p.root_path())p=p.parent_path();
        Handle h;
#ifdef _WIN32
        h.h=CreateFileW(p.c_str(),FILE_LIST_DIRECTORY|FILE_ADD_FILE|FILE_ADD_SUBDIRECTORY,
                   FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr);
        if(h.h==INVALID_HANDLE_VALUE)fail("Check create permissions for "+label+" at "+p.string());
#else
        if(!fs::is_directory(p)||access(p.c_str(),R_OK|W_OK|X_OK))fail("Check create permissions for "+label+" at "+p.string());
#endif
        result(10,label+(missing?" - parent permits creation":" - directory access"));
    }
    explicit Checks(const fs::path& root){
        Settings cfg;
        try{
            auto f=root/iniName;
            if(!fs::exists(f))result(14,"Missing INI. Normal startup creates it with defaults.");
            else{readSpeed(f,cfg);result(10,iniName);}
            if(!cfg.data.is_absolute())cfg.data=root/cfg.data;
            if(!cfg.backups.is_absolute())cfg.backups=root/cfg.backups;
            validatePaths(root,cfg);
            directory(root,"Game");
            directory(cfg.backups,"Backups");
            directory(root/"logs","Logs");
            for(bool local:{false,true}){
                auto p=local?root/"local":cfg.data;
                string scope=local?"Local":"Board";
                directory(p,scope);
                if(cfg.postgres&&!local){
                    Pg pg(cfg.service);
                    auto zone=pg.one("SELECT current_setting('TimeZone')");
                    result(10,"PostgreSQL "+cfg.service+" / "+cfg.boardId+" / "+zone);
                    if(pg.exists()){
                        pg.verify(commonRules(cfg));
                        result(10,"Shared rules, tables and privileges");
                    }else{
                        if(pg.one("SELECT has_schema_privilege('golf','CREATE') AND has_schema_privilege('golf','USAGE') AND NOT EXISTS (SELECT FROM pg_class WHERE relnamespace='golf'::regnamespace)")!="t")fail("Need empty golf schema with USAGE and CREATE.");
                        result(10,"New schema ready for first start");
                    }
                    continue;
                }
                auto file=p/"golf.sqlite3";
                if(!fs::exists(file)){result(10,scope+" database starts on first play");continue;}
                Database db(file);
                db.verify();
#ifdef _WIN32
                if(GetFileAttributesW(file.c_str())&FILE_ATTRIBUTE_READONLY)fail("Remove read-only attribute on "+file.string());
#else
                if(access(file.c_str(),R_OK|W_OK))fail("Need read and write access to "+file.string());
#endif
                result(10,scope+" database integrity and foreign keys");
            }
        }catch(const std::exception& ex){result(12,ex.what());}
        int ok=0;
        for(auto& spec:catalog){
            if(cfg.disabled.find(","+string(spec.code)+",")!=string::npos)continue;
            try{Pines p{};loadPines(p,root/"courses",spec);result(10,p.title+" - 18 holes");++ok;}
            catch(const std::exception& ex){result(12,"Restore "+string(spec.code)+" files. "+ex.what());}
        }
        if(!ok)result(12,"Enable at least one complete course.");
        try{
            if(golfer::cells(golfer::stored("Test\x82"))!="Test\x82")fail("Check OpenDoors text support.");
            result(10,"OpenDoors linked, CP437 round trip. Test live launch separately.");
        }catch(const std::exception& ex){result(12,ex.what());}
    }
    int print()const{
#ifdef _WIN32
        HANDLE h=GetStdHandle(STD_OUTPUT_HANDLE);CONSOLE_SCREEN_BUFFER_INFO info{};
        bool color=GetConsoleScreenBufferInfo(h,&info)!=0;
        for(auto& [ink,text]:lines){
            if(color)SetConsoleTextAttribute(h,WORD(ink));
            std::cout<<text<<std::endl;
        }
        if(color)SetConsoleTextAttribute(h,info.wAttributes);
#else
        for(auto& [ink,text]:lines)std::cout<<text<<"\n";
#endif
        std::cout<<summary()<<"\n";
        return errors?2:warnings?1:0;
    }
};
namespace desk {
enum Keys{Up=256,Down,Home,End,PgUp,PgDn};
using Lines=std::vector<string>;
// Clear only the viewport. Leave redirection and scrollback alone.
#ifdef _WIN32
void clearViewport(HANDLE out){
    CONSOLE_SCREEN_BUFFER_INFO ci{};
    if(!GetConsoleScreenBufferInfo(out,&ci))return;
    auto w=ci.srWindow;
    DWORD count{},width=DWORD(w.Right-w.Left+1);
    for(int y=w.Top;y<=w.Bottom;++y){
        COORD at{w.Left,short(y)};
        FillConsoleOutputCharacterW(out,L' ',width,at,&count);
        FillConsoleOutputAttribute(out,ci.wAttributes,width,at,&count);
    }
    SetConsoleCursorPosition(out,{w.Left,w.Top});
}
struct UI {
    SMALL_RECT prior{};
    HANDLE out=GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO cursor{};
    Screen last{};
    bool first=true;
    UI(){
        DWORD mode{};
        CONSOLE_SCREEN_BUFFER_INFO ci{};
        if(!GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE),&mode)||!GetConsoleScreenBufferInfo(out,&ci)||
           ci.srWindow.Right-ci.srWindow.Left<79||ci.srWindow.Bottom-ci.srWindow.Top<23)
            fail("Open a local Windows console at least 80 columns by 24 rows.");
        if(!GetConsoleCursorInfo(out,&cursor))fail("Console cursor unavailable.");
        auto hidden=cursor;hidden.bVisible=FALSE;SetConsoleCursorInfo(out,&hidden);
    }
    ~UI(){
        clearViewport(out);
        SetConsoleCursorInfo(out,&cursor);
    }
    void draw(const Panel& p){
        CONSOLE_SCREEN_BUFFER_INFO ci{};
        if(!GetConsoleScreenBufferInfo(out,&ci))fail("Console unavailable.");
        auto w=ci.srWindow;
        if(w.Right-w.Left<79||w.Bottom-w.Top<23)fail("Use at least 80 columns by 24 rows.");
        if(first||prior.Left!=w.Left||prior.Right!=w.Right||prior.Top!=w.Top||prior.Bottom!=w.Bottom){
            clearViewport(out);prior=w;first=true;
        }
        short left=w.Left;
        for(short y=0;y<24;++y){
            if(!first&&last[y]==p.frame[y])continue;
            CHAR_INFO row[80]{};
            for(int x=0;x<80;++x){
                auto& t=p.frame[y][x];
                MultiByteToWideChar(437,MB_USEGLYPHCHARS,&t.ch,1,&row[x].Char.UnicodeChar,1);
                row[x].Attributes=t.attr;
            }
            short top=short(ci.srWindow.Top+y);
            SMALL_RECT rect={left,top,short(left+79),top};
            WriteConsoleOutputW(out,row,{80,1},{0,0},&rect);
        }
        last=p.frame;first=false;
    }
    int key(bool raw=false){
        for(;;){
            int k=_getwch();
            if(!k||k==224){
                switch(_getwch()){
                case 72:return Up;case 80:return Down;case 71:return Home;
                case 79:return End;case 73:return PgUp;case 81:return PgDn;
                default:continue;
                }
            }
            if(k==27||k==13||k==8)return k;
            if(k<32||k==127)continue;
            wchar_t w=wchar_t(k);char b{};BOOL replaced=FALSE;
            if(WideCharToMultiByte(437,WC_NO_BEST_FIT_CHARS,&w,1,&b,1,nullptr,&replaced)!=1||replaced)continue;
            return !raw&&b>='a'&&b<='z'?b-32:static_cast<unsigned char>(b);
        }
    }
#else
#include "unix_editor.hpp"
#endif
    Panel page(string title,string help="Enter  Back"){
        Panel p;
        p.label(1,3,10,"B B S   G O L F");p.label(1,23,15,title);p.label(1,65,11,version);
        p.band(2,3,74,9,196);p.band(21,3,74,9,196);p.label(22,3,11,help);
        return p;
    }
    int show(Panel& p){draw(p);return key();}
    void notice(const string& s){
        auto p=page("Sysop message");
        for(int i=0;i<15&&size_t(i*72)<s.size();i++)p.label(5+i,4,14,s.substr(i*72,72));
        show(p);
    }
    string input(string title,string prompt,int limit=31){
        auto p=page(title,"Enter  Accept       Esc  Cancel");
        p.label(6,4,14,prompt);
        string s;
        for(;;){
            p.band(8,4,limit+1,0x1f);p.label(8,4,0x1f,s+"_");draw(p);
            int c=key(true);
            if(c==27)return {};
            if(c==13)return s;
            if(c==8&&!s.empty())s.pop_back();
            if(c>=32&&c<256&&int(s.size())<limit)s+=char(c);
        }
    }
    bool confirm(const Lines& changes,const string& word){
        auto p=page("Review changes","Y  Save       N / Enter  Cancel");
        int y=4;
        for(auto& s:changes)p.label(y++,4,15,s);
        p.label(19,4,14,"Save changes? [y/N]");
        return show(p)=='Y'&&(word.empty()||input("Confirm "+changes.front(),"Type "+word+" to continue",12)==word);
    }
    int pick(const string& title,const Lines& rows,int& pos,const string& hint,string heading=""){
        int n=int(rows.size());pos=std::clamp(pos,0,std::max(0,n-1));
        for(;;){
            auto p=page(title,hint);
            p.label(3,3,14,heading);
            int top=pos/14*14;
            for(int i=top;i<std::min(n,top+14);i++){
                int y=5+i-top;
                if(i==pos)p.band(y,2,76,0x1f);
                p.label(y,3,i==pos?0x1f:7,rows[i].substr(0,74));
            }
            p.label(19,3,10,n?to_string(pos+1)+" of "+to_string(n)+"    Arrows   PgUp/PgDn   Home/End":"No matching records.");
            switch(int k=show(p)){
            case Up:pos--;break;case Down:pos++;break;case Home:pos=0;break;case End:pos=n-1;break;
            case PgUp:pos-=14;break;case PgDn:pos+=14;break;default:return k;
            }
            pos=std::clamp(pos,0,std::max(0,n-1));
        }
    }
};
string pad(string s,size_t count){s.resize(count,' ');return s;}
string rightField(const string& text,size_t width){
    return string(text.size()<width?width-text.size():0,' ')+text;
}
string golferRow(string name,string cash,string rounds,string date){
    return pad(name,31)+"  "+rightField(cash,17)+"  "+rightField(rounds,7)+"  "+date;
}
string dollars(string amount){
    for(int i=int(amount.size())-3;i>0;i-=3)amount.insert(size_t(i),1,',');
    return "$"+amount;
}
string display(string s){return od::from_utf8(s,od::encoding::cp437,od::encoding_errors::replace);}
struct Editor:Database {
    Office& office;
    UI& ui;
    bool local;
    int id=0;
    string name;
    Editor(Office& o,UI& screen,bool test):Database((test?o.root/"local":o.cfg.data)/"golf.sqlite3",true,test?nullptr:o.pg),
        office(o),ui(screen),local(test){
        if(db.pg)return;
        verify();
        auto schema=one("PRAGMA user_version");
        if(schema!="3"&&schema!="4")fail("Upgrade this older database by playing one session first.");
        if(schema=="3"||one("SELECT count(*) FROM sqlite_master WHERE type='table' AND name IN ('profiles','ledger','daily_extra','retired')")!="4"){
            office.snapshot("safety",local);
            Transaction tx(db);
            if(schema=="3")addRoutes(db);
            supportTables(db);
            tx.commit();
        }
    }
    string who()const{return string(local?"Local":"Board")+" #"+to_string(id)+"  "+name;}
    template<class F>bool save(Lines lines,string word,F apply){
        lines.insert(lines.begin(),who());
        if(!ui.confirm(lines,word))return false;
        office.snapshot("safety",local);
        string msg=local?"Local":"Board";
        msg+=" golfer "+to_string(id);
        for(size_t i=1;i<lines.size();++i)msg+=" | "+lines[i];
        Transaction tx(db);
        apply();
        if(!db.pg&&Statement(db,"PRAGMA foreign_key_check").row())fail("Invalid change.");
        office.log("Editor reviewed "+msg);
        tx.commit();
        office.report("Editor committed "+msg);
        ui.notice("Saved. Verified safety backup created.");
        return true;
    }
    void money(long long value,const string& why){
        if(value<0||value>999999999999LL)fail("Balance out of range.");
        exec("INSERT INTO ledger SELECT id,datetime('now'),?,?-cash,? FROM players WHERE id=?",why,value,value,id);
        exec("UPDATE players SET cash=? WHERE id=?",value,id);
    }
    long long balance(){return std::stoll(one("SELECT cash FROM players WHERE id=?",id));}
    void finance(){
        auto old=balance(),cash=old;
        string note;
        for(;;){
            auto p=ui.page("Finances","S Save    Esc / Q Cancel");
            p.label(4,4,10,who());p.label(6,4,7,"Current balance    $"+to_string(old));
            p.label(7,4,14,"New balance        $"+to_string(cash));
            p.label(8,4,7,"Open round wager   $"+one("SELECT coalesce(max(wager),0) FROM rounds WHERE player=? AND status='open'",id));
            p.label(11,4,11,"A Add    D Deduct    E Enter amount    R Starting balance");
            p.label(14,4,7,"N Note   "+note);
            int k=ui.show(p);
            if(k=='Q'||k==27){if(cash==old||discard())return;}
            else if(k=='N')note=ui.input("Finances","Optional note",42);
            else if(k=='R')cash=office.cfg.rules.initial;
            else if(k=='A'||k=='D'||k=='E'){
                string s=ui.input("Finances","Whole dollars",12);
                if(s.empty())continue;
                if(s.find_first_not_of("0123456789")!=string::npos){ui.notice("Enter digits only.");continue;}
                auto v=std::stoll(s);
                auto next=k=='A'?cash+v:k=='D'?cash-v:v;
                if(next<0||next>999999999999LL){ui.notice("Balance out of range.");continue;}
                cash=next;
            }else if(k=='S'&&old!=cash&&save({"Balance  $"+to_string(old)+" -> $"+to_string(cash),note},"",
                [&]{money(cash,"Sysop "+od::to_utf8(note,od::encoding::cp437));}))return;
        }
    }
    bool discard(){auto p=ui.page("Unsaved edits");p.label(7,4,14,"Discard changes? [y/N]");return ui.show(p)=='Y';}
    void identity(){
        Statement q(db,"SELECT account,use_real,enhanced,alias,real FROM players LEFT JOIN profiles ON player=id WHERE id=?",id);
        requireRecord(q.row());auto orig=q.text(0),account=orig;
        int pref=q.num(1),color=sound::Flags::mode(q.num(2));
        auto tag=[](int v){return v<0?"Ask next login":v?"Real name":"Handle";};
        auto palette=[](int v){return colorName(v);};
        for(;;){
            auto p=ui.page("Identity and preferences","S Save    Q / Esc Cancel");
            p.label(4,4,10,who());p.label(6,4,7,"Account     "+display(account));
            p.label(8,4,11,"N Name      "+string(tag(pref)));
            p.label(9,4,11,"M Colors    "+string(palette(color)));
            p.label(11,4,7,"P Ask at next eligible login");
            if(!local)p.label(13,4,14,"A Reassign BBS account (same drop file type)");
            p.label(17,4,7,"Names refresh from the BBS on login.");
            bool dirty=account!=orig||pref!=q.num(1)||color!=sound::Flags::mode(q.num(2));
            int k=ui.show(p);
            if(k=='Q'||k==27){if(!dirty||discard())return;}
            if(k=='P')pref=-1;
            if(k=='N'){
                if(q.text(4).empty()&&pref!=1){ui.notice("No alternate real name supplied by this BBS.");continue;}
                pref=pref==1?0:1;
            }
            if(k=='M')color=(color+1)%5;
            if(k=='A'&&!local){
                if(orig.starts_with("name/")){ui.notice("This record uses a name fallback. A stable ID is required.");continue;}
                auto s=ui.input("Reassign account","New BBS ID for this drop file type",40);
                if(s.empty())continue;
                if(orig.starts_with("DOOR32.SYS/")||(db.pg&&orig.find(":DOOR32.SYS/")!=string::npos))s=to_string(number(s,2147483647,"DOOR32 number"));
                auto candidate=orig.substr(0,orig.find('/')+1)+od::to_utf8(s,od::encoding::cp437);
                if(s=="0"||!one("SELECT id FROM players WHERE account=? AND id<>?",candidate,id).empty()){
                    ui.notice("Invalid or assigned ID.");continue;
                }
                account=candidate;
            }
            if(k=='S'&&dirty&&save({"Account  "+display(orig)+" -> "+display(account),
                "Name  "+string(tag(q.num(1)))+" -> "+tag(pref),"Colors  "+string(palette(sound::Flags::mode(q.num(2))))+" -> "+palette(color)},
                account==orig?"":"REASSIGN",[&]{
                    exec("UPDATE players SET account=?,use_real=?,enhanced=? WHERE id=?",account,pref,sound::Flags::unpack(q.num(2)).pack(color),id);
                    if(account!=orig)exec("DELETE FROM profiles WHERE player=?",id);
                }))return;
        }
    }
    void allowance(bool restore=false){
        Statement q(db,"SELECT coalesce(sum(starts),0),coalesce(sum(seconds),0) FROM allowance WHERE player=? AND day=?",id,db.pg?db.pg->day():today());
        requireRecord(q.row());
        int rounds=q.num(),seconds=q.num(1);
        Statement bonus(db,"SELECT coalesce(sum(rounds),0),coalesce(sum(seconds),0) FROM daily_extra WHERE player=? AND day=?",id,db.pg?db.pg->day():today());
        requireRecord(bonus.row());
        int r=rounds,t=seconds;
        if(!restore){
            auto p=ui.page("Daily play limits","R Add starts   T Add minutes   D Restore allowance   Q Back");
            p.label(4,4,10,who());
            auto& limits=office.cfg.rules;
            p.label(6,4,7,"Daily starts / minutes (0 unlimited)    "+to_string(limits.rounds)+" / "+to_string(limits.minutes));
            p.label(8,4,15,"Used today     "+to_string(rounds)+" starts   "+to_string(seconds)+" seconds");
            p.label(9,4,11,"Credits        "+to_string(bonus.num())+" starts   "+to_string(bonus.num(1))+" seconds");
            p.label(13,4,7,"Expires at board midnight. BBS time limits still apply.");
            int k=ui.show(p);
            if(k=='R'||k=='T'){
                string v=ui.input("Today's bonus",k=='R'?"Extra starts (1-9999)":"Extra minutes (1-1440)",4);
                if(v.empty())return;
                r=bonus.num();t=bonus.num(1);
                if(v.find_first_not_of("0")==string::npos)return;
                if(k=='R')r+=number(v,9999,"starts");else t+=60*number(v,1440,"minutes");
            }else if(k!='D')return;
        }
        auto apply=[&]{exec("INSERT INTO daily_extra VALUES(?,?,?,?) ON CONFLICT(player,day) DO UPDATE SET rounds=excluded.rounds,seconds=excluded.seconds",id,db.pg?db.pg->day():today(),r,t);};
        if(restore){apply();return;}
        save({"Today's credits (starts / seconds)  "+to_string(bonus.num())+" / "+to_string(bonus.num(1))+
             " -> "+to_string(r)+" / "+to_string(t)},"",apply);
    }
    Pines loadCourse(const string& code){
        Pines c{};
        for(auto& spec:catalog)if(code==spec.code){loadPines(c,office.root/"courses",spec);return c;}
        fail("Unknown course.");
    }
    void recovery(){
        Statement q(db,"SELECT course,hole,lie,fees,wager,started,updated,id FROM rounds WHERE player=? AND status='open'",id);
        if(!q.row()){ui.notice("No unfinished round.");return;}
        auto p=ui.page("Unfinished round","V Card   M Map   C Check   T Restart hole   A Abandon   Q Back");
        p.label(4,4,10,who());
        p.label(6,4,15,q.text(0)+"   Hole "+to_string(q.num(1)+1)+"   Saved "+q.text(6)+(db.pg?" board time":" UTC"));
        p.label(8,4,7,"Fees $"+q.text(3)+"    Wager $"+q.text(4));
        bool charged=!q.text(5).empty();
        int game=q.num(7);
        auto c=std::make_unique<Pines>();
        Round r(*c,100);
        string bad;
        try{
            *c=loadCourse(q.text(0));
            Records reader(db,id);reader.load(r);
            p.label(8,50,11,routeName(r.route));
            p.label(10,4,11,string(lieName(r.pos.lie))+"   "+to_string(int(r.pos.feet()))+" ft   Stroke "+
                to_string(r.score().strokes())+"   Score "+relativeText(r.relative()));
        }catch(const std::exception& ex){bad=ex.what();p.label(10,4,12,"Cannot load this save. C Details or A Abandon.");}
        for(;;){
            int k=ui.show(p);
            if(k==27||k=='Q')return;
            if(k=='A'){
                int refund=0;
                if(charged&&q.num(3)+q.num(4)>0){
                    auto confirm=ui.page("Administrative abandonment");
                    confirm.label(5,4,14,"Refund the charged fees and wager? [y/N]");
                    if(ui.show(confirm)=='Y')refund=q.num(3)+q.num(4);
                }
                save({"Abandon round #"+to_string(game)+"   Refund $"+to_string(refund)},"ABANDON",[&]{
                    exec("UPDATE rounds SET status='abandoned' WHERE id=? AND status='open'",game);
                    db.changed();
                    if(refund)money(balance()+refund,"Round refund #"+to_string(game));
                });
                return;
            }
            if(!bad.empty()){ui.notice(bad);continue;}
            if(k=='C')ui.notice("Saved hole, position, wind, card and stroke count passed.");
            if(k=='V'||k=='M'){
                Panel view;
                if(k=='V')scorecard(view,r,name);
                else render(view,r.shot,Ms{},name,0,"", &r);
                for(int i=21;i<=23;i++)view.band(i,0,80,7);
                view.label(22,4,11,"Saved round   /   Enter  Back");ui.show(view);
            }
            if(k=='T'){
                auto tee=r.hole().field.tee,pin=r.hole().field.hole;
                save({"Restart current hole "+to_string(r.index+1)+" at the tee",
                    "Current strokes "+to_string(r.score().strokes())+" -> 0. Earlier holes and fees stay."},"TEE",[&]{
                    r.scores[r.index]={};
                    int rev=0,total=0;
                    for(auto& h:r.scores){rev+=h.swings;total+=h.strokes();}
                    exec("UPDATE rounds SET rev=?,total=?,card=?,x=?,y=?,lie='t',updated=datetime('now') WHERE id=?",
                        rev,total,cardText(r),10*(tee.x-pin.x),25*(tee.y-pin.y),game);
                });
                return;
            }
        }
    }
    void leaderboard(){
        Lines rows={"All courses"};
        for(auto& c:catalog)rows.push_back(c.title);
        int pos=0;
        RoundLength route=RoundLength::All;
        for(;;){
            int k=ui.pick("Course leaderboard",rows,pos,
                "Enter View   F Front   B Back   A All 18   R Reset standings   Q Back",
                string(routeName(route))+"   /   Reset affects this length only");
            if(k=='F'||k=='B'||k=='A'){
                route=k=='F'?RoundLength::Front:k=='B'?RoundLength::Back:RoundLength::All;continue;
            }
            if(k=='Q'||k==27)return;
            if(!pos&&k==13){ui.notice("Pick a course to view. All courses is for resets.");continue;}
            string code=pos?catalog[pos-1].code:"";
            if(k=='R'){
                auto count=one("SELECT count(*) FROM rounds WHERE status='done' AND route=? AND (?='' OR course=?)",int(route),code,code);
                if(count=="0"){ui.notice("No qualifying scores.");continue;}
                if(!ui.confirm({rows[pos]+"  /  "+routeName(route),"Exclude "+count+" completed cards from course standings.",
                    "Keep lifetime statistics, balances and scorecards."},"RESET"))continue;
                office.snapshot("safety",local);
                Transaction tx(db);
                exec("UPDATE rounds SET status='excluded' WHERE status='done' AND route=? AND (?='' OR course=?)",int(route),code,code);
                string msg=string(local?"Local":"Board")+" leaderboard reset "+rows[pos]+" "+routeName(route)+" scores "+count;
                office.log("Editor reviewed "+msg);tx.commit();office.report("Editor committed "+msg);
                ui.notice("Standings reset. Scores can be reinstated from Course records.");
            }else if(k==13){
                Records reader(db,0);reader.rules=office.cfg.rules;
                auto view=ui.page(rows[pos]+"  /  "+routeName(route));int y=6;
                view.label(4,4,14,"Rank    Golfer                             Score     Date");
                for(auto& item:reader.top(code,route)){
                    view.label(y,4,15,pad(to_string(y-5),8)+pad(item.name,35)+pad(item.amount,10)+item.date);
                    ++y;
                }
                if(y==6)view.label(y,4,7,"No qualifying rounds.");
                ui.show(view);
            }
        }
    }
    void cards(){
        int pos=0;
        for(;;){
            Lines rows;std::vector<int> ids;
            Statement list(db,"SELECT id,course,total,updated,status,route FROM rounds WHERE player=? AND status IN ('done','excluded') ORDER BY updated DESC,id DESC",id);
            while(list.row()){
                ids.push_back(list.num());
                rows.push_back(pad(list.text(1),9)+pad(routeName(savedRoute(list.num(5))),13)+pad(list.text(2),9)+pad(list.text(3),25)+(list.text(4)=="done"?"Eligible":"Excluded"));
            }
            int k=ui.pick("Completed scorecards",rows,pos,"Enter View   E Correct   X Exclude / reinstate   D Delete   Q Back",
                "Course   Length       Strokes  Completed                Course standings");
            if(k==27||k=='Q')return;
            if(rows.empty())continue;
            int game=ids[pos];
            Statement q(db,"SELECT card,course,status,total,route FROM rounds WHERE id=?",game);
            requireRecord(q.row());
            auto route=savedRoute(q.num(4));
            string description="Round #"+to_string(game)+"  "+q.text(1)+"  "+routeName(route);
            if(k=='X'||k=='D'){
                bool exclude=q.text(2)=="done";
                save({description+"  "+q.text(2)+" -> "+(k=='D'?"deleted":exclude?"excluded":"eligible"),
                    "Updates standings. No payments change."},k=='D'?"DELETE":"CONFIRM",[&]{
                    if(k=='D')exec("DELETE FROM rounds WHERE id=?",game);
                    else exec("UPDATE rounds SET status=? WHERE id=?",string(exclude?"excluded":"done"),game);
                });continue;
            }
            Pines c=loadCourse(q.text(1));Round r(c,100);r.route=route;r.complete=true;
            std::istringstream in(q.text(0));
            for(int i=0;i<18;++i){
                auto& h=r.scores[i];
                requireRecord(bool(in>>h.swings>>h.penalties>>h.holed));
                if(r.includes(i))requireRecord(h.swings>=1&&h.swings<=10&&h.penalties>=0&&h.penalties<=h.swings&&h.finished());
                else requireRecord(!h.swings&&!h.penalties&&!h.holed);
            }
            Panel view;scorecard(view,r,name);view.band(22,0,80,7);
            view.label(22,4,11,"E Correct a hole    Enter  Back");
            if(k!='E'&&ui.show(view)!='E')continue;
            string hole=ui.input(description,"Hole to correct ("+to_string(firstHole(route)+1)+"-"+to_string(afterLast(route))+")",2);if(hole.empty())continue;
            int n=int(number(hole,18,"hole"));
            if(!r.includes(n-1)){ui.notice("That hole is outside this round.");continue;}
            auto& h=r.scores[n-1];
            string a=ui.input(description,"Swings excluding penalties (1-10)",2);if(a.empty())continue;
            string b=ui.input(description,"Penalties (0 to number of swings)",2);if(b.empty())continue;
            int strokes=number(a,10,"swings"),pen=number(b,strokes,"penalties");
            if(!strokes||strokes+pen>10){ui.notice("Use 1 to 10 total strokes.");continue;}
            string diff="Hole "+hole+" swings + penalties    "+to_string(h.swings)+" + "+to_string(h.penalties)+" -> "+a+" + "+b;
            h={strokes,pen,strokes+pen<10};
            int total=0,rev=0;for(auto& sc:r.scores){total+=sc.strokes();rev+=sc.swings;}
            save({description,diff,"Score "+q.text(3)+" -> "+to_string(total)+". Standings update. No payout."},"EDIT",[&]{
                exec("UPDATE rounds SET card=?,total=?,relative=?,rev=? WHERE id=?",cardText(r),total,r.relative(),rev,game);
            });
        }
    }
    void reset(){
        Lines actions={"Restore starting balance","Reset statistics and remove completed scores","Remove from course standings",
                       "Abandon unfinished round (no refund)","Restore today's allowance","Reset name and color preferences"};
        unsigned mask=0;
        for(int pos=0;;){
            Lines rows;for(unsigned i=0;i<actions.size();i++)rows.push_back(string(mask&(1u<<i)?"[x] ":"[ ] ")+actions[i]);
            int k=ui.pick("Reset golfer",rows,pos,"Space Toggle   A All   N None   Enter Review   Q Cancel",who());
            if(k==27||k=='Q')return;
            if(k==' ')mask^=1u<<pos;
            if(k=='A')mask=63;
            if(k=='N')mask=0;
            if(k!=13||!mask)continue;
            Lines changes;
            for(unsigned i=0;i<actions.size();i++)if(mask&(1u<<i))changes.push_back(actions[i]);
            if(mask&1)changes.push_back("$"+to_string(balance())+" -> $"+to_string(office.cfg.rules.initial));
            if(save(changes,"RESET",[&]{
                if(mask&1)money(office.cfg.rules.initial,"Balance reset");
                if(mask&2)exec("UPDATE rounds SET status='reset' WHERE player=? AND status IN ('done','excluded')",id);
                if(mask&4)exec("UPDATE rounds SET status='excluded' WHERE player=? AND status='done'",id);
                if(mask&8)exec("UPDATE rounds SET status='abandoned' WHERE player=? AND status='open'",id);
                if(mask&16)allowance(true);
                if(mask&32)exec("UPDATE players SET enhanced=3,use_real=-1 WHERE id=?",id);
            }))return;
        }
    }
    void golferMenu(){
        for(;;){
            Statement q(db,"SELECT name,cash,(SELECT count(*) FROM rounds WHERE player=? AND status IN ('done','excluded')),"
                           "(SELECT max(updated) FROM rounds WHERE player=?) FROM players WHERE id=?",id,id,id);
            if(!q.row())return;
            name=display(q.text(0));
            auto p=ui.page("Golfer editor","Q  Golfer list");
            p.label(4,4,10,who());
            p.label(5,4,7,"Balance $"+q.text(1)+"    Rounds "+q.text(2)+"    Last "+q.text(3));
            p.label(8,4,11,"I  Identity and preferences");p.label(8,43,11,"F  Finances");
            p.label(10,4,11,"S  Statistics");p.label(10,43,11,"C  Course records");
            p.label(12,4,11,"U  Unfinished round");p.label(12,43,11,"L  Daily play limits");
            p.label(16,4,12,"R  Reset golfer");p.label(16,43,12,"D  Delete golfer");
            int k=ui.show(p);
            if(k=='Q'||k==27)return;
            try{
                if(k=='I')identity();
                if(k=='F')finance();
                if(k=='U')recovery();
                if(k=='L')allowance();
                if(k=='R')reset();
                if(k=='S'){
                    Records reader(db,id);
                    auto stats=ui.page("Statistics","V  Completed scorecards     Enter  Back");
                    stats.label(4,4,10,who());stats.label(6,4,14,"Course                Length        Rounds   Best    Aces    Strokes");
                    int y=8;
                    for(auto& spec:catalog)for(auto route:{RoundLength::All,RoundLength::Front,RoundLength::Back}){
                        auto h=reader.stats(spec.code,route);
                        stats.label(y++,4,route==RoundLength::All?15:7,pad(spec.title,22)+pad(routeName(route),14)+
                            pad(to_string(h.rounds),9)+pad(h.rounds?to_string(h.best):"-",8)+pad(to_string(h.aces),8)+to_string(h.strokes));
                    }
                    if(ui.show(stats)=='V')cards();
                }
                if(k=='C')cards();
                if(k=='D'&&save({"Delete golfer and all rounds, including any open wager.",
                   "Current balance $"+q.text(1)+". Standings will be recalculated."},"DELETE",[&]{
                    for(auto table:{"rounds","allowance","profiles","daily_extra"})
                        exec(("DELETE FROM "+string(table)+" WHERE player=?").c_str(),id);
                    exec("UPDATE ledger SET player=NULL WHERE player=?",id);
                    exec("INSERT INTO retired VALUES(?)",id);
                    exec("DELETE FROM players WHERE id=?",id);
                }))return;
            }catch(const std::exception& e){ui.notice(e.what());}
        }
    }
    void list(){
        string search;
        int pos=0,sort=0,focus=0;
        const string sorts[]={"name","balance","rounds","last played"};
        const string orders[]={db.pg?"lower(p.name)":"p.name COLLATE NOCASE","cash DESC","n DESC",db.pg?"last DESC NULLS LAST":"last DESC"};
        for(;;){
            Lines rows;std::vector<int> ids;
            string sql="SELECT p.id,p.name,p.account,p.cash,count(CASE WHEN status IN ('done','excluded') THEN 1 END) n,"
                "max(r.updated) last,alias,real FROM players p LEFT JOIN profiles f ON p.id=f.player "
                "LEFT JOIN rounds r ON p.id=r.player GROUP BY p.id,f.alias,f.real ORDER BY "+orders[sort]+",p.id";
            Statement q(db,sql.c_str());
            while(q.row()){
                auto key=display(q.text(2));
                if(upper(display(q.text(1))+" "+key+" "+display(q.text(6))+" "+display(q.text(7))).find(search)==string::npos)continue;
                if(focus==q.num())pos=int(ids.size());
                ids.push_back(q.num());
                auto date=q.text(5);
                rows.push_back(golferRow(display(q.text(1)),dollars(q.text(3)),q.text(4),
                    date.empty()?"Never":date.substr(0,10)));
            }
            focus=0;
            int k=ui.pick(string(local?"Local":"Board")+" golfers  /  "+sorts[sort],rows,pos,
                "Enter Edit    F Find    S Sort    Q Back     "+search,golferRow("Golfer","Balance","Rounds","Last Played"));
            if(k=='Q'||k==27)return;
            if(k=='F'){search=upper(ui.input("Find golfer","Name or account ID. Enter clears the filter."));pos=0;}
            if(k=='S'){sort=(sort+1)%4;pos=0;}
            if(k==13&&!ids.empty()){focus=id=ids[pos];golferMenu();}
        }
    }
};

// A snapshot is published only when complete.txt exists. Keep board and
// local saves separate and never follow a junction to a different store.
struct RestoreItem {
    fs::path dir;
    string kind,stamp;
    bool local;
    string scope()const{return local?"Local":"Board";}
    string file()const{return local?"local.sqlite3":"board.sqlite3";}
    string row()const{
        return pad(scope(),10)+pad(kind,11)+stamp.substr(0,10)+"   "+
            stamp.substr(11,2)+":"+stamp.substr(13,2)+":"+stamp.substr(15,2)+"   "+stamp.substr(18);
    }
};
bool plainPath(const fs::path& p,bool directory=false){
#ifdef _WIN32
    DWORD attr=GetFileAttributesW(p.c_str());
    return attr!=INVALID_FILE_ATTRIBUTES&&!(attr&FILE_ATTRIBUTE_REPARSE_POINT)&&
           bool(attr&FILE_ATTRIBUTE_DIRECTORY)==directory;
#else
    auto type=fs::symlink_status(p);
    return directory?fs::is_directory(type):fs::is_regular_file(type);
#endif
}
bool validSet(const RestoreItem& item){
    auto dir=item.dir;
    return plainPath(dir.parent_path(),true)&&plainPath(dir,true)&&
           plainPath(dir/"complete.txt")&&lineOf(dir/"complete.txt")=="BBSGolf32 "+item.kind&&
           (plainPath(dir/iniName)||plainPath(dir/"BBSGOLF32.ini"))&&plainPath(dir/item.file());
}
std::vector<RestoreItem> restoreChoices(const Office& office){
    std::vector<RestoreItem> items;
    for(string kind:{"daily","manual","safety"}){
        auto base=office.cfg.backups/kind;
        if(!plainPath(base,true))continue;
        for(auto& entry:fs::directory_iterator(base)){
            auto name=entry.path().filename().string();
            if(!name.starts_with("golf-"))continue;
            auto stamp=name.substr(5);
            if(stamp.size()<19||stamp.size()>52||stamp[4]!='-'||stamp[7]!='-'||
               stamp[10]!='_'||stamp[17]!='-'||stamp.find_first_not_of("0123456789-_")!=string::npos)continue;
            for(bool local:{false,true}){
                RestoreItem item{entry.path(),kind,stamp,local};
                if(validSet(item))items.push_back(item);
            }
        }
    }
    std::stable_sort(items.begin(),items.end(),[](auto& a,auto& b){return a.stamp>b.stamp;});
    return items;
}
void verifyRestore(Database& src){
    src.verify();
    auto schema=src.one("PRAGMA user_version");
    if(schema!="3"&&schema!="4")fail("Unsupported restore version. See SYSOP.txt.");
    src.exec("SELECT player,day,starts,seconds FROM allowance LIMIT 0");
    if(src.one("SELECT count(*) FROM sqlite_schema WHERE type='table' AND name='profiles'")=="1")
        src.exec("SELECT player,alias,real FROM profiles LIMIT 0");
    if(src.one("SELECT count(*) FROM sqlite_schema WHERE type='table' AND name='ledger'")=="1")
        src.exec("SELECT player,stamp,reason,delta,balance FROM ledger LIMIT 0");
    if(src.one("SELECT count(*) FROM sqlite_schema WHERE type='table' AND name='daily_extra'")=="1")
        src.exec("SELECT player,day,rounds,seconds FROM daily_extra LIMIT 0");
    if(src.one("SELECT count(*) FROM sqlite_schema WHERE type='table' AND name='retired'")=="1")
        src.exec("SELECT id FROM retired LIMIT 0");
    src.exec("SELECT rev,hole,x,y,lie,wind,mph,rng,card,total,relative,updated FROM rounds LIMIT 0");
    if(src.one("SELECT count(*) FROM sqlite_schema WHERE type='table' AND name IN "
               "('players','rounds','allowance')")!="3"||
       src.one("SELECT count(*) FROM sqlite_schema WHERE type='trigger'")!="0")
        fail("Unexpected database layout. Restore cancelled.");
}
void installSnapshot(Database& src,const fs::path& target){
    // The SQLite backup API commits the destination as a single transaction.
    // An incomplete transfer rolls back when sqlite3_backup_finish runs.
    Database dst(target,true);
    dst.exec("PRAGMA synchronous=FULL");
    src.copyTo(dst.db);
}
void restore(UI& ui,Office& office){
    auto items=restoreChoices(office);
    if(items.empty()){ui.notice("No completed database backups found.");return;}
    Lines rows;
    for(auto& item:items)rows.push_back(item.row());
    int pos=0;
    for(;;){
        int k=ui.pick("Restore backup",rows,pos,"Enter  Verify and review      Q  Back",
                      "Store     Type       Date         Time       Backup ID");
        if(k==27||k=='Q')return;
        if(k==13)break;
    }
    const auto& item=items[pos];
    auto from=item.dir/item.file();
    auto folder=item.local?office.root/"local":office.cfg.data;
    auto to=folder/"golf.sqlite3";
    if(!validSet(item))fail("Backup is no longer available.");
    std::ifstream marker(item.dir/"complete.txt");
    string tag,build;
    std::getline(marker,tag);std::getline(marker,build);
    if(tag.ends_with('\r'))tag.pop_back();
    if(build.ends_with('\r'))build.pop_back();
    if(tag!="BBSGolf32 "+item.kind||(build!=version&&build!="v3.1-rc10"&&build!="v3.1-rc9"&&build!="v3.1-rc8"&&build!="v3.1-rc7"&&build!="v3.1-rc6"&&build!="v3.1-rc5"&&build!="v3.1-rc4"&&build!="v3.1-rc3"&&build!="v3.1-rc2"&&build!="v3.1-rc1"&&build!="v3.1b"&&build!="v3.0b"&&build!="v3.0b-rc27"&&build!="v3.0b-rc26"&&build!="v3.0b-rc25"&&build!="v3.0b-rc24"&&build!="v3.0b-rc23"&&build!="v3.0b-rc22"))
        fail("Unsupported backup marker. Use a v3.1, v3.1 RC1 to RC10, v3.1b, v3.0b or v3.0b RC22 to RC27 backup.");
    for(string ext:{"-journal","-wal","-shm"})
        if(fs::exists(item.dir/(item.file()+ext)))fail("Backup has extra journal files. Choose a standalone copy.");
    bool existing=fs::exists(to);
    if(existing&&(!plainPath(to)||fs::equivalent(from,to)||fs::hard_link_count(to)!=1))fail("Unsafe restore destination.");
    Database src(from);
    src.exec("BEGIN"); // Keep the reviewed source snapshot through confirmation.
    verifyRestore(src);
    auto label=item.kind+"/"+item.dir.filename().string();
    auto count=src.one("SELECT count(*) FROM players");
    if(!ui.confirm({"Restore "+item.scope()+" golfers",item.row(),"",
         "Verified backup with "+count+" golfer(s).",
         existing?"This replaces ALL "+item.scope()+" golfers, balances, rounds and scores.":
                  "This creates the missing "+item.scope()+" golfer database.",
         "Changes since this backup will be lost for this store.",
         "The other store and current INI will stay unchanged.",
         "A verified safety backup will be made first."},"RESTORE"))return;
    if(fs::exists(to)!=existing)fail("Destination changed. Start again.");
    auto safety=office.snapshot("safety",office.pg!=nullptr);
    string detail=item.scope()+" from "+label+" safety "+safety.filename().string();
    office.log("Restore requested "+detail);
    if(existing){
        auto prior=safety/item.file();
        Database original(prior);
        original.verify();
        installSnapshot(src,to);
        try{
            Database restored(to);
            verifyRestore(restored);
        }catch(...){
            office.report("Restore check failed "+detail);
            try{
                installSnapshot(original,to);
                Database(to).verify();
            }catch(...){fail("Rollback failed. Keep the door offline. Recover from "+safety.string());}
            fail("Restore check failed. Original data restored.");
        }
    }else{
        fs::create_directories(folder);
        for(string ext:{"-journal","-wal","-shm"})
            if(fs::exists(folder/("golf.sqlite3"+ext)))fail("Old journal found. See offline recovery in SYSOP.txt.");
        auto temp=folder/("restore-"+uniqueName()+".tmp");
        src.saveNew(temp);
        try{
            Database staged(temp);
            verifyRestore(staged);
        }catch(...){fs::remove(temp);throw;}
#ifdef _WIN32
        if(!MoveFileExW(temp.c_str(),to.c_str(),MOVEFILE_WRITE_THROUGH)){
#else
        if(!publish(temp,to,false)){
#endif
            fs::remove(temp);fail("Cannot publish restored database.");
        }
        Database check(to);
        verifyRestore(check);
    }
    office.report("Restore verified "+detail);
    ui.notice(item.scope()+" database restored and verified. Safety copy: "+safety.string());
}

void restoreShared(UI& ui,Office& office){
    auto& pg=*office.pg;
    auto sets=pg.query("SELECT id,kind,to_char(stamp,'YYYY-MM-DD HH24:MI:SS'),jsonb_array_length(content->'players') FROM snapshots ORDER BY id DESC");
    Lines rows,ids;
    while(sets.next()){
        ids.push_back(sets.get());
        rows.push_back(sets.get(2)+"   "+sets.get(1)+"   #"+sets.get()+"   "+sets.get(3)+" golfers");
    }
    if(rows.empty()){ui.notice("No PostgreSQL backups yet.");return;}
    int pos=0;
    int k=ui.pick("PostgreSQL backups",rows,pos,"Enter  Verify and review      Q  Back");
    if(k=='Q'||k==27)return;
    auto id=ids.at(pos);
    if(pg.one("SELECT digest=sha256(convert_to(content::text,'UTF8')) FROM snapshots WHERE id=$1",{id})!="t")
        fail("Backup damaged. Restore canceled.");
    if(!ui.confirm({"Restore PostgreSQL #"+id,rows.at(pos),"Replaces all shared golfers, rounds, scores and balances.",
                    "A verified safety backup will be made first."},"RESTORE"))return;
    auto safety=office.snapshot("safety");
    pg.restore(id);
    office.report("PostgreSQL restore #"+id+" safety "+safety.string());
    ui.notice("Board database restored and verified. Safety copy: "+safety.string());
}
void networkStatus(UI& ui,Office& office){
    auto& cfg=office.cfg.network;
    for(;;){
        auto p=ui.page("Network Status","Q  Back");
        p.label(4,4,11,(cfg.live()?"Live A-Net    ":"Loopback      ")+cfg.hub);
        p.label(5,4,7,"BBSName       "+cfg.bbs);
        if(!cfg.ready()||office.cfg.postgres){
            p.label(8,4,14,office.cfg.postgres?"Networking requires SQLite.":"Set Enabled=Yes and BBSName in [Network].");
            ui.show(p);return;
        }
        net::Store state(cfg.folder(office.cfg.data));
        auto registered=state.meta("registered");
        p.label(6,4,7,"Registered    "+(registered.empty()?"Pending":registered));
        p.label(8,4,11,"Last success  "+state.meta("last"));
        p.label(9,4,7,state.meta("message").substr(0,70));
        p.label(11,4,14,"Pending "+state.count("pending"));
        p.label(11,24,10,"Confirmed "+state.count("confirmed"));
        p.label(11,47,12,"Rejected "+state.count("rejected"));
        p.label(13,4,7,"Recent rejections");
        Statement q(state.db,"SELECT mode,reason FROM events WHERE status='rejected' ORDER BY earned DESC LIMIT 3");
        int y=14;
        while(q.row())p.label(y++,4,12,(q.text(0)+"  "+q.text(1)).substr(0,70));
        p.label(17,4,7,"New finishes only. No past course scores will upload.");
        p.label(18,4,11,"S  Sync now     I  Import BBS key from golf-import.json");
        p.label(19,4,11,"R  Retry rejected scores still eligible");
        int k=ui.show(p);
        if(k==27||k=='Q')return;
        if(k=='R'){
            if(ui.input("Retry rejected","Type RETRY to submit eligible rejected events again.",5)!="RETRY")continue;
            state.run("UPDATE events SET status='pending',reason='' WHERE status='rejected' AND (day='' OR day=?)",net::utc(std::time(nullptr),true));
        }
        if(k=='I'&&ui.input("Import BBS key","Type IMPORT to enable Golf for this BBS.",6)!="IMPORT")continue;
        if(k=='S'||k=='I'||k=='R'){
            net::sync(office,false,k=='I');
            ui.notice("Network sync    "+state.meta("message"));
        }
    }
}

void home(UI& ui,Office& office){
    for(;;){
        auto p=ui.page("Sysop editor",office.pg?"Q  Close editor and release shared lock":"Q  Close editor and release maint.loc");
        p.label(4,4,14,"Exclusive access   /   Callers wait while this editor is open.");
        p.label(7,40,11,"N   Network Status");
        p.label(7,4,10,"G   Board golfers");p.label(9,4,10,"L   Local test golfers");
        p.label(11,4,11,"B   Create manual backup");p.label(12,4,11,"R   Restore backup");
        p.label(13,4,11,"C   Board course standings");
        p.label(15,4,7,"Last maintenance   "+(office.pg?office.pg->one("SELECT coalesce(last_day::text,'Pending') FROM settings"):lineOf(office.stamp())));
        p.label(17,4,7,"Data   "+(office.pg?"PostgreSQL "+office.cfg.service:office.cfg.data.string()));
        int k=ui.show(p);
        if(k==27||k=='Q')return;
        try{
            if(k=='N')networkStatus(ui,office);
            if(k=='R'){if(office.pg)restoreShared(ui,office);else restore(ui,office);}
            if(k=='B')ui.notice("Verified manual backup: "+office.snapshot("manual").string());
            if(k=='L'||k=='G'||k=='C'){
                if((k=='L'||!office.pg)&&!fs::exists((k=='L'?office.root/"local":office.cfg.data)/"golf.sqlite3"))
                    ui.notice("No golfers here yet. Play a session first.");
                else if(k=='C')Editor(office,ui,false).leaderboard();
                else Editor(office,ui,k=='L').list();
            }
        }catch(const std::exception& e){office.report("Editor error: "+string(e.what()));ui.notice(e.what());}
    }
}
} // desk
int tools(const fs::path& root,const string& mode){
    if(mode=="--check"||mode=="--maint"||mode=="--editor")
#ifdef _WIN32
        desk::clearViewport(GetStdHandle(STD_OUTPUT_HANDLE));
#else
        desk::clearViewport();
#endif
    if(mode=="--check")return Checks(root).print();
    if(mode=="menu"){
        desk::UI ui;
        for(;;){
            auto p=ui.page("Local menu","Q  Quit");
            p.label(5,5,10,"P   Play locally");p.label(7,5,11,"M   Sysop editor");
            p.label(9,5,11,"C   Check installation");p.label(11,5,11,"H   Command-line help");
            p.label(16,5,7,"Board and local golfer data stay separate.");
            int k=ui.show(p);
            if(k=='Q'||k==27)return 0;
            if(k=='P')return playLocal;
            if(k=='C'||k=='H'){
                auto detail=ui.page(k=='C'?"Installation check":"Command-line help");
                int y=3;
                if(k=='C'){
                    Checks check(root);
                    for(auto& [attr,text]:check.lines){
                        for(size_t i=0;i<text.size()&&y<20;i+=74)detail.label(y++,3,attr,text.substr(i,74));
                    }
                    detail.label(20,3,15,check.summary());
                }else{
                    std::istringstream words(usage);
                    for(string s;std::getline(words,s);)detail.label(y++,3,15,s);
                }
                ui.show(detail);
            }
            if(k=='M'){
                ui.first=true;
                try{if(tools(root,"--editor")==3)ui.notice("Game in use. Wait for all golfers to leave.");}
                catch(const std::exception& ex){ui.notice(ex.what());}
                ui.first=true;
            }
        }
    }
    Settings cfg;
    ensureConfig(root);readSpeed(root/iniName,cfg);validatePaths(root,cfg);
    std::unique_ptr<Pg> pg;
    if(cfg.postgres){
        pg=std::make_unique<Pg>(cfg.service);
        openBoard(*pg,cfg);
        if(!pg->gate(true)){std::cout<<"Exclusive access unavailable. Close all shared games and editors.\n";return 3;}
    }
    Office office(root,cfg,pg.get());
    Gate lock(office.lock());
    if(!lock.acquire(true)){
        office.report(mode+" busy");office.busy();return 3;
    }
    if(mode=="--maint"){
        try{
            if(!office.due())std::cout<<"Maintenance already complete today.\n";
            else{office.maintain();std::cout<<"Daily maintenance complete.\n";}
        }catch(...){office.report("Scheduled maintenance failed");throw;}
        return 0;
    }
    desk::UI ui;
    office.log("Local editor opened");
    desk::home(ui,office);
    office.report("Local editor closed");
    return 0;
}
