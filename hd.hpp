#pragma once
#include "hd_pixels.hpp"
#ifdef _WIN32
#include <wincrypt.h>
#else
#include <md5.h>
#endif
namespace golf::hd {
// SyncTERM's C;L response carries an MD5 file checksum. Compare it using
// the OS provider for cache consistency. A failed check selects ANSI.
inline string checksum(string_view bytes){
    string hex;
#ifdef _WIN32
    HCRYPTPROV prov=0;
    HCRYPTHASH hash=0;
    if(!CryptAcquireContextW(&prov,nullptr,nullptr,PROV_RSA_FULL,CRYPT_VERIFYCONTEXT))return {};
    if(CryptCreateHash(prov,CALG_MD5,0,0,&hash)){
        BYTE data[16]; DWORD size=sizeof(data);
        if(CryptHashData(hash,reinterpret_cast<const BYTE*>(bytes.data()),DWORD(bytes.size()),0)&&
           CryptGetHashParam(hash,HP_HASHVAL,data,&size,0)&&size==16){
            constexpr char chars[]="0123456789abcdef";
            for(auto v:data){hex+=chars[v>>4];hex+=chars[v&15];}
        }
        CryptDestroyHash(hash);
    }
    CryptReleaseContext(prov,0);
#else
    char digest[33]{};
    if(MD5Data(reinterpret_cast<const uint8_t*>(bytes.data()),bytes.size(),digest))hex=digest;
#endif
    return hex;
}
enum Scene { Plain, Club, Sample, Play };
inline string apc(const string& msg){return "\x1b_SyncTERM:"+msg+"\x1b\\";}
struct Layers {
    Canvas& screen;
    Scene visible=Plain;
    Surface ground;
    TerrainKey terrain;
    int originX,originY;
    string wire;
    int oldClub=-1,oldWind=-1,oldMeter=-1;
    struct Marker {
        int x=-1,y=-1;
        bool operator==(const Marker&)const=default;
    };
    Marker ball,aim;
    explicit Layers(Canvas& c):screen(c),originX(8*c.left),originY(16*c.top){}
    void write(string_view data){
        while(!data.empty()){
            auto n=std::min<size_t>(2048,data.size());
            screen.d.write_encoded(data.substr(0,n),od::destination::remote);
            data.remove_prefix(n);
        }
    }
    bool load(int buffer,const Surface& image){
        const string bytes=image.ppm(),sum=checksum(bytes);
        if(sum.empty())return false;
        auto& term=screen.terminal;
        const string name="bg4_"+sum.substr(0,16)+".ppm",stamp=upper(name+"\t"+sum);
        if(!term.images.contains(stamp)){
            write(apc("C;L;"+name));
            if(!screen.reports.imageReply(screen.d,term,stamp,false))return false;
        }
        if(!term.images.contains(stamp)){
            write("\x1b[0;96m\x1b["+to_string(screen.top+24)+";"+to_string(screen.left+2)+
                "HLoading APC (HD) graphics...\x1b[0m");
            write(apc("C;S;"+name+";"+sound::base64(bytes)));
            write(apc("C;L;"+name));
            if(!screen.reports.imageReply(screen.d,term,stamp,true))return false;
        }
        wire+=apc("C;LoadPPM;B="+to_string(buffer)+";"+name);
        return true;
    }
    void paste(int buffer,int sx,int sy,int w,int h,int x,int y){
        wire+=apc("P;Paste;B="+to_string(buffer)+";SX="+to_string(sx)+";SY="+to_string(sy)+
            ";SW="+to_string(w)+";SH="+to_string(h)+";DX="+to_string(originX+x)+";DY="+to_string(originY+y));
    }
    static string slice(const Panel& p,int row,int x,int width){
        string text;
        for(int i=x;i<x+width&&i<80;++i)text+=p.frame[row][i].ch;
        while(!text.empty()&&text.back()==' ')text.pop_back();
        return text;
    }
    static void text(Panel& p,int y,int x,string_view str,Pixel c=cream,Pixel bg=ink){
        for(char ch:str){
            if(x>=80)break;
            p.frame[y][x++]={ch,7,int(c)|RGB::tag,int(bg)|RGB::tag};
        }
    }
    static void fill(Panel& p,int y,int x,int width,Pixel bg=ink){
        text(p,y,x,string(width,' '),cream,bg);
    }
    // ANSI text remains live. Leave the art rectangles empty even on refresh.
    void home(Panel& p,const sound::Session& audio,bool fresh){
        Panel h;
        for(int y=0;y<24;y++)fill(h,y,0,y==23?79:80);
        for(int y=2;y<22;y++)for(int x=34;x<80;x++)h.frame[y][x]={};
        for(int y=0;y<2;y++)for(int x=1;x<30;x++)h.frame[y][x]={};
        text(h,0,32,slice(p,4,5,31));text(h,0,65,slice(p,4,38,16),gold);
        text(h,1,32,slice(p,3,5,31),0x88a4bf);text(h,1,65,slice(p,4,55,20),mint);
        text(h,3,2,slice(p,6,5,31),0xb0ed63);
        text(h,4,2,slice(p,7,5,31));
        auto bar=[&](int row,bool selected){
            if(!selected)return ink;
            constexpr Pixel bg=0x0a3b3b;
            fill(h,row,1,32,bg);
            text(h,row,1,">",gold,bg);
            return bg;
        };
        auto playBg=bar(6,p.frame[8][4].ch=='>');
        text(h,6,3,"Enter",mint,playBg);
        text(h,6,10,slice(p,8,14,23),cream,playBg);
        int row=8;
        auto choice=[&](int y,int x,int width){
            if(p.frame[y][x].ch==' ')return;
            auto bg=bar(row,p.frame[y][x-1].ch=='>');
            bool enabled=(p.frame[y][x].attr&15)!=8;
            text(h,row,2,slice(p,y,x,1),enabled?0xff82f7:0x526175,bg);
            text(h,row++,5,slice(p,y,x+3,width),enabled?cream:0x526175,bg);
        };
        // Left-column labels end before the gap and the right hotkey at x=26.
        constexpr int leftLabelWidth=17;
        for(int y=10;y<=14;y++)choice(y,5,leftLabelWidth);
        ++row;
        for(int y=10;y<=14;y++)choice(y,26,19);
        choice(17,26,16);
        choice(16,5,25); // Display and Sound Options spans both columns.
        choice(17,5,leftLabelWidth);
        text(h,22,2,screen.mode(),mint);
        text(h,22,23,audio.muted?"Muted":audio.musicOK()&&audio.flags.music?
             "Music  "+audio.title().substr(0,24):"Music  OFF",gold);
        text(h,22,58,"v3.1",0x93a8be);
        if(p.frame[19][5].ch=='H'){
            text(h,23,2,slice(p,19,5,54),cream);text(h,23,58,slice(p,20,5,20),gold);
        }else text(h,23,2,"Arrows move    Enter selects    Letters jump to a choice",cream);
        p=h;
        if(fresh){paste(0,0,0,368,320,272,32);paste(0,0,320,232,32,8,0);}
    }
    void moveMarkers(const Shot& s,Ms t,bool sample,bool fresh){
        const int ox=sample?8:0,oy=sample?48:0;
        auto pixel=[](Point p){return inside(p)?Marker{p.x*8+4,p.y*16+8}:Marker{};};
        Marker next=pixel(s.ball(t)),target;
        if(!sample&&s.phase==Aim&&(!s.green||s.marker!=s.center())&&(!s.map||s.target()!=s.pin()))
            target=pixel(s.target());
        if(s.green&&s.phase==Result&&s.path.stop==s.pin())next={};
        if(s.phase==Flight&&!s.path.steps.empty()){
            const int len=int(s.path.steps.size());
            double at=std::clamp(double((t-s.launch).count())/s.interval(),0.,double(len));
            int k=std::min(int(at),len-1);
            auto a=pixel(k?s.path.steps[k-1]:s.origin()),b=pixel(s.path.steps[k]);
            if(a.x>=0&&b.x>=0){
                next.x=int(std::lround(std::lerp(double(a.x),double(b.x),at-k)));
                next.y=int(std::lround(std::lerp(double(a.y),double(b.y),at-k)));
            }
        }
        if(!fresh&&next==ball&&target==aim)return;
        // Composite dirty rectangles against the exact original pixels. The
        // old and new position share one write for a short move, no eraser.
        bool fixedBall=!fresh&&next==ball;
        bool fixedAim=!fresh&&target==aim;
        std::array<Marker,4> points={fresh||fixedBall?Marker{}:ball,fresh||fixedAim?Marker{}:aim,
                                     fixedBall?Marker{}:next,fixedAim?Marker{}:target};
        ball=next;aim=target;
        for(size_t i=0;i<points.size();++i){
            auto a=points[i];if(a.x<0)continue;
            int l=a.x-4,r=a.x+4,b=a.y+5,u=a.y-5;
            for(size_t j=i+1;j<points.size();j++){
                auto& m=points[j];if(m.x<0||std::abs(a.x-m.x)>10||std::abs(a.y-m.y)>12)continue;
                l=std::min(l,m.x-4);r=std::max(r,m.x+4);
                u=std::min(u,m.y-5);b=std::max(b,m.y+5);m={};
            }
            l=std::max(l,0);r=std::min(r,479);u=std::max(u,0);b=std::min(b,255);
            Surface patch(r-l+1,b-u+1);
            for(int y=u;y<=b;y++)for(int x=l;x<=r;x++)patch.dot(x-l,y-u,ground.get(x,y));
            if(aim.x>=0){
                for(int j=0;j<=7;++j){
                    int half=(7-j)/2;
                    patch.box(aim.x-l-half-1,aim.y-u+j-4,2*half+3,2,0x132b32);
                    patch.box(aim.x-l-half,aim.y-u+j-4,2*half+1,1,0xffffff);
                }
            }
            if(ball.x>=0){
                int x=ball.x-l,y=ball.y-u;
                patch.disc(x+1,y+1,3,0x193621);patch.disc(x,y,3,0x16332a);
                patch.disc(x,y,2,0xffffff);patch.dot(x+1,y+1,0xb1d6ea);
            }
            wire+=apc("C;DrawPPMBlob;DX="+to_string(l+ox+originX)+";DY="+to_string(u+oy+originY)+";"+sound::base64(patch.ppm()));
        }
    }
    void course(Panel& p,const Shot& s,Ms t,bool fresh,bool scored){
        Panel h;
        for(int y=0;y<16;y++)fill(h,y,60,20);
        for(int y=0;y<3;y++)for(int x=61;x<79;x++)h.frame[y][x]={};
        if(fresh)paste(1,0,0,144,42,488,3);
        text(h,3,61,slice(p,3,62,18),0xb7f35a);
        text(h,4,61,slice(p,5,62,18),gold);
        text(h,5,61,slice(p,6,62,18));text(h,6,61,slice(p,7,62,18),mint);
        for(int y=7;y<=9;y++)for(int x=61;x<67;x++)h.frame[y][x]={};
        int head=s.green?3:s.club<3?0:s.club<10?1:2;
        if(fresh||oldClub!=head)paste(1,144+48*head,0,48,40,488,116);
        oldClub=head;
        fill(h,7,68,10,0x864919);text(h,7,69,s.selected().name,cream,0x864919);
        text(h,8,68,to_string(s.maxCarry())+(s.green?" ft":" yds"),cream);
        text(h,9,68,"Shots "+slice(p,s.map?11:12,71,6),gold);
        text(h,10,61,slice(p,4,62,18),0xa8eb7a);
        int wind=s.green||!s.wind.mph?8:int(swing::push(s.wind));
        for(int y=12;y<=15;y++)for(int x=61;x<=67;x++)h.frame[y][x]={};
        if(fresh||wind!=oldWind)paste(1,56*(wind%6),84+56*(wind/6),56,56,488,195);
        oldWind=wind;
        text(h,11,64,"N");text(h,13,60,"W");text(h,13,68,"E");
        text(h,12,70,s.green?(s.maxCarry()<55?"Precision":"Flat putt"):"Wind from",mint);
        text(h,13,70,s.green?"No wind":slice(p,14,62,9));
        if(wind!=8)text(h,14,70,"Push "+string(Wind{Direction(wind),1}.name()),gold);
        text(h,15,70,slice(p,1,72,8),0xa5c9da);
        for(int y=16;y<=19;y++)fill(h,y,0,80);
        text(h,16,64,"S",cream);
        text(h,16,2,slice(p,19,2,35),gold);
        text(h,16,45,"APC (HD)",mint);
        text(h,17,2,slice(p,17,2,30),mint);
        text(h,18,2,slice(p,18,3,31));
        if(scored){
            text(h,19,2,"Score",gold);text(h,19,9,slice(p,12,71,8),mint);
            text(h,19,17,s.green?"PUTTING GREEN":slice(p,19,2,5)=="DAILY"?"DAILY 100%":"SCORED ROUND",gold);
        }else{
            text(h,19,2,s.green?"PUTTING GREEN":s.map?"FULL HOLE PRACTICE":"TEE PRACTICE",gold);
            text(h,19,22,"Speed "+to_string(s.speed)+"%",mint);
        }
        for(int x=34;x<79;x++)h.frame[18][x]={};
        if(fresh)paste(1,0,44,360,16,272,288);
        text(h,17,39,"0%        25%      50%     75%    100%",mint);
        text(h,19,35,s.green?"Putt":"Snap",s.phase==Snap?0xff7666:cream);
        text(h,19,56,"Power",gold);
        if(s.phase==Snap)text(h,19,63,to_string(s.power)+"%",mint);
        int cell=s.phase==Power?meter(s.elapsed(t)).cells:s.phase==Snap?s.offset(t):
                 s.phase>=Flight?(s.green?s.cells:s.snap):0;
        int cursor=39+8*std::clamp(cell,-4,38);
        if(oldMeter!=cursor||fresh){
            if(!fresh&&oldMeter>=0)paste(1,oldMeter,44,5,16,272+oldMeter,288);
            paste(1,0,62,5,16,272+cursor,288);oldMeter=cursor;
        }
        for(int y=20;y<=22;y++)fill(h,y,0,80);
        for(int y=20;y<=22;y++)for(int x=0;x<79;x++){
            auto t0=p.frame[y][x];
            if(t0.ch!=' ')text(h,y,x,string(1,t0.ch),t0.attr==8?0xb1bfcd:
                t0.attr==3||t0.attr==11?mint:t0.attr==14?gold:t0.attr==12?0xff8a87:
                t0.attr==10?0xacde6a:t0.attr==13?0xff84e5:cream);
        }
        if(scored&&s.phase==Aim&&!s.green){
            fill(h,21,14,64);
            text(h,21,14,"Carry includes lie. Red needle shows wind push.",0xb1bfcd);
        }
        p=h;
    }
    void draw(Panel& p,bool refresh,Scene kind,const Shot* shot,const Shot& preview,
              const sound::Session& audio,Ms t,bool options,bool scored){
        if(!screen.terminal.graphical(screen.display.choice))kind=Plain;
        const Shot& s=kind==Play?*shot:preview;
        bool fresh=refresh||kind!=visible;
        bool map=kind==Sample||kind==Play;
        const bool changed=map&&!terrain.matches(s);
        // No uploads within a swing. The result view may change the putt zoom.
        if(changed)fresh=true;
        wire.clear();
        bool ok=true;
        if(fresh){
            if(kind==Club)ok=load(0,clubhouse());
            else if(map){
                if(changed){ground=landscape(s);terrain.remember(s);}
                ok=load(0,ground);
                if(ok&&kind==Play)ok=load(1,instruments());
            }
        }
        if(!ok){
            screen.terminal.hd=false;
            if(kind==Club){p.band(16,34,21,7);p.label(16,34,12,screen.mode());}
            if(kind==Sample){
                p.band(1,35,17,7);p.label(1,35,15,"TrueColor 24-bit");
                p.band(20,10,24,7);p.label(20,10,15,screen.mode());
            }
            if(kind==Play&&shot&&shot->phase<Power){
                p.band(22,58,21,7);p.label(22,58,7,"TrueColor 24-bit");
            }
            wire.clear();kind=Plain;map=false;
            p.band(23,0,79,7);p.label(23,2,14,"APC (HD) cache unavailable. Using TrueColor for this visit.");
        }
        if(kind==Club)home(p,audio,fresh);
        if(map){
            bool sample=kind==Sample;
            if(fresh)paste(0,0,0,480,256,sample?8:0,sample?48:0);
            if(sample)for(int y=3;y<19;y++)for(int x=1;x<=60;x++)p.frame[y][x]={};
            else course(p,s,t,fresh,scored);
            moveMarkers(s,t,sample,fresh);
        }
        screen.draw(p,fresh,shot,options||kind!=Plain);
        if(!wire.empty())write(wire);
        visible=kind;
    }
};
} // namespace golf::hd
