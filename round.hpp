#pragma once
#include "pines.hpp"
#include "practice.hpp"

namespace practice {
inline const char* lieName(char lie){
    switch(lie){
    case 't':return "On the tee";
    case 'g':return "On the green";
    case 'r':return "Rough";
    case '#':return "Deep rough";
    case 's':return "Bunker";
    case 'T':return "In the trees";
    default:return "Fairway";
    }
}
inline int lieFactor(char lie){
    switch(lie){
    case 'r':return 90;
    case '#':return 80;
    case 's':return 70;
    case 'T':return 75;
    default:return 100;
    }
}
inline std::string holeResult(int strokes,int par){
    if(strokes==1)return "Hole in one!";
    switch(strokes-par){
    case -3:return "Albatross!";
    case -2:return "Eagle!";
    case -1:return "Birdie!";
    case 0:return "Par";
    case 1:return "Bogey";
    case 2:return "Double bogey";
    default:return "+"+std::to_string(strokes-par);
    }
}
struct Position {
    double x=0,y=0; // pin-relative yards, retained across view changes
    char lie='t';
    Point fieldCell(const Hole& h)const{
        return {h.field.hole.x+Layout::project(x/10.,1),h.field.hole.y+Layout::project(y/25.,1)};
    }
    double feet()const{return std::hypot(x,y)*3.;}
};
struct Score {
    int swings=0,penalties=0;
    bool holed=false;
    int strokes()const{return std::min(10,swings+penalties);}
    bool finished()const{return holed||strokes()==10;}
};
// Scores always retain their actual 0-based hole numbers on the 18-slot card.
enum class RoundLength { All=0, Front=1, Back=2 };
inline const char* routeName(RoundLength route){
    return route==RoundLength::Front?"Front nine":route==RoundLength::Back?"Back nine":"18 holes";
}
inline int firstHole(RoundLength route){return route==RoundLength::Back?9:0;}
inline int holesIn(RoundLength route){return route==RoundLength::All?18:9;}
inline int afterLast(RoundLength route){return firstHole(route)+holesIn(route);}
inline int amountFor(RoundLength route,int full){return route==RoundLength::All?full:full/2;}
inline int routeSum(const Pines& c,RoundLength route,bool yards=false){
    int sum=0;
    for(int i=firstHole(route);i<afterLast(route);++i)sum+=yards?c[i].yards:c[i].par;
    return sum;
}
struct Round {
    RoundLength route=RoundLength::All;
    bool includes(int i)const{return i>=firstHole(route)&&i<afterLast(route);}
    const Pines& course;
    Shot shot;
    std::array<Score,18> scores{};
    int index=0;
    bool active=false,complete=false,settled=false,relief=false;
    Position pos;
    std::string outcome;
    explicit Round(const Pines& c,int speed):course(c),shot(speed){}
    const Hole& hole()const{return course[index];}
    const Score& score()const{return scores[index];}
    int relative()const{
        int sum=0;
        for(int i=firstHole(route);i<afterLast(route);i++)if(scores[i].finished())sum+=scores[i].strokes()-course[i].par;
        return sum;
    }
    void begin(RoundLength selection=RoundLength::All){
        route=selection;active=true;complete=false;index=firstHole(route);scores={};
        startHole();
    }
    void startHole(){
        const auto& m=hole().field;
        pos={10.*(m.tee.x-m.hole.x),25.*(m.tee.y-m.hole.y),'t'};
        shot.wind={Direction(std::uniform_int_distribution<int>(0,7)(shot.rng)),
                   std::uniform_int_distribution<int>(0,18)(shot.rng)};
        address();
    }
    void address(){
        auto& s=shot;
        s.reset();settled=relief=false;outcome.clear();
        s.green=pos.lie=='g';
        s.map=&hole().field;
        s.zoom=s.green?Layout::fitZoom(pos.feet()):1;
        s.ballStart=s.view(pos.x,pos.y);
        s.dx=pos.x*(s.green?3:1);s.dy=pos.y*(s.green?3:1);
        s.marker=s.center();
        s.liePercent=lieFactor(pos.lie);
        // Shortest club that reaches in still air at full power.
        s.club=0;
        if(!s.green)for(int i=int(std::size(bag))-1;i>=0;--i){
            s.club=i;
            if(s.maxCarry()>=std::hypot(s.dx,s.dy))break;
        }
    }
    void settle(){
        if(shot.phase!=Result||settled)return;
        settled=true;
        auto& record=scores[index];
        ++record.swings;
        const auto& r=shot.path;
        const double scale=shot.green?3.:1.;
        Position next{r.dx/scale,r.dy/scale,'.'};
        // The same physical course drives landing, relief, and both views.
        const auto field=next.fieldCell(hole());
        char lie=hole().field.at(field);
        // A fixed gameplay tolerance avoids making the cup larger when
        // zoomed out. A ball still needs to stop close enough to the pin.
        const bool sunk=lie=='g'&&next.feet()<=.75;
        if(shot.green){
            if(!inside(r.stop)||(!sunk&&r.stop==shot.pin()))
                shot.zoom=Layout::fitZoom(next.feet());
            shot.path.stop=sunk?shot.pin():shot.view(next.x,next.y);
        }
        if(!inside(field)){
            ++record.penalties;relief=true;
            outcome="Out of bounds +1";
        }else if(lie=='w'){
            ++record.penalties;relief=true;
            outcome="Water  +1  Drop";
            // Walk back along the actual route. If there is no safe cell,
            // replay from the previous lie without adding another penalty.
            // A putt starts on dry ground. Walk its segment in physical
            // coordinates so a zoom change cannot alter the drop.
            if(shot.green){
                for(int i=1;i<=256;++i){
                    const double t=i/256.;
                    Position drop{std::lerp(next.x,pos.x,t),std::lerp(next.y,pos.y,t)};
                    char c=hole().field.at(drop.fieldCell(hole()));
                    if(c=='w'||c=='!'||c=='T')continue;
                    drop.lie=c==','?'.':c;
                    if(drop.feet()>.75){pos=drop;break;}
                }
            }else for(auto it=r.steps.rbegin();it!=r.steps.rend();++it){
                const Point p=*it;
                if(p==r.stop||p==shot.origin())continue;
                const char t=shot.tile(p);
                if(t=='w'||t=='g'||t=='T'||t=='!')continue;
                pos={(p.x-shot.pin().x)*10.,(p.y-shot.pin().y)*25.,t==','?'.':t};
                break;
            }
        }else{

            if(lie==',')lie='.';
            next.lie=lie;
            pos=next;
            record.holed=sunk;
            outcome=r.tree?"You Hit a TREE !!":lieName(pos.lie);
            if(record.holed)outcome="In the cup!  "+holeResult(record.strokes(),hole().par);
        }
        if(record.finished()&&!record.holed)outcome+="  Picked up at 10";
    }
    void advance(){
        if(!settled||complete)return;
        if(!score().finished()){address();return;}
        if(index+1==afterLast(route)){complete=true;active=false;return;}
        ++index;
        startHole();
    }
};
}
