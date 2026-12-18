// GIF animation timeline and FramePointer state, reconstructed from composition.avs
// (AVS::Composition::AnimationSet_GIF / TimeLine / FramePointer). Portable: no SDL.
//
// A GIF resource owns one TimeLine shared by every FramePointer made from it.
// Entries are keyframes {frame, duration, start} in 60 Hz ticks. Per-keyframe
// parameters (draw offset, collision shapes) come from "<gif>.timeline" or
// "<gif>.ini". A FramePointer only keeps a tick; step() wraps it at the length.
#ifndef TH175_PROBE_ANIMATION_HPP
#define TH175_PROBE_ANIMATION_HPP
#include "probe_number.hpp"
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>
#include <memory>
#include <vector>

namespace probe_animation {
// Shape ids follow the ENTITY_SHAPE_* names in the loader (NONE, POINT, CIRCLE, AABB, BOX).
struct Collision {int shape=0;float left=0,top=0,width=0,height=0,angle=0;};
// One 400-byte native record: set flag, offset.x/y, collision count, 16 collisions.
struct Params {bool set=false;float offset_x=0,offset_y=0;int count=0;std::array<Collision,16> collisions{};};
struct Entry {int frame=-1;int duration=0;int start=0;};
inline Entry entry(int frame,int duration,int start){Entry e;e.frame=frame;e.duration=duration;e.start=start;return e;}

// GIF delay (1/100 s) to 60 Hz ticks, AnimationSet_GIF loader 0f37d3e0:
// floor(cs*0.6), plus one when converting back to milliseconds does not round-trip.
inline int gif_ticks(unsigned centiseconds){
    unsigned ticks=centiseconds*600/1000;
    return (int)(ticks+(centiseconds*10!=ticks*1000/60?1u:0u));
}

struct TimeLine {
    std::vector<Entry> entries;
    // Each keyframe's drawable is a composition Sprite; a Sprite's first draw has no
    // area (prepare 0f380df0 draws the geometry of the previous prepare, zero at first).
    // One flag per keyframe, shared by the resource and its FramePointers, and by every
    // resource of the same path while one is alive (the native resource cache hands
    // out the same AnimationSet; entry_probe.cpp create_resource). Every keyframe is
    // empty at its first draw, however long after the GIF's creation, unless a
    // FramePointer prepared it or the canvas clips that draw (clipping rewrites the
    // quad after prepare, probe_canvas.hpp; notes/28 round 19).
    struct Prepared {std::vector<std::shared_ptr<bool>> flags;};
    std::shared_ptr<Prepared> prepared;
    std::shared_ptr<bool> prepared_flag(int key){
        if(key<0)return nullptr;
        if(!prepared)prepared=std::make_shared<Prepared>();
        auto &flags=prepared->flags;
        if((size_t)key>=flags.size())flags.resize((size_t)key+1);
        if(!flags[(size_t)key])flags[(size_t)key]=std::make_shared<bool>(false);
        return flags[(size_t)key];
    }
    std::vector<Params> params;
    int length=0;
    bool loop=false;

