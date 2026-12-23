#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <string>
#include "swing.hpp"
#include <random>

namespace practice {
using Ms=std::chrono::milliseconds;
struct Club {const char* name; int range, base, color;};
// The historical default
// selection skips the 2 Wood, 1 Iron and 6 Iron. Putter is position 13.
inline constexpr Club bag[]={
    {"1 Wood",255,25,0x6f},{"3 Wood",215,20,0x6e},{"5 Wood",195,18,0x6a},
    {"2 Iron",175,15,0x2f},{"3 Iron",160,15,0x2e},{"4 Iron",155,15,0x1b},
    {"5 Iron",140,15,0x1a},{"7 Iron",120,14,0x1f},{"8 Iron",110,13,0x5f},
    {"9 Iron",105,12,0x5e},{"PWedge",95,10,0x1c},{"SWedge",75,5,0x4e}};
inline constexpr Club putter{"Putter",20,0,0x2f};

struct MeterStep {int power,cells,until;};
// Use the DOS two half-steps per column and shortening waits, without
// modem startup delays. Deadlines are absolute so redraws cannot slow play.
inline constexpr auto ramp=[]{
    std::array<MeterStep,76> steps{};
    int power=1,ms=0;
    for(int i=0;i<76;++i){
        if(i%2){
            ++power;
            if(power>14)++power;
        }
        const int delay=70-power/2+(power<12?50:0)+(power<6?50:0);
        ms+=(delay*3+2)/5;
        if(i%2==0)++power;
        steps[i]={power,i/2+1,ms};
    }
    return steps;
}();
static_assert(ramp.back().power==109 && ramp.back().cells==38);
inline MeterStep meter(double elapsed){
    for(auto step:ramp)if(elapsed<step.until)return step;
    return ramp.back();
}
enum Phase {Aim,Ready,Power,Snap,Flight,Result};
struct Shot : Layout {
    int speed=100;
    int club=0,power=0,snap=0,carry=0;
    int cells=0,turn=0,effective=0;
    Phase phase=Aim;
    Ms start{},armed{},nextSpace{},launch{};
    int count=0;
    std::minstd_rand rng;
    explicit Shot(int pct):speed(pct),rng(std::random_device{}()){}
    Point marker=center();
    Route path;
    Wind wind{E,18};
    int lastMph=18;
    const Club& selected() const {return green?putter:bag[club];}
    int puttRange() const {
        if(!map)return 55; // fixed 24 ft practice
        // Normalize vector rounding noise at exactly 5, 10 and 20 feet.
        const double feet=std::round(std::hypot(dx,dy)*1e6)/1e6;
        return feet<5?8:feet<10?15:feet<=20?30:55;
    }
    int maxCarry() const {return green?puttRange():((selected().range+selected().base)*liePercent+50)/100;}
    swing::Vector line() const {
        if(!map)return swing::line(origin(),marker);
        // Center aims straight at the cup, even with a half-cell offset.
        if(marker==origin() && marker!=center())return {0.,-1.};
        const auto p=marker==center()?pin():marker;
        const double x=(p.x-pin().x)*(green?30./zoom:10.)-dx;
        const double y=(p.y-pin().y)*(green?75./zoom:25.)-dy;
        const double len=std::hypot(x,y);
        return len>1e-9?swing::Vector{x/len,y/len}:swing::Vector{0,-1};
    }
    template<class Roll>
    Route roundRoute(swing::Vector v,Roll& roll) const {
        const double sx=green?30./zoom:10.,sy=green?75./zoom:25.;
        const double x=dx+v.east,y=dy+v.south;
        const Point dest=view(green?x/3.:x,green?y/3.:y);
        const auto a=origin();
        auto r=trace(*this,dest,x/sx+pin().x-a.x,y/sy+pin().y-a.y,green?13:club+1,roll);
        r.dx=r.tree?(r.stop.x-pin().x)*sx:x;
        r.dy=r.tree?(r.stop.y-pin().y)*sy:y;
        return r;
    }
    Point target() const {return marker;}
    int interval() const {
        // Zooming in adds cells, not seconds of rolling time.
        if(!green)return 120;
        if(!map||path.steps.empty())return 250;
        return std::min(250,1800/int(path.steps.size()));
    }
    Point ball(Ms t) const {
        if(phase==Result)return path.stop;
        if(phase!=Flight || path.steps.empty())return origin();
        auto idx=std::size_t(std::max<Ms::rep>(0,(t-launch).count())/interval());
        return path.steps[std::min(idx,path.steps.size()-1)];
    }
    void reset(){
        phase=Aim;power=snap=carry=cells=turn=effective=0;path={};
    }
    void change(){green=!green;marker=center();reset();}
    void choose(Tee next){
        tee=next;green=false;club=0;marker=center();reset();
        lastMph=isAngel()?14:18;
        wind={E,lastMph};
    }
    double unit(){return std::uniform_real_distribution<double>(0.,1.)(rng);}
    void setWind(char key){
        if(green)return;
        constexpr int speeds[]={5,10,14,18};
        const Wind before=wind;
        switch(key){
        case 'W':
            // Start at north from Calm. Advance clockwise from any random heading.
            wind={wind.mph?Direction((int(wind.from)/2*2+2)%8):N,lastMph};
            break;
        case 'C':
            wind.mph=wind.mph?0:lastMph;
            break;
        case '+':case '=':{
            const auto next=std::upper_bound(std::begin(speeds),std::end(speeds),wind.mph);
            if(next!=std::end(speeds))wind.mph=*next;
            break;
        }
        case '-':{
            const auto step=std::lower_bound(std::begin(speeds),std::end(speeds),wind.mph);
            wind.mph=step==std::begin(speeds)?0:*(step-1);
            break;
        }
        case 'V':
            wind={Direction(std::uniform_int_distribution<int>(0,7)(rng)),
                  std::uniform_int_distribution<int>(0,18)(rng)};
            break;
        default:return;
        }
        if(wind.mph)lastMph=wind.mph;
        if(wind.mph!=before.mph || wind.from!=before.from)reset();
    }
    static constexpr int sweep=ramp.back().until;
    static constexpr int returnDelay=180, stepTime=55;
    double elapsed(Ms t) const {return double((t-start).count())*speed/100.;}
    int offset(Ms t) const {
        const double back=elapsed(t)-returnDelay;
        return back<0?cells:std::max(-4,cells-1-int(back/stepTime));
    }
    void hit(Ms t,int error){
        snap=error;launch=t;phase=Flight;
        auto roll=[&](int limit){return std::uniform_int_distribution<int>(0,limit-1)(rng);};
        if(green){
            // Isolate RC8's flat putt, including its existing excess-power rolls.
            effective=power;
            turn=0;
            const int extra=power-100;
            if(extra>0){
                if(roll(extra)>3)turn=roll(extra)/2-3;
                else if(roll(extra)>2)effective+=roll(20)-10;
            }
            if(map){
                // Keep sub-foot positions through landing. Only the readout rounds.
                const double feet=puttRange()*effective/100.;
                carry=int(std::lround(feet));
                auto axis=line();
                const double angle=turn*std::numbers::pi/180.,c=std::cos(angle),sn=std::sin(angle);
                path=roundRoute({feet*(axis.east*c-axis.south*sn),feet*(axis.east*sn+axis.south*c)},roll);
            }else{
                carry=int(std::ceil(putter.range*effective/37.));
                path=simulate(*this,turned(bearing(origin(),marker)+turn),13,
                              carry,wind,[&]{return unit();},roll);
            }
        }else{
            const auto strike=swing::contact(power,error);
            effective=strike.net;
            turn=strike.degrees;
            const auto v=swing::landing(line(),strike,maxCarry(),wind);
            path=map?roundRoute(v,roll):swing::flight(*this,v,club+1,roll);
            carry=int(std::lround(std::hypot(v.east,v.south)));
        }
        if(path.tree){
            auto a=origin();
            carry=int(std::lround(std::hypot(10.*(path.stop.x-a.x),25.*(path.stop.y-a.y))));
        }
        ++count;
    }
    void lock(Ms t,MeterStep step){
        power=step.power;cells=step.cells;start=t;
        if(green)hit(t,0);
        else phase=Snap;
    }
    void update(Ms t){
        if(phase==Power && elapsed(t)>=sweep)
            lock(start+Ms((100*sweep+speed-1)/speed),ramp.back());
        if(phase==Snap && elapsed(t)>=returnDelay+(cells+4)*stepTime)hit(t,-4);
        if(phase==Flight && t-launch>=Ms(interval()*int(path.steps.size())))phase=Result;
    }
    void key(char k,Ms t){
        update(t);
        if(phase==Flight)return;
        if(k==' '){
            auto allow=t>=nextSpace;
            nextSpace=t+Ms(120);
            if(!allow)return;
            if(phase==Ready && t-armed>=Ms(90)){start=t;phase=Power;}
            else if(phase==Power)lock(t,meter(elapsed(t)));
            else if(phase==Snap && elapsed(t)>=returnDelay && offset(t)<=15)
                hit(t,offset(t));
            return;
        }
        if(phase==Power||phase==Snap)return;
        if(map && (k=='G'||k=='T'||k=='W'||k=='C'||k=='+'||k=='='||k=='-'||k=='V'))return;
        if(k=='G'){change();return;}
        if(k=='T'){choose(isAngel()?Tee::Pines:Tee::Angel);return;}
        if(k=='W'||k=='C'||k=='+'||k=='='||k=='-'||k=='V'){setWind(k);return;}
        if(phase==Result){if(k=='\r')reset();return;}
        if(k=='\r' && phase==Aim){phase=Ready;armed=t;return;}
        if(k=='A'||k=='D'||k=='8'||k=='2'||k=='0'){
            if(k=='0')marker=center();
            else marker=bounded({marker.x+(k=='D')-(k=='A'),marker.y+(k=='2')-(k=='8')});
            phase=Aim;
        }else if(!green && (k=='3'||k=='9')){
            club=std::clamp(club+(k=='3'?1:-1),0,int(std::size(bag))-1);
            phase=Aim;
        }
    }
};
} // namespace practice
