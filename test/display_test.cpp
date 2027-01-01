#define main golfDoorEntry
#include "../main.cpp"
#undef main
#include <cassert>
using namespace golf;
int main(int argc,char**argv){
    assert(argc>=2);
    int n=0,water[2]={},shots=0;
    hd::TerrainKey prior;
    std::set<string> coursesSeen,allSurfaces;
    int greenViews=0;
    struct Overview { hd::TerrainKey layout; string image; };
    std::vector<Overview> verified;
    auto examine=[&](const Shot& s){
        const auto rng=s.rng;
        assert(!prior.matches(s));
        prior.remember(s);
        assert(prior.matches(s));
        auto change=s;
        change.marker={1,2};
        change.wind={NE,12};
        assert(prior.matches(change));
        auto bytes=hd::landscape(s);
        assert(s.rng==rng);
        assert(bytes.w==480&&bytes.h==256);
        const auto pin=s.pin();
        const int x=pin.x*8+4,y=pin.y*16+8;
        if(s.green){
            assert(bytes.get(x,y)==0x21190b);
            ++greenViews;
        }else{
            const int dir=x+14<bytes.w?1:-1;
            assert(bytes.get(x+dir*4,std::max(0,y-20)+1)==0xf61923);
        }
        auto frame=bytes.ppm();
        assert(frame.size()==480*256*3+15);
        assert(frame.starts_with("P6\n480 256\n255\n"));
        auto id=hd::checksum(frame);
        assert(id.size()==32);
        allSurfaces.insert(id);
        if(!s.green&&s.map){
            // The supplied AC and OM layouts match on holes 2 through
            // 18. Only identical layouts may share an overview.
            for(const auto& prev:verified)assert(prev.layout.matches(s)==(id==prev.image));
            verified.push_back({prior,id});
            coursesSeen.insert(id);
        }
    };
    Shot legacy(100);
    for(auto choice:{Tee::Pines,Tee::Angel}){
        legacy.choose(choice);examine(legacy);
        legacy.change();examine(legacy);
    }
    for(auto& spec:catalog){
        Pines course;loadPines(course,argv[1],spec);
        Round round(course,100);auto& s=round.shot;
        s.rng.seed(99);round.begin();
        Indexed cache;
        for(int i=0;i<18;++i){
            round.index=i;round.startHole();
            const auto variant=RGB::deepWater(s);
            int wet=0;
            for(auto& row:s.map->cells)wet+=int(std::count(row.begin(),row.end(),'w'));
            if(wet)++water[variant];
            for(int z:{1,3,5,15,25,45,75}){
                s.green=z!=1;s.zoom=z;
                if(s.green){s.ballStart={23,7};s.marker=s.center();}
                assert(variant==RGB::deepWater(s));
                examine(s);
                if(z==1){
                    auto localMap=*s.map;
                    auto same=s;same.map=&localMap;
                    assert(prior.matches(same));
                    localMap.cells[0][0]^=1;
                    assert(!prior.matches(same));
                    localMap=*s.map;
                    auto again=hd::landscape(same);
                    assert(coursesSeen.contains(hd::checksum(again.ppm())));
                }
                for(int art=0;art<=2;++art){
                    Panel a;render(a,s,Ms{0},"Test",1,"1 min",&round);
                    Panel b=a;
                    const auto rng=s.rng;
                    cache.paint(a,&s,art!=0,art==1,true);
                    cache.valid=false;
                    cache.paint(b,&s,art!=0,art==1,true);
                    assert(rng==s.rng&&a.frame==b.frame);
                    for(int y=0;y<16;y++)for(int x=0;x<60;x++){
                        auto t=a.frame[y][x];
                        assert(t.fg>=RGB::tag&&t.bg>=RGB::tag);
                    }
                    ++n;
                }
            }
            for(int j=0;j<24;j++){
                round.startHole();s.power=65+j;
                Round copy=round;
                Panel p;render(p,s,Ms{},"Test",1,"1 min",&round);
                cache.paint(p,&s,j%3!=0,j%3==1,true);
                for(auto* game:{&copy,&round}){
                    game->shot.hit(Ms{},j%9-4);
                    game->shot.update(Ms{60000});game->settle();
                }
                assert(round.outcome==copy.outcome&&round.shot.rng==copy.shot.rng);
                assert(round.pos.x==copy.pos.x&&round.pos.y==copy.pos.y&&round.pos.lie==copy.pos.lie);
                ++shots;
            }
        }
    }
    std::cout<<"HD "<<coursesSeen.size()<<" unique fairways, "<<greenViews<<" greens including original practice, "
             <<allSurfaces.size()<<" distinct pictures across 508 views"<<std::endl;
    assert(verified.size()==72&&greenViews==434);
    assert(coursesSeen.size()==55);
    for(int i=0;i<18;++i)
        assert((verified[36+i].image==verified[54+i].image)==(i>0));
    assert(water[0]&&water[1]);
    std::cout<<"PASS stable RGB maps "<<n<<", softer blue holes "<<water[0]<<", deep blue holes "<<water[1]<<", paired shots "<<shots<<"\n";
}
