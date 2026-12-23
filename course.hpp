#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <string_view>
#include <vector>

namespace practice {
struct Point {
    int x,y;
    bool operator==(const Point&) const=default;
};
inline constexpr bool inside(Point a){return a.x>=0&&a.x<60&&a.y>=0&&a.y<16;}
inline constexpr Point bounded(Point a){return {std::clamp(a.x,0,59),std::clamp(a.y,0,15)};}

// DOS v2.56 practice terrain from GP.GLF/GPG.GLF 18 and AC.GLF/ACG.GLF 6.
// The tee markers and pins are drawn separately. Coordinates are zero-based.
inline constexpr std::string_view pines[]={
    "############################################################",
    "############################################################",
    "#######################################TTTTTTTTTTTTTT#######",
    "#############################TTT###TTTTTrrrrrTTTTTrTTTT#####",
    "#######################TTrrrrrTTTTTrrrr...rTTTggggTTrTT#####",
    "##################TT#TTrrrssssrr........rrrrggggggrTTT######",
    "################TTTTrrssssss............rrrTTTggggTTTT######",
    "###############rrrrrssss...........rrrrTTTTTTTTTTTTTTT######",
    "###########rrrrrrrsss..........TTTTrrrTTTTTTTTT#############",
    "#######rrrrrrrrr...........rrTTTTTrTrT#T#T#T################",
    "#####rrrrrrr...........rrrTTTTTT#T##T#T#T##T################",
    "#rrrrrr...........rrrrrrrrrrrTTTTTTTTTTTTT##################",
    "##rrrrr........rrrrrrrrrrrrTTTTTTTTTTTTT####################",
    "########......##############################################",
    "############################################################",
    "############################################################",
};

inline constexpr std::string_view angel[]={
    "############################################################",
    "##########################################......############",
    "##########################################......############",
    "###############################TTTT###rrrrr.....############",
    "#############################TTT####rrrrrrrrrrr#############",
    "###########################TTT##rrrrrr..rrrrrrr#############",
    "#######################TTTTTT#rrrrrr........T###############",
    "#######################rrrrrrrr............T################",
    "################rrrrrrrrrrrr......rrrrrrrrT#################",
    "#############rrrrssssrrrrr.......rrrrTT#T###################",
    "#############rgggssrr........rrrr#T#T#######################",
    "#############rgggrrrrrrrrrrrrr##TT##########################",
    "#############rgggrrrrrrss######T############################",
    "#############rrrrrrrssss#####TT#############################",
    "###################rr#######################################",
    "############################################################",
};

inline constexpr std::string_view pinesGreen[]={
    "rrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrr",
    "rrrrrrrrrrgggggggggggggggggggggggggggggggggggggggrrrrrrrrrrr",
    "rrrrrrrrrgggggggggggggggggggggggggggggggggggggggggrrrrrrrrrr",
    "rrrrrrrrgggggggggggggggggggggggggggggggggggggggggggrrrrrrrrr",
    "rrrrrrrgggggggggggggggggggggggggggggggggggggggggggggrrrrrrrr",
    "rrrrgggggggggggggggggggggggggggggggggggggggggggggggggrrrrrrr",
    "rrrggggggggggggggggggggggggggggggggggggggggggggggggggrrrrrrr",
    "rrrrrgggggggggggggggggggggggggggggggggggggggggggggggggrrrrrr",
    "rrrrrrggggggggggggggggggggggggggggggggggggggggggggggggrrrrrr",
    "rrrrrrrrgggggggggggggggggggggggggggggggggggggggggggggrrrrrrr",
    "rrrrrrrrrrgggggggggggggggggggggggggggggggggggggggggggrrrrrrr",
    "rrrrrrrrrrrggggggggggggggggggggggggggggggggggggggggggrrrrrrr",
    "rrrrrrrrrrrrggggggggggggggggggggggggggggggggggggggggrrrrrrrr",
    "rrrrrrrrrrrrrrgggggggggggggggggggggggggggggggggggggrrrrrrrrr",
    "rrrrrrrrrrrrrrrrrgggggggggggggggggggggggggggggggggrrrrrrrrrr",
    "rrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrr",
};

inline constexpr std::string_view angelGreen[]={
    "rrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrssssssr",
    "rrrrrrrrrrrrrrrgggggggggggggggggggggggggggggggrrrrrrrsssssss",
    "rrrrrrrrrrrrrggggggggggggggggggggggggggggggggggggrrrrrssssss",
    "rrrrrrrrrrrrggggggggggggggggggggggggggggggggggggggrrrrssssss",
    "rrrrrrrrrrgggggggggggggggggggggggggggggggggggggggggrrrrrssss",
    "rrrrrrrrrgggggggggggggggggggggggggggggggggggggggggrrrrrrrrrr",
    "rrrrrrrrgggggggggggggggggggggggggggggggggggggggggggrrrrrrrrr",
    "rrrrrrrrgggggggggggggggggggggggggggggggggggggggggggrrrrrrrrr",
    "rrrrrrrrggggggggggggggggggggggggggggggggggggggggggrrrrrrrrrr",
    "rrrrrrrrgggggggggggggggggggggggggggggggggggggggggggrrrrrrrrr",
    "rrrrrrrrrrggggggggggggggggggggggggggggggggggggggggrrrrrrrrrr",
    "rrrrrrrrrrrrgggggggggggggggggggggggggggggggggggggrrrrrrrrrrr",
    "rrrrrrrrrrrrrgggggggggggggggggggggggggggggggggggrrrrrrrrrrrr",
    "rrrrrrrrrrrrrrrggggggggggggggggggggggggggggggggrrrrrrrrrrrrr",
    "rrrrrrrrrrrrrrrrrggggggggggggggggggggggggggggrrrrrrrrrrrrrrr",
    "rrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrrr",
};

constexpr bool validMap(const std::string_view (&rows)[16]){
    for(auto row:rows)if(row.size()!=60)return false;
    return true;
}
static_assert(validMap(pines)&&validMap(angel)&&validMap(pinesGreen)&&validMap(angelGreen));
enum class Tee { Pines, Angel };
struct Map {
    std::array<std::array<char,60>,16> cells{};
    Point tee{-1,-1},hole{-1,-1};
    int flag=0;
    char at(Point p)const{return inside(p)?cells[p.y][p.x]:'!';}
};
struct Layout {
    const Map* map=nullptr;
    Point ballStart{};
    // In rounds, each overview square measures 30 by 75 feet. Odd zoom
    // factors align every boundary with an edge between close-up cells.
    int zoom=1;
    static int fitZoom(double feet){
        return feet<=7?75:feet<=11?45:feet<=20?25:feet<=35?15:feet<=100?5:3;
    }
    static int project(double squares,int scale){
        // Resolve an exact boundary once, including negative half ties.
        const int middle=int(std::lround(squares))*scale;
        return std::clamp(int(std::lround(squares*scale)),middle-scale/2,middle+scale/2);
    }
    Point view(double xYards,double yYards)const{
        auto cup=pin();
        return {cup.x+project(xYards/10.,zoom),cup.y+project(yYards/25.,zoom)};
    }
    Point fieldCell(Point p)const{
        if(!green||!map)return p;
        return {map->hole.x+int(std::lround(double(p.x-pin().x)/zoom)),
                map->hole.y+int(std::lround(double(p.y-pin().y)/zoom))};
    }
    // Pin-relative coordinates, in yards on the field or feet on the green.
    double dx=0,dy=0;
    int liePercent=100;
    Tee tee=Tee::Pines;
    bool green=false;
    bool isAngel() const {return tee==Tee::Angel;}
    Point origin() const {
        if(map)return ballStart;
        // Practice starts twelve cells (24 feet) west of the original cup.
        if(green)return {pin().x-12,pin().y};
        return isAngel()?Point{45,2}:Point{10,12};
    }
    Point pin() const {return map?(green?Point{29,7}:map->hole):green?Point{isAngel()?29:31,7}:isAngel()?Point{15,11}:Point{47,5};}
    Point center() const {
        auto a=origin(),b=pin();
        Point mid{(a.x+b.x)/2,(a.y+b.y)/2};
        return map && mid==a?b:mid;
    }
    char tile(Point p) const {
        if(map)return inside(p)?map->at(fieldCell(p)):'!';
        if(!inside(p))return '!';
        if(green)return isAngel()?angelGreen[p.y][p.x]:pinesGreen[p.y][p.x];
        return isAngel()?angel[p.y][p.x]:pines[p.y][p.x];
    }
};

// Bearings run clockwise from north. The original aim marker uses a 2.7
// vertical factor even though a course cell measures 10 by 25 yards.
inline int bearing(Point from,Point marker){
    const int dx=marker.x-from.x,dy=marker.y-from.y;
    if(!dx)return dy>0?180:0;
    return (dx>0?90:270)+int(std::nearbyint(std::atan(2.7*dy/dx)*180/std::numbers::pi));
}
inline int turned(int degrees){
    // Historical negative headings reflect through north.
    return degrees<0?-degrees:degrees>360?degrees-360:degrees;
}

enum Direction {N,NE,E,SE,S,SW,W,NW};
struct Wind {
    Direction from;
    int mph;
    Point components() const {
        constexpr Point signs[]={{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}};
        auto d=signs[from];
        const int strength=(d.x&&d.y)?mph/2:mph;
        return {d.x*strength,d.y*strength};
    }
    const char* name() const {
        constexpr const char* names[]={"N","NE","E","SE","S","SW","W","NW"};
        return names[from];
    }
};
struct Route {
    Point intended{},stop{};
    std::vector<Point> steps;
    bool tree=false;
    double dx=0,dy=0;
};
// RC7 tee shots follow the actual wind-adjusted segment in map units.
// Compare distances to the next vertical and horizontal boundaries by
// cross multiplication. A corner touches neither side cell's interior.
template<class Draw>
Route trace(const Layout& hole,Point end,double vx,double vy,int slot,Draw&& draw){
    Route route;
    route.intended=end;
    const Point start=hole.origin(),pin=hole.pin();
    const Point mid{pin.x+(end.x-pin.x)/2,pin.y+(end.y-pin.y)/2};
    const int sx=(end.x>start.x)-(end.x<start.x);
    const int sy=(end.y>start.y)-(end.y<start.y);
    Point p=start;
    while(p!=end){
        // Keep the existing roll on the separate putting screen.
        const double nextX=(std::abs(p.x-start.x)+0.5)*std::abs(vy);
        const double nextY=(std::abs(p.y-start.y)+0.5)*std::abs(vx);
        const bool moveX=p.x!=end.x && (hole.green || p.y==end.y || nextX<=nextY);
        const bool moveY=p.y!=end.y && (hole.green || p.x==end.x || nextY<=nextX);
        if(moveX)p.x+=sx;
        if(moveY)p.y+=sy;
        if(!inside(p))break;
        route.steps.push_back(p);
        // DOS v2.56 protects an area halfway between the pin and landing.
        if(!hole.green && hole.tile(p)=='T' && draw(14+slot)<3 &&
           (std::abs(p.x-mid.x)>6 || std::abs(p.y-mid.y)>3)){
            route.tree=true;
            route.stop=p;
            return route;
        }
    }
    if(route.steps.empty())route.steps.push_back(start);
    route.stop=end;
    return route;
}

template<class Unit,class Draw>
Route simulate(const Layout& hole,int heading,int slot,int force,Wind wind,Unit&& unit,Draw&& draw){
    const auto tee=hole.origin(),pin=hole.pin();
    const int scaleX=hole.green?2:10,scaleY=hole.green?6:25;
    double dx=(tee.x-pin.x)*scaleX,dy=(tee.y-pin.y)*scaleY;
    const auto air=wind.components();
    const double rad=heading*3.1415/180.;
    const double east=std::sin(rad),south=-std::cos(rad);
    for(int yard=0;yard<force;++yard){
        dx+=east-(hole.green?0.:unit()*air.x/60.);
        dy+=south-(hole.green?0.:unit()*air.y/100.);
    }
    Point end{pin.x+int(std::nearbyint(dx/scaleX)),pin.y+int(std::nearbyint(dy/scaleY))};
    // Use the unrounded displacement. The rectangular tee tiles measure
    // 10 yards across and 25 yards down. Round only the final tile.
    auto path=trace(hole,end,dx/scaleX+pin.x-tee.x,dy/scaleY+pin.y-tee.y,slot,draw);
    path.dx=path.tree?(path.stop.x-pin.x)*scaleX:dx;
    path.dy=path.tree?(path.stop.y-pin.y)*scaleY:dy;
    return path;
}
} // namespace practice
