#pragma once
namespace golf {
// Values 1..255 are indexed colors, zero is classic. Tag packed RGB so
// even pure black is distinct in the retained screen and in ANSI output.
struct RGB {
    static constexpr int tag=0x1000000;
    static int shade(int color,int adjustment=0){
        auto component=[&](int shift){
            return std::clamp(((color>>shift)&255)+adjustment,0,255)<<shift;
        };
        return tag|component(16)|component(8)|component(0);
    }
    static string parameter(int c){
        if(c<tag)return "5;"+std::to_string(c);
        return "2;"+std::to_string((c>>16)&255)+";"+std::to_string((c>>8)&255)+";"+std::to_string(c&255);
    }
    static int ui(int index){
        switch(index){
        case 16:return tag;
        case 17:return tag|0x102644;
        case 23:return tag|0x124e57;
        case 25:return tag|0x308fc5;
        case 28:return tag|0x296740;
        case 37:return tag|0x35b4bc;
        case 51:return tag|0x4deff5;
        case 67:return tag|0x5789b1;
        case 70:return tag|0x70bb58;
        case 80:return tag|0x65dbcf;
        case 87:return tag|0x63edf2;
        case 90:return tag|0x713479;
        case 119:return tag|0x9eee78;
        case 124:return tag|0x952d38;
        case 130:return tag|0x955424;
        case 133:return tag|0xb275c8;
        case 179:return tag|0xe6ae56;
        case 203:return tag|0xff6666;
        case 213:return tag|0xf597ed;
        case 221:return tag|0xffd66b;
        case 226:return tag|0xffef4f;
        case 230:return tag|0xffedbe;
        case 233:return tag|0x0b151c;
        case 244:return tag|0x849299;
        case 250:return tag|0xc3ced2;
        default:return tag|0xffffff;
        }
    }
    // Both water palettes are tied to the source map. Never key off the
    // golfer, session, ball position, animation frame or zoom level.
    static bool deepWater(const Layout& s){
        if(!s.map)return s.isAngel();
        auto& m=*s.map;
        return ((m.tee.x+3*m.tee.y+5*m.hole.x+7*m.hole.y)&1)!=0;
    }
    static void turf(Tile& t,const Layout& s,int x,int y){
        const char kind=s.tile({x,y});
        const double v=Landscape::variation(x,y,42);
        const int light=int(4*std::sin(.16*x-.24*y)+3*std::cos(.28*y+.08*x));
        const int fleck=int(v*9)-4;
        const bool deep=deepWater(s);
        auto rgb=[&](int index){
            if(kind=='!')return tag;
            if(kind=='T'){
                if(index==22)return shade(0x16432e,light+fleck);
                constexpr int leaves[]={0x092c22,0x3d753b,0x608741,0x85a346,0xafaa4d,0x37713f,0x558a4d,0x94ba62};
                return shade(leaves[int(v*8)],light);
            }
            if(kind=='w'){
                // Preserve bank shapes, highlights and deep ripples.
                switch(index){
                case 29: case 30:return shade(0x328d82,light);
                case 38:return shade(deep?0x40bacc:0x64cad5,light);
                case 39: case 45: case 81:return shade(deep?0x79d6e6:0xa2e9eb);
                case 24:return shade(deep?0x103973:0x226c9d,light);
                case 25:return shade(deep?0x12548c:0x3488b3,light);
                default:return shade(deep?0x167ba7:0x43a4c5,light);
                }
            }
            switch(index){
            case 16:return tag;
            case 22:return shade(0x205534,light+fleck);
            case 23:return shade(0x1b4836,light);
            case 28:return shade(0x387b43,light);
            case 34:return shade(0x529c4e,light);
            case 64:return shade(0x66994a,light);
            case 65:return shade(0x73aa5b,light);
            case 70:return shade(0x6eb259,light);
            case 107:return shade(0x94cf79,light);
            case 101:return shade(0xb09558,light);
            case 137:return shade(0xc4a46c,light);
            case 179:return shade(0xd8b877,light+fleck);
            case 222: case 223: case 229:return shade(0xffe4ab,light+fleck);
            case 233:return shade(0x0a211f,light);
            case 234:return shade(0x0c3025,light);
            case 235:return shade(0x123c2c,light);
            case 236:return shade(0x184834,light);
            default:return ui(index);
            }
        };
        t.fg=rgb(t.fg);t.bg=rgb(t.bg);
        if(t.ch==' '&&(!t.symbol||t.symbol==' '))t.fg=tag|0xffffff;
    }
};
} // namespace golf
