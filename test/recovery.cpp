#define main golfDoorEntry
#include "../main.cpp"
#undef main
#include <cassert>
using namespace golf;
int main(int argc,char** argv){
    assert(argc==3&&!fs::exists(argv[2]));
    Pines holes{};loadPines(holes,argv[1]);
    Round r(holes,100);
    auto path=fs::path(argv[2]);
    int shots=0,greens=0,pen=0;
    for(int run=0;run<6;run++){
        r.shot.rng.seed(2112+run);
        r.begin();
        {Records f(path,"player","Test","",false);f.persist(r,true);}
        while(r.active){
            Round live(holes,100);
            Records f(path,"player","Test","",false);f.load(live);
            assert(live.active&&live.index==r.index&&live.pos.x==r.pos.x&&live.pos.y==r.pos.y&&live.pos.lie==r.pos.lie);
            assert(live.shot.wind.from==r.shot.wind.from&&live.shot.wind.mph==r.shot.wind.mph);
            assert(live.shot.rng==r.shot.rng&&cardText(live)==cardText(r));
            if(live.shot.green)++greens;
            for(auto* q:{&r,&live}){
                auto& s=q->shot;
                s.power=std::clamp(int(std::round(100*std::hypot(s.dx,s.dy)/s.maxCarry())),2,100);
                s.hit(Ms{},run%2&&!s.green?-3:0);
            }
            f.launch(live);++shots;
            r.shot.update(Ms{60000});r.settle();
            if(r.relief)++pen;
            r.advance();
            if(!r.active){
                assert(f.value("select count(*) from rounds where status='done'")==run+1);
                assert(f.value("select relative from rounds where id=?",f.game)==r.relative());
                bool rejected=false;
                try{f.launch(live);}catch(StorageError&){rejected=true;}
                assert(rejected);
            }
        }
    }
    assert(greens&&pen);
    std::cout<<"PASS 6 complete rounds, "<<shots<<" commits, "<<greens<<" putts, "<<pen<<" reliefs, duplicate finishes rejected\n";
}
