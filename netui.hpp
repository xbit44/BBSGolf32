#pragma once
namespace net {
struct Session {
    Office& office;
    std::unique_ptr<Store> store;
    string key,alias,day;
    int board=0,page=0,pages=1;
    LightBar menu;
    bool rules=false,canPlay=false;
    string menuDay;
    string_view keys()const{return canPlay?"DTY1234RHQ":"TY1234RHQ";}
    Clock::time_point nextRefresh{};
    void refresh(){
        if(Clock::now()>=nextRefresh){kick(office);nextRefresh=Clock::now()+3s;}
    }
    Session(Office& o,const Launch& mode,const string& account,const string& raw):office(o){
        if(!o.cfg.network.ready()||o.cfg.postgres||mode.local||mode.path.empty()||mode.alias.empty()||
           mode.id.find_first_not_of(" \t\r\n")==string::npos)return;
        try{
            key=golfer::account(account);
            string handle=raw.substr(0,32);
            while(!handle.empty()&&handle.back()==' ')handle.pop_back();
            alias=od::to_utf8(handle,od::encoding::cp437);
            store=std::make_unique<Store>(o.cfg.network.folder(o.cfg.data));
            kick(o);
        }catch(const std::exception& e){store.reset();o.report("Network unavailable: "+string(e.what()));}
    }
    void finish(Records& records,const string& course){
        if(!store)return;
        try{
            if(store->finish(records,course,alias,home()))kick(office);
        }catch(const std::exception& e){
            office.report("Course record saved locally only. Cannot queue finish "+to_string(records.game)+": "+e.what());
        }
    }
    ~Session(){if(store)kick(office);}
    void select(int which){board=which;page=0;}
    string home(){
        auto name=store->meta("registered");
        return name.empty()?office.cfg.network.bbs:name;
    }
    void draw(Panel& p,const Courses& courses){
        const auto now=std::time(nullptr);
        Challenge c(now);
        string bbs=home();
        p.label(0,3,10,"B B S   G O L F");p.label(0,24,15,"NETWORK GOLF");
        p.label(0,45,11,bbs);p.label(0,67,office.cfg.network.live()?14:8,office.cfg.network.live()?"A-NET LIVE":"LOOPBACK");
        p.band(1,3,74,9,196);p.band(21,3,74,9,196);
        auto option=[&](int y,int x,string hot,string text,int color=15){
            p.label(y,x,11,hot);p.label(y,x+int(hot.size())+2,color,text);
        };
        if(rules){
            p.label(3,5,10,"DAILY CHALLENGE");
            p.label(5,5,15,"D   Play or resume today's hole");
            p.label(7,5,7,"One free try per golfer on this BBS. Meter speed is 100%.");
            p.label(8,5,7,"Everyone plays the same hole and wind. Lowest score wins.");
            p.label(9,5,7,"Each stroke saves separately from your regular round.");
            p.label(10,5,7,"Finish before midnight UTC. BBS time limits still apply.");
            p.label(12,5,10,"NETWORK SCORES");
            p.label(14,5,7,"Scores use your BBS alias. Ties share rank.");
            p.label(15,5,7,"Course records use the best new 18-hole score per BBS.");
            p.label(16,5,7,"Existing records stay local. Pending scores retry on sync.");
            p.label(18,5,11,"Arrows move the highlight. Enter selects. Letters work directly.");
            p.label(19,5,7,"Last sync  "+store->meta("last"));
            p.label(22,5,13,"Q");p.label(22,8,2,"Network Golf");
            return;
        }
        if(!board){
            auto it=std::find_if(courses.begin(),courses.end(),[&](auto& a){return a.code==c.course;});
            Statement q(store->db,"SELECT d.swings+d.penalties,d.event,e.status FROM daily d "
                                  "LEFT JOIN events e ON e.id=d.event WHERE d.day=? AND d.account=?",c.day,key);
            bool started=q.row(),done=started&&!q.text(1).empty();
            if(menuDay!=c.day){menuDay=c.day;menu.focus=0;}
            canPlay=!done&&it!=courses.end();
            menu.normalize(keys());
            auto choice=[&](int y,int x,char hot,string_view title,int width){
                p.cell(y,x,13,hot);p.label(y,x+3,2,title);
                if(menu.focus==hot)menu.mark(p,y,x,width);
            };
            constexpr string_view months[]={"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};
            p.label(3,5,10,"DAILY CHALLENGE");
            p.label(3,28,7,string(months[std::stoi(c.day.substr(4,2))-1])+" "+c.day.substr(6));
            if(it!=courses.end()){
                p.label(7,5,15,it->title);
                p.label(8,5,7,"Hole "+to_string(c.index+1)+"   Par "+to_string((*it)[c.index].par));
                p.label(8,24,11,string("Wind ")+c.wind.name()+" "+to_string(c.wind.mph)+" mph");
            }
            if(done){
                string result=q.text(0)+(q.num()==1?" stroke":" strokes");
                if(it!=courses.end())result+=" ("+relativeText(q.num()-(*it)[c.index].par)+")";
                string status=q.text(2);
                p.band(5,3,status=="confirmed"?34:43,0x17);
                p.label(5,5,0x1f,result);
                p.label(5,26,status=="confirmed"?0x1a:status=="pending"?0x1e:0x1c,
                        status=="confirmed"?"Confirmed":status=="pending"?"Pending upload":"Submission rejected");
                p.label(10,5,7,"Next hole at 00:00 UTC");
            }else if(canPlay){
                p.label(5,29,11,"1 hole");
                choice(5,5,'D',started?"Resume daily round":"Daily round",32);
                if(menu.focus=='D'){
                    p.cell(5,3,0x1e,'>');p.cell(5,4,0x17,' ');
                }
                p.label(10,5,7,started?q.text(0)+(q.num()==1?" stroke":" strokes")+"  \xfa  Finish by 00:00 UTC":
                                    "Free  \xfa  One try  \xfa  Resets 00:00 UTC");
            }else p.label(5,5,8,"Today's course is unavailable.");
            // Use the clubhouse flag, with room below for both standings keys.
            island(p,59,3,7);
            choice(12,5,'T',"Today's standings",25);
            choice(12,42,'Y',"Yesterday's results",27);
            p.band(14,3,74,9,196);
            p.label(15,5,10,"ALL-TIME RECORDS");p.label(15,42,7,"Best 18 holes per BBS");
            for(int i=0;i<4;i++)choice(17+(i/2)*2,5+37*(i%2),char('1'+i),catalog[i].title,25);
            choice(22,5,'R',"Refresh",12);choice(22,20,'H',"Rules",10);choice(22,33,'Q',"Clubhouse",14);
            auto msg=store->meta("message"),last=store->meta("last");
            if(msg=="OK"&&last.size()>=16){
                string stamp=last.substr(0,10)==utc(now).substr(0,10)?last.substr(11,5):last.substr(5,11);
                string label="Last sync "+stamp+" UTC";
                p.label(22,75-int(label.size()),7,label);
            }else if(msg.starts_with("Using registered name"))p.label(22,49,14,"Using registered name");
            else p.label(22,50,14,msg.empty()?"Waiting for first sync":"Offline - saved scores");
            return;
        }
        bool daily=board>=5;
        string mode=daily?"daily":modeFor(catalog[board-1].code);
        string date=daily?utc(now-(board==6?86400:0),true):"";
        string synced=store->meta("sync/"+mode+date);
        p.label(2,4,15,daily?string(board==5?"Today":"Yesterday")+"  /  "+date:string(catalog[board-1].title)+"  /  18 holes");
        p.label(3,4,7,synced.empty()?"No saved standings yet":"Last sync  "+synced);
        int size=std::stoi(store->get("SELECT count(*) FROM board WHERE mode=? AND day=?",mode,date));
        pages=std::max(1,(size+11)/12);page=std::clamp(page,0,pages-1);
        p.label(3,52,11,"Page "+to_string(page+1)+" of "+to_string(pages));
        p.label(5,4,11,"Rank    Golfer              Home BBS                    Strokes");
        p.band(6,3,74,8,196);
        Statement q(store->db,"SELECT rank,bbs,player,score FROM board WHERE mode=? AND day=? ORDER BY pos LIMIT 12 OFFSET ?",mode,date,page*12);
        auto myPlayer=daily?store->get("SELECT player FROM events e JOIN daily d ON e.id=d.event WHERE d.account=? AND d.day=?",key,date):string{};
        if(myPlayer.empty())myPlayer=alias;
        int y=7;
        while(q.row()){
            bool mine=upper(q.text(1))==upper(bbs)&&(!daily||q.text(2)==myPlayer);
            p.label(y,4,mine?14:7,q.text(0));p.label(y,12,mine?14:15,visible(q.text(2),16));
            p.label(y,32,mine?14:3,visible(q.text(1),20));p.label(y++,62,mine?14:10,q.text(3));
        }
        if(y==7)p.label(y,4,7,synced.empty()?"Waiting for the score hub.":"No scores posted yet.");
        auto status=daily?store->get("SELECT status FROM events e JOIN daily d ON e.id=d.event WHERE d.account=? AND d.day=?",key,date):
            store->get("SELECT status FROM events JOIN finishes ON id=event WHERE mode=? ORDER BY score LIMIT 1",mode);
        if(!status.empty())p.label(2,54,status=="confirmed"?10:status=="pending"?14:12,
            status=="confirmed"?"Confirmed":status=="pending"?"Pending upload":"Submission rejected");
        p.label(20,4,8,daily?"Lowest strokes wins. Ties share rank.":"One record per BBS. Ties share rank.");
        option(22,4,"Left/Right","Page");option(22,27,"R","Refresh");option(22,48,"Q","Network Golf");
    }
};
}
