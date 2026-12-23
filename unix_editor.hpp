// Included in golf::desk. Interactive tools stay on the local tty.
inline void clearViewport(){
    if(isatty(STDOUT_FILENO))std::cout<<"\033[0m\033[2J\033[H"<<std::flush;
}
struct UI {
    Screen last{};
    bool first=true;
    termios saved{};
    void size(){
        winsize ws{};
        if(ioctl(STDOUT_FILENO,TIOCGWINSZ,&ws)||ws.ws_col<80||ws.ws_row<24)
            fail("Use a local terminal at least 80 columns by 24 rows.");
    }
    UI(){
        size();
        if(tcgetattr(STDIN_FILENO,&saved))fail("Open a local terminal.");
        auto raw=saved;
        cfmakeraw(&raw);
        raw.c_oflag=saved.c_oflag;
        if(tcsetattr(STDIN_FILENO,TCSANOW,&raw))fail("Cannot read keyboard.");
        std::cout<<"\033[?25l";
    }
    ~UI(){
        tcsetattr(STDIN_FILENO,TCSANOW,&saved);
        clearViewport();
        std::cout<<"\033[?25h"<<std::flush;
    }
    void draw(const Panel& p){
        size();
        if(first)clearViewport();
        constexpr int palette[]={0,4,2,6,1,5,3,7};
        string frame;
        int attr=-1;
        for(int y=0;y<24;++y){
            if(!first&&last[y]==p.frame[y])continue;
            frame+="\033["+to_string(y+1)+";1H";
            for(const auto& tile:p.frame[y]){
                if(attr!=tile.attr){
                    attr=tile.attr;
                    frame+="\033["+to_string((attr&8?90:30)+palette[attr&7])+";"+
                        to_string(40+palette[(attr>>4)&7])+"m";
                }
                frame+=tile.ch;
            }
        }
        if(!frame.empty())std::cout<<od::to_utf8(frame,od::encoding::cp437)<<"\033[0m"<<std::flush;
        last=p.frame;first=false;
    }
    static int byte(int timeout=-1){
        pollfd p{STDIN_FILENO,POLLIN,0};
        if(!::poll(&p,1,timeout))return -1;
        unsigned char b;
        if(::read(STDIN_FILENO,&b,1)!=1)fail("Local terminal closed.");
        return b;
    }
    int key(bool raw=false){
        for(;;){
            int k=byte();
            if(k==27){
                int start=byte(100);
                if(start<0)return 27;
                if(start!='['&&start!='O')continue;
                string seq;
                while(seq.size()<12){
                    int ch=byte(100);
                    if(ch<0)break;
                    seq+=char(ch);
                    if(ch>=64)break;
                }
                if(seq=="A")return Up;
                if(seq=="B")return Down;
                if(seq=="H"||seq=="1~")return Home;
                if(seq=="F"||seq=="4~")return End;
                if(seq=="5~")return PgUp;
                if(seq=="6~")return PgDn;
                continue;
            }
            if(k==3)return 27;
            if(k==10||k==13)return 13;
            if(k==127||k==8)return 8;
            if(k<32)continue;
            if(k>=128){
                if(k<194||k>244)continue;
                string utf(1,char(k));
                for(int n=k<224?1:k<240?2:3;n;--n){
                    int ch=byte(250);
                    if(ch<128||ch>=192)break;
                    utf+=char(ch);
                }
                auto one=od::from_utf8(utf,od::encoding::cp437,od::encoding_errors::replace);
                if(one.size()!=1||od::to_utf8(one,od::encoding::cp437)!=utf)continue;
                k=static_cast<unsigned char>(one[0]);
            }
            return !raw&&k>='a'&&k<='z'?k-32:k;
        }
    }
