// Portable diagnostic host for locally supplied th175 Squirrel bytecode.
// SDL/OpenGL is the native reference; Emscripten uses WebGL2 and browser frames.
#include <squirrel.h>
#include <sqstdaux.h>
#include <sqstdmath.h>
#include <sqstdstring.h>
// CGS updates existing slots directly in the original, outside the traced API.
#include "probe_cgs.hpp"
#include "probe_trace.hpp"
#include "probe_replay.hpp"
#include <algorithm>
#include <random>
#include <cerrno>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <malloc.h>
#include <map>
#include <set>
#include <memory>
#include <cmath>
#include <regex>
#include <sstream>
#include <string>
#include <vector>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fnmatch.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
#ifdef TH175_SDL
#include "probe_sdl.hpp"
#include "frame_clock.hpp"
#if defined(__EMSCRIPTEN__) && __has_include(<eagler/audio/WebSfx.hpp>)
// eagler-touhou's shared sound effect output (AUDIO-07), on the include path in its tree
// (tools/build_web_probe.py). A build without it keeps every effect in the worklet's mix.
#include <eagler/audio/WebSfx.hpp>
#define TH175_WEB_SFX 1
#endif
#include "probe_text.hpp"
#include "probe_ripple.hpp"
#include "probe_canvas.hpp"
#include "probe_audio.hpp"
#ifdef __EMSCRIPTEN__
#include "probe_web_audio.hpp"
#endif
#endif

#include "probe_save.hpp"
#include "probe_gameobject.hpp"
#include "probe_vspace.hpp"
#include "probe_liquid.hpp"
#include "probe_animation.hpp"
#include "probe_plang.hpp"
#include "probe_regex.hpp"

SQInteger probe_copy_table(HSQUIRRELVM v);

#ifdef __EMSCRIPTEN__
EM_JS(int,asset_size,(uint32_t key),{
    const data=Module['th175Assets']?.get(key>>>0);
    return data ? data.byteLength : -1;
});
EM_JS(void,copy_asset,(uint32_t key,void *dst,uint32_t length),{
    const data=Module['th175Assets'].get(key>>>0);
    HEAPU8.set(length>=data.byteLength?data:data.subarray(0,length),dst>>>0);
});
#endif
// Mounted entries are regular, immutable files. Read them in one block instead of
// repeatedly growing a vector and extracting individual bytes through libc++.
// `limit` keeps only the start of a package entry (other files are read whole).
static bool read_mounted(const std::string &path,std::vector<char> &bytes,size_t limit=SIZE_MAX){
#ifdef __EMSCRIPTEN__
    // Package entries are immutable. Copy the bytes owned by the mount in
    // one step, avoiding a libc open/seek/close for each small resource.
    // Loose files, partial mounts and other hosts keep the stream path.
    if(path.size()==16 && path.compare(0,8,"/assets/")==0){
        // Use the package's 32-bit key. No UTF-8 path decoding or variadic
        // JS argument marshalling for either the size check or the copy.
        uint32_t key=0;
        bool valid=true;
        for(size_t i=8;i<16;++i){
            char c=path[i];
            if(c>='0' && c<='9')key=(key<<4)|(c-'0');
            else if(c>='a' && c<='f')key=(key<<4)|(c-'a'+10);
            else {valid=false;break;}
        }
        int size=valid?asset_size(key):-1;
        if(size>=0 && (size_t)size<=bytes.max_size()){
            const size_t length=std::min((size_t)size,limit);
            bytes.resize(length);
            if(length)copy_asset(key,bytes.data(),(uint32_t)length);
            return true;
        }
    }
#endif
    std::ifstream in(path,std::ios::binary);
    if(!in)return false;
    in.seekg(0,std::ios::end);
    const std::streamoff length=in.tellg();
    if(length<0 || length>std::numeric_limits<std::streamsize>::max() || (uint64_t)length>bytes.max_size())return false;
    if(!in.seekg(0,std::ios::beg))return false;
    bytes.resize((size_t)length);
    return !length || (bool)in.read(bytes.data(),(std::streamsize)length);
}

struct Host {
    ProbeCGS cgs;
    std::map<std::string,std::string> shaders;
    std::map<uint32_t,std::string> files;
    std::vector<std::string> loading;
    unsigned attempts=0, completed=0, limit=2048;
    bool resource_cache=false;
    unsigned canvases=0, resources=0;
    std::string user_data;
    std::array<int,2> resolution{{0,0}};   // --resolution; 0: the default for the run
    ProbeGameObjects objects;
    probe_vspace::Space space;
    // Used by the option parser and resource loading in every build.
    FILE *liquid_diagnostic=nullptr;unsigned liquid_diagnostic_from=0;unsigned delayload_requests=0;
#ifdef TH175_SDL
    std::unique_ptr<ProbeSDL> sdl;
    probe_text::Fonts fonts;
    probe_ripple::Shared ripple_shared;
    probe_canvas::Engine composition;
    probe_audio::Mixer audio;bool frame_pumping=false;
    std::map<int,std::vector<int>> input_assignments;
    // input.avs action = pad << 5 | field (four _vpad tables of 32 fields); 0130db50.
    int input_frames[128]={},input_states[128]={};bool input_hold[32]={};int hold_max=30,hold_group=1;
#ifdef __EMSCRIPTEN__
    // Keep the interned keys, never the pad tables (scripts can replace those).
    HSQOBJECT pad_keys[32]{};
#endif
    int wait_release[4]={0,0,0,0};
    int invalid_period[4]={0,0,0,0};   // input.avs 0130d6e8: frames a pad reads as released
    int16_t hold_count[128]={},hold_timer[128]={};int hold_frames=0;   // input.avs hold state
    bool input_focused=false;
    // input.avs XInput devices 1-4 (012f3720, vtable 0130a358): enabled flag
    // (+0x150, set at start up), first reading taken (+0x151), the last state
    // (+8 wButtons, +0xc/+0x10 triggers, +0x1c.. thumbs) and the first reading
    // after enabling (+0x14.. triggers and thumbs), which the trigger and thumb
    // codes are relative to.
    struct XPad {bool enabled=true,first=false;unsigned buttons=0;int lt=0,rt=0,lx=0,ly=0,rx=0,ry=0,lt0=0,rt0=0,lx0=0,ly0=0,rx0=0,ry0=0;} xpads[4];
    // input.avs DirectInput devices 5.. (constructor 012f21f0, vtable 0130a2b0),
    // one per controller of the replay: created (a failed SetDataFormat or
    // SetCooperativeLevel leaves no device), enabled flag (+0x14c), first
    // reading taken (+0x14d), buttons 0-15 (+8), Z/Rz (+0xc/+0x10), X, Y, Rx, Ry
    // (+0x1c..), POVs (+0x3c..), rest positions and the dead zones of X, Y, Rx,
    // Ry (+0x154.., 500 at first).
    struct DPad {bool created=false,enabled=true,first=false;std::string name;unsigned buttons=0;int z=0,rz=0,x=0,y=0,rx=0,ry=0,pov[4]={0,0,0,0};
        int z0=0,rz0=0,x0=0,y0=0,rx0=0,ry0=0,dead[4]={500,500,500,500};};
    std::vector<DPad> dpads;bool dpads_made=false;
    int active_device=0;   // manager +0x2308: device of the last bound key seen down (012f3270, 012f3300)
    probe_liquid::Engine liquid;
    std::vector<float> vspace_metrics,vspace_viewport;
    unsigned delayload_revision=0,delayload_baseline=0;bool frameset_combine=true;

    HSQOBJECT tile_delegate;bool tile_delegate_ready=false;   // shared delegate of tilemap tables
    std::shared_ptr<ProbeGL::Shader> default_shaders[3];
    std::shared_ptr<ProbeGL::Shader> balloon_shader;
    std::map<std::string,std::shared_ptr<ProbeSDL::Image>> plang_images;   // plang faces and balloons (resource cache on)
    // --record-input PATH: the keys the game read each frame, written as
    // "<frame> <key> <hold>" lines, the format of tools/run_recorder.py --input
    // and of the host's --replay: the key is down for frames [frame, frame+hold).
    // UNFOCUS covers the frames the window was not in front (no key reads down).
    // A line is written when its key goes up; keys still down are closed at exit.
    struct InputLog {
        FILE *file=nullptr;unsigned start[257]={},last=0;bool down[257]={};
        static const std::vector<int> &keys(){   // what the live keyboard path can read (key_query)
            static const std::vector<int> k=[]{std::vector<int> v={8,13,27,32,37,38,39,40};for(int c=65;c<=90;++c)v.push_back(c);v.push_back(0x100);return v;}();
            return k;}
        void line(unsigned from,int key,unsigned hold){
            if(key==0x100)fprintf(file,"%u UNFOCUS %u\n",from,hold);else fprintf(file,"%u 0x%02x %u\n",from,key,hold);fflush(file);}
        template<class Down> void sample(unsigned frame,Down is_down){
            for(int key:keys()){bool d=is_down(key);
                if(d && !down[key]){down[key]=true;start[key]=frame;}
                else if(!d && down[key]){down[key]=false;line(start[key],key,frame-start[key]);}}
            last=frame;}
        ~InputLog(){close();}
        void close(){if(!file)return;for(int key:keys())if(down[key]){down[key]=false;line(start[key],key,last-start[key]+1);}
            fprintf(file,"# end after frame %u\n",last);fclose(file);file=nullptr;}
    } input_log;
    // --autoplay PATH: a Squirrel agent that plays. It runs on its own thread of the
    // game VM, in its own table (it reads the game through the root table, `::`);
    // frame(n) returns the keys held on frame n (VK integers or key names), which
    // replace the keyboard. Tracing is off while it runs (no records, no object ids),
    // so its recorded keys replay into the same trace without it.
    std::string autoplay_path;HSQOBJECT agent_thread,agent_env;HSQUIRRELVM agent_vm=nullptr;bool agent_keys[256]={};
#endif
};

