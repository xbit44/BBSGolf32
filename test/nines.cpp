#define main golfDoorEntry
#include "../main.cpp"
#undef main
#include <cassert>
using namespace golf;
int main(int argc,char** argv){
    assert(argc==3&&!fs::exists(argv[2]));
    const auto path=fs::path(argv[2]);
    using Len=RoundLength;
    Rules rules;rules.initial=1000000;rules.fee=1001;rules.daily=101;rules.wagers=true;
    int shots=0,count=0;
    long long balance=rules.initial;
    for(const auto& spec:catalog){
        Pines c{};loadPines(c,argv[1],spec);
        assert(routeSum(c,Len::Front)+routeSum(c,Len::Back)==c.par());
        assert(routeSum(c,Len::Front,true)+routeSum(c,Len::Back,true)==c.yards());
        for(auto len:{Len::Front,Len::Back,Len::All}){
            int start=len==Len::Back?9:0,stop=len==Len::Front?9:18;
            int divisor=len==Len::All?1:2;
            Round r(c,100);r.shot.rng.seed(9000+count);r.begin(len);
            int fee=rules.fee/divisor+(count?0:rules.daily);
            assert(r.index==start);
            {Records f(path,"Test","Test","",false,rules);
             f.stake=100;assert(f.due(len)==fee);f.persist(r,true);assert(f.cash()==balance);}
            int total=0,relative=0,earned=0;
            balance-=fee+100;
            while(r.active){
                Records f(path,"Test","Test","",false,rules);
                Round live(c,100);f.load(live);
                assert(live.active&&live.route==len&&live.index==r.index&&r.index>=start&&r.index<stop);
                assert(live.pos.x==r.pos.x&&live.pos.y==r.pos.y&&live.pos.lie==r.pos.lie);
                assert(live.shot.wind.from==r.shot.wind.from&&live.shot.wind.mph==r.shot.wind.mph);
                assert(live.shot.rng==r.shot.rng&&cardText(live)==cardText(r));
                for(auto* game:{&live,&r}){
                    auto& s=game->shot;
                    s.power=std::clamp(int(std::round(100*std::hypot(s.dx,s.dy)/s.maxCarry())),2,100);
                    s.hit(Ms{},0);
                }
                f.launch(live);++shots;
                r.shot.update(Ms{60000});r.settle();
                if(r.score().finished()){
                    total+=r.score().strokes();relative+=r.score().strokes()-c[r.index].par;
                    if(r.score().holed)earned+=rules.holePay(r.score().strokes(),c[r.index].par)/divisor;
                }
                r.advance();
                if(r.complete){
                    assert(r.index==stop-1&&r.relative()==relative);
                    earned+=rules.finishPay(relative)/divisor+(relative<=0?200:0);
                    assert(f.value("SELECT fees FROM rounds WHERE id=?",f.game)==fee);
                    assert(f.value("SELECT earned FROM rounds WHERE id=?",f.game)==earned);
                    assert(f.value("SELECT sum(starts) FROM allowance")==++count);
                    auto h=f.stats(c.code,len);auto board=f.top(c.code,len);
                    assert(h.rounds==1&&h.best==total&&board.size()==1&&board[0].amount==to_string(total));
                    for(int i=0;i<18;i++)assert(r.scores[i].finished()==(i>=start&&i<stop));
                    Panel card;scorecard(card,r,"Test");
                    assert(f.currentCourse().empty());
                    bool rejected=false;try{f.launch(live);}catch(StorageError&){rejected=true;}assert(rejected);
                    std::cout<<"PASS "<<c.code<<" "<<routeName(len)<<" holes "<<start+1<<"-"<<stop<<" par "<<routeSum(c,len)<<" strokes "<<total<<" fees "<<fee<<" awards "<<earned<<"\n";
                }
                assert(f.cash()==balance+earned);
            }
            balance+=earned;
        }
    }
    assert(count==12);
    std::cout<<"PASS 12 rounds with "<<shots<<" stroke reloads, exact fee and prize totals, side-specific cards and standings\n";
}
