#define main golfDoorEntry
#include "../main.cpp"
#undef main
#include <cassert>
using namespace golf;
using namespace golf::sound;
static size_t occurrences(const string& stream,string_view token){
    size_t n=0,at=0;
    while((at=stream.find(token,at))!=stream.npos){++n;at+=token.size();}
    return n;
}
int main(int argc,char** argv){
    assert(argc==3);
    auto root=fs::absolute(argv[1]).parent_path();
    assert(readWave(root/"audio/music/Morning Tee.wav",true).size()==120*rate);
    for(auto& c:names){
        auto fx=readWave(root/"audio/effects"/(string(c.file)+".wav"),false);
        assert(!fx.empty()&&fx.size()<=packet&&*std::max_element(fx.begin(),fx.end())>400);
    }
    for(int mode=0;mode<5;++mode)for(int m=1;m<=10;++m)for(int e=1;e<=10;++e)
        for(int f=0;f<4;++f){
            Flags x{bool(f&1),bool(f&2),m,e};
            int word=x.pack(mode);
            assert(Flags::unpack(word)==x&&Flags::mode(word)==mode);
        }
    assert(Flags::mode(-1)==3&&Flags::unpack(999)==Flags{});
    for(int b=0;b<256;++b){
        auto v=decodeMu(static_cast<unsigned char>(b));
        assert(decodeMu(encodeMu(v))==v);
    }
    assert(gainForPower(30)<gainForPower(100));
    assert(gainForPower(109)==100);
    assert(base64("hello")=="aGVsbG8=");
    fs::create_directories(argv[2]);
    auto bad=fs::path(argv[2])/"bad.wav";
    { std::ofstream out(bad,std::ios::binary);out<<wave(Samples(1000)).substr(0,99); }
    assert(readWave(bad,false).empty());
    Pines course;loadPines(course,argv[1],catalog[0]);
    Round r(course,100);r.begin();auto& s=r.shot;
    s.club=0;assert(strike(s)==Woods);
    s.club=9;assert(strike(s)==Iron);
    s.club=11;assert(strike(s)==Wedge);
    s.green=true;assert(strike(s)==Putt);
    s.path.stop=s.pin();assert(outcome(s,nullptr).lie==Cup&&outcome(s,nullptr).reaction==None);
    s.green=false;s.path.tree=true;
    assert(outcome(s,&r).lie==Tree&&outcome(s,&r).reaction==Ohh);
    r.scores[r.index].holed=true;
    for(int i=-2;i<=2;++i){
        r.scores[r.index].swings=r.hole().par+i;
        auto z=outcome(s,&r);assert(z.lie==Cup);
        assert(z.reaction==(i==-2?Roar:i==-1?Cheer:i==0?Applause:i==1?Polite:Ohh));
    }
    r.scores[r.index].swings=1;assert(outcome(s,&r).reaction==Roar);
    r.scores[r.index]={};s.path.tree=false;r.relief=true;
    s.path.dx=-10000;s.path.dy=0;
    assert(outcome(s,&r).reaction==Ohh&&outcome(s,&r).lie==None);
    bool wet=false;
    for(int y=0;y<16;++y)for(int x=0;x<60;++x)if(r.hole().field.at({x,y})=='w'){
        auto h=r.hole().field.hole;
        s.path.dx=10.*(x-h.x);s.path.dy=25.*(y-h.y);
        assert(outcome(s,&r).lie==Water);wet=true;
    }
    r.relief=false;
    for(auto [tile,expected]:{std::pair{'.',Fairway},{'r',Rough},{'#',Rough},{'s',Sand},{'g',Green}}){
        r.pos.lie=tile;assert(outcome(s,&r).lie==expected);
    }
    string wire;
    auto rng=s.rng;
    {
        Session preview(root,false,true,true,true,{},{},[&](string_view b){wire+=b;});
        Display choice;
        Terminal term;
        OptionsMenu menu;
        auto press=[&](char key,bool literal=true){
            menu.action(term,choice,true,preview,key,literal);
        };
        press('2',false);
        assert(menu.focus==OptionsMenu::Art&&!choice.unicode);
        press('\r');assert(choice.unicode);
        press('\r');assert(!choice.unicode);
        press('2');assert(choice.unicode);
        press('U');assert(!choice.unicode);
        press('1');assert(menu.focus==OptionsMenu::Colors&&choice.choice==Classic);
        press('A');assert(choice.choice==Automatic);
        for(int mode=0;mode<4;mode++){
            press('\r');assert(choice.choice==mode&&menu.focus==OptionsMenu::Colors);
        }
        for(char key:{'3','4'}){
            auto& enabled=key=='3'?preview.flags.fx:preview.flags.music;
            auto& level=key=='3'?preview.flags.fxLevel:preview.flags.musicLevel;
            press(key);
            assert(enabled&&level==(key=='3'?7:3));
            int original=level;
            press('\r');assert(!enabled&&level==original);
            press('\r');assert(enabled&&level==original);
            press(key);assert(!enabled&&level==original);
            press('A');assert(!enabled&&level==original);
            for(int v=1;v<=10;++v){
                press('D');assert(enabled&&level==v);
                press(key);assert(!enabled&&level==v);
                press(key);assert(enabled&&level==v);
            }
            press('D');assert(enabled&&level==10);
            for(int v=9;v>0;--v){press('A');assert(enabled&&level==v);}
            press('A');assert(!enabled&&level==1);
            press(key);assert(enabled&&level==1);
        }
        press('O');
        assert(!preview.flags.fx&&!preview.flags.music);
        auto before=preview.flags;
        press('T');assert(menu.testing);
        menu.testKey(preview,'8');assert(menu.effect==Count-1);
        menu.testKey(preview,'2');assert(menu.effect==0);
        wire.clear();menu.testKey(preview,' ');
        assert(preview.flags==before&&wire.find(";V=10")!=string::npos);
        wire.clear();menu.testKey(preview,'\r');
        assert(menu.testing&&preview.flags==before&&wire.find(";V=10")!=string::npos);
        menu.testKey(preview,27);assert(!menu.testing&&preview.flags==before);
        std::cout<<"PASS menu selection, numbered toggles, bounded volume, silent preferences and audition\n";
    }
    wire.clear();
    Session remote(root,false,true,true,true,{true,true,3,7},{},[&](string_view b){wire+=b;});
    remote.apply();remote.course(true);
    auto now=Clock::now();
    wire.clear();
    remote.tick(now+29s,true);remote.tick(now+91s,false);
    assert(wire.empty());
    remote.tick(now+92s,true);remote.tick(now+115s,true);
    assert(occurrences(wire,"A;Queue;C=10;")==1);
    remote.quietBird();wire.clear();
    s.path.tree=true;remote.hit(s);remote.landed(s,&r);
    remote.tick(now+1s,false);remote.tick(now+3s,false);
    assert(occurrences(wire,"Queue;C=11;")==1&&occurrences(wire,"Queue;C=9;")==1&&occurrences(wire,"Queue;C=12;")==1);
    wire.clear();remote.landed(s,nullptr);remote.tick(now+5s,false);
    assert(occurrences(wire,"Queue;C=11;")==0);
    remote.toggle();wire.clear();remote.hit(s);remote.landed(s,&r);remote.tick(now+300s,true);
    assert(wire.empty()&&s.rng==rng);
    remote.shutdown();
    wire.clear();
    Session music(root,false,true,true,true,{true,false,3,7},{},[&](string_view b){wire+=b;});
    music.apply();now=Clock::now();
    for(int i=0;i<=1200;++i)music.tick(now+Ms(i*100),false);
    assert(occurrences(wire,"C;S;")==60&&occurrences(wire,"A;Queue;C=8;")==61);
    auto offset=wire.size();
    for(int i=1201;i<=2400;++i)music.tick(now+Ms(i*100),false);
    assert(occurrences(wire,"C;S;")==60&&occurrences(wire,"A;Queue;C=8;")==121);
    std::cout<<"PASS exact 120s, 19 effects, 2000 preference combinations, club and terrain, score, practice, gallery, bird and mute rules. Wet GP1 "<<wet<<". Wire bytes "<<offset<<", cached loop "<<wire.size()-offset<<".\n";
}