    // vtable +0x24 (0f383180): keyframe index for a tick.
    int frame_at(int tick) const {
        int count=(int)entries.size();if(count==0)return -1;
        if(!loop && length<=tick)return count-1;
        int remaining=length>0?tick%length+1:0;
        int index=0;
        while(entries[index].duration<remaining){remaining-=entries[index].duration;index=(index+1)%count;}
        return index;
    }
    // vtable +0x2c (0f383260): parameters of a keyframe. An unset record is
    // filled from record 0 the first time it is asked for.
    const Params *params_at(int index){
        if(params.empty())return nullptr;
        if(index<0 || index>=(int)params.size())return &params[0];
        if(!params[index].set){params[index]=params[0];params[index].set=true;}
        return &params[index];
    }
    // vtable +0x38 (0f383320), append case only. The GIF loader adds frames in
    // order at start == current end; it never inserts in the middle.
    bool add(int start,int duration){
        int index=frame_at(start);
        if(index>=0 && entries[index].start==start)return false;
        if(entries.empty()){
            if(start!=0)throw std::runtime_error("timeline: first keyframe must start at 0");
            entries.push_back(entry(-1,start+duration,0));
            if(!params.empty())params[0].set=true;else{Params p;p.set=true;params.push_back(p);}
            length=start+duration;return true;
        }
        if(index!=(int)entries.size()-1)throw std::runtime_error("timeline: keyframe insertion is not implemented");
        entries[index].duration=start-entries[index].start;
        entries.push_back(entry(-1,duration,start));params.push_back(Params());
        length=start+duration;return true;
    }
    // vtable +0x1c (0f3830a0): durations are recomputed from the starts.
    void set_length(int total){
        if(total<0)return;
        length=total;
        if(entries.empty())throw std::runtime_error("timeline: empty timeline length is not implemented");
        for(size_t i=0;i+1<entries.size();++i)entries[i].duration=entries[i+1].start-entries[i].start;
        entries.back().duration=total-entries.back().start;
    }
};

// "<gif>.timeline" / "<gif>.ini" loader (TimeLine vtable +0x10, 0f3822e0).
// Lines count only when they end in '\n'; a final line without one is dropped.
inline void load_parameters(TimeLine &timeline,std::string text){
    timeline.params.assign(1,Params());
    size_t section=0;bool key_section=false;size_t position=0;
    auto ensure=[&](size_t index){if(timeline.params.size()<index+1)timeline.params.resize(index+1);};
    while(true){
        size_t end=text.find('\n',position);if(end==std::string::npos)break;
        std::string line=text.substr(position,end-position);position=end+1;
        if(!line.empty() && line.back()=='\r')line.pop_back();
        if(line.empty())continue;
        if(line[0]=='['){
            if(line.compare(1,4,"key]")==0){key_section=true;continue;}
            key_section=false;long n=std::atol(line.c_str()+1);if(n<0)n=0;if(n>0xffff)n=0xffff;
            section=(size_t)n;ensure(section);continue;
        }
        if(line[0]==';')continue;
        size_t equal=line.find('=');if(equal==std::string::npos)continue;
        std::string key=line.substr(0,equal),value=line.substr(equal+1);
        size_t space=key.find(' ');if(space!=std::string::npos)key.resize(space);
        size_t comment=value.find(';');if(comment!=std::string::npos)value.resize(comment);
        size_t first=value.find_first_not_of(' ');value=first==std::string::npos?std::string():value.substr(first);
        if(key_section)throw std::runtime_error("timeline [key] section is not implemented");
        if(section>=timeline.params.size())continue;
        Params &p=timeline.params[section];
        if(!p.set){p.offset_x=timeline.params[0].offset_x;p.offset_y=timeline.params[0].offset_y;p.set=true;}
        if(key=="offset.x"){p.offset_x=(float)probe_number::atof(value.c_str());continue;}
        if(key=="offset.y"){p.offset_y=(float)probe_number::atof(value.c_str());continue;}
        if(key.compare(0,10,"collision.")!=0)continue;
        int index=std::atoi(key.c_str()+10);
        if(p.count<index+1)p.count=index+1;
        size_t dot=key.find('.',10);if(dot==std::string::npos)continue;
        std::string field=key.substr(dot+1);
        if(index<0 || index>=16)continue;
        Collision &c=p.collisions[index];
        if(field=="shape"){
            static const char *names[]={"ENTITY_SHAPE_NONE","ENTITY_SHAPE_POINT","ENTITY_SHAPE_CIRCLE","ENTITY_SHAPE_AABB","ENTITY_SHAPE_BOX"};
            int shape=-1;for(int i=0;i<5;++i)if(value==names[i])shape=i;
            c.shape=shape>=0?shape:std::atoi(value.c_str());
        }
        else if(field=="left")c.left=(float)probe_number::atof(value.c_str());
        else if(field=="top")c.top=(float)probe_number::atof(value.c_str());
        else if(field=="width")c.width=(float)probe_number::atof(value.c_str());
        else if(field=="height")c.height=(float)probe_number::atof(value.c_str());
        else if(field=="angle")c.angle=(float)probe_number::atof(value.c_str());
    }
    // Normalize negative extents; circles take the larger extent for both.
    for(size_t i=0;i<timeline.params.size();++i){
        Params &p=timeline.params[i];if(i!=0 && !p.set)continue;
        for(int k=0;k<p.count && k<16;++k){
            Collision &c=p.collisions[k];if(c.shape==0)continue;
            if(c.width<0){c.left+=c.width;c.width=-c.width;}
            if(c.height<0){c.top+=c.height;c.height=-c.height;}
            if(c.shape==2){if(c.width<=c.height)c.width=c.height;else c.height=c.width;}
        }
    }
}

// Per-frame delays as the native GIF reader sees them: a graphic control
// extension updates the delay, and frames without one keep the previous value.
inline std::vector<unsigned> gif_delays(const std::vector<char> &bytes){
    auto at=[&](size_t i)->unsigned{if(i>=bytes.size())throw std::runtime_error("GIF truncated");return (unsigned char)bytes[i];};
    if(bytes.size()<13 || std::memcmp(bytes.data(),"GIF89a",6)!=0)throw std::runtime_error("animation requires a GIF89a resource");
    size_t p=13;unsigned flags=at(10);if(flags&0x80)p+=3u*(2u<<(flags&7));
    std::vector<unsigned> delays;unsigned delay=0;
    auto skip_blocks=[&](){while(true){unsigned n=at(p++);if(n==0)break;p+=n;}};
    while(true){
        unsigned type=at(p++);
        if(type==0x3b)break;
        if(type==0x21){
            unsigned label=at(p++);
            while(true){unsigned n=at(p++);if(n==0)break;
                if(label==0xf9 && n==4)delay=at(p+1)|(at(p+2)<<8);
                p+=n;}
        }else if(type==0x2c){
            unsigned f=at(p+8);p+=9;if(f&0x80)p+=3u*(2u<<(f&7));
            ++p;skip_blocks();delays.push_back(delay);
        }else throw std::runtime_error("GIF block type is not recognized");
    }
    return delays;
}

// AnimationSet_GIF loader: parameters first, then one keyframe per GIF frame.
// A zero-tick frame shares its start with the next one, whose image replaces it.
inline TimeLine build_gif(const std::vector<unsigned> &delays,const std::string *parameters){
    TimeLine timeline;
    if(parameters)load_parameters(timeline,*parameters);
    int start=0;
    for(size_t frame=0;frame<delays.size();++frame){
        int ticks=gif_ticks(delays[frame]);
        timeline.add(start,ticks);
        int index=timeline.frame_at(start);
        if(index>=0 && timeline.entries[index].start==start)timeline.entries[index].frame=(int)frame;
        start+=ticks;
    }
    if(!timeline.entries.empty())timeline.set_length(start);
    return timeline;
}

// FramePointer (0f37c740): tick +0x1c, shared TimeLine +0x38.
struct Pointer {
    int tick=0;
    void step(const TimeLine &t){tick=t.length==0?0:(tick+1)%t.length;}            // vtable +0x58
    void seek(const TimeLine &t,int to){                                             // vtable +0x5c
        if(t.length==0){tick=0;return;}
        while(to<0)to+=t.length;
        tick=to%t.length;
    }
};
}
#endif
