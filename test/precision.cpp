#define main golfDoorEntry
#include "../main.cpp"
#undef main
#include <cassert>
#include <iostream>
#include <fstream>
#ifdef NDEBUG
#error Keep assertions enabled
#endif
using namespace golf;

int main(int argc,char**argv){
    Pines data{};
    loadPines(data,argc>1?argv[1]:"Verified/courses");
    Round r(data,100);
    auto& s=r.shot;
    Indexed cache;
    auto capture=[&](const char* filename){
        Panel p;
        render(p,s,Ms{60000},"xbit",1,"1040 min",&r);
        if(s.phase==Result&&!s.green){
            p.label(22,71,7,"M");p.label(22,73,8,"Mode");
        }else{
            p.label(22,48,7,"M");p.label(22,50,8,"Colors");p.label(22,58,10,"XTerm 256");
        }
        cache.paint(p,&s);
        std::ofstream f(filename,std::ios::binary);
        for(auto& row:p.frame)for(auto t:row){
            f.put(t.ch);f.put(t.fg);f.put(t.bg);
        }
    };
    s.rng.seed(2112);r.begin();
    r.index=1;r.startHole();s.wind={NE,18};s.marker={29,3};s.club=0;s.lock(Ms{},ramp[70]);assert(s.power==101);
    s.hit(Ms{},1);s.update(Ms{60000});r.settle();
    assert(s.effective==96&&s.carry==253&&s.path.stop==(Point{28,3}));
    assert(r.pos.lie=='g'&&r.score().penalties==0&&r.score().strokes()==1);
    assert(std::abs(r.pos.feet()-55.5523)<.01);
    std::cout<<"PASS Hole 2 aim 30,4 NE18 power 101 snap +1, 253 yd, "<<r.outcome<<", "<<r.pos.feet()<<" feet, no penalty\n";
    capture("hole2-result.tiles");
    r.advance();assert(s.green&&s.tile(s.origin())=='g'&&s.maxCarry()==55);
    capture("hole2-green.tiles");
    // Feed an actual water landing on this same hole through the route and
    // relief logic. Check the visible water, one penalty and the dry restart.
    r.startHole();
    r.scores[1]={};s.wind={N,0};s.lock(Ms{},ramp[52]);s.marker=s.pin();
    s.hit(Ms{},0);s.update(Ms{60000});r.settle();
    assert(s.tile(s.path.stop)=='w'&&r.relief&&r.score().penalties==1&&r.score().strokes()==2);
    assert(r.pos.lie!='t');
    const auto drop=r.pos.fieldCell(r.hole());
    assert(r.hole().field.at(drop)!='w'&&drop!=s.path.stop);
    capture("hole2-water.tiles");
    r.advance();assert(s.origin()==drop&&!r.relief);
    capture("hole2-drop.tiles");
    std::cout<<"PASS Hole 2 actual water, single penalty, verified dry restart at "<<drop.x+1<<","<<drop.y+1<<"\n";
    r.scores[1]={};
    int landings=0,water=0,pixels=0,putts=0,paired=0;
    for(int i=0;i<18;i++){
        r.index=i;r.startHole();
        const auto& h=r.hole();
        auto pin=h.field.hole;
        for(int y=0;y<16;y++)for(int x=0;x<60;x++){
            char ground=h.field.cells[y][x];
            for(double fx:{-.499999,0.,.499999})for(double fy:{-.499999,0.,.499999}){
                r.scores[i]={};r.startHole();
                double xx=(x-pin.x+fx)*10.,yy=(y-pin.y+fy)*25.;
                Point p{x,y};
                assert(s.view(xx,yy)==p&&s.tile(p)==ground);
                s.path.stop=p;s.path.dx=xx;s.path.dy=yy;s.phase=Result;
                r.settle();r.settle();++landings;
                assert(r.score().penalties==(ground=='w')&&r.score().swings==1);
                if(ground=='w'){++water;assert(r.pos.lie=='t');}
                else assert(r.pos.lie==(ground==','?'.':ground));
                if(r.score().holed)continue;
                r.advance();
                assert(inside(s.origin())&&s.tile(s.origin())!='w');
                assert(s.green==(ground=='g'));
                if(s.green)assert(s.tile(s.origin())=='g'&&s.origin()!=s.pin());
            }
        }
        // Check both sides and the exact tie of every vertical and horizontal boundary.
        s.green=true;
        for(int z:{3,5,15,25,45,75}){
            s.zoom=z;cache.prepare(s);
            for(int y=0;y<16;y++)for(int x=0;x<60;x++){
                Point p{x,y};
                const char c=h.field.at({pin.x+int(std::round(double(x-29)/z)),pin.y+int(std::round(double(y-7)/z))});
                assert(s.tile(p)==c);auto a=cache.base[y][x];
                if(c=='g')assert(a.bg==107);
                if(c=='w')assert(a.bg==32||a.bg==25||a.bg==24);
                ++pixels;
                for(double delta:{-.500001,-.5,-.499999,.499999,.5,.500001}){
                    for(int axis:{0,1}){
                        double dx=(x-pin.x+(axis?0.:delta))*10.;
                        double dy=(y-pin.y+(axis?delta:0.))*25.;
                        Point want{pin.x+int(std::round(dx/10.)),pin.y+int(std::round(dy/25.))};
                        assert(s.fieldCell(s.view(dx,dy))==want);
                        ++pixels;
                    }
                }
            }
        }
        for(double feet:{.76,1.,1.5,2.,3.,4.,4.99,5.,6.,8.,9.99,10.,12.,14.,20.,20.01,22.,28.,35.,40.,50.,54.,55.}){
            for(int a=0;a<360;a+=3){
                const double ang=a*std::numbers::pi/180.;
                Position start{feet*std::cos(ang)/3.,feet*std::sin(ang)/3.,'g'};
                if(h.field.at(start.fieldCell(h))!='g')continue;
                r.scores[i]={};r.pos=start;r.address();
                assert(s.green&&s.origin()!=s.pin()&&inside(s.origin()));
                int range=feet<5?8:feet<10?15:feet<=20?30:55;
                if(s.maxCarry()!=range){
                    std::cerr<<"Range error "<<feet<<" ft heading "<<a<<" got "<<s.maxCarry()<<"\n";return 1;
                }
                auto step=ramp.front();
                for(auto m:ramp)if(std::abs(range*m.power/100.-feet)<std::abs(range*step.power/100.-feet))step=m;
                s.power=step.power;
                if(i==1&&a==0&&feet==2.){r.scores[i].swings=2;capture("precision.tiles");r.scores[i]={};}
                s.hit(Ms{},0);s.update(Ms{60000});r.settle();
                assert(r.score().holed&&r.score().strokes()==1&&s.path.stop==s.pin());
                ++putts;
            }
        }
        for(int k=0;k<240;k++){
            r.scores[i]={};r.startHole();
            s.wind={Direction(k%8),k%19};s.marker={k%60,(k/7)%16};
            s.power=40+k%70;
            Round other=r;
            Panel p,q;
            render(p,s,Ms{},"xbit",1,"100 min",&r);
            render(q,other.shot,Ms{},"xbit",1,"100 min",&other);
            cache.paint(q,&other.shot);
            for(auto test:{&r,&other}){
                test->shot.hit(Ms{},k%9-4);test->shot.update(Ms{60000});test->settle();
            }
            assert(s.path.stop==other.shot.path.stop&&r.pos.lie==other.pos.lie&&r.pos.x==other.pos.x&&r.pos.y==other.pos.y);
            assert(r.outcome==other.outcome&&r.score().strokes()==other.score().strokes()&&s.rng==other.shot.rng);
            ++paired;
        }
    }
    std::cout<<"PASS "<<landings<<" placements, "<<water<<" water, "<<pixels<<" projection and boundary checks, "<<putts<<" centered putts, "<<paired<<" Classic and Enhanced pairs\n";
    r.index=1;r.scores[1]={};r.startHole();
    for(int speed:{50,100,150}){
        int count=0,first=-1,last=-1;
        for(int t=120;t<3000;t++){
            r.scores[1]={};r.pos={2./3.,0.,'g'};r.address();s.speed=speed;
            s.nextSpace=Ms{};s.key('\r',Ms{0});s.key(' ',Ms{200});s.key(' ',Ms{200+t});
            s.update(Ms{60000});r.settle();
            if(r.score().holed){if(!count)first=t;last=t;++count;}
        }
        assert(count>=150&&last-first+1==count);
        std::cout<<"PASS 2 ft at "<<speed<<"% speed, "<<first<<" to "<<last<<" ms, window "<<count<<" ms\n";
    }
}
