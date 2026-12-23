#pragma once
#include "course.hpp"

namespace practice::swing {
// A game model for tee shots. The controls set contact and launch direction.
// Terrain can intercept a shot but never feeds back into the launch.
struct Launch { int net, degrees; };
inline Launch contact(int power,int snap){
    const int error=std::abs(snap);
    const int net=power-std::min(power/2,5*error);
    // Protect the first tick. Interpolate larger misses from 100% to 109%.
    constexpr int normal[]={0,2,5,8,11};
    constexpr int maximum[]={0,2,14,26,36};
    const int tick=std::min(error,4);
    const int over=std::clamp(power-100,0,9);
    const int angle=normal[tick]+((maximum[tick]-normal[tick])*over+4)/9
                   +3*(error-tick);
    return {net,snap>0?-angle:angle};
}

struct Vector {double east,south;};
inline Vector line(Point start,Point aim){
    // Map coordinates grow down. The tee grid uses ten by twenty-five yards.
    double x=10.*(aim.x-start.x),y=25.*(aim.y-start.y);
    const double length=std::hypot(x,y);
    return length==0?Vector{0.,-1.}:Vector{x/length,y/length};
}

// Wind names describe the source. The compass and the trajectory share
// the destination. Exact unit vectors avoid sideways drift at cardinals.
inline Direction push(Wind wind){return Direction((int(wind.from)+4)%8);}
inline double driftYards(int net,int fullYards,int mph){
    // Six seconds at 280 yards and 40% coupling are game tuning parameters.
    const double seconds=6.*std::sqrt(fullYards/280.)*std::pow(net/100.,0.75);
    return mph*(1760./3600.)*seconds*0.40;
}
inline Vector windShift(int net,int fullYards,Wind wind){
    constexpr double k=std::numbers::sqrt2/2;
    constexpr Vector compass[]={{0,-1},{k,-k},{1,0},{k,k},{0,1},{-k,k},{-1,0},{-k,-k}};
    const auto direction=compass[push(wind)];
    const double yards=driftYards(net,fullYards,wind.mph);
    return {yards*direction.east,yards*direction.south};
}
inline Vector landing(Vector aim,Launch launch,int fullYards,Wind wind){
    const double rad=launch.degrees*std::numbers::pi/180.;
    const double co=std::cos(rad),si=std::sin(rad);
    const double fraction=launch.net/100.;
    const double yards=fullYards*fraction;
    Vector v{yards*(aim.east*co-aim.south*si),yards*(aim.south*co+aim.east*si)};
    const auto shift=windShift(launch.net,fullYards,wind);
    return {v.east+shift.east,v.south+shift.south};
}

template<class Roll>
Route flight(const Layout& hole,Vector v,int slot,Roll&& roll){
    const Point tee=hole.origin(),pin=hole.pin();
    const Point end{tee.x+int(std::lround(v.east/10.)),tee.y+int(std::lround(v.south/25.))};
    auto route=trace(hole,end,v.east/10.,v.south/25.,slot,roll);
    route.dx=route.tree?10.*(route.stop.x-pin.x):10.*(tee.x-pin.x)+v.east;
    route.dy=route.tree?25.*(route.stop.y-pin.y):25.*(tee.y-pin.y)+v.south;
    return route;
}
} // namespace practice::swing

