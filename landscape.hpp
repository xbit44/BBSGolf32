#pragma once
// A single terminal cell always represents the original lie. Sample the
// terrain beyond the visible green so the frame never becomes a shoreline.
namespace golf {
struct Landscape {
    static double variation(int x,int y,int salt){
        uint32_t h=uint32_t(x+60*y)+uint32_t(salt)*0x9e3779b9u;
        h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;
        return h/4294967296.;
    }
    static void canopy(Tile& t,int x,int y){
        constexpr unsigned char mixed[]={16,58,94,130,136,172,179,28,70,106,16,94};
        constexpr unsigned char tips[]={28,58,94,64,130};
        double h=variation(x,y,66);
        t.fg=t.bg==22?tips[int(5*h)]:mixed[int(12*h)];
        t.bg=22;
    }
    static Tile glyph(char32_t c,int fg,int bg){
        return {' ',7,(unsigned char)fg,(unsigned char)bg,c};
    }
    // A 4 by 6 sample grid for each sloping block. Choose the closest
    // coverage, including the inverted version using swapped colors.
    static Tile slope(double distance,double gx,double gy,int fg,int bg,bool simple){
        constexpr char32_t symbols[]=U" ▀▄▌▐◤◥◣◢";
        constexpr unsigned masks[]={0,0xfff,0xfff000,0x333333,0xcccccc,
            0x11337f,0x88ccef,0xf73311,0xfecc88,0x310000,0x710000,0x311000,
            0x733100,0x331110,0xffffec,0xffffe8,0xfffeec,0xffecc8,0xfeeecc,
            0xffe800,0xc80000,0xe80000,0xc88000,0xecc800,0xcc8880,0xffff73,
            0xffff71,0xfff773,0xff7331,0xf77733,0xff7100};
        unsigned sample=0;
        for(int j=0;j<6;j++)for(int i=0;i<4;i++)
            if(distance+gx*((i-1.5)/4.)+gy*((j-2.5)/6.)>0)sample|=1u<<(j*4+i);
        int best=25,index=0;bool reverse=false;
        for(int i=0;i<(simple?5:int(std::size(masks)));i++){
            int n=std::popcount(sample^masks[i]);
            if(std::min(n,24-n)<best){best=std::min(n,24-n);index=i;reverse=n>12;}
            if(!best)break;
        }
        return glyph(index<9?symbols[index]:char32_t(0x1fb3c+index-9),
                     reverse?bg:fg,reverse?fg:bg);
    }
    static Tile terrain(const Layout& s,int x,int y,Tile t,bool tip,bool tinyTree,bool simple){
        const auto kind=s.tile({x,y});
        const double v=variation(x,y,s.zoom),u=variation(x,y,7);
        if(kind=='T'){
            t.symbol=simple?U'♠':tinyTree?U'▴':tip&&v<.44?U'▲':v<.62?U'♠':U'♣';
            return t;
        }
        if(kind=='r'){
            if(!s.green)return t;
            if(v<.13&&!simple)return glyph(U"⠴⢆⢤⠊⡄⠆⠒⠤"[int(u*8)],34,22);
            return glyph(U'░',u<.96?28:64,22);
        }
        if(kind=='.'){
            if(s.green&&t.fg==28)return glyph(U'░',28,t.bg);
            const double phase=(x+1.45*y+.9)*.7853981633974483;
            const double g=.7853981633974483*std::cos(phase);
            return slope(std::sin(phase),g,1.45*g,70,34,simple);
        }
        if(kind!='w'&&kind!='s'&&kind!='g')return t;
        if(!s.green){
            if(kind=='s')return glyph(simple?U'░':U"⠳⡖⢥⣅"[int(v*4)],179,229);
            if(kind=='w'&&v<.27)return glyph(U'≈',u>.38?81:45,t.bg);
            return t;
        }
        // Distance to the nearest unlike tile in terminal aspect ratio.
        // Use the local normal to cut a diagonal within the current cell.
        double best=64,gx=0,gy=0;
        for(int j=-3;j<=3;j++)for(int i=-6;i<=6;i++){
            const Point p{x+i,y+j};
            if((s.map?s.map->at(s.fieldCell(p)):s.tile(p))==kind)continue;
            const double a=i>0?.5-i:i<0?-.5-i:0.;
            const double b=j>0?1.-2*j:j<0?-1.-2*j:0.;
            if(a*a+b*b<best){best=a*a+b*b;gx=a;gy=2*b;}
        }
        const double dist=std::sqrt(best);
        const double p=.61*x+.92*y,q=1.1*x-.73*y;
        const double d=dist+.60*std::sin(p)+.32*std::sin(q);
        gx=gx/dist+.366*std::cos(p)+.352*std::cos(q);
        gy=gy/dist+.552*std::cos(p)-.2336*std::cos(q);
        auto edge=[&](double threshold,int ink,int paper){
            return slope(d-threshold,gx,gy,ink,paper,simple);
        };
        if(kind=='g'){
            if(std::abs(x-s.pin().x)<=1 && std::abs(y-s.pin().y)<=1)
                return glyph(U' ',107,107);
            if(d<.12)return glyph(U'░',28,64);
            if(d<1.02)return edge(.42,65,64);
            if(d<2.30)return edge(1.37,107,65);
            return glyph(U' ',107,107);
        }
        if(kind=='s'){
            if(d<.90)return edge(.44,179,101);
            if(d<1.95)return edge(1.35,229,179);
            return glyph(simple?U'·':U"⠂⡀⢄⠤⠊⠐⡢⠨"[int(8*v)],u<.72?179:223,229);
        }
        if(d<.82)return edge(.30,38,30);
        if(d<1.72)return edge(1.29,32,38);
        int blue=d<3.5?25:24;
        if(v<.23)return glyph(U'≈',d<3.5?45:39,blue);
        return edge(2.45,blue,32);
    }
};
}
