#pragma once
// Included after Panel. Color state belongs to the display, never to a shot.
namespace golf {
struct Indexed {
    using Byte=unsigned char;
    std::array<std::array<Tile,60>,16> base{};
    const Map* course=nullptr;
    std::array<std::array<Tile,60>,16> art{};
    bool artReady=false,plain=false;
    std::array<std::array<Tile,60>,16> rgb{};
    bool rgbReady=false,rgbArt=false;
    int zoom=0;
    Tee tee=Tee::Pines;
    bool green=false,valid=false;

    static Tile pixel(int code,int ink,int paper){
        return {char(code),7,Byte(ink),Byte(paper)};
    }
    // Only enlarged round maps have repeated source cells. Keep each
    // hazard's entire footprint and draw its varying rim inside that area.
    std::array<std::array<Tile,60>,16> detail16{};
    void contour(const Layout& s,int x,int y,char kind,double noise){
        auto& t=base[y][x];
        auto& old=detail16[y][x];
        old={};
        if(kind!='T'&&kind!='w'&&kind!='s'&&kind!='g'&&kind!='r'&&kind!='.')return;
        // Work beyond the viewport, so cropping does not add a false shore.
        // Weight a row as two columns. The diagonal samples round off corners.
        double edge=36,across=6,along=6;
        int sides=0,vertical=0,horizontal=0;
        int nx=0,ny=0;
        for(int j=-2;j<=2;j++)for(int i=-5;i<=5;i++){
            if(!i&&!j)continue;
            if(s.map->at(s.fieldCell({x+i,y+j}))==kind)continue;
            const int a=std::abs(i),b=std::abs(j);
            double dx=std::max(0.,a-.5),dy=std::max(0.,2*b-1.);
            if(j==0)across=std::min(across,dx);
            if(i==0)along=std::min(along,dy);
            if(dx*dx+dy*dy<edge){edge=dx*dx+dy*dy;nx=i;ny=j;}
            if(a+b==1){++sides;vertical+=j;horizontal+=i;}
        }
        const double px=x+s.map->hole.x*3,py=y+s.map->hole.y*2;
        // Carve a rounded inner contour where two shores meet.
        double radius=std::min(4.5,.82*s.zoom);
        double ax=std::max(0.,radius-across),ay=std::max(0.,radius-along);
        double coast=std::min(std::sqrt(edge),radius-std::sqrt(ax*ax+ay*ay));
        const double wave=.56*std::sin(px*.40+py*.48)+.39*std::sin(px*.29-py*1.12);
        double depth=coast+wave+(noise-.5)*.40;
        // The collar is still putting turf. Pull the short grass inward
        // in uneven arcs without moving the physical edge or covering the cup.
        double bend=.72*std::sin(.30*px-.45*py)+.53*std::cos(.54*px+.42*py)+.30*wave;
        double rim=coast+.96*bend-.36*(ax>0&&ay>0);
        if(!sides){horizontal=nx;vertical=ny;}
        // The half block faces the shore. Keep full cells in narrow slivers.
        const int lip=vertical<0?223:vertical>0?220:horizontal<0?221:222;
        auto dos=[&](int glyph,int attr){old={char(glyph),Byte(attr)};};
        if(kind=='T'){
            // Darker, sparser-looking tips surround the sunlit star clusters.
            // Every collidable cell still has a star in either palette.
            bool tip=depth<.81;
            t.bg=tip?22:depth<1.24?236:234;
            if(tip)t.fg=depth<.08?58:94;
            dos('*',tip?0x20:depth<1.20?0x06:0x07);
        }else if(kind=='s'){
            if(rim<-.22)t=pixel(177,64,179);
            else if(rim<.45)t=pixel(lip,101,179);
            else if(sides&&depth<.88)t=pixel(lip,137,179);
            else if(depth<1.30)t=pixel(176,222,179);
            else if(depth<2.15)t=pixel(177,229,179);
            else t=pixel(noise<.16?177:178,229,179);
            if(rim<.1)dos(lip,0x62);else dos(depth<.78?176:depth<1.6?177:178,0x6e);
        }else if(kind=='w'){
            int blue=depth<1.6?32:depth<3.3?25:24;
            if(rim<.12)t=pixel(lip,29,32);
            else if(depth<.02)t=pixel(177,30,32);
            else if(sides&&depth<1.35)t=pixel(lip,38,32);
            else if(depth<.85)t=pixel(176,38,32);
            else if(noise<.10&&depth>1.85)t=pixel(196,blue==24?32:39,blue);
            else t=pixel(219,blue,blue);
            if(sides&&depth<.25)dos(lip,0x13);
            else dos(noise<.11&&depth>1.8?196:depth<1.6?178:219,0x19);
        }else if(kind=='g'){
            if(std::abs(x-s.pin().x)<=1&&std::abs(y-s.pin().y)<=1)return;
            if(rim<-.28)t=pixel(178,28,107);
            else if(rim<.52)t=pixel(177,28,107);
            else if(rim<1.12)t=pixel(lip,64,107);
            else if(rim<1.90)t=pixel(176,65,107);
            if(rim<-.14)dos(176,0x20);
            else if(rim<.60)dos(176,0x28);
        }else if(kind=='.'){
            // Avoid straight cuts in the mowing stripes at the grass line.
            if(rim<.28)t=pixel(176,22,34);
            else if(rim<.91)t=pixel(lip,28,t.bg);
            if(rim<.1)dos(176,0x28);
        }else if(depth<1.12){
            t=pixel(177,28,22);
            dos(177,0x20);
        }
    }
    void classic(Panel& panel,const Layout& layout){
        if(!layout.map||!layout.green)return;
        prepare(layout);
        for(int y=0;y<16;y++)for(int x=0;x<60;x++){
            auto& a=panel.frame[y][x];
            auto c=Byte(a.ch);
            if(c=='.'||c=='v'||c==','||c==254)continue;
            const auto& deco=detail16[y][x];
            if(deco.ch!=' ')a=deco;
        }
    }
    // Recompute only on map changes. Stable decorative noise never consumes
    // gameplay randomness. One map cell remains one terminal cell.
    void prepare(const Layout& s){
        if(valid&&zoom==s.zoom&&course==s.map&&green==s.green&&tee==s.tee)return;
        artReady=rgbReady=false;
        zoom=s.zoom;green=s.green;tee=s.tee;course=s.map;valid=true;
        auto at=[&](int x,int y){return inside({x,y})?s.tile({x,y}):'#';};
        uint32_t state=2112;
        for(int y=0;y<16;++y)for(int x=0;x<60;++x){
            auto& out=base[y][x];
            const char l=at(x-1,y),r=at(x+1,y),u=at(x,y-1),d=at(x,y+1);
            auto touches=[&](char c){return l==c||r==c||u==c||d==c;};
            state=state*1664525u+1013904223u;
            const double noise=state/4294967296.;
            switch(at(x,y)){
            case '!':out=pixel(' ',16,16);break;
            case '#':{
                double depth=9;
                for(int j=std::max(0,y-4);j<=std::min(15,y+4);++j)
                    for(int i=std::max(0,x-8);i<=std::min(59,x+8);++i)
                        if(at(i,j)!='#')depth=std::min(depth,std::sqrt(double((x-i)*(x-i))+3.24*(y-j)*(y-j)));
                depth-=.65*(std::sin(.55*x+.75*y)+.64*std::cos(.7*x-1.25*y)+.45*std::sin(.23*x-1.9*y)+noise*.55);
                out=pixel(depth>5?176:177,22,depth>6?233:depth>4?234:depth>2?235:236);
                if(touches('r')||touches('T'))out=pixel(177,23,22);
                if(touches('w'))out=pixel(177,235,22);
                break;
            }
            case 'r':
                out=touches('.')||touches('g')||touches(',')?pixel(176,22,28):pixel(176,28,22);
                break;
            case 'T':out=pixel('*',94,234);break; // Contour sets tip status before canopy shading.
            case 's':out=pixel(177,229,179);break;
            case 'g':out=pixel(' ',255,107);break;
            case 'w':{
                bool deep=l=='w'&&r=='w'&&u=='w'&&d=='w'&&at(x-2,y)=='w'&&at(x+2,y)=='w';
                int blue=deep?25:32;
                if(deep&&at(x,y-2)=='w'&&at(x,y+2)=='w')blue=24;
                if(u!='w'&&d!='w')out=pixel(219,32,32);
                else if(u!='w'||d!='w')out=pixel(u!='w'?223:220,38,blue);
                else if(l!='w'||r!='w')out=pixel(l!='w'?221:222,38,32);
                else if(noise<.19)out=pixel(196,deep?39:45,blue);
                else out=pixel(219,blue,blue);
                break;
            }
            default:{
                auto stripe=[&](double offset){return int((x+1.45*(y+offset))/4)%2?34:70;};
                out=pixel(220,stripe(.75),stripe(.25));
            }}
            if(green&&course)contour(s,x,y,at(x,y),noise);
            if(at(x,y)=='T'){
                const bool tip=out.bg==22,tinyTree=tip&&out.fg==58;
                Landscape::canopy(out,x,y);
                art[y][x]=Landscape::terrain(s,x,y,out,tip,tinyTree,false);
            }
        }
    }
    void prepareArt(const Layout& s,bool simple){
        if(artReady&&plain==simple)return;
        for(int y=0;y<16;y++)for(int x=0;x<60;x++){
            if(s.tile({x,y})!='T')
                art[y][x]=Landscape::terrain(s,x,y,base[y][x],false,false,simple);
        }
        plain=simple;artReady=true;rgbReady=false;
    }
    void classicArt(Panel& panel,const Layout& s,bool simple){
        prepare(s);prepareArt(s,simple);
        for(int y=0;y<16;y++)for(int x=0;x<60;x++){
            auto& a=panel.frame[y][x];
            auto c=Byte(a.ch);
            if(c=='v'||c=='.'||c==','||c==254){
                a.symbol=c=='v'?U'▼':c==','?U'·':c=='.'?U'•':U'●';
                continue;
            }
            if(c==191||c==218||c==220)continue;
            if(auto glyph=art[y][x].symbol){
                a.symbol=simple&&c=='*'?U'♠':glyph;
                switch(s.tile({x,y})){
                    case '.':case 'g':a.attr=0x2a;break;
                    case 's':a.attr=0x6e;break;
                    case 'w':a.attr=0x19;break;
                    case 'T':a.attr=0x20;break;
                }
            }
        }
    }
    void paint(Panel& panel,const Layout* layout,bool unicode=false,bool simple=false,bool truecolor=false){
        constexpr Byte ink[]={16,25,70,37,124,133,179,250,244,67,119,87,203,213,221,231};
        constexpr Byte paper[]={16,17,28,23,124,90,130,250};
        if(layout){
            prepare(*layout);
            if(unicode)prepareArt(*layout,simple);
            if(truecolor&&(!rgbReady||rgbArt!=unicode)){
                rgb=unicode?art:base;
                for(int y=0;y<16;y++)for(int x=0;x<60;x++)RGB::turf(rgb[y][x],*layout,x,y);
                rgbReady=true;rgbArt=unicode;
            }
        }
        for(int y=0;y<23;y++)for(int x=0;x<80;++x){
            auto& a=panel.frame[y][x];
            if(layout&&y<16&&x<60){
                const auto c=Byte(a.ch);
                const Tile& source=unicode?art[y][x]:base[y][x];
                a=truecolor?rgb[y][x]:source;
                if(truecolor){
                    if(c=='.'||c=='v'||c==','||c==254||c==191||c==218||c==220){
                        bool flag=c==191||c==218||c==220;
                        bool dark=c==254||(unicode&&(source.bg==229||source.bg==223));
                        a.fg=RGB::tag|(flag?(unicode?0xff0000:0xd70000):dark?0:0xffffff);
                        a.ch=char(c);a.symbol=0;
                        if(unicode&&!flag)a.symbol=c=='v'?U'▼':c==','?U'·':c=='.'?U'•':U'●';
                    }else if(unicode&&c=='*'&&simple)a.symbol=U'♠';
                    continue;
                }
                if(unicode){
                    if(c=='.'||c=='v'||c==','){
                        // Keep the white ball visible on light sand.
                        int markerInk=(a.bg==229||a.bg==223)?16:231;
                        a=Landscape::glyph(c=='v'?U'▼':c=='.'?U'•':U'·',markerInk,a.bg);
                    }else if(c==191||c==218||c==220)a=pixel(c,196,a.bg);
                    else if(c==254)a=Landscape::glyph(U'●',16,a.bg);
                    else if(c=='*'&&simple)a.symbol=U'♠';
                    continue;
                }
                if(c=='.'||c=='v'||c==',')a=pixel(c,231,a.bg);
                else if(c==191||c==218||c==220)a=pixel(c,160,a.bg);
                else if(c==254)a=pixel(c,16,a.bg);
                continue;
            }
            const bool side=layout&&y<16&&x>=60;
            if(a==Tile{}&&!side)continue;
            int bg=paper[a.attr>>4],fg=ink[a.attr&15];
            if(side&&bg==16)bg=233;
            if(side&&y==4)fg=80;
            if(side&&y==9&&bg==130)fg=230;
            if(layout&&y==18){
                if(a.attr==0x0c)fg=203;
                if(a.attr==0x0b||a.attr==0x4b)fg=51;
                if(a.attr==0x0e)fg=226;
            }
            a=pixel(a.ch,fg,bg);
            if(truecolor){a.fg=RGB::ui(fg);a.bg=RGB::ui(bg);}
        }
    }
};
} // namespace golf
