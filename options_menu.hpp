#pragma once
namespace golf {
// The preview always occupies the same 60x16 cells. All controls, including
// the effect browser, share the 17 columns to the right of the divider.
struct OptionsMenu {
    enum Row { Colors, Art, Effects, Music, Rows };
    Row focus=Colors;
    bool testing=false;
    int effect=0;
    string notice;

    static bool available(Row row,const Terminal& term,bool art,const sound::Session& a){
        switch(row){
        case Colors:return !term.consoleOnly;
        case Art:return art;
        case Effects:return a.fxOK();
        case Music:return a.musicOK();
        default:return false;
        }
    }
    void move(int step,const Terminal& term,bool art,const sound::Session& a){
        for(int i=0;i<Rows;++i){
            focus=Row((focus+Rows+step)%Rows);
            if(available(focus,term,art,a))return;
        }
    }
    void normalize(const Terminal& term,bool art,const sound::Session& a){
        if(!available(focus,term,art,a))move(1,term,art,a);
    }
    void draw(Panel& p,const Terminal& term,const Display& d,bool art,const sound::Session& a)const{
        auto hint=[&](int y,int x,string_view key,string_view label){
            p.label(y,x,11,key);
            p.label(y,x+int(key.size())+1,7,label);
        };
        if(testing){
            constexpr int lines=15;
            const int first=std::clamp(effect-lines/2,0,std::max(0,int(sound::Count)-lines));
            p.label(3,63,11,"TEST FX");
            p.label(3,74,11,string(effect<9?"0":"")+std::to_string(effect+1)+"/"+std::to_string(sound::Count));
            for(int i=first;i<sound::Count&&i<first+lines;++i){
                int y=4+i-first;
                if(i==effect)p.cell(y,62,14,'>');
                p.label(y,63,i==effect?14:7,sound::names[i].name);
            }
            p.label(20,1,7,"Test volume");
            p.label(20,13,15,std::to_string(a.flags.fxLevel*10)+"%");
            p.label(20,20,notice.empty()?7:14,notice.empty()?"Testing keeps your effects setting.":notice);
            hint(21,1,"Up/Down","Choose effect");
            hint(21,27,"Enter/Space","Play");
            hint(21,50,"T / Esc","Back to options");
            hint(22,1,"S","Save and exit");hint(22,27,"Q","Cancel options");hint(22,50,"R","Redraw");
            return;
        }

        auto row=[&](Row id,int y,string_view label,string_view value,int ink){
            const bool enabled=available(id,term,art,a);
            const bool selected=enabled&&id==focus;
            if(selected)p.cell(y,62,14,'>');
            p.cell(y,63,!enabled?8:selected?14:13,'1'+id);
            p.label(y,65,!enabled?8:selected?14:15,label);
            p.label(y,79-int(value.size()),!enabled?8:selected?14:ink,value);
        };
        auto shortcut=[&](int y,char key,string_view label,bool enabled){
            p.cell(y,63,enabled?13:8,key);p.label(y,65,enabled?15:8,label);
        };
        p.label(3,63,11,"DISPLAY");
        constexpr string_view modes[]={"16","256","24-bit","Auto","APC (HD)"};
        row(Colors,5,d.choice==Graphics?"Mode":"Colors",modes[term.consoleOnly?Classic:d.choice],11);
        row(Art,7,"Unicode",!art?"--":d.unicode?"ON":"OFF",d.unicode?10:12);
        if(!art)p.label(8,63,8,!term.utf8?"Requires UTF-8":"Off by Sysop");
        else if(d.unicode){
            shortcut(8,'F',"Detail",true);
            p.label(8,73,10,d.simple?"Simple":"  Full");
        }

        p.label(10,63,11,"SOUND");
        if(a.muted)p.label(10,74,14,"Muted");
        const bool sharedReason=(!a.allowMusic&&!a.allowFx)||(!a.capable&&a.allowMusic&&a.allowFx);
        if(sharedReason)p.label(14,62,8,a.allowFx?"Audio unavailable":"Disabled by Sysop");
        auto channel=[&](Row id,int y,string_view label,bool allowed,bool on,int level){
            const bool ok=available(id,term,art,a);
            row(id,y,label,!ok?"--":on?std::to_string(level*10)+"%":"OFF",on?10:12);
            if(!ok&&!sharedReason)p.label(y+1,62,8,!allowed?"Disabled by Sysop":!a.capable?"Audio unavailable":
                           id==Music?"No usable music":"No usable effects");
        };
        channel(Effects,11,"Effects",a.allowFx,a.flags.fx,a.flags.fxLevel);
        channel(Music,13,"Music",a.allowMusic,a.flags.music,a.flags.musicLevel);
        if(a.multi())shortcut(14,'N',"Next track",true);
        shortcut(16,'T',"Test Effects",a.fxOK());
        shortcut(17,'O',"All sound off",a.fxOK()||a.musicOK());

        p.label(20,1,7,"Preview");p.label(20,10,15,term.consoleOnly?"Classic 16":term.label(d.choice));
        int x=35;
        if(!term.consoleOnly&&term.untested(d.choice)){
            p.label(20,36,14,d.choice==Graphics?"APC unavailable":"(untested here)");x=54;
        }
        if(!notice.empty())p.label(20,x,14,notice.substr(0,79-x));
        else if(a.musicOK()){
            p.label(20,x,7,"Track");
            string title=a.title();
            if(int(title.size())>73-x)title=title.substr(0,70-x)+"...";
            p.label(20,x+6,15,title);
        }

        if(!available(focus,term,art,a))p.label(21,1,7,"Classic 16 only. No adjustable options on this connection.");
        else if(focus==Colors){
            hint(21,1,"1","Cycle colors");hint(21,20,"Left/Right","Previous/next");
            p.label(21,50,7,"Course updates live");
        }else if(focus==Art){
            hint(21,1,"2","Toggle Unicode");hint(21,20,"Left/Right","Toggle");
            if(d.unicode)hint(21,41,"F","Detail");
            p.label(21,53,7,"For this visit only");
        }else{
            hint(21,1,focus==Effects?"3":"4","Toggle ON/OFF");
            hint(21,20,"Left/Right","Volume by 10%");
            if(a.muted)p.label(21,47,14,"Z on course to unmute");
            else if(focus==Effects)hint(21,47,"T","Test effects");
            else if(a.multi())hint(21,47,"N","Next track");
            else p.label(21,47,7,"Clubhouse only");
        }
        hint(22,1,"Up/Down","Select");hint(22,20,"Enter","Change");
        hint(22,36,"S","Save and exit");hint(22,54,"Esc","Cancel");hint(22,68,"R","Redraw");
    }

