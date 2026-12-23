#pragma once
#include "course.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <cstdint>

namespace practice {
struct Hole {
    int par{},yards{},handicap{};
    Map field,putting;
};
struct Pines:std::array<Hole,18>{
    std::string code="GP", title="Golden Pines C.C.";
    int par()const{int n=0;for(auto& h:*this)n+=h.par;return n;}
    int yards()const{int n=0;for(auto& h:*this)n+=h.yards;return n;}
};
struct CourseInfo {
    const char *code,*title;
    int cardSize;uint32_t card;
    int mapSize;uint32_t map;
    int greenSize;uint32_t green;
};
inline constexpr CourseInfo catalog[]={
    {"GP","Golden Pines C.C.",240,0x2bada36bu,42881,0x750604abu,31979,0xef566a0fu},
    {"GR","Grand Rapids C.C.",240,0x16c4d11u,43353,0xd33564au,31064,0x25ceb81au},
    {"AC","Angel City C.C.",238,0xa65b9143u,39450,0xadb6e912u,30561,0x34c817deu},
    {"OM","Oso Municipal",236,0x18a1cb45u,39021,0x4fbcdfefu,30561,0x34c817deu},
};

// Interpret
// display bytes as course data, never copy escape codes to the terminal.
inline std::string resource(const std::filesystem::path& file,int size,uint32_t expected){
    std::ifstream in(file,std::ios::binary);
    std::string bytes(size,'\0');
    if(!in.read(bytes.data(),size)||in.peek()!=EOF)
        throw std::runtime_error("Missing or wrong size: "+file.filename().string());
    uint32_t sum=~0u;
    for(unsigned char b:bytes){
        sum^=b;
        for(int i=0;i<8;i++)sum=(sum>>1)^((sum&1)?0xedb88320u:0u);
    }
    if(~sum!=expected)throw std::runtime_error("Changed course file: "+file.filename().string());
    return bytes;
}

inline void decodeMaps(Pines& course,const std::string& bytes,bool green){
    std::istringstream in(bytes);
    std::string row;
    int x=0,y=0,h=0,sx=0,sy=0;
    while(std::getline(in,row)){
        if(!row.empty()&&row.back()=='\r')row.pop_back();
        if(h<18 && row==std::to_string(h+1)){++h;x=y=0;continue;}
        if(!h)throw std::runtime_error("Course header missing");
        auto& m=green?course[h-1].putting:course[h-1].field;
        for(size_t i=0;i<row.size();++i){
            unsigned char c=row[i];
            if(c==27){
                auto end=row.find_first_of("ACDmHsu",i+2);
                if(end==std::string::npos)throw std::runtime_error("Incomplete GLF row");
                if(row[end]=='s'){sx=x;sy=y;}
                else if(row[end]=='u'){x=sx;y=sy;}
                else if(row[end]=='H'){
                    x=y=0;
                    if(end!=i+2){
                        auto split=row.find(';',i+2);
                        y=std::stoi(row.substr(i+2,split-i-2))-1;
                        if(split<end)x=std::stoi(row.substr(split+1,end-split-1))-1;
                    }
                }else if(row[end]!='m'){
                    int n=end==i+2?1:std::stoi(row.substr(i+2,end-i-2));
                    if(row[end]=='A')y-=n;
                    else x+=row[end]=='C'?n:-n;
                }
                i=end;
                continue;
            }
            Point p{x++,y};
            if(!inside(p))continue; // Border and sidebar
            char& tile=m.cells[p.y][p.x];
            switch(c){
            case '.':m.tee=p;tile='.';break;
            case ',':tile=',';break;
            case 191:case 218:case 220:m.hole=p;m.flag=c;tile='g';break;
            case 254:tile='g';break;
            case 219:tile='w';break;
            case 178:tile='s';break;
            case 177:tile=green?'r':'#';break;
            case 176:tile=green?'.':'r';break;
            case 15:case 215:tile='T';break;
            case 250:case 32:tile=green?'g':'.';break;
            default:throw std::runtime_error("Unknown GLF tile");
            }
        }
        x=0;++y;
    }
    if(h!=18)throw std::runtime_error("Expected 18 holes");
    for(auto& hole:course){
        const auto& m=green?hole.putting:hole.field;
        if(!inside(m.hole)||(!green&&!inside(m.tee)))throw std::runtime_error("Missing tee or pin");
        for(const auto& line:m.cells)
            if(std::find(line.begin(),line.end(),0)!=line.end())throw std::runtime_error("Incomplete map");
    }
}

inline void loadPines(Pines& course,const std::filesystem::path& dir,const CourseInfo& c=catalog[0]){
    course.code=c.code;course.title=c.title;
    std::istringstream card(resource(dir/(course.code+"CRS.DAT"),c.cardSize,c.card));
    std::string name;
    for(int i=0;i<3;++i)std::getline(card,name);
    int number=0;
    for(auto& hole:course){
        int id=0;
        if(!(card>>id>>hole.par>>hole.yards>>hole.handicap)||id!=++number)
            throw std::runtime_error("Invalid course card");
    }
    decodeMaps(course,resource(dir/(course.code+".GLF"),c.mapSize,c.map),false);
    decodeMaps(course,resource(dir/(course.code+"G.GLF"),c.greenSize,c.green),true);
}
}
