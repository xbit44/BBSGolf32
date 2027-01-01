void networkStatus(UI& ui,Office& office){
    auto& cfg=office.cfg.network;
    for(;;){
        auto p=ui.page("Network Status","Q  Back");
        p.label(4,4,11,(cfg.live()?"Live A-Net    ":"Loopback      ")+cfg.hub);
        p.label(5,4,7,"BBSName       "+cfg.bbs);
        if(!cfg.ready()||office.cfg.postgres){
            p.label(8,4,14,office.cfg.postgres?"Networking requires SQLite.":"Set Enabled=Yes and BBSName in [Network].");
            ui.show(p);return;
        }
        net::Store state(cfg.folder(office.cfg.data));
        auto registered=state.meta("registered");
        p.label(6,4,7,"Registered    "+(registered.empty()?"Pending":registered));
        p.label(8,4,11,"Last success  "+state.meta("last"));
        p.label(9,4,7,state.meta("message").substr(0,70));
        p.label(11,4,14,"Pending "+state.count("pending"));
        p.label(11,24,10,"Confirmed "+state.count("confirmed"));
        p.label(11,47,12,"Rejected "+state.count("rejected"));
        p.label(13,4,7,"Recent rejections");
        Statement q(state.db,"SELECT mode,reason FROM events WHERE status='rejected' ORDER BY earned DESC LIMIT 3");
        int y=14;
        while(q.row())p.label(y++,4,12,(q.text(0)+"  "+q.text(1)).substr(0,70));
        p.label(17,4,7,"New finishes only. No past course scores will upload.");
        p.label(18,4,11,"S  Sync now     I  Import BBS key from golf-import.json");
        p.label(19,4,11,"R  Retry rejected scores still eligible");
        int k=ui.show(p);
        if(k==27||k=='Q')return;
        if(k=='R'){
            if(ui.input("Retry rejected","Type RETRY to submit eligible rejected events again.",5)!="RETRY")continue;
            state.run("UPDATE events SET status='pending',reason='' WHERE status='rejected' AND (day='' OR day=?)",net::utc(std::time(nullptr),true));
        }
        if(k=='I'&&ui.input("Import BBS key","Type IMPORT to enable Golf for this BBS.",6)!="IMPORT")continue;
        if(k=='S'||k=='I'||k=='R'){
            net::sync(office,false,k=='I');
            ui.notice("Network sync    "+state.meta("message"));
        }
    }
}

