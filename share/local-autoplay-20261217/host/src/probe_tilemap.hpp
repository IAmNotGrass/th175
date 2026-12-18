// ATD1/ATM1 and tile selection reconstructed from the original TileMap module.
#ifndef TH175_PROBE_TILEMAP_HPP
#define TH175_PROBE_TILEMAP_HPP
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
namespace probe_tilemap {
using Bytes=std::vector<char>;
inline void require(bool yes,const char *message){if(!yes)throw std::runtime_error(message);}
inline uint32_t u32(const Bytes &b,size_t p){require(p<=b.size()&&b.size()-p>=4,"truncated tilemap integer");return (uint8_t)b[p]|(uint8_t)b[p+1]<<8|(uint8_t)b[p+2]<<16|(uint32_t)(uint8_t)b[p+3]<<24;}
inline uint16_t u16(const Bytes &b,size_t p){require(p<=b.size()&&b.size()-p>=2,"truncated tilemap cell");return (uint8_t)b[p]|(uint8_t)b[p+1]<<8;}
inline float f32(const Bytes &b,size_t p){uint32_t bits=u32(b,p);float f;memcpy(&f,&bits,4);require(std::isfinite(f),"nonfinite tile sprite parameter");return f;}
// animated: the Sprite wraps a Frameset (composition 0f37e0e0), which reloads
// every frame from the named GIF; the serialized pattern after the name is unused.
// prepared: the chip's composition Sprite has drawn once (notes/28 round 20). A
// Sprite draws the geometry its previous draw prepared (0f380df0), so the first
// draw of a chip after the map is loaded is empty, unless the canvas clips it.
struct Sprite {std::string path;std::array<float,6> rect={{0,0,0,0,0,0}};bool animated=false;std::shared_ptr<bool> prepared=std::make_shared<bool>(false);};
struct Chip {std::array<int32_t,27> fields={{}};Sprite sprite;};
struct State {
    int cols=0,rows=0,grid=0;bool destroyed=false;
    std::vector<std::vector<uint16_t>> layers;std::map<uint16_t,Chip> chips;
    std::array<int32_t,4> active={{0,0,0,0}}; // inclusive left/top/right/bottom
    void valid()const{require(!destroyed,"released tilemap instance");}
    uint16_t get(size_t layer,int x,int y)const{valid();require(layer<layers.size(),"invalid tilemap layer");return x<0||y<0||x>=cols||y>=rows?65535:layers[layer][(size_t)y*cols+x];}
    void put(size_t layer,int x,int y,uint16_t id){valid();require(layer<layers.size(),"invalid tilemap layer");if(x>=0&&y>=0&&x<cols&&y<rows)layers[layer][(size_t)y*cols+x]=id;}
};
inline Sprite sprite(const Bytes &b,size_t start,size_t length){
    require(length>=52&&start<=b.size()&&length<=b.size()-start,"truncated tile resource");
    static const unsigned char sprite_id[]={0xc1,0x24,0x07,0x7b,0xf6,0xd3,0x69,0x4f,0xa2,0x7a,0xb7,0x7d,0xb0,0x7d,0xd7,0x08};
    static const unsigned char image_id[]={0x24,0x06,0x90,0xef,0x75,0x88,0x26,0x4b,0x8e,0x36,0x85,0x7a,0xe8,0x59,0xc6,0x13};
    static const unsigned char frameset_id[]={0x8b,0x0f,0xbe,0x58,0xc9,0x37,0x5b,0x41,0x94,0x4c,0xda,0x1d,0x58,0x7a,0xaa,0x93};
    require(u32(b,start)==length&&!memcmp(b.data()+start+4,sprite_id,16),"unsupported tile resource type");
    uint32_t child=u32(b,start+20);require(child>=33&&child<=length-52,"invalid nested tile resource length");
    bool image=!memcmp(b.data()+start+24,image_id,16),frameset=!memcmp(b.data()+start+24,frameset_id,16);
    require(image||frameset,"unknown tile resource type");
    require((uint8_t)b[start+44]<2&&b[start+45]==0,"unsupported tile image serialization");
    uint32_t n=u32(b,start+48);require(n>1&&n<=4096&&(image?n==child-32:n<=child-32),"invalid tile image filename length");
    size_t name=start+52;require(b[name+n-1]==0&&!memchr(b.data()+name,0,n-1),"invalid tile image filename");
    Sprite result;result.path.assign(b.data()+name,n-1);result.animated=frameset;size_t parameters=start+20+child;
    require(length==20+child+32&&(uint8_t)b[parameters+4]<2,"unsupported tile sprite serialization");
    for(int i=0;i<6;++i)result.rect[i]=f32(b,parameters+8+i*4);return result;
}
inline State restore(const Bytes &definition,const Bytes &map,bool unused=false){
    require(map.size()>=32&&!memcmp(map.data(),"ATM1",4),"invalid ATM1 header");
    require(u32(map,4)==32&&u32(map,28)==32,"unsupported ATM1 header size/offset");
    State result;result.rows=(int32_t)u32(map,8);result.cols=(int32_t)u32(map,12);result.grid=(int32_t)u32(map,16);uint32_t count=u32(map,20),stride=u32(map,24);
    require(result.rows>0&&result.cols>0&&result.rows<=65535&&result.cols<=65535&&result.grid>0&&result.grid<=65535&&count>0&&count<=256,"invalid ATM1 dimensions");
    uint64_t cells=(uint64_t)result.rows*result.cols;require(cells*count<=16777216&&(uint64_t)result.cols*result.grid<=2147483647&&(uint64_t)result.rows*result.grid<=2147483647&&stride==cells*2&&32+(uint64_t)count*stride==map.size(),"invalid ATM1 layer size");
    result.active={{0,0,result.cols*result.grid,result.rows*result.grid}};std::set<uint16_t> used;
    for(uint32_t layer=0;layer<count;++layer){result.layers.emplace_back((size_t)cells);for(size_t i=0;i<cells;++i){uint16_t id=u16(map,32+(size_t)layer*stride+i*2);result.layers.back()[i]=id;if(id!=65535)used.insert(id);}}
    require(definition.size()>=20&&!memcmp(definition.data(),"ATD1",4),"invalid ATD1 header");
    uint32_t records=u32(definition,8),field_size=u32(definition,12);require(u32(definition,4)==20&&u32(definition,16)==20&&records<=65535&&field_size==108,"unsupported ATD1 layout");
    std::set<uint16_t> seen;size_t p=20;
    for(uint32_t i=0;i<records;++i){require(p<=definition.size()&&definition.size()-p>=114,"truncated ATD1 record");uint16_t id=u16(definition,p);require(id!=65535&&seen.insert(id).second,"invalid/duplicate ATD1 chip id");uint32_t length=u32(definition,p+110);require(length>=20&&length<=definition.size()-p-110,"invalid ATD1 resource length");
        if(unused||used.count(id)){Chip chip;for(int k=0;k<27;++k)chip.fields[k]=(int32_t)u32(definition,p+2+k*4);chip.sprite=sprite(definition,p+110,length);result.chips.emplace(id,std::move(chip));}p+=110+length;
    }
    require(p==definition.size(),"trailing ATD1 data");for(uint16_t id:used)require(result.chips.count(id)!=0,"ATM1 references undefined chip");return result;
}
struct Draw {uint16_t id;float x,y;};
inline float rounded(double x){volatile float r=(float)x;return r;}
// Native Layer.Draw culls before scaling, using clip+translation for its coarse
// bounds, then applies translation-clip to the selected tile positions.
inline std::vector<Draw> draws(const State &s,size_t layer,const std::array<float,4> &clip,const std::array<float,2> &translation,const std::array<float,2> &scale,bool scaled){
    s.valid();require(layer<s.layers.size(),"invalid tilemap layer");
    for(float v:clip)require(std::isfinite(v)&&fabs(v)<1e12,"invalid tile clip");for(float v:translation)require(std::isfinite(v)&&fabs(v)<1e12,"invalid tile translation");for(float v:scale)require(std::isfinite(v),"invalid tile scale");
    float xx=rounded(clip[0]+(double)translation[0]),yy=rounded(clip[1]+(double)translation[1]);
    auto lower=[&](float v){return (int)std::max(0.0,std::min(65536.0,std::floor((double)rounded(v/(double)s.grid))-1));};
    auto upper=[&](float v,float size,int count){return (int)std::max(-1.0,std::min((double)(count-1),std::ceil((double)rounded(rounded(v+(double)size)/(double)s.grid))+1));};
    int left=lower(xx),top=lower(yy),right=upper(xx,clip[2],s.cols),bottom=upper(yy,clip[3],s.rows);std::vector<Draw> out;
    for(int y=top;y<=bottom;++y)for(int x=left;x<=right;++x){float dx=rounded(rounded((float)(x*s.grid)+(double)translation[0])-(double)clip[0]),dy=rounded(rounded((float)(y*s.grid)+(double)translation[1])-(double)clip[1]);
        if(dx<=-s.grid||dy<=-s.grid||dx>=clip[2]||dy>=clip[3])continue;uint16_t id=s.layers[layer][(size_t)y*s.cols+x];if(!s.chips.count(id))continue;
        if(scaled){dx=rounded(rounded(rounded((float)(x*s.grid)*(double)scale[0])+(double)translation[0])-(double)clip[0]);dy=rounded(rounded(rounded((float)(y*s.grid)*(double)scale[1])+(double)translation[1])-(double)clip[1]);}out.push_back({id,dx,dy});
    }return out;
}
}
#endif
