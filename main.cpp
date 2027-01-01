// BBS Golf -- Saved rounds and practice.
#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS // getenv returns a borrowed pointer used before changing the environment.
#endif
#include <algorithm>
#include <bit>
#include <map>
#include <chrono>
#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <vector>
#include <variant>
#include <opendoors.hpp>
#include "round.hpp"
#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#include <wincrypt.h>
#include <bcrypt.h>
#else
#include <sys/stat.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <unistd.h>
#include <curl/curl.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>
#ifdef __FreeBSD__
#include <sys/param.h>
#include <sys/mount.h>
#include <sys/sysctl.h>
#else
#include <sys/vfs.h>
#endif
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <poll.h>
#include <termios.h>
#include <csignal>
#include <cstring>
#include <array>
#endif
#include "records.hpp"
#ifdef _WIN32
#include <conio.h>
#endif
#include <set>
#include <iomanip>
#include <ctime>
#include <random>
#include <functional>
#include "defaults.hpp"

namespace golf {
namespace fs = std::filesystem;
namespace od = opendoors;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;
using std::string;
using std::string_view;
constexpr auto version = "v3.1";
#ifdef _WIN32
constexpr auto iniName="BBSGOLF32.ini";
#define GOLF_PLATFORM "Windows x86"
#define GOLF_COMMAND "BBSGOLF32"
#else
constexpr auto iniName="bbsgolf32.ini";
#ifdef __FreeBSD__
#define GOLF_PLATFORM "FreeBSD amd64"
#else
#define GOLF_PLATFORM "Linux x64"
#endif
#define GOLF_COMMAND "bbsgolf32"
#endif
constexpr auto usage =
  "BBS Golf v3.1  |  " GOLF_PLATFORM "\n"
  "  " GOLF_COMMAND "              Local menu without a launch record\n"
  "  " GOLF_COMMAND " --check      Report installation status (read-only)\n"
  "  " GOLF_COMMAND " --check-hub  Read public standings only. No registration or scores.\n"
  "  " GOLF_COMMAND " --sync       Register, send new results and refresh standings\n"
  "  " GOLF_COMMAND " --import-net [file]  Enable Golf with an existing BBS key\n"
  "  " GOLF_COMMAND " --maint      Daily housekeeping, unattended\n"
  "  " GOLF_COMMAND " --editor     Local Sysop tools, exclusive access\n"
  "  " GOLF_COMMAND " --local\n"
  "  " GOLF_COMMAND " --drop FILE-OR-NODE-DIRECTORY\n"
  "  " GOLF_COMMAND " --help | --version\n"
  "Socket doors: DOORDROP.INI, DOOR32.SYS or BBSDEV.DRP.\n"
  "A launcher may set DOORDROP_INI or BBSDEV_DRP.\n"
  "M opens Display and Sound Options. 16, XTerm 256, TrueColor, APC (HD) or Auto.\n"
  "1 Colors   2 Unicode   3 Effects   4 Music   T Test effects   O All off\n"
  "In options, Enter changes the highlighted setting, S saves and Esc cancels.\n"
  "In Test Effects, Enter or Space plays a sample. Z mutes on the course.\n"
  "Four courses. Front nine, back nine, all 18 or practice. Automatic stroke saves.\n";

[[noreturn]] void fail(string reason) { throw std::runtime_error(reason); }
string upper(string s) {
    for (char& c:s) if (c>='a' && c<='z') c=char(c-'a'+'A');
    return s;
}
unsigned number(string_view s, unsigned limit, const char* label) {
    unsigned v{};
    auto [end,ec]=std::from_chars(s.data(),s.data()+s.size(),v);
    if(ec!=std::errc{} || end!=s.data()+s.size() || v>limit)
        fail(string("Invalid ")+label+". Check your launcher.");
    return v;
}
struct Launch {
    string source, path;
    bool local=false;
    bool drp=false;
    int legacyNode=0;
    string id,alias,real;
    bool localUtf8=false;
    string session,accountSource;
};
#include "doordrop.hpp"
int dorNode(string_view name) {
    if(name.size()!=12 || !name.starts_with("DORINFO") || !name.ends_with(".DEF")) return 0;
    char id=name[7];
    if(id>='1' && id<='9') return id-'0';
    if(id=='0') return 10;
    return id>='A' && id<='Z' ? id-'A'+10 : 0;
}
Launch options(int argc, char** argv) {
    if(argc==2 && string_view(argv[1])=="--local") return {"Local console","",true};
    const char* env=std::getenv("BBSDEV_DRP");
    const char* ini=std::getenv("DOORDROP_INI");
    if(ini && env)fail("Conflicting BBSDEV_DRP and DOORDROP_INI launcher variables.");
    if(ini)env=ini;
    const bool hasEnv=env && *env;
    bool explicitDrop=argc==3 && string_view(argv[1])=="--drop";
    if(!explicitDrop && !(argc==1 && hasEnv)) fail(usage);
    if(explicitDrop && !*argv[2]) fail("Empty --drop path.");
    fs::path file=fs::absolute(explicitDrop ? argv[2] : env).lexically_normal();
    if(fs::is_directory(file)) {
        if(hasEnv){
            auto supplied=fs::absolute(env).lexically_normal();
            if(!fs::equivalent(file,supplied.parent_path()))fail("Launch directory and environment disagree.");
            file=supplied;
        }
    }
    if(fs::is_directory(file)) {
        if(hasEnv)fail("Launcher environment requires a file path.");
        const auto dir=file;
        file.clear();
        for(const auto* name:{"BBSDEV.DRP","DOOR32.SYS","DOORDROP.INI","DOOR.SYS"}) {
            for(auto& e:fs::directory_iterator(dir)){
                if(upper(e.path().filename().string())!=name||!e.is_regular_file())continue;
                if(!file.empty())fail("Duplicate drop filenames. Pass an exact path.");
                file=e.path();
            }
            if(!file.empty())break;
        }
        if(file.empty()) {
            for(const auto& entry:fs::directory_iterator(dir)) {
                if(!dorNode(upper(entry.path().filename().string())) || !entry.is_regular_file()) continue;
                if(!file.empty()) fail("Multiple DORINFO records. Pass the exact filename.");
                file=entry.path();
            }
        }
        if(file.empty()) fail("No supported drop file found in this node directory.");
    }
    if(!fs::is_regular_file(file) || fs::file_size(file)>65536)
        fail("Drop file missing, unreadable or too large.");
    if(explicitDrop && hasEnv && !fs::equivalent(file,env))
        fail("The launcher and --drop select different launch records.");
    string name=upper(file.filename().string());
    string path=file.string();
#ifdef _WIN32
    if(!std::all_of(path.begin(),path.end(),[](unsigned char c){return c>=32 && c<127;}))
        fail("Use an ASCII drop-file path with this Windows SDK.");
#endif
    bool named=ini || name=="DOORDROP.INI";
    if(!ini && hasEnv && named)fail("BBSDEV_DRP cannot select DOORDROP.INI.");
    bool drp=named || hasEnv || name=="BBSDEV.DRP";
    if(!drp && path.size()>59) fail("Use a shorter drop-file path (59 bytes maximum).");
    std::ifstream in(file,std::ios::binary);
    std::vector<string> lines;
    for(string s;std::getline(in,s);) {
        if(!s.empty() && s.back()=='\r') s.pop_back();
        if(s.find('\0')!=string::npos) fail("Binary data in launcher record.");
        lines.push_back(s);
    }
    if(in.bad())fail("Cannot read drop file.");
    if(named)return doorDrop(lines,path);
    bool local=false;
    if(drp) {
        if(lines.size()!=19 || lines[0]!="1.0") fail("Expected a 19-line BBSDEV.DRP 1.0 record.");
        local=lines[1]=="local";
        if(!local && lines[1]!="socket") fail("This build requires a BBSDEV socket or local console.");
        if(local && lines[18]!="Y") fail("Local BBSDEV needs local display enabled on line 19.");
        if(lines[1]=="socket" && !number(lines[2],2147483647u,"socket")) fail("Missing socket.");
#ifdef _WIN32
        if(_putenv_s("BBSDEV_DRP",path.c_str())) fail("Unable to select BBSDEV record.");
#else
        if(setenv("BBSDEV_DRP",path.c_str(),1)) fail("Unable to select BBSDEV record.");
#endif
        name="BBSDEV.DRP";
    } else if(name=="DOOR32.SYS") {
        if(lines.size()<11 || lines[5].empty() || lines[5].size()>33 || lines[6].size()>33)
            fail("Invalid DOOR32.SYS. Check its 11 fields and caller names.");
        if(lines[2].size()>12 || lines[3].size()>250) fail("Invalid DOOR32 baud or BBS field.");
        number(lines[4],2147483647u,"caller ID");
        number(lines[7],65535,"security level");
        number(lines[9],4,"terminal");
        local=lines[0]=="0";
        if(!local && lines[0]!="2") fail("DOOR32 requires local (0) or inherited Telnet (2).");
        if(!local && (!number(lines[1],2147483647u,"socket") || !number(lines[2],4000000,"baud")))
            fail("DOOR32 needs an inherited socket and positive baud rate.");
        number(lines[8],32767,"time limit");
        if(!number(lines[10],65535,"node")) fail("DOOR32 node must be positive.");
    } else if(name=="DOOR.SYS" || dorNode(name)) {
        if(lines.size()< (name=="DOOR.SYS" ? 26u:12u)) fail("Incomplete legacy drop file.");
        string port=upper(lines[name=="DOOR.SYS"?0:3]);
        if(port!="COM0" && port!="COM0:")
            fail("Legacy files are local-only. Use DOOR32 or BBSDEV for remote calls.");
        local=true;
    } else fail("Unsupported file. Use DOORDROP.INI, DOOR32.SYS, BBSDEV.DRP, DOOR.SYS or DORINFO1.DEF.");
    Launch launch{name,path,local,drp,dorNode(name)};
    if(drp){launch.id=lines[4];launch.alias=lines[3];}
    if(name=="DOOR32.SYS"){
        launch.id=std::to_string(number(lines[4],2147483647u,"caller ID"));
        launch.real=lines[5];launch.alias=lines[6];
    }
    if(launch.id=="0")launch.id.clear();
    return launch;
}

// Each printable CP437 cell occupies one column, including cells sent as UTF-8.
string fit(string_view utf8, size_t width) {
    string cells=od::from_utf8(utf8,od::encoding::cp437,od::encoding_errors::replace);
    for(char& c:cells) if(static_cast<unsigned char>(c)<32 || c==127) c=' ';
    cells.resize(width,' ');
    return od::to_utf8(cells,od::encoding::cp437);
}
string timeLabel(od::door& d) {
    auto t=d.time_remaining();
    if(auto p=std::get_if<std::chrono::minutes>(&t)) return std::to_string(p->count())+" min";
    return "No set limit";
}

}
// Retain an 80x24 scene. Only changed runs go to the caller.
namespace golf {
using namespace practice;
struct Tile {
    char ch=' ';unsigned char attr=7;
    int fg=0,bg=0;
    char32_t symbol=0; // Zero selects the original CP437 byte.
    bool sameColors(const Tile& b)const{return attr==b.attr&&fg==b.fg&&bg==b.bg;}
    bool operator==(const Tile&)const=default;
};
using Screen=std::array<std::array<Tile,80>,24>;
struct Panel {
    Screen frame{};
    void label(int y,int x,int color,string_view s){
        for(char c:s){
            if(x>=80)break;
            frame[y][x++]={c,static_cast<unsigned char>(color)};
        }
    }
    void cell(int y,int x,int color,int code){
        if(y>=0 && y<24 && x>=0 && x<80)
            frame[y][x]={static_cast<char>(code),static_cast<unsigned char>(color)};
    }
    void band(int y,int x,int w,int attr,int ch=' '){for(int i=0;i<w;i++)cell(y,x+i,attr,ch);}
};
// A light bar is a normal retained ANSI row. The APC clubhouse projects
// its marker into the single-column menu without reloading either image.
struct LightBar {
    char focus=0;
    void normalize(string_view keys){
        if(keys.find(focus)==keys.npos)focus=keys.front();
    }
    void move(string_view keys,char direction){
        normalize(keys);
        auto offset=(direction=='8'||direction=='A')?keys.size()-1:1;
        focus=keys[(keys.find(focus)+offset)%keys.size()];
    }
    void mark(Panel& p,int y,int x,int width) const{
        p.cell(y,x-1,0x1e,'>');
        for(int i=x;i<x+width;++i){
            auto& a=p.frame[y][i].attr;
            a=static_cast<unsigned char>(0x10|((a&15)==2?10:(a&15)));
        }
    }
};
struct ClubMenu:LightBar {
    string keys(const Round& r,bool network)const{
        string out="\rGDTCRYPI";
        if(r.active||r.complete)out+='S';
        out+=r.active?'A':'L';
        if(network)out+='N';
        return out+"MB";
    }
    void draw(Panel& p,const Round& r,bool network){
        normalize(keys(r,network));
        if(focus=='\r'){mark(p,8,5,33);return;}
        for(int y:{10,11,12,13,14,16,17})
            for(int x:{5,26}){
                if(y==16&&x==26)continue;
                if(p.frame[y][x].ch==focus){mark(p,y,x,y==16?28:20);return;}
            }
    }
};
void terrain(Panel& panel,const Layout& layout){
    for(int y=0;y<16;++y)for(int x=0;x<60;++x){
        char c=layout.tile({x,y});
        switch(c){
            case '!':panel.cell(y,x,7,32);break;
            case 'w':panel.cell(y,x,9,219);break;
            case ',':panel.cell(y,x,0x2f,',');break;
            case '#':panel.cell(y,x,0x02,177);break;
            case 'T':panel.cell(y,x,0x20,'*');break;
            case 'r':panel.cell(y,x,0x20,176);break;
            case 's':panel.cell(y,x,0x6e,177);break;
            default:panel.cell(y,x,0x20,' ');break;
        }
    }
}
string signedValue(int n){return n>0?"+"+std::to_string(n):std::to_string(n);}
// Seven by three cells entirely inside the sidebar, clear of play.
void compass(Panel& p,Wind wind){
    const bool active=wind.mph>0;
    const auto toward=swing::push(wind);
    constexpr char glyph[]={'^','/','>',char(92),'v','/','<',char(92)};
    const auto color=[&](Direction dir){return active&&dir==toward?14:7;};
    p.cell(13,75,color(N),'N');
    p.cell(14,72,color(W),'W');
    p.cell(14,78,color(E),'E');
    p.cell(15,75,color(S),'S');
    p.cell(14,75,active?14:8,active?glyph[toward]:'+');
    if(active && int(toward)%2){
        p.cell(toward==NW||toward==NE?13:15,toward==NW||toward==SW?73:77,14,'*');
    }
}
void render(Panel& p,const Shot& s,Ms t,const string& caller,int node,const string& time,const Round* round){
    auto n=[](auto v){return std::to_string(v);};
    terrain(p,s);
    auto flag=s.pin();
    if(!round && !s.green && s.isAngel()){p.cell(1,43,0x2f,',');p.cell(3,46,0x2f,',');}
    else if(!round && !s.green){p.cell(11,8,0x2f,',');p.cell(13,12,0x2f,',');}
    if(s.green)p.cell(flag.y,flag.x,0x20,254);
    else p.cell(flag.y,flag.x,0x2c,round?s.map->flag:s.isAngel()?218:191);
    if(s.phase==Aim && (!s.green||s.marker!=s.center()) && !(round && s.target()==flag)){
        auto aim=s.target();
        p.cell(aim.y,aim.x,(p.frame[aim.y][aim.x].attr&0x70)|15,'v');
    }
    auto b=s.ball(t);
    auto feetText=[&](double ft){
        const int q=int(std::lround(ft*10));
        return n(q/10)+"."+n(q%10)+" ft";
    };
    if(!(s.phase==Aim && s.target()==b && (!round || s.target()!=flag)) && b.x>=0 && b.x<60 && b.y>=0 && b.y<16 &&
       !(s.green && b.x==flag.x && b.y==flag.y && s.phase==Result))
        p.cell(b.y,b.x,s.tile(b)=='w'?0x1f:(p.frame[b.y][b.x].attr&0x70)|15,'.');
    for(int y=0;y<16;y++)p.cell(y,60,9,179);
    p.band(16,0,60,9,196);p.cell(16,60,9,217);
    p.label(0,65,15,"BBS Golf");p.label(1,63,11,version);
    p.band(2,61,18,9,196);p.cell(2,60,9,195);
    p.label(3,62,10,round?round->course.title:s.isAngel()?"Angel City C.C.":"Golden Pines C.C.");
    if(round){
        const auto& h=round->hole();
        const auto& sc=round->score();
        p.label(4,62,11,s.phase==Result?"Shot result":lieName(round->pos.lie));
        p.label(5,62,14,"Hole");p.label(5,68,15,n(round->index+1));
        p.label(5,72,14,"Par");p.label(5,77,15,n(h.par));
        const bool relief=s.phase==Result&&round->relief;
        p.label(6,62,13,relief?"Next lie":"To pin");
        const double left=s.phase==Result?std::hypot(round->pos.x,round->pos.y)*(s.green?3:1):std::hypot(s.dx,s.dy);
        if(s.green||left<1.)p.label(6,71,15,feetText(sc.holed?0:left*(s.green?1.:3.)));
        else p.label(6,71,15,n(int(std::lround(left)))+" yds");
    }else{
    p.label(4,62,8,s.green?"PUTTING GREEN":"TEE PRACTICE");
    p.label(5,62,14,"Hole");p.label(5,68,15,s.isAngel()?"6":"18");p.label(5,72,14,"Par");p.label(5,77,15,"4");
    p.label(6,62,13,"To pin");p.label(6,71,15,s.green?"24 ft":s.isAngel()?"375 yds":"409 yds");
    }
    p.label(7,62,10,"Aim");p.label(7,71,15,s.marker==s.center()?"Center":n(s.marker.x+1)+","+n(s.marker.y+1));
    p.band(8,61,18,9,196);p.cell(8,60,9,195);
    const auto& club=s.selected();
    p.label(9,62,11,"Club");p.band(9,68,8,club.color);p.label(9,69,club.color,club.name);
    p.label(10,62,13,"At 100%");p.label(10,71,15,n(s.maxCarry())+(s.green?" ft":" yds"));
    if(round){
        p.label(11,62,13,"Stroke");p.label(11,71,15,n(round->score().strokes()));
        p.label(12,62,14,"Score");p.label(12,71,10,round->relative()?signedValue(round->relative()):"Even");
        if(s.green){
            p.label(14,62,11,s.maxCarry()<55?"Precision putt":"Flat green");
            p.label(15,62,7,"No wind");
        }
    }else{
    p.label(11,62,11,"Speed");p.label(11,71,11,n(s.speed)+"%");
    p.label(12,62,14,"Shots");p.label(12,71,10,n(s.count));
    }
    for(int y=17;y<=19;y++)p.band(y,0,79,0x1f);
    if(!s.green){
        p.label(13,62,10,"Wind from");
        p.label(14,62,15,s.wind.mph?string(s.wind.name())+" "+n(s.wind.mph)+" mph":"Calm");
        if(s.wind.mph)p.label(15,62,14,string("Push ")+Wind{swing::push(s.wind),s.wind.mph}.name());
        compass(p,s.wind);
    }
    if(s.phase==Snap)p.label(17,2,0x1e,"Power "+n(s.power)+"%");
    else p.label(17,2,0x1b,node?"Node "+n(node):"Local");
    p.label(17,18,0x1f,time);
    p.label(17,39,0x1b,"0%-------25%-------50%-----75%----100%-");
    p.band(18,1,34,0x0f);p.label(18,3,15,caller);
    p.cell(18,34,0x09,222);
    p.band(18,35,43,0x07);
    p.cell(18,39,0x0f,222);
    auto step=s.phase==Power?meter(s.elapsed(t)):MeterStep{s.power,s.cells,0};
    int cursor=s.phase==Snap?s.offset(t):s.snap;
    if(step.cells){
        const bool returning=!s.green && s.phase>=Snap;
        p.band(18,40,step.cells,returning?0x40:0x0c,returning?' ':219);
        if(step.cells>35)p.band(18,75,step.cells-35,0x0e,219);
        if(returning){
            const int x=39+cursor;
            if(cursor<0)p.band(18,x,39-x,0x40);
            if(cursor==0)p.cell(18,39,0x0b,222);
            else if(cursor<=35)p.cell(18,x,0x4b,221);
        }
    }
    if(round)p.label(19,2,0x1f,upper(round->course.title)+" / "+n(round->hole().yards)+" yds"+
        (round->route==RoundLength::All?"":round->route==RoundLength::Front?"  OUT":"  IN"));
    else p.label(19,2,0x1f,s.green?"FLAT GREEN  /  PRACTICE":"DRIVING TEE  /  PRACTICE");
    if(!s.green)p.label(19,38,s.phase==Snap?0x1c:0x1f,"Snap");
    p.label(19,57,s.phase==Power?0x1c:0x1e,"Power");
    // Keep the original three rows clear of the meter and drift readout.
    auto hint=[&](int row,int col,int keyColor,int textColor,string_view key,string_view text){
        p.label(row,col,keyColor,key);
        p.label(row,col+int(key.size())+1,textColor,text);
    };
    switch(s.phase){
    case Aim:
        hint(20,2,3,11,"Arrows","Aim");
        hint(20,15,3,11,"0","Center");
        hint(20,26,3,11,"Enter",s.green?"Ready putt":"Ready shot");
        if(round){
            hint(20,48,2,10,"S","Scorecard");
            if(s.green)p.label(21,2,11,"Flat green. Tap Space to set distance. No snap.");
            else{
                hint(21,2,13,12,"9/3","Club");
                p.label(21,14,7,"Carry includes lie. Yellow shows wind push.");
            }
            break;
        }
        hint(20,48,2,10,"G",s.green?"Back to tee":"Green");
        if(s.green){
            p.label(21,2,11,"Flat putt. Try 44% power.");
        }else{
            hint(20,59,2,10,"T","Switch tee");
            hint(21,2,13,12,"9/3","Club");
            hint(21,14,13,12,"W","Wind direction");
            hint(21,34,13,12,"+/-","mph");
            p.cell(21,35,7,'/');
            hint(21,45,13,12,"C","Calm");
            hint(21,55,13,12,"V","Random");
        }
        break;
    case Ready:
        p.label(20,2,14,"Ready!  SPACE starts the meter.");
        p.label(21,2,7,s.green?"Tap again for distance. No snap on a putt.":"Tap to lock power, then tap as cyan reaches the white line.");break;
    case Power:
        p.label(20,2,12,"POWER    SPACE to set distance");
        p.label(21,2,7,s.green?"Tap to putt. The meter ends at 109%.":"Yellow is over 100%. At 109% the return starts automatically.");break;
    case Snap:
        p.label(20,2,14,"SNAP     SPACE at the white mark");
        p.label(21,2,7,"Power "+n(s.power)+"% locked. Early draws left, late fades right.");break;
    case Flight:case Result:{
        string summary="Power "+n(s.power)+"%";
        if(!s.green)summary+="   Snap "+signedValue(s.snap)+"   "+(s.turn==0?"Straight":(s.turn<0?"Draw":"Fade"));
        if(s.phase==Result){
            summary+="   "+(round&&s.green?feetText(s.maxCarry()*s.effective/100.):n(s.carry)+(s.green?" ft":" yds"));
            if(s.effective!=s.power)summary+="   Net "+n(s.effective)+"%";
        }
        p.label(20,2,15,summary);
        if(s.phase==Flight)p.label(21,2,10,s.green?"Rolling...":"In flight...");
        else {
            const char* result="Fairway";
            if(!inside(b))result="Off the map";
            else if(s.green && b==flag)result="In the cup!";
            else if(s.path.tree)result="You Hit a TREE !!";
            else switch(s.tile(b)){
                case 'T':result="In the trees";break;
                case 's':result="Bunker";break;
                case 'g':result="On the green";break;
                case '#':result="Deep rough";break;
                case 'r':result="Rough";break;
            }
            if(!s.green){
                int tenths=int(std::lround(10*swing::driftYards(s.effective,s.maxCarry(),s.wind.mph)));
                const string dir=s.wind.mph?string(Wind{swing::push(s.wind),s.wind.mph}.name())+" ":"";
                p.label(22,48,11,"Full drift "+dir+n(tenths/10)+"."+n(tenths%10)+" yd");
            }
            if(round){
                const auto& sc=round->score();
                p.label(21,2,sc.holed?10:14,round->outcome);
                hint(21,42,3,11,"Enter",sc.finished()?(round->index+1==afterLast(round->route)?"Finish":"Next hole"):"Continue");
                hint(21,61,2,10,"S","Scorecard");
                break;
            }
            p.label(21,2,s.path.tree?14:10,result);
            hint(21,23,3,11,"Enter","Reset");
            hint(21,38,2,10,"G",s.green?"Back to tee":"Green");
            if(!s.green)hint(21,49,2,10,"T","Switch tee");
        }
        break;
    }}
    bool busy=s.phase>=Power && s.phase<=Flight;
    if(busy){
        hint(22,2,7,8,"R","Redraw");
        p.label(22,14,7,"Q  Clubhouse after shot");
    }else{
        hint(22,2,7,8,"H","Help");
        hint(22,12,7,8,"R","Redraw");
        hint(22,24,7,8,"X","Menu");
        hint(22,34,7,8,"Q","Clubhouse");
    }
}
} // namespace golf

