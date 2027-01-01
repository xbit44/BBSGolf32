#pragma once
// Standalone audio. One instance per call. No BBS data, device volume,
// physics random generator, or scoring state is shared with the mixer.
#include <cstdint>
#include <span>
#ifdef _WIN32
#include <mmsystem.h>
#ifdef _MSC_VER
#pragma comment(lib,"winmm.lib")
#endif
#endif
namespace golf::sound {
using Sample=std::int16_t;
using Samples=std::vector<Sample>;
using Span=std::span<const Sample>;
constexpr int rate=16000, packet=rate*2;
enum Cue { Woods,Iron,Wedge,Putt,Fairway,Green,Rough,Sand,Water,Tree,Cup,
           Birds1,Birds2,Birds3,Ohh,Polite,Applause,Cheer,Roar,Count,None };
struct Description {const char *file,*name;};
constexpr Description names[Count]={
    {"wood","Wood swing"},{"iron","Iron swing"},{"wedge","Wedge swing"},{"putter","Putter tap"},
    {"fairway","Fairway"},{"green","Green"},{"rough","Rough"},{"sand","Bunker"},{"water","Splash"},
    {"tree","Tree thunk"},{"cup","In the cup"},{"birds1","Robin"},{"birds2","Finch"},{"birds3","Songbirds"},
    {"ohh","Gallery - Ohhh!"},{"polite","Polite claps"},{"applause","Applause"},
    {"cheer","Birdie cheer"},{"roar","Eagle / ace roar"}
};
constexpr int gainForPower(int power){return 20+80*std::clamp(power,0,100)/100;}
inline Cue strike(const Shot& shot){
    return shot.green?Putt:shot.club<3?Woods:shot.club<10?Iron:Wedge;
}
struct Finish {Cue lie=None,reaction=None;};
inline Finish outcome(const Shot& shot,const Round* game){
    const auto b=shot.path.stop;
    const bool holed=game?game->score().holed:shot.green&&b==shot.pin();
    if(holed){
        if(!game)return {Cup,None};
        int strokes=game->score().strokes(),vs=strokes-game->hole().par;
        return {Cup,strokes==1||vs<=-2?Roar:vs==-1?Cheer:vs==0?Applause:vs==1?Polite:Ohh};
    }
    // A penalty may have moved the new lie onto dry land already.
    bool penalty=game?game->relief:!inside(b);
    char tile=game?(penalty?game->hole().field.at(Position{shot.path.dx/(shot.green?3.:1.),
                    shot.path.dy/(shot.green?3.:1.)}.fieldCell(game->hole())):game->pos.lie)
                  :inside(b)?shot.tile(b):'!';
    Cue lie=shot.path.tree?Tree:tile=='w'?Water:penalty?None:tile=='s'?Sand:
        tile=='g'?Green:tile=='r'||tile=='#'||tile=='T'?Rough:Fairway;
    return {lie,game&&(penalty||shot.path.tree||game->score().finished())?Ohh:None};
}
inline Sample decodeMu(unsigned char byte){
    unsigned v=byte^255;
    int m=int(((v&15)*8+132)<<((v>>4)&7))-132;
    return Sample(v&128?-m:m);
}
inline unsigned char encodeMu(int x){
    unsigned m=std::min(std::abs(x),32635)+132;
    int shift=int(std::bit_width(m))-8;
    return static_cast<unsigned char>((x<0?127:255)^(shift*16+((m>>(shift+3))&15)));
}
// Load only bounded, regular WAV files under the program's audio directories.
// All mixer and remote channel positions use the same 16 kHz sample clock.
inline bool ordinary(const fs::path& p){
    std::error_code ec;
#ifdef _WIN32
    auto attr=GetFileAttributesW(p.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES||(attr&FILE_ATTRIBUTE_REPARSE_POINT))return false;
#endif
    auto stat=fs::symlink_status(p,ec);
    return !ec&&(fs::is_directory(stat)||fs::is_regular_file(stat));
}
inline Samples readWave(const fs::path& path,bool music){
    std::error_code ec;
    if(!ordinary(path)||!fs::is_regular_file(path,ec))return {};
    auto size=fs::file_size(path,ec);
    if(ec||size<44||size>(music?64u*1024*1024:512u*1024))return {};
    std::ifstream in(path,std::ios::binary);
    string data(size_t(size),0);
    if(!in.read(data.data(),std::streamsize(size)))return {};
    auto byte=[&](size_t i){return unsigned(static_cast<unsigned char>(data[i]));};
    auto word=[&](size_t i){return byte(i)+(byte(i+1)<<8);};
    auto num=[&](size_t i){return word(i)+(word(i+2)<<16);};
    if(data.compare(0,4,"RIFF")||data.compare(8,4,"WAVE")||num(4)!=size-8)return {};
    unsigned tag=0,hz=0,ch=0,bits=0,align=0,len=0;
    size_t offset=0;
    for(size_t pos=12;pos+8<=size;){
        auto n=num(pos+4);
        if(n>size-pos-8)return {};
        if(!data.compare(pos,4,"fmt ")){
            if(n<16||tag)return {};
            tag=word(pos+8);ch=word(pos+10);hz=num(pos+12);
            align=word(pos+20);bits=word(pos+22);
        }else if(!data.compare(pos,4,"data")){
            if(offset)return {};
            offset=pos+8;len=n;
        }
        pos+=8+n+(n&1);
    }
    if((ch!=1&&ch!=2)||hz<8000||hz>48000||!len||
       !((tag==1&&(bits==8||bits==16))||(tag==7&&bits==8))||
       align!=ch*(bits/8)||len%align)return {};
    unsigned frames=len/align;
    if(frames<hz/(music?1:100)||frames>hz*(music?300:2))return {};
    auto one=[&](size_t i)->int{
        if(tag==7)return decodeMu(static_cast<unsigned char>(byte(i)));
        return bits==8?(int(byte(i))-128)*256:int(Sample(word(i)));
    };
    auto mono=[&](size_t i){
        auto j=offset+i*align;
        return ch==1?one(j):(one(j)+one(j+bits/8))/2;
    };
    Samples out(size_t(std::uint64_t(frames)*rate/hz));
    for(size_t i=0;i<out.size();++i){
        auto p=std::uint64_t(i)*hz;
        auto j=unsigned(p/rate),k=std::min(j+1,frames-1);
        out[i]=Sample(mono(j)+(mono(k)-mono(j))*int(p%rate)/rate);
    }
    return out;
}
inline string wave(Span pcm){
    string b="RIFF";
    auto put=[&](size_t v,int n=4){for(int i=0;i<n;++i){b+=char(v&255);v>>=8;}};
    size_t len=pcm.size();
    put(len+50+(len%2));b+="WAVEfmt ";put(18);put(7,2);put(1,2);
    put(rate);put(rate);put(1,2);put(8,2);put(0,2);
    b+="fact";put(4);put(len);b+="data";put(len);
    for(auto value:pcm)b+=char(encodeMu(value));
    if(len%2)b+=char(0);
    return b;
}
inline string base64(string_view bytes){
    constexpr char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    string text;text.reserve((bytes.size()+2)/3*4);
    unsigned bits=0,n=0;
    for(unsigned char c:bytes){
        bits=(bits<<8)|c;
        n+=8;
        while(n>=6){n-=6;text+=alphabet[(bits>>n)&63];}
    }
    if(n)text+=alphabet[(bits<<(6-n))&63];
    while(text.size()%4)text+='=';
    return text;
}
inline string cacheKey(string_view data){
    // Stable content-based filenames. Never interpolate a path or caller text.
    std::uint64_t h=14695981039346656037ull;
    for(unsigned char byte:data)h=(h^byte)*1099511628211ull;
    std::ostringstream name;
    name<<"bg31_"<<std::hex<<std::setw(16)<<std::setfill('0')<<h<<".wav";
    return name.str();
}
class LocalOutput {
#ifdef _WIN32
    HWAVEOUT device=nullptr;
    struct Buffer { WAVEHDR h{};std::array<Sample,320> data{}; };
    std::array<Buffer,5> blocks{};
    size_t current=0;
    static WAVEFORMATEX format(){return {WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};}
    void close(){
        if(!device)return;
        waveOutReset(device);
        for(auto& b:blocks)if(b.h.dwFlags&WHDR_PREPARED)
            waveOutUnprepareHeader(device,&b.h,sizeof(WAVEHDR));
        waveOutClose(device);device=nullptr;
    }
#endif
public:
    static bool available(){
#ifdef _WIN32
        auto fmt=format();
        return waveOutGetNumDevs()&&waveOutOpen(nullptr,WAVE_MAPPER,&fmt,0,0,WAVE_FORMAT_QUERY)==MMSYSERR_NOERROR;
#else
        return false;
#endif
    }
    LocalOutput()=default;
    LocalOutput(const LocalOutput&)=delete;
    ~LocalOutput(){
#ifdef _WIN32
        close();
#endif
    }
    template<class Render> bool service(bool active,Render mix){
#ifdef _WIN32
        if(!active)return true;
        if(!device){
            auto fmt=format();
            if(waveOutOpen(&device,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR)return false;
            for(auto& b:blocks){
                b.h.lpData=reinterpret_cast<char*>(b.data.data());b.h.dwBufferLength=sizeof(b.data);
                if(waveOutPrepareHeader(device,&b.h,sizeof(WAVEHDR))){close();return false;}
            }
        }
        for(size_t i=0;i<blocks.size();++i){
            auto& b=blocks[current];
            if(b.h.dwFlags&WHDR_INQUEUE)break;
            for(auto& sample:b.data)sample=mix();
            if(waveOutWrite(device,&b.h,sizeof(WAVEHDR))){close();return false;}
            current=(current+1)%blocks.size();
        }
        return true;
#else
        (void)active;(void)mix;return false;
#endif
    }
};

class Session {
    using Time=Clock::time_point;
    fs::path root;
    bool local;
    LocalOutput output;
    std::function<void(string_view)> send;
    std::set<string> cached;
    std::minstd_rand rng{unsigned(Clock::now().time_since_epoch().count())};
    std::vector<fs::path> tracks;
    size_t index=0,bookmark=0;
    std::shared_ptr<Samples> song;
    std::array<Samples,Count> sounds;
    std::array<bool,Count> available{};
    struct Voice { Span samples; int volume=0; };
    std::array<Voice,4> voices{};
    bool onCourse=false,closing=false,running=false,usedMusic=false,usedFx=false;
    bool nextSong=false;
    int musicGain=0,rampLeft=0;
    float currentGain=0,increment=0;
    Time nextBird{},galleryAt{},wireEnd{},started{};
    Cue gallery=None;
    size_t sentUntil=0,startFrame=0;
    static constexpr int fade=500;
    struct Snapshot {
        size_t index{},position{};
        std::shared_ptr<Samples> song;
        Flags flags;
    } saved;
    int random(int lo,int hi){return std::uniform_int_distribution<int>(lo,hi)(rng);}
    void apc(const string& s){
        string data="\x1b_SyncTERM:"+s+"\x1b\\";
        // Bounded writes even for a complete two-second patch.
        for(size_t i=0;i<data.size();i+=2048)send(string_view(data).substr(i,2048));
    }
    void flush(int channel,int ms=0){
        apc("A;Flush;C="+std::to_string(channel)+(ms?";O="+std::to_string(ms):""));
    }
    void queue(int channel,Span data,int gain,bool first=false,bool partial=false){
        string encoded=wave(data);
        string name=partial?"bg31_seek.wav":cacheKey(encoded);
        if(partial||!cached.contains(name)){
            apc("C;S;"+name+";"+base64(encoded));
            if(!partial)cached.insert(name);
        }
        auto slot=std::to_string(220+channel);
        apc("A;Load;S="+slot+";"+name);
        apc("A;Queue;C="+std::to_string(channel)+";S="+slot+";V="+
            std::to_string(gain)+(first?";I="+std::to_string(fade):""));
    }
    bool loadSong(){
        if(song)return true;
        while(!tracks.empty()){
            auto audio=readWave(tracks[index],true);
            if(!audio.empty()){
                song=std::make_shared<Samples>(std::move(audio));
                return true;
            }
            tracks.erase(tracks.begin()+index);
            if(tracks.empty())break;
            index%=tracks.size();

        }
        return false;
    }
    void volume(int target,int ms){
        musicGain=target;
        if(local){
            rampLeft=ms*rate/1000;
            if(rampLeft)increment=(float(target)-currentGain)/float(rampLeft);
            else currentGain=float(target);
        }else apc("A;Volume;C=8;V="+std::to_string(target)+";T="+std::to_string(ms));
    }
    size_t position(Time now)const{
        if(local||!running||!song)return bookmark;
        auto elapsed=std::max<long long>(0,std::chrono::duration_cast<Ms>(now-started).count());
        return size_t((startFrame+elapsed*rate/1000)%song->size());
    }
    void stopMusic(int ms){
        nextSong=false;
        if(!running&&!musicGain)return;
        if(local)volume(0,ms);
        else{
            bookmark=position(Clock::now()+Ms(ms));
            flush(8,ms);
            musicGain=0;
        }
        running=false;
    }
    void stopFx(){
        voices={};gallery=None;
        if(!local&&usedFx)for(int ch=9;ch<=12;++ch)flush(ch);
        usedFx=false;
    }
    void wireMusic(Time now){
        // Keep one section ahead, not an entire track. Reuse cached whole
        // sections across calls. A seek overwrites one temporary cache file.
        if(wireEnd>now+850ms)return;
        if(multi()&&!sentUntil&&wireEnd!=Time{}){
            if(now>=wireEnd)nextSong=true;
            return;
        }
        size_t n=std::min(packet-sentUntil%packet,song->size()-sentUntil);
        bool first=wireEnd==Time{};
        queue(8,Span(*song).subspan(sentUntil,n),100,first,sentUntil%packet!=0);
        auto tick=Clock::now();
        if(first){started=tick;wireEnd=tick;}
        if(wireEnd<tick){
            started=tick;startFrame=sentUntil;wireEnd=tick;
        }
        wireEnd+=std::chrono::microseconds(n*1000000LL/rate);
        sentUntil=(sentUntil+n)%song->size();
    }
    Sample mix(){
        float sample=0;
        if(rampLeft){currentGain+=increment;if(!--rampLeft)currentGain=float(musicGain);}
        if(song&&!nextSong&&(running||currentGain>0)){
            sample=(*song)[bookmark]*currentGain/100.f;
            bookmark=(bookmark+1)%song->size();
            if(!bookmark&&multi()&&running)nextSong=true;
        }
        for(auto& v:voices)if(!v.samples.empty()){
            sample+=float(v.samples.front()*v.volume)/100.f;
            v.samples=v.samples.subspan(1);
        }
        return Sample(std::clamp(sample,-32768.f,32767.f));
    }
    void scheduleBird(Time now){nextBird=now+std::chrono::seconds(random(30,90));}
public:
    bool capable,allowMusic,allowFx,muted=false;
    Flags flags;
    Session(const fs::path& base,bool isLocal,bool remote,bool musicOK,bool effectsOK,
            Flags preferences,std::set<string> cache,std::function<void(string_view)> write)
        :root(base/"audio"),local(isLocal),send(std::move(write)),cached(std::move(cache)),
        capable(local?LocalOutput::available():remote),allowMusic(musicOK),allowFx(effectsOK),flags(preferences){
        if(!capable||!ordinary(root))return;
        std::error_code ec;
        if(allowMusic&&ordinary(root/"music")){
            fs::directory_iterator it(root/"music",ec);
            for(;!ec&&it!=fs::directory_iterator{}&&tracks.size()<64;it.increment(ec)){
                auto p=it->path();auto title=p.stem().u8string();
                auto ext=p.extension().u8string();
                for(auto& c:ext)if(c>=u8'A'&&c<=u8'Z')c=char8_t(c+32);
                if(ext!=u8".wav")continue;
                if(title.empty()||title.size()>48||!std::all_of(title.begin(),title.end(),
                        [](char8_t c){return c>=32&&c<=126;}))continue;
                if(ordinary(p)&&it->is_regular_file(ec))tracks.push_back(p);
            }
            std::shuffle(tracks.begin(),tracks.end(),rng);
        }
        if(allowFx&&ordinary(root/"effects"))for(int i=0;i<Count;++i){
            auto path=root/"effects"/(string(names[i].file)+".wav");
            available[i]=ordinary(path);
        }
    }
    ~Session(){try{shutdown();}catch(...){}}
    void shutdown(){
        if(closing)return;
        closing=true;
        if(!local&&usedMusic){flush(8);volume(100,0);}
        stopFx();
    }
    bool localPlay()const{return local;}
    void stopTest(){stopFx();}
    bool musicOK()const{return capable&&allowMusic&&!tracks.empty();}
    bool fxOK()const{return capable&&allowFx&&std::find(available.begin(),available.end(),true)!=available.end();}
    bool multi()const{return musicOK()&&tracks.size()>1;}
    bool audible()const{return flags.fx&&fxOK()&&!muted;}
    string title()const{return tracks.empty()?"No music files":tracks[index].stem().string();}
    void beginEdit(){saved={index,position(Clock::now()),song,flags};}
    void endEdit(bool save){
        stopFx();
        if(!save){
            flags=saved.flags;
            if(index!=saved.index||song!=saved.song){
                stopMusic(0);index=tracks.empty()?0:saved.index%tracks.size();
                bookmark=saved.position;song=saved.song;
            }
        }
        saved.song.reset();
        apply();
    }
    void next(){
        if(!multi())return;
        stopMusic(0);index=(index+1)%tracks.size();bookmark=0;song.reset();
        flags.music=true;apply();
    }
    void apply(){
        if(!audible())stopFx();
        if(!musicOK()||!flags.music||muted||onCourse){
            if(running)stopMusic(onCourse?fade:100);
            return;
        }
        if(!loadSong())return;
        int target=flags.musicLevel*6;
        if(!running){
            if(!local){
                if(!usedMusic)flush(8);
                usedMusic=true;wireEnd={};sentUntil=startFrame=bookmark;started=Clock::now();
            }
            volume(target,local?fade:0);running=true;
        }else if(target!=musicGain)volume(target,90);
    }
    void course(bool value){
        if(value==onCourse)return;
        onCourse=value;
        if(value)scheduleBird(Clock::now());
        else stopFx();
        apply();
    }
    void toggle(){muted=!muted;apply();}
    bool play(Cue cue,int gain=100,bool preview=false){
        if(cue>=Count||!fxOK()||muted||(!preview&&!flags.fx)||!available[cue])return false;
        auto& data=sounds[cue];
        if(data.empty()){
            data=readWave(root/"effects"/(string(names[cue].file)+".wav"),false);
            if(data.empty()){available[cue]=false;return false;}
        }
        // Keep a short putt audible even when the ball drops immediately.
        int bus=preview?0:cue>=Ohh?2:cue>=Birds1?1:cue>=Fairway?3:0;
        int v=std::clamp(flags.fxLevel*gain/10,1,100);
        if(local)voices[bus]={data,v};
        else{
            usedFx=true;
            flush(bus+9);
            queue(bus+9,data,v);
        }
        return true;
    }
    void quietBird(){
        if(local)voices[1]={};
        else if(usedFx)flush(10);
    }
    void hit(const Shot& s){if(audible())play(strike(s),gainForPower(s.power));}
    void landed(const Shot& s,const Round* r,bool practiceOnly=false){
        if(!audible())return;
        auto result=outcome(s,r);
        if(result.lie!=None)play(result.lie);
        gallery=practiceOnly?None:result.reaction;galleryAt=Clock::now()+325ms;
    }
    bool tick(Time now,bool idle){
        if(!capable)return false;
        if(nextSong&&running&&multi()){next();return true;}
        if(onCourse&&audible()){
            if(gallery!=None&&now>=galleryAt){
                play(gallery);gallery=None;
            }else if(idle&&now>=nextBird){
                play(Cue(random(Birds1,Birds3)));scheduleBird(now);
            }
        }
        if(local){
            bool active=running||rampLeft;
            for(auto& v:voices)active|=!v.samples.empty();
            if(!output.service(active,[this]{return mix();})){capable=false;return true;}
        }else if(running)wireMusic(now);
        return false;
    }
};
} // namespace golf::sound
