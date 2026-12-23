#include "records.hpp"
#include <cassert>
#include <iostream>
using namespace golf;
int main(int argc,char** argv){
    assert(argc==3&&!fs::exists(argv[2]));
    Pines c{};loadPines(c,argv[1]);Round r(c,100);
    Rules opt;opt.wagers=true;
    assert(opt.holePay(1,3)==51000&&opt.holePay(1,4)==55000&&opt.holePay(4,5)==50);
    assert(opt.finishPay(-3)==72000&&opt.finishPay(0)==12000&&opt.finishPay(3)==7000&&opt.finishPay(4)==2000);
    {
        Records a(argv[2],"1","a","",false,opt);
        a.stake=1000;
        r.begin();a.persist(r,true);assert(a.cash()==5000);
        r.shot.power=89;r.shot.hit(Ms{},0);a.launch(r);
        assert(a.cash()==2900);
    }
    Records f(argv[2],"1","a","",false,opt);
    Round after(c,100);f.load(after);
    assert(f.stake==1000&&f.revision==1);
    f.abandon();assert(f.cash()==2900);
    assert(f.stats("GP").rounds==0);
    f.stake=100;
    r.begin();f.persist(r,true);
    for(auto& h:r.scores)h={4,0,true};
    r.index=17;r.complete=true;r.active=false;
    f.persist(r,false);
    assert(f.cash()==14000&&f.stats("GP").best==72);
    bool failed=false;
    try{f.persist(r,false);}catch(StorageError&){failed=true;}
    assert(failed&&f.cash()==14000);
    f.run("UPDATE players SET cash=0 WHERE id=?",f.player);
    f.stake=0;r.begin();f.persist(r,true);
    r.shot.power=88;r.shot.hit(Ms{},0);f.launch(r);
    assert(f.cash()==0&&f.stats("GP").rounds==1);
    assert(f.value("SELECT sum(starts) FROM allowance")==3);
    std::cout<<"PASS prizes, first-stroke fees, wager resume, abandon, even payout once, zero balance protection\n";
}
