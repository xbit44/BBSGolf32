#pragma once
#include <deque>
namespace golf {
// 0/1 are the original SQLite and PostgreSQL values. Store Auto as a
// preference, never as the result for this particular connection.
enum ColorMode { Classic, Xterm, TrueColor, Automatic, Graphics };
inline const char* colorName(int c){
    switch(c){
    case Classic:return "Classic 16";
    case Xterm:return "XTerm 256";
    case Graphics:return "APC (HD)";
    case TrueColor:return "TrueColor 24-bit";
    default:return "Auto";
    }
}
struct Display {
    int choice=Automatic;
    bool unicode=false,simple=true;
    void step(int direction,bool capable=false){
        constexpr int order[]={Classic,Xterm,TrueColor,Graphics,Automatic};
        int i=int(std::find(order,order+5,choice)-order);
        do{i=(i+direction+5)%5;}while(order[i]==Graphics&&!capable);
        choice=order[i];
    }
};
struct Terminal {
    string name="Unknown";
    int detected=Classic;
    bool utf8=false,consoleOnly=false,audio=false;
    std::set<string> audioCache;
    bool hd=false;
    std::set<string> images;
    bool graphical(int choice)const{return hd&&(choice==Automatic||choice==Graphics);}
    int resolve(int choice)const{
        return consoleOnly?Classic:(choice==Automatic||choice==Graphics)?detected:choice;
    }
    bool untested(int choice)const{return choice==Graphics?!hd:choice!=Automatic&&choice>detected;}
    string label(int choice)const{
        if(choice==Graphics&&!hd)return string(colorName(detected))+" *";
        if(choice!=Automatic)return colorName(choice);
        if(hd)return "Auto APC (HD)";
        return "Auto ("+string(colorName(detected))+")";
    }
    // Keep the existing 21-cell footer. The full name is in Display Options.
    string compact(int choice)const{
        if(hd&&choice==Automatic)return label(choice);
        if(choice==Automatic&&detected==TrueColor)return "Auto (TrueColor)";
        return label(choice);
    }
};

class Reports {
    using Event=od::event;
    std::deque<Event> keys;
    string pending;
    bool discard=false;
    Clock::time_point expires{};
    static bool digits(string_view v){
        return !v.empty()&&v.size()<=7&&v.find_first_not_of("0123456789")==string_view::npos;
    }
    static bool params(string_view v){
        while(true){
            auto i=v.find(';');
            if(!digits(v.substr(0,i)))return false;
            if(i==v.npos)return true;
            v.remove_prefix(i+1);
        }
    }
    // Only display known identifiers. Never paint arbitrary terminal input.
    static void identify(Terminal& term,string_view identity){
        struct Known{const char* id;const char* name;int depth;};
        static constexpr Known names[]={
            {"XTerm","XTerm",TrueColor},{"xterm","xterm",Xterm},
            {"Windows Terminal","Windows Terminal",TrueColor},{"WezTerm","WezTerm",TrueColor},
            {"iTerm2","iTerm2",TrueColor},{"Alacritty","Alacritty",TrueColor},
            {"kitty","kitty",TrueColor},{"Konsole","Konsole",TrueColor},
            {"mintty","mintty",TrueColor},{"foot","foot",TrueColor},
            {"Ghostty","Ghostty",TrueColor},{"ghostty","Ghostty",TrueColor},
            {"PuTTY","PuTTY",Xterm},{"tmux","tmux",TrueColor}};
        for(auto& k:names)if(identity.starts_with(k.id)){
            term.name=k.name;term.detected=k.depth;return;
        }
    }
    // OpenDoors' function-key decoder is for short key sequences. Terminal
    // reports can be much longer and can arrive late. Read their bytes
    // through OpenDoors' raw transport, including after the login deadline.
    // Only single-byte ASCII commands and the supported key events reach play.
    void put(od::key value){
        if(keys.size()<64)keys.push_back({value,od::origin::remote});
    }
    bool scan=false,afterCR=false;
    void expire(){
        if(!pending.empty()&&Clock::now()>=expires){
            if(pending.size()==1)put(U'\x1b');
            pending.clear();discard=false;
        }
    }
    string accept(unsigned char b){
        char c=char(b);
        if(pending.empty()){
            if(scan){
                scan=false;
                if(b==72||b==75||b==77||b==80)put(od::extended_key(b));
            }else if(!b)scan=true;
            else if(b==27){pending+=c;expires=Clock::now()+250ms;}
            else if(b<128)put(char32_t(b));
            return {};
        }
        if(pending.size()==1){
            if(c!='['&&c!='P'&&c!='O'&&c!='_'&&c!=']'){
                put(U'\x1b');pending.clear();return accept(b);
            }
            pending+=c;expires=Clock::now()+1s;return {};
        }
        bool control=pending[1]=='P'||pending[1]=='_'||pending[1]==']';
        bool done=control?((pending.back()==27&&c=='\\')||b==7):(b>=0x40&&b<=0x7e);
        if(pending.size()<(pending[1]=='_'?16384u:192u))pending+=c;
        else{discard=true;pending.back()=c;}
        if(!done)return {};
        string reply;
        if(!discard)reply.swap(pending);
        pending.clear();discard=false;
        if(reply.size()==3&&(reply[1]=='['||reply[1]=='O')){
            using K=od::extended_key;
            static constexpr K arrows[]={K::up,K::down,K::right,K::left};
            if(c>='A'&&c<='D')put(arrows[c-'A']);
            if(reply[1]=='O'&&c>='p'&&c<='y')put(char32_t('0'+c-'p'));
            if(reply[1]=='O'&&c=='M')put(U'\r');
        }
        return reply;
    }
    std::optional<unsigned char> get(od::door& d,Ms wait){
        std::byte byte{};
        try{
            if(d.read_raw(std::span<std::byte>(&byte,1),wait))return std::to_integer<unsigned char>(byte);
        }catch(const od::error& ex){
            if(ex.code()==od::errc::unsupported){
                if(auto e=d.poll_event())keys.push_back(*e); // operator input
            }else if(ex.code()!=od::errc::timeout)throw;
        }
        return {};
    }
public:
    void clear(od::door& d){
        keys.clear();pending.clear();scan=discard=afterCR=false;d.clear_input();
    }
    bool ready(od::door& d){
        expire();return !keys.empty()||d.key_pending();
    }
    std::optional<Event> read(od::door& d,bool foldEnter=false){
        if(d.connection()==od::connection::local)return d.read_event_for(600ms);
        // Some callers send CR/LF or CR/NUL for one Enter. Options must
        // toggle once, even if the two bytes arrive in different reads.
        if(keys.empty()){
            if(auto c=get(d,0ms)){
                if(afterCR&&!*c){afterCR=false;return {};}
                accept(*c);
            }
        }
        if(keys.empty())return {};
        auto e=keys.front();keys.pop_front();
        auto ch=std::get_if<char32_t>(&e.value);
        bool lineEnd=afterCR&&ch&&*ch==U'\n';
        afterCR=foldEnter&&ch&&*ch==U'\r';
        if(lineEnd)return {};
        return e;
    }
    // Cache replies are terminal input, never key strokes or paths.
    static bool parseImages(string_view reply,Terminal& term){
        constexpr string_view header="\x1b_SyncTERM:C;L\n";
        if(!reply.starts_with(header)||!reply.ends_with("\x1b\\"))return false;
        reply.remove_prefix(header.size());reply.remove_suffix(2);
        while(!reply.empty()){
            auto end=reply.find('\n');
            if(end==reply.npos)return false;
            auto row=reply.substr(0,end);reply.remove_prefix(end+1);
            if(row.empty())continue;
            if(row.size()!=57||!row.starts_with("bg4_")||row.substr(20,5)!=".ppm\t"||
               row.substr(4,16).find_first_not_of("0123456789abcdef")!=row.npos||
               row.substr(25).find_first_not_of("0123456789ABCDEFabcdef")!=row.npos)return false;
            if(term.images.size()<1024)term.images.emplace(upper(string(row)));
        }
        return true;
    }
    // One exact-name listing per unseen picture. Even hundreds of cached
    // green views must never cause an oversized reply at login.
    bool imageReply(od::door& d,Terminal& term,const string& stamp,bool afterStore){
        auto until=Clock::now()+(afterStore?3500ms:1000ms);
        while(Clock::now()<until){
            auto byte=get(d,50ms);
            if(!byte)continue;
            auto report=accept(*byte);
            if(parseImages(report,term))return !afterStore||term.images.contains(stamp);
        }
        return false;
    }
    void detect(od::door& d,Terminal& term,bool audioAllowed=true){
        bool pixels=false,modern=false,cell=false,raster=false,otherCell=false;
        enum Stage { Primary, CTerm, Secondary, Audio, Cache } stage=Primary;
        auto end=Clock::now()+1s;
        auto ask=[&](string_view query){d.write_encoded(query,od::destination::remote);};
        ask("\x1b[c");
        while(Clock::now()<end&&keys.size()<60){
            auto left=std::chrono::duration_cast<Ms>(end-Clock::now());
            if(left<=0ms)break;
            auto e=get(d,left);
            if(!e||Clock::now()>=end){if(e)accept(*e);break;}
            auto reply=accept(*e);
            string_view r=reply;
            if(pixels&&r.starts_with("\x1b[=3;")&&r.ends_with("n")){
                cell=r=="\x1b[=3;16;8n";otherCell=!cell;continue;
            }
            if(pixels&&r.starts_with("\x1b[6;")&&r.ends_with("t")){
                cell=r=="\x1b[6;16;8t";otherCell=!cell;continue;
            }
            if(pixels&&r.starts_with("\x1b[4;")&&r.ends_with("t")){
                raster=r=="\x1b[4;400;640t"||r=="\x1b[4;384;640t";continue;
            }
            if(pixels&&stage==CTerm&&parseImages(r,term)){
                term.hd=(cell||raster)&&!otherCell;
                if(!audioAllowed)break;
                stage=Audio;ask("\x1b_SyncTERM:Q;libsndfile\x1b\\");continue;
            }
            if(stage==Audio&&(r=="\x1b[=7;100;1n"||r=="\x1b[=7;100;0n")){
                if(r.ends_with("0n"))break;
                term.audio=true;stage=Cache;
                ask("\x1b_SyncTERM:C;L;bg31_*.wav\x1b\\");continue;
            }
            if(stage==Cache&&r.starts_with("\x1b_SyncTERM:C;L\n")){
                r.remove_prefix(r.find('\n')+1);
                while(r.starts_with("bg31_")){
                    auto endline=r.find('\n');
                    if(endline==string_view::npos)break;
                    auto row=r.substr(0,endline);
                    if(row.size()==58&&row.substr(21,5)==".wav\t"&&
                       row.substr(5,16).find_first_not_of("0123456789abcdef")==string_view::npos&&
                       row.substr(26).find_first_not_of("0123456789abcdefABCDEF")==string_view::npos)
                        term.audioCache.emplace(row.substr(0,25));
                    r.remove_prefix(endline+1);
                }
                break;
            }
            if(stage==Secondary&&r.starts_with("\x1bP>|")&&r.ends_with("\x1b\\")){
                identify(term,r.substr(4,r.size()-6));continue;
            }
            if(r.size()<5||!r.starts_with("\x1b[")||r.back()!='c')continue;
            auto v=r.substr(3,r.size()-4);
            if(!params(v))continue;
            if(stage==Primary&&r[2]=='='&&v.starts_with("67;84;101;114;109;")){
                term.name="SyncTERM / CTerm";
                auto id=v.substr(string_view("67;84;101;114;109;").size());
                auto sep=id.find(';');
                if(sep!=id.npos){
                    int major=0,minor=0;
                    std::from_chars(id.data(),id.data()+sep,major);
                    std::from_chars(id.data()+sep+1,id.data()+id.size(),minor);
                    modern=major>=2||(major==1&&minor>=329);
                }
                stage=CTerm;ask("\x1b[<c");
            }else if(stage==CTerm&&r[2]=='<'&&(v=="0"||v.starts_with("0;"))){
                // CTerm device attribute 6 indicates the extended palette.
                if((";"+string(v)+";").find(";6;")!=string::npos)term.detected=TrueColor;
                if(modern&&term.detected==TrueColor&&(";"+string(v)+";").find(";4;")!=string::npos){
                    pixels=true;
                    ask("\x1b[=3n\x1b[16t\x1b[14t\x1b_SyncTERM:C;L;bg4_probe.ppm\x1b\\");
                    continue;
                }
                if(!audioAllowed)break;
                stage=Audio;ask("\x1b_SyncTERM:Q;libsndfile\x1b\\");
            }else if(stage==Primary&&r[2]=='?'){
                stage=Secondary;ask("\x1b[>0q\x1b[>c");
            }else if(stage==Secondary&&r[2]=='>'&&v.find(';')!=v.npos){
                if(term.detected==Classic){
                    auto kind=v.substr(0,v.find(';'));
                    bool rgb=kind=="41"||kind=="65"||kind=="77"||kind=="84"||
                        v.starts_with("0;10;")||v.starts_with("0;95;")||v.starts_with("0;136;");
                    term.detected=rgb?TrueColor:Xterm;
                }
                break;
            }
        }
        expire();
    }
};
} // namespace golf