    void testKey(sound::Session& a,char key){
        notice.clear();
        if(key==27||key=='T'){testing=false;a.stopTest();}
        else if(key==' '||key=='\r'){
            if(a.muted)notice="Muted. Press Z on the course to unmute.";
            else if(!a.play(sound::Cue(effect),100,true))notice="Missing or unsupported effect.";
            else notice="Played "+string(sound::names[effect].name);
        }else if(key=='A'||key=='8'||key=='D'||key=='2'){
            effect=(effect+sound::Count+(key=='A'||key=='8'?-1:1))%sound::Count;
        }
    }

    void action(const Terminal& term,Display& d,bool art,sound::Session& a,char key,bool literal){
        notice.clear();
        if(key=='O'){
            if(a.musicOK())a.flags.music=false;
            if(a.fxOK())a.flags.fx=false;
            a.stopTest();a.apply();return;
        }
        if(key=='T'&&a.fxOK()){testing=true;a.stopTest();return;}
        if(key=='N'&&a.multi()){focus=Music;a.next();return;}
        if(key=='F'&&art&&d.unicode){focus=Art;d.simple=!d.simple;return;}
        // The existing input decoder maps Down to '2'. Only a typed 2
        // toggles Unicode. Arrows select without changing the setting.
        if(key=='8'||(key=='2'&&!literal)){
            move(key=='8'?-1:1,term,art,a);return;
        }
        if(key=='U')key='2';
        if(key=='M')key='1';
        if(key=='E')key='3';
        const bool number=key>='1'&&key<='4';
        if(number){
            Row requested=Row(key-'1');
            if(!available(requested,term,art,a))return;
            focus=requested;
        }
        if(!available(focus,term,art,a))return;
        const int step=(key=='A'||key=='-')?-1:(key=='D'||key=='+'||key=='=')?1:0;
        if(!number&&key!=' '&&key!='\r'&&!step)return;
        if(focus==Colors){d.step(step?step:1,term.hd);return;}
        if(focus==Art){d.unicode=!d.unicode;return;}

        const bool fx=focus==Effects;
        auto& enabled=fx?a.flags.fx:a.flags.music;
        auto& level=fx?a.flags.fxLevel:a.flags.musicLevel;
        if(!step)enabled=!enabled;
        else{
            // OFF is the zero step. Keep the last audible level for a
            // toggle or an audition, including after saving and re-entry.
            int old=enabled?level:0;
            int next=std::clamp(old+step,0,10);
            if(next==old)return;
            enabled=next>0;
            if(enabled)level=next;
        }
        a.apply();
        if(fx&&enabled&&!a.muted&&!a.play(sound::Iron))notice="No iron preview.";
    }
};
} // namespace golf
