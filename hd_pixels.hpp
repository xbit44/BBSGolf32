#pragma once
#include "hd_art.hpp"
// Pixels are sRGB in memory. CTerm decodes raw P6 samples as BT.709.
// The wire format is generated in memory only. All source art is PNG.
namespace golf::hd {
using Pixel=unsigned;
using std::to_string;
constexpr Pixel ink=0x041320,gold=0xf9c65b,mint=0x39e9de,cream=0xfff2d1;
inline unsigned mix(unsigned a,unsigned b,int f){
    f=std::clamp(f,0,256);
    unsigned c=0;
    for(int shift:{0,8,16})c|=((((a>>shift)&255)*(256-f)+((b>>shift)&255)*f)>>8)<<shift;
    return c;
}
inline unsigned light(unsigned a,int step){return mix(a,step>0?0xffffff:0,std::abs(step));}
inline int noise(int x,int y){
    unsigned h=unsigned(x)*0x8538ecb9u+unsigned(y)*0x96a7529bu;
    h=(h^(h>>16))*0x7feb352du;h=(h^(h>>15))*0x846ca68bu;
    return (h^(h>>16))&255;
}
struct Surface {
    int w,h;
    std::vector<Pixel> pixels;
    explicit Surface(int width=0,int height=0,Pixel color=ink):w(width),h(height),pixels(w*h,color){}
    Pixel get(int x,int y)const{return x<0||y<0||x>=w||y>=h?ink:pixels[y*w+x];}
    void dot(int x,int y,Pixel c){if(x>=0&&y>=0&&x<w&&y<h)pixels[y*w+x]=c;}
    void box(int x,int y,int width,int height,Pixel c){
        for(int j=y;j<y+height;j++)for(int i=x;i<x+width;i++)dot(i,j,c);
    }
    void line(int x,int y,int a,int b,Pixel c){
        int n=std::max({std::abs(a-x),std::abs(b-y),1});
        for(int i=0;i<=n;i++)dot(x+(a-x)*i/n,y+(b-y)*i/n,c);
    }
    void disc(int x,int y,int r,Pixel c){
        for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++)if(i*i+j*j<=r*r)dot(x+i,y+j,c);
    }
    template<size_t H,size_t W>
    void sprite(int x,int y,const unsigned (&a)[H][W]){
        for(int j=0;j<int(H);++j)for(int i=0;i<int(W);++i)dot(x+i,y+j,a[j][i]);
    }
    void frame(int x,int y,int width,int height,Pixel c){
        box(x,y,width,1,c);box(x,y+height-1,width,1,c);
        box(x,y,1,height,c);box(x+width-1,y,1,height,c);
    }
    string ppm(int x,int y,int width,int height)const{
        static const auto lut=[]{
            std::array<char,256> data{};
            for(int i=0;i<256;i++){
                double s=i/255.,v=s<=.04045?s/12.92:std::pow((s+.055)/1.055,2.4);
                data[i]=char(std::lround(255*(v<.018?4.5*v:1.099*std::pow(v,.45)-.099)));
            }
            return data;
        }();
        string s="P6\n"+to_string(width)+" "+to_string(height)+"\n255\n";
        s.reserve(s.size()+size_t(width*height*3));
        for(int j=y;j<y+height;++j)for(int i=x;i<x+width;++i){
            auto c=get(i,j);
            for(int k:{16,8,0})s+=lut[(c>>k)&255];
        }
        return s;
    }
    string ppm()const{return ppm(0,0,w,h);}
};
inline Surface clubhouse(){
    Surface a(368,352);
    a.sprite(0,0,art::lodge);
    a.frame(0,0,368,320,0x146966);
    a.sprite(0,320,art::brand);
    return a;
}
// Standardized HUD sprites share one cache record across all shot states.
// Atlas: insignia, club heads, power strip, slider, compass and push arrows.
inline Surface instruments(){
    Surface a(360,196);
    a.sprite(0,0,art::badge);
    a.sprite(144,0,art::wood);
    for(int i=1;i<=3;i++){
        int x=144+48*i;
        for(int j=-2;j<=2;++j)a.line(x+39+j,1,x+28+j,25,j==-1?cream:j==0?0xa6b5cd:0x45597a);
        for(int y=0;y<14;++y){
            int inset=std::abs(y-7)/3;
            int left=x+4+inset+(i==2?y/2:0);
            a.box(left,21+y,34-inset*2,1,i==3?light(0xa58950,95-14*y):light(0xbfcddd,75-12*y));
            if(y>2&&y<12&&y%2)a.box(left+3,21+y,24-inset,1,0x314353);
        }
    }
    a.frame(0,44,360,16,gold);
    for(int j=2;j<14;j++){
        a.box(2,44+j,39,1,light(0x145b71,52-j*6));
        for(int i=0;i<38;i++){
            Pixel c=i<19?mix(0x0a9e52,0xc5eb25,14*i):mix(0xc5eb25,0xff3d38,14*(i-19));
            if(i>=35)c=0xffb70b;
            a.box(43+8*i,44+j,7,1,light(c,j<5?95-j*16:36-j*5));
        }
    }
    a.box(41,44,2,16,cream);
    a.box(0,62,5,16,0x101518);a.box(1,62,3,16,0x00ffff);a.box(2,63,1,14,0xffffff);
    // Nine compass sprites, eight push headings plus calm.
    for(int k=0;k<=8;++k){
        const int x=28+56*(k%6),y=112+56*(k/6);
        a.disc(x,y,27,0x86521c);a.disc(x,y,26,gold);a.disc(x,y,25,ink);
        for(int j=0;j<32;++j){
            double rad=j*std::numbers::pi/16.;
            auto xx=[&](int r){return x+int(std::lround(r*std::sin(rad)));};
            auto yy=[&](int r){return y-int(std::lround(r*std::cos(rad)));};
            a.line(xx(23),yy(23),xx(j%4?22:18),yy(j%4?22:18),j%4?0x4a7977:cream);
            if(j%4==0)a.line(x,y,xx(16),yy(16),0x416775);
        }
        if(k<8){
            const double rad=k*std::numbers::pi/4.,dx=std::sin(rad),dy=-std::cos(rad);
            for(int i=-4;i<=4;i++)for(int sign:{-1,1})
                a.line(x+int(i*dy),y-int(i*dx),x+int(sign*22*dx),y+int(sign*22*dy),
                    sign>0?(i<0?0xff7171:0xe92525):(i<0?cream:0xb79a63));
        }
        a.disc(x,y,4,0x593519);a.disc(x,y,2,gold);
    }
    return a;
}
// The selected course can be replaced in place. Compare the actual
// immutable layout rather than a pointer, hole number or zoom alone.
struct TerrainKey {
    Map field{};
    Tee tee=Tee::Pines;
    bool green=false;
    int zoom=0;
    bool matches(const Layout& s) const {
        if(green!=s.green||zoom!=s.zoom)return false;
        if(!s.map)return field.hole.x<0&&tee==s.tee;
        return field.hole==s.map->hole&&field.tee==s.map->tee&&field.cells==s.map->cells;
    }
    void remember(const Layout& s){
        field=s.map?*s.map:Map{};tee=s.tee;green=s.green;zoom=s.zoom;
    }
};
// Use the collision grid itself. Neighbor interpolation rounds the rim, but
// every playable cell center has its original lie and remains aimable.
inline Surface landscape(const Layout& s){
    Surface a(480,256);
    const bool deep=RGB::deepWater(s);
    auto raw=[&](int x,int y){
        return s.map?s.map->at(s.fieldCell({x,y})):s.tile({x,y});
    };
    auto cell=[&](int x,int y){
        char k=raw(x,y);
        return k==','?'.':k;
    };
    const bool putting=s.green;
    for(int y=0;y<a.h;y++)for(int x=0;x<a.w;x++){
        int cx=x/8,cy=y/16;
        int u=x%8-4,v=y%16-8;
        char orig=cell(cx,cy);
        int i=cx+(u<0?-1:1),j=cy+(v<0?-1:1);
        char other[]={orig,cell(i,cy),cell(cx,j),cell(i,j)};
        int fx=std::abs(u)*2,fy=std::abs(v);
        int weights[]={(16-fx)*(16-fy),fx*(16-fy),(16-fx)*fy,fx*fy};
        char k=orig;
        int best=0;
        for(char kind:other){
            int score=0;
            for(int q=0;q<4;q++)if(other[q]==kind)score+=weights[q];
            if(score>best){best=score;k=kind;}
        }
        const int n=noise(x,y),t=noise(x/3,y/2);
        const int grain=(n-128)/14+(t-128)/28;
        auto adjoins=[&](char c){return std::find(other,other+4,c)!=other+4;};
        Pixel col=0x13401f;
        if(k=='w'){
            // A second wider depth band and thin broken glints.
            bool shallow=best<255||cell(cx-1,cy)!='w'||cell(cx+1,cy)!='w'||
                cell(cx,cy-1)!='w'||cell(cx,cy+1)!='w';
            int ripple=noise((x+noise(7,y)%17)/9,y);
            int wave=(ripple-125)/9+(noise(x/17,y/2)-128)/15;
            col=mix(deep?0x157eda:0x079fae,deep?0x071a57:0x03345e,
                    shallow?std::clamp((best-120)*13/10,0,175):231);
            col=light(col,wave+(ripple>245?85:0)+grain/3);
            if(best<152)col=light(n<100?0x554335:0xc79c61,(t-135)/2);
            else if(best<168)col=light(0x174451,grain);
        }else if(k=='s'){
            col=light(best<150?0x985d29:best<182?0xe4b360:0xffe7a6,grain*2+n%14);
            if(best==256&&t>238)col=0xfff0bd;
        }else if(k=='g'){
            col=light(best<145?0x62a037:best<174?0x85c53e:0x70be39,grain+((x+y/2)/(putting?26:7)%2?8:-8));
        }else if(k=='.'){
            col=light(((x+y*2/3)/12)%2?0x70b52c:0x4e9b1e,grain);
            if(best<150&&!adjoins('s'))col=light(col,-26);
        }else if(k=='r'){
            col=light(0x286719,grain*2+(t-160)/10);
        }else if(k=='!'){
            col=light(0x12362a,grain);
        }else{
            col=light(0x164e29,grain*2+(t-160)/6);
            if(!putting&&(k=='#'||k=='T')){
                int nearest=32;
                for(int b=-1;b<=1;b++)for(int d=-2;d<=2;d++){
                    char z=cell(cx+d,cy+b);
                    if(z!='#'&&z!='!'&&z!='T')
                        nearest=std::min(nearest,std::max(0,std::max(std::abs(u-8*d)-4,std::abs(v-16*b)-8)));
                }
                if(nearest>2)col=mix(col,art::grove[y%72][x%96],std::min(240,(nearest-2)*26));
            }
        }
        if(k=='g'&&putting){
            double radius=std::hypot(x-(8.*s.pin().x+4),y-(16.*s.pin().y+8));
            col=light(col,-std::clamp(int((radius-60)*.33),0,62)+grain/3);
        }
        if(k!='w'&&adjoins('w')&&best<169)col=light(col,-65);
        if(k!='s'&&adjoins('s')&&best<154)col=light(col,-76);
        a.dot(x,y,col);
    }
    for(int j=0;j<16;j++)for(int i=0;i<60;i++){
        int x=8*i+4,y=16*j+8;
        if(cell(i,j)=='T'){
            const auto seed=noise(i,j);
            const int r=5+seed%4;
            a.disc(x+1,y+2,r,0x0a381c);
            for(int v=-r;v<=r;v++)for(int u=-r;u<=r;u++){
                if(u*u+v*v>r*r||cell(std::clamp(x+u,0,479)/8,std::clamp(y+v,0,255)/16)!='T')continue;
                auto color=(seed%3)?art::oak[(v+r)*33/(2*r)][(u+r)*33/(2*r)]:
                                    art::pine[(v+r)*41/(2*r)][(u+r)*28/(2*r)];
                a.dot(x+u,y+v,light(color,seed%24));
            }
        }else if(!putting&&(raw(i,j)==','||(!s.map&&(s.isAngel()?
                 ((i==43&&j==1)||(i==46&&j==3)):((i==8&&j==11)||(i==12&&j==13)))))){
            a.box(x-2,y-1,5,4,0x503521);a.box(x-2,y-2,4,4,gold);a.box(x-2,y-2,4,1,cream);
        }
    }
    const auto pin=s.pin();
    int x=8*pin.x+4,y=16*pin.y+8;
    if(putting){
        a.disc(x,y,4,0x417326);a.disc(x,y-1,4,cream);a.disc(x,y-1,3,0x21190b);
        a.line(x-1,y-3,x+1,y-3,0x704620);
    }else{a.disc(x,y,3,cream);a.disc(x,y,2,0x201809);}
    if(!putting){
        const int side=x+14<a.w?1:-1;
        const int top=std::max(0,y-20);
        a.line(x,y,x+side*10,y+3,0x4d7620);
        a.box(x,top,2,y-top,cream);a.box(x+1,top,1,y-top-2,0xb4a982);
        for(int i=1;i<=13;i++)a.box(x+side*i,top+i/4,1,std::min(y-top-2,9-i/2),i<4?0xff5753:0xf61923);
    }
    return a;
}
} // namespace golf::hd