// Metadata mode has no rendering. SDL canvases own a native-style command queue.
struct RenderMetadata {
    // Live render objects, for the TH175_MEMSTAT report.
    static std::set<const RenderMetadata*> &live(){static std::set<const RenderMetadata*> objects;return objects;}
    struct Registration{const RenderMetadata *owner;explicit Registration(const RenderMetadata *o):owner(o){live().insert(o);}
        ~Registration(){live().erase(owner);}Registration(const Registration&)=delete;Registration &operator=(const Registration&)=delete;};
    Registration registration{this};
    std::string kind,path;
    std::vector<char> bytes;
    SQInteger capacity=0;
    SQInteger filter[3]={0,0,0};
    // GIF resources share one TimeLine with every FramePointer made from them.
    std::shared_ptr<probe_animation::TimeLine> timeline;
    probe_animation::Pointer pointer;int gif_width=0,gif_height=0;   // kind "framepointer"
#ifdef TH175_SDL
    std::shared_ptr<ProbeSDL::Image> image,target;
    std::array<float,6> sprite_rect={{0,0,0,0,0,0}};std::shared_ptr<bool> sprite_prepared;   // kind "sprite"
    std::shared_ptr<probe_canvas::Canvas> canvas;
    std::shared_ptr<probe_canvas::TileLayer> tile_layer;
    std::shared_ptr<probe_tilemap::State> tile_state;
    std::shared_ptr<probe_canvas::TileImages> tile_images;unsigned tile_index=0;
    std::unique_ptr<probe_ripple::State> ripple;
    SDL_Texture *texture=nullptr;
    ~RenderMetadata(){if(texture)SDL_DestroyTexture(texture);}
#endif
};
static char render_type_tag;
static Host &host(HSQUIRRELVM v);
static SQInteger release_metadata(SQUserPointer ptr,SQInteger) {
    delete (RenderMetadata*)ptr;return 0;
}
static SQInteger canvas_filter(HSQUIRRELVM v) {
    SQUserPointer ptr=nullptr;
    if(SQ_FAILED(sq_getinstanceup(v,1,&ptr,&render_type_tag)))return SQ_ERROR;
    RenderMetadata &obj=*(RenderMetadata*)ptr;SQInteger argc=sq_gettop(v);
    if(obj.kind!="canvas")return sq_throwerror(v,"filter requires canvas");
    if(argc!=2 && argc!=4)return sq_throwerror(v,"filter expects one or three integer modes");
    SQInteger mode;
    if(SQ_FAILED(sq_getinteger(v,2,&mode)))return sq_throwerror(v,"filter mode must be an integer");
    // This build accepts 1 or 3 arguments but forwards the first to all slots.
    SQInteger values[3]={mode,mode,mode};
    std::copy(values,values+3,obj.filter);
#ifdef TH175_SDL
    host(v).composition.chain.reset();if(obj.canvas)obj.canvas->filter=(int)mode;
#endif
    if(probe_verbose())printf("METADATA canvas.filter=%d,%d,%d\n",values[0],values[1],values[2]);return 0;
}
static SQInteger canvas_clear_method(HSQUIRRELVM v){
    SQUserPointer pointer=nullptr;SQInteger method=-1;
    if(sq_gettop(v)!=2 || SQ_FAILED(sq_getinteger(v,2,&method)))return sq_throwerror(v,"canvas.set_clear_method(integer)");
    if(SQ_FAILED(sq_getinstanceup(v,1,&pointer,&render_type_tag)) || !pointer || ((RenderMetadata*)pointer)->kind!="canvas")return sq_throwerror(v,"clear method requires canvas");
    // Confirmed original vtable +0x78 -> 0f374bb0: xor eax,eax; ret 4.
    // This legacy method has no state or rendering effect in this build.
    printf("CANVAS clear_method=%d native_stub=true\n",method);return 0;
}
#ifdef TH175_SDL
static Host &host(HSQUIRRELVM v);
static std::shared_ptr<probe_canvas::Canvas> canvas_instance(HSQUIRRELVM v,SQInteger index=1){
    SQUserPointer p=nullptr;
    if(SQ_FAILED(sq_getinstanceup(v,index,&p,&render_type_tag)) || !p || !((RenderMetadata*)p)->canvas){sq_throwerror(v,"method requires an SDL canvas");return {};}
    return ((RenderMetadata*)p)->canvas;
}
static std::shared_ptr<ProbeSDL::Image> plot_image(HSQUIRRELVM v,SQInteger index){
    SQUserPointer p=nullptr;
    if(SQ_FAILED(sq_getinstanceup(v,index,&p,&render_type_tag)) || !p){sq_throwerror(v,"canvas.plot currently requires an image/dot/RenderTarget; textbox is not implemented");return {};}
    auto &object=*(RenderMetadata*)p;
    if(object.ripple){sq_throwerror(v,"ripple plot geometry is not implemented; texture sampling is separate");return {};}
    if(object.kind=="framepointer" && object.image && object.timeline)return object.image;
    // A tilemap chip (map.chip[id]) draws its sprite: the chip image, region
    // below. Animated chips show frame 0 (the timeline frame is drawing work, PLAN A2).
    if(object.kind=="tile_chip" && object.tile_images){
        auto found=object.tile_images->find((uint16_t)object.tile_index);
        if(found==object.tile_images->end() || !found->second || !found->second->frame_count()){sq_throwerror(v,"tilemap chip has no image");return {};}
        return found->second;
    }
    if(!object.image || object.image->frame_count()==0){sq_throwerror(v,"canvas.plot requires an image");return {};}
    // A multi-frame image plotted directly (an animated tilemap chip, obj[chip]):
    // the original draws the frame of the chip's animation; which frame that is
    // is drawing work still to do (PLAN A2), so frame 0 is drawn. Nothing of it
    // is visible to scripts.
    return object.image;
}
// Canvas plot/blit of a FramePointer (Canvas 0f3777b0/0f377940) keeps the
// pointer's tick; the draw (0f376ff0) sets that tick, picks the keyframe's GIF
// frame (a Sprite of the whole frame) and centres it at -offset from the
// keyframe parameters. A later center(x,y) becomes (x-offset.x, y-offset.y).
static bool apply_framepointer(HSQUIRRELVM v,SQInteger index,probe_canvas::Canvas::Command &command){
    SQUserPointer pointer=nullptr;
    if(SQ_FAILED(sq_getinstanceup(v,index,&pointer,&render_type_tag)) || !pointer)return false;
    auto &object=*(RenderMetadata*)pointer;if(object.kind!="framepointer" || !object.timeline || !command.image)return false;
    auto &timeline=*object.timeline;int key=timeline.frame_at(object.pointer.tick);
    int frame=key>=0?timeline.entries[key].frame:0;
    if(frame<0 || frame>=(int)command.image->frame_count())throw std::runtime_error("framepointer keyframe has no GIF frame");
    command.frame=(size_t)frame;command.sprite=true;
    command.sprite_rect={{0,0,(float)command.image->width,(float)command.image->height,0,0}};
    // The keyframe was prepared when the pointer moved to it (framepointer_prepare_key).
    command.sprite_prepared.reset();
    if(auto *params=timeline.params_at(key)){
        command.frame_offset={{params->offset_x,params->offset_y}};
        command.transform.centered=true;command.transform.center={{-params->offset_x,-params->offset_y}};
    }
    return true;
}
// Canvas and sprite parameters are read as floats without a range check (composition
// translate etc.): Marisa Normal frame 45,714 translates an object by (NaN, NaN), and the
// original accepts it (the object then draws nowhere). finite_only keeps the check where
// the original's handling of NaN is not known.
static bool canvas_number(HSQUIRRELVM v,SQInteger index,float &value,bool finite_only=false){
    SQFloat number;
    if((sq_gettype(v,index)!=OT_INTEGER && sq_gettype(v,index)!=OT_FLOAT) || SQ_FAILED(sq_getfloat(v,index,&number)) || (finite_only && !std::isfinite(number))){
        sq_throwerror(v,finite_only?"canvas numeric parameter must be finite":"canvas numeric parameter must be a number");return false;
    }
    value=number;return true;
}
static void capture_sprite_region(HSQUIRRELVM v,SQInteger index,probe_canvas::Canvas::Command &command){
    SQUserPointer pointer=nullptr;
    if(SQ_SUCCEEDED(sq_getinstanceup(v,index,&pointer,&render_type_tag)) && pointer){auto &object=*(RenderMetadata*)pointer;
        if(object.kind=="sprite"){command.sprite=true;command.sprite_rect=object.sprite_rect;command.sprite_prepared=object.sprite_prepared;}
        else if(object.kind=="tile_chip" && object.tile_state){command.sprite=true;auto &chip=object.tile_state->chips.at(object.tile_index).sprite;for(size_t i=0;i<6;++i)command.sprite_rect[i]=chip.rect[i];
            // The chip's own Sprite, shared with layer.plot and Layer.Draw: its first draw
            // anywhere has no area (mapparts/step_rect*, toutetu-furthest 84,208).
            if(!chip.animated)command.sprite_prepared=chip.prepared;}
        // A GIF resource (AnimationSet_GIF, vtable 0f3aaa5c) forwards clipping,
        // center, rotate, scale, translate and draw to its keyframe 0 drawable, a
        // Sprite of that whole frame (0f37e430..0f37e750). Sprite geometry differs
        // from Image: its rotation runs the other way (notes/17), so a rotated
        // bullet_splash_mini.gif mirrored as an Image (reimu-2 frame 5,000).
        else if(object.kind=="resource" && object.timeline && command.image){
            int frame=object.timeline->entries.empty()?0:object.timeline->entries[0].frame;
            if(frame<0 || frame>=(int)command.image->frame_count())frame=0;
            command.frame=(size_t)frame;command.sprite=true;
            command.sprite_rect={{0,0,(float)command.image->width,(float)command.image->height,0,0}};
            command.sprite_prepared=object.timeline->prepared_flag(0);
        }
    }
}
static std::shared_ptr<probe_canvas::TextResource> plot_text(HSQUIRRELVM v,SQInteger index);
static void plang_plot(HSQUIRRELVM v,probe_canvas::Canvas &canvas,probe_plang::Instance &in);
static SQInteger canvas_plot(HSQUIRRELVM v){
    SQUserPointer candidate=nullptr;
    // A plang VM is a composition drawable that draws its faces and balloons
    // itself (plang_plot below).
    if(sq_gettop(v)==2&&SQ_SUCCEEDED(sq_getinstanceup(v,2,&candidate,&probe_plang::type_tag()))&&candidate){
        auto self=canvas_instance(v);if(!self)return SQ_ERROR;
        try{plang_plot(v,*self,*(probe_plang::Instance*)candidate);host(v).composition.chain=self;sq_push(v,1);return 1;}catch(const std::exception &e){return sq_throwerror(v,e.what());}
    }
    if(sq_gettop(v)==2&&SQ_SUCCEEDED(sq_getinstanceup(v,2,&candidate,&render_type_tag))&&candidate&&((RenderMetadata*)candidate)->tile_layer){
        auto self=canvas_instance(v);if(!self)return SQ_ERROR;
        try{auto layer=((RenderMetadata*)candidate)->tile_layer;layer->map->valid();self->append(probe_canvas::Canvas::Draw).tiles=layer;host(v).composition.chain=self;sq_push(v,1);return 1;}catch(const std::exception &e){return sq_throwerror(v,e.what());}
    }
    if(sq_gettop(v)<2 || sq_gettop(v)>5)return sq_throwerror(v,"canvas.plot accepts one to four resources");
    auto self=canvas_instance(v);if(!self)return SQ_ERROR;auto text=plot_text(v,2);auto image=text?std::shared_ptr<ProbeSDL::Image>():plot_image(v,2);if(!text && !image)return SQ_ERROR;
    std::vector<std::shared_ptr<ProbeSDL::Image>> extra;
    for(SQInteger i=3;i<=sq_gettop(v);++i){SQUserPointer p=nullptr;
        if(SQ_FAILED(sq_getinstanceup(v,i,&p,&render_type_tag)) || !p || !((RenderMetadata*)p)->image)return sq_throwerror(v,"invalid additional texture resource");
        auto additional=((RenderMetadata*)p)->image;if(additional->frame_count()!=1)return sq_throwerror(v,"additional animated texture is not implemented");extra.push_back(additional);
    }
    try{auto &command=text?self->append(probe_canvas::Canvas::Draw):self->plot(image);command.text=text;command.extra=std::move(extra);
        if(!text){capture_sprite_region(v,2,command);apply_framepointer(v,2,command);}
        host(v).composition.chain=self;sq_push(v,1);return 1;}catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
// plang VM drawing. Plotting runs PLangVM prepare (0f8e4c30: focus easing and a
// copy of every object); the draw (0f8e4f10) is made here into a group of
// image/text draws, in the native order, for the canvas to render.
//  - Faces: translate((def + focus + MoveImage offset) * sign + x, ...), where a
//    flipped object without its "_r" file is mirrored about the target width;
//    blend(1, alpha), colour = brightness.
//  - Balloons (only on visible objects): a static balloon is its image; a dynamic
//    one is a 9-slice frame cut from its image in thirds (t = (int)(width / 3)):
//    first an outline, the eight edge pieces in black at every integer offset
//    within radius sqrt(border), then the nine pieces and the tail (row
//    tail + 3 of the image) in the balloon colour. With a textbox background
//    image the pieces use the balloon pixel shader (_plang_set_pixelshader,
//    balloon.fx: texel * background(screen uv) * colour; constants = target
//    size), the background in texture slot 1. The text box draws last with its
//    own font shader, in the text colour. A balloon's first draw is at -65535.
static uint32_t hash_path(const std::string &path);
static std::string normalize(std::string name);
struct PlangText {std::shared_ptr<probe_canvas::TextResource> text;float width=0,height=0;};
// The per-glyph atlas and cells of a composed text (probe_text::Bitmap::Cell).
template<class T> static void text_cells(ProbeSDL *sdl,const probe_text::Bitmap &b,T &out){
    out.atlas.reset();out.cells.clear();
    if(b.atlas.empty())return;
    out.atlas=std::shared_ptr<ProbeSDL::Image>(sdl->rgba(b.atlas_width,b.atlas_height,b.atlas).release());
    for(auto &c:b.cells)out.cells.push_back({(float)c.x,(float)c.y,(float)c.w,(float)c.h,(float)c.ax,(float)c.ay,c.tint,c.key});
}
static std::shared_ptr<ProbeSDL::Image> plang_image(Host &h,const std::string &name){
    std::string path=normalize(name);if(path.empty())return nullptr;
    auto cached=h.plang_images.find(path);if(cached!=h.plang_images.end())return cached->second;
    auto file=h.files.find(hash_path(path));if(file==h.files.end()){h.plang_images[path]=nullptr;return nullptr;}
    std::vector<char> bytes;
    if(!read_mounted(file->second,bytes))throw std::runtime_error("cannot read plang image");
    std::shared_ptr<ProbeSDL::Image> image(h.sdl->image(bytes,true,file->first).release());
    return h.plang_images[path]=image;
}
static PlangText &plang_text(Host &h,probe_plang::Balloon &b){
    if(b.render)return *(PlangText*)b.render.get();
    probe_text::Options o;o.face=b.face;o.size=b.size;o.weight=b.weight;o.char_spacing=b.char_spacing;o.line_spacing=b.line_spacing;
    // A STATIC balloon's textbox (plang 0f8e6640) is sized to the definition's width and
    // height, or the balloon image's when they are -1, then given the definition's
    // wordwrap (textbox +0x80), alignment (+0x98) and vertical alignment (+0xa0): the
    // text is centred in the box, not laid out at its top-left (notes/28 round 8), and
    // lines wider than the box wrap (notes/07). DYNAMIC balloons set none of these.
    if(b.def.type==0)if(auto image=plang_image(h,b.def.image)){
        o.wrap_width=b.def.width>=0?b.def.width:image->width;o.box_height=b.def.height>=0?b.def.height:image->height;
        o.wordwrap=b.def.wordwrap;o.h_align=b.def.align;o.v_align=b.def.valign;}
    auto text=std::make_shared<probe_canvas::TextResource>();
    auto bitmap=h.fonts.render(b.text,o);
    if(!bitmap.rgba.empty())text->image=std::shared_ptr<ProbeSDL::Image>(h.sdl->rgba(bitmap.texture_width,bitmap.texture_height,bitmap.rgba).release());
    text->origin_x=bitmap.origin_x;text->origin_y=bitmap.origin_y;text->tint=bitmap.tint;
    for(auto &layer:bitmap.layers)text->layers.push_back({std::shared_ptr<ProbeSDL::Image>(h.sdl->rgba(bitmap.texture_width,bitmap.texture_height,layer.rgba).release()),layer.tint});
    text_cells(h.sdl.get(),bitmap,*text);
    probe_text::Fonts *fonts=&h.fonts;ProbeSDL *sdl=h.sdl.get();std::string source=b.text;
    text->render_variant=[fonts,sdl,source,o](float fx,float fy){
        auto v=fonts->render(source,o,fx,fy);probe_canvas::TextResource::Variant out;
        if(!v.rgba.empty())out.image=std::shared_ptr<ProbeSDL::Image>(sdl->rgba(v.texture_width,v.texture_height,v.rgba).release());
        for(auto &layer:v.layers)out.layers.push_back({std::shared_ptr<ProbeSDL::Image>(sdl->rgba(v.texture_width,v.texture_height,layer.rgba).release()),layer.tint});
        text_cells(sdl,v,out);out.origin_x=v.origin_x;out.origin_y=v.origin_y;return out;};
    auto made=std::make_shared<PlangText>();made->text=text;made->width=(float)bitmap.width;made->height=(float)bitmap.height;
    b.render=made;return *made;
}
static void plang_plot(HSQUIRRELVM v,probe_canvas::Canvas &canvas,probe_plang::Instance &in){
    using Command=probe_canvas::Canvas::Command;
    auto &h=host(v);auto objects=probe_plang::prepare(in.ext);
    auto group=std::make_shared<std::vector<Command>>();
    // Composition +0x403c/+0x4040: the target being drawn (the screen without one).
    int screen_w=canvas.target?canvas.target->width:h.composition.screen_width,screen_h=canvas.target?canvas.target->height:h.composition.screen_height;
    const float W=(float)screen_w;
    auto &ext=in.ext;
    std::array<float,3> balloon_color,text_color;for(int i=0;i<3;++i){balloon_color[i]=(float)ext.balloon_color[i]/255.0f;text_color[i]=(float)ext.text_color[i]/255.0f;}
    for(auto &o:objects){
        if(!o.visible)continue;
        if(!o.image_path.empty())if(auto face=plang_image(h,o.image_path)){
            Command c;c.kind=probe_canvas::Canvas::Draw;c.image=face;
            float sign=o.mirrored_file?-1.0f:1.0f;
            float fx=(((float)o.def_x+o.focus_x)+(float)o.image_x)*sign+(float)o.x;
            float fy=(float)(o.def_y+o.image_y+o.y)+o.focus_y;
            if(o.flip==o.mirrored_file)c.transform.translate={{fx,fy}};
            else{c.transform.translate={{W-fx,fy}};c.transform.scale(-1.0f,1.0f);}
            c.blend=1;c.color={{o.brightness,o.brightness,o.brightness,o.alpha}};group->push_back(c);
        }
        for(auto &b:o.balloons){
            auto &d=b.def;auto &text=plang_text(h,b);
            auto background=d.background.empty()?nullptr:plang_image(h,d.background);
            std::shared_ptr<ProbeGL::Shader> shader;
            if(background && h.balloon_shader){shader=h.balloon_shader;shader->values={(float)screen_w,(float)screen_h};}
            float x50=(float)(o.image_x+o.def_x+o.anchor_x+o.x)+o.focus_x,y4c=(float)(o.image_y+o.anchor_y+o.def_y+o.y)+o.focus_y;
            float tx=((float)d.left+x50)-(float)d.anchor_x,ty=((float)d.top+y4c)-(float)d.anchor_y;
            if(b.shown==0)x50=y4c=tx=ty=-65535.0f;
            const float tw=text.width,th=text.height;
            auto piece=[&](const std::shared_ptr<ProbeSDL::Image> &image,float cx,float cy,float cw,float ch,float px,float py,float sx,float sy,const std::array<float,3> &rgb){
                Command c;c.kind=probe_canvas::Canvas::Draw;c.image=image;c.transform.clipped=true;c.transform.clip={{cx,cy,cw,ch}};
                c.transform.translate={{px,py}};if(sx!=1.0f || sy!=1.0f)c.transform.scale(sx,sy);
                c.color={{rgb[0],rgb[1],rgb[2],1.0f}};c.blend=1;c.shader=shader;if(shader)c.extra.push_back(background);group->push_back(c);
            };
            if(auto image=plang_image(h,d.image)){
                if(d.type==0){
                    Command c;c.kind=probe_canvas::Canvas::Draw;c.image=image;c.color={{balloon_color[0],balloon_color[1],balloon_color[2],1.0f}};c.blend=1;
                    if(!o.flip)c.transform.translate={{x50-(float)d.anchor_x,y4c-(float)d.anchor_y}};
                    else{tx=(W-(((float)d.left+x50)-(float)d.anchor_x))-(float)d.width;
                        c.transform.translate={{(W-x50)+(float)d.anchor_x,y4c-(float)d.anchor_y}};c.transform.scale(-1.0f,1.0f);}
                    c.shader=shader;if(shader)c.extra.push_back(background);group->push_back(c);
                }else{
                    tx=(float)(o.def_x+o.anchor_x+o.x)+o.focus_x;ty=(float)(o.anchor_y+o.def_y+o.y)+o.focus_y;
                    if(b.shown==0)tx=ty=-65535.0f;
                    const float iw=(float)image->width,t=(float)(int)(iw/3.0f),t2=t+t;
                    int tail=d.tail_image,align=d.tail_align;
                    if(tail<0){tx=tx-tw*0.5f;ty=ty-(th-t);}
                    else if(align==0){ty=ty-th;tx=t+tx;}
                    else if(align==1){ty=ty-th;tx=tx-tw*0.5f;}
                    else if(align==2){ty=ty-th;tx=tx-(t+tw);}
                    ty=ty-t;
                    if(o.flip){tx=(W-tx)-tw;if(align==0)align=2;else if(align==2)align=0;tail=tail==0?2:tail==2?0:tail;}
                    auto tail_x=[&](float X){return align==0?X+t:align==1?(tw*0.5f+X)-t*1.5f:align==2?(X+tw+t)-t2:X;};
                    const std::array<float,3> black={{0,0,0}};
                    int border=d.border,r=(int)std::sqrt((double)border)+1;
                    for(int dy=-r;dy<=r;++dy)for(int dx=-r;dx<=r;++dx){
                        if((!dx && !dy) || dx*dx+dy*dy>border)continue;
                        float X=(float)(int)((float)d.left+tx)+(float)dx,Y=(float)(int)((float)d.top+ty)+(float)dy;
                        piece(image,0,0,t,t,X-t,Y-t,1,1,black);
                        piece(image,t,0,t,t,X,Y-t,tw/t,1,black);
                        piece(image,t2,0,t,t,X+tw,Y-t,1,1,black);
                        piece(image,0,t,t,t,X-t,Y,1,th/t,black);
                        piece(image,t2,t,t,t,X+tw,Y,1,th/t,black);
                        piece(image,0,t2,t,t,X-t,Y+th,1,1,black);
                        piece(image,t,t2,t,t,X,Y+th,tw/t,1,black);
                        piece(image,t2,t2,t,t,X+tw,Y+th,1,1,black);
                        if(d.tail_image>=0)piece(image,0,(float)(tail+3)*t,iw,t,(float)d.tail_x+tail_x(X),((Y+th)+t)+(float)d.tail_y,1,1,black);
                    }
                    float X=(float)(int)((float)d.left+tx),Y=(float)(int)((float)d.top+ty);
                    piece(image,0,0,t,t,X-t,Y-t,1,1,balloon_color);
                    piece(image,t,0,t,t,X,Y-t,tw/t,1,balloon_color);
                    piece(image,t2,0,t,t,X+tw,Y-t,1,1,balloon_color);
                    piece(image,0,t,t,t,X-t,Y,1,th/t,balloon_color);
                    piece(image,t2,t,t,t,X+tw,Y,1,th/t,balloon_color);
                    piece(image,0,t2,t,t,X-t,Y+th,1,1,balloon_color);
                    piece(image,t,t2,t,t,X,Y+th,tw/t,1,balloon_color);
                    piece(image,t2,t2,t,t,X+tw,Y+th,1,1,balloon_color);
                    piece(image,t,t,t,t,X,Y,tw/t,th/t,balloon_color);
                    if(d.tail_image>=0)piece(image,0,(float)(tail+3)*t,iw,t,(float)d.tail_x+tail_x(X),((Y+th)+t)+(float)d.tail_y,1,1,balloon_color);
                }
            }
            if(text.text->image || !text.text->layers.empty()){
                Command c;c.kind=probe_canvas::Canvas::Draw;c.text=text.text;c.transform.translate={{tx,ty}};
                c.color={{text_color[0],text_color[1],text_color[2],1.0f}};c.blend=1;group->push_back(c);
            }
        }
    }
    canvas.append(probe_canvas::Canvas::Draw).group=group;
}
// Canvas state setters (composition 0f388530 / 0f3886b0 / 0f3887f0 / 0f3888e0):
// set_clippingarea(l, t, r, b) and default_clipping(i, 6 floats) / default_color(i,
// r, g, b) / default_blend(i, mode, alpha) return nothing and end the modifier
// chain. set_clippingarea queues the canvas scissor (probe_canvas.hpp ClipArea);
// the other three have no drawing effect here yet (no script relies on one).
static SQInteger canvas_state(HSQUIRRELVM v,int arguments,const char *usage){
    if(sq_gettop(v)!=arguments+1)return sq_throwerror(v,usage);
    host(v).composition.chain.reset();return 0;
}
// 0f388530 reads each edge with sq_getinteger into a -1 default (a float truncates;
// anything else leaves -1) and calls Canvas +0x60 (0f378200), which queues command
// type 9 and returns E_FAIL, ignored, when the ring is full.
static SQInteger canvas_clippingarea(HSQUIRRELVM v){
    if(sq_gettop(v)!=5)return sq_throwerror(v,"invalid arguments. (USAGE: canvas.set_clippingarea(_left, _top, _right, _bottom);)");
    std::array<int32_t,4> rect={{-1,-1,-1,-1}};
    for(int i=0;i<4;++i){SQInteger value;if(SQ_SUCCEEDED(sq_getinteger(v,2+i,&value)))rect[i]=(int32_t)value;}
    host(v).composition.chain.reset();
    SQUserPointer p=nullptr;   // a non-canvas receiver does nothing (no error), as in native
    if(SQ_FAILED(sq_getinstanceup(v,1,&p,&render_type_tag)) || !p || !((RenderMetadata*)p)->canvas)return 0;
    auto &self=((RenderMetadata*)p)->canvas;
    if((self->write+1)%self->capacity!=self->read)self->append(probe_canvas::Canvas::ClipArea).clip_area=rect;
    return 0;
}
static SQInteger canvas_default_clipping(HSQUIRRELVM v){return canvas_state(v,7,"invalid arguments. (USAGE: canvas.Clipping(_x, _y, _z, _w, _h, _t);)");}
static SQInteger canvas_default_color(HSQUIRRELVM v){return canvas_state(v,4,"invalid arguments. (USAGE: canvas.Color(_r, _g, _b);)");}
static SQInteger canvas_default_blend(HSQUIRRELVM v){return canvas_state(v,3,"invalid arguments. (USAGE: canvas.Blend(_mode, _alpha);)");}
enum CanvasModifier {Color,Blend,Center,Scale,Rotate,Translate,Clipping};
static SQInteger canvas_modify(HSQUIRRELVM v,CanvasModifier method){
    auto self=canvas_instance(v);if(!self)return SQ_ERROR;SQInteger count=sq_gettop(v)-1;
    int needed=method==Color?3:method==Clipping?6:2;
    if(method==Rotate){if(count!=1 && count!=3)return sq_throwerror(v,"canvas.rotate(z) or (x,y,z)");needed=(int)count;}
    else if((method==Center || method==Scale || method==Translate)?(count!=2 && count!=3):(count!=needed))return sq_throwerror(v,"invalid canvas modifier argument count");
    float numbers[6]={};SQInteger mode=1;
    if(method==Blend){if(SQ_FAILED(sq_getinteger(v,2,&mode)))return sq_throwerror(v,"canvas.blend mode must be an integer");if(!canvas_number(v,3,numbers[1]))return SQ_ERROR;}
    else for(int i=0;i<needed;++i)if(!canvas_number(v,i+2,numbers[i]))return SQ_ERROR;
    // Native center/scale/translate ignore their optional third argument.
    auto chain=host(v).composition.chain;auto *command=(chain?chain:self)->last_draw();
    if(command){auto &t=command->transform;
        switch(method){
        case Color:for(int i=0;i<3;++i)command->color[i]=numbers[i];break;
        case Blend:command->blend=(mode>=1 && mode<=5)?(int)mode:0;command->color[3]=numbers[1];break;
        case Center:t.centered=true;t.center={{numbers[0]-command->frame_offset[0],numbers[1]-command->frame_offset[1]}};break;
        case Scale:t.scale(numbers[0],numbers[1]);break;
        case Rotate:t.rotate(numbers[needed-1]);break; // Native Image ignores X and Y rotations.
        case Translate:t.translate={{numbers[0],numbers[1]}};break;
        case Clipping:t.clipped=true;t.clip={{numbers[0],numbers[1],numbers[3],numbers[4]}};break;
        }
    }
    sq_push(v,1);return 1;
}
#define CANVAS_MOD(name,kind) static SQInteger canvas_##name(HSQUIRRELVM v){return canvas_modify(v,kind);}
CANVAS_MOD(color,Color) CANVAS_MOD(blend,Blend) CANVAS_MOD(center,Center) CANVAS_MOD(scale,Scale)
CANVAS_MOD(rotate,Rotate) CANVAS_MOD(translate,Translate) CANVAS_MOD(clipping,Clipping)
#undef CANVAS_MOD
static SQInteger canvas_pixelshader(HSQUIRRELVM v);
static SQInteger canvas_blit(HSQUIRRELVM v){
    if(sq_gettop(v)!=10)return sq_throwerror(v,"canvas.blit(x,y,w,h,resource,sx,sy,mode,alpha)");
    auto self=canvas_instance(v);if(!self)return SQ_ERROR;auto image=plot_image(v,6);if(!image)return SQ_ERROR;
    float values[7];const int indices[7]={2,3,4,5,7,8,10};for(int i=0;i<7;++i)if(!canvas_number(v,indices[i],values[i]))return SQ_ERROR;
    SQInteger mode;if(SQ_FAILED(sq_getinteger(v,9,&mode)))return sq_throwerror(v,"canvas.blit mode must be an integer");
    try{auto &command=self->plot(image);capture_sprite_region(v,6,command);apply_framepointer(v,6,command);auto &t=command.transform;t.clipped=true;t.clip={{values[4],values[5],values[2],values[3]}};t.translate={{values[0],values[1]}};
        command.blend=mode>=1 && mode<=5?(int)mode:0;command.color[3]=values[6];host(v).composition.chain=self;sq_push(v,1);return 1;
    }catch(const std::exception &e){return sq_throwerror(v,e.what());}
}

// canvas.line(x0,y0,x1,y1,r,g,b,a) (0f388390 -> Canvas +0x44): a kind-2 command.
// A full queue fails silently; the modifier target is cleared.
static SQInteger canvas_line(HSQUIRRELVM v){
    if(sq_gettop(v)!=9)return sq_throwerror(v,"invalid arguments. (USAGE: canvas.line(_x0, _y0, _x1, _y1, _r, _g, _b, _a);)");
    auto self=canvas_instance(v);if(!self)return SQ_ERROR;
    std::array<float,8> values{};for(int i=0;i<8;++i){SQFloat f=0;sq_getfloat(v,i+2,&f);values[i]=f;}
    host(v).composition.chain.reset();
    if((self->write+1)%self->capacity!=self->read)self->append(probe_canvas::Canvas::Line).line=values;
    return 0;
}
static SQInteger canvas_origin(HSQUIRRELVM v){
    SQInteger x,y;if(sq_gettop(v)!=3 || SQ_FAILED(sq_getinteger(v,2,&x)) || SQ_FAILED(sq_getinteger(v,3,&y)))return sq_throwerror(v,"canvas.origin(x,y)");
    auto self=canvas_instance(v);if(!self)return SQ_ERROR;host(v).composition.chain.reset();try{
        // Native origin returns E_FAIL when full; its SQ wrapper ignores it.
        // Camera commits can keep targeting an unpublished, invisible layer.
        if((self->write+1)%self->capacity!=self->read)self->origin(x,y);return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
static SQInteger image_get(HSQUIRRELVM v){
    SQUserPointer p=nullptr;const SQChar *key=nullptr;
    if(sq_gettop(v)!=2 || SQ_FAILED(sq_getstring(v,2,&key)))return sq_throwerror(v,"image property requires a string");
    if(SQ_FAILED(sq_getinstanceup(v,1,&p,&render_type_tag)) || !p || !((RenderMetadata*)p)->image)return sq_throwerror(v,"invalid image instance");
    auto &object=*(RenderMetadata*)p;auto &image=*object.image;std::string name=key;
    if(object.kind=="sprite" && (name=="width" || name=="height")){int axis=name=="width"?2:3;sq_pushinteger(v,(SQInteger)(object.sprite_rect[axis]<0?(axis==2?image.width:image.height):object.sprite_rect[axis]));return 1;}
    // A GIF resource reports its first keyframe sprite's texture size (0f37e790 ->
    // Sprite 0f381960), and the frames share one texture stacked vertically:
    // fire_ball.gif (64x32, 4 frames) reads 64x128. Loaded with frameset combining off
    // (toutetu.nut), every frame has its own texture and the height is the frame's.
    // Taller strips than a D3D11 texture allows would need the wrapping layout, which
    // is not traced.
    if(name=="height" && image.combined){
        long long strip=(long long)image.height*(long long)image.frame_count();
        if(strip>16384)return sq_throwerror(v,"GIF resource taller than one texture strip is not implemented");
        sq_pushinteger(v,(SQInteger)strip);return 1;
    }
    if(name=="width")sq_pushinteger(v,image.width);else if(name=="height")sq_pushinteger(v,image.height);else if(name=="tall")sq_pushinteger(v,0);
    else return sq_throwerror(v,("unsupported image property: "+name).c_str());return 1;
}
static SQInteger canvas_clear(HSQUIRRELVM v){
    SQUserPointer p=nullptr;
    if(sq_gettop(v)!=1)return sq_throwerror(v,"canvas.clear()");
    if(SQ_FAILED(sq_getinstanceup(v,1,&p,&render_type_tag)) || !p || !((RenderMetadata*)p)->canvas)return sq_throwerror(v,"clear requires an SDL canvas");
    host(v).composition.chain.reset();
    try{((RenderMetadata*)p)->canvas->clear();return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
static SQInteger canvas_publish(HSQUIRRELVM v){
    SQUserPointer p=nullptr;
    if(sq_gettop(v)!=1)return sq_throwerror(v,"canvas.publish()");
    if(SQ_FAILED(sq_getinstanceup(v,1,&p,&render_type_tag)) || !p || !((RenderMetadata*)p)->canvas)return sq_throwerror(v,"publish requires an SDL canvas");
    host(v).composition.chain.reset();
    try{host(v).composition.publish(((RenderMetadata*)p)->canvas);return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
static SQInteger canvas_target(HSQUIRRELVM v){
    SQUserPointer p=nullptr;
    if(SQ_FAILED(sq_getinstanceup(v,1,&p,&render_type_tag)))return SQ_ERROR;
    RenderMetadata &canvas=*(RenderMetadata*)p;
    SQInteger argc=sq_gettop(v),slot=0;
    if(canvas.kind!="canvas" || (argc!=2 && argc!=3))return sq_throwerror(v,"canvas.setrendertarget([slot,] resource)");
    if(argc==3 && (SQ_FAILED(sq_getinteger(v,2,&slot)) || slot!=0))return sq_throwerror(v,"only canvas target slot 0 is implemented");
    p=nullptr;if(SQ_FAILED(sq_getinstanceup(v,argc,&p,&render_type_tag)))return sq_throwerror(v,"canvas target must be a RenderTarget resource");
    RenderMetadata &target=*(RenderMetadata*)p;
    if(!target.image || target.image->frames.size()!=1 || SDL_GetNumberProperty(SDL_GetTextureProperties(target.image->frames[0]),SDL_PROP_TEXTURE_ACCESS_NUMBER,-1)!=SDL_TEXTUREACCESS_TARGET)return sq_throwerror(v,"canvas target must be a RenderTarget resource");
    // The native setter retains a target for this canvas's future publish; it does not draw.
    host(v).composition.chain.reset();
    canvas.target=target.image;canvas.canvas->target=target.image;if(probe_verbose())printf("CANVAS target assigned slot=0 size=%dx%d\n",canvas.target->width,canvas.target->height);return 0;
}
#endif
#ifdef TH175_SDL
static SQInteger ripple_step(HSQUIRRELVM v);
static SQInteger ripple_get(HSQUIRRELVM v);
#endif
#ifdef TH175_SDL
static SQInteger tile_get(HSQUIRRELVM),tile_set(HSQUIRRELVM),tile_layer_get(HSQUIRRELVM),tile_layer_put(HSQUIRRELVM),tile_layer_clear(HSQUIRRELVM),tile_layer_plot(HSQUIRRELVM),tile_layer_len(HSQUIRRELVM);
static void push_tile_view(HSQUIRRELVM,const std::string&,const std::shared_ptr<probe_tilemap::State>&,const std::shared_ptr<probe_canvas::TileImages>&,unsigned=0);
#endif
// FramePointer natives (composition 0f389a40 _get, 0f389d60 seek, 0f389e10 step).
static RenderMetadata *framepointer_self(HSQUIRRELVM v){
    SQUserPointer p=nullptr;
    if(SQ_FAILED(sq_getinstanceup(v,1,&p,&render_type_tag)) || !p)return nullptr;
    auto *object=(RenderMetadata*)p;return object->kind=="framepointer" && object->timeline?object:nullptr;
}
// A FramePointer that moves to another keyframe prepares that keyframe's drawable
// unless it is ready (constructor 0f37c740: +0x18 becomes the keyframe's drawable,
// whose +0x10 runs when +0x4c says no), so neither its own draws nor the GIF's
// keyframe-0 draws start with the empty first prepare.
static void framepointer_prepare_key(RenderMetadata &object){
    if(auto flag=object.timeline->prepared_flag(object.timeline->frame_at(object.pointer.tick)))*flag=true;
}
static SQInteger framepointer_step(HSQUIRRELVM v){
    auto *self=framepointer_self(v);if(!self)return sq_throwerror(v,"invalid instance");
    self->pointer.step(*self->timeline);framepointer_prepare_key(*self);return 0;
}
static SQInteger framepointer_seek(HSQUIRRELVM v){
    auto *self=framepointer_self(v);if(!self)return sq_throwerror(v,"invalid instance");
    if(sq_gettop(v)!=2)return sq_throwerror(v,"invalid arguments");
    SQInteger to=-1;sq_getinteger(v,2,&to);self->pointer.seek(*self->timeline,(int)to);framepointer_prepare_key(*self);return 0;
}
static SQInteger framepointer_get(HSQUIRRELVM v){
    const SQChar *key=nullptr;sq_getstring(v,2,&key);std::string name=key?key:"";
    auto *self=framepointer_self(v);if(!self)return sq_throwerror(v,"invalid instance");
    auto &timeline=*self->timeline;
    // width/height/tall come from the keyframe's frame Sprite; every GIF frame
    // has the logical screen size.
    if(name=="frame")sq_pushinteger(v,self->pointer.tick);
    else if(name=="total_frame")sq_pushinteger(v,timeline.length);
    else if(name=="width")sq_pushinteger(v,self->gif_width);
    else if(name=="height")sq_pushinteger(v,self->gif_height);
    else if(name=="tall")sq_pushinteger(v,0);
    else if(name=="key_count")sq_pushinteger(v,(SQInteger)timeline.entries.size());
    else if(name=="key_index")sq_pushinteger(v,timeline.frame_at(self->pointer.tick));
    else return sq_throwerror(v,("the index \""+name+"\" is not found").c_str());
    return 1;
}
static void push_metadata(HSQUIRRELVM v,RenderMetadata *object) {
    sq_newclass(v,SQFalse);sq_settypetag(v,-1,&render_type_tag);
    if(object->kind=="framepointer"){
        // create_keyframe/remove_keyframe are not implemented.
        for(auto m:{std::pair<const char*,SQFUNCTION>{"_get",framepointer_get},{"seek",framepointer_seek},{"step",framepointer_step}}){sq_pushstring(v,m.first,-1);sq_newclosure(v,m.second,0);sq_newslot(v,-3,SQFalse);}
        sq_pushstring(v,"keyframe",-1);sq_pushnull(v);sq_newslot(v,-3,SQFalse);
    }
    if(object->kind=="canvas") {
        sq_pushstring(v,"filter",-1);sq_newclosure(v,canvas_filter,0);
        sq_setnativeclosurename(v,-1,"metadata.canvas.filter");sq_newslot(v,-3,SQFalse);
        sq_pushstring(v,"set_clear_method",-1);sq_newclosure(v,canvas_clear_method,0);sq_newslot(v,-3,SQFalse);
#ifdef TH175_SDL
        if(object->canvas){
            struct Method{const char *name;SQFUNCTION function;};
            for(Method m:{Method{"plot",canvas_plot},Method{"origin",canvas_origin},Method{"set_origin",canvas_origin},Method{"blit",canvas_blit},Method{"color",canvas_color},Method{"blend",canvas_blend},Method{"center",canvas_center},Method{"scale",canvas_scale},Method{"rotate",canvas_rotate},Method{"translate",canvas_translate},Method{"clipping",canvas_clipping},Method{"pixelshader",canvas_pixelshader},Method{"line",canvas_line},Method{"set_clippingarea",canvas_clippingarea},Method{"default_clipping",canvas_default_clipping},Method{"default_color",canvas_default_color},Method{"default_blend",canvas_default_blend}}){sq_pushstring(v,m.name,-1);sq_newclosure(v,m.function,0);sq_setnativeclosurename(v,-1,m.name);sq_newslot(v,-3,SQFalse);}
            sq_pushstring(v,"clear",-1);sq_newclosure(v,canvas_clear,0);sq_newslot(v,-3,SQFalse);
            sq_pushstring(v,"publish",-1);sq_newclosure(v,canvas_publish,0);sq_newslot(v,-3,SQFalse);
        }
        for(const char *name:{"setrendertarget","rendertarget"}){sq_pushstring(v,name,-1);sq_newclosure(v,canvas_target,0);sq_newslot(v,-3,SQFalse);}
#endif
    }
#ifdef TH175_SDL
    if(object->tile_state){
        for(auto m:{std::pair<const char*,SQFUNCTION>{"_get",tile_get},{"_set",tile_set}}){sq_pushstring(v,m.first,-1);sq_newclosure(v,m.second,0);sq_newslot(v,-3,SQFalse);}
        if(object->kind=="tile_map")for(auto name:{"layer","chip"}){sq_pushstring(v,name,-1);push_tile_view(v,std::string("tile_")+(name==std::string("layer")?"layers":"chips"),object->tile_state,object->tile_images);sq_newslot(v,-3,SQFalse);}
        if(object->kind=="tile_layers"){sq_pushstring(v,"len",-1);sq_newclosure(v,tile_layer_len,0);sq_newslot(v,-3,SQFalse);}
        if(object->kind=="tile_layer")for(auto m:{std::pair<const char*,SQFUNCTION>{"get",tile_layer_get},{"put",tile_layer_put},{"clear",tile_layer_clear},{"plot",tile_layer_plot}}){sq_pushstring(v,m.first,-1);sq_newclosure(v,m.second,0);sq_newslot(v,-3,SQFalse);}
    }
    if(object->image && object->kind!="ripple" && object->kind!="framepointer" && object->kind!="animation"){
        sq_pushstring(v,"_get",-1);sq_newclosure(v,image_get,0);sq_newslot(v,-3,SQFalse);
    }
    // composition's resource class declares an `animation` member, filled for GIFs.
    if(object->kind=="resource"){sq_pushstring(v,"animation",-1);sq_pushnull(v);sq_newslot(v,-3,SQFalse);}
    if(object->kind=="ripple"){
        sq_pushstring(v,"step",-1);sq_newclosure(v,ripple_step,0);sq_setnativeclosurename(v,-1,"ripple.step");sq_newslot(v,-3,SQFalse);
        sq_pushstring(v,"_get",-1);sq_newclosure(v,ripple_get,0);sq_newslot(v,-3,SQFalse);
    }
#endif
    sq_createinstance(v,-1);sq_remove(v,-2);
    sq_setinstanceup(v,-1,object);sq_setreleasehook(v,-1,release_metadata);
}

static Host &host(HSQUIRRELVM v) { return *(Host*)sq_getsharedforeignptr(v); }
static void output(HSQUIRRELVM,const SQChar *format,...) {
    va_list args; va_start(args,format);vfprintf(stdout,format,args);va_end(args);fflush(stdout);
}
#ifdef TH175_SDL
static SQInteger ripple_get(HSQUIRRELVM v){
    SQUserPointer object=nullptr;
    if(SQ_FAILED(sq_getinstanceup(v,1,&object,&render_type_tag)) || !object || !((RenderMetadata*)object)->ripple)return sq_throwerror(v,"invalid ripple instance");
    const SQChar *key=nullptr;
    if(sq_gettop(v)!=2 || SQ_FAILED(sq_getstring(v,2,&key)))return sq_throwerror(v,"ripple property requires a string");
    // Native +0x34 reports the initially zero logical width/height/tall;
    // physical texture dimensions are 256x256 and are a separate property.
    if(std::string(key)=="width" || std::string(key)=="height" || std::string(key)=="tall"){sq_pushinteger(v,0);return 1;}
    return sq_throwerror(v,(std::string("unknown ripple property: ")+key).c_str());
}
static SQInteger ripple_step(HSQUIRRELVM v){
    SQUserPointer ptr=nullptr;
    if(sq_gettop(v)!=1)return sq_throwerror(v,"ripple.step()");
    if(SQ_FAILED(sq_getinstanceup(v,1,&ptr,&render_type_tag)) || !ptr)return sq_throwerror(v,"invalid ripple instance");
    auto &object=*(RenderMetadata*)ptr;if(!object.ripple || !object.image)return sq_throwerror(v,"invalid ripple instance");
    object.ripple->step(host(v).ripple_shared);auto rgba=object.ripple->rgba();
    if(!SDL_UpdateTexture(object.image->frames[0],nullptr,rgba.data(),256*4))return sq_throwerror(v,SDL_GetError());
    uint32_t tick=object.ripple->ticks;
    if(tick==1 || tick==128)printf("RIPPLE step=%u size=256x256\n",tick);return 0;
}
static SQInteger create_ripple(HSQUIRRELVM v){
    SQInteger width=256,height=256;
    if(sq_gettop(v)!=3 || SQ_FAILED(sq_getinteger(v,2,&width)) || SQ_FAILED(sq_getinteger(v,3,&height)))return sq_throwerror(v,"_dynamictexture_create_ripple(width, height)");
    // Native DynamicTextureAPI ignores both requested sizes and constructs 256x256.
    std::unique_ptr<RenderMetadata> object(new RenderMetadata);object->kind="ripple";
    try{object->ripple.reset(new probe_ripple::State);object->image=host(v).sdl->rgba(256,256,object->ripple->rgba());}
    catch(const std::exception &e){return sq_throwerror(v,e.what());}
    push_metadata(v,object.release());++host(v).resources;
    printf("RIPPLE created requested=%dx%d physical=256x256\n",width,height);return 1;
}
#endif
static uint32_t hash_path(const std::string &path) {
    uint32_t h=0x811c9dc5;
    for(unsigned char c:path)h=(h^c)*0x1000193;
    return h;
}
static std::string normalize(std::string name) {
    std::replace(name.begin(),name.end(),'\\','/');
    if(name.empty() || name[0]=='/' || name.find(':')!=std::string::npos)return "";
    std::vector<std::string> parts;std::istringstream input(name);std::string p;
    while(std::getline(input,p,'/')) {
        if(p.empty() || p==".")continue;
        if(p=="..") {if(parts.empty())return "";parts.pop_back();}
        else parts.push_back(p);
    }
    std::string result;
    for(const auto &part:parts){if(!result.empty())result+='/';result+=part;}
    return result;
}
static std::string resolve(HSQUIRRELVM v,std::string path) {
    std::replace(path.begin(),path.end(),'\\','/');
    if(path.compare(0,2,"./")==0 || path.compare(0,3,"../")==0) {
        SQStackInfos info;std::string caller;
        if(SQ_SUCCEEDED(sq_stackinfos(v,1,&info)) && info.source && std::string(info.source)!="NATIVE")
            caller=info.source;
        else if(!host(v).loading.empty())caller=host(v).loading.back();
        std::replace(caller.begin(),caller.end(),'\\','/');
        size_t slash=caller.rfind('/');
        if(slash!=std::string::npos)path=caller.substr(0,slash+1)+path;
    }
    return normalize(path);
}
struct Reader { const std::vector<char> *data;size_t position; };
static SQInteger read_bytes(SQUserPointer ptr,SQUserPointer out,SQInteger count) {
    Reader &r=*(Reader*)ptr;
    size_t n=std::min((size_t)count,r.data->size()-r.position);
    if(n)std::copy(r.data->data()+r.position,r.data->data()+r.position+n,(char*)out);
    r.position+=n;return (SQInteger)n;
}
// lang_squirrel's sqstdmath sits on the MSVC CRT: rand() is the 15-bit LCG
// (holdrand*214013+2531011, seed 1 per thread) and RAND_MAX is 32767.
static uint32_t msvc_holdrand=1;
static int msvc_rand_next(){msvc_holdrand=msvc_holdrand*214013u+2531011u;return (int)((msvc_holdrand>>16)&0x7fff);}
static SQInteger msvc_srand(HSQUIRRELVM v){SQInteger i;if(SQ_FAILED(sq_getinteger(v,2,&i)))return sq_throwerror(v,"invalid param");msvc_holdrand=(uint32_t)i;return 0;}
static SQInteger msvc_rand(HSQUIRRELVM v){sq_pushinteger(v,msvc_rand_next());return 1;}
static SQRESULT execute(HSQUIRRELVM v,const std::string &path,SQInteger environment) {
    Host &h=host(v);SQInteger top=sq_gettop(v);
    if(path.empty())return sq_throwerror(v,"invalid logical script path");
    if(++h.attempts>h.limit)return sq_throwerror(v,"script load budget exceeded");
    auto found=h.files.find(hash_path(path));
    if(found==h.files.end()) {
        std::string error="resource missing: "+path;
        return sq_throwerror(v,error.c_str());
    }
    std::vector<char> data;
    if(!read_mounted(found->second,data))return sq_throwerror(v,"cannot read mounted resource");
    // lang_squirrel's loader (0x5deb1ca) burns one CRT rand() whenever it loads this script.
    if(path=="data/script/scene/battle_stage.nut")msvc_rand_next();
    bool bytecode=data.size()>=2 && (unsigned char)data[0]==0xfa && (unsigned char)data[1]==0xfa;
    if(probe_verbose()){printf("\nLOAD %s hash=%08x format=%s\n",path.c_str(),hash_path(path),bytecode?"bytecode":"source");fflush(stdout);}
    SQRESULT result;
    if(bytecode) {
        Reader r={&data,0};result=sq_readclosure(v,read_bytes,&r);
        if(SQ_SUCCEEDED(result) && r.position!=data.size())result=sq_throwerror(v,"bytecode has trailing data");
    } else {
        size_t skip=data.size()>=3 && (unsigned char)data[0]==0xef && (unsigned char)data[1]==0xbb && (unsigned char)data[2]==0xbf ?3:0;
        result=sq_compilebuffer(v,data.data()+skip,(SQInteger)(data.size()-skip),path.c_str(),SQTrue);
    }
    if(SQ_FAILED(result)) {sq_settop(v,top);return result;}
    if(environment)sq_push(v,environment);else sq_pushroottable(v);
    h.loading.push_back(path);
    result=sq_call(v,1,SQTrue,SQTrue);
    h.loading.pop_back();
    if(SQ_FAILED(result)){sq_settop(v,top);return result;}
    // sq_call leaves its closure and result. Return the result, removing closure.
    sq_remove(v,top+1);
    ++h.completed;
    if(probe_verbose()){printf("\nDONE %s\n",path.c_str());fflush(stdout);}
    return SQ_OK;
}
// The kernel's startup configuration (game.exe package, hash ac407cde) loads
// the plugins and then runs an inline SqFunction that enables vsync, defines
// an empty ::main, _exec's lib/script/boot.nut and calls ::main if boot
// replaced it. Running that block reproduces the original entry exactly.
static SQRESULT run_startup_config(HSQUIRRELVM v) {
    Host &h=host(v);auto found=h.files.find(0xac407cdeu);
    if(found==h.files.end())return sq_throwerror(v,"startup configuration (ac407cde) is not mounted");
    std::ifstream input(found->second.c_str(),std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
    const std::string marker=",SqFunction,\"";size_t at=text.find(marker);
    if(at==std::string::npos)return sq_throwerror(v,"startup configuration has no SqFunction");
    std::string source;
    for(size_t i=at+marker.size();i<text.size();++i){
        if(text[i]=='"'){if(i+1<text.size() && text[i+1]=='"'){source+='"';++i;continue;}break;}
        source+=text[i];
    }
    printf("\nSTARTUP SqFunction from ac407cde (%u bytes)\n",(unsigned)source.size());fflush(stdout);
    if(SQ_FAILED(sq_compilebuffer(v,source.c_str(),(SQInteger)source.size(),"startup",SQTrue)))return SQ_ERROR;
    sq_pushroottable(v);
    SQRESULT result=sq_call(v,1,SQFalse,SQTrue);
    sq_poptop(v);
    return result;
}
// lang_squirrel's math natives (05db28d0..05db2f60) widen the float argument to
// double, call the double CRT function and round its result to float. A C++
// build of sqstdmath picks the float overloads (sinf, ...) instead, which differ
// in the last bit and drift over many frames; these replace it.
#define TH175_MATH1(name) static SQInteger crt_##name(HSQUIRRELVM v){SQFloat f=0;sq_getfloat(v,2,&f);sq_pushfloat(v,(SQFloat)::name((double)f));return 1;}
#define TH175_MATH2(name) static SQInteger crt_##name(HSQUIRRELVM v){SQFloat a=0,b=0;sq_getfloat(v,2,&a);sq_getfloat(v,3,&b);sq_pushfloat(v,(SQFloat)::name((double)a,(double)b));return 1;}
TH175_MATH1(sqrt) TH175_MATH1(sin) TH175_MATH1(cos) TH175_MATH1(asin) TH175_MATH1(acos) TH175_MATH1(log) TH175_MATH1(log10)
TH175_MATH1(tan) TH175_MATH1(atan) TH175_MATH1(floor) TH175_MATH1(ceil) TH175_MATH1(exp) TH175_MATH1(fabs)
TH175_MATH2(atan2) TH175_MATH2(pow)
#undef TH175_MATH1
#undef TH175_MATH2
static void register_crt_math(HSQUIRRELVM v){
    th175_trace::TransparentScope crt;
    struct F{const char *name;SQFUNCTION f;SQInteger n;const SQChar *check;};
    sq_pushroottable(v);
    for(F f:{F{"sqrt",crt_sqrt,2,".n"},F{"sin",crt_sin,2,".n"},F{"cos",crt_cos,2,".n"},F{"asin",crt_asin,2,".n"},F{"acos",crt_acos,2,".n"},
             F{"log",crt_log,2,".n"},F{"log10",crt_log10,2,".n"},F{"tan",crt_tan,2,".n"},F{"atan",crt_atan,2,".n"},F{"atan2",crt_atan2,3,".nn"},
             F{"pow",crt_pow,3,".nn"},F{"floor",crt_floor,2,".n"},F{"ceil",crt_ceil,2,".n"},F{"exp",crt_exp,2,".n"},F{"fabs",crt_fabs,2,".n"}}){
        sq_pushstring(v,f.name,-1);sq_newclosure(v,f.f,0);sq_setparamscheck(v,f.n,f.check);sq_setnativeclosurename(v,-1,f.name);sq_newslot(v,-3,SQFalse);
    }
    sq_pop(v,1);
}
static void register_msvc_rand(HSQUIRRELVM v){
    th175_trace::TransparentScope crt;
    sq_pushroottable(v);
    sq_pushstring(v,"rand",-1);sq_newclosure(v,msvc_rand,0);sq_setparamscheck(v,1,_SC("."));sq_newslot(v,-3,SQFalse);
    sq_pushstring(v,"srand",-1);sq_newclosure(v,msvc_srand,0);sq_setparamscheck(v,2,_SC(".n"));sq_newslot(v,-3,SQFalse);
    sq_pushstring(v,"RAND_MAX",-1);sq_pushinteger(v,0x7fff);sq_newslot(v,-3,SQFalse);
    sq_pop(v,1);
}
static SQInteger native_exec(HSQUIRRELVM v) {
    const SQChar *name=nullptr;SQInteger argc=sq_gettop(v);
    if(argc<2 || argc>3 || SQ_FAILED(sq_getstring(v,2,&name)))return sq_throwerror(v,"_exec(path [, environment])");
    std::string path=resolve(v,name);
    SQInteger env=argc==3 && sq_gettype(v,3)!=OT_NULL?3:0;
    if(SQ_FAILED(execute(v,path,env)))return SQ_ERROR;
    return 1;
}
static SQInteger enable_cache(HSQUIRRELVM v) {
    SQBool enabled;
    if(sq_gettop(v)!=2 || SQ_FAILED(sq_getbool(v,2,&enabled)))return sq_throwerror(v,"resourcecache expects a bool");
    host(v).resource_cache=enabled!=0;
    printf("CONFIG resource_cache=%s (cache policy only; backend cache not implemented)\n",enabled?"true":"false");
    return 0;
}
static void reg(HSQUIRRELVM v,const char *name,SQFUNCTION function) {
    sq_pushroottable(v);sq_pushstring(v,name,-1);sq_newclosure(v,function,0);
    sq_setnativeclosurename(v,-1,name);sq_newslot(v,-3,SQFalse);sq_pop(v,1);
}
static SQInteger create_canvas(HSQUIRRELVM v) {
    SQInteger argc=sq_gettop(v),capacity=0x6400;
    if(argc>2 || (argc==2 && SQ_FAILED(sq_getinteger(v,2,&capacity))) || capacity<0)
        return sq_throwerror(v,"create_canvas([nonnegative queue_size])");
    RenderMetadata *obj=new RenderMetadata;obj->kind="canvas";obj->capacity=capacity;
#ifdef TH175_SDL
    if(host(v).sdl){
        try{obj->canvas=std::make_shared<probe_canvas::Canvas>((size_t)capacity);obj->canvas->scissor={{0,0,host(v).composition.screen_width,host(v).composition.screen_height}};}
        catch(const std::exception &e){delete obj;return sq_throwerror(v,e.what());}
    }
#endif
    push_metadata(v,obj);++host(v).canvases;
    if(probe_verbose())printf("METADATA canvas capacity=%d\n",capacity);return 1;
}
#ifdef TH175_SDL
static SQInteger create_sprite(HSQUIRRELVM v){
    if(sq_gettop(v)!=8)return sq_throwerror(v,"_composition_create_sprite(resource,left,top,width,height,center_x,center_y)");
    SQUserPointer source=nullptr;if(SQ_FAILED(sq_getinstanceup(v,2,&source,&render_type_tag)) || !source || !((RenderMetadata*)source)->image)return sq_throwerror(v,"sprite requires an image resource");
    std::unique_ptr<RenderMetadata> object(new RenderMetadata);object->kind="sprite";object->image=((RenderMetadata*)source)->image;object->sprite_prepared=std::make_shared<bool>(false);
    for(int i=0;i<6;i++)if(!canvas_number(v,i+3,object->sprite_rect[i]))return SQ_ERROR;
    push_metadata(v,object.release());++host(v).resources;return 1;
}
#endif
static SQInteger create_dot(HSQUIRRELVM v) {
    if(sq_gettop(v)!=1)return sq_throwerror(v,"create_dot()");
    RenderMetadata *obj=new RenderMetadata;obj->kind="dot";
#ifdef TH175_SDL
    if(host(v).sdl) {
        try {obj->image=host(v).sdl->rgba(1,1,std::vector<unsigned char>(4,255));}
        catch(const std::exception &e){delete obj;return sq_throwerror(v,e.what());}
    }
#endif
    push_metadata(v,obj);++host(v).resources;if(probe_verbose())printf("METADATA dot\n");return 1;
}
// The `animation` object composition attaches to GIF resources wraps the same
// AnimationSet_GIF. Its methods (_get/_set/len/create/remove/get_frame/save on
// the native class) are not implemented; it can create FramePointers.
static void push_animation(HSQUIRRELVM v,const RenderMetadata &resource){
    RenderMetadata *object=new RenderMetadata;object->kind="animation";object->timeline=resource.timeline;
    object->gif_width=resource.gif_width;object->gif_height=resource.gif_height;
#ifdef TH175_SDL
    object->image=resource.image;
#endif
    push_metadata(v,object);
}
// Native keyframe object (TimeLine). Its methods are not implemented.
static char keyframe_type_tag;
// regex.avs: _regex_match (0f878820) / _regex_search (0f8788d0) wrap the MSVC
// std::regex (ECMAScript) full match and search; both return a bool.
static SQInteger regex_native(HSQUIRRELVM v,bool search){
    if(sq_gettop(v)!=3)return sq_throwerror(v,"invalid arguments. (USAGE: _regex_match(_st_text, _st_regex);)");
    const SQChar *text="",*pattern="";sq_getstring(v,2,&text);sq_getstring(v,3,&pattern);
    // The game's patterns (literals, '.', classes, '*') are answered by probe_regex::Simple;
    // the same yes/no as std::regex, without its compile and backtracking (tools/test_regex.cpp).
    static std::map<std::string,probe_regex::Simple> simple;
    auto quick=simple.find(pattern);
    if(quick==simple.end()){probe_regex::Simple parsed;if(!parsed.parse(pattern))parsed.atoms.clear();quick=simple.emplace(pattern,std::move(parsed)).first;}
    if(!quick->second.atoms.empty()){sq_pushbool(v,quick->second.run(text,search)?SQTrue:SQFalse);return 1;}
    static std::map<std::string,std::regex> compiled;
    try{
        auto found=compiled.find(pattern);if(found==compiled.end())found=compiled.emplace(pattern,std::regex(pattern)).first;
        sq_pushbool(v,(search?std::regex_search(text,found->second):std::regex_match(text,found->second))?SQTrue:SQFalse);return 1;
    }catch(const std::regex_error &e){return sq_throwerror(v,(std::string("regex: ")+e.what()).c_str());}
}
static SQInteger regex_match(HSQUIRRELVM v){return regex_native(v,false);}
static SQInteger regex_search(HSQUIRRELVM v){return regex_native(v,true);}
// _composition_create_framepointer(frameset[, name]) (0f3865f0). A non-frameset
// instance returns no value; the name is ignored by AnimationSet_GIF.
static SQInteger create_framepointer(HSQUIRRELVM v){
    SQInteger top=sq_gettop(v);
    if(top<2 || top>3)return sq_throwerror(v,"invalid arguments. (USAGE: _composition_create_framepointer(_frameset);)");
    SQUserPointer any=nullptr;sq_getinstanceup(v,2,&any,0);
    if(!any)return sq_throwerror(v,"failed to create framepointer");
    SQUserPointer p=nullptr;
    if(SQ_FAILED(sq_getinstanceup(v,2,&p,&render_type_tag)) || !p || !((RenderMetadata*)p)->timeline)return 0;
    auto &source=*(RenderMetadata*)p;
    RenderMetadata *object=new RenderMetadata;object->kind="framepointer";object->timeline=source.timeline;
    object->gif_width=source.gif_width;object->gif_height=source.gif_height;framepointer_prepare_key(*object);
#ifdef TH175_SDL
    object->image=source.image;
#endif
    push_metadata(v,object);SQInteger pointer=sq_gettop(v);
    sq_pushstring(v,"keyframe",-1);
    sq_newclass(v,SQFalse);sq_settypetag(v,-1,&keyframe_type_tag);sq_createinstance(v,-1);sq_remove(v,-2);
    if(SQ_FAILED(sq_set(v,pointer)))return sq_throwerror(v,"cannot attach framepointer keyframe");
    return 1;
}
static SQInteger create_resource(HSQUIRRELVM v) {
    ++host(v).delayload_requests;
    const SQChar *s;
    if(sq_gettop(v)!=2 || SQ_FAILED(sq_getstring(v,2,&s)))return sq_throwerror(v,"create_resource(path)");
    std::string path=normalize(s);auto found=host(v).files.find(hash_path(path));
    if(path.empty())return sq_throwerror(v,"invalid resource path");
    // Original wrapper 0f385db0 returns no values when the loader has no file.
    // The VM supplies null; menu_frame intentionally requests an absent caption.
    if(found==host(v).files.end()){if(probe_verbose())printf("RESOURCE missing %s native_null=true\n",path.c_str());return 0;}
    RenderMetadata *obj=new RenderMetadata;obj->kind="resource";obj->path=path;
    bool gif=path.size()>4 && strcasecmp(path.c_str()+path.size()-4,".gif")==0;
#if defined(__EMSCRIPTEN__) && defined(TH175_SDL)
    // A texture already there for this file (kept from an earlier load, or made between frames)
    // needs only the size in the PNG header.
    const bool header_only=!gif && host(v).sdl && host(v).sdl->has_texture(found->first);
#else
    const bool header_only=false;
#endif
    if(!read_mounted(found->second,obj->bytes,header_only?33:SIZE_MAX)){delete obj;return sq_throwerror(v,"cannot read resource");}
    const unsigned resource_bytes=(unsigned)obj->bytes.size();
    // AnimationSet_GIF: keyframe parameters from "<gif>.timeline", else "<gif>.ini",
    // then one keyframe per GIF frame.
    if(gif)try{
        std::string parameters;bool found_parameters=false;
        for(const char *suffix:{".timeline",".ini"}){
            auto companion=host(v).files.find(hash_path(path+suffix));if(companion==host(v).files.end())continue;
            std::vector<char> bytes;
            if(!read_mounted(companion->second,bytes))throw std::runtime_error("cannot read GIF timeline parameters");
            parameters.assign(bytes.begin(),bytes.end());found_parameters=true;break;
        }
        const auto delays=probe_animation::gif_delays(obj->bytes);
        obj->timeline=std::make_shared<probe_animation::TimeLine>(probe_animation::build_gif(delays,found_parameters?&parameters:nullptr));
        // The native resource cache returns the live AnimationSet of the same path, so
        // its keyframe drawables (and whether they were prepared) are shared until the
        // last reference goes (notes/21; 0f385db0).
        static std::map<std::string,std::weak_ptr<probe_animation::TimeLine::Prepared>> prepared_by_path;
        auto &cached=prepared_by_path[path];obj->timeline->prepared=cached.lock();
        if(!obj->timeline->prepared){obj->timeline->prepared=std::make_shared<probe_animation::TimeLine::Prepared>();cached=obj->timeline->prepared;}
        obj->gif_width=(unsigned char)obj->bytes[6]|((unsigned char)obj->bytes[7]<<8);obj->gif_height=(unsigned char)obj->bytes[8]|((unsigned char)obj->bytes[9]<<8);
#if defined(__EMSCRIPTEN__) && defined(TH175_SDL)
        if(host(v).sdl && host(v).frameset_combine){
            obj->image=host(v).sdl->stage_strip(obj->bytes,obj->gif_width,obj->gif_height,delays);
            if(obj->image)obj->image->pending_gif_key=found->first;
        }
#endif
    }catch(const std::exception &e){delete obj;return sq_throwerror(v,e.what());}
#ifdef TH175_SDL
    if(host(v).sdl) {
        try {
#ifdef __EMSCRIPTEN__
            if(header_only){
                obj->image=host(v).sdl->ready_image(found->first,obj->bytes);
                if(!obj->image && !read_mounted(found->second,obj->bytes)){delete obj;return sq_throwerror(v,"cannot read resource");}
            }
            if(!obj->image && !gif && (path.rfind("data/event/pic/",0)==0 || path.rfind("data/sprite/",0)==0 || path=="data/resource/fog.png"))
                obj->image=host(v).sdl->stage_png(obj->bytes,found->first);
#endif
            if(!obj->image)obj->image=host(v).sdl->image(obj->bytes,host(v).frameset_combine,found->first);
            if(probe_verbose())printf("SDL decoded image %s size=%dx%d frames=%u\n",path.c_str(),obj->image->width,obj->image->height,(unsigned)obj->image->frame_count());
        }
        catch(const std::exception &e){delete obj;return sq_throwerror(v,e.what());}
    }
#endif
    const char *implementation="METADATA (no decoder or renderer)";
#ifdef TH175_SDL
    if(host(v).sdl)implementation="SDL texture";
#endif
    if(probe_verbose())printf("RESOURCE %s bytes=%u implementation=%s\n",path.c_str(),resource_bytes,implementation);
#if defined(__EMSCRIPTEN__) && defined(TH175_SDL)
    // The SDL image and animation timeline own everything needed for drawing.
    if(obj->image)std::vector<char>().swap(obj->bytes);
#endif
    push_metadata(v,obj);++host(v).resources;
    // Every GIF resource gets an animation object (oracle: 301/301 GIFs, no PNG/def),
    // stored with sq_set on the resource instance before it is returned.
    if(gif){
        SQInteger resource=sq_gettop(v);RenderMetadata *created=nullptr;sq_getinstanceup(v,resource,(SQUserPointer*)&created,&render_type_tag);
        sq_pushstring(v,"animation",-1);push_animation(v,*created);
        if(SQ_FAILED(sq_set(v,resource)))return sq_throwerror(v,"cannot attach resource animation");
    }
    return 1;
}
#ifdef TH175_SDL
#include "probe_tilemap_bindings.hpp"
#endif
struct SaveFD {
    int value;
    explicit SaveFD(int fd):value(fd){}
    ~SaveFD(){if(value>=0)close(value);}
    SaveFD(const SaveFD&)=delete;
};
static std::vector<unsigned char> read_save_file(const std::string &path){
    SaveFD fd(open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK));
    if(fd.value<0)throw std::runtime_error("cannot open save file");
    struct stat info;
    if(fstat(fd.value,&info) || !S_ISREG(info.st_mode) || info.st_size<8 || (uint64_t)info.st_size>probe_save::max_bytes+4)throw std::runtime_error("invalid save file size/type");
    std::vector<unsigned char> bytes((size_t)info.st_size);size_t offset=0;
    while(offset<bytes.size()){
        ssize_t n=read(fd.value,bytes.data()+offset,bytes.size()-offset);
        if(n<0 && errno==EINTR)continue;
        if(n<=0)throw std::runtime_error("short save file read");offset+=n;
    }
    unsigned char extra;ssize_t n;
    do{n=read(fd.value,&extra,1);}while(n<0 && errno==EINTR);
    if(n!=0)throw std::runtime_error("save file changed while reading");return bytes;
}
static void write_save_file(const std::string &directory,const std::string &name,const std::vector<unsigned char> &bytes){
    if(directory.empty())throw std::runtime_error("isolated userdata directory required");
    SaveFD dir(open(directory.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC));
    if(dir.value<0)throw std::runtime_error("cannot open isolated userdata directory");
    struct stat info;
    if(fstatat(dir.value,name.c_str(),&info,AT_SYMLINK_NOFOLLOW)==0){
        if(!S_ISREG(info.st_mode))throw std::runtime_error("save destination is not a regular file");
    }else if(errno!=ENOENT)throw std::runtime_error("cannot inspect save destination");
    static unsigned sequence=0;std::string temporary;int created=-1;
    for(int attempt=0;attempt<64;++attempt){
        temporary=".probe-save-"+std::to_string((long long)getpid())+"-"+std::to_string(++sequence)+".tmp";
        created=openat(dir.value,temporary.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
        if(created>=0 || errno!=EEXIST)break;
    }
    if(created<0)throw std::runtime_error("cannot create isolated save temporary");
    struct Cleanup{int dir;std::string path;bool active;Cleanup(int fd,const std::string &name):dir(fd),path(name),active(true){}~Cleanup(){if(active)unlinkat(dir,path.c_str(),0);}} cleanup{dir.value,temporary};
    SaveFD file(created);size_t offset=0;
    while(offset<bytes.size()){
        ssize_t n=write(file.value,bytes.data()+offset,bytes.size()-offset);
        if(n<0 && errno==EINTR)continue;
        if(n<=0)throw std::runtime_error("save write failed");offset+=n;
    }
    if(fsync(file.value))throw std::runtime_error("save sync failed");
    int result=close(file.value);file.value=-1;if(result)throw std::runtime_error("save close failed");
    if(renameat(dir.value,temporary.c_str(),dir.value,name.c_str()))throw std::runtime_error("save atomic rename failed");
#ifdef __EMSCRIPTEN__
    EM_ASM({Module['th175SaveDirty']=true;});
#endif
    cleanup.active=false;
    if(fsync(dir.value))printf("SAVE directory sync unavailable\n");
}
static SQInteger dump_table(HSQUIRRELVM v){
    const SQChar *name;
    if(sq_gettop(v)!=3 || SQ_FAILED(sq_getstring(v,3,&name)))return sq_throwerror(v,"_dump(table, path)");
    std::string path=normalize(name);
    if(path!="save.dat" && path!="system.dat")return sq_throwerror(v,"save writes require isolated save.dat/system.dat");
    try{
        probe_save::Budget budget;auto value=probe_save::capture(v,2,budget);
        probe_save::Writer writer;auto bytes=writer.encode(value);
        write_save_file(host(v).user_data,path,bytes);
        printf("SAVE dumped %s bytes=%u nodes=%u\n",path.c_str(),(unsigned)bytes.size(),(unsigned)budget.nodes);
        sq_pushbool(v,SQTrue);
    }catch(const std::exception &e){printf("SAVE dump failed %s: %s\n",path.c_str(),e.what());sq_pushbool(v,SQFalse);}
    return 1;
}
static SQInteger restore_table(HSQUIRRELVM v){
    const SQChar *name;
    if(sq_gettop(v)!=2 || SQ_FAILED(sq_getstring(v,2,&name)))return sq_throwerror(v,"_restore(path)");
    std::string path=normalize(name),actual;
    if(path.empty())return sq_throwerror(v,"invalid logical save path");
    if(path=="save.dat" || path=="system.dat"){
        if(!host(v).user_data.empty())actual=host(v).user_data+"/"+path;
    }else{
        auto found=host(v).files.find(hash_path(path));if(found!=host(v).files.end())actual=found->second;
    }
    SQInteger top=sq_gettop(v);
    try{
        if(actual.empty())throw std::runtime_error("save resource not available");
        auto bytes=read_save_file(actual);probe_save::Reader reader;auto value=reader.decode(bytes);
        probe_save::push(v,value);printf("SAVE restored %s bytes=%u\n",path.c_str(),(unsigned)bytes.size());return 1;
    }catch(const std::exception &e){sq_settop(v,top);printf("SAVE restore unavailable %s: %s\n",path.c_str(),e.what());sq_pushnull(v);return 1;}
}

static SQInteger touch_user_file(HSQUIRRELVM v) {
    const SQChar *name=nullptr;
    if(sq_gettop(v)!=2 || SQ_FAILED(sq_getstring(v,2,&name)))return sq_throwerror(v,"_system_touch(path)");
    std::string path=normalize(name);
    if(path!="save.dat" && path!="system.dat")return sq_throwerror(v,"prototype only supports touch for save.dat/system.dat");
    if(host(v).user_data.empty())return sq_throwerror(v,"_system_touch requires an isolated --user-data directory");
    std::string target=host(v).user_data+"/"+path;
    int file=open(target.c_str(),O_CREAT|O_EXCL|O_WRONLY|O_NOFOLLOW,0600);
    if(file<0 && errno==EEXIST) {printf("USERDATA exists %s\n",path.c_str());return 0;}
    if(file<0)return sq_throwerror(v,"cannot create isolated user file");
    close(file);
    printf("USERDATA created empty %s\n",path.c_str());return 0;
}
static SQInteger file_attributes(HSQUIRRELVM v) {
    const SQChar *name=nullptr;
    if(sq_gettop(v)!=2 || SQ_FAILED(sq_getstring(v,2,&name)))return sq_throwerror(v,"get_fileattributesraw(path)");
    std::string path=normalize(name);struct stat st;
    if(path.empty())return sq_throwerror(v,"invalid path");
    bool user=(path=="save.dat" || path=="system.dat");
    bool exists=user?(!host(v).user_data.empty() && stat((host(v).user_data+"/"+path).c_str(),&st)==0):host(v).files.count(hash_path(path))!=0;
    // Windows reports FILE_ATTRIBUTE_ARCHIVE (0x20) for the game's own save files (oracle: system.dat -> 32).
    sq_pushinteger(v,!exists?-1:user?0x20:0x80);return 1;
}
struct LocalFile {FILE *file=nullptr;~LocalFile(){if(file)fclose(file);}};
static char file_tag;
static SQInteger release_file(SQUserPointer p,SQInteger){delete (LocalFile*)p;return 0;}
static LocalFile *local_file(HSQUIRRELVM v) {
    SQUserPointer p=nullptr;
    if(SQ_FAILED(sq_getinstanceup(v,1,&p,&file_tag)))return nullptr;
    LocalFile *file=(LocalFile*)p;
    if(!file || !file->file){sq_throwerror(v,"file is closed");return nullptr;}
    return file;
}
static SQInteger file_constructor(HSQUIRRELVM v) {
    const SQChar *name=nullptr,*mode=nullptr;
    if(sq_gettop(v)!=3 || SQ_FAILED(sq_getstring(v,2,&name)) || SQ_FAILED(sq_getstring(v,3,&mode)))return sq_throwerror(v,"file(path, mode)");
    std::string path=normalize(name),actual;bool user=(path=="save.dat" || path=="system.dat");
    if(path.empty() || (std::string(mode)!="rb" && std::string(mode)!="wb"))return sq_throwerror(v,"unsupported file path/mode");
    if(user && !host(v).user_data.empty())actual=host(v).user_data+"/"+path;
    else if(std::string(mode)=="rb" && host(v).files.count(hash_path(path)))actual=host(v).files[hash_path(path)];
    else return sq_throwerror(v,"file access is outside mounted resources/isolated userdata");
    int fd=open(actual.c_str(),(std::string(mode)=="rb"?O_RDONLY:O_WRONLY|O_CREAT|O_TRUNC)|O_NOFOLLOW,0600);
    if(fd<0)return sq_throwerror(v,"cannot open logical file");
    FILE *f=fdopen(fd,mode);if(!f){close(fd);return sq_throwerror(v,"fdopen failed");}
    LocalFile *file=new LocalFile;file->file=f;sq_setinstanceup(v,1,file);sq_setreleasehook(v,1,release_file);return 0;
}
static SQInteger file_close(HSQUIRRELVM v) {
    LocalFile *file=local_file(v);if(!file)return SQ_ERROR;
    int status=fclose(file->file);file->file=nullptr;
    if(status)return sq_throwerror(v,"file close failed");
    return 0;
}
static SQInteger file_len(HSQUIRRELVM v) {
    LocalFile *file=local_file(v);if(!file)return SQ_ERROR;
    long pos=ftell(file->file);if(pos<0 || fseek(file->file,0,SEEK_END))return sq_throwerror(v,"file seek failed");
    long size=ftell(file->file);if(size<0 || fseek(file->file,pos,SEEK_SET))return sq_throwerror(v,"file seek failed");
    sq_pushinteger(v,(SQInteger)size);return 1;
}
static SQInteger file_number(HSQUIRRELVM v,bool writing) {
    LocalFile *file=local_file(v);if(!file)return SQ_ERROR;
    SQInteger format;SQInteger expected=writing?3:2;
    if(sq_gettop(v)!=expected || SQ_FAILED(sq_getinteger(v,expected,&format)))return sq_throwerror(v,"invalid readn/writen format");
    union {int32_t i;int16_t s;uint16_t w;int8_t c;uint8_t b;float f;double d;} value={};
    size_t size;SQInteger integer=0;SQFloat number=0;
    bool fp=format=='f' || format=='d';
    if(writing && SQ_FAILED(fp?sq_getfloat(v,2,&number):sq_getinteger(v,2,&integer)))return sq_throwerror(v,"invalid numeric value");
    switch(format) {
      case 'i':case 'l':size=4;value.i=integer;break;
      case 's':size=2;value.s=(int16_t)integer;break;
      case 'w':size=2;value.w=(uint16_t)integer;break;
      case 'c':size=1;value.c=(int8_t)integer;break;
      case 'b':size=1;value.b=(uint8_t)integer;break;
      case 'f':size=4;value.f=number;break;
      case 'd':size=8;value.d=number;break;
      default:return sq_throwerror(v,"unsupported numeric format");
    }
    if(writing) {
        if(fwrite(&value,1,size,file->file)!=size)return sq_throwerror(v,"file write failed");
        return 0;
    }
    if(fread(&value,1,size,file->file)!=size)return sq_throwerror(v,"short read");
    switch(format) {
      case 'i':case 'l':sq_pushinteger(v,value.i);break;case 's':sq_pushinteger(v,value.s);break;
      case 'w':sq_pushinteger(v,value.w);break;case 'c':sq_pushinteger(v,value.c);break;case 'b':sq_pushinteger(v,value.b);break;
      case 'f':sq_pushfloat(v,value.f);break;case 'd':sq_pushfloat(v,(SQFloat)value.d);break;
    }
    return 1;
}
static SQInteger file_readn(HSQUIRRELVM v){return file_number(v,false);}
static SQInteger file_writen(HSQUIRRELVM v){return file_number(v,true);}
static void register_file(HSQUIRRELVM v) {
    th175_trace::TransparentScope stdio;   // lang_squirrel's sqstdio file class in the original
    sq_pushroottable(v);sq_pushstring(v,"file",-1);sq_newclass(v,SQFalse);sq_settypetag(v,-1,&file_tag);
    struct Method {const char *name;SQFUNCTION function;};
    for(Method method: {Method{"constructor",file_constructor},Method{"close",file_close},Method{"len",file_len},Method{"readn",file_readn},Method{"writen",file_writen}}) {
        sq_pushstring(v,method.name,-1);sq_newclosure(v,method.function,0);sq_setnativeclosurename(v,-1,method.name);sq_newslot(v,-3,SQFalse);
    }
    sq_newslot(v,-3,SQFalse);sq_pop(v,1);
}
struct FileFinder {
    std::vector<std::string> names;size_t next_index=0,current_index=0;bool closed=false;
    const char *current()const{return closed || names.empty()?nullptr:names[current_index].c_str();}
    bool advance(){
        if(closed || next_index>=names.size())return false;
        // Native .index branch initially copies names[0] without advancing its cursor.
        current_index=next_index++;return true;
    }
};
static char finder_tag;
static SQInteger release_finder(SQUserPointer p,SQInteger){delete (FileFinder*)p;return 0;}
static FileFinder *finder(HSQUIRRELVM v,SQInteger index=1) {
    SQUserPointer p=nullptr;if(SQ_FAILED(sq_getinstanceup(v,index,&p,&finder_tag)))return nullptr;
    return (FileFinder*)p;
}
static SQInteger finder_next(HSQUIRRELVM v) {
    FileFinder *f=finder(v);if(!f)return SQ_ERROR;
    if(!f->current()){sq_pushnull(v);return 1;}
    if(sq_gettype(v,2)==OT_NULL){sq_pushinteger(v,0);return 1;}
    SQInteger index=0;sq_getinteger(v,2,&index);
    if(f->advance())sq_pushinteger(v,(SQInteger)((uint32_t)index+1));else sq_pushnull(v);return 1;
}
static SQInteger finder_get(HSQUIRRELVM v) {
    FileFinder *f=finder(v);if(!f)return SQ_ERROR;
    if(sq_gettop(v)!=2 || !f->current())return sq_throwerror(v,"invalid finder instance");
    // Native _get ignores the requested index; both APIs read one shared name buffer.
    sq_pushstring(v,f->current(),-1);return 1;
}
static SQInteger find_filename(HSQUIRRELVM v){
    if(sq_gettop(v)!=2)return sq_throwerror(v,"_system_get_filename(finder)");
    FileFinder *f=finder(v,2);if(f && f->current())sq_pushstring(v,f->current(),-1);else sq_pushnull(v);return 1;
}
static SQInteger find_advance(HSQUIRRELVM v){
    if(sq_gettop(v)!=2)return sq_throwerror(v,"_system_find_next(finder)");
    FileFinder *f=finder(v,2);sq_pushbool(v,f && f->advance());return 1;
}
static SQInteger find_close(HSQUIRRELVM v){
    if(sq_gettop(v)!=2)return sq_throwerror(v,"_system_find_close(finder)");
    FileFinder *f=finder(v,2);if(f){f->closed=true;f->names.clear();}return 0;
}
static std::string csv_first_field(const std::string &line) {
    std::string field;bool quoted=false;
    for(size_t i=0;i<line.size();++i) {
        char c=line[i];
        if(c=='"') {
            if(quoted && i+1<line.size() && line[i+1]=='"'){field+='"';++i;}else quoted=!quoted;
        } else if(c==',' && !quoted)break;
        else if(c!='\r')field+=c;
    }
    if(quoted)throw std::runtime_error("unterminated quoted .index field");
    return field;
}
static SQInteger find_file(HSQUIRRELVM v) {
    const SQChar *dir,*mask;
    if(sq_gettop(v)!=3 || SQ_FAILED(sq_getstring(v,2,&dir)) || SQ_FAILED(sq_getstring(v,3,&mask)))return sq_throwerror(v,"find_file(directory, pattern)");
    std::string directory=normalize(dir);if(directory.empty())return sq_throwerror(v,"invalid finder directory");
    FileFinder *f=new FileFinder;
    auto found=host(v).files.find(hash_path(directory+"/.index"));
    if(found!=host(v).files.end()) {
        std::ifstream input(found->second.c_str(),std::ios::binary);
        if(!input){delete f;return sq_throwerror(v,"cannot read directory .index");}
        std::string line;
        try {
            while(std::getline(input,line)) {
                if(line.compare(0,3,"\xef\xbb\xbf")==0)line.erase(0,3);
                std::string name=csv_first_field(line);
                if(!name.empty() && name.find_first_of("/\\")==std::string::npos && name!="." && name!=".." && fnmatch(mask,name.c_str(),0)==0)
                    f->names.push_back(name);
            }
        }catch(const std::exception &e){delete f;return sq_throwerror(v,e.what());}
    }
    sq_newclass(v,SQFalse);sq_settypetag(v,-1,&finder_tag);
    sq_pushstring(v,"_nexti",-1);sq_newclosure(v,finder_next,0);sq_newslot(v,-3,SQFalse);
    sq_pushstring(v,"_get",-1);sq_newclosure(v,finder_get,0);sq_newslot(v,-3,SQFalse);
    sq_createinstance(v,-1);sq_remove(v,-2);sq_setinstanceup(v,-1,f);sq_setreleasehook(v,-1,release_finder);
    if(probe_verbose())printf("FIND %s pattern=%s entries=%u source=%s\n",directory.c_str(),mask,(unsigned)f->names.size(),found==host(v).files.end()?"missing-index":".index");return 1;
}
#ifdef TH175_SDL
struct ShaderInstance {std::shared_ptr<ProbeGL::Shader> shader;};
static char shader_tag;
static SQInteger release_shader(SQUserPointer p,SQInteger){delete (ShaderInstance*)p;return 0;}
static ShaderInstance *shader_instance(HSQUIRRELVM v) {
    SQUserPointer p=nullptr;if(SQ_FAILED(sq_getinstanceup(v,1,&p,&shader_tag)))return nullptr;return (ShaderInstance*)p;
}
static SQInteger canvas_pixelshader(HSQUIRRELVM v){
    if(sq_gettop(v)!=2)return sq_throwerror(v,"canvas.pixelshader(shader or null)");
    auto self=canvas_instance(v);if(!self)return SQ_ERROR;std::shared_ptr<ProbeGL::Shader> shader;
    if(sq_gettype(v,2)!=OT_NULL){SQUserPointer p=nullptr;if(SQ_FAILED(sq_getinstanceup(v,2,&p,&shader_tag)) || !p)return sq_throwerror(v,"canvas.pixelshader requires a pixelshader instance");shader=((ShaderInstance*)p)->shader;}
    auto chain=host(v).composition.chain;auto *command=(chain?chain:self)->last_draw();if(command)command->shader=shader;
    sq_push(v,1);return 1;
}
static SQInteger shader_clear(HSQUIRRELVM v) {
    ShaderInstance *p=shader_instance(v);if(!p)return SQ_ERROR;
    if(sq_gettop(v)!=1)return sq_throwerror(v,"pixelshader.clearconst()");p->shader->clear();return 0;
}
// composition 0f38a2f0 writes one 4-byte word per call: a float as its float bits,
// an integer as its integer bits (no conversion), so `int frame` reads the integer.
static SQInteger shader_push(HSQUIRRELVM v) {
    ShaderInstance *p=shader_instance(v);if(!p)return SQ_ERROR;SQFloat value;SQInteger integer;
    if(sq_gettop(v)!=2)return sq_throwerror(v,"invalid arguments. (USAGE: pixelshader.pushconst(_val);)");
    const bool is_integer=sq_gettype(v,2)==OT_INTEGER;
    if(is_integer?SQ_FAILED(sq_getinteger(v,2,&integer)):sq_gettype(v,2)!=OT_FLOAT || SQ_FAILED(sq_getfloat(v,2,&value)))return sq_throwerror(v,"pushconst detect invalid parameter type");
    try{if(is_integer)p->shader->push_bits((uint32_t)integer);else p->shader->push(value);if(!host(v).frame_pumping)printf("SHADER constants=%u\n",(unsigned)p->shader->values.size());return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
#ifdef __EMSCRIPTEN__
EM_JS(int,th175_web_compile_shader,(const char *hash,const char *path,const char *entry,const char *profile),{
    if(!Module.th175CompileShader)return 0;
    try{return Module.th175CompileShader(UTF8ToString(hash),UTF8ToString(path),UTF8ToString(entry),UTF8ToString(profile))?1:0;}
    catch(error){Module.th175ShaderError=String(error);console.error('WEB_SHADER_ERROR',error);return 0;}
});
#endif
static SQInteger create_pixelshader(HSQUIRRELVM v) {
    const SQChar *path,*entry,*profile;
    if(sq_gettop(v)!=4 || SQ_FAILED(sq_getstring(v,2,&path)) || SQ_FAILED(sq_getstring(v,3,&entry)) || SQ_FAILED(sq_getstring(v,4,&profile)))return sq_throwerror(v,"create_pixelshader(path, entry, profile)");
    std::string logical=normalize(path);char hash[9];snprintf(hash,sizeof(hash),"%08x",hash_path(logical));
    const std::string key=std::string(hash)+"\t"+entry+"\t"+profile;
    if(logical.empty())return sq_throwerror(v,"invalid pixel shader path");
    auto found=host(v).shaders.find(key);
#ifdef __EMSCRIPTEN__
    if(found==host(v).shaders.end()){
        if(!host(v).files.count(hash_path(logical)))return sq_throwerror(v,"pixel shader source is not mounted");
        if(!th175_web_compile_shader(hash,logical.c_str(),entry,profile))return sq_throwerror(v,("browser pixel shader conversion failed: "+logical).c_str());
        host(v).shaders[key]=std::string("/shaders/")+hash+".frag";found=host(v).shaders.find(key);
    }
#endif
    if(found==host(v).shaders.end())return sq_throwerror(v,("pixel shader translation is not in the prepared cache: "+logical+" entry="+entry+" profile="+profile).c_str());
    std::ifstream input(found->second.c_str(),std::ios::binary);if(!input)return sq_throwerror(v,"cannot read translated pixel shader");
    std::string source((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
    std::unique_ptr<ShaderInstance> instance(new ShaderInstance);
    try{instance->shader=host(v).sdl->gl().compile(source);instance->shader->name=logical;}catch(const std::exception &e){return sq_throwerror(v,e.what());}
    sq_newclass(v,SQFalse);sq_settypetag(v,-1,&shader_tag);
    struct Method{const char *name;SQFUNCTION function;};
    for(Method m:{Method{"clearconst",shader_clear},Method{"clear_const",shader_clear},Method{"pushconst",shader_push},Method{"push_const",shader_push}}){sq_pushstring(v,m.name,-1);sq_newclosure(v,m.function,0);sq_setnativeclosurename(v,-1,m.name);sq_newslot(v,-3,SQFalse);}
    sq_createinstance(v,-1);sq_remove(v,-2);sq_setinstanceup(v,-1,instance.release());sq_setreleasehook(v,-1,release_shader);
    printf("SHADER linked %s entry=%s profile=%s\n",logical.c_str(),entry,profile);return 1;
}
static SQInteger set_default_shader(HSQUIRRELVM v){
    SQInteger stage=2;
    if(sq_gettop(v)!=3 || SQ_FAILED(sq_getinteger(v,2,&stage)))return sq_throwerror(v,"_composition_set_shader(stage, shader)");
    if(sq_gettype(v,3)==OT_NULL)return 0; // Native null is a no-op, not a detach.
    SQUserPointer p=nullptr;
    if(SQ_FAILED(sq_getinstanceup(v,3,&p,&shader_tag)))return sq_throwerror(v,"default shader requires a pixelshader instance");
    if(stage<0 || stage>2)return 0;
    host(v).default_shaders[stage]=((ShaderInstance*)p)->shader;
    // Native stage 0/1 retain pointers but the Image draw path uses graphics'
    // built-in texture shader when no per-command shader is selected.
    if(stage==2)host(v).composition.font_shader=host(v).default_shaders[stage];
    printf("SHADER default bound stage=%d\n",stage);return 0;
}
// Native font shader setter aliases the same pointer as default stage 2.
static SQInteger set_font_shader(HSQUIRRELVM v){
    if(sq_gettop(v)!=2)return sq_throwerror(v,"_composition_set_font_shader(shader)");
    if(sq_gettype(v,2)==OT_NULL)return 0;
    SQUserPointer p=nullptr;
    if(SQ_FAILED(sq_getinstanceup(v,2,&p,&shader_tag)))return sq_throwerror(v,"font shader requires a pixelshader instance");
    host(v).default_shaders[2]=((ShaderInstance*)p)->shader;host(v).composition.font_shader=host(v).default_shaders[2];
    printf("SHADER default bound stage=2 font_alias=true\n");return 0;
}
static SQInteger set_balloon_shader(HSQUIRRELVM v){
    SQInteger stage=0;
    if(sq_gettop(v)!=3 || SQ_FAILED(sq_getinteger(v,2,&stage)))return sq_throwerror(v,"_plang_set_pixelshader(stage, shader)");
    if(sq_gettype(v,3)==OT_NULL){sq_pushbool(v,SQFalse);return 1;}
    SQUserPointer p=nullptr;
    if(SQ_FAILED(sq_getinstanceup(v,3,&p,&shader_tag)))return sq_throwerror(v,"balloon shader requires a pixelshader instance");
    if(stage!=0){sq_pushbool(v,SQFalse);return 1;}
    host(v).balloon_shader=((ShaderInstance*)p)->shader;
    printf("SHADER balloon bound stage=0\n");sq_pushbool(v,SQTrue);return 1;
}
// Textbox/font bindings use a separate instance tag from image and canvas objects.
struct TextInstance {
    probe_text::Options options;
    probe_text::Bitmap bitmap;
    int width=-1,height=-1;
    std::shared_ptr<probe_canvas::TextResource> render=std::make_shared<probe_canvas::TextResource>();
    // What the current render was made from. HUD scripts set the same text every frame; the
    // same text, options and fonts give the same render, so it is kept rather than
    // rasterized and uploaded again.
    std::string rendered_text;probe_text::Options rendered_options;unsigned rendered_fonts=0;bool rendered=false;
};
static bool same_text_options(const probe_text::Options &a,const probe_text::Options &b){
    if(a.face!=b.face || a.size!=b.size || a.weight!=b.weight || a.codepage!=b.codepage || a.wordwrap!=b.wordwrap || a.wrap_width!=b.wrap_width ||
       a.quality!=b.quality || a.h_align!=b.h_align || a.v_align!=b.v_align || a.char_spacing!=b.char_spacing || a.line_spacing!=b.line_spacing ||
       a.margin!=b.margin || a.box_height!=b.box_height || a.character_offsets.size()!=b.character_offsets.size())return false;
    for(auto i=a.character_offsets.begin(),j=b.character_offsets.begin();i!=a.character_offsets.end();++i,++j)
        if(i->first!=j->first || i->second.x!=j->second.x || i->second.y!=j->second.y)return false;
    return true;
}
static char text_tag;
static SQInteger release_text(SQUserPointer p,SQInteger){delete (TextInstance*)p;return 0;}
static TextInstance *text_instance(HSQUIRRELVM v){
    SQUserPointer p=nullptr;if(SQ_FAILED(sq_getinstanceup(v,1,&p,&text_tag)))return nullptr;return (TextInstance*)p;
}
static std::shared_ptr<probe_canvas::TextResource> plot_text(HSQUIRRELVM v,SQInteger index){
    SQUserPointer p=nullptr;
    // Probe only genuine textbox instances without changing the VM's last error.
    if(sq_gettype(v,index)!=OT_INSTANCE)return {};
    SQUserPointer tag=nullptr;if(SQ_FAILED(sq_gettypetag(v,index,&tag)) || tag!=&text_tag)return {};
    if(SQ_FAILED(sq_getinstanceup(v,index,&p,&text_tag)) || !p)return {};
    return ((TextInstance*)p)->render;
}
static std::string text_key(const std::string &key){
    if(key=="font_face")return "fontface";if(key=="font_size")return "fontsize";if(key=="fontweight")return "font_weight";return key;
}
static int *text_option(probe_text::Options &o,const std::string &key){
    if(key=="fontsize")return &o.size;if(key=="font_weight")return &o.weight;if(key=="codepage")return &o.codepage;
    if(key=="wordwrap")return &o.wordwrap;if(key=="quality")return &o.quality;
    if(key=="h_align")return &o.h_align;if(key=="v_align")return &o.v_align;
    if(key=="char_spacing")return &o.char_spacing;if(key=="line_spacing")return &o.line_spacing;
    if(key=="texutre_margin")return &o.margin;return nullptr;
}
static SQInteger text_get(HSQUIRRELVM v){
    TextInstance *t=text_instance(v);if(!t)return SQ_ERROR;const SQChar *key;
    if(sq_gettop(v)!=2 || SQ_FAILED(sq_getstring(v,2,&key)))return sq_throwerror(v,"textbox property expects a string");
    std::string name=text_key(key);
    if(name=="fontface"){sq_pushstring(v,t->options.face.c_str(),t->options.face.size());return 1;}
    if(name=="width"){sq_pushinteger(v,t->width);return 1;}
    if(name=="height"){sq_pushinteger(v,t->height);return 1;}
    if(name=="wordwrap_width"){sq_pushinteger(v,t->options.wrap_width);return 1;}
    int *value=text_option(t->options,name);
    if(!value || name=="texutre_margin")return sq_throwerror(v,("unsupported textbox property: "+name).c_str());
    sq_pushinteger(v,*value);return 1;
}
static SQInteger text_set(HSQUIRRELVM v){
    TextInstance *t=text_instance(v);if(!t)return SQ_ERROR;const SQChar *key;
    if(sq_gettop(v)!=3 || SQ_FAILED(sq_getstring(v,2,&key)))return sq_throwerror(v,"textbox property expects a string");
    std::string name=text_key(key);
    if(name=="fontface"){
        const SQChar *face;if(SQ_FAILED(sq_getstring(v,3,&face)))return sq_throwerror(v,"textbox fontface expects a string");
        t->options.face.assign(face,sq_getsize(v,3));return 0;
    }
    int *slot=name=="width"?&t->options.wrap_width:text_option(t->options,name);
    if(!slot)return sq_throwerror(v,("unsupported textbox property: "+name).c_str());
    SQFloat f;SQInteger value;
    if((sq_gettype(v,3)!=OT_INTEGER && sq_gettype(v,3)!=OT_FLOAT) || SQ_FAILED(sq_getfloat(v,3,&f)) || !std::isfinite(f) || f>65535 || f< -32768 || SQ_FAILED(sq_getinteger(v,3,&value)))return sq_throwerror(v,"textbox property expects a finite number in prototype range");
    if((name=="fontsize" && (value<1 || value>256)) || (name=="font_weight" && (value<100 || value>900)) ||
       ((name=="h_align" || name=="v_align") && (value<0 || value>2)) ||
       (name=="texutre_margin" && (value<0 || value>128)) || (name=="width" && (value< -1 || value>8192)) ||
       ((name=="char_spacing" || name=="line_spacing") && (value< -256 || value>256)))return sq_throwerror(v,"textbox property outside prototype range");
    // Nondefault codepages/wrapping/quality are retained, then rejected on nonempty settext.
    // Native setters also leave existing glyph runs intact until settext is called again.
    *slot=value;return 0;
}
static SQInteger text_settext(HSQUIRRELVM v){
    TextInstance *t=text_instance(v);if(!t)return SQ_ERROR;const SQChar *text;
    if(sq_gettop(v)!=2 || SQ_FAILED(sq_getstring(v,2,&text)))return sq_throwerror(v,"textbox.settext expects a string");
    try {
        std::string source(text,sq_getsize(v,2));
        if(t->rendered && source==t->rendered_text && host(v).fonts.generation==t->rendered_fonts && same_text_options(t->options,t->rendered_options))return 0;
        auto bitmap=host(v).fonts.render(source,t->options);
        if(sq_getsize(v,2)==0 && t->width==-1)bitmap.width=bitmap.height=-1;
        std::unique_ptr<ProbeSDL::Image> image;
        if(!bitmap.rgba.empty())image=host(v).sdl->rgba(bitmap.texture_width,bitmap.texture_height,bitmap.rgba);
        // Commit only after rasterization and texture upload both succeed.
        std::vector<std::pair<std::shared_ptr<ProbeSDL::Image>,std::array<float,3>>> layers;
        for(auto &layer:bitmap.layers)layers.push_back({std::shared_ptr<ProbeSDL::Image>(host(v).sdl->rgba(bitmap.texture_width,bitmap.texture_height,layer.rgba).release()),layer.tint});
        probe_canvas::TextResource::Variant cells;text_cells(host(v).sdl.get(),bitmap,cells);
        t->render->image=std::shared_ptr<ProbeSDL::Image>(image.release());t->render->origin_x=bitmap.origin_x;t->render->origin_y=bitmap.origin_y;t->render->tint=bitmap.tint;
        t->render->layers=std::move(layers);t->render->atlas=cells.atlas;t->render->cells=std::move(cells.cells);
        // A fractional draw position moves glyphs one by one (probe_canvas TextResource).
        t->render->variants.clear();
        {probe_text::Options options=t->options;
            probe_text::Fonts *fonts=&host(v).fonts;ProbeSDL *sdl=host(v).sdl.get();
            t->render->render_variant=[fonts,sdl,source,options](float fx,float fy){
                auto b=fonts->render(source,options,fx,fy);probe_canvas::TextResource::Variant out;
                if(!b.rgba.empty())out.image=std::shared_ptr<ProbeSDL::Image>(sdl->rgba(b.texture_width,b.texture_height,b.rgba).release());
                for(auto &layer:b.layers)out.layers.push_back({std::shared_ptr<ProbeSDL::Image>(sdl->rgba(b.texture_width,b.texture_height,layer.rgba).release()),layer.tint});
                text_cells(sdl,b,out);out.origin_x=b.origin_x;out.origin_y=b.origin_y;return out;};}
        t->width=bitmap.width;t->height=bitmap.height;t->bitmap=std::move(bitmap);
        if(probe_verbose()){
            size_t coverage=0;for(size_t i=0;i<t->bitmap.rgba.size();i+=4)if(t->bitmap.rgba[i])++coverage;
            printf("TEXTBOX layout=%dx%d texture=%dx%d covered_pixels=%u\n",t->width,t->height,t->bitmap.texture_width,t->bitmap.texture_height,(unsigned)coverage);
        }
        t->rendered_text=std::move(source);t->rendered_options=t->options;t->rendered_fonts=host(v).fonts.generation;t->rendered=true;
        return 0;
    }catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
static SQInteger text_character_offset(HSQUIRRELVM v){
    TextInstance *t=text_instance(v);if(!t)return SQ_ERROR;
    if(sq_gettop(v)!=4)return sq_throwerror(v,"textbox.set_characteroffset(character, x, y)");
    const SQChar *text="";SQFloat x=0,y=0;
    // Native wrapper ignores failed string/float conversions and keeps these defaults.
    sq_getstring(v,2,&text);sq_getfloat(v,3,&x);sq_getfloat(v,4,&y);
    try{t->options.set_character_offset(text,x,y);return 0;}
    catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
static SQInteger create_textbox(HSQUIRRELVM v){
    if(sq_gettop(v)!=1)return sq_throwerror(v,"create_textbox()");
    std::unique_ptr<TextInstance> instance(new TextInstance);
    sq_newclass(v,SQFalse);sq_settypetag(v,-1,&text_tag);
    struct Method{const char *name;SQFUNCTION function;};
    for(Method m:{Method{"_get",text_get},Method{"_set",text_set},Method{"settext",text_settext},Method{"set_text",text_settext},Method{"set_characteroffset",text_character_offset}}){sq_pushstring(v,m.name,-1);sq_newclosure(v,m.function,0);sq_setnativeclosurename(v,-1,m.name);sq_newslot(v,-3,SQFalse);}
    sq_createinstance(v,-1);sq_remove(v,-2);sq_setinstanceup(v,-1,instance.release());sq_setreleasehook(v,-1,release_text);return 1;
}
static SQInteger add_font(HSQUIRRELVM v){
    const SQChar *path,*alias;
    if(sq_gettop(v)!=3 || SQ_FAILED(sq_getstring(v,2,&path)) || SQ_FAILED(sq_getstring(v,3,&alias)))return sq_throwerror(v,"addfont(path, alias)");
    std::string logical=normalize(path);auto found=host(v).files.find(hash_path(logical));
    if(logical.empty() || found==host(v).files.end())return sq_throwerror(v,"font resource not mounted");
    std::vector<char> bytes;if(!read_mounted(found->second,bytes))return sq_throwerror(v,"cannot read font resource");
    try{host(v).fonts.add(alias,bytes);}catch(const std::exception &e){return sq_throwerror(v,e.what());}
    printf("FONT loaded %s alias=%s bytes=%u\n",logical.c_str(),alias,(unsigned)bytes.size());
    // This original font_ft build returns E_FAIL even after successful alias insertion.
    sq_pushinteger(v,(SQInteger)0x80004005u);return 1;
}

struct AudioInstance {std::shared_ptr<probe_audio::Sound> sound;};
static char audio_tag;
static SQInteger release_audio(SQUserPointer p,SQInteger){delete (AudioInstance*)p;return 0;}
static std::shared_ptr<probe_audio::Sound> audio_instance(HSQUIRRELVM v,SQInteger index){
    if(sq_gettype(v,index)==OT_NULL)return {};
    SQUserPointer p=nullptr;if(SQ_FAILED(sq_getinstanceup(v,index,&p,&audio_tag)) || !p){sq_throwerror(v,"invalid audio instance");return {};}
    return ((AudioInstance*)p)->sound;
}
static SQInteger audio_get(HSQUIRRELVM v){
    auto s=audio_instance(v,1);if(!s)return SQ_ERROR;const SQChar *key;
    if(sq_gettop(v)!=2 || SQ_FAILED(sq_getstring(v,2,&key)))return sq_throwerror(v,"audio property expects a string");
    std::string name=key;if(name=="volume")sq_pushfloat(v,s->volume);
    else if(name=="polyphony_type")sq_pushinteger(v,s->polyphony_type);
    else if(name=="polyphony_max")sq_pushinteger(v,s->polyphony_max);
    else if(name=="interval")sq_pushinteger(v,s->interval);
    else return sq_throwerror(v,("unsupported audio property: "+name).c_str());return 1;
}
static SQInteger audio_set(HSQUIRRELVM v){
    auto s=audio_instance(v,1);if(!s)return SQ_ERROR;const SQChar *key;
    if(sq_gettop(v)!=3 || SQ_FAILED(sq_getstring(v,2,&key)))return sq_throwerror(v,"audio property expects a string");
    std::string name=key;SQFloat f=0;SQInteger n=0;
    if(name=="volume"){if(SQ_FAILED(sq_getfloat(v,3,&f)) || !std::isfinite(f) || f<0 || f>16)return sq_throwerror(v,"invalid audio volume");s->volume=f;}
    else{if(SQ_FAILED(sq_getinteger(v,3,&n)) || n<0 || n>65535)return sq_throwerror(v,"invalid audio integer property");
        if(name=="polyphony_type"){if(n>4)return sq_throwerror(v,"unsupported audio polyphony type");s->polyphony_type=n;}
        else if(name=="polyphony_max")s->polyphony_max=n;else if(name=="interval")s->interval=n;
        else return sq_throwerror(v,("unsupported audio property: "+name).c_str());}return 0;
}
static SQInteger audio_is_playing(HSQUIRRELVM v){auto s=audio_instance(v,1);sq_pushbool(v,s && host(v).audio.playing(s));return 1;}
static SQInteger audio_create(HSQUIRRELVM v){
    SQInteger type;const SQChar *path;
    if((sq_gettop(v)!=3 && sq_gettop(v)!=4) || SQ_FAILED(sq_getinteger(v,2,&type)) || SQ_FAILED(sq_getstring(v,3,&path)))return sq_throwerror(v,"_audio_create(type, path)");
    if(type!=1 && type!=4)return sq_throwerror(v,"unsupported audio device type");
    std::string logical=normalize(path);auto found=host(v).files.find(hash_path(logical));if(found==host(v).files.end())return sq_throwerror(v,("audio resource not mounted: "+logical).c_str());
    std::unique_ptr<AudioInstance> instance(new AudioInstance);instance->sound=std::make_shared<probe_audio::Sound>();auto &sound=*instance->sound;sound.path=found->second;sound.type=type;
    try{if(type==1)sound.load();
        auto config=host(v).files.find(hash_path(logical+".ini"));
        if(config!=host(v).files.end()){std::ifstream input(config->second);std::string text((std::istreambuf_iterator<char>(input)),{});sound.configure(text);}
    }catch(const std::exception &e){return sq_throwerror(v,e.what());}
    sq_newclass(v,SQFalse);sq_settypetag(v,-1,&audio_tag);
    struct Method{const char *name;SQFUNCTION function;};for(auto m:{Method{"_get",audio_get},Method{"_set",audio_set},Method{"is_playing",audio_is_playing}}){sq_pushstring(v,m.name,-1);sq_newclosure(v,m.function,0);sq_newslot(v,-3,SQFalse);}
    sq_createinstance(v,-1);sq_remove(v,-2);sq_setinstanceup(v,-1,instance.release());sq_setreleasehook(v,-1,release_audio);
    if(probe_verbose())printf("AUDIO loaded type=%d path=%s samples=%u\n",(int)type,logical.c_str(),(unsigned)sound.frame_count);return 1;
}
static SQInteger audio_play(HSQUIRRELVM v){
    if(sq_gettop(v)!=2 && sq_gettop(v)!=3)return sq_throwerror(v,"_audio_play(sound[, repeats])");
    auto s=audio_instance(v,2);if(!s)return sq_gettype(v,2)==OT_NULL?0:SQ_ERROR;SQInteger repeats=1;
    if(sq_gettop(v)==3 && SQ_FAILED(sq_getinteger(v,3,&repeats)))return sq_throwerror(v,"audio repeats must be integer");
    try{host(v).audio.play(s,repeats);if(probe_verbose())printf("AUDIO play repeats=%d\n",(int)repeats);return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
static SQInteger audio_stop(HSQUIRRELVM v){if(sq_gettop(v)!=2)return sq_throwerror(v,"_audio_stop(sound)");auto s=audio_instance(v,2);if(s)host(v).audio.stop(s);return 0;}
static SQInteger audio_volume(HSQUIRRELVM v){
    SQFloat value;if((sq_gettop(v)!=3 && sq_gettop(v)!=4) || SQ_FAILED(sq_getfloat(v,3,&value)) || !std::isfinite(value) || value<0 || value>16)return sq_throwerror(v,"invalid audio volume");
    auto s=audio_instance(v,2);if(s)s->volume=value;return 0;
}
static SQInteger audio_playing(HSQUIRRELVM v){if(sq_gettop(v)!=2)return sq_throwerror(v,"_audio_is_playing(sound)");auto s=audio_instance(v,2);sq_pushbool(v,s && host(v).audio.playing(s));return 1;}
static SQInteger audio_position(HSQUIRRELVM v){sq_pushfloat(v,host(v).audio.bgm_position);return 1;}
static SQInteger audio_loops(HSQUIRRELVM v){sq_pushinteger(v,host(v).audio.bgm_loops);return 1;}
// composition 0f386ce0/0f386d00: hold/unhold the resource cache (its +0x1c/+0x20)
// so a restart does not drop and reload what the stage uses. No argument check,
// no return value. The host's cache keeps every resource anyway (BGM decodes
// aside, probe_audio), so there is nothing to hold.
static SQInteger hold_resourcecache(HSQUIRRELVM){return 0;}
static SQInteger unhold_resourcecache(HSQUIRRELVM){return 0;}
// audio_xa2 08d97a50: one bool argument (sq getbool), no return value; the usage
// text in its error is the original's (it names _audio_is_playing).
static SQInteger audio_enable_analyze(HSQUIRRELVM v){
    if(sq_gettop(v)!=2)return sq_throwerror(v,"invalid arguments. (USAGE: _audio_is_playing(_audio_data);)");
    SQBool b=SQFalse;sq_getbool(v,2,&b);host(v).audio.analyze=b!=SQFalse;return 0;
}
// audio_xa2 08d97880: one integer (sq getinteger), the band's value as a float,
// 0 for an index of 56 or more (compared unsigned).
static SQInteger audio_freqamount(HSQUIRRELVM v){
    if(sq_gettop(v)!=2)return sq_throwerror(v,"invalid arguments. (USAGE: _audio_set_mastervolume(_volume);)");
    SQInteger i=0;sq_getinteger(v,2,&i);const float value=(float)host(v).audio.freq_amount((unsigned)i);
    // A recorded session logs the value for the original to replay (probe_trace live_spectrum).
    if(th175_trace::state().live_spectrum && host(v).input_log.file){uint32_t bits;std::memcpy(&bits,&value,4);fprintf(host(v).input_log.file,"S _audio_get_freqamount f %08x\n",bits);}
    sq_pushfloat(v,(SQFloat)value);return 1;
}
// liquid.avs natives (wrappers 0f4245b0..0f425100); the engine is probe_liquid.hpp.
// Floats are read with sq_getfloat and integers with sq_getinteger, as in the
// original; an argument of another type leaves the value 0.
static float liquid_float(HSQUIRRELVM v,SQInteger i){SQFloat f=0;sq_getfloat(v,i,&f);return f;}
static SQInteger liquid_int(HSQUIRRELVM v,SQInteger i){SQInteger n=0;sq_getinteger(v,i,&n);return n;}
// _liquid_plot(canvas, image) (0f4245b0 -> 0f422520): for each live dynamic
// particle in the engine list (newest first) the canvas plots the image, then
// translate(-w/2 + drawn x - margin, -h/2 + drawn y - margin) and blend(2, 1.0)
// (canvas interface +0x10, +0x30, +0x20). The script draws liquid_particle.png
// into a 640x360 render target and shades that (notes/27). Arguments that are
// not a canvas and a drawable leave nothing drawn, as the original's E_FAIL.
static SQInteger liquid_plot(HSQUIRRELVM v){
    if(sq_gettop(v)!=3)return sq_throwerror(v,"invalid arguments.");
    SQUserPointer a=nullptr,b=nullptr;
    if(SQ_FAILED(sq_getinstanceup(v,2,&a,&render_type_tag))||!a||!((RenderMetadata*)a)->canvas)return 0;
    if(SQ_FAILED(sq_getinstanceup(v,3,&b,&render_type_tag))||!b)return 0;
    auto canvas=((RenderMetadata*)a)->canvas;auto image=plot_image(v,3);
    if(!image){sq_reseterror(v);return 0;}
    auto &engine=host(v).liquid;
    float half_w=(float)((double)(float)image->width*-0.5),half_h=(float)((double)(float)image->height*-0.5),margin=(float)engine.margin;
    try{
        for(const probe_liquid::Particle *p=engine.dynamic_head;p;p=p->next){
            if(p->dead)continue;
            auto &command=canvas->plot(image);
            command.transform.translate={{(half_w+p->rx)-margin,(half_h+p->ry)-margin}};
            command.blend=2;command.color[3]=1.0f;
            host(v).composition.chain=canvas;
        }
    }catch(const std::exception &e){return sq_throwerror(v,e.what());}
    return 0;
}
static SQInteger liquid_generate_dynamic(HSQUIRRELVM v){
    SQInteger n=sq_gettop(v);if(n!=3 && n!=5)return sq_throwerror(v,"invalid arguments.");
    float x=liquid_float(v,2),y=liquid_float(v,3),vx=0,vy=0;if(n==5){vx=liquid_float(v,4);vy=liquid_float(v,5);}
    host(v).liquid.queue_dynamic(x,y,vx,vy);return 0;
}
static SQInteger liquid_generate_static(HSQUIRRELVM v){
    if(sq_gettop(v)!=3)return sq_throwerror(v,"invalid arguments.");
    host(v).liquid.generate_static(liquid_float(v,2),liquid_float(v,3));return 0;
}
static SQInteger liquid_rect_query(HSQUIRRELVM v,int kind){
    SQInteger n=sq_gettop(v);if(n!=5 && n!=6)return sq_throwerror(v,"invalid arguments.");
    float x=liquid_float(v,2),y=liquid_float(v,3),w=liquid_float(v,4),hgt=liquid_float(v,5);SQInteger mode=n==6?liquid_int(v,6):0;
    auto &l=host(v).liquid;
    if(kind==0){sq_pushbool(v,l.hittest(x,y,w,hgt,(int32_t)mode));return 1;}
    sq_pushinteger(v,kind==1?l.count(x,y,w,hgt,(int32_t)mode,false):l.queue_kill(x,y,w,hgt,(int32_t)mode));return 1;
}
static SQInteger liquid_hittest(HSQUIRRELVM v){return liquid_rect_query(v,0);}
static SQInteger liquid_hitcount(HSQUIRRELVM v){return liquid_rect_query(v,1);}
static SQInteger liquid_kill(HSQUIRRELVM v){return liquid_rect_query(v,2);}
static SQInteger liquid_external_velocity(HSQUIRRELVM v){
    if(sq_gettop(v)!=7)return sq_throwerror(v,"invalid arguments.");
    host(v).liquid.queue_velocity(liquid_float(v,2),liquid_float(v,3),liquid_float(v,4),liquid_float(v,5),liquid_float(v,6),liquid_float(v,7));return 0;
}
static SQInteger liquid_metrics(HSQUIRRELVM v){
    if(sq_gettop(v)!=4)return sq_throwerror(v,"invalid arguments.");
    using probe_liquid::trunc_i32;
    host(v).liquid.set_world(trunc_i32(liquid_float(v,2)),trunc_i32(liquid_float(v,3)),trunc_i32(liquid_float(v,4)));return 0;
}
static SQInteger liquid_clear_dynamics(HSQUIRRELVM v){if(sq_gettop(v)!=1)return sq_throwerror(v,"invalid arguments");host(v).liquid.clear_dynamics();return 0;}
static SQInteger liquid_clear_statics(HSQUIRRELVM v){if(sq_gettop(v)!=1)return sq_throwerror(v,"invalid arguments");host(v).liquid.clear_statics();return 0;}
static SQInteger liquid_dynamic_count(HSQUIRRELVM v){sq_pushinteger(v,host(v).liquid.dynamic_count);return 1;}
static SQInteger liquid_static_count(HSQUIRRELVM v){sq_pushinteger(v,host(v).liquid.static_count);return 1;}
static SQInteger liquid_activearea(HSQUIRRELVM v){
    if(sq_gettop(v)!=5)return sq_throwerror(v,"invalid arguments.");
    host(v).liquid.set_area(liquid_float(v,2),liquid_float(v,3),liquid_float(v,4),liquid_float(v,5));return 0;
}
static SQInteger liquid_pause(HSQUIRRELVM v){
    if(sq_gettop(v)!=2)return sq_throwerror(v,"invalid arguments.");
    SQBool b=SQFalse;sq_getbool(v,2,&b);host(v).liquid.paused=b==SQTrue;return 0;
}
static void register_liquid(HSQUIRRELVM v){
    reg(v,"_liquid_plot",liquid_plot);reg(v,"_liquid_generate_dynamic",liquid_generate_dynamic);reg(v,"_liquid_generate_static",liquid_generate_static);
    reg(v,"_liquid_hittest",liquid_hittest);reg(v,"_liquid_hitcount",liquid_hitcount);reg(v,"_liquid_external_velocity",liquid_external_velocity);
    reg(v,"_liquid_kill",liquid_kill);reg(v,"_liquid_setworldmetrics",liquid_metrics);reg(v,"_liquid_clear_dynamics",liquid_clear_dynamics);
    reg(v,"_liquid_clear_statics",liquid_clear_statics);reg(v,"_liquid_get_dynamiccount",liquid_dynamic_count);reg(v,"_liquid_get_staticcount",liquid_static_count);
    reg(v,"_liquid_set_activearea",liquid_activearea);reg(v,"_liquid_set_pause",liquid_pause);
}
static SQInteger set_metrics(HSQUIRRELVM v,std::vector<float> &target,int count){
    if(sq_gettop(v)!=count+1)return sq_throwerror(v,"invalid world metrics argument count");std::vector<float> next(count);for(int i=0;i<count;i++)if(!canvas_number(v,i+2,next[i],true))return SQ_ERROR;target=std::move(next);return 0;
}
// system.avs: render rate of the frame loop. The host renders every update (60 Hz).
// vspace 013288f0 / 013289d0: integer arguments (floats truncate); world is
// (width, height, depth, margin), viewport (x, y, width, height).
static SQInteger vspace_metrics(HSQUIRRELVM v){if(set_metrics(v,host(v).vspace_metrics,4)<0)return SQ_ERROR;
    SQInteger a[4]={0x780,0x438,4,4};for(int i=0;i<4;++i)sq_getinteger(v,i+2,&a[i]);host(v).space.world((int32_t)a[0],(int32_t)a[1],(int32_t)a[2],(int32_t)a[3]);sq_pushinteger(v,0);return 1;}
static SQInteger vspace_viewport(HSQUIRRELVM v){if(set_metrics(v,host(v).vspace_viewport,4)<0)return SQ_ERROR;
    SQInteger a[4]={0,0,0,0};for(int i=0;i<4;++i)sq_getinteger(v,i+2,&a[i]);host(v).space.viewport((int32_t)a[0],(int32_t)a[1],(int32_t)a[2],(int32_t)a[3]);sq_pushinteger(v,0);return 1;}
static SQInteger clear_delayload(HSQUIRRELVM v){if(sq_gettop(v)!=1)return sq_throwerror(v,"clear_delayloadstatus()");++host(v).delayload_revision;host(v).delayload_baseline=host(v).resources;host(v).delayload_requests=0;return 0;}
static SQInteger get_delayload(HSQUIRRELVM v){
    if(sq_gettop(v)!=1)return sq_throwerror(v,"get_delayloadstatus()");
    // All SDL loads are synchronous; successful resources are already finished.
    // Same keys, order and slot kind as composition.avs (rawset total, active, finished).
    // Loads are synchronous, so the oracle's canonical status applies: total = finished =
    // _composition_create_resource calls since the last clear, active = 0.
    unsigned total=host(v).delayload_requests;sq_newtable(v);
    for(auto key:{"total","active","finished"}){sq_pushstring(v,key,-1);sq_pushinteger(v,std::string(key)=="active"?0:total);sq_rawset(v,-3);}return 1;
}
static SQInteger frameset_combine(HSQUIRRELVM v){SQBool flag;if(sq_gettop(v)!=2 || SQ_FAILED(sq_getbool(v,2,&flag)))return sq_throwerror(v,"enable_frameset_combine(bool)");host(v).frameset_combine=flag;return 0;}
static SQInteger input_clear(HSQUIRRELVM v){
    if(sq_gettop(v)!=1)return sq_throwerror(v,"_input_clear()");auto &h=host(v);h.input_assignments.clear();std::fill(h.input_frames,h.input_frames+128,0);std::fill(h.input_states,h.input_states+128,0);return 0;
}
// input.avs 012f86c0 -> 012f3140: the action is taken as a byte and the key as
// a 16-bit code (device << 8 | key); each action keeps up to 15 keys in order,
// duplicates included (a 16th is refused and the native still returns nothing).
static SQInteger input_assign(HSQUIRRELVM v){
    if(sq_gettop(v)!=3)return sq_throwerror(v,"invalid arguments");
    SQInteger action=0,key=0;sq_getinteger(v,2,&action);sq_getinteger(v,3,&key);
    auto &keys=host(v).input_assignments[(int)(action&0xff)];
    if(keys.size()<15)keys.push_back((int)(key&0xffff));
    return 0;
}
static SQInteger input_hold_max(HSQUIRRELVM v){SQInteger n;if(sq_gettop(v)!=2 || SQ_FAILED(sq_getinteger(v,2,&n)) || n<1 || n>3600)return sq_throwerror(v,"invalid input hold max frame");host(v).hold_max=n;return 0;}
static SQInteger input_hold_group(HSQUIRRELVM v){SQInteger n;if(sq_gettop(v)!=2 || SQ_FAILED(sq_getinteger(v,2,&n)))return sq_throwerror(v,"invalid input hold groupmask");host(v).hold_group=n;return 0;}
static SQInteger input_hold_enable(HSQUIRRELVM v){SQInteger n;SQBool enabled;if(sq_gettop(v)!=3 || SQ_FAILED(sq_getinteger(v,2,&n)) || SQ_FAILED(sq_getbool(v,3,&enabled)))return sq_throwerror(v,"_input_enable_hold(action, bool)");if(n>=0 && n<32)host(v).input_hold[n]=enabled;return 0;}
// input.avs 012f8a10 -> manager 012f33a0: the device of the last bound key seen down.
static SQInteger input_active(HSQUIRRELVM v){sq_pushinteger(v,(SQInteger)(short)host(v).active_device);return 1;}
// input.avs 012f87e0 -> 012f3270: how many of the action's keys are down now
// (each one asked of its device, as the per-frame update does), not a count of
// frames; the action is taken as a byte.
static bool key_query(Host &h,int key,bool focused);
static int action_count(Host &h,int action,bool focused);
static int device_count(const Host &h);
static SQInteger input_getstate(HSQUIRRELVM v){
    if(sq_gettop(v)!=2)return sq_throwerror(v,"invalid arguments");
    SQInteger n=0;sq_getinteger(v,2,&n);auto &h=host(v);
    sq_pushinteger(v,(SQInteger)(short)action_count(h,(int)n,h.input_focused));return 1;
}
// input.avs 012f8cb0 -> manager 012f1fe0 -> device +0x24: the keyboard is
// "Keyboard" (012f3690), the four XInput devices "XInput Device #N" (012f3010,
// the name the device was built with), the DirectInput devices their product
// name. No argument means device -1; for it, as for any device past the list,
// the native returns no value (null).
static SQInteger input_devicename(HSQUIRRELVM v){
    SQInteger n=sq_gettop(v);if(n!=1 && n!=2)return sq_throwerror(v,"invalid arguments");
    SQInteger device=-1;if(n==2)sq_getinteger(v,2,&device);
    device=(short)device;
    if(device==0){sq_pushstring(v,"Keyboard",-1);return 1;}
    if(device>=1 && device<=4){char name[32];snprintf(name,sizeof name,"XInput Device #%d",(int)device);sq_pushstring(v,name,-1);return 1;}
    auto &h=host(v);if(device>=5 && device<device_count(h)){sq_pushstring(v,h.dpads[device-5].name.c_str(),-1);return 1;}
    return 0;
}
// input.avs: action N is field N of every _vpadK table, rewritten each frame in this order.
static const char *pad_fields[32]={"right","left","down","up","lt_plus","rt_plus","lt_minus","rt_minus",
    "lx_plus","lx_minus","ly_plus","ly_minus","rx_plus","rx_minus","ry_plus","ry_minus",
    "button1","button2","button3","button4","button5","button6","button7","button8",
    "button9","button10","button11","button12","button13","button14","button15","button16"};
// input.avs 012f1b60: after a wait_release, every field but the four directions
// reads 0 until no other action is held or the frame count runs out.
static void write_pads(HSQUIRRELVM v,const int *states){
    SQInteger top=sq_gettop(v);int *wait=host(v).wait_release;
    for(int pad=1;pad<=4;++pad){
        const int *st=states+(pad-1)*32;
        bool released=true;for(int i=4;i<32;i++)if(st[i])released=false;
        int &w=wait[pad-1];if(released)w=0;else if(w>0)--w;
        sq_pushroottable(v);char name[]="_vpad0";name[5]+=(char)pad;sq_pushstring(v,name,6);
        if(SQ_SUCCEEDED(sq_rawget(v,-2)))for(int i=0;i<32;i++){
#ifdef __EMSCRIPTEN__
            auto &key=host(v).pad_keys[i];
            if(sq_type(key)==OT_STRING)sq_pushobject(v,key);
            else{
                sq_pushstring(v,pad_fields[i],-1);
                sq_getstackobj(v,-1,&key);
                sq_addref(v,&key);
            }
#else
            sq_pushstring(v,pad_fields[i],-1);
#endif
            sq_pushinteger(v,!(i>=4 && w!=0)?st[i]:0);sq_newslot(v,-3,SQFalse);
        }
        sq_settop(v,top);
    }
}
// _input_wait_release(pad*32 [, frames]) (012f8db0): frames defaults to -1 (until
// released); the pad's 32 fields are set to 0 at once.
static SQInteger input_wait_release(HSQUIRRELVM v){
    SQInteger n=sq_gettop(v)-1;if(n!=1 && n!=2)return sq_throwerror(v,"_input_wait_release(pad [, frames])");
    SQInteger code=-1,frames=-1;sq_getinteger(v,2,&code);if(n>1)sq_getinteger(v,3,&frames);
    if(code<0 || code>0x60 || code%0x20)return sq_throwerror(v,"_input_wait_release: invalid pad");
    int pad=(int)(code/0x20);host(v).wait_release[pad]=(int)frames;
    SQInteger top=sq_gettop(v);sq_pushroottable(v);char name[8];snprintf(name,sizeof name,"_vpad%d",pad+1);sq_pushstring(v,name,-1);
    if(SQ_SUCCEEDED(sq_rawget(v,-2)))for(int i=0;i<32;i++){sq_pushstring(v,pad_fields[i],-1);sq_pushinteger(v,0);sq_newslot(v,-3,SQFalse);}
    sq_settop(v,top);return 0;
}
// _input_invalid_period(VPAD_ID, frames) (012f9160): while the pad's counter is
// nonzero its keys count as released (counts restart at 0); a positive counter
// drops by one each update (012f1a40). The 32 fields are set to 0 at once.
static SQInteger input_invalid_period(HSQUIRRELVM v){
    if(sq_gettop(v)!=3)return sq_throwerror(v,"invalid arguments");
    SQInteger code=-1,frames=-1;sq_getinteger(v,2,&code);sq_getinteger(v,3,&frames);
    if(code!=0 && code!=0x20 && code!=0x40 && code!=0x60)return sq_throwerror(v,"invalid device identifer (rewuire about \"VPAD_ID_1\")");
    int pad=(int)(code/0x20);host(v).invalid_period[pad]=(int)frames;
    SQInteger top=sq_gettop(v);sq_pushroottable(v);char name[8];snprintf(name,sizeof name,"_vpad%d",pad+1);sq_pushstring(v,name,-1);
    if(SQ_SUCCEEDED(sq_rawget(v,-2)))for(int i=0;i<32;i++){sq_pushstring(v,pad_fields[i],-1);sq_pushinteger(v,0);sq_newslot(v,-3,SQFalse);}
    sq_settop(v,top);return 0;
}
// Root globals the kernel rewrites every tick before input; pinned like the recorder.
static void write_engine_globals(HSQUIRRELVM v){
    SQInteger top=sq_gettop(v);sq_pushroottable(v);
    sq_pushstring(v,"is_skipframe",-1);sq_pushbool(v,SQFalse);sq_newslot(v,-3,SQFalse);
    const auto &r=host(v).resolution;
    const char *keys[4]={"_CLIENT_WIDTH","_CLIENT_HEIGHT","_SCREEN_WIDTH","_SCREEN_HEIGHT"};const int values[4]={1280,720,r[0]?r[0]:1920,r[1]?r[1]:1080};
    for(int i=0;i<4;i++){sq_pushstring(v,keys[i],-1);sq_pushinteger(v,values[i]);sq_rawset(v,-3);}
    sq_settop(v,top);
}
// A live gamepad for XInput slot 0-3 (tools/probe_sdl.hpp): SDL's normalized gamepad, its
// buttons and axes laid out as an XINPUT_STATE.
bool ProbeSDL::gamepad(int slot,unsigned char state[16]){
    if(!gamepads_started){gamepads_started=true;gamepads_ok=SDL_InitSubSystem(SDL_INIT_GAMEPAD);}
    if(!gamepads_ok || slot<0 || slot>3)return false;
    int count=0;SDL_JoystickID *ids=SDL_GetGamepads(&count);
    SDL_JoystickID id=ids && slot<count?ids[slot]:0;SDL_free(ids);
    if(!id)return false;
    SDL_Gamepad *pad=SDL_GetGamepadFromID(id);if(!pad)pad=SDL_OpenGamepad(id);if(!pad)return false;
    static const std::pair<SDL_GamepadButton,int> bits[]={{SDL_GAMEPAD_BUTTON_DPAD_UP,0},{SDL_GAMEPAD_BUTTON_DPAD_DOWN,1},{SDL_GAMEPAD_BUTTON_DPAD_LEFT,2},
        {SDL_GAMEPAD_BUTTON_DPAD_RIGHT,3},{SDL_GAMEPAD_BUTTON_START,4},{SDL_GAMEPAD_BUTTON_BACK,5},{SDL_GAMEPAD_BUTTON_LEFT_STICK,6},{SDL_GAMEPAD_BUTTON_RIGHT_STICK,7},
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,8},{SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,9},{SDL_GAMEPAD_BUTTON_SOUTH,12},{SDL_GAMEPAD_BUTTON_EAST,13},
        {SDL_GAMEPAD_BUTTON_WEST,14},{SDL_GAMEPAD_BUTTON_NORTH,15}};
    unsigned buttons=0;for(auto [b,bit]:bits)if(SDL_GetGamepadButton(pad,b))buttons|=1u<<bit;
    auto trigger=[&](SDL_GamepadAxis a){int v=SDL_GetGamepadAxis(pad,a);return (unsigned char)(v<=0?0:v*255/32767);};
    auto thumb=[&](SDL_GamepadAxis a,bool flip){int v=SDL_GetGamepadAxis(pad,a);if(flip)v=-1-v;return (int16_t)v;};   // XInput's Y points up
    int16_t thumbs[4]={thumb(SDL_GAMEPAD_AXIS_LEFTX,false),thumb(SDL_GAMEPAD_AXIS_LEFTY,true),thumb(SDL_GAMEPAD_AXIS_RIGHTX,false),thumb(SDL_GAMEPAD_AXIS_RIGHTY,true)};
    uint32_t packet=++gamepad_packets;memcpy(state,&packet,4);
    state[4]=(unsigned char)buttons;state[5]=(unsigned char)(buttons>>8);
    state[6]=trigger(SDL_GAMEPAD_AXIS_LEFT_TRIGGER);state[7]=trigger(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
    memcpy(state+8,thumbs,8);
    return true;
}
// input.avs XInput device update (012f3cf0): when enabled, XInputGetState into a
// zeroed state (a slot that is not connected leaves it zero) and keep buttons,
// triggers and thumbs; the first update after enabling also keeps the triggers
// and thumbs as the rest position. Replays read the frame's PAD line (the
// recorder applies scripted states as frames advance, so frame 0 always reads
// not connected), live runs SDL's gamepads; the autoplay agent has no controller.
static void xpad_update(Host &h,int slot){
    auto &p=h.xpads[slot];if(!p.enabled)return;
    unsigned char st[16]={};auto &replay=th175_trace::state();
    if(replay.replay){if(replay.frame>0)th175_trace::pad_state((unsigned)slot,replay.frame,st);}
    else if(h.autoplay_path.empty())h.sdl->gamepad(slot,st);
    auto s16=[&](int at){return (int)(int16_t)(st[at]|st[at+1]<<8);};
    p.buttons=st[4]|st[5]<<8;p.lt=st[6];p.rt=st[7];p.lx=s16(8);p.ly=s16(10);p.rx=s16(12);p.ry=s16(14);
    if(!p.first){p.lt0=p.lt;p.rt0=p.rt;p.lx0=p.lx;p.ly0=p.ly;p.rx0=p.rx;p.ry0=p.ry;p.first=true;}
}
// input.avs 012f3cc0: enabling a disabled device takes a new rest position at
// its next update; returns the previous flag.
static bool xpad_enable(Host::XPad &p,bool on){bool was=p.enabled;p.enabled=on;if(!was && on)p.first=false;return was;}
// input.avs XInput query (012f3840): codes 0-3 the D-pad (right, left, down,
// up), 4-7 the triggers past +200 / -200 from rest (left, right, left, right),
// 8-15 the thumbs past +8000 / -8000 from rest (LX+, LX-, LY+, LY-, RX+, RX-,
// RY+, RY-), 0x10-0x19 A, B, X, Y, LB, RB, left thumb, right thumb, Back, Start;
// other codes and a disabled device read as up.
static bool xpad_query(const Host::XPad &p,int code){
    if(!p.enabled)return false;
    switch(code){
    case 0:return p.buttons>>3&1;case 1:return p.buttons>>2&1;case 2:return p.buttons>>1&1;case 3:return p.buttons&1;
    case 4:return p.lt-p.lt0>200;case 5:return p.rt-p.rt0>200;case 6:return p.lt-p.lt0<-200;case 7:return p.rt-p.rt0<-200;
    case 8:return p.lx-p.lx0>8000;case 9:return p.lx-p.lx0<-8000;case 10:return p.ly-p.ly0>8000;case 11:return p.ly-p.ly0<-8000;
    case 12:return p.rx-p.rx0>8000;case 13:return p.rx-p.rx0<-8000;case 14:return p.ry-p.ry0>8000;case 15:return p.ry-p.ry0<-8000;
    case 0x10:return p.buttons>>12&1;case 0x11:return p.buttons>>13&1;case 0x12:return p.buttons>>14&1;case 0x13:return p.buttons>>15&1;
    case 0x14:return p.buttons>>8&1;case 0x15:return p.buttons>>9&1;case 0x16:return p.buttons>>6&1;case 0x17:return p.buttons>>7&1;
    case 0x18:return p.buttons>>5&1;case 0x19:return p.buttons>>4&1;
    }
    return false;
}
// IDirectInputDevice8 methods by vtable index, as the recorder numbers them.
enum {DI_SETPROPERTY=6,DI_ACQUIRE=7,DI_GETDEVICESTATE=9,DI_SETDATAFORMAT=11,DI_SETCOOPERATIVELEVEL=13,DI_GETDEVICEINFO=15,DI_POLL=25};
static long di_call(int controller,int method,std::vector<unsigned char> *data=nullptr){
    const auto *r=th175_trace::di_answer((unsigned)controller,(unsigned)method);
    if(data){data->clear();if(r)*data=r->data;}
    return r?(long)(int32_t)r->hr:(long)(int32_t)0x80004005;
}
// input.avs enumerates the attached controllers once at start up (the recorder
// lists the replay's) and builds a device for each (012f21f0): CreateDevice,
// SetDataFormat (DIJOYSTATE) and SetCooperativeLevel must give S_OK; then the
// X and Y ranges, Acquire, GetDeviceInfo (the name is tszProductName), and one
// Acquire, Poll, GetDeviceState whose Z and Rz become the rest positions.
static void dpads_make(Host &h){
    if(h.dpads_made)return;h.dpads_made=true;
    auto &replay=th175_trace::state();
    for(size_t i=0;i<replay.di_devices.size();++i){
        Host::DPad p;int c=(int)i;std::vector<unsigned char> data;
        if(di_call(c,DI_SETDATAFORMAT)==0 && di_call(c,DI_SETCOOPERATIVELEVEL)==0){
            p.created=true;di_call(c,DI_SETPROPERTY);di_call(c,DI_SETPROPERTY);di_call(c,DI_ACQUIRE);
            di_call(c,DI_GETDEVICEINFO,&data);
            const auto &inst=data.size()>=580?data:replay.di_devices[i];
            if(inst.size()>=560)p.name.assign((const char*)inst.data()+300,strnlen((const char*)inst.data()+300,260));
            di_call(c,DI_ACQUIRE);di_call(c,DI_POLL);di_call(c,DI_GETDEVICESTATE,&data);
            data.resize(80);int32_t w[20];memcpy(w,data.data(),80);p.z0=w[2];p.rz0=w[5];
        }
        h.dpads.push_back(p);
    }
}
// input.avs DirectInput device update (012f2a60): when created and enabled,
// Acquire, Poll and GetDeviceState (any failure keeps the last state); buttons
// 0-15 are down when their byte is not 0. The first update after enabling keeps
// the rest positions and widens the dead zones: an axis whose rest reading is
// past +-999 gets a tenth of it (at least 500; a negative reading gives 500),
// then X and Rx, Y and Ry each take the larger of the pair.
static void dpad_update(Host &h,int controller){
    auto &p=h.dpads[controller];if(!p.created || !p.enabled)return;
    std::vector<unsigned char> data;
    if(di_call(controller,DI_ACQUIRE)<0 || di_call(controller,DI_POLL)<0 || di_call(controller,DI_GETDEVICESTATE,&data)<0)return;
    data.resize(80);int32_t w[20];memcpy(w,data.data(),80);
    p.x=w[0];p.y=w[1];p.z=w[2];p.rx=w[3];p.ry=w[4];p.rz=w[5];for(int i=0;i<4;++i)p.pov[i]=w[8+i];
    p.buttons=0;for(int i=0;i<16;++i)if(data[48+i])p.buttons|=1u<<i;
    if(!p.first){
        p.first=true;p.z0=p.z;p.rz0=p.rz;p.x0=p.x;p.y0=p.y;p.rx0=p.rx;p.ry0=p.ry;
        auto widen=[](int rest,int &dead){if(std::abs(rest)>999){int d=(int)((int64_t)rest*10/100);dead=d<500?500:d;}};
        widen(p.rx,p.dead[2]);widen(p.ry,p.dead[3]);widen(p.x,p.dead[0]);widen(p.y,p.dead[1]);
        if(p.dead[0]<p.dead[2])p.dead[0]=p.dead[2];
        if(p.dead[1]<p.dead[3])p.dead[1]=p.dead[3];
        if(p.dead[2]<p.dead[0])p.dead[2]=p.dead[0];
        if(p.dead[3]<p.dead[1])p.dead[3]=p.dead[1];
    }
}
static bool dpad_enable(Host::DPad &p,bool on){bool was=p.enabled;p.enabled=on;if(!was && on)p.first=false;return was;}
// input.avs DirectInput query (012f24f0): codes 0-3 the first POV (right
// 4500..13499, left >= 22500, down 13500..22499, up < 4501 or > 31499; none
// while it is negative), 4-7 Z and Rz past +500 / -500 from rest (Z+, Rz+, Z-,
// Rz-), 8-15 X, Y, Rx, Ry past their dead zones (X+, X-, Y+, Y-, Rx+, Rx-, Ry+,
// Ry-), 0x10 + i button i.
static bool dpad_query(const Host::DPad &p,int code){
    if(!p.created || !p.enabled)return false;
    int pov=p.pov[0];
    switch(code){
    case 0:return pov>=0 && (unsigned)(pov-4500)<9000;case 1:return pov>=0 && pov>22499;
    case 2:return pov>=0 && (unsigned)(pov-13500)<9000;case 3:return pov>=0 && (pov<4501 || pov>31499);
    case 4:return p.z-p.z0>500;case 5:return p.rz-p.rz0>500;case 6:return p.z-p.z0<-500;case 7:return p.rz-p.rz0<-500;
    case 8:return p.x-p.x0>p.dead[0];case 9:return p.x-p.x0<-p.dead[0];case 10:return p.y-p.y0>p.dead[1];case 11:return p.y-p.y0<-p.dead[1];
    case 12:return p.rx-p.rx0>p.dead[2];case 13:return p.rx-p.rx0<-p.dead[2];case 14:return p.ry-p.ry0>p.dead[3];case 15:return p.ry-p.ry0<-p.dead[3];
    }
    return code>=0x10 && code<0x20 && (p.buttons>>(code-0x10)&1);
}
static int device_count(const Host &h){return 5+(int)h.dpads.size();}
static bool keyboard_query(Host &h,int key,bool focused);
// One bound key (device << 8 | code) through its device's query: the keyboard
// (device 0), the XInput devices 1-4, the DirectInput devices after them.
static bool key_query(Host &h,int key,bool focused){
    key&=0xffff;int device=key>>8;
    if(device>=1 && device<=4)return xpad_query(h.xpads[device-1],key&0xff);
    if(device>=5)return device<device_count(h) && dpad_query(h.dpads[device-5],key&0xff);
    return keyboard_query(h,key,focused);
}
// input.avs 012f3270: how many of the action's keys are down, each asked of its
// device; every key seen down makes its device the active one.
static int action_count(Host &h,int action,bool focused){
    int down=0;
    for(int key:h.input_assignments[action&0xff])if(key_query(h,key,focused)){++down;h.active_device=(key&0xffff)>>8;}
    return down;
}
// One key through the keyboard device's query (input.avs 012f34b0): no query when
// the window is not in front, Alt keys always read as up, and Enter reads as up
// while Alt is down. Exact replays answer from the recorded GetAsyncKeyState
// results in call order; older replays from held keys; live runs from SDL.
static bool keyboard_query(Host &h,int key,bool focused){
    auto &replay=th175_trace::state();auto &queries=replay.key_queries;
    if(queries.enabled){
        if(!focused || key>=256 || key==0x12 || key==0xa4 || key==0xa5)return false;
        if(key==13 && (queries.read(0x12,replay.frame)&0x8000))return false;
        return (queries.read((unsigned)key,replay.frame)&0x8000)!=0;
    }
    if(replay.replay)return !replay.unfocused && key>=0 && key<256 && replay.held[key];
    if(h.agent_vm)return focused && key>=0 && key<256 && h.agent_keys[key];
    int length=0;const bool *keys=SDL_GetKeyboardState(&length);
    SDL_Scancode scan=SDL_SCANCODE_UNKNOWN;
    if(key>=65 && key<=90)scan=(SDL_Scancode)(SDL_SCANCODE_A+key-65);
    else if(key==38)scan=SDL_SCANCODE_UP;else if(key==40)scan=SDL_SCANCODE_DOWN;else if(key==37)scan=SDL_SCANCODE_LEFT;else if(key==39)scan=SDL_SCANCODE_RIGHT;
    else if(key==13)scan=SDL_SCANCODE_RETURN;else if(key==8)scan=SDL_SCANCODE_BACKSPACE;else if(key==27)scan=SDL_SCANCODE_ESCAPE;else if(key==32)scan=SDL_SCANCODE_SPACE;
    return focused && scan>0 && scan<length && keys[scan];
}
// GetAsyncKeyState as the original's input module sees it: exact replays answer
// each call from the recorded samples in order, key-script replays from the held
// keys whatever the focus (recorder hk_GAKS), the autoplay agent from its keys,
// live runs from SDL (mouse buttons 1, 2, 4 included).
static bool async_key(Host &h,int vk){
    auto &replay=th175_trace::state();auto &queries=replay.key_queries;
    if(queries.enabled)return (queries.read((unsigned)vk,replay.frame)&0x8000)!=0;
    if(replay.replay)return vk>=0 && vk<256 && replay.held[vk];
    if(h.agent_vm)return vk>=0 && vk<256 && h.agent_keys[vk];
    if(vk==1 || vk==2 || vk==4){float x,y;SDL_MouseButtonFlags b=SDL_GetMouseState(&x,&y);return (b&(vk==1?SDL_BUTTON_LMASK:vk==2?SDL_BUTTON_RMASK:SDL_BUTTON_MMASK))!=0;}
    return key_query(h,vk,true);
}
// input.avs 012f8a70 -> manager 012f2020: the code of a pressed key or button,
// code | device << 8, or 0 when nothing is pressed. Device -1 (no argument) asks
// the keyboard, then the four XInput devices (enabled for the call); the
// keyboard (012f3630) reports the wheel flags (not seen by the host), then the
// first of VK 0..0xb7 held, Alt keys (0x12, 0xa4, 0xa5) skipped and not asked,
// with no focus check; a controller (012f2da0) the first of its codes 0..31.
static SQInteger input_get_char(HSQUIRRELVM v){
    SQInteger n=sq_gettop(v);if(n!=1 && n!=2)return sq_throwerror(v,"invalid arguments");
    SQInteger arg=-1;if(n==2)sq_getinteger(v,2,&arg);
    const short device=(short)arg;auto &h=host(v);
    auto keyboard=[&]()->int{for(int vk=0;vk<0xb8;++vk){if(vk==0xa4 || vk==0xa5 || vk==0x12)continue;if(async_key(h,vk))return vk;}return 0xff;};
    // 012f2da0: the first of codes 0..31 the device's query reports down.
    auto controller=[&](int d)->int{for(int c=0;c<32;++c)if(d<=4?xpad_query(h.xpads[d-1],c):dpad_query(h.dpads[d-5],c))return c;return 0xff;};
    int code=0xff,at=0;const int count=device_count(h);
    // Device -1 enables each device for its question (012f2020; a DirectInput
    // device that was off is also updated) and restores the flag afterwards.
    if(device==-1){for(at=0;at<count && code==0xff;++at){
        if(at==0){code=keyboard();continue;}
        if(at<=4){bool was=xpad_enable(h.xpads[at-1],true);code=controller(at);xpad_enable(h.xpads[at-1],was);continue;}
        auto &p=h.dpads[at-5];bool was=dpad_enable(p,true);if(!was)dpad_update(h,at-5);code=controller(at);dpad_enable(p,was);}--at;}
    else if(device==0)code=keyboard();
    else if(device>=1 && device<count){code=controller(device);at=device;}
    sq_pushinteger(v,code==0xff?0:(SQInteger)(short)(code|at<<8));return 1;
}
// input.avs 012f88b0: false while the window is not in front, otherwise the
// keyboard device (enabled for the call, 012f2100) is asked about one key.
static SQInteger input_asyncstate(HSQUIRRELVM v){
    if(sq_gettop(v)!=2)return sq_throwerror(v,"invalid arguments");
    SQInteger key=0;sq_getinteger(v,2,&key);auto &h=host(v);
    // Devices: 0 keyboard, 1-4 the XInput pads (012f3720), then the DirectInput
    // controllers; an index past the list reads false.
    // The focus is checked first, so an unfocused call does not update the device.
    // 012f2100 enables the device for the call, updates it (an XInput device
    // reads its state again) and asks it about the code (the low byte).
    if(key>=256){
        int device=(int)((key&0xffff)>>8);bool down=false;
        if(h.input_focused && device>=1 && device<=4){auto &p=h.xpads[device-1];bool was=xpad_enable(p,true);xpad_update(h,device-1);down=xpad_query(p,(int)(key&0xff));xpad_enable(p,was);}
        else if(h.input_focused && device>=5 && device<device_count(h)){auto &p=h.dpads[device-5];bool was=dpad_enable(p,true);dpad_update(h,device-5);down=dpad_query(p,(int)(key&0xff));dpad_enable(p,was);}
        sq_pushbool(v,down);return 1;
    }
    if(key==1 || key==2 || key==4 || key==0xd8 || key==0xd9)return sq_throwerror(v,"_input_get_asyncstate for mouse buttons is not implemented");
    sq_pushbool(v,h.input_focused && key_query(h,(int)key,h.input_focused));return 1;
}
// --autoplay: the agent's code is not the game's, so the trace is switched off
// around it (natives it calls leave no records and take no ids).
struct TraceOff {bool was;TraceOff():was(th175_trace::state().on){th175_trace::state().on=false;}~TraceOff(){th175_trace::state().on=was;}};
static void agent_load(HSQUIRRELVM v){
    auto &h=host(v);TraceOff off;
    std::ifstream input(h.autoplay_path,std::ios::binary);if(!input)throw std::runtime_error("cannot read autoplay agent "+h.autoplay_path);
    std::string source((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
    HSQUIRRELVM t=sq_newthread(v,1024);sq_getstackobj(v,-1,&h.agent_thread);sq_addref(v,&h.agent_thread);sq_pop(v,1);
    if(SQ_FAILED(sq_compilebuffer(t,source.c_str(),(SQInteger)source.size(),h.autoplay_path.c_str(),SQTrue)))throw std::runtime_error("autoplay agent does not compile");
    sq_newtable(t);sq_getstackobj(t,-1,&h.agent_env);sq_addref(t,&h.agent_env);
    if(SQ_FAILED(sq_call(t,1,SQFalse,SQTrue)))throw std::runtime_error("autoplay agent failed while loading");
    sq_settop(t,0);h.agent_vm=t;printf("AUTOPLAY agent %s\n",h.autoplay_path.c_str());
}
static void agent_frame(HSQUIRRELVM v,unsigned frame){
    auto &h=host(v);TraceOff off;HSQUIRRELVM t=h.agent_vm;
    sq_pushobject(t,h.agent_env);sq_pushstring(t,"frame",-1);
    if(SQ_FAILED(sq_get(t,-2))){sq_settop(t,0);throw std::runtime_error("autoplay agent has no frame(n)");}
    sq_pushobject(t,h.agent_env);sq_pushinteger(t,(SQInteger)frame);
    if(SQ_FAILED(sq_call(t,2,SQTrue,SQTrue))){sq_settop(t,0);throw std::runtime_error("autoplay agent frame() failed");}
    memset(h.agent_keys,0,sizeof h.agent_keys);
    if(sq_gettype(t,-1)==OT_ARRAY){
        for(SQInteger i=0,n=sq_getsize(t,-1);i<n;++i){sq_pushinteger(t,i);if(SQ_FAILED(sq_get(t,-2)))continue;
            if(sq_gettype(t,-1)==OT_INTEGER){SQInteger k=0;sq_getinteger(t,-1,&k);if(k>0 && k<256)h.agent_keys[k]=true;}
            else if(sq_gettype(t,-1)==OT_STRING){const SQChar *name=nullptr;sq_getstring(t,-1,&name);unsigned k=name?th175_trace::key_code(name):0;if(k>0 && k<256)h.agent_keys[k]=true;}
            sq_pop(t,1);}
    }else if(sq_gettype(t,-1)!=OT_NULL){sq_settop(t,0);throw std::runtime_error("autoplay agent frame() must return an array of keys or null");}
    sq_settop(t,0);
}
// The kernel runs input.avs's per-frame update (012f1a40) once in frame 0 before
// any script: it checks the window focus and updates every device, so the
// controllers take their rest position there (no key is bound yet, the _vpad
// tables do not exist yet).
static void initial_input_update(HSQUIRRELVM v){
    auto &h=host(v);auto &replay=th175_trace::state();auto &queries=replay.key_queries;
    bool focused;
    if(queries.enabled){focused=queries.read(th175_trace::KeyQueries::focus,replay.frame)!=0;if(!focused)queries.read(th175_trace::KeyQueries::focus,replay.frame);}
    else if(replay.replay)focused=!replay.unfocused;
    else focused=SDL_GetKeyboardFocus()!=nullptr || !h.autoplay_path.empty();
    h.input_focused=focused;
    dpads_make(h);
    for(int slot=0;slot<4;++slot)xpad_update(h,slot);
    for(int c=0;c<(int)h.dpads.size();++c)dpad_update(h,c);
}
static void update_input(HSQUIRRELVM v){
    auto &h=host(v);h.space.frame();
    if(h.liquid_diagnostic && th175_trace::state().frame>=h.liquid_diagnostic_from)h.liquid.snapshot(h.liquid_diagnostic,th175_trace::state().frame);
    h.liquid.frame();
    h.sdl->poll();bool focused=SDL_GetKeyboardFocus()!=nullptr;
    auto &replay=th175_trace::state();bool downs[128]={};
    // The agent plays instead of the keyboard, with the window counted as in front.
    if(!h.autoplay_path.empty() && !replay.replay){if(!h.agent_vm)agent_load(v);agent_frame(v,replay.frame);focused=true;}
    auto &queries=replay.key_queries;
    if(queries.enabled){
        focused=queries.read(th175_trace::KeyQueries::focus,replay.frame)!=0;
        // The original checks the foreground window a second time on the parent-window path.
        if(!focused)queries.read(th175_trace::KeyQueries::focus,replay.frame);
    }
    // A key-script replay (no exact K samples) decides focus itself, as the
    // recorder's --input does: in front unless an UNFOCUS line covers the frame.
    else if(replay.replay)focused=!replay.unfocused;
    h.input_focused=focused;   // input.avs 0130ca34, read again by _input_get_asyncstate
    // Exact replays are not re-recorded: an extra query would advance their samples.
    if(h.input_log.file && !queries.enabled)
        h.input_log.sample(replay.frame,[&](int key){return key==0x100?!focused:key_query(h,key,focused);});
    // 012f1a40 updates every device (the XInput ones read their controller), then
    // asks for every binding, even after one is down (the original reads them all),
    // pad by pad, action by action (pad << 5 | field, 012f3270).
    dpads_make(h);
    for(int slot=0;slot<4;++slot)xpad_update(h,slot);
    for(int c=0;c<(int)h.dpads.size();++c)dpad_update(h,c);
    for(int i=0;i<128;i++)downs[i]=action_count(h,i,focused)!=0;
    // The keys are still queried (the recorded query order depends on it), then dropped.
    for(int pad=0;pad<4;++pad)if(h.invalid_period[pad]!=0)for(int i=pad*32;i<pad*32+32;i++){downs[i]=false;h.input_frames[i]=0;}
    // input.avs 012f1a40: while the hold group is not active in the gameobject
    // system (e.g. _gameobject_limit_group freezes it), hold-enabled actions
    // pressed during that time are tracked; when the group is active again, those
    // held for less than the hold max frames restart their count at 1.
    bool was_holding=h.hold_frames!=0,holding=false;uint32_t group=(uint32_t)h.hold_group;
    if((h.objects.active_group()&group)!=group){++h.hold_frames;holding=true;}else h.hold_frames=0;
    for(int i=0;i<128;i++){
        int prev=h.input_frames[i];int n=downs[i]?(int)(uint16_t)(prev+1):0;h.input_frames[i]=n;
        int16_t &held=h.hold_count[i],&timer=h.hold_timer[i];
        if(holding && i<32 && h.input_hold[i]){
            if(n){if(held>=0)++held;}else if(held<0)held=0;
            if(prev==0 && n){timer=(int16_t)h.hold_max;continue;}
            if(--timer>0)continue;
            timer=0;held=0;
        }else{
            if(was_holding && held>0)h.input_frames[i]=1;
            held=-1;
        }
    }
    for(int i=0;i<128;i++)h.input_states[i]=h.input_frames[i];
    for(int &n:h.invalid_period)if(n>0)--n;
    write_pads(v,h.input_states);
}
static SQInteger system_time(HSQUIRRELVM v){sq_pushinteger(v,(SQInteger)(SDL_GetTicks()&0x7fffffff));return 1;}
// system.avs 0f83ab90: one argument, sleeps that many milliseconds on the
// calling thread and returns no value. Sleeping changes no script-visible
// state (the host loads synchronously and advances time per frame), so the
// host returns at once.
static SQInteger system_sleep(HSQUIRRELVM v) {
    SQInteger milliseconds=0;
    if(sq_gettop(v)!=2)return sq_throwerror(v,"invalid arguments. (USAGE: _system_sleep(_time_ms);)");
    sq_getinteger(v,2,&milliseconds);
    return 0;
}
static SQInteger master_volume(HSQUIRRELVM v) {
    SQFloat value;
    if(sq_gettop(v)!=2 || SQ_FAILED(sq_getfloat(v,2,&value)) || !std::isfinite(value) || value<0)return sq_throwerror(v,"master volume must be a finite nonnegative number");
    try {host(v).sdl->volume(value);return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
static SQInteger fullscreen(HSQUIRRELVM v) {
    SQBool value;
    if(sq_gettop(v)!=2 || SQ_FAILED(sq_getbool(v,2,&value)))return sq_throwerror(v,"fullscreen expects bool");
    try {host(v).sdl->fullscreen(value!=0);return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
// system.avs: records the swap interval request; returns nothing.
static SQInteger enable_vsync(HSQUIRRELVM v){SQBool on;if(sq_gettop(v)!=2 || SQ_FAILED(sq_getbool(v,2,&on)))return sq_throwerror(v,"_system_enable_vsync(bool)");return 0;}
static SQInteger is_fullscreen(HSQUIRRELVM v) {
    if(sq_gettop(v)!=1)return sq_throwerror(v,"is_fullscreen()");
    sq_pushbool(v,host(v).sdl->is_fullscreen());return 1;
}
static SQInteger system_metrics(HSQUIRRELVM v) {
    SQInteger index;if(sq_gettop(v)!=2 || SQ_FAILED(sq_getinteger(v,2,&index)))return sq_throwerror(v,"systemmetrics(index)");
    try {sq_pushinteger(v,host(v).sdl->screen_metric(index));return 1;}catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
// The client rectangle is only the window: composition draws against the
// configured resolution (_SCREEN_*, IWin32GameApp +0x20/+0x24, read once at
// initialization, 0f372500), the back buffer's size, and the swap chain scales
// it into the window. In the oracle configuration the host window stays at that
// resolution, like the original's back buffer, so captures compare 1:1; the
// script sees the pinned _CLIENT_* either way.
static SQInteger client_rect(HSQUIRRELVM v) {
    SQInteger width,height;
    if(sq_gettop(v)!=3 || SQ_FAILED(sq_getinteger(v,2,&width)) || SQ_FAILED(sq_getinteger(v,3,&height)))return sq_throwerror(v,"set_clientrect(width,height)");
    try {if(width<=0 || height<=0)throw std::runtime_error("set_clientrect: size must be positive");
        if(!th175_trace::state().on)host(v).sdl->client_size(width,height);return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
#endif
static SQInteger system_renderfps(HSQUIRRELVM v){sq_pushinteger(v,60);return 1;}
static SQInteger cgs_compile(HSQUIRRELVM v) {
    const SQChar *source;
    if(sq_gettop(v)!=2 || SQ_FAILED(sq_getstring(v,2,&source)))return sq_throwerror(v,"_cgs_compile(source)");
    try {return host(v).cgs.compile(v,std::string(source,(size_t)sq_getsize(v,2)),"<string>");}
    catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
static SQInteger cgs_compile_file(HSQUIRRELVM v) {
    const SQChar *name;
    if(sq_gettop(v)!=2 || SQ_FAILED(sq_getstring(v,2,&name)))return sq_throwerror(v,"_cgs_compile_file(path)");
    std::string path=normalize(name);auto found=host(v).files.find(hash_path(path));
    if(path.empty() || found==host(v).files.end())return sq_throwerror(v,"CGS source resource not mounted");
    std::ifstream input(found->second.c_str(),std::ios::binary);
    if(!input)return sq_throwerror(v,"cannot open CGS source resource");
    std::string source((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
    try {return host(v).cgs.compile(v,source,path);}
    catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
static SQInteger cgs_resolver(HSQUIRRELVM v) {
    try{return host(v).cgs.resolver(v);}catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
static SQInteger cgs_destroy(HSQUIRRELVM v) {
    try{return host(v).cgs.destroy(v);}catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
static SQInteger cgs_wake(HSQUIRRELVM v) {
    try{return host(v).cgs.wake(v);}catch(const std::exception &e){return sq_throwerror(v,e.what());}
}
static SQInteger register_factory(HSQUIRRELVM v){
    const SQChar *name;
    if(sq_gettop(v)!=4 || SQ_FAILED(sq_getstring(v,2,&name)) || (sq_gettype(v,3)!=OT_CLOSURE && sq_gettype(v,3)!=OT_NATIVECLOSURE))return sq_throwerror(v,"_gameobject_regist_classfactory(name, callback, environment)");
    host(v).objects.register_factory(v,name,3,4);return 0;
}
static SQInteger object_spawn(HSQUIRRELVM v){const SQChar *name;if(sq_gettop(v)!=3||SQ_FAILED(sq_getstring(v,2,&name)))return sq_throwerror(v,"_gameobject_spawn(name, environment)");try{return host(v).objects.spawn(v,name,3);}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static SQInteger object_command(HSQUIRRELVM v,int kind){try{
    auto &world=host(v).objects;const SQInteger argc=sq_gettop(v);
    if(kind<=3){if(argc!=1)return sq_throwerror(v,"invalid gameobject argument count");switch(kind){case 0:world.clear(v);return 0;case 1:world.interactive(v);return 0;case 2:world.plot(v);return 0;default:return world.push(v,world.root());}}
    if(argc!=2)return sq_throwerror(v,"invalid gameobject argument count");uint32_t id=ProbeGameObjects::handle(v,2);
    if(kind==4){world.remove(v,id);return 0;}if(kind==5){world.detach(id);return 0;}return world.push(v,world.relation(id,kind-6));
}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
#define OBJECT_COMMAND(name,kind) static SQInteger object_##name(HSQUIRRELVM v){return object_command(v,kind);}
OBJECT_COMMAND(clear,0) OBJECT_COMMAND(interactive,1) OBJECT_COMMAND(plot,2) OBJECT_COMMAND(get_root,3)
OBJECT_COMMAND(remove,4) OBJECT_COMMAND(detach,5) OBJECT_COMMAND(get_child,6) OBJECT_COMMAND(get_parent,7) OBJECT_COMMAND(get_next,8) OBJECT_COMMAND(get_prev,9) OBJECT_COMMAND(get_nextrecursive,10)
#undef OBJECT_COMMAND
static SQInteger object_add_child(HSQUIRRELVM v){if(sq_gettop(v)!=3)return sq_throwerror(v,"_gameobject_add_child(parent, child)");try{host(v).objects.add_child(ProbeGameObjects::handle(v,2),ProbeGameObjects::handle(v,3));return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static SQInteger object_group(HSQUIRRELVM v){SQInteger mask;if(sq_gettop(v)!=3||SQ_FAILED(sq_getinteger(v,3,&mask)))return sq_throwerror(v,"_gameobject_set_group(handle, mask)");try{host(v).objects.set_group(ProbeGameObjects::handle(v,2),(uint32_t)mask);return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static SQInteger object_limit(HSQUIRRELVM v){SQInteger frames,mask;if(sq_gettop(v)!=3||SQ_FAILED(sq_getinteger(v,2,&frames))||SQ_FAILED(sq_getinteger(v,3,&mask)))return sq_throwerror(v,"_gameobject_limit_group(frames, mask)");host(v).objects.limit(frames,(uint32_t)mask);return 0;}
static SQInteger object_stop(HSQUIRRELVM v){SQInteger frames;if(sq_gettop(v)!=2||SQ_FAILED(sq_getinteger(v,2,&frames)))return sq_throwerror(v,"_gameobject_set_stop(frames)");host(v).objects.stop(frames);return 0;}
static SQInteger object_active_group(HSQUIRRELVM v){sq_pushinteger(v,(SQInteger)host(v).objects.active_group());return 1;}
// gameobject 0f3c4ce0/0f3c2c70: a method name that is not a string (null) or not
// found clears the overload for those slots.
static SQInteger object_capture(HSQUIRRELVM v){if(sq_gettop(v)!=2)return sq_throwerror(v,"invalid arguments");try{host(v).objects.capture(v,ProbeGameObjects::handle(v,2));return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static SQInteger object_overload(HSQUIRRELVM v){SQInteger mask;const SQChar *name=nullptr;if(sq_gettop(v)!=4||SQ_FAILED(sq_getinteger(v,3,&mask)))return sq_throwerror(v,"_gameobject_overload(handle, mask, method)");if(sq_gettype(v,4)==OT_STRING)sq_getstring(v,4,&name);try{host(v).objects.overload(v,ProbeGameObjects::handle(v,2),(uint32_t)mask,name);return 0;}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static SQInteger space_regist(HSQUIRRELVM v){try{
    SQInteger flags,space=0;SQInteger count=sq_gettop(v);
    if((count!=3&&count!=4)||SQ_FAILED(sq_getinteger(v,3,&flags))||(count==4&&SQ_FAILED(sq_getinteger(v,4,&space))))throw std::runtime_error("_vspace_regist(object, flags[, space_id])");
    uint32_t id=host(v).space.add(v,2,(uint32_t)flags,space);sq_pushinteger(v,id);return 1;
}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static SQInteger space_handle_call(HSQUIRRELVM v,int operation){try{
    if(sq_gettop(v)!=2)throw std::runtime_error("VSpace operation requires one handle");
    if(operation==0&&sq_gettype(v,2)==OT_NULL)return 0;
    // The native reads the handle with sq_getinteger (default 0); a non-integer is a no-op.
    SQInteger id=0;if(SQ_FAILED(sq_getinteger(v,2,&id)))return 0;
    if(operation==0)host(v).space.remove((uint32_t)id);else if(operation==1){host(v).space.commit(v,(uint32_t)id);auto e=host(v).space.get(id);if(probe_verbose()&&e&&host(v).space.commits()<=3)printf("VSPACE commit flags=%u pos=%d,%d rect=%d,%d,%d,%d shape=%d mask=%u barrier=%u\n",e->flags,e->x,e->y,e->left,e->top,e->width,e->height,e->shape,e->mask,e->barrier);}else host(v).space.restore(v,(uint32_t)id);return 0;
}catch(const std::exception &e){return sq_throwerror(v,e.what());}}
static SQInteger space_unregist(HSQUIRRELVM v){return space_handle_call(v,0);}
static SQInteger space_commit(HSQUIRRELVM v){return space_handle_call(v,1);}
static SQInteger space_restore(HSQUIRRELVM v){return space_handle_call(v,2);}
// vspace queries (notes/24). Handles are integers; missing optional arguments
// take the native defaults.
static uint32_t space_arg(HSQUIRRELVM v,SQInteger i,SQInteger fallback){SQInteger x=fallback;if(i<=sq_gettop(v))sq_getinteger(v,i,&x);return (uint32_t)x;}
static SQInteger space_lookup(HSQUIRRELVM v){
    SQInteger n=sq_gettop(v);if(n<2||n>4)return sq_throwerror(v,"invalid arguments.");
    bool hit=host(v).space.lookup_collisions(space_arg(v,2,0),space_arg(v,3,-1),space_arg(v,4,-1));sq_pushbool(v,hit?SQTrue:SQFalse);return 1;
}
// random.avs: _random_create_generator(algorithm[, seed]) (0f8c1b70). Algorithm 1
// is MT19937 (default seed 5489), anything else std::minstd_rand (state 1)
// (factory 0f8c1860). srand returns 0; rand and _call return next() & 0x7fffff.
struct RandomGenerator {bool mt=false;std::mt19937 m;uint32_t x=1;};
static char random_tag;
static HSQOBJECT random_class;static bool random_ready=false;
static SQInteger random_release(SQUserPointer p,SQInteger){delete (RandomGenerator*)p;return 0;}
static RandomGenerator *random_self(HSQUIRRELVM v){SQUserPointer p=nullptr;if(SQ_FAILED(sq_getinstanceup(v,1,&p,&random_tag)))return nullptr;return (RandomGenerator*)p;}
static void random_seed(RandomGenerator &g,uint32_t seed){if(g.mt)g.m.seed(seed);else{uint32_t r=seed%0x7fffffffu;g.x=r?r:1;}}   // 0f8c1440 / 0f8c16c0
static uint32_t random_next(RandomGenerator &g){                                                                                   // 0f8c1490 / 0f8c1700
    if(g.mt)return (uint32_t)g.m()&0x7fffff;
    g.x=(uint32_t)((uint64_t)g.x*48271u%0x7fffffffu);return g.x;
}
static SQInteger random_srand(HSQUIRRELVM v){
    auto *g=random_self(v);if(!g)return sq_throwerror(v,"invalid instance");
    SQInteger seed=0;sq_getinteger(v,2,&seed);random_seed(*g,(uint32_t)seed);sq_pushinteger(v,0);return 1;
}
static SQInteger random_rand(HSQUIRRELVM v){
    auto *g=random_self(v);if(!g)return sq_throwerror(v,"invalid instance");
    sq_pushinteger(v,(SQInteger)(random_next(*g)&0x7fffff));return 1;
}
static SQInteger random_create(HSQUIRRELVM v){
    SQInteger n=sq_gettop(v);if(n!=2 && n!=3)return sq_throwerror(v,"invalid arguments. (USAGE: _random_create_generator(_algorithm, [_seed]);)");
    SQInteger algorithm=0;sq_getinteger(v,2,&algorithm);
    auto *g=new RandomGenerator;g->mt=algorithm==1;
    if(n==3){SQInteger seed=0;sq_getinteger(v,3,&seed);random_seed(*g,(uint32_t)seed);}
    if(!random_ready){
        sq_newclass(v,SQFalse);sq_settypetag(v,-1,&random_tag);
        sq_pushstring(v,"srand",-1);sq_newclosure(v,random_srand,0);sq_newslot(v,-3,SQFalse);
        sq_pushstring(v,"rand",-1);sq_newclosure(v,random_rand,0);sq_newslot(v,-3,SQFalse);
        sq_pushstring(v,"_call",-1);sq_newclosure(v,random_rand,0);sq_newslot(v,-3,SQFalse);
        sq_resetobject(&random_class);sq_getstackobj(v,-1,&random_class);sq_addref(v,&random_class);sq_pop(v,1);random_ready=true;
    }
    sq_pushobject(v,random_class);sq_createinstance(v,-1);sq_remove(v,-2);
    sq_setinstanceup(v,-1,g);sq_setreleasehook(v,-1,random_release);return 1;
}
// fileparser_sq.avs: a Squirrel binding (a debug build) over game.exe's
// AVS::FileFormat::CSV, the table probe_plang::Table reconstructs. Open (00425230)
// parses the file from the mounts; a missing file returns no value.
struct CsvFile {probe_plang::Table table;int codepage=932;};
struct CsvRow {std::shared_ptr<CsvFile> csv;SQInteger row=0;};
static char csv_tag,csv_row_tag;
static HSQOBJECT csv_class,csv_row_class;static bool csv_ready=false;
static SQInteger csv_release(SQUserPointer p,SQInteger){delete (std::shared_ptr<CsvFile>*)p;return 0;}
static SQInteger csv_row_release(SQUserPointer p,SQInteger){delete (CsvRow*)p;return 0;}
static std::shared_ptr<CsvFile> csv_self(HSQUIRRELVM v){SQUserPointer p=nullptr;if(SQ_FAILED(sq_getinstanceup(v,1,&p,&csv_tag))||!p)return nullptr;return *(std::shared_ptr<CsvFile>*)p;}
static CsvRow *csv_row_self(HSQUIRRELVM v){SQUserPointer p=nullptr;if(SQ_FAILED(sq_getinstanceup(v,1,&p,&csv_row_tag)))return nullptr;return (CsvRow*)p;}
static SQInteger csv_get(HSQUIRRELVM v){            // 0fa31c20: get(column, row)
    auto c=csv_self(v);if(!c)return sq_throwerror(v,"invalid instance");
    if(sq_gettop(v)!=3)return sq_throwerror(v,"invalid arguments");
    SQInteger col=-1,row=-1;sq_getinteger(v,2,&col);sq_getinteger(v,3,&row);
    const char *text=c->table.get((int)col,(int)row);if(!text)return 0;
    sq_pushstring(v,text,-1);return 1;
}
static SQInteger csv_set(HSQUIRRELVM v){            // 0fa33350: set(column, row, text)
    auto c=csv_self(v);if(!c)return sq_throwerror(v,"invalid instance");
    if(sq_gettop(v)!=4)return sq_throwerror(v,"invalid arguments");
    SQInteger col=-1,row=-1;const SQChar *text=nullptr;sq_getinteger(v,2,&col);sq_getinteger(v,3,&row);sq_getstring(v,4,&text);
    c->table.set((int)col,(int)row,text);return 0;
}
static SQInteger csv_meta_get(HSQUIRRELVM v){       // 0fa32b20: row, column, codepage, or a row object
    auto c=csv_self(v);if(!c)return sq_throwerror(v,"invalid instance");
    const SQChar *key="";sq_getstring(v,2,&key);
    std::string k=key?key:"";
    if(k=="row"){sq_pushinteger(v,c->table.row_count());return 1;}
    if(k=="column"){sq_pushinteger(v,c->table.columns());return 1;}
    if(k=="codepage"){
        if(c->codepage!=65001)return sq_throwerror(v,"csv.codepage without a UTF-8 BOM (encoding detection) is not implemented");
        sq_pushinteger(v,c->codepage);return 1;
    }
    SQInteger index=0;
    if(!k.empty() || SQ_FAILED(sq_getinteger(v,2,&index)))return sq_throwerror(v,("the index \""+k+"\" is not found.").c_str());
    if(!csv_ready)return sq_throwerror(v,"csv classes are not ready");
    sq_pushobject(v,csv_row_class);sq_createinstance(v,-1);sq_remove(v,-2);
    sq_setinstanceup(v,-1,new CsvRow{c,index});sq_setreleasehook(v,-1,csv_row_release);return 1;
}
static SQInteger csv_next(HSQUIRRELVM v){           // 0fa33080: rows 0..row-1
    auto c=csv_self(v);if(!c)return sq_throwerror(v,"invalid instance");
    if(sq_gettype(v,2)==OT_NULL){sq_pushinteger(v,0);return 1;}
    SQInteger i=0;sq_getinteger(v,2,&i);++i;
    if(i<c->table.row_count()){sq_pushinteger(v,i);return 1;}
    return 0;
}
static SQInteger csv_row_next(HSQUIRRELVM v){       // 0fa33e70: columns 0..column-2
    auto *r=csv_row_self(v);if(!r)return sq_throwerror(v,"invalid instance");
    if(sq_gettype(v,2)==OT_NULL){sq_pushinteger(v,0);return 1;}
    SQInteger i=0;sq_getinteger(v,2,&i);++i;
    if(i<r->csv->table.columns()-1){sq_pushinteger(v,i);return 1;}
    return 0;
}
static SQInteger csv_row_get(HSQUIRRELVM v){        // 0fa33bc0
    auto *r=csv_row_self(v);if(!r)return sq_throwerror(v,"invalid instance");
    if(sq_gettop(v)!=2)return sq_throwerror(v,"invalid arguments");
    SQInteger col=-1;if(SQ_FAILED(sq_getinteger(v,2,&col)))return 0;
    if(col<0 || col>=r->csv->table.columns())return sq_throwerror(v,"invalid arguments");
    const char *text=r->csv->table.get((int)col,(int)r->row);if(!text)return 0;
    sq_pushstring(v,text,-1);return 1;
}
static SQInteger csv_edit_unimplemented(HSQUIRRELVM v){return sq_throwerror(v,"csv row/column/cell editing is not implemented");}
static SQInteger fileparser_opencsv(HSQUIRRELVM v){ // 0fa31410
    if(sq_gettop(v)!=2)return sq_throwerror(v,"invalid arguments");
    const SQChar *path=nullptr;sq_getstring(v,2,&path);
    auto c=std::make_shared<CsvFile>();
    if(path && *path){
        std::vector<char> bytes;if(!probe_plang::loader() || !probe_plang::loader()(path,bytes))return 0;
        if(bytes.size()>=3 && (unsigned char)bytes[0]==0xef && (unsigned char)bytes[1]==0xbb && (unsigned char)bytes[2]==0xbf)c->codepage=65001;
        c->table=probe_plang::Table::parse(bytes);
    }
    if(!csv_ready){
        sq_newclass(v,SQFalse);sq_settypetag(v,-1,&csv_tag);
        for(auto m:std::initializer_list<std::pair<const char*,SQFUNCTION>>{{"_nexti",csv_next},{"get",csv_get},{"set",csv_set},{"_get",csv_meta_get},
            {"insert_row",csv_edit_unimplemented},{"delete_row",csv_edit_unimplemented},{"swap_row",csv_edit_unimplemented},{"insert_column",csv_edit_unimplemented},
            {"delete_column",csv_edit_unimplemented},{"insert_cell",csv_edit_unimplemented},{"delete_cell",csv_edit_unimplemented}}){
            sq_pushstring(v,m.first,-1);sq_newclosure(v,m.second,0);sq_newslot(v,-3,SQFalse);}
        sq_resetobject(&csv_class);sq_getstackobj(v,-1,&csv_class);sq_addref(v,&csv_class);sq_pop(v,1);
        sq_newclass(v,SQFalse);sq_settypetag(v,-1,&csv_row_tag);
        sq_pushstring(v,"_nexti",-1);sq_newclosure(v,csv_row_next,0);sq_newslot(v,-3,SQFalse);
        sq_pushstring(v,"_get",-1);sq_newclosure(v,csv_row_get,0);sq_newslot(v,-3,SQFalse);
        sq_resetobject(&csv_row_class);sq_getstackobj(v,-1,&csv_row_class);sq_addref(v,&csv_row_class);sq_pop(v,1);
        csv_ready=true;
    }
    sq_pushobject(v,csv_class);sq_createinstance(v,-1);sq_remove(v,-2);
    sq_setinstanceup(v,-1,new std::shared_ptr<CsvFile>(c));sq_setreleasehook(v,-1,csv_release);return 1;
}
struct ContactList {std::vector<uint32_t> ids;};
static char contact_list_tag;
static HSQOBJECT contact_list_class;static bool contact_list_ready=false;
static SQInteger contact_list_release(SQUserPointer p,SQInteger){delete (ContactList*)p;return 0;}
// _nexti/_get (01328ce0/01328e10) skip entities without a script object.
static SQInteger contact_next(HSQUIRRELVM v){
    SQUserPointer p=nullptr;if(SQ_FAILED(sq_getinstanceup(v,1,&p,&contact_list_tag))||!p)return sq_throwerror(v,"invalid instance");
    auto &list=*(ContactList*)p;if(list.ids.empty())return 0;
    SQInteger i=0;if(sq_gettype(v,2)!=OT_NULL){sq_getinteger(v,2,&i);++i;}
    HSQOBJECT o;for(;i<(SQInteger)list.ids.size();++i)if(host(v).space.script_object(list.ids[i],o)){sq_pushinteger(v,i);return 1;}
    return 0;
}
static SQInteger contact_get(HSQUIRRELVM v){
    SQUserPointer p=nullptr;if(SQ_FAILED(sq_getinstanceup(v,1,&p,&contact_list_tag))||!p)return sq_throwerror(v,"invalid instance");
    if(sq_gettop(v)!=2)return sq_throwerror(v,"invalid arguments");
    SQInteger i=-1;sq_getinteger(v,2,&i);if(i<0)return sq_throwerror(v,"invalid arguments");
    auto &list=*(ContactList*)p;HSQOBJECT o;
    for(;i<(SQInteger)list.ids.size();++i)if(host(v).space.script_object(list.ids[i],o)){sq_pushobject(v,o);return 1;}
    return 0;
}
static SQInteger space_contacts(HSQUIRRELVM v){
    SQInteger n=sq_gettop(v);if(n!=2&&n!=3)return sq_throwerror(v,"invalid arguments.");
    auto *list=new ContactList;for(auto *c:host(v).space.contact_list(space_arg(v,2,0),space_arg(v,3,-1)))list->ids.push_back(c?c->id:0);
    if(!contact_list_ready){
        sq_newclass(v,SQFalse);sq_settypetag(v,-1,&contact_list_tag);
        sq_pushstring(v,"_nexti",-1);sq_newclosure(v,contact_next,0);sq_newslot(v,-3,SQFalse);
        sq_pushstring(v,"_get",-1);sq_newclosure(v,contact_get,0);sq_newslot(v,-3,SQFalse);
        sq_resetobject(&contact_list_class);sq_getstackobj(v,-1,&contact_list_class);sq_addref(v,&contact_list_class);sq_pop(v,1);contact_list_ready=true;
    }
    sq_pushobject(v,contact_list_class);sq_createinstance(v,-1);sq_remove(v,-2);
    sq_setinstanceup(v,-1,list);sq_setreleasehook(v,-1,contact_list_release);return 1;
}
// 01328570: writes the pushed-back position to the entity and to obj.x/obj.y.
static SQInteger space_feedback(HSQUIRRELVM v){
    SQInteger n=sq_gettop(v);if(n!=2&&n!=3)return sq_throwerror(v,"invalid arguments.");
    uint32_t id=space_arg(v,2,0);auto *e=host(v).space.get(id);if(!e||!(e->flags&1))return 0;
    HSQOBJECT o;if(!host(v).space.script_object(id,o))return 0;
    int32_t x=0,y=0;host(v).space.feedback(id,space_arg(v,3,-1),x,y);host(v).space.move(id,x,y);
    SQInteger top=sq_gettop(v);sq_pushobject(v,o);
    sq_pushstring(v,"x",-1);sq_pushinteger(v,x);sq_set(v,-3);sq_pushstring(v,"y",-1);sq_pushinteger(v,y);sq_set(v,-3);
    sq_settop(v,top);return 0;
}
// 01328720: (h, distance, mask[, submask]) or (h, dirs, distance, mask, submask).
static SQInteger space_direction(HSQUIRRELVM v){
    SQInteger n=sq_gettop(v);if(n!=4&&n!=5&&n!=6)return sq_throwerror(v,"invalid arguments.");
    SQInteger i=3;uint32_t dirs=0xffffffffu;if(n==6){dirs=space_arg(v,3,-1);i=4;}
    int32_t distance=(int32_t)space_arg(v,i,1);uint32_t mask=space_arg(v,i+1,0),submask=(n==5||n==6)?space_arg(v,i+2,-1):0xffffffffu;
    sq_pushinteger(v,(SQInteger)host(v).space.direction_test(space_arg(v,2,0),dirs,distance,mask,submask));return 1;
}
static SQInteger space_offscreen(HSQUIRRELVM v){
    if(sq_gettop(v)!=3)return sq_throwerror(v,"invalid arguments");
    SQBool on=SQFalse;sq_getbool(v,3,&on);host(v).space.enable_offscreen(space_arg(v,2,0),on==SQTrue);
    sq_push(v,3);return 1;   // the native returns 1 without pushing: the last argument
}
static SQInteger space_shift_position(HSQUIRRELVM v) {
    if (sq_gettop(v) != 4) return sq_throwerror(v, "invalid arguments.");
    host(v).space.shift_position(space_arg(v, 2, 0), space_arg(v, 3, 0), space_arg(v, 4, 0));
    sq_push(v, 4);  // Native returns one result without pushing, exposing dy.
    return 1;
}
// TH175_MEMSTAT=N: every N rendered frames, where the host's memory is.
static unsigned memstat=getenv("TH175_MEMSTAT")?(unsigned)atoi(getenv("TH175_MEMSTAT")):0;
static void memory_report(unsigned frame){
    long pages=0,resident=0;if(FILE *f=fopen("/proc/self/statm","r")){if(fscanf(f,"%ld %ld",&pages,&resident)!=2)resident=0;fclose(f);}
#ifdef __GLIBC__
    struct mallinfo2 m=mallinfo2();size_t heap=m.uordblks+m.hblkhd;
#else
    size_t heap=0;
#endif
    size_t images=0,image_bytes=0;
#ifdef TH175_SDL
    for(auto *i:ProbeSDL::Image::live()){++images;image_bytes+=(size_t)i->width*i->height*4*(i->strip?i->frame_count():i->frames.size());}
#endif
    size_t sounds=0,decoded=0,pcm_bytes=0;
#ifdef TH175_SDL
    for(auto *s:probe_audio::Sound::live()){++sounds;if(!s->pcm.empty())++decoded;pcm_bytes+=s->pcm.capacity()*sizeof(float);}
#endif
    std::map<std::string,std::pair<size_t,size_t>> kinds;
    for(auto *m:RenderMetadata::live()){auto &k=kinds[m->kind];++k.first;k.second+=m->bytes.size();}
    printf("MEMSTAT frame=%u rss_mib=%.1f heap_mib=%.1f squirrel_mib=%.1f images=%zu image_mib=%.1f sounds=%zu decoded=%zu pcm_mib=%.1f objects=",frame,resident*4096.0/1048576,heap/1048576.0,::squirrel_bytes()/1048576.0,images,image_bytes/1048576.0,sounds,decoded,pcm_bytes/1048576.0);
    for(auto &k:kinds)printf("%s:%zu(%.1fMiB) ",k.first.c_str(),k.second.first,k.second.second/1048576.0);
    printf("\n");fflush(stdout);
}
static void memory_report_vm(HSQUIRRELVM v,unsigned frame){
    memory_report(frame);
    auto &t=th175_trace::state();
    printf("MEMSTAT2 frame=%u vspace_nodes=%zu vspace_alive=%zu gameobjects=%zu trace_ids=%zu trace_user_ids=%zu audio_queued_mib=%.1f\n",frame,host(v).space.node_count(),host(v).space.size(),host(v).objects.node_count(),t.ids.size(),t.user_ids.size(),
#ifdef TH175_SDL
        host(v).sdl?host(v).sdl->queued()/1048576.0:0.0
#else
        0.0
#endif
        );fflush(stdout);
}
static void close_vm(HSQUIRRELVM v){if(host(v).liquid_diagnostic){fclose(host(v).liquid_diagnostic);host(v).liquid_diagnostic=nullptr;}
#ifdef __EMSCRIPTEN__
    for(auto &key:host(v).pad_keys)if(sq_type(key)==OT_STRING)sq_release(v,&key);
#endif
    // With original seeds: how often other start bounds would have changed a barrier check.
    {auto &s=host(v).space;if(!s.seeds.empty())fprintf(stderr,"vspace fresh barrier checks %llu: zero bounds differ %llu, first bounds differ %llu; seeds used %zu of %zu%s\n",
        (unsigned long long)s.fresh_checks,(unsigned long long)s.fresh_zero_differs,(unsigned long long)s.fresh_real_differs,s.next_seed,s.seeds.size(),s.seeds_lost?" (lost sync)":"");}host(v).objects.close();host(v).space.close();host(v).cgs.clear(v);probe_plang::closing()=true;sq_close(v);}
#ifdef __EMSCRIPTEN__
static std::string browser_scene_label(HSQUIRRELVM v){
    SQInteger top=sq_gettop(v);std::string result;
    sq_pushroottable(v);sq_pushstring(v,"scene",-1);
    if(SQ_SUCCEEDED(sq_rawget(v,-2)) && sq_gettype(v,-1)==OT_TABLE){
        sq_pushstring(v,"current_label",-1);
        if(SQ_SUCCEEDED(sq_rawget(v,-2))){const SQChar *label=nullptr;if(SQ_SUCCEEDED(sq_getstring(v,-1,&label)) && label)result=label;}
    }
    sq_settop(v,top);return result;
}
EM_JS(void,browser_report,(unsigned frames,int vmstate,unsigned attempts,unsigned completed,unsigned canvases,unsigned resources,const char *scene),{
    // wasmHeapMiB: the size wasm memory has grown to (it never shrinks), i.e. the peak.
    Module['th175Status']={phase:frames?'running':'starting',frames,vmstate,attempts,completed,canvases,resources,scene:UTF8ToString(scene),wasmHeapMiB:Math.round(HEAP8.length/1048576)};
});
EM_JS(void,browser_error,(const char *message),{
    Module['th175Status']={...(Module['th175Status']||{}),phase:'failed',error:UTF8ToString(message)};
    if(Module['th175Audio'])Module['th175Audio'].hold(1);
});
struct BrowserSession {
    unsigned overloaded=0;
    double recent_tick_ms=0;
    bool ended=false;   // stepped by the replay player (th175_replay_step) and at its last frame
    std::unique_ptr<Host> host;HSQUIRRELVM vm;unsigned frames=0,limit;bool startup,script_only;double interval=0;FrameClock clock;
    FILE *frame_hashes;   // --frame-hashes, numbered as the desktop loop numbers them
    std::vector<std::array<unsigned,3>> capture_ranges;std::string capture_dir;   // --capture-frames, --capture-dir
    BrowserSession(std::unique_ptr<Host> owner,HSQUIRRELVM v,unsigned count,bool from_startup,bool trace_scripts,FILE *hashes)
        :host(std::move(owner)),vm(v),limit(count),startup(from_startup),script_only(trace_scripts),frame_hashes(hashes){}
    ~BrowserSession(){if(frame_hashes)fclose(frame_hashes);}
};
// Set by the page (web/eagler/shell.mjs): the launcher's exit and "no music" setting.
static bool browser_paused=false;
static probe_audio::Mixer *browser_audio=nullptr;
static bool browser_bgm_muted=false;
// Sound effects through eagler-touhou's shared WebSfx output (AUDIO-07): a one-shot effect starts
// on Web Audio the moment the game plays it, instead of waiting in the worklet's per-tick queue
// (tools/probe_web_audio.hpp). The mixer still steps the voice, as scripts read it, and only leaves
// it out of its sum (Voice::external). Effects that loop or repeat stay in the mix (WebSfx loops a
// whole buffer only), and so does everything while the page has no Web Audio yet.
namespace web_effects {
#ifdef TH175_WEB_SFX
namespace web_sfx=eagler::audio::web_sfx;
// WebSfx names a voice by an address; the mixer's serial is what lasts for a voice.
inline const void *key(uint32_t serial){return reinterpret_cast<const void*>(static_cast<uintptr_t>(serial));}
static std::vector<uint32_t> live,ending;   // handed over and still in the mixer; ended there, maybe still sounding
static bool has(const probe_audio::Mixer &m,uint32_t serial){for(auto &v:m.voices())if(v.serial==serial)return true;return false;}
// Before the tick's mix: what the game stopped stops here too, and the effects it played start.
static void route(probe_audio::Mixer &mixer,float gain){
    for(size_t i=0;i<live.size();)if(has(mixer,live[i]))++i;else{web_sfx::erase(key(live[i]));live[i]=live.back();live.pop_back();}
    for(size_t i=0;i<ending.size();)if(web_sfx::playing(key(ending[i])))++i;else{web_sfx::erase(key(ending[i]));ending[i]=ending.back();ending.pop_back();}
    for(auto &v:mixer.voices()){
        const auto &s=*v.sound;
        if(v.external || s.type==4 || v.position!=0 || v.repeats!=1 || !s.complete || s.pcm.empty())continue;
        // Played once, a voice ends at the loop end if the sound has one (Mixer::mix).
        const size_t frames=std::min(s.pcm.size()/2,s.loop_end);
        if(!frames)continue;
        if(!web_sfx::upload(key(v.serial),s.pcm.data(),(unsigned)frames,2,48000))return;   // no Web Audio yet
        web_sfx::volume(key(v.serial),s.volume*gain);
        if(!web_sfx::play(key(v.serial))){web_sfx::erase(key(v.serial));continue;}
        v.external=true;live.push_back(v.serial);
    }
}
// After it: the effects the mixer finished play out on their own and are released afterwards.
static void after(const probe_audio::Mixer &mixer){
    for(size_t i=0;i<live.size();)if(has(mixer,live[i]))++i;else{ending.push_back(live[i]);live[i]=live.back();live.pop_back();}
}
static void hold(bool on){web_sfx::suspend(on);}
// A replay that ran ahead without sound: what was playing is dropped, as in the worklet.
static void clear(){web_sfx::clear();live.clear();ending.clear();}
#else
static void route(probe_audio::Mixer &,float){}
static void after(const probe_audio::Mixer &){}
static void hold(bool){}
static void clear(){}
#endif
}
static void sound_hold(bool on){probe_web_audio::hold(on);web_effects::hold(on);}
extern "C" EMSCRIPTEN_KEEPALIVE void th175_sfx_hold(int on){web_effects::hold(on!=0);}
extern "C" EMSCRIPTEN_KEEPALIVE void th175_sfx_clear(){web_effects::clear();}
extern "C" EMSCRIPTEN_KEEPALIVE void th175_pause(int on){browser_paused=on!=0;sound_hold(browser_paused);}
extern "C" EMSCRIPTEN_KEEPALIVE void th175_mute_bgm(int on){browser_bgm_muted=on!=0;if(browser_audio)browser_audio->bgm_muted=browser_bgm_muted;}
// The running session, for the launcher's replay player (below).
static BrowserSession *browser_current=nullptr;
// Where the browser loop's time goes, for development: Module._th175_perf(reset) publishes it
// as Module.th175Perf. A tick is one 60 Hz game frame, timed in four parts: script (input and
// the Squirrel frame), draw (the canvas queues to WebGL), audio (mix and queue) and present.
// "mips" counts the mip chains built in that time (ProbeGL::mip_stats, part of draw).
// Presents are timed twice: "presentsLate" when SDL_RenderPresent returns (the callback's start
// delay and the draw time included), "shownLate" by the display frame the present belongs to.
struct BrowserPerf {
    static constexpr int parts=4;
    unsigned calls=0,ticks=0,capped=0,per_call[5]={},long_ticks[4]={},late_presents[4]={},late_shown[2]={};
    double capped_ms=0,last_call=0,call_gap_max=0,last_present=0,present_gap_max=0,last_shown=0,shown_gap_max=0,sum[parts]={},max[parts]={};
    unsigned idle_calls=0;double idle_ms=0,idle_max=0;   // preloading textures and mip chains between frames
    void idle(double ms){++idle_calls;idle_ms+=ms;idle_max=std::max(idle_max,ms);}
    struct Slow{unsigned frame;double part[parts];std::string scene;double total()const{return part[0]+part[1]+part[2]+part[3];}};
    std::vector<Slow> worst;   // the slowest ticks, slowest first
    void present(double now,double frame){
        if(last_present){const double gap=now-last_present;present_gap_max=std::max(present_gap_max,gap);
            const double limits[4]={20,34,50,100};for(int i=0;i<4;++i)if(gap>limits[i])++late_presents[i];}
        last_present=now;
        if(last_shown){const double gap=frame-last_shown;shown_gap_max=std::max(shown_gap_max,gap);
            if(gap>20)++late_shown[0];if(gap>34)++late_shown[1];}
        last_shown=frame;
    }
    void tick(unsigned frame,const double (&part)[parts],HSQUIRRELVM v){
        ++ticks;double total=0;for(int i=0;i<parts;++i){sum[i]+=part[i];max[i]=std::max(max[i],part[i]);total+=part[i];}
        const double limits[4]={8,16.7,33,50};for(int i=0;i<4;++i)if(total>limits[i])++long_ticks[i];
        if(worst.size()<16 || total>worst.back().total()){
            Slow slow{frame,{part[0],part[1],part[2],part[3]},browser_scene_label(v)};
            worst.insert(std::upper_bound(worst.begin(),worst.end(),slow,[](const Slow &a,const Slow &b){return a.total()>b.total();}),std::move(slow));
            if(worst.size()>16)worst.pop_back();
        }
    }
};
static BrowserPerf browser_perf;
EM_JS(void,browser_perf_publish,(const char *json),{Module['th175Perf']=JSON.parse(UTF8ToString(json));});
// The refresh lock on or off (tools/frame_clock.hpp), to compare it with counting time.
extern "C" EMSCRIPTEN_KEEPALIVE void th175_frame_lock(int on){if(browser_current)browser_current->clock.set_lock(on!=0);}
extern "C" EMSCRIPTEN_KEEPALIVE void th175_perf(int reset){
    auto &p=browser_perf;std::string out;char buffer[256];
    auto add=[&](const char *format,auto... values){snprintf(buffer,sizeof buffer,format,values...);out+=buffer;};
    const double n=p.ticks?p.ticks:1;
    add("{\"calls\":%u,\"ticks\":%u,\"perCall\":[%u,%u,%u,%u,%u],\"capped\":%u,\"cappedMs\":%.1f,\"callGapMax\":%.1f,",
        p.calls,p.ticks,p.per_call[0],p.per_call[1],p.per_call[2],p.per_call[3],p.per_call[4],p.capped,p.capped_ms,p.call_gap_max);
    add("\"presentGapMax\":%.1f,\"presentsLate\":{\"20\":%u,\"34\":%u,\"50\":%u,\"100\":%u},",p.present_gap_max,p.late_presents[0],p.late_presents[1],p.late_presents[2],p.late_presents[3]);
    add("\"shownGapMax\":%.1f,\"shownLate\":{\"20\":%u,\"34\":%u},",p.shown_gap_max,p.late_shown[0],p.late_shown[1]);
    add("\"ticksOver\":{\"8\":%u,\"16.7\":%u,\"33\":%u,\"50\":%u},",p.long_ticks[0],p.long_ticks[1],p.long_ticks[2],p.long_ticks[3]);
    add("\"meanMs\":{\"script\":%.2f,\"draw\":%.2f,\"audio\":%.2f,\"present\":%.2f},",p.sum[0]/n,p.sum[1]/n,p.sum[2]/n,p.sum[3]/n);
    add("\"maxMs\":{\"script\":%.1f,\"draw\":%.1f,\"audio\":%.1f,\"present\":%.1f},",p.max[0],p.max[1],p.max[2],p.max[3]);
    const auto &mips=ProbeGL::mip_stats;
    add("\"mips\":{\"count\":%u,\"ms\":%.1f,\"maxMs\":%.1f,\"maxSize\":[%d,%d],",mips.count,mips.ms,mips.max_ms,mips.max_w,mips.max_h);
    add("\"reused\":%u,\"ahead\":%u,\"aheadMs\":%.1f},",mips.reused,mips.ahead,mips.ahead_ms);
    add("\"idle\":{\"calls\":%u,\"ms\":%.1f,\"maxMs\":%.1f},",p.idle_calls,p.idle_ms,p.idle_max);
    // The frame clock's refresh lock (tools/frame_clock.hpp): refreshes per tick, 0 when counting time.
    if(browser_current)add("\"refreshLock\":%d,\"refreshMs\":%.3f,",browser_current->clock.per_step,browser_current->clock.period);
    out+="\"worst\":[";
    for(size_t i=0;i<p.worst.size();++i){auto &s=p.worst[i];
        add("%s{\"frame\":%u,\"script\":%.1f,\"draw\":%.1f,\"audio\":%.1f,\"present\":%.1f,\"scene\":\"",i?",":"",s.frame,s.part[0],s.part[1],s.part[2],s.part[3]);
        for(char c:s.scene)if(c!='"' && c!='\\' && (unsigned char)c>=32)out+=c;
        out+="\"}";}
    out+="]}";
    browser_perf_publish(out.c_str());
    if(reset){p=BrowserPerf();ProbeGL::mip_stats={};}
}
static void browser_frame(void *argument){
    auto &session=*(BrowserSession*)argument;auto &h=*session.host;auto v=session.vm;
    // SDL's renderer starts with vsync off, which SDL turns into a setTimeout(0) main loop at its
    // first event pump: frames would reach the page at any point of the display's refresh.
    // Keep the loop on requestAnimationFrame.
    {int mode=0,value=0;emscripten_get_main_loop_timing(&mode,&value);if(mode!=EM_TIMING_RAF || value!=1)emscripten_set_main_loop_timing(EM_TIMING_RAF,1);}
    // The 60 Hz game clock and its slack (tools/frame_clock.hpp).
    constexpr int max_ticks=FrameClock::max_ticks;
    constexpr double slack=FrameClock::slack;
    // Ticks are counted on the display frame's own time: the requestAnimationFrame timestamp,
    // which document.timeline reports during the frame. Callbacks start 0.5–7 ms after it and
    // that delay changes from frame to frame (in the pane at 120 Hz by 4.3 ms or more in 6% of
    // frames), enough to move a tick by one refresh: frames shown 8 and 25 ms apart (notes/31).
    // Work budgets inside this callback still count from its start.
    const double step=1000.0/60.0,start=emscripten_get_now();
    const double frame_time=EM_ASM_DOUBLE({const t=document.timeline&&document.timeline.currentTime;return typeof t==='number'?t:-1;});
    const double now=frame_time>=0 && frame_time<=start && start-frame_time<50?frame_time:start;
    auto &clock=session.clock;
    const double gap=clock.last?now-clock.last:step;
    if(gap>0 && gap<100)session.interval=session.interval?session.interval*0.9+gap*0.1:gap;
    const double owed=clock.advance(now);
    if(browser_audio!=&h.audio){browser_audio=&h.audio;h.audio.bgm_muted=browser_bgm_muted;}
    if(browser_paused || EM_ASM_INT({return document.hidden?1:0;})){clock.reset();return;}
    auto &perf=browser_perf;++perf.calls;
    if(perf.last_call)perf.call_gap_max=std::max(perf.call_gap_max,now-perf.last_call);
    perf.last_call=now;
    if(owed>max_ticks*step){++perf.capped;perf.capped_ms+=owed-max_ticks*step;}
    // Four ticks can hide an occasional hitch. When every callback exhausts
    // that allowance, drawing four pictures per present only adds latency.
    // Keep the fixed step, all updates, draws and the same debt cap.
    if(owed>=max_ticks*step)session.overloaded=std::min(3u,session.overloaded+1);
    else if(owed+slack<2*step)session.overloaded=0;
    // Avoid spending several display intervals inside one callback when
    // already close to the CPU budget. Carry the outstanding time forward
    // unchanged and allow a second update before the four-step debt cap.
    const bool busy=session.recent_tick_ms>step*0.62;
    const int batch_limit=busy && owed<2.5*step ? 1 : (busy || session.overloaded>=3 ? 2 : max_ticks);
    int ran=0;
    try{
      // Keep game time at 60 Hz across display refresh rates and RAF jitter.
      // Bound catch-up after browser suspension instead of replaying lost minutes.
      bool drew=false,stopped=false;
      for(int ticks=0;ticks<batch_limit && clock.due();++ticks){
        double part[BrowserPerf::parts]={},mark=emscripten_get_now();
        auto lap=[&](int index){const double t=emscripten_get_now();part[index]+=t-mark;mark=t;};
        clock.take();
        if(session.script_only) {
            // Drain the same canvas queues and release the same resource leases
            // while omitting WebGL drawing in this script-only measurement.
            h.composition.flush([](auto &, const auto &){});
        } else {
            h.composition.flush(*h.sdl);
            drew=true;
            // The picture of this tick, read before it is submitted (the drawing buffer is
            // not kept after a present): the trace frame whose commands it drew, as on the desktop.
            if(session.frame_hashes && session.frames>=1)fprintf(session.frame_hashes,"%u %s\n",session.frames,h.sdl->frame_hash().c_str());
            const unsigned rendered=session.frames+1;
            if(!session.capture_dir.empty())for(auto &r:session.capture_ranges)if(rendered>=r[0]&&rendered<=r[1]&&(rendered-r[0])%r[2]==0){
                char leaf[32];snprintf(leaf,sizeof leaf,"/frame-%06u.png",rendered);h.sdl->capture(session.capture_dir+leaf);break;}
        }
        lap(1);
        web_effects::route(h.audio,h.sdl->volume());
        if(h.sdl->worklet())probe_web_audio::tick(h.audio);else h.sdl->queue_audio(h.audio.mix(800));
        web_effects::after(h.audio);
        lap(2);
        // Submit after the final draw, before the next script can resize the window.
        if(drew && (!clock.due() || ticks+1==batch_limit)){h.sdl->present();drew=false;lap(3);perf.present(mark,now);}
        ++session.frames;
        const auto &trace = th175_trace::state();
        if(session.frames<session.limit) {
            // The frame count also numbers --record-input's lines, as on the desktop.
            if(trace.on || trace.replay || h.input_log.file) th175_trace::begin_frame();
            if(trace.on) write_engine_globals(v);
            if(session.startup && session.frames==1){msvc_holdrand=1;h.ripple_shared.seed=1;}
            update_input(v);
        }
        browser_report(session.frames,sq_getvmstate(v),h.attempts,h.completed,h.canvases,h.resources,browser_scene_label(v).c_str());
        if(h.sdl->quit() || session.frames>=session.limit){stopped=true;break;}
        if(SQ_FAILED(sq_wakeupvm(v,SQFalse,SQFalse,SQTrue,SQFalse))){sq_getlasterror(v);const SQChar *error=nullptr;sq_getstring(v,-1,&error);throw std::runtime_error(error?error:"Squirrel frame failed");}
        if(sq_getvmstate(v)!=SQ_VMSTATE_SUSPENDED)throw std::runtime_error("game main returned before the frame boundary");
        lap(0);perf.tick(session.frames,part,v);++ran;
      }
      ++perf.per_call[ran];
      if(ran){
          const double cost=std::min(2*step,(emscripten_get_now()-start)/ran);
          session.recent_tick_ms+=(cost-session.recent_tick_ms)*0.125;
      }
      // An early stop may leave the final image waiting for submission.
      if(drew){h.sdl->present();perf.present(emscripten_get_now(),now);}
      // At most one upload between batches. A draw that gets there first
      // prepares its own strip, so no sprite has to wait for an idle frame.
      if(!stopped && ran==1 && !session.script_only && !h.sdl->pending_strips.empty() &&
         emscripten_get_now()-start<step*0.4)h.sdl->warm_strip();
      else if(!stopped && ran==1 && clock.remaining<step && emscripten_get_now()-start<step*0.56)
          h.audio.read_ahead();
      // Then, until a quarter of the display interval is left: textures for pixels the page
      // decoded ahead, and the mip chains shaders will read later (notes/31).
      if(!stopped && ran<=1 && !clock.due() && !session.script_only){
          const double started=emscripten_get_now(),deadline=start+std::clamp(session.interval,4.0,step)*0.75;
          if(started<deadline){
              bool worked=h.sdl->preload(deadline);
              const double left=deadline-emscripten_get_now();
              if(left>0.25)worked|=ProbeGL::mip_idle(left);
              if(worked)perf.idle(emscripten_get_now()-started);
          }
      }
      if(stopped){
          emscripten_cancel_main_loop();
          th175_trace::finish();
          sound_hold(true);
          EM_ASM({Module['th175Status'].phase='stopped';});
          if(browser_current==&session)browser_current=nullptr;
          close_vm(v);delete &session;
      }
    }catch(const std::exception &e){
        fprintf(stderr,"WEB_FRAME_ERROR %s\n",e.what());
        emscripten_cancel_main_loop();
        th175_trace::finish();
        browser_error(e.what());
        if(browser_current==&session)browser_current=nullptr;
        close_vm(v);delete &session;
    }
}
// The launcher's replay player (eagler-touhou common/browser/local-replay.mjs through
// web/eagler-shell.mjs) runs a --play session in its own instance of this program and paces it
// itself: th175_replay_hold takes the session off requestAnimationFrame, then each
// th175_replay_step is one 60 Hz tick of browser_frame, in the same order (draw the last frame's
// canvas queues, audio, present, input, the Squirrel frame). Seeking runs ticks without drawing:
// the canvas queues are drained as in the script-only runs, whose traces match the drawn ones
// (notes/22), so the game plays the same. Without audio the mixer still steps every voice and
// nothing is sent to the output. At the replay's last frame the session stays, holding its picture,
// until th175_replay_close.
extern "C" EMSCRIPTEN_KEEPALIVE int th175_replay_hold(){
    if(!browser_current)return 0;
    emscripten_cancel_main_loop();
    return 1;
}
extern "C" EMSCRIPTEN_KEEPALIVE int th175_replay_step(int render,int audio){
    BrowserSession *current=browser_current;if(!current || current->ended)return 0;
    auto &session=*current;auto &h=*session.host;auto v=session.vm;
    if(browser_audio!=&h.audio){browser_audio=&h.audio;h.audio.bgm_muted=browser_bgm_muted;}
    try{
        if(render)h.composition.flush(*h.sdl);
        else h.composition.flush([](auto &, const auto &){});
        if(!audio){h.audio.mix(800,h.sdl->worklet());h.audio.stopped.clear();}
        else{
            web_effects::route(h.audio,h.sdl->volume());
            if(h.sdl->worklet())probe_web_audio::tick(h.audio);
            else h.sdl->queue_audio(h.audio.mix(800));
        }
        web_effects::after(h.audio);
        if(render)h.sdl->present();
        ++session.frames;
        const auto &trace = th175_trace::state();
        if(session.frames<session.limit) {
            if(trace.on || trace.replay || h.input_log.file) th175_trace::begin_frame();
            if(trace.on) write_engine_globals(v);
            if(session.startup && session.frames==1){msvc_holdrand=1;h.ripple_shared.seed=1;}
            update_input(v);
        }
        browser_report(session.frames,sq_getvmstate(v),h.attempts,h.completed,h.canvases,h.resources,browser_scene_label(v).c_str());
        if(h.sdl->quit() || session.frames>=session.limit){session.ended=true;return 1;}
        if(SQ_FAILED(sq_wakeupvm(v,SQFalse,SQFalse,SQTrue,SQFalse))){sq_getlasterror(v);const SQChar *error=nullptr;sq_getstring(v,-1,&error);throw std::runtime_error(error?error:"Squirrel frame failed");}
        if(sq_getvmstate(v)!=SQ_VMSTATE_SUSPENDED)throw std::runtime_error("game main returned before the frame boundary");
        return 1;
    }catch(const std::exception &e){
        fprintf(stderr,"WEB_FRAME_ERROR %s\n",e.what());
        browser_error(e.what());
        session.ended=true;
        return 0;
    }
}
// Ticks run, the replay's frames, and whether it has reached them.
extern "C" EMSCRIPTEN_KEEPALIVE unsigned th175_replay_frame(){return browser_current?browser_current->frames:0;}
extern "C" EMSCRIPTEN_KEEPALIVE unsigned th175_replay_total(){return browser_current?browser_current->limit:0;}
extern "C" EMSCRIPTEN_KEEPALIVE int th175_replay_ended(){return !browser_current || browser_current->ended;}
// Ends the session and SDL (its window's event handlers), so the page can drop this instance.
extern "C" EMSCRIPTEN_KEEPALIVE void th175_replay_close(){
    BrowserSession *current=browser_current;if(!current)return;
    browser_current=nullptr;
    emscripten_cancel_main_loop();
    th175_trace::finish();
    sound_hold(true);
    auto v=current->vm;
    close_vm(v);delete current;
}
#endif
int main(int argc,char **argv) {
    if(argc<2){fprintf(stderr,"usage: entry_probe mount.tsv [entry] [--bare|--metadata|--sdl]\n");return 2;}
    if(sizeof(SQInteger)!=4 || sizeof(SQFloat)!=4 || sizeof(SQChar)!=1)return 2;
    // --play REPLAY: a replay of the original (.th175r), played as th175rec.exe plays it
    // (probe_replay.hpp). It runs in the oracle configuration, with or without --trace.
    const char *play_path=nullptr;
    for(int i=3;i+1<argc;++i)if(!strcmp(argv[i],"--play"))play_path=argv[i+1];
    if(play_path){
        for(int i=3;i<argc;++i)if(!strcmp(argv[i],"--replay")||!strcmp(argv[i],"--vspace-memory")){fprintf(stderr,"--play replaces %s\n",argv[i]);return 2;}
        std::string error;
        if(!th175_replay::load(play_path,error)){fprintf(stderr,"REPLAY_ERROR %s: %s\n",play_path,error.c_str());return 2;}
    }
    if(!th175_trace::configure(argc,argv)){th175_trace::finish();return 1;}
    if(play_path)th175_trace::state().on=true;   // traced natives (pins, streams) without a trace file
    std::unique_ptr<Host> owned_host(new Host);Host &h=*owned_host;std::ifstream mounts(argv[1]);if(!mounts)return 2;
    std::string line;
    while(std::getline(mounts,line)) {
        size_t tab=line.find('\t');if(tab==std::string::npos)return 2;
        uint32_t hash=(uint32_t)strtoul(line.substr(0,tab).c_str(),nullptr,16);
        h.files[hash]=line.substr(tab+1);
    }
    HSQUIRRELVM v=sq_open(4096);sq_setforeignptr(v,&h);sq_setsharedforeignptr(v,&h);h.objects.initialize(v);h.space.initialize(v);sq_setprintfunc(v,output,output);
    sqstd_seterrorhandlers(v);sq_pushroottable(v);
    sqstd_register_mathlib(v);sqstd_register_stringlib(v);sq_pop(v,1);register_crt_math(v);register_msvc_rand(v);
    bool bare=false,metadata=false,invoke_main=false,startup=false,sdl=false,show_window=false,canvas_flush=false;
#ifdef __EMSCRIPTEN__
    bool oracle_script_only=false;
#endif
    std::string selftest_png,selftest_wav,canvas_capture,capture_dir;
    // --capture-frames "a-b/step,c" --capture-dir DIR: frame-NNNNNN.png of each rendered frame in the set
    // (the recorder's TH175REC_CAPTURE syntax; tools/capture_image.py compares them).
    std::vector<std::array<unsigned,3>> capture_ranges;
    auto capture_wanted=[&](unsigned f){for(auto &r:capture_ranges)if(f>=r[0]&&f<=r[1]&&(f-r[0])%r[2]==0)return true;return false;};
    unsigned frame_limit=0,capture_frame=0;std::string trace_prefix;std::vector<unsigned> trace_frames;
    FILE *frame_hashes=nullptr;
    for(int i=3;i<argc;++i) {
        std::string option=argv[i];
        if(option=="--bare")bare=true;
        else if(option=="--metadata")metadata=true;
        else if(option=="--invoke-main")invoke_main=true;
        else if(option=="--startup")startup=true;
        else if(option=="--sdl")sdl=true;
        else if(option=="--canvas-flush")canvas_flush=true;
        else if(option=="--canvas-capture" && i+1<argc){canvas_capture=argv[++i];canvas_flush=true;}
        else if(option=="--show-window")show_window=true;
        // The original's resolution (game config win32.gameapp.resolution_x/y): the
        // back buffer and composition's screen. Default: 1920x1080 for oracle runs
        // (the recorder's), 1280x720 otherwise.
        else if(option=="--resolution" && i+1<argc){unsigned w=0,hh=0;if(sscanf(argv[++i],"%ux%u",&w,&hh)!=2||!w||!hh||w>8192||hh>8192){fprintf(stderr,"--resolution WxH\n");return 2;}h.resolution={{(int)w,(int)hh}};}
#ifdef __EMSCRIPTEN__
        else if(option=="--oracle-script-only")oracle_script_only=true;
#endif
        // --trace-frame N PREFIX writes PREFIX-i.png; N1,N2,... PREFIX writes PREFIX-N-i.png for each frame.
        else if(option=="--trace-frame" && i+2<argc){std::string list=argv[++i];trace_prefix=argv[++i];
            for(size_t at=0;at<=list.size();){size_t comma=list.find(',',at);if(comma==std::string::npos)comma=list.size();
                if(comma>at)trace_frames.push_back((unsigned)std::stoul(list.substr(at,comma-at)));at=comma+1;}}
        else if(option=="--capture-frame" && i+1<argc)capture_frame=(unsigned)std::stoul(argv[++i]);
        else if(option=="--capture-dir" && i+1<argc)capture_dir=argv[++i];
        // --frame-hashes FILE: "<frame> <hash>" for every rendered frame, the frame being the
        // trace frame whose commands it drew (rendered frame - 1), as the recorder's
        // --frame-hashes under --render-sync writes them (tools/frame_hashes.py).
        else if(option=="--frame-hashes" && i+1<argc){frame_hashes=fopen(argv[++i],"w");
            if(!frame_hashes){fprintf(stderr,"cannot write %s\n",argv[i]);close_vm(v);return 2;}}
#ifdef TH175_SDL
        else if(option=="--autoplay" && i+1<argc)h.autoplay_path=argv[++i];
        else if(option=="--record-input" && i+1<argc){std::string path=argv[++i];h.input_log.file=fopen(path.c_str(),"w");th175_trace::state().live_spectrum=true;
            if(!h.input_log.file){fprintf(stderr,"cannot write input log %s\n",path.c_str());close_vm(v);return 2;}
            fprintf(h.input_log.file,"# th175 host input: <frame> <key> <hold>, frames as tools/run_recorder.py --input counts them\n");}
#endif
        else if(option=="--capture-frames" && i+1<argc){
            std::string spec=argv[++i];size_t at=0;
            while(at<spec.size()){
                size_t end=spec.find(',',at);if(end==std::string::npos)end=spec.size();
                std::string part=spec.substr(at,end-at);unsigned a=0,b=0,step=1;
                size_t dash=part.find('-'),slash=part.find('/');
                a=(unsigned)std::stoul(part.substr(0,std::min(dash,slash)));b=a;
                if(dash!=std::string::npos)b=(unsigned)std::stoul(part.substr(dash+1,slash==std::string::npos?std::string::npos:slash-dash-1));
                if(slash!=std::string::npos)step=(unsigned)std::stoul(part.substr(slash+1));
                if(a&&b>=a&&step)capture_ranges.push_back({a,b,step});
                at=end+1;
            }
        }
        else if(option=="--frames" && i+1<argc)frame_limit=(unsigned)std::stoul(argv[++i]);
        else if(option=="--shader-map" && i+1<argc) {
            std::ifstream shader_map(argv[++i]);if(!shader_map){fprintf(stderr,"cannot open shader cache map\n");close_vm(v);return 2;}
            std::string row;while(std::getline(shader_map,row)){size_t tab=row.rfind('\t');if(tab==std::string::npos){close_vm(v);return 2;}h.shaders[row.substr(0,tab)]=row.substr(tab+1);}
        }
        else if(option=="--backend-test" && i+2<argc){selftest_png=argv[++i];selftest_wav=argv[++i];}
        else if(option=="--user-data" && i+1<argc)h.user_data=argv[++i];
        else if((option=="--trace" || option=="--replay") && i+1<argc)++i;   // handled by th175_trace::configure
        else if(option=="--play" && i+1<argc){++i;startup=true;}            // loaded before the VM exists
        else if(option=="--no-liquid-streams")th175_trace::state().use_liquid_streams=false;
        else if(option=="--vspace-memory" && i+1<argc){
            // Recorder vspace-memory.bin: bounds the original's new entities started with.
            FILE *f=fopen(argv[++i],"rb");char magic[8]={};uint32_t r[12];
            if(!f||fread(magic,8,1,f)!=1||memcmp(magic,"THVSP001",8)){fprintf(stderr,"cannot read vspace memory log\n");if(f)fclose(f);close_vm(v);return 2;}
            while(fread(r,sizeof r,1,f)==1)if(r[0]=='A')h.space.seeds.push_back({r[1],{{(int32_t)r[3],(int32_t)r[4],(int32_t)r[5],(int32_t)r[6]}}});
            fclose(f);h.space.current_frame=[]{return (uint32_t)th175_trace::state().frame;};
            // Frame numbers only line up with the recording in the oracle configuration.
            if(!th175_trace::state().on){fprintf(stderr,"--vspace-memory needs --trace\n");close_vm(v);return 2;}
        }
        else if(option=="--liquid-diagnostic" && i+2<argc){h.liquid_diagnostic=fopen(argv[++i],"wb");h.liquid_diagnostic_from=(unsigned)std::stoul(argv[++i]);
            if(!h.liquid_diagnostic){fprintf(stderr,"cannot write liquid diagnostic\n");close_vm(v);return 2;}fwrite("THLIQ001",8,1,h.liquid_diagnostic);}
        else {fprintf(stderr,"unknown option: %s\n",argv[i]);close_vm(v);return 2;}
    }
    if(play_path){
        const auto &rp=th175_replay::loaded();auto &tr=th175_trace::state();
        if(!frame_limit)frame_limit=rp.frames;
        // New entities start with the bounds they had in the original (notes/24, VBND).
        if(rp.has_vbnd){
            for(const auto &b:rp.vbnd)h.space.seeds.push_back({b.frame,{{b.bounds[0],b.bounds[1],b.bounds[2],b.bounds[3]}}});
            h.space.current_frame=[]{return (uint32_t)th175_trace::state().frame;};
        }
        // The starting saves go to <user-data>/playback, as the replay mod's replays\playback\:
        // the player's own saves are never read or written.
        if(h.user_data.empty()){fprintf(stderr,"--play needs --user-data\n");close_vm(v);return 2;}
        std::string playback=h.user_data+"/playback";
        if(mkdir(playback.c_str(),0700)!=0 && errno!=EEXIST){fprintf(stderr,"cannot create %s\n",playback.c_str());close_vm(v);return 2;}
        try{
            for(const auto &sv:rp.saves){
                if(sv.name.find('/')!=std::string::npos||sv.name.find('\\')!=std::string::npos||sv.name.empty()||sv.name[0]=='.')throw std::runtime_error("invalid save name "+sv.name);
                std::string path=playback+"/"+sv.name;
                if(unlink(path.c_str())!=0 && errno!=ENOENT)throw std::runtime_error("cannot clear "+path);
                if(!sv.absent)write_save_file(playback,sv.name,sv.data);
            }
        }catch(const std::exception &e){fprintf(stderr,"REPLAY_ERROR %s\n",e.what());close_vm(v);return 2;}
        h.user_data=playback;
        size_t pad_frames=0;for(const auto &f:tr.pad_frames)pad_frames+=f.size();
        unsigned long long values=0;for(const auto &st:tr.streams)values+=st.second.bits.size();
        printf("REPLAY %s format=%u recorder=%u frames=%u pins=%#x flags=%#x keys=%zu exact_keys=%u pad_frames=%zu controllers=%zu streams=%zu values=%llu bounds=%zu sync=%zu playing=%u\n",
            play_path,rp.format,rp.recorder,rp.frames,rp.pins,rp.flags,tr.keys.size(),tr.key_queries.total,pad_frames,tr.di_devices.size(),tr.streams.size(),values,rp.vbnd.size(),rp.sync.size(),frame_limit);
        for(const auto &g:rp.game)printf("REPLAY_GAME %s %llu %s\n",g.name.c_str(),(unsigned long long)g.size,th175_replay::hex(g.sha256,32).c_str());
        fflush(stdout);
    }
#ifdef __EMSCRIPTEN__
    if(oracle_script_only && (!startup || !frame_limit || !sdl || !th175_trace::state().on || !th175_trace::state().replay)){
        fprintf(stderr,"--oracle-script-only requires an SDL startup replay with trace and an explicit frame limit\n");
        th175_trace::finish();
        close_vm(v);
        return 2;
    }
#endif
#ifdef TH175_SDL
    if(sdl) {
        h.sdl.reset(new ProbeSDL);
        try {h.sdl->init(show_window);
            // Native font_ft loads the mounted default face before scripts run.
            auto font=h.files.find(hash_path("data/font/default.fnt"));
            if(font!=h.files.end()){
                std::vector<char> bytes;if(!read_mounted(font->second,bytes))throw std::runtime_error("cannot read default font resource");
                h.fonts.add("_default",bytes);printf("FONT loaded mounted default bytes=%u\n",(unsigned)bytes.size());
            }
            if(!selftest_png.empty()){h.sdl->selftest(selftest_png,selftest_wav);close_vm(v);return 0;}
#ifdef __EMSCRIPTEN__
            // Images the stock shaders read with a mip chain long after loading them: the title
            // logos, hundreds of frames later, and the noise loaded at startup and read on entering
            // a stage. Their chains are worked out between frames (notes/31). Any other chain is
            // kept per file once a shader has needed it.
            for(const char *path:{"data/resource/title/logo_01.png","data/resource/title/logo_02.png","data/resource/noise_512x512.png"})
                ProbeGL::mip_hints.insert(hash_path(path));
#endif
        } catch(const std::exception &e){fprintf(stderr,"BACKEND_ERROR %s\n",e.what());close_vm(v);return 2;}
        reg(v,"_composition_create_pixelshader",create_pixelshader);reg(v,"_composition_set_shader",set_default_shader);
        reg(v,"_composition_set_font_shader",set_font_shader);reg(v,"_plang_set_pixelshader",set_balloon_shader);
        reg(v,"_dynamictexture_create_ripple",create_ripple);
        reg(v,"_tilemap_restorefile",tile_restore);reg(v,"_tilemap_destroy",tile_destroy);reg(v,"_tilemap_set_activearea",tile_activearea);
        reg(v,"_composition_create_sprite",create_sprite);reg(v,"_composition_create_textbox",create_textbox);reg(v,"_composition_addfont",add_font);
        register_liquid(v);reg(v,"_vspace_set_worldmetrics",vspace_metrics);reg(v,"_vspace_set_viewport",vspace_viewport);reg(v,"_composition_clear_delayloadstatus",clear_delayload);reg(v,"_composition_hold_resourcecache",hold_resourcecache);reg(v,"_composition_unhold_resourcecache",unhold_resourcecache);reg(v,"_composition_get_delayloadstatus",get_delayload);reg(v,"_composition_enable_frameset_combine",frameset_combine);
        reg(v,"_random_create_generator",random_create);reg(v,"_fileparser_opencsv",fileparser_opencsv);reg(v,"_input_clear",input_clear);reg(v,"_input_get_asyncstate",input_asyncstate);reg(v,"_input_assign",input_assign);reg(v,"_input_set_hold_maxframe",input_hold_max);reg(v,"_input_set_hold_groupmask",input_hold_group);reg(v,"_input_enable_hold",input_hold_enable);reg(v,"_input_wait_release",input_wait_release);reg(v,"_input_invalid_period",input_invalid_period);reg(v,"_input_get_activedevice",input_active);reg(v,"_input_getstate",input_getstate);reg(v,"_input_get_devicename",input_devicename);reg(v,"_input_get_char",input_get_char);
        sq_pushroottable(v);for(int pad=1;pad<=4;++pad){char name[8];snprintf(name,sizeof name,"_vpad%d",pad);sq_pushstring(v,name,-1);sq_newtable(v);for(int i=0;i<32;i++){sq_pushstring(v,pad_fields[i],-1);sq_pushinteger(v,0);sq_newslot(v,-3,SQFalse);}sq_newslot(v,-3,SQFalse);}
        sq_pushstring(v,"is_skipframe",-1);sq_pushbool(v,SQFalse);sq_newslot(v,-3,SQFalse);sq_pop(v,1);
        reg(v,"_audio_create",audio_create);reg(v,"_audio_play",audio_play);reg(v,"_audio_stop",audio_stop);reg(v,"_audio_set_volume",audio_volume);reg(v,"_audio_is_playing",audio_playing);reg(v,"_audio_get_position",audio_position);reg(v,"_audio_get_looptimes",audio_loops);reg(v,"_system_get_time",system_time);
        reg(v,"_audio_set_mastervolume",master_volume);reg(v,"_audio_enable_analyze",audio_enable_analyze);reg(v,"_audio_get_freqamount",audio_freqamount);reg(v,"_system_set_fullscreen",fullscreen);
        reg(v,"_system_enable_vsync",enable_vsync);reg(v,"_system_is_fullscreen",is_fullscreen);reg(v,"_system_get_systemmetrics",system_metrics);reg(v,"_system_set_clientrect",client_rect);
        reg(v,"_system_sleep",system_sleep);
        if(!h.resolution[0])h.resolution={{th175_trace::state().on?1920:1280,th175_trace::state().on?1080:720}};
        const int screen_w=h.resolution[0],screen_h=h.resolution[1];
        h.composition.screen_width=screen_w;h.composition.screen_height=screen_h;
        if(th175_trace::state().on)try{h.sdl->client_size(screen_w,screen_h);}catch(const std::exception &e){fprintf(stderr,"BACKEND_ERROR %s\n",e.what());close_vm(v);return 2;}
        sq_pushroottable(v);sq_pushstring(v,"_SCREEN_WIDTH",-1);sq_pushinteger(v,screen_w);sq_newslot(v,-3,SQFalse);
        sq_pushstring(v,"_SCREEN_HEIGHT",-1);sq_pushinteger(v,screen_h);sq_newslot(v,-3,SQFalse);
        sq_pushstring(v,"_CLIENT_WIDTH",-1);sq_pushinteger(v,1280);sq_newslot(v,-3,SQFalse);
        sq_pushstring(v,"_CLIENT_HEIGHT",-1);sq_pushinteger(v,720);sq_newslot(v,-3,SQFalse);sq_pop(v,1);
    }
#else
    if(sdl){fprintf(stderr,"SDL backend not compiled in\n");close_vm(v);return 2;}
#endif
    if(!bare){
        reg(v,"_copy_table",probe_copy_table);reg(v,"_gameobject_spawn",object_spawn);reg(v,"_gameobject_add_child",object_add_child);reg(v,"_gameobject_set_group",object_group);reg(v,"_gameobject_limit_group",object_limit);reg(v,"_gameobject_set_stop",object_stop);reg(v,"_gameobject_get_active_group",object_active_group);reg(v,"_gameobject_overload",object_overload);reg(v,"_gameobject_capture_interface",object_capture);
#define REGISTER_OBJECT(name) reg(v,"_gameobject_" #name,object_##name)
        REGISTER_OBJECT(clear);REGISTER_OBJECT(interactive);REGISTER_OBJECT(plot);REGISTER_OBJECT(get_root);REGISTER_OBJECT(remove);REGISTER_OBJECT(detach);REGISTER_OBJECT(get_child);REGISTER_OBJECT(get_parent);REGISTER_OBJECT(get_next);REGISTER_OBJECT(get_prev);REGISTER_OBJECT(get_nextrecursive);
#undef REGISTER_OBJECT
        reg(v,"_gameobject_regist_classfactory",register_factory);reg(v,"_exec",native_exec);reg(v,"_dump",dump_table);reg(v,"_restore",restore_table);reg(v,"_composition_enable_resourcecache",enable_cache);reg(v,"_system_touch",touch_user_file);
        reg(v,"_regex_match",regex_match);reg(v,"_regex_search",regex_search);reg(v,"_system_get_renderfps",system_renderfps);
        // plang story VM (game.exe PLang + plang.avs PLangEx + lang_squirrel SqFunction).
        probe_plang::install(v,[&h](const std::string &path,std::vector<char> &bytes){
            auto found=h.files.find(hash_path(normalize(path)));if(found==h.files.end())return false;
            return read_mounted(found->second,bytes);
        },reg);}
    if(!bare){reg(v,"_system_get_fileattributesraw",file_attributes);reg(v,"_system_find_file",find_file);reg(v,"_system_get_filename",find_filename);reg(v,"_system_find_next",find_advance);reg(v,"_system_find_close",find_close);register_file(v);}
    if(!bare) {
        reg(v,"_cgs_compile",cgs_compile);reg(v,"_cgs_compile_file",cgs_compile_file);
        reg(v,"_cgs_create_resolver",cgs_resolver);reg(v,"_cgs_destroy_resolver",cgs_destroy);reg(v,"_cgs_wakeup_vm",cgs_wake);
    }
    if(metadata || sdl) {
        reg(v,"_composition_create_canvas",create_canvas);reg(v,"_composition_create_dot",create_dot);
        reg(v,"_composition_create_resource",create_resource);reg(v,"_composition_create_framepointer",create_framepointer);
    }
    // Recorded liquid results ("S" lines) override the queries in a replay; the
    // host still computes them (SHADOW lines). --no-liquid-streams drops them.
    if(!bare){reg(v,"_vspace_regist",space_regist);reg(v,"_vspace_unregist",space_unregist);reg(v,"_vspace_commit",space_commit);reg(v,"_vspace_restore",space_restore);
        reg(v,"_vspace_lookup_collisions",space_lookup);reg(v,"_vspace_get_contact_list",space_contacts);reg(v,"_vspace_feedback_position",space_feedback);
        reg(v,"_vspace_shift_position",space_shift_position);
        reg(v,"_vspace_direction_test",space_direction);reg(v,"_vspace_enable_offscreen",space_offscreen);
        // commit flag 0x40: keyframe collisions of the FramePointer in obj.frameset.
        h.space.frameset_params=[](HSQUIRRELVM vm,SQInteger index)->const probe_animation::Params*{
            SQUserPointer p=nullptr;if(SQ_FAILED(sq_getinstanceup(vm,index,&p,&render_type_tag))||!p)return nullptr;
            auto &o=*(RenderMetadata*)p;if(o.kind!="framepointer"||!o.timeline)return nullptr;
            return o.timeline->params_at(o.timeline->frame_at(o.pointer.tick));
        };}
    std::string entry=argc>2?argv[2]:"lib/script/boot.nut";
#ifdef TH175_SDL
    if(startup && h.sdl)initial_input_update(v);
#endif
    SQRESULT result=startup?run_startup_config(v):execute(v,normalize(entry),0);
    if(SQ_SUCCEEDED(result) && invoke_main && !startup) {
        sq_settop(v,0);sq_pushroottable(v);sq_pushstring(v,"main",-1);
        result=sq_get(v,-2);
        if(SQ_SUCCEEDED(result)) {
            sq_pushroottable(v);printf("\nINVOKE main\n");
            result=sq_call(v,1,SQFalse,SQTrue);
        }
    }
#ifdef TH175_SDL
    unsigned rendered_frames=0;
#ifdef __EMSCRIPTEN__
    if(SQ_SUCCEEDED(result) && startup && frame_limit && h.sdl && sq_getvmstate(v)==SQ_VMSTATE_SUSPENDED){
        h.frame_pumping=true;
        result=sq_wakeupvm(v,SQFalse,SQFalse,SQTrue,SQFalse);
    }
    if(SQ_SUCCEEDED(result) && frame_limit && h.sdl && sq_getvmstate(v)==SQ_VMSTATE_SUSPENDED){
        h.frame_pumping=true;auto *session=new BrowserSession(std::move(owned_host),v,frame_limit,startup,oracle_script_only,frame_hashes);frame_hashes=nullptr;
        browser_current=session;
        session->capture_ranges=capture_ranges;session->capture_dir=capture_dir;
        browser_report(0,sq_getvmstate(v),h.attempts,h.completed,h.canvases,h.resources,browser_scene_label(v).c_str());
        emscripten_set_main_loop_arg(browser_frame,session,0,1);
    }
#endif
    if(SQ_SUCCEEDED(result) && frame_limit){
        try{if(!h.sdl)throw std::runtime_error("--frames requires --sdl");h.frame_pumping=true;
            // The kernel resumes the VM once right after the startup SqFunction suspends,
            // before its first tick (oracle: one wake in frame 0, no engine writes before it).
            if(startup && sq_getvmstate(v)==SQ_VMSTATE_SUSPENDED)result=sq_wakeupvm(v,SQFalse,SQFalse,SQTrue,SQFalse);
            while(SQ_SUCCEEDED(result) && sq_getvmstate(v)==SQ_VMSTATE_SUSPENDED && rendered_frames<frame_limit){
                Uint64 begin=SDL_GetTicksNS();
                h.composition.trace_prefix.clear();h.composition.trace_index=0;
                for(unsigned f:trace_frames)if(rendered_frames+1==f)
                    {h.composition.trace_prefix=trace_frames.size()==1?trace_prefix:trace_prefix+"-"+std::to_string(f);
                     printf("TRACE_FRAME %u prefix=%s\n",f,h.composition.trace_prefix.c_str());}
                // TH175_NODRAW: drain the canvas queues without drawing (memory diagnosis, like the browser's script-only mode).
                static bool no_draw=getenv("TH175_NODRAW")!=nullptr;
                if(no_draw)h.composition.flush([](auto &,const auto &){});else h.composition.flush(*h.sdl);
                h.sdl->queue_audio(h.audio.mix(800));
                ++rendered_frames;
                if(rendered_frames==(capture_frame?capture_frame:frame_limit) && !canvas_capture.empty()){h.sdl->capture(canvas_capture);printf("CAPTURE frame=%u path=%s\n",rendered_frames,canvas_capture.c_str());fflush(stdout);}
                if(frame_hashes){
#ifdef __EMSCRIPTEN__
                    if(rendered_frames>1)fprintf(frame_hashes,"%u %s\n",rendered_frames-1,h.sdl->frame_hash().c_str());
#else
                    int done=-1;std::string hash;
                    if(h.sdl->frame_hash_async((int)rendered_frames-1,done,hash) && done>=1)fprintf(frame_hashes,"%d %s\n",done,hash.c_str());
#endif
                }
                if(!capture_dir.empty() && capture_wanted(rendered_frames)){
                    char leaf[32];snprintf(leaf,sizeof leaf,"/frame-%06u.png",rendered_frames);h.sdl->capture(capture_dir+leaf);
                }
                h.sdl->present();
                // A traced frame is one resume, as in the original (one avs_pre_interactive).
                if(th175_trace::state().on && rendered_frames>=frame_limit)break;
                if(rendered_frames<frame_limit){th175_trace::begin_frame();if(th175_trace::state().on)write_engine_globals(v);}
                if(memstat && rendered_frames%memstat==0)memory_report_vm(v,rendered_frames);
                // Startup and the first resume run on the kernel's main thread; ticks run on the
                // game thread, whose CRT rand state starts fresh (MSVC rand is per-thread). The
                // same holds for dynamictexture's own CRT: screen.nut's 128 warm-up ripple steps
                // place their splashes on the main thread, the per-frame steps start again from
                // seed 1 (notes/28 round 6). The last splash position stays module-wide.
                if(startup && rendered_frames==1){msvc_holdrand=1;h.ripple_shared.seed=1;}
                update_input(v);if(h.sdl->quit())break;
                if(show_window){Uint64 elapsed=SDL_GetTicksNS()-begin;if(elapsed<16666667)SDL_DelayNS(16666667-elapsed);}
                if(rendered_frames<frame_limit)result=sq_wakeupvm(v,SQFalse,SQFalse,SQTrue,SQFalse);
            }
#ifndef __EMSCRIPTEN__
            if(frame_hashes){int done=-1;std::string hash;if(h.sdl->frame_hash_async(-1,done,hash) && done>=1)fprintf(frame_hashes,"%d %s\n",done,hash.c_str());}
#endif
            printf("FRAME_PUMP frames=%u vmstate=%d\n",rendered_frames,(int)sq_getvmstate(v));
        }catch(const std::exception &e){result=sq_throwerror(v,e.what());}
    }
    if(SQ_SUCCEEDED(result) && canvas_flush && !frame_limit){
        try{if(!h.sdl)throw std::runtime_error("--canvas-flush requires --sdl");
            size_t count=h.composition.pending();h.composition.flush(*h.sdl);if(!canvas_capture.empty())h.sdl->capture(canvas_capture);printf("CANVAS rendered submissions=%u\n",(unsigned)count);}
        catch(const std::exception &e){result=sq_throwerror(v,e.what());}
    }
#else
    if(canvas_flush)result=sq_throwerror(v,"--canvas-flush requires an SDL build");
#endif
    if(SQ_FAILED(result)) {
        sq_getlasterror(v);const SQChar *error=nullptr;sq_getstring(v,-1,&error);
        printf("\nSTOP %s\n",error?error:"unknown error");
#ifdef __EMSCRIPTEN__
        browser_error(error?error:"unknown startup error");
#endif
    }
    bool suspended=SQ_SUCCEEDED(result) && sq_getvmstate(v)==SQ_VMSTATE_SUSPENDED;
    printf("SUMMARY result=%s vmstate=%d attempts=%u completed=%u cache=%s canvases=%u resources=%u\n",SQ_FAILED(result)?"failure":suspended?"suspended":"success",(int)sq_getvmstate(v),h.attempts,h.completed,h.resource_cache?"true":"false",h.canvases,h.resources);
#ifdef TH175_SDL
    bool finished_frames=frame_limit && rendered_frames>0;
#else
    bool finished_frames=false;
#endif
    th175_trace::finish();
    if(frame_hashes)fclose(frame_hashes);
    close_vm(v);return SQ_FAILED(result)?1:suspended && !finished_frames?3:0;
}
