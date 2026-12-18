// Single-producer composition queue, reconstructed from the local native Canvas.
#ifndef TH175_PROBE_CANVAS_HPP
#define TH175_PROBE_CANVAS_HPP
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <stdexcept>
#include <vector>
#include "probe_sdl.hpp"
#include "probe_canvas_math.hpp"
#include "probe_tilemap.hpp"

namespace probe_canvas {
// A glyph run's colour (\C, probe_text::colored_text) replaces the textbox colour,
// which is the canvas colour or plang's TextColor; a negative component means the run
// has none and the textbox colour stays (textbox draw 0f374440). Alpha is the textbox's.
inline std::array<float,4> run_color(std::array<float,4> color,const std::array<float,3> &tint){
    if(tint[0]>=0 && tint[1]>=0 && tint[2]>=0)for(int i=0;i<3;++i)color[i]=tint[i];
    return color;
}
struct TextResource {std::shared_ptr<ProbeSDL::Image> image;int origin_x=0,origin_y=0;std::array<float,3> tint={{-1,-1,-1}};
    // Mixed-colour text: one texture per colour, same size and origin as `image`.
    std::vector<std::pair<std::shared_ptr<ProbeSDL::Image>,std::array<float,3>>> layers;
    // One quad per glyph run, as composition draws text (probe_text::Bitmap::Cell): x, y
    // from the texture origin, ax, ay the cell in `atlas`, tint the run's colour.
    struct Cell {float x,y,w,h,ax,ay;std::array<float,3> tint;std::string key;};
    std::shared_ptr<ProbeSDL::Image> atlas;std::vector<Cell> cells;
    // The native draws every glyph run at floor(position + run x + offset), so a
    // fractional position moves glyphs individually. The text is composed again
    // with that fraction folded in (one cached variant per fraction) and drawn at
    // the floored position; `render_variant` is set by settext.
    struct Variant {std::shared_ptr<ProbeSDL::Image> image;int origin_x=0,origin_y=0;
        std::vector<std::pair<std::shared_ptr<ProbeSDL::Image>,std::array<float,3>>> layers;
        std::shared_ptr<ProbeSDL::Image> atlas;std::vector<Cell> cells;};
    std::function<Variant(float,float)> render_variant;
    std::map<std::pair<uint32_t,uint32_t>,Variant> variants;
    template<class BeforeUpload> const Variant *variant(float fx,float fy,BeforeUpload before_upload){
        if((fx==0.0f && fy==0.0f) || !render_variant)return nullptr;
        uint32_t kx,ky;std::memcpy(&kx,&fx,4);std::memcpy(&ky,&fy,4);auto key=std::make_pair(kx,ky);
        auto found=variants.find(key);if(found!=variants.end())return &found->second;
        before_upload();
        if(variants.size()>=64)variants.clear();
        return &variants.emplace(key,render_variant(fx,fy)).first->second;
    }};
using TileImages=std::map<uint16_t,std::shared_ptr<ProbeSDL::Image>>;
struct TileLayer {std::shared_ptr<probe_tilemap::State> map;std::shared_ptr<TileImages> images;size_t index=0;};
struct Canvas {
    enum Kind { Draw=1,Line=2,Clear=6,Origin=8,ClipArea=9 };
    struct Command {
        Kind kind=Clear;
        std::shared_ptr<ProbeSDL::Image> image;
        std::shared_ptr<TextResource> text;
        std::shared_ptr<TileLayer> tiles;
        std::vector<std::shared_ptr<ProbeSDL::Image>> extra;
        std::shared_ptr<ProbeGL::Shader> shader;
        Transform transform;
        bool sprite=false;std::array<float,6> sprite_rect={{0,0,0,0,0,0}};
        // A script Sprite (_composition_create_sprite): its prepare (0f380df0) moves the
        // geometry worked out by the previous prepare into the draw slots before working
        // out the next, and the constructor (0f380ab0) zeroes it, so its first draw has
        // no area. Shared by every command plotting the same Sprite.
        std::shared_ptr<bool> sprite_prepared;
        std::array<float,4> color={{1,1,1,1}};
        int blend=1;
        size_t frame=0;                                  // GIF frame drawn (FramePointer)
        std::array<float,8> line={{0,0,0,0,0,0,0,0}};    // Line: x0,y0,x1,y1,r,g,b,a
        std::array<float,2> frame_offset={{0,0}};        // keyframe offset; center() subtracts it
        // A drawable that draws several images itself (a plang VM, PLangVM 0f8e4f10):
        // the image/text draws it makes, prepared at plot time.
        std::shared_ptr<std::vector<Command>> group;
        std::array<int32_t,4> clip_area={{-1,-1,-1,-1}};   // ClipArea: left, top, right, bottom (-1 if not an integer)
    };
    size_t capacity,begin=0,write=0,read=0,end=0,published_begin=0,published_end=0;
    std::vector<Command> commands;
    std::shared_ptr<ProbeSDL::Image> target;
    size_t last=(size_t)-1;int filter=2;std::array<float,2> render_origin={{0,0}};
    // set_clippingarea (0f388530 -> Canvas +0x60, 0f378200) queues command type 9; the
    // consume (0f376ff0) keeps its rect in the canvas (+0x378..+0x384) and hands it to
    // graphics state 0x10000, a D3D11 scissor rect in target pixels, at each consume
    // start and at each type 9. graphics_dx11 turns the scissor off for (0, 0, screen
    // width, screen height) and for all -1 (utuho's laser, toutetu-furthest 85,380).
    // The constructor (0f376dc9) sets 0, 0, screen size; the runtime fills that in
    // (entry_probe.cpp canvas creation). All -1, the default here, is off as well.
    std::array<int32_t,4> scissor={{-1,-1,-1,-1}};
    static size_t checked_size(size_t count){
        // Check before vector allocation. Native modulo-zero is unsafe.
        if(count<2 || count>1048576)throw std::runtime_error("SDL canvas queue size must be between 2 and 1048576");
        return count;
    }
    explicit Canvas(size_t count):capacity(checked_size(count)),commands(capacity) {}
    // A full ring takes nothing more: the original's add returns E_FAIL without writing and
    // every SQ wrapper ignores it, so the script carries on (a canvas not drained for a while
    // fills: layer_t0 in notes/14, stage_forest.nut's tile layers in notes/22 round 22). The
    // caller fills a scratch command that is never drawn; the first loss on each canvas is
    // reported.
    Command dropped;bool reported_full=false;
    Command &append(Kind kind) {
        size_t next=(write+1)%capacity;
        if(next==read){
            if(!reported_full){reported_full=true;printf("CANVAS queue full capacity=%u: commands dropped until it drains\n",(unsigned)capacity);}
            dropped=Command();dropped.kind=kind;last=(size_t)-1;return dropped;
        }
        commands[write]=Command();commands[write].kind=kind;last=write;write=next;return commands[last];
    }
    void clear(){append(Clear);}
    void origin(int x,int y){append(Origin).transform.translate={{(float)x,(float)y}};}
    Command &plot(const std::shared_ptr<ProbeSDL::Image> &image){
        // Multi-frame GIFs reach here only through a FramePointer (frame set by the caller).
        if(!image || image->frames.empty())throw std::runtime_error("canvas.plot requires an image");
        Command &command=append(Draw);command.image=image;return command;
    }
    Command *last_draw(){return last!=(size_t)-1 && commands[last].kind==Draw?&commands[last]:nullptr;}
};
class Engine {
    std::vector<std::shared_ptr<Canvas>> pending_;
    std::vector<std::shared_ptr<ProbeSDL::Image>> retired_;
    std::shared_ptr<ProbeGL::Shader> builtin_,builtin_font_,builtin_line_;
    // composition's glyph cache (0f37b7a0): a glyph sprite is made when settext first
    // meets its key, while its atlas page still waits for upload, so the sprite setter
    // (0f381bd0) reads the page's size as 0; the first draw of that sprite is a
    // zero-size quad and later ones are whole. The cache is never emptied.
    std::set<std::string> drawn_glyphs_;
    // The device blend state: a line sets none and draws with the last image's.
    int device_blend_=1;
    std::vector<std::shared_ptr<TextResource>> retired_text_;
    std::vector<std::shared_ptr<TileLayer>> retired_tiles_;
    std::vector<std::shared_ptr<std::vector<Canvas::Command>>> retired_groups_;
    void retire(Canvas::Command &command){if(command.group)retired_groups_.push_back(std::move(command.group));if(command.tiles)retired_tiles_.push_back(std::move(command.tiles));if(command.text)retired_text_.push_back(std::move(command.text));if(command.image)retired_.push_back(std::move(command.image));for(auto &image:command.extra)retired_.push_back(std::move(image));command.extra.clear();}
public:
    std::shared_ptr<Canvas> chain;
    std::shared_ptr<ProbeGL::Shader> default_shader,font_shader;
    int screen_width=1280,screen_height=720;
    std::string trace_prefix;unsigned trace_index=0;Quad trace_quad_{};bool trace_has_quad_=false;
    size_t pending() const{return pending_.size();}
    void publish(const std::shared_ptr<Canvas> &canvas) {
        if(pending_.size()>=4095)throw std::runtime_error("composition publish queue is full");
        // Native queues a canvas pointer, not a copy of its published range.
        pending_.push_back(canvas);
        canvas->published_begin=canvas->begin;canvas->published_end=canvas->write;
        canvas->begin=canvas->write;
    }
    template<class Execute> void flush(Execute execute) {
        // Release the previous frame's leases, then retire skipped draw resources.
        retired_.clear();retired_text_.clear();retired_tiles_.clear();retired_groups_.clear();
        // Native pre_render updates ALL canvases before render consumes any of them.
        for(auto &canvas:pending_) {
            canvas->render_origin={{0,0}};
            for(size_t i=canvas->end;i!=canvas->published_begin;i=(i+1)%canvas->capacity)retire(canvas->commands[i]);
            canvas->read=canvas->published_begin;canvas->end=canvas->published_end;
        }
        for(auto &canvas:pending_) {
            scissor_=canvas->scissor;
            for(size_t i=canvas->read;i!=canvas->end;i=(i+1)%canvas->capacity){
                auto &command=canvas->commands[i];
                if(command.kind==Canvas::ClipArea){canvas->scissor=scissor_=command.clip_area;continue;}
                if(command.kind!=Canvas::Draw || command.image || command.text || command.tiles || command.group){execute(*canvas,command);if(command.kind==Canvas::Draw)retire(command);}
            }
        }
        pending_.clear();
        // read stays at published_begin until the next pre_render, as in native.
    }
    ProbeSDL *trace_backend_=nullptr;
    std::array<int32_t,4> scissor_={{-1,-1,-1,-1}};   // the consuming canvas's clipping area
    void flush(ProbeSDL &backend) {
        trace_backend_=&backend;
        // Keep target leases valid until the SDL state restoration completes.
        auto keep_alive=pending_;
        SDL_Renderer *renderer=backend.renderer();
        struct Restore {
            SDL_Renderer *renderer;SDL_Texture *target;float r,g,b,a;
            explicit Restore(SDL_Renderer *p):renderer(p),target(SDL_GetRenderTarget(p)){
                if(!SDL_GetRenderDrawColorFloat(p,&r,&g,&b,&a))throw std::runtime_error(SDL_GetError());
            }
            ~Restore(){SDL_SetRenderTarget(renderer,target);SDL_SetRenderDrawColorFloat(renderer,r,g,b,a);}
        } restore(renderer);
#ifdef TH175_GLES
        // Keep the SDL window framebuffer selected while the GLES path owns offscreen targets.
        const bool web_batch=trace_prefix.empty();
#else
        const bool web_batch=false;
#endif
        std::unique_ptr<ProbeGL::DrawBatch> batch;
        const auto finish_batch=[&]{
            if(batch){batch->check_error();batch.reset();}
        };
        const auto draw_batch=[&](SDL_Texture *target)->ProbeGL::DrawBatch* {
            if(!trace_prefix.empty())return nullptr; // Captures read back through SDL after each command.
            if(!batch){
                if(web_batch && SDL_GetRenderTarget(renderer) && !SDL_SetRenderTarget(renderer,nullptr))throw std::runtime_error(SDL_GetError());
                batch.reset(new ProbeGL::DrawBatch(backend.gl(),web_batch?nullptr:target));
            }
            return batch.get();
        };
        flush([&](Canvas &canvas,const Canvas::Command &command){
            SDL_Texture *target=canvas.target?canvas.target->frames.at(0):nullptr;
            backend.gl().set_scissor(scissor_,screen_width,screen_height);
            if(!web_batch && SDL_GetRenderTarget(renderer)!=target){
                finish_batch();
                if(!SDL_SetRenderTarget(renderer,target))throw std::runtime_error(SDL_GetError());
            }
            if(command.kind==Canvas::Origin){canvas.render_origin=command.transform.translate;return;}
            if(command.kind==Canvas::Line){
                // 0f376ff0 kind 2: endpoints to NDC against the logical screen and
                // the canvas origin (both ints there), single precision; the built-in
                // pixel shader outputs the vertex colour; the blend is the device's.
                const auto &l=command.line;
                float ox=(float)(int)canvas.render_origin[0],oy=(float)(int)canvas.render_origin[1];
                float sw=(float)screen_width,sh=(float)screen_height;
                auto nx=[&](float x){float d=x-ox;d=d+d;return d/sw-1.0f;};
                auto ny=[&](float y){float d=y-oy;d=d+d;return 1.0f-d/sh;};
                if(!builtin_line_){finish_batch();builtin_line_=backend.gl().compile("#version 330\nin vec4 input_color;out vec4 result;void main(){result=clamp(input_color,0.0,1.0);}");}
                int viewport_width=screen_width,viewport_height=screen_height;
                if(!target && !SDL_GetRenderOutputSize(renderer,&viewport_width,&viewport_height))throw std::runtime_error(SDL_GetError());
                backend.gl().draw_line(*builtin_line_,target,viewport_width,viewport_height,nx(l[0]),ny(l[1]),nx(l[2]),ny(l[3]),{{l[4],l[5],l[6],l[7]}},device_blend_,draw_batch(target));
            }else if(command.kind==Canvas::Clear){
                if(web_batch)draw_batch(target)->clear(target);
                else{
                    finish_batch();
                    if(!SDL_SetRenderDrawColor(renderer,0,0,0,0) || !SDL_RenderClear(renderer))throw std::runtime_error(SDL_GetError());
                }
            }else if(command.kind==Canvas::Draw){
                auto draw_image=[&](const Canvas::Command &command){
                auto image=command.text?command.text->image:command.image;
                auto transform=command.transform;
                const TextResource::Variant *variant=nullptr;
                if(command.text){transform=Transform();
                    float tx=command.transform.translate[0],ty=command.transform.translate[1],ix=std::floor(tx),iy=std::floor(ty);
                    variant=command.text->variant(tx-ix,ty-iy,finish_batch);
                    if(variant)image=variant->image;
                    transform.translate={{ix,iy}};
                    transform.clipped=command.transform.clipped;transform.clip=command.transform.clip;
                    transform.translate[0]+=variant?variant->origin_x:command.text->origin_x;transform.translate[1]+=variant?variant->origin_y:command.text->origin_y;
                }
                if(!image)return;
                // A Sprite's first draw has no area (prepare copies the previous geometry),
                // unless the canvas clips it: clipping (Sprite +0x14, 0f381100) runs after
                // prepare and rewrites the whole drawn quad, corners and UVs, from the clip
                // rectangle (kanako-normal frame 54,632, oil_bubble.gif; notes/28 round 19).
                if(command.sprite_prepared && !*command.sprite_prepared){*command.sprite_prepared=true;if(!command.transform.clipped)return;}
                transform.origin={{(float)(int)canvas.render_origin[0],(float)(int)canvas.render_origin[1]}};
                auto shader=command.shader?command.shader:command.text?font_shader:default_shader;
                // Native embedded font PS: sample R; min(fma(R-.5,3.5,.5),1) (fxc's mad; DXVK's fma)
                // becomes alpha, multiplied by the saturated vertex color.
                if(!shader && command.text){if(!builtin_font_){finish_batch();builtin_font_=backend.gl().compile("#version 330\nin vec2 input_texcord;in vec4 input_color;out vec4 result;uniform sampler2D image;void main(){\n#if __VERSION__ >= 320\nprecise float a=min(fma(texture(image,input_texcord).r-0.5,3.5,0.5),1.0);\n#else\nfloat a=min((texture(image,input_texcord).r-0.5)*3.5+0.5,1.0);\n#endif\nresult=vec4(1,1,1,a)*clamp(input_color,0.0,1.0);}");}shader=builtin_font_;}
                // graphics_dx11's built-in pixel shader (ps_4_0: mov_sat r0, v1; sample; mul):
                // the vertex colour is saturated first, so a blend alpha of 11.7 is 1 (a fading
                // cut-in keeps its own alpha) and negative channels are 0. composition's line
                // shader is mov_sat of the colour too; the font shader clamps likewise.
                if(!shader){if(!builtin_){finish_batch();builtin_=backend.gl().compile("#version 330\nin vec2 input_texcord;in vec4 input_color;out vec4 result;uniform sampler2D image;void main(){result=texture(image,input_texcord)*clamp(input_color,0.0,1.0);}");}shader=builtin_;}
                // composition keeps an animated GIF as one texture with the frames stacked
                // top to bottom (unless it was loaded with frameset combining off): frame k
                // samples v = f32((k*height + y) / total), which shaders that work from the
                // texture coordinate see too (notes/28 round 10).
                bool strip=image->strip && !command.text;
                int strip_offset=strip?(int)command.frame*image->height:0,strip_height=strip?image->height*(int)image->frames.size():0;
                auto quad=command.sprite?sprite_geometry(image->width,image->height,command.sprite_rect,transform,screen_width,screen_height,strip_offset,strip_height):geometry(image->width,image->height,transform,screen_width,screen_height,strip_offset,strip_height);
                if(!trace_prefix.empty()){trace_quad_=quad;trace_has_quad_=true;}
                struct ConstantsRestore{ProbeGL::Shader &shader;std::vector<float> old;bool change;ConstantsRestore(ProbeGL::Shader &s,bool c):shader(s),old(s.values),change(c){}~ConstantsRestore(){if(change)shader.values=std::move(old);}} constants(*shader,(bool)command.text);
                if(command.text){if(shader->values.size()<2)shader->values.resize(2);shader->values[0]=1.0f/image->width;shader->values[1]=1.0f/image->height;}
                std::vector<SDL_Texture*> sources={strip?image->strip:image->frames.at(command.text?0:command.frame)};for(auto &image:command.extra)sources.push_back(image->frames.at(0));
                // Geometry is normalized against the screen; preserve its pixel
                // coordinates when the selected offscreen target is smaller.
                int viewport_width=screen_width,viewport_height=screen_height;
                // Browser CSS/DPR can resize the window framebuffer independently
                // of game coordinates. Offscreen targets still keep pixel units.
                if(!target && !SDL_GetRenderOutputSize(renderer,&viewport_width,&viewport_height))throw std::runtime_error(SDL_GetError());
                // composition draws text one glyph run at a time, each a quad from the font
                // atlas (probe_text::Bitmap::Cell); a border shader then sees only that
                // glyph, and where cells overlap the runs blend one over another (notes/28
                // round 12). A clipped textbox keeps the composed texture.
                if(command.text && !transform.clipped){
                    const auto &atlas=variant?variant->atlas:command.text->atlas;
                    const auto &cells=variant?variant->cells:command.text->cells;
                    if(atlas && !cells.empty()){
                        const double aw=atlas->width,ah=atlas->height;
                        if(shader->values.size()<2)shader->values.resize(2);
                        shader->values[0]=1.0f/atlas->width;shader->values[1]=1.0f/atlas->height;
                        sources[0]=atlas->frames.at(0);
                        device_blend_=command.blend;
                        for(const auto &c:cells){
                            if(drawn_glyphs_.insert(c.key).second)continue;
                            Transform t;t.translate={{f32(transform.translate[0]+(double)c.x),f32(transform.translate[1]+(double)c.y)}};t.origin=transform.origin;
                            float u=f32(c.ax/aw),v=f32(c.ay/ah),u2=f32((c.ax+(double)c.w)/aw),v2=f32((c.ay+(double)c.h)/ah);
                            Quad cell={{{{0,0,u,v}},{{c.w,0,u2,v}},{{c.w,-c.h,u2,v2}},{{0,-c.h,u,v2}}}};
                            auto color=run_color(command.color,c.tint);
                            backend.gl().draw(*shader,sources,target,viewport_width,viewport_height,transform_quad(cell,t,screen_width,screen_height),color,command.blend,canvas.filter,draw_batch(target));
                        }
                        return;
                    }
                }
                // A clipped textbox is still drawn glyph by glyph in the original; the
                // composed texture cannot leave glyphs out, so they only count as drawn.
                if(command.text)for(const auto &c:command.text->cells)drawn_glyphs_.insert(c.key);
                if(command.text && !(variant?variant->layers:command.text->layers).empty()){
                    for(auto &layer:variant?variant->layers:command.text->layers){
                        auto color=run_color(command.color,layer.second);
                        sources[0]=layer.first->frames.at(0);
                        device_blend_=command.blend;
                        backend.gl().draw(*shader,sources,target,viewport_width,viewport_height,quad,color,command.blend,canvas.filter,draw_batch(target));
                    }
                    return;
                }
                auto color=command.text?run_color(command.color,command.text->tint):command.color;
                device_blend_=command.blend;
                backend.gl().draw(*shader,sources,target,viewport_width,viewport_height,quad,color,command.blend,canvas.filter,draw_batch(target));
                };
                if(command.group){for(const auto &draw:*command.group){draw_image(draw);if(!trace_prefix.empty()){if(!SDL_FlushRenderer(renderer))throw std::runtime_error(SDL_GetError());trace_command(canvas,draw,target);}}}
                else if(command.tiles){
                    const auto &layer=*command.tiles;if(layer.map->destroyed)return;layer.map->valid();
                    auto clip=command.transform.clipped?command.transform.clip:std::array<float,4>{{0,0,65535,65535}};
                    auto scale=command.transform.scaled_after?command.transform.after:command.transform.before;
                    bool scaled=command.transform.scaled_before||command.transform.scaled_after;
                    for(auto &tile:probe_tilemap::draws(*layer.map,layer.index,clip,command.transform.translate,scale,scaled)){
                        auto found=layer.images->find(tile.id);if(found==layer.images->end())throw std::runtime_error("tile texture not loaded");
                        // Layer.Draw (tilemap 0f3f4430) calls each chip Sprite's prepare
                        // (+0x10, 0f380df0) and draw (+0x30), so a chip's first draw has no
                        // area here as in layer.plot and canvas.plot(chip).
                        const auto &chip=layer.map->chips.at(tile.id).sprite;
                        if(!chip.animated && !*chip.prepared){*chip.prepared=true;continue;}
                        Canvas::Command draw;draw.kind=Canvas::Draw;draw.image=found->second;draw.sprite=true;draw.sprite_rect=chip.rect;
                        draw.transform.translate={{tile.x,tile.y}};draw.transform.before=scale;draw.transform.scaled_before=scaled;
                        draw.color={{command.color[0],command.color[1],command.color[2],1}};draw.blend=1;draw.shader=command.shader;draw_image(draw);
                    }
                }else draw_image(command);
            }else throw std::runtime_error("unsupported canvas command");
            if(!batch && !SDL_FlushRenderer(renderer))throw std::runtime_error(SDL_GetError());
            trace_command(canvas,command,target);
        });
        finish_batch();
    }
    // --trace-frame: print a command and capture the target after it.
    void trace_command(Canvas &canvas,const Canvas::Command &command,SDL_Texture *target){
            if(!trace_prefix.empty() && !command.group){
                const auto &t=command.transform;auto *img=command.text?(command.text->image?command.text->image.get():nullptr):command.image.get();
                printf("TRACE %u canvas=%p target=%p type=%d image=%p size=%dx%d sprite=%d rect=%g,%g,%g,%g frame=%d translate=%.9g,%.9g center=%d:%.9g,%.9g before=%d:%.9g,%.9g rotate=%d:%g after=%d:%g,%g clip=%d:%g,%g,%g,%g blend=%d color=%g,%g,%g,%g text=%d origin=%.9g,%.9g\n",
                    trace_index,(void*)&canvas,(void*)target,(int)command.kind,(void*)command.image.get(),img?img->width:0,img?img->height:0,(int)command.sprite,
                    command.sprite_rect[0],command.sprite_rect[1],command.sprite_rect[2],command.sprite_rect[3],command.frame,t.translate[0],t.translate[1],
                    (int)t.centered,t.center[0],t.center[1],(int)t.scaled_before,t.before[0],t.before[1],(int)t.rotated,t.angle,(int)t.scaled_after,t.after[0],t.after[1],
                    (int)t.clipped,t.clip[0],t.clip[1],t.clip[2],t.clip[3],command.blend,command.color[0],command.color[1],command.color[2],command.color[3],(int)(bool)command.text,(double)canvas.render_origin[0],(double)canvas.render_origin[1]);
                if(trace_has_quad_){printf("TRACE_QUAD %u",trace_index);for(auto &point:trace_quad_)for(float v:point)printf(" %.9g",(double)v);printf("\n");trace_has_quad_=false;}
                {auto *shader=command.shader?command.shader.get():command.text?font_shader.get():default_shader.get();
                 auto *source=command.image && !command.image->frames.empty()?command.image->frames.at(std::min(command.frame,command.image->frames.size()-1)):nullptr;
                 printf("TRACE_SHADER %u %s%s%s source=%p extra=%zu",trace_index,command.shader?"command":command.text?(shader?"font":"builtin-font"):(shader?"default":"builtin"),
                     shader && !shader->name.empty()?" name=":"",shader?shader->name.c_str():"",(void*)source,command.extra.size());
                 for(auto &image:command.extra)printf(" extra_source=%p",(void*)(image && !image->frames.empty()?image->frames[0]:nullptr));
                 // A word whose float reading is denormal or NaN is printed as the integer it holds.
                 if(shader)for(float v:shader->values){uint32_t bits;std::memcpy(&bits,&v,4);const uint32_t e=bits>>23&0xff;
                     if((e==0 && bits<<1) || e==0xff)printf(" int:%d",(int)bits);else printf(" %.9g",(double)v);}
                 printf("\n");}
                trace_backend_->capture(trace_prefix+"-"+std::to_string(trace_index++)+".png");
            }
    }
};
}
#endif