#include "landscape.hpp"
#include "display.hpp"
#include "audio.hpp"
#include "options_menu.hpp"
#include "truecolor.hpp"
#include "colors.hpp"
namespace golf {
#ifdef _WIN32
// OpenDoors uses an alternate Win32 screen buffer. Probe that active
// buffer, not the inherited stdout handle, and restore its mode on exit.
struct ConsoleColors {
    HANDLE handle=INVALID_HANDLE_VALUE;
    DWORD saved{};
    ConsoleColors()=default;
    ConsoleColors(const ConsoleColors&)=delete;
    ConsoleColors& operator=(const ConsoleColors&)=delete;
    bool open(){
        handle=CreateFileW(L"CONOUT$",GENERIC_WRITE|GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                           nullptr,OPEN_EXISTING,0,nullptr);
        if(handle==INVALID_HANDLE_VALUE)return false;
        if(GetConsoleMode(handle,&saved)&&SetConsoleMode(handle,saved|ENABLE_PROCESSED_OUTPUT|ENABLE_VIRTUAL_TERMINAL_PROCESSING))
            return true;
        CloseHandle(handle);handle=INVALID_HANDLE_VALUE;
        return false;
    }
    void close(){
        if(handle!=INVALID_HANDLE_VALUE){
            SetConsoleMode(handle,saved);
            CloseHandle(handle);handle=INVALID_HANDLE_VALUE;
        }
    }
    ~ConsoleColors(){close();}
    void send(const string& bytes,bool utf8){
        std::wstring text(bytes.size(),L' ');
        int length=MultiByteToWideChar(utf8?CP_UTF8:437,utf8?MB_ERR_INVALID_CHARS:0,bytes.data(),int(bytes.size()),text.data(),int(text.size()));
        if(!length)fail("Cannot encode local color screen.");
        for(DWORD done=0;done<DWORD(length);){
            DWORD sent=0;
            if(!WriteConsoleW(handle,text.data()+done,DWORD(length)-done,&sent,nullptr)||!sent)
                fail("Cannot display local color screen.");
            done+=sent;
        }
    }
};
#else
// Local Unix terminals use UTF-8 even when the game draws its CP437 tiles.
struct ConsoleColors {
    bool open(){return isatty(STDOUT_FILENO);}
    void close(){}
    void send(const string& bytes,bool utf8){
        std::cout<<(utf8?bytes:od::to_utf8(bytes,od::encoding::cp437))<<std::flush;
    }
};
#endif
struct Canvas {
    od::door& d;
    bool local;
    int top,left;
    Screen last{};
    ConsoleColors console{};
    Indexed colors{};
    Terminal terminal{};
    Display display{};
    Reports reports{};
    bool useConsoleVT=false;
    int depth()const{return terminal.resolve(display.choice);}
    bool rich()const{return depth()!=Classic;}
    string mode()const{return terminal.consoleOnly?"Classic 16":terminal.compact(display.choice);}
    void initialize(bool utf8,int choice,bool soundAllowed){
        display.choice=choice;
        terminal.utf8=utf8;
        if(!local){reports.detect(d,terminal,soundAllowed);return;}
        useConsoleVT=console.open();
        terminal.consoleOnly=!useConsoleVT;
#ifdef _WIN32
        bool wt=std::getenv("WT_SESSION")!=nullptr;
        terminal.name=wt?"Windows Terminal":"Windows console";
        // The local backend writes wide characters to a Windows console.
        terminal.utf8=useConsoleVT&&utf8;
        // Prevent the periodic status line from repainting OpenDoors' old
        // console buffer over our retained virtual terminal screen.
        if(useConsoleVT)od_set_statusline(STATUS_NONE);
        if(useConsoleVT)terminal.detected=wt?TrueColor:Xterm;
#else
        terminal.name="Local terminal";
        const char* color=std::getenv("COLORTERM");
        const char* type=std::getenv("TERM");
        if(color&&(string_view(color)=="truecolor"||string_view(color)=="24bit"))terminal.detected=TrueColor;
        else if(type&&string_view(type).ends_with("256color"))terminal.detected=Xterm;
#endif
    }
    void paint(Panel& p,const Layout* layout){
        if(rich())colors.paint(p,layout,display.unicode,display.simple,depth()==TrueColor);
        else if(layout){
            if(layout->map&&layout->green)colors.classic(p,*layout);
            if(display.unicode)colors.classicArt(p,*layout,display.simple);
        }
    }
    static void appendGlyph(string& bytes,const Tile& tile){
        if(!tile.symbol){
            if((unsigned char)tile.ch<128)bytes+=tile.ch;
            else bytes+=od::to_utf8(string_view(&tile.ch,1),od::encoding::cp437);
            return;
        }
        char32_t c=tile.symbol;
        if(c<128){bytes+=char(c);return;}
        if(c<2048)bytes+=char(0xc0|(c>>6));
        else{
            if(c<65536)bytes+=char(0xe0|(c>>12));
            else{
                bytes+=char(0xf0|(c>>18));
                bytes+=char(0x80|((c>>12)&63));
            }
            bytes+=char(0x80|((c>>6)&63));
        }
        bytes+=char(0x80|(c&63));
    }
    void send(const string& bytes){
        if(local){console.send(bytes,display.unicode);return;}
        if(!display.unicode){d.write_encoded(bytes,od::destination::remote);return;}
        // OpenDoors also translates write_encoded on UTF-8 sessions.
        // This frame is already UTF-8. Restore its flag before the next poll.
        auto& flag=od_control.od_cp437_to_utf8_out;
        struct Restore{decltype(flag) dest;BOOL value;~Restore(){dest=value;}} restore{flag,flag};
        flag=FALSE;
        d.write_encoded(bytes,od::destination::remote);
    }
    void draw(Panel& p,bool refresh,const Layout* layout=nullptr,bool preview=false){
        if(refresh){d.clear_screen();last=Screen{};}
        if(!preview)paint(p,layout);
        string ansi;
        int attr=-1,fg=-1,bg=-1;
        [[maybe_unused]] bool changed=false;
        constexpr int palette[]={0,4,2,6,1,5,3,7};
        for(int y=0;y<24;y++){
            int end=-1;
            for(int x=0;x<80;){
                auto a=p.frame[y][x];
                if(last[y][x]==a){++x;continue;}
                int col=x;
                string run;
                while(x<80 && p.frame[y][x].sameColors(a) && last[y][x]!=p.frame[y][x]){
                    if(display.unicode)appendGlyph(run,p.frame[y][x]);
                    else run+=p.frame[y][x].ch;
                    last[y][x]=p.frame[y][x];++x;
                }
#ifdef _WIN32
                if(local&&!useConsoleVT){
                    changed=true;
                    d.set_cursor(y+top,col+left);
                    d.set_attribute(a.attr);
                    d.write_encoded(run);
                    continue;
                }
#endif
                if(col!=end)
                    ansi+="\x1b["+std::to_string(y+top+1)+";"+std::to_string(col+left+1)+"H";
                end=x;
                // Tile colors carry their own encoding. The options UI
                // stays in Classic 16 even next to a 24-bit course.
                if(a.fg||a.bg){
                    if(fg!=a.fg||bg!=a.bg){
                        ansi+="\x1b[";
                        if(attr!=-1)ansi+="0;";
                        if(fg!=a.fg)ansi+="38;"+RGB::parameter(a.fg);
                        if(bg!=a.bg){
                            if(fg!=a.fg)ansi+=';';
                            ansi+="48;"+RGB::parameter(a.bg);
                        }
                        ansi+='m';fg=a.fg;bg=a.bg;attr=-1;
                    }
                }else if(attr!=a.attr){
                    fg=bg=-1;
                    attr=a.attr;
                    ansi+="\x1b[0;"+string((attr&8)?"1;":"")+std::to_string(30+palette[attr&7])+";"+
                         std::to_string(40+palette[(attr>>4)&7])+"m";
                }
                ansi+=run;
            }
        }
#ifdef _WIN32
        if(local&&!useConsoleVT){
            if(changed){d.set_attribute(7);d.set_cursor(top+22,left+77);}
        }
        else if(!ansi.empty()){
#else
        if(!ansi.empty()){
#endif
            ansi+="\x1b[0m\x1b["+std::to_string(top+23)+";"+std::to_string(left+78)+"H";
            send(ansi);
        }
    }
};

char command(const od::event& e){
    if(auto c=std::get_if<char32_t>(&e.value)){
        if(*c>127)return 0;
        if(*c>='a' && *c<='z')return char(*c-32);
        return char(*c=='\n'?'\r':*c);
    }
    switch(std::get<od::extended_key>(e.value)){
    case od::extended_key::left:return 'A';
    case od::extended_key::right:return 'D';
    case od::extended_key::up:return '8';
    case od::extended_key::down:return '2';
    default:return 0;
    }
}
#include "netdef.hpp"
struct Settings {
    net::Config network;
    bool postgres=false;
    string service,boardId;
    int speed=100;
    Rules rules;
    bool choice=true,fallback=true;
    bool allowUnicode=false,allowMusic=true,allowEffects=true;
    string disabled;
    bool automatic=true, daily=true;
    int keep=7;
    fs::path data="data", backups="backups";
};
int readSpeed(const fs::path& path,Settings& prefs){
    std::ifstream in(path);
    if(!in||!fs::is_regular_file(path))fail("Cannot open " GOLF_COMMAND ".ini. Restore it beside the program.");
    int speed=100,line=0;
    string section;
    std::set<string> seen;
    auto trim=[](const string& t){
        auto a=t.find_first_not_of(" \t\r");
        return a==string::npos?string{}:t.substr(a,t.find_last_not_of(" \t\r")-a+1);
    };
    for(string raw;std::getline(in,raw);){
        ++line;
        if(line==1 && raw.starts_with("\xef\xbb\xbf"))raw.erase(0,3);
        auto s=trim(raw.substr(0,raw.find_first_of(";#")));
        if(s.empty())continue;
        if(s.starts_with("[")&&s.back()==']'){section=upper(s);continue;}
        auto equal=s.find('=');
        auto key=upper(trim(s.substr(0,equal)));
        auto value=trim(s.substr(equal+1));
        try{
        if(equal==string::npos||!seen.insert(section+key).second)fail("Expected one Key=Value entry.");
        s=key+"="+upper(value);
        if((key=="ALLOWMUSIC"||key=="ALLOWEFFECTS"||key=="ALLOWUNICODE"||key=="ALLOWNAMECHOICE"||key=="ALLOWNAMEFALLBACK"||
            key=="EXEMPTLOCALPLAYERS"||key=="MULTIPLESCORES"||key=="AUTOMAINT"||key=="AUTOBACKUP")
           &&upper(value)!="YES"&&upper(value)!="NO")fail("Use Yes or No.");
        if(section=="[NETWORK]")prefs.network.set(key,value);
        else if(section=="[MAINTENANCE]"&&key=="AUTOMAINT")prefs.automatic=upper(value)=="YES";
        else if(section=="[BACKUPS]"&&key=="AUTOBACKUP")prefs.daily=upper(value)=="YES";
        else if(section=="[BACKUPS]"&&key=="BACKUPKEEP"){
            prefs.keep=number(value,365,"BackupKeep (1 to 365)");
            if(!prefs.keep)fail("Use 1 to 365.");
        }else if((section=="[BACKUPS]"&&key=="BACKUPPATH")||(section=="[DATABASE]"&&key=="DATAPATH")){
            if(value.empty())fail("Supply a dedicated directory.");
#ifndef _WIN32
            if(value.find('\\')!=string::npos||(value.size()>1&&value[1]==':'))
                fail("Use a Unix path with forward slashes.");
#endif
            fs::path dest(value);
            if(!dest.is_absolute()&&dest.has_root_path())fail("Use a full drive path or a relative path.");
            (key=="DATAPATH"?prefs.data:prefs.backups)=dest;
        }else if(section=="[DATABASE]"&&s=="ENGINE=SQLITE")continue;
        else if(section=="[DATABASE]"&&s=="ENGINE=POSTGRESQL")prefs.postgres=true;
        else if(section=="[DATABASE]"&&(key=="SERVICE"||key=="BOARDID")){
            if(value.empty()||value.size()>48||value.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=string::npos)
                fail("Use 1-48 letters, digits, underscores or hyphens.");
            (key=="SERVICE"?prefs.service:prefs.boardId)=value;
        }
        else if(section=="[SOUND]"&&key=="ALLOWMUSIC")prefs.allowMusic=upper(value)=="YES";
        else if(section=="[SOUND]"&&key=="ALLOWEFFECTS")prefs.allowEffects=upper(value)=="YES";
        else if(section=="[DISPLAY]"&&s.starts_with("ALLOWUNICODE="))
            prefs.allowUnicode=s=="ALLOWUNICODE=YES";
        else if(section=="[COURSES]"&&s.starts_with("DISABLED=")){
            std::erase(s,' ');prefs.disabled=","+s.substr(9)+",";
            std::istringstream ids(s.substr(9));
            for(string id;std::getline(ids,id,',');)
                if(id!="GP"&&id!="AC"&&id!="GR"&&id!="OM")fail("Use GP, AC, GR or OM.");
        }
        else if(section=="[DATABASE]"&&s.starts_with("ENGINE=")&&s!="ENGINE=SQLITE")fail("Choose SQLite or PostgreSQL.");
        else if(section=="[PLAYERS]"&&s.starts_with("ALLOWNAMECHOICE="))prefs.choice=s=="ALLOWNAMECHOICE=YES";
        else if(section=="[PLAYERS]"&&s.starts_with("ALLOWNAMEFALLBACK="))prefs.fallback=s=="ALLOWNAMEFALLBACK=YES";
        else if(section=="[ECONOMY]"&&!s.empty()){
            auto& r=prefs.rules;
            auto split=s.find('=');
            if(split==string::npos)fail("Missing economy value.");
            auto k=s.substr(0,split),v=s.substr(split+1);
            if(k=="ENABLED"||k=="WAGERS"){
                if(v!="YES"&&v!="NO")fail("Expected Yes or No.");
                (k=="ENABLED"?r.economy:r.wagers)=v=="YES";
            }
            else if(k=="STARTINGBALANCE")r.initial=number(v,1000000,"StartingBalance");
            else if(k=="ROUNDFEE")r.fee=number(v,1000000,"RoundFee");
            else if(k=="DAILYFEE")r.daily=number(v,1000000,"DailyFee");
            else if(k=="MINIMUMWAGER")r.minimum=number(v,1000000,"MinimumWager");
            else if(k=="MAXIMUMWAGER")r.maximum=number(v,1000000,"MaximumWager");
            else if(k=="HOLEINONE")r.ace=number(v,1000000,"HoleInOne");
            else if(k=="ALBATROSS")r.albatross=number(v,1000000,"Albatross");
            else if(k=="EAGLE")r.eagle=number(v,1000000,"Eagle");
            else if(k=="BIRDIE")r.birdie=number(v,1000000,"Birdie");
            else if(k=="FINISH")r.finish=number(v,1000000,"Finish");
            else if(k=="ONETOTHREEOVER")r.close=number(v,1000000,"OneToThreeOver");
            else if(k=="EVENPAR")r.even=number(v,1000000,"EvenPar");
            else if(k=="UNDERPAR")r.sub=number(v,1000000,"UnderPar");
            else if(k=="PERSTROKEUNDER")r.perStroke=number(v,1000000,"PerStrokeUnder");
            else fail("Unknown economy setting.");
        }
        else if(section=="[RANKINGS]"&&s.starts_with("MULTIPLESCORES="))prefs.rules.multiple=s=="MULTIPLESCORES=YES";
        else if(section=="[PLAYLIMITS]"&&!s.empty()){
            if(s.starts_with("MAXROUNDSPERDAY="))prefs.rules.rounds=number(s.substr(16),9999,"MaxRoundsPerDay");
            else if(s.starts_with("MAXMINUTESPERDAY="))prefs.rules.minutes=number(s.substr(17),1440,"MaxMinutesPerDay");
            else if(s.starts_with("EXEMPTLOCALPLAYERS="))prefs.rules.exemptLocal=s=="EXEMPTLOCALPLAYERS=YES";
            else if(s!="TIMEZONE=LOCAL"&&s!="RESETTIME=00:00")fail("Check PlayLimits. Use board local midnight.");
        }
        else if(section=="[GAMEPLAY]" && s.starts_with("SWINGSPEED=")){
            speed=number(s.substr(11),150,"SwingSpeed (50 to 150)");
            if(speed<50)fail("SwingSpeed must be 50 to 150.");
        }
        else fail("Unknown setting. Compare with the shipped INI.");
        }catch(const std::exception& e){
            fail(GOLF_COMMAND ".ini line "+std::to_string(line)+" "+section+" "+key+" - "+e.what());
        }
    }
    if(in.bad())fail("Cannot read " GOLF_COMMAND ".ini.");
    prefs.data=(path.parent_path()/prefs.data).lexically_normal();
    prefs.backups=(path.parent_path()/prefs.backups).lexically_normal();
    if(prefs.rules.minimum<1||prefs.rules.minimum>prefs.rules.maximum)fail("Invalid wager range.");
    prefs.speed=speed;
    if(!prefs.postgres&&(!prefs.service.empty()||!prefs.boardId.empty()))fail("Service and BoardID require Engine=PostgreSQL.");
    if(prefs.postgres&&(prefs.service.empty()||prefs.boardId.empty()))fail("PostgreSQL requires Service and BoardID.");
    if(prefs.network.live()&&prefs.network.header!="X-A-Net-Signature")
        fail("A-Net requires SignatureHeader=X-A-Net-Signature.");
    return speed;
}
void instructions(Panel& p,bool menu,const string& board,const string& src){
    p.label(2,5,10,"B B S   G O L F");p.label(2,27,15,version);
    p.band(3,5,70,9,196);
    p.label(5,5,7,board);p.label(5,55,11,src);
    if(menu){
        p.label(7,5,14,"Practice menu");
        p.label(8,5,10,"1   Golden Pines C.C.    Hole 18    Par 4    409 yards");
        p.label(9,5,10,"2   Angel City C.C.      Hole  6    Par 4    375 yards");
        p.label(11,5,11,"G   Putting green        24 feet    Flat");
        p.label(13,5,15,"Enter   Resume practice");
        p.label(15,5,7,"Q       Clubhouse");
        p.label(17,5,7,"Your round stays open during practice.");
    }else{
        p.label(7,5,14,"Aim and choose a club");
        p.label(8,5,7,"Arrow keys move v across the full map. 0 centers it.");
        p.label(9,5,7,"9 Club up   3 Club down   A/D Left/Right   8/2 Up/Down");
        p.label(11,5,14,"Enter to ready, then tap Space separately for each step.");
        p.label(12,5,15,"1   Start the meter.");
        p.label(13,5,15,"2   Lock power. Yellow is over 100%. Putts end here.");
        p.label(14,5,15,"3   Snap as cyan reaches white. Early draws left, late fades right.");
        p.label(15,5,7,"Over 100%, two or more ticks turn sharply. Wind shifts the flight.");
        p.label(16,5,10,"G switches tee and green. Enter after a shot resets the ball.");
        p.label(17,5,7,"W cycles N E S W. +/- steps 5, 10, 14, 18 mph. C toggles Calm.");
        p.label(18,5,7,"T switches tees. V randomizes wind. Yellow shows the push.");
        p.label(19,5,7,"Drift is the full wind shift before any tree stops the ball.");
        p.label(20,5,11,"Enter   Back to practice      Q   Clubhouse");
    }
}
string relativeText(int n){return n?signedValue(n):"Even";}
void island(Panel& p,int pole,int top,int turf){
    for(int i=0;i<4;++i){
        int pad=std::abs(1-i)*2;
        p.band(turf+i,pole-11+pad,24-pad*2,2,219);
    }
    p.band(turf+4,pole-7,16,1,223);
    for(int i=top;i<=turf+1;++i)p.cell(i,pole,i>=turf?0x2f:15,222);
    p.band(top,pole+1,6,12,219);p.band(top+1,pole+1,4,12,223);
    p.cell(turf+2,pole,0x20,254);p.cell(turf+2,pole-5,0x2f,'.');
}
void clubHouse(Panel& p,const Round& r,const string& name,const string& time,bool quitting,bool local=false,RoundLength next=RoundLength::All){
    p.label(1,4,10,"B B S   G O L F");p.label(1,25,15,version);

    p.band(2,4,71,9,196);
    p.label(4,5,15,name);p.label(4,55,7,time);
    p.label(6,5,10,r.course.title);
    RoundLength route=r.active?r.route:next;
    p.label(7,5,7,string(routeName(route))+"   Par "+std::to_string(routeSum(r.course,route))+
        "   "+std::to_string(routeSum(r.course,route,true))+" yards");
    island(p,58,7,12);
    if(quitting){
        p.label(10,5,14,"Abandon the saved round?");
        p.label(12,5,12,"Y   Abandon round");
        p.label(14,5,10,"N   Keep round  (Enter)");
        p.label(16,5,7,"Q   Clubhouse");
    }else{
        auto option=[&](int y,int x,string_view key,string_view text){
            p.label(y,x,13,key);p.label(y,x+3,2,text);
        };
        p.label(8,5,11,"Enter");p.label(8,14,15,r.active?"Resume round":next==RoundLength::Front?"Play front nine":next==RoundLength::Back?"Play back nine":"Play 18 holes");
        option(10,5,"G",r.active?"Resume":"Golf course");
        option(11,5,"D","Distances");
        option(12,5,"T","Practice");
        option(13,5,"C","Course top ten");
        option(14,5,"R","Rankings");
        option(10,26,"Y","Your status");
        option(11,26,"P","Prizes");
        option(12,26,"I","Instructions");
        if(r.active||r.complete)option(13,26,"S","Scorecard");
        if(r.active)option(14,26,"A","Abandon round");
        else option(14,26,"L","Round length");
        option(16,5,"M","Display and Sound Options");
        option(17,5,"B",local?"Back to console":"Back to BBS");
    }
    p.band(18,4,71,9,196);
    if(r.active)p.label(19,5,14,"Hole "+std::to_string(r.index+1)+"     Strokes "+std::to_string(r.score().strokes())+
                               "     Completed holes "+relativeText(r.relative()));
    else p.label(19,5,11,"Arrows move    Enter selects    Letters jump to a choice");
    p.label(21,5,7,"Each stroke saves automatically. Practice stays separate.");
}
void scorecard(Panel& p,const Round& r,const string& name){
    auto n=[](int v){return std::to_string(v);};
    p.label(1,4,10,upper(r.course.title));p.label(1,26,15,"SCORECARD");
    p.label(1,43,11,name);
    p.band(2,4,71,9,196);
    int played=0,total=0,penalties=0;
    for(int side=0;side<2;side++){
        if(!r.includes(side*9))continue;
        int y=r.route==RoundLength::All?4+side*7:7;
        p.label(y,5,11,"Hole");p.label(y+1,5,7,"Yards");p.label(y+2,5,14,"Par");
        p.label(y+3,5,15,"Score");p.label(y+4,5,13,"Penalty");
        p.label(y,69,11,side?"IN":"OUT");
        int par=0,yds=0,shots=0,pen=0;
        auto field=[&](int row,int x,int color,int v){
            auto value=n(v);p.label(row,x-int(value.size()),color,value);
        };
        for(int j=0;j<9;j++){
            int i=side*9+j,x=19+6*j;
            const auto& h=r.course[i];const auto& s=r.scores[i];
            field(y,x,i==r.index&&!r.complete?0x1f:11,i+1);
            field(y+1,x,7,h.yards);field(y+2,x,14,h.par);
            if(s.strokes())field(y+3,x,!s.finished()?11:s.strokes()<h.par?10:s.strokes()==h.par?15:12,s.strokes());
            else p.label(y+3,x-1,8,"-");
            if(s.penalties)field(y+4,x,13,s.penalties);
            if(s.finished())++played;
            par+=h.par;yds+=h.yards;shots+=s.strokes();pen+=s.penalties;
        }
        field(y+1,73,7,yds);field(y+2,73,14,par);field(y+3,73,15,shots);field(y+4,73,13,pen);
        total+=shots;penalties+=pen;
        p.band(y+5,4,71,8,196);
    }
    if(r.route!=RoundLength::All)p.label(4,5,14,string(routeName(r.route))+
        (r.route==RoundLength::Front?"   /   Holes 1-9":"   /   Holes 10-18"));
    p.label(17,5,10,played==holesIn(r.route)?"ROUND COMPLETE":"Through "+n(played)+" of "+n(holesIn(r.route)));
    p.label(17,27,15,"Strokes "+n(total));p.label(17,46,14,"Par "+n(routeSum(r.course,r.route)));p.label(17,60,11,relativeText(r.relative()));
    p.label(19,5,7,"Strokes include penalties. +/- counts completed holes only.");
    p.label(20,5,13,"Penalty strokes "+n(penalties));
    p.label(22,5,11,r.complete?"Enter or Q  Clubhouse":"Enter  Back    S  Back    Q  Clubhouse");
}
void roundHelp(Panel& p){
    p.label(1,4,10,"BBS GOLF    /    HOW TO PLAY");
    p.band(2,4,71,9,196);
    constexpr const char* help[]={
        "Aim with the arrows or A/D and 8/2. Press 0 to aim at the pin.",
        "A marker sets direction. Club and power set the distance.",
        "9 longer club, 3 shorter. At 100% includes the current lie.",
        "Wind comes FROM the named direction. Yellow shows the push.",
        "L in the clubhouse chooses front nine, back nine or all 18.",
        "Enter readies your shot. Tap Space to start, then to set power.",
        "Tap again at the white line for snap. Over 100% magnifies misses.",
        "Early draws left. Late fades right. The putter needs no snap.",
        "Check At 100% before putting. Close putts use 8, 15 or 30 ft.",
        "Play from each new lie. Enter continues after a stroke.",
        "Water adds one and drops the ball back. Out of bounds adds one",
        "and returns to your prior lie. Each hole is capped at ten.",
        "S shows your card. +/- is relative to par on completed holes.",
        "M cycles colors. Z mutes this visit. In the clubhouse use M, 2.",
        "X opens the clubhouse. Enter resumes even on a later call.",
        "Q opens the clubhouse. Only B there leaves the game."};
    int row=4;
    for(auto line:help){p.label(row,5,row<9?11:15,line);++row;}
    p.label(22,5,10,"Enter  Back to the course");
}

using Courses=std::vector<Pines>;
void lengthMenu(Panel& p,const Pines& c,const Rules& rules,RoundLength choice){
    using std::to_string;
    p.label(1,4,10,"B B S   G O L F");p.label(1,26,15,"Round length");
    p.band(2,4,71,9,196);p.label(4,5,10,c.title);
    p.label(6,24,7,"Holes      Par      Yards      Round fee");
    int y=8;
    for(auto route:{RoundLength::Front,RoundLength::Back,RoundLength::All}){
        const bool active=route==choice;
        p.label(y,5,13,route==RoundLength::Front?"F":route==RoundLength::Back?"B":"A");
        p.label(y,8,active?14:10,routeName(route));
        p.label(y,24,15,route==RoundLength::Front?"1-9":route==RoundLength::Back?"10-18":"1-18");
        p.label(y,35,11,to_string(routeSum(c,route)));
        p.label(y,44,15,to_string(routeSum(c,route,true)));
        p.label(y,55,14,"$"+to_string(rules.economy?amountFor(route,rules.fee):0));
        if(active)p.label(y,66,10,"Selected");
        y+=2;
    }
    p.label(15,5,7,"Nine holes cost half the round fee and pay half the prizes.");
    p.label(16,5,7,"Each choice has its own course top ten. Daily fees stay the same.");
    p.band(20,4,71,9,196);
    p.label(22,5,11,"F Front nine    B Back nine    A All 18    Q Cancel");
}
void routeKeys(Panel& p,RoundLength route){
    p.label(19,5,route==RoundLength::Front?14:7,"F  Front nine");
    p.label(19,24,route==RoundLength::Back?14:7,"B  Back nine");
    p.label(19,43,route==RoundLength::All?14:7,"A  All 18");
}
void overview(Panel& p,const Courses& courses,Records& records,char page,RoundLength route=RoundLength::All){
    auto n=[](auto v){return std::to_string(v);};
    p.label(1,4,10,"B B S   G O L F");p.label(1,26,15,records.name);
    p.band(2,4,71,9,196);
    if(page=='P'){
        auto a=records.rules;
        auto scale=[&](int v){return amountFor(route,v);};
        p.label(4,58,11,routeName(route));
        p.label(4,5,14,"Prizes and Prices    /    Fictional dollars only");
        p.label(6,5,11,"Round fee  $"+n(scale(a.fee))+"     First start each day  $"+n(a.daily));
        p.label(8,5,15,"Finish  $"+n(scale(a.finish))+"   1 to 3 over  +$"+n(scale(a.close))+"   Even  +$"+n(scale(a.even)));
        p.label(10,5,15,"Under par  +$"+n(scale(a.sub))+" plus $"+n(scale(a.perStroke))+" per stroke under");
        p.label(12,5,10,"Birdie  $"+n(scale(a.birdie))+"   Eagle  $"+n(scale(a.eagle))+"   Albatross  $"+n(scale(a.albatross)));
        p.label(14,5,10,"Hole in one  +$"+n(scale(a.ace)));
        p.label(16,5,7,"Fees apply on your first stroke. Low funds waive the fees.");
        p.label(18,5,13,!a.economy?"Economy disabled":a.wagers?"Optional wager pays double at par or better. Abandon forfeits.":"Wagers off");
    }else if(page=='D'){
        p.label(4,5,14,"Club distances   /   100% power in calm air on the fairway");
        for(int i=0;i<int(std::size(bag));i++){
            int x=5+(i/6)*34,y=6+2*(i%6);
            p.label(y,x,11,bag[i].name);p.label(y,x+13,15,n(bag[i].range+bag[i].base)+" yds");
        }
        p.label(19,5,10,"Putter    8, 15, 30 or 55 ft depending on distance to cup.");
    }else{
        bool status=page=='Y';
        p.label(4,5,14,string(status?"Your status   /   Completed rounds   /   ":"Choose a course   /   ")+routeName(route));
        p.label(6,9,7,"Course");p.label(6,31,7,status?"Rounds    Best    Aces    Strokes":"Par     Yards");
        if(status)p.label(17,5,14,"Balance  $"+n(records.cash()));
        for(int i=0;i<int(courses.size());i++){
            const auto& c=courses[i];int y=8+i*2;
            if(!status)p.label(y,5,11,n(i+1));
            p.label(y,9,10,c.title);
            if(status){
                auto h=records.stats(c.code,route);
                p.label(y,31,15,n(h.rounds));p.label(y,41,11,h.rounds?n(h.best):"-");
                p.label(y,49,14,n(h.aces));p.label(y,57,15,n(h.strokes));
            }else{
                p.label(y,31,15,n(routeSum(c,route)));p.label(y,39,11,n(routeSum(c,route,true)));
            }
        }
    }
    p.band(20,4,71,9,196);
    if(page!='D')routeKeys(p,route);
    p.label(22,5,11,page=='G'?"Number  Start round     Q  Clubhouse":"Enter or Q  Clubhouse");
}
void leaders(Panel& p,Records& records,const Courses& courses,int idx,RoundLength route=RoundLength::All){
    string code=idx<0?"":courses[idx].code;
    p.label(1,4,10,"B B S   G O L F");p.label(1,26,15,idx<0?"Overall rankings":courses[idx].title);
    p.band(2,4,71,9,196);
    p.label(4,5,11,"Rank   Golfer");p.label(4,46,11,idx<0?"Cash":"Strokes");p.label(4,63,11,idx<0?"Last round":"Date");
    int row=6;
    for(auto& a:records.top(code,route)){
        int color=a.id==records.player?14:15;
        p.label(row,6,color,std::to_string(row-5));p.label(row,12,color,a.name);
        p.label(row,46,color,a.amount);p.label(row,63,color,a.date);++row;
    }
    if(row==6)p.label(7,5,7,"No completed rounds yet.");
    if(idx>=0){
        p.label(1,55,14,routeName(route));routeKeys(p,route);
        for(int i=0;i<int(courses.size());i++)
            p.label(18,5+i*16,i==idx?14:7,std::to_string(i+1)+"  "+courses[i].code);
        p.label(20,5,7,records.rules.multiple?"All qualifying scores":"One personal best per golfer");
    }
    p.label(22,5,11,idx>=0?"Number  Change course    Enter or Q  Clubhouse":"Enter or Q  Clubhouse");
}
#include "pgboard.hpp"
#include "sysop.hpp"
#include "netwin.hpp"
#include "netstore.hpp"
#include "netsync.hpp"
#include "netui.hpp"
#include "editor.hpp"
} // namespace golf
#include "hd.hpp"
namespace golf {
void displayOptions(Panel& p,Canvas& screen,const Pines& course,bool allowArt,
                    const OptionsMenu& menu,const sound::Session& audio){
    const auto& term=screen.terminal;
    p.label(0,1,10,"B B S   G O L F");
    p.label(0,21,11,"Display and Sound Options");
    p.label(0,54,11,course.title+"  #12");
    p.label(1,1,15,term.name);
    p.label(1,19,15,term.utf8?"UTF-8":"CP437");
    p.label(1,26,7,"Detected");p.label(1,35,15,colorName(term.hd?Graphics:term.detected));
    p.label(1,53,7,"Audio");
    const bool disabled=!audio.allowFx&&!audio.allowMusic;
    p.label(1,59,disabled||!audio.capable?7:15,disabled?"Disabled by Sysop":
            !audio.capable?"Not supported":audio.localPlay()?"Windows audio":"SyncTERM APC");
    p.band(2,1,78,9,196);
    // Render the real hole without creating a round or consuming shot RNG.
    Layout s;
    s.map=&course[11].field;s.ballStart=s.map->tee;
    Panel hole;
    terrain(hole,s);
    auto pin=s.pin(),tee=s.origin();
    hole.cell(pin.y,pin.x,0x2c,s.map->flag);
    hole.cell(tee.y,tee.x,0x2f,'.');
    screen.paint(hole,&s);
    for(int y=0;y<16;y++){
        std::copy_n(hole.frame[y].begin(),60,p.frame[y+3].begin()+1);
        p.cell(y+3,61,9,179);
    }
    p.cell(2,61,9,194);p.band(19,1,78,9,196);p.cell(19,61,9,193);
    menu.draw(p,term,screen.display,allowArt,audio);
}

void play(od::door& d,const Launch& mode,int speed,const Courses& courses,const fs::path& root,const Settings& prefs){
    auto term=d.terminal();
    if(!mode.drp && term.rows==23)term.rows=25;
#ifndef _WIN32
    if(mode.local){
        winsize ws{};
        if(!ioctl(STDOUT_FILENO,TIOCGWINSZ,&ws)){term.rows=ws.ws_row;term.columns=ws.ws_col;}
    }
#endif
    if(!term.ansi||term.rows<24||term.columns<80){
        d.println("BBS Golf needs ANSI and an 80x24 or larger screen.");return;
    }
    Canvas screen{d,mode.local,(int(term.rows)-24)/2,(int(term.columns)-80)/2};
    auto user=d.user();
    auto sys=d.system();
    auto cp=[](string_view s,int len){return od::from_utf8(fit(s,len),od::encoding::cp437,od::encoding_errors::replace);};
    // BBSDEV supplies UTF-8 regardless of terminal encoding. Read the
    // original field before OpenDoors can replace unmappable characters.
    // DOOR32 is byte-oriented. Keep the original CP437 handle/real name.
    string rawAlias=mode.drp?golfer::cells(mode.alias):
        mode.alias.empty()?golfer::cells(user.alias.empty()?user.name:user.alias):mode.alias;
    auto alias=golfer::checked(rawAlias,!mode.id.empty());
    auto real=mode.real.find_first_not_of(" \xff")==string::npos?string{}:golfer::checked(mode.real,true);
    if(real.empty()||upper(alias)==upper(real))real.clear();
    bool standalone=mode.path.empty();
    if(!standalone&&prefs.postgres&&mode.id.find_first_not_of(" \t\r\n")==string::npos)throw StorageError("A stable caller ID is required.");
    if(!standalone&&mode.id.empty()&&(prefs.postgres||!prefs.fallback))throw StorageError("A stable caller ID is required.");
    const auto& source=mode.accountSource.empty()?mode.source:mode.accountSource;
    auto key=mode.id.empty()?"name/"+upper(alias):source+"/"+mode.id;
    std::unique_ptr<Pg> pg;
    if(!standalone&&prefs.postgres){
        key=prefs.boardId+":"+key;
        pg=std::make_unique<Pg>(prefs.service);
        openBoard(*pg,prefs);
    }
    Rules rules=prefs.rules;
    if(standalone&&rules.exemptLocal)rules.minutes=rules.rounds=0;
    Office office(root,prefs,pg.get());
    Gate access(office.lock());
    if(pg){
        if(!admitShared(office,d))return;
    }else if(!admit(office,access,d,standalone))return;
    Presence online(office,sys.node,alias);
    Records records(standalone?root/"local":prefs.data,key,alias,real,prefs.choice,rules,pg.get(),standalone||!mode.alias.empty());
    const bool utf8=term.charset==od::encoding::utf8;
    screen.initialize(mode.local?mode.localUtf8&&(mode.path.empty()||utf8):utf8,records.colorMode,prefs.allowMusic||prefs.allowEffects);
    sound::Session audio(root,mode.local,screen.terminal.audio,prefs.allowMusic,prefs.allowEffects,
        records.sounds,std::move(screen.terminal.audioCache),
        [&](string_view bytes){d.write_encoded(bytes,od::destination::remote);});
    OptionsMenu options{};
    auto& input=screen.reports;
    const bool allowArt=screen.terminal.utf8&&prefs.allowUnicode&&!screen.terminal.consoleOnly;
    Display original{};
    const auto gr=std::find_if(courses.begin(),courses.end(),[](const Pines& c){return c.code=="GR";});
    const Pines& previewCourse=gr!=courses.end()?*gr:courses.front();
    const auto& name=records.name;
    string board=cp(sys.name.empty()?"BBS Golf":sys.name,45);
    // Full practice uses a throwaway Round with the normal physical
    // course and precision putter. No save, charge, bet or gallery path.
    Round drill(previewCourse,speed);
    drill.index=11;
    Shot sample(speed);
    sample.map=&previewCourse[11].field;
    sample.ballStart=sample.map->tee;sample.marker=sample.pin();
    if(gr==courses.end())screen.terminal.hd=false;
    hd::Layers graphics(screen);
    bool training=false,visited=false;
    auto beginDrill=[&](bool putt){
        drill.index=11;drill.scores={};drill.startHole();
        drill.shot.wind={E,18};drill.shot.lastMph=18;
        if(putt){
            drill.pos={-8,0,'g'};
            drill.address();
        }
        training=true;
    };
    Shot practiceShot(speed);
    Pines current=courses.front();
    auto pending=records.currentCourse();
    if(!pending.empty()){
        for(auto& c:courses)if(c.code==pending)current=c;
        if(current.code!=pending)throw StorageError("Saved course missing. Restore the files to resume.");
    }
    Round round(current,speed);
    records.load(round);
    if(round.active)office.report(online.label+" resumed "+round.course.code);
    online.update(round);
    net::Session network(office,mode,key,rawAlias);
    ClubMenu club;
    std::unique_ptr<Round> daily;
    auto active=[&]() -> Round& {return daily?*daily:round;};
    enum View{Network,Home,Course,Help,Menu,Card,Confirm,Identity,Resume,Info,Bet,Options};
    char page=0;
    bool committed=false,playing=false;
    auto checkpoint=[&](){
        if(playing&&!committed&&(active().shot.phase==Flight||active().shot.phase==Result)){
            if(daily){
                if(network.store->stroke(*daily,network.key,network.alias,network.day))net::kick(office);
                committed=true;
                return;
            }
            records.launch(round);
            if(records.finishedRound){
                office.report(online.label+" completed "+round.course.code);
                if(round.route==RoundLength::All)network.finish(records,round.course.code);
            }
            online.update(round);
            committed=true;
        }
    };
    View view=records.ask?Identity:round.active?Resume:Home,back=Home;
    bool homeAfterShot=false;
    if(view==Home)audio.apply();
    // A transition may follow a timed automatic shot or the player's key.
    auto shotAudio=[&](const Shot& s,Phase before){
        if(before<Flight&&s.phase>=Flight)audio.hit(s);
        if(before!=Result&&s.phase==Result){
            if(playing)active().settle();
            if(!playing&&training)drill.settle();
            audio.landed(s,playing?&active():training?&drill:nullptr,!playing);
        }
    };

    bool refresh=true,dirty=true;
    auto epoch=Clock::now(),wake=epoch,second=epoch;
    auto now=[&](){return std::chrono::duration_cast<Ms>(Clock::now()-epoch);};
    auto remain=timeLabel(d);
    auto changeView=[&](View next){
        if(daily&&(next==Home||next==Network||next==Info)){
            daily.reset();playing=committed=homeAfterShot=false;
        }
        if(next==Home&&playing&&round.settled&&!round.complete){round.advance();committed=false;}
        if(next==Course)audio.course(true);
        else if(next==Network||next==Home||next==Identity||next==Resume||next==Bet||
                (next==Card&&back==Home)||(next==Info&&page=='L')){
            audio.course(false);
            if(next==Home)audio.apply();
        }
        if(next==Home)club.focus='\r';
        view=next;refresh=true;
    };
    int bet=0,ranking=0;
    RoundLength selection=RoundLength::All,tab=RoundLength::All;
    auto lastTick=Clock::now();
    auto checkConnection=lastTick+5s;
    Clock::duration playingTime{};
    auto limited=[&](bool starting){
        if(!records.limit(starting))return false;
        page='L';changeView(Info);return true;
    };
    auto startRound=[&](bool confirmed=false){
        if(limited(!round.active||!records.started))return;
        if(!round.active){
            if(!confirmed){
                bet=0;
                if(prefs.rules.economy&&prefs.rules.wagers&&records.cash()>=prefs.rules.minimum+records.due(selection)){
                    changeView(Bet);return;
                }
            }
            records.stake=bet;
            round.begin(selection);records.persist(round,true);selection=RoundLength::All;online.update(round);committed=false;
        }
        playing=true;changeView(Course);input.clear(d);
    };
    while(d.connection()!=od::connection::disconnected){
        if(daily&&network.day!=net::utc(std::time(nullptr),true)){
            network.select(0);changeView(Network);net::kick(office);input.clear(d);continue;
        }
        auto& s=playing?active().shot:training?drill.shot:practiceShot;
        auto was=s.phase;
        auto t=now();
        auto tick=Clock::now();
        // Check idle sessions too, but never add a network round trip to the meter.
        if(pg&&tick>=checkConnection&&(view!=Course||s.phase<Power||s.phase==Result)){
            pg->query("SELECT 1");
            checkConnection=Clock::now()+5s;
        }
        if(view==Course&&rules.minutes)playingTime+=tick-lastTick;
        lastTick=tick;
        if(playingTime>=1s&&(view!=Course||s.phase<Power||s.phase==Result)){
            int delta=int(std::chrono::duration_cast<std::chrono::seconds>(playingTime).count());
            records.chargeTime(delta);
            playingTime-=std::chrono::seconds(delta);
            if(view==Course&&s.phase!=Result&&limited(false))continue;
        }
        if(view==Course){
            s.update(t);
            checkpoint();
            shotAudio(s,was);
            if(homeAfterShot&&s.phase==Result){
                homeAfterShot=false;
                changeView(Home);continue;
            }
        }
        if(audio.tick(tick,view==Course&&s.phase==Aim))dirty=true;
        if(Clock::now()>=second){
            second=Clock::now()+1s;
            if(view==Network)dirty=true;
            auto label=timeLabel(d);
            if(label!=remain){remain=label;dirty=true;}
        }
        if(dirty||refresh||was!=s.phase||(s.phase>=Power&&s.phase<=Flight&&Clock::now()>=wake)){
            Panel next;
            if(view==Network){
                try{network.draw(next,courses);}
                catch(const std::exception& e){
                    office.report("Network display: "+string(e.what()));
                    network.store.reset();changeView(Home);continue;
                }
            }
            else if(view==Options){
                options.normalize(screen.terminal,allowArt,audio);
                displayOptions(next,screen,previewCourse,allowArt,options,audio);
            }
            else if(view==Bet){
                next.label(3,5,10,"Optional wager    /    "+current.title);
                next.label(3,57,14,routeName(selection));
                next.label(5,5,15,"Virtual balance  $"+std::to_string(records.cash()));
                next.label(7,5,11,"Par or better returns double. A loss or abandonment forfeits it.");
                next.label(9,5,14,"Enter  No wager      1  $"+std::to_string(rules.minimum));
                if(records.cash()>=rules.maximum+records.due(selection)&&rules.maximum>rules.minimum)
                    next.label(9,40,14,"2  $"+std::to_string(rules.maximum));
                next.label(10,5,7,"Fees due  $"+std::to_string(records.due(selection)));
                next.label(12,5,7,"Q  Clubhouse    Choose only what you can cover after fees.");
            }else if(view==Identity){
                next.label(2,5,10,"B B S   G O L F    /    Golfer profile");
                next.label(5,5,15,"Which name should appear on public scoreboards?");
                next.label(8,5,11,"Enter   Handle");next.label(8,28,15,alias);
                next.label(10,5,13,"R       Real name");next.label(10,28,15,real);
                next.label(15,5,7,"Your choice is remembered. Q keeps your handle.");
            }else if(view==Resume){
                auto& w=round.shot.wind;
                next.label(2,5,10,"B B S   G O L F    /    Welcome back");
                next.label(4,5,15,name);
                next.label(6,5,11,round.course.title+"    Hole "+std::to_string(round.index+1));
                next.label(6,56,14,routeName(round.route));
                next.label(8,5,14,string(lieName(round.pos.lie))+"   "+std::to_string(int(std::round(round.pos.feet()/(round.shot.green?1:3))))+(round.shot.green?" ft":" yds"));
                next.label(9,5,15,"Strokes "+std::to_string(round.score().strokes())+"    Score "+relativeText(round.relative()));
                next.label(10,5,7,w.mph?string("Wind from ")+w.name()+" "+std::to_string(w.mph)+" mph":"Wind calm");
                if(records.stake)next.label(11,5,14,"Wager $"+std::to_string(records.stake));
                next.label(13,5,10,"Enter    Resume round");
                next.label(15,5,11,"M / Q    Clubhouse");
                next.label(17,5,12,"A        Abandon round");
            }else if(view==Home||view==Confirm)clubHouse(next,round,name,remain,view==Confirm,mode.local,selection);
            else if(view==Card){
                scorecard(next,round,name);
                if(round.complete){
                    next.label(18,5,10,"Awards $"+std::to_string(records.value("SELECT earned FROM rounds WHERE id=?",records.game))+
                        "    Fees $"+std::to_string(records.value("SELECT fees FROM rounds WHERE id=?",records.game))+
                        "    Stake $"+std::to_string(records.stake)+"    Balance $"+std::to_string(records.cash()));
                }
            }
            else if(view==Course){
                render(next,s,t,name,mode.local?0:int(sys.node),remain,playing?&active():training?&drill:nullptr);
                if(daily){
                    next.band(19,2,35,0x1f);
                    next.label(19,2,0x1f,"DAILY  /  "+network.day+" UTC");
                    if(s.phase==Aim){next.band(20,48,31,7);next.label(20,48,10,"Free play   /   One try");}
                    if(s.phase==Result){
                        next.band(21,42,37,7);
                        next.label(21,42,11,daily->score().finished()?"Enter  Daily standings":"Enter  Continue");
                    }
                }
                if(!playing&&training){
                    next.band(19,2,35,0x1f);next.label(19,2,0x1f,"PRACTICE / GR #12 / 559 yds");
                    if(s.phase==Aim){
                        next.band(20,48,31,7);
                        next.label(20,48,10,s.green?"G Restart tee":"G Putt");
                        next.label(20,64,10,"T Switch tee");
                        next.band(21,2,77,7);
                        next.label(21,2,11,s.green?"Flat green. Tap Space for distance. No snap.":
                             "9/3 Club    W Wind    +/- mph    C Calm    V Random");
                    }else if(s.phase==Result){
                        next.band(21,42,37,7);
                        next.label(21,42,11,drill.score().finished()?"Enter Replay hole":"Enter Continue");
                        next.label(21,62,10,s.green?"G Restart tee":"G Putt");
                    }
                }
            }
            else if(view==Info){
                if(page=='L'){
                    next.label(5,5,14,"Daily play limit reached. Your saved round is safe.");
                    next.label(7,5,7,"Play resets at board midnight. Scores and help remain available.");
                    next.label(10,5,11,"Enter or Q  Clubhouse");
                }else if(page=='H')lengthMenu(next,current,rules,selection);
                else if(page=='R'||page=='C')leaders(next,records,courses,page=='C'?ranking:-1,tab);
                else if(page=='I'){roundHelp(next);next.band(22,0,79,7);next.label(22,5,11,"Enter or Q  Clubhouse");}
                else overview(next,courses,records,page,tab);
            }else if(view==Help&&playing){
                roundHelp(next);
                if(daily){
                    next.band(16,1,77,7);next.band(17,1,77,7);next.band(18,1,77,7);
                    next.label(16,5,10,"Daily Challenge    100% speed    No fee or payout");
                    next.label(17,5,7,"Resume this hole before midnight UTC. Each stroke saves.");
                    next.label(18,5,7,"Enter after finishing opens today's standings.");
                }
            }
            else instructions(next,view==Menu,board,mode.source);
            if(view==Home){
                next.label(16,34,12,screen.mode());
                next.label(22,5,screen.terminal.untested(screen.display.choice)?14:7,
                    screen.terminal.consoleOnly?"Classic 16 only on this console.":
                    screen.terminal.untested(screen.display.choice)?"Color mode (untested here)   M opens Display and Sound Options.":
                    "M opens options for colors, effects and clubhouse music.");
                next.label(4,38,14,"$"+std::to_string(records.cash()));
                if(round.active&&records.stake)next.label(20,5,13,"Wager $"+std::to_string(records.stake));
                next.label(3,5,8,board);
                next.label(17,26,network.store?13:8,"N");
                next.label(17,29,network.store?2:8,"Network Golf");
                club.draw(next,round,bool(network.store));
            }else if(view==Menu){
                next.label(19,5,14,"M");
                next.label(19,14,15,"Color mode");
                next.label(19,27,screen.rich()?10:11,screen.mode());
            }else if(view==Help){
                if(!playing)next.label(21,5,14,"M cycles colors. Z mutes. Open options in the clubhouse.");
            }else if(view==Card){
                next.label(22,57,11,"M  Colors");
            }else if(view==Course&&!(s.phase>=Power&&s.phase<=Flight)){
                if(s.phase==Result&&!s.green){
                    next.label(22,71,7,"M");next.label(22,73,8,"Mode");
                }else{
                    next.label(22,48,7,"M");next.label(22,50,8,"Colors");
                    if(screen.terminal.untested(screen.display.choice)){
                        next.band(22,48,31,7);
                        next.label(22,48,7,"M");
                        next.label(22,50,7,screen.display.choice==Graphics?"APC (HD)":screen.display.choice==TrueColor?"TrueColor":"XTerm 256");
                        next.label(22,60,14,"(untested here)");
                    }else next.label(22,58,7,screen.mode());
                }
            }
            if(view==Course&&audio.capable&&(audio.fxOK()||audio.musicOK())){
                next.label(1,72,7,"Z");
                next.label(1,74,audio.muted?14:8,audio.muted?"Muted":"Mute");
            }
            if(view==Menu&&gr!=courses.end())
                next.label(10,5,10,"3   Grand Rapids C.C.    Hole 12    Par 5    559 yards");
            if(view==Help&&!playing&&training){
                for(int y=14;y<=19;y++)next.band(y,0,79,7);
                next.label(14,5,11,"Grand Rapids #12   Full hole practice   No score saved");
                next.label(15,5,7,"Enter after each shot plays the next lie. Finish to replay.");
                next.label(16,5,7,"G starts a fresh 24 ft putt or restarts the tee. T switches tee.");
                next.label(17,5,7,"W changes wind, +/- speed, C calm, V random. X opens practice menu.");
                next.label(18,5,7,"The compass points where the wind pushes the ball.");
            }
            const auto scene=view==Home?hd::Club:view==Options?hd::Sample:
                view==Course?hd::Play:hd::Plain;
            graphics.draw(next,refresh,scene,view==Course?&s:nullptr,sample,audio,t,view==Options,playing);
            dirty=refresh=false;
            wake=Clock::now()+(s.phase==Flight&&graphics.visible==hd::Play?32ms:12ms);
        }
        d.poll();
        if(!input.ready(d)){d.sleep(5ms);continue;}
        auto evt=input.read(d,view==Options||view==Home||view==Network);
        if(!evt)continue;
        char k=command(*evt);
        // F belongs to the length tabs here, even on CP437-only boards.
        if(view==Info&&std::get_if<char32_t>(&evt->value)&&
           (page=='H'||page=='G'||page=='Y'||page=='P'||page=='C')&&(k=='F'||k=='B'||k=='A')){
            tab=k=='F'?RoundLength::Front:k=='B'?RoundLength::Back:RoundLength::All;
            if(page=='H'){selection=tab;changeView(Home);}
            dirty=true;continue;
        }
        if(!k)continue;
        dirty=true;
        // Arrows have the same gameplay commands as A, D, 8 and 2.
        // In a menu they must never trigger Abandon, Distances or Daily.
        const bool arrow=std::holds_alternative<od::extended_key>(evt->value);
        if(view==Home){
            if(arrow){club.move(club.keys(round,bool(network.store)),k);continue;}
            if(k=='\r')k=club.focus;
        }
        if(view==Home&&k=='N'&&network.store){
            network.menu.focus=0;
            network.select(0);changeView(Network);continue;
        }
        if(view==Network){
            if(network.rules){
                if(k=='\r'||k=='Q'||k==27||k=='H'||k=='?')network.rules=false;
                if(k==12)refresh=true;
                continue;
            }
            if(!network.board){
                if(arrow){network.menu.move(network.keys(),k);continue;}
                if(k=='\r')k=network.menu.focus;
                if(k=='H'||k=='?'){network.rules=true;continue;}
            }
            if(k=='R'||k==12){network.refresh();refresh=true;}
            else if(k==27||k=='Q'){
                if(network.board)network.select(0);
                else changeView(Home);
            }else if(network.board){
                if(k=='A')network.page=(network.page+network.pages-1)%network.pages;
                if(k=='D')network.page=(network.page+1)%network.pages;
            }else if(k=='T'||k=='Y')network.select(k=='T'?5:6);
            else if(k>='1'&&k<='4')network.select(k-'0');
            else if(k=='D'&&network.canPlay&&!limited(false)){
                net::Challenge challenge;
                if(challenge.day!=network.menuDay)continue;
                try{daily=network.store->resume(courses,network.key,challenge);}
                catch(const std::exception& e){
                    office.report("Daily save: "+string(e.what()));
                    network.store.reset();changeView(Home);continue;
                }
                if(daily){
                    network.menu.focus='D';
                    network.day=challenge.day;playing=true;committed=false;
                    changeView(Course);input.clear(d);
                }
            }
            continue;
        }
        if(view==Options){
            auto& choice=screen.display;
            bool literal=std::get_if<char32_t>(&evt->value)!=nullptr;
            if(k=='R'||k==12)refresh=true;
            else if(options.testing&&k!='S'&&k!='Q')options.testKey(audio,k);
            else if(k=='S'||k==27||k=='Q'){
                if(k=='S'){
                    if(screen.terminal.consoleOnly)choice=original;
                    records.options(choice.choice,audio.flags);
                }else choice=original;
                audio.endEdit(k=='S');
                changeView(Home);
            }else options.action(screen.terminal,choice,allowArt,audio,k,literal);
            continue;
        }
        if(view==Course&&k=='Z'){
            if(audio.capable&&(audio.fxOK()||audio.musicOK()))audio.toggle();
            continue;
        }
        if(view==Identity){
            if(k=='R'||k=='\r'||k=='H'||k=='Q'){
                records.selectName(k=='R',real);
                changeView(round.active?Resume:Home);input.clear(d);
            }
            continue;
        }
        if(view==Resume){
            if(k=='\r')startRound();
            if(k=='Q'||k=='M'||k==27)changeView(Home);
            if(k=='A'){changeView(Confirm);input.clear(d);}
            continue;
        }
        if(k=='R'&&view==Home){page='R';changeView(Info);continue;}
        if(k=='R'||k==12){refresh=true;continue;}
        if(view==Confirm){
            if(k=='Y'){records.abandon();office.report(online.label+" abandoned "+round.course.code);round.active=false;online.update(round);playing=false;changeView(Home);}
            if(k=='N'||k=='Q'||k==27||k=='\r')changeView(Home);
            continue;
        }
        if(view==Course && s.phase>=Power && s.phase<=Flight){
            if(k=='Q')homeAfterShot=true;
            if(k==' '){
                auto beforeKey=s.phase;
                s.key(k,now());checkpoint();shotAudio(s,beforeKey);
                if(s.phase!=beforeKey)input.clear(d);
            }
            continue;
        }
        if(k=='M'){
            if(view==Home){
                original=screen.display;audio.beginEdit();
                options={};changeView(Options);
            }else if(!screen.terminal.consoleOnly){
                screen.display.step(1,screen.terminal.hd);
                records.color(screen.display.choice);
            }
            continue;
        }
        if(k=='Q'){
            if(view!=Home)changeView(Home);
            continue;
        }
        if(view==Home&&k=='B')break;
        if(view==Home&&k=='A'&&round.active){
            changeView(Confirm);input.clear(d);continue;
        }
        if(view==Bet){
            if(k=='1'||k=='2'||k=='\r'){
                bet=k=='1'?prefs.rules.minimum:k=='2'?prefs.rules.maximum:0;
                if(records.cash()>=bet+records.due(selection)||!bet)startRound(true);
            }else if(k==27)changeView(Home);
            continue;
        }
        if(view==Info){
            if(k=='\r'||k==27||k=='X')changeView(Home);
            else if(page=='C'&&k>='1'&&k<'1'+int(courses.size()))ranking=k-'1';
            else if(page=='G'&&k>='1'&&k<'1'+int(courses.size())&&!round.active){
                selection=tab;current=courses[k-'1'];screen.colors.valid=false;round.complete=false;
                startRound();
            }
            continue;
        }
        if(view==Card){
            if(k=='S'||k=='\r'||k==27||k=='X')changeView(back);
            continue;
        }
        if(view==Home){
            tab=round.active?round.route:selection;
            if(k=='L'&&!round.active){page='H';changeView(Info);}
            else if(k=='C'||k=='P'||k=='Y'||k=='I'||k=='D'||(k=='G'&&!round.active)){page=k;changeView(Info);}
            else if(k=='T'){
                if(limited(false))continue;
                playing=false;
                if(!visited&&screen.terminal.graphical(screen.display.choice))beginDrill(false);
                visited=true;changeView(Course);
            }
            else if(k=='S'&&(round.active||round.complete)){back=Home;changeView(Card);}
            else if(k=='\r'||k=='G'){
                startRound();
            }
            continue;
        }
        if(view==Help||view==Menu){

            if(view==Menu&&(k=='1'||k=='2')){
                training=false;practiceShot.choose(k=='1'?Tee::Pines:Tee::Angel);
            }else if(view==Menu&&k=='3'&&gr!=courses.end())beginDrill(false);
            else if(view==Menu&&training&&(k=='G'||k=='T'))beginDrill(k=='G');
            else if(view==Menu && (k=='G'||k=='T')){
                if(s.green!=(k=='G'))s.change();else s.reset();
            }else if(k!='\r'&&k!=27&&k!='X'&&k!='H'&&k!='?')continue;
            changeView(Course);continue;
        }
        if(k=='X'||k==27){changeView(playing?Home:Menu);continue;}
        if(k=='?'||k=='H'){changeView(Help);continue;}
        if(playing){
            if(k=='S'&&!daily){back=Course;changeView(Card);continue;}
            if(s.phase==Result){
                if(k=='\r'){
                    if(daily){
                        if(daily->score().finished()){network.select(5);changeView(Network);}
                        else{daily->advance();committed=false;limited(false);}
                        input.clear(d);continue;
                    }
                    round.advance();online.update(round);committed=false;
                    if(round.complete){back=Home;changeView(Card);}
                    else limited(false);
                    input.clear(d);
                }
                continue;
            }
        }
        if(!playing&&training){
            if(k=='G'){beginDrill(!s.green);continue;}
            if(k=='T'){training=false;practiceShot.choose(Tee::Pines);continue;}
            if(s.phase==Result){
                if(k=='\r'){
                    if(drill.score().finished())beginDrill(false);
                    else drill.advance();
                    input.clear(d);
                }
                continue;
            }
            if(s.phase==Aim&&string_view("WC+=-V").find(k)!=string_view::npos){
                s.setWind(k);continue;
            }
        }else if(!playing&&k=='T'&&s.isAngel()&&gr!=courses.end()&&screen.terminal.graphical(screen.display.choice)){
            beginDrill(false);continue;
        }
        auto prev=s.phase;
        s.key(k,now());checkpoint();
        if(prev==Aim&&s.phase==Ready)audio.quietBird();
        shotAudio(s,prev);
        if(prev!=s.phase)input.clear(d);
    }
    if(d.connection()!=od::connection::disconnected){
        audio.shutdown();
        d.set_attribute(7);d.clear_screen();
        d.println(mode.local?"BBS Golf local session complete.":"BBS Golf returning to the BBS.");
    }
}
} // namespace golf

namespace golf {
int launch(int argc,char**argv){
    if(argc==2 && string_view(argv[1])=="--version"){std::cout<<"BBS Golf "<<version<<" | " GOLF_PLATFORM " | OpenDoors 6.4.0-dev\n";return 0;}
    if(argc==2 && string_view(argv[1])=="--help"){std::cout<<usage;return 0;}
#ifdef _WIN32
    wchar_t path[32768];
    auto len=GetModuleFileNameW(nullptr,path,32768);
    if(!len||len>=32768)fail("Cannot locate executable.");
#else
    ::umask(0077);
    std::signal(SIGPIPE,SIG_IGN);
#ifdef __FreeBSD__
    int mib[]={CTL_KERN,KERN_PROC,KERN_PROC_PATHNAME,-1};
    char path[PATH_MAX]{};
    size_t len=sizeof(path);
    if(sysctl(mib,4,path,&len,nullptr,0)!=0 || len<2 || path[0]!='/' || path[len-1]!='\0')
        fail("Cannot locate executable.");
#else
    const auto path=fs::read_symlink("/proc/self/exe");
#endif
#endif
    const auto root=fs::path(path).parent_path();
    const char* drp=std::getenv("BBSDEV_DRP");
    bool hosted=drp!=nullptr || std::getenv("DOORDROP_INI")!=nullptr;
    string arg=argc==2?argv[1]:"";
    if(arg=="--check-hub"){
        if(hosted)fail("Use Sysop commands outside a caller session.");
        Settings settings;
        if(fs::exists(root/iniName))readSpeed(root/iniName,settings);
        return net::checkHub(settings.network);
    }
    if(argc==3&&string_view(argv[1])=="--import-net")arg=argv[1];
    if(arg=="--sync"||arg=="--net-worker"||arg=="--import-net"){
        if(hosted&&arg!="--net-worker")fail("Use Sysop commands outside a caller session.");
        Settings settings;
        ensureConfig(root);readSpeed(root/iniName,settings);validatePaths(root,settings);
        Office office(root,settings);
        Gate gate(office.lock());
        if(!gate.acquire(false))return 2;
        return net::sync(office,arg=="--net-worker",arg=="--import-net",argc==3?fs::path(argv[2]):fs::path{});
    }
    bool menu=argc==1&&!hosted;
    if(menu||arg=="--check"||arg=="--maint"||arg=="--editor"){
        if(hosted)fail("Sysop commands are unavailable in a BBS session.");
        int result=tools(root,menu?"menu":arg);
        if(result!=playLocal)return result;
    }
    auto mode=menu?Launch{"Local console","",true}:options(argc,argv);
    Settings prefs;
    ensureConfig(root);
    int speed=readSpeed(root/iniName,prefs);
    validatePaths(root,prefs);
    Courses courses;
    for(const auto& spec:catalog){
        if(prefs.disabled.find(","+string(spec.code)+",")!=string::npos)continue;
        try{
            Pines c{};loadPines(c,fs::path(path).parent_path()/"courses",spec);
            courses.push_back(std::move(c));
        }catch(const std::exception& e){std::cerr<<"Skipping "<<spec.code<<": "<<e.what()<<"\n";}
    }
    if(prefs.postgres&&!mode.path.empty()&&std::ssize(courses)!=std::count_if(std::begin(catalog),std::end(catalog),[&](auto& c){return prefs.disabled.find(","+string(c.code)+",")==string::npos;}))fail("Check shared course files.");
    if(courses.empty())fail("No valid course files.");
    // OpenDoors rejects an empty account before it gives us the socket.
    if(prefs.postgres&&mode.drp&&mode.id.empty())
        fail("PostgreSQL requires a stable, nonzero caller ID on BBSDEV.DRP line 5.");
    // OpenDoors temporarily switches the local console to CP437 during
    // startup. Remember its actual encoding before opening that session.
#ifdef _WIN32
    if(mode.local)mode.localUtf8=GetConsoleOutputCP()==CP_UTF8;
#else
    mode.localUtf8=mode.local;
#endif
    auto builder=od::door::builder();
    builder.program("BBS Golf",version).errors(od::encoding_errors::replace);
#ifndef _WIN32
    if(mode.local){
        winsize ws{};
        if(!isatty(STDIN_FILENO)||ioctl(STDOUT_FILENO,TIOCGWINSZ,&ws)||ws.ws_col<80||ws.ws_row<24)
            fail("Use a local UTF-8 terminal at least 80 columns by 24 rows.");
    }
#endif
    if(mode.legacyNode) builder.node(mode.legacyNode);
    if(!mode.session.empty()) GolfOpenDoorsSession(mode.session.c_str());
    else if(mode.path.empty()) builder.local();
    else if(!mode.drp) builder.drop_file(mode.path);
    if(!mode.local){
        // Room for a bounded CTerm cache listing and split key reports.
        od_control.od_in_buf_size=16384;
        builder.silent();
    }
    return builder.run([&](od::door& d){
        if(mode.local!=(d.connection()==od::connection::local)) fail("Unexpected connection mode. Check the drop file.");
        // OpenDoors reserves local Up/Down for changing the time limit.
        // Release only those default bindings for this practice session.
        if(mode.local){
            if(od_control.key_moretime==(OD_KEY_UP<<8)) od_control.key_moretime=0;
            if(od_control.key_lesstime==(OD_KEY_DOWN<<8)) od_control.key_lesstime=0;
        }
        try{play(d,mode,speed,courses,fs::path(path).parent_path(),prefs);}
        catch(const std::exception& e){
            std::cerr<<"BBS Golf: "<<e.what()<<"\n";
            d.set_attribute(12);d.clear_screen();
            if(auto error=dynamic_cast<const StorageError*>(&e))d.println(error->what());
            else d.println("Cannot continue. Ask your Sysop to check the game files.");
            d.println("Returning to host. Only committed strokes count.");
            d.sleep(1800ms);
        }
        return 0;
    });
}
}
int main(int argc,char**argv) try {
    return golf::launch(argc,argv);
} catch(const opendoors::error& e){
    if(e.code()==opendoors::errc::disconnected || e.code()==opendoors::errc::session_ended) return 0;
    std::cerr<<"BBS Golf: "<<e.what()<<"\n";return 2;
} catch(const std::exception& e){
    std::cerr<<"BBS Golf: "<<e.what()<<"\n";return 2;
}
