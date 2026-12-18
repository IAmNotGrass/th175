// Optional real SDL3 device backend for the 32-bit diagnostic host.
#ifndef TH175_PROBE_SDL_HPP
#define TH175_PROBE_SDL_HPP
#include <SDL3/SDL.h>
#ifdef __EMSCRIPTEN__
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>
#include <emscripten.h>
#endif
#include "probe_gif.hpp"
#include "probe_gl.hpp"
#include <cstdio>
#include <deque>
#include <unordered_map>
#include <set>
#include <stdexcept>
#include <string>
#include <sstream>
#include <vector>

class ProbeSDL {
    bool gamepads_started=false,gamepads_ok=false;uint32_t gamepad_packets=0;
    SDL_Window *window_=nullptr;
    bool quit_=false;
    SDL_Renderer *renderer_=nullptr;
    SDL_AudioStream *audio_=nullptr;
    // Web: with Module.th175Audio (web/audio-output.mjs) the sound goes out through an AudioWorklet
    // (tools/probe_web_audio.hpp) and SDL opens no audio device; the master volume is its gain.
    bool worklet_=false;float gain_=1;
    std::unique_ptr<ProbeGL> gl_;
    std::string error(const char *operation) {return std::string(operation)+": "+SDL_GetError();}
public:
    ProbeGL &gl(){if(!gl_)gl_.reset(new ProbeGL(renderer_));return *gl_;}
    SDL_Renderer *renderer(){return renderer_;}
    struct Image {
        int width=0,height=0;std::vector<SDL_Texture*> frames;std::vector<int> delays;
        // A GIF loaded while frameset combining is on (the default) keeps its frames
        // stacked top to bottom in one texture, as composition does (0f37d3e0 hands the
        // flag to the loader; toutetu.nut turns it off for its sprites, which then have a
        // texture per frame): drawn with v = f32((k*height+y)/total) (notes/28 round 10).
        // Web combined animations can have just the strip. Their frame count
        // and geometry are available before the first texture upload.
        SDL_Texture *strip=nullptr;bool combined=false;
        size_t frame_count()const{return frames.empty()?delays.size():frames.size();}
#ifdef __EMSCRIPTEN__
        std::vector<char> pending_strip;
        uint32_t pending_png_key=0,pending_gif_key=0;
#endif
        // Live images, for the host's --memstat report.
        static std::set<const Image*> &live(){static std::set<const Image*> images;return images;}
        Image(){live().insert(this);}
        Image(const Image&)=delete;Image &operator=(const Image&)=delete;
        ~Image(){live().erase(this);for(SDL_Texture *texture:frames)release_texture(texture);if(strip)SDL_DestroyTexture(strip);}
    };
    std::unique_ptr<Image> rgba(int width,int height,const std::vector<unsigned char> &pixels) {
        if(width<=0 || height<=0 || width>8192 || height>8192 || pixels.size()!=(size_t)width*height*4)
            throw std::runtime_error("invalid RGBA texture dimensions");
        SDL_Texture *texture=SDL_CreateTexture(renderer_,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,width,height);
        if(!texture)throw std::runtime_error(error("SDL_CreateTexture RGBA"));
        if(!SDL_UpdateTexture(texture,nullptr,pixels.data(),width*4)){
            SDL_DestroyTexture(texture);throw std::runtime_error(error("SDL_UpdateTexture RGBA"));
        }
        std::unique_ptr<Image> result(new Image);result->width=width;result->height=height;
        result->frames.push_back(texture);result->delays.push_back(0);return result;
    }
#ifdef __EMSCRIPTEN__
    // Keep dimensions and timelines synchronous. Single frames can also
    // be used as auxiliary textures; prepare those before binding the batch.
    std::deque<std::weak_ptr<Image>> pending_strips;
    std::shared_ptr<Image> stage_png(std::vector<char> &bytes,uint32_t key){
        if(!key || bytes.size()<33 || std::memcmp(bytes.data(),"\x89PNG\r\n\x1a\n\0\0\0\rIHDR",16))return {};
        const auto *p=(const unsigned char*)bytes.data();
        const auto be32=[](const unsigned char *s){return (uint32_t(s[0])<<24)|(s[1]<<16)|(s[2]<<8)|s[3];};
        const uint32_t w=be32(p+16),h=be32(p+20);
        if(!w || !h || w>2048 || h>2048 || w*h>512*1024)return {};
        auto result=std::make_shared<Image>();
        result->width=w;result->height=h;result->delays.push_back(0);
        result->pending_strip.swap(bytes);result->pending_png_key=key;
        if(pending_strips.size()<512)pending_strips.push_back(result);
        return result;
    }
    std::shared_ptr<Image> stage_strip(std::vector<char> &bytes,int w,int h,const std::vector<unsigned> &delays){
        if(delays.empty() || w<=0 || h<=0 || delays.size()>16384u/h ||
           (size_t)w*h*delays.size()>512*1024 || getenv("TH175_NO_GIF_STRIP"))return {};
        auto result=std::make_shared<Image>();
        result->width=w;result->height=h;result->combined=delays.size()>1;
        for(auto delay:delays)result->delays.push_back((int)delay*10);
        result->pending_strip.swap(bytes);
        if(pending_strips.size()<512)pending_strips.push_back(result);
        return result;
    }
    void prepare_strip(Image &target){
        if(target.pending_gif_key){
            const bool ready=EM_ASM_INT({
                const cache=Module['th175Png'];
                return cache && cache.ready($0>>>0)?1:0;
            },target.pending_gif_key);
            // Width, height and frame count come from the original file.
            // Only the pixel decode is speculative. Never change the timeline.
            const int w=target.width,h=target.height*(int)target.frame_count();
            SDL_Texture *texture=take_preload(target.pending_gif_key,w,h,nullptr);
            std::vector<unsigned char> pixels;
            if(!texture && ready){
                pixels.resize((size_t)w*h*4);
                if(EM_ASM_INT({
                    return Module['th175Png'].take($0>>>0,$1,$2,$3,HEAPU8)?1:0;
                },target.pending_gif_key,w,h,pixels.data())){
                    auto surface=SDL_CreateSurfaceFrom(w,h,SDL_PIXELFORMAT_RGBA32,pixels.data(),w*4);
                    if(!surface)throw std::runtime_error(error("SDL_CreateSurfaceFrom GIF"));
                    texture=SDL_CreateTextureFromSurface(renderer_,surface);
                    SDL_DestroySurface(surface);
                    if(!texture)throw std::runtime_error(error("SDL_CreateTextureFromSurface GIF"));
                }
            }
            if(texture){
                if(target.combined)target.strip=texture;
                else target.frames.push_back(texture);
                std::vector<char>().swap(target.pending_strip);
                return;
            }
        }
        auto decoded=image(target.pending_strip,true,target.pending_png_key,target.combined);
        if((target.combined && !decoded->strip) || decoded->width!=target.width || decoded->height!=target.height ||
           decoded->frame_count()!=target.frame_count())throw std::runtime_error("decoded image disagrees with metadata");
        std::swap(target.strip,decoded->strip);
        target.frames.swap(decoded->frames);
        std::vector<char>().swap(target.pending_strip);
    }
    void warm_strip(){
        while(!pending_strips.empty()){
            auto next=pending_strips.front().lock();pending_strips.pop_front();
            if(next && !next->pending_strip.empty()){prepare_strip(*next);break;}
        }
    }
    // Pixels the page decoded ahead (web/png-warmup.mjs) become textures between frames,
    // a few rows at a time, so the scene that opens the file only takes the texture. The
    // script still reads, checks and counts the file where it did. A texture is made as
    // the file's own would be (RGBA32, static); one nobody opens goes with the page's cache.
    struct Preload{uint32_t key=0;SDL_Texture *texture=nullptr;int width=0,height=0,row=0;std::vector<unsigned char> level0;bool keep=false;};
    Preload loading_;
    std::unordered_map<uint32_t,Preload> preloaded_;
    std::vector<unsigned char> rows_;
    double preload_ms_per_texel_=3e-5;
    void release_preload(uint32_t key,bool used){
        EM_ASM({const cache=Module['th175Png'];if(cache)cache.release($0>>>0,!!$1);},key,used?1:0);
    }
    // At most 1 MiB of rows per call: the staging buffer stays that size.
    int preload_chunk(const Preload &p)const{return std::max(1,std::min(p.height-p.row,(1<<20)/(p.width*4)));}
    bool preload_rows(Preload &p,int count){
        const size_t row=(size_t)p.width*4;rows_.resize(row*count);
        if(!EM_ASM_INT({
            const cache=Module['th175Png'];
            return cache && cache.rows($0>>>0,$1,$2,$3,HEAPU8)?1:0;
        },p.key,p.row,count,rows_.data()))return false;
        const SDL_Rect rect{0,p.row,p.width,count};
        if(!SDL_UpdateTexture(p.texture,&rect,rows_.data(),p.width*4))return false;
        if(p.keep)p.level0.insert(p.level0.end(),rows_.begin(),rows_.end());
        p.row+=count;return true;
    }
    void drop_preload(Preload &p){if(p.texture)SDL_DestroyTexture(p.texture);release_preload(p.key,false);p=Preload();}
    // The decoded file as a texture, if one was made for it; its level 0 too when asked and kept.
    SDL_Texture *take_preload(uint32_t key,int w,int h,std::vector<unsigned char> *level0){
        Preload p;
        if(auto found=preloaded_.find(key);found!=preloaded_.end()){p=std::move(found->second);preloaded_.erase(found);}
        else if(loading_.texture && loading_.key==key){
            while(loading_.row<loading_.height)
                if(!preload_rows(loading_,preload_chunk(loading_))){drop_preload(loading_);return nullptr;}
            EM_ASM({const cache=Module['th175Png'];if(cache)cache.uploaded($0>>>0);},key);
            p=std::move(loading_);loading_=Preload();
        }else return nullptr;
        if(p.width!=w || p.height!=h){drop_preload(p);return nullptr;}
        release_preload(key,true);
        if(level0 && p.keep)*level0=std::move(p.level0);
        return p.texture;
    }
    // Textures of image files the script let go of, oldest first, up to 16 MiB: opening the same
    // file again (the startup's noise and wallpaper at the character select) takes the texture
    // back instead of decoding the file again. Same file, same pixels; a mip chain made for it stays.
    struct Released{uint32_t key;SDL_Texture *texture;size_t bytes;};
    static inline ProbeSDL *live_sdl_=nullptr;
    std::deque<Released> released_;size_t released_bytes_=0;
    // Image files are immutable (scripts draw only into RenderTarget textures), so a file opened
    // again while an image of it is still alive gets that texture instead of a second decode:
    // the character select reopens the title's wallpaper and noise before the title lets go of
    // them. The count of images holding a texture is kept on the texture itself.
    std::unordered_map<uint32_t,SDL_Texture*> shared_;
    void share(uint32_t key,SDL_Texture *texture){if(key)shared_.emplace(key,texture);}
    SDL_Texture *take_shared(uint32_t key,int w,int h){
        auto found=shared_.find(key);if(found==shared_.end())return nullptr;
        float tw=0,th=0;
        if(!SDL_GetTextureSize(found->second,&tw,&th) || (int)tw!=w || (int)th!=h)return nullptr;
        SDL_PropertiesID props=SDL_GetTextureProperties(found->second);
        SDL_SetNumberProperty(props,"th175.refs",SDL_GetNumberProperty(props,"th175.refs",1)+1);
        EM_ASM({const stats=Module['th175PngStats'];if(stats)stats.shared=(stats.shared|0)+1;});
        return found->second;
    }
    static void release_texture(SDL_Texture *texture){
        SDL_PropertiesID props=SDL_GetTextureProperties(texture);
        const Sint64 refs=SDL_GetNumberProperty(props,"th175.refs",1);
        if(refs>1){SDL_SetNumberProperty(props,"th175.refs",refs-1);return;}
        if(live_sdl_){
            auto found=live_sdl_->shared_.find((uint32_t)SDL_GetNumberProperty(props,"th175.key",0));
            if(found!=live_sdl_->shared_.end() && found->second==texture)live_sdl_->shared_.erase(found);
        }
        if(!live_sdl_ || !live_sdl_->keep_released(texture))SDL_DestroyTexture(texture);
    }
    bool keep_released(SDL_Texture *texture){
        SDL_PropertiesID props=SDL_GetTextureProperties(texture);
        const uint32_t key=(uint32_t)SDL_GetNumberProperty(props,"th175.key",0);
        float w=0,h=0;
        if(!key || !SDL_GetBooleanProperty(props,"th175.mip_chain",false) || !SDL_GetTextureSize(texture,&w,&h))return false;
        const size_t bytes=(size_t)w*(size_t)h*4;
        if(bytes>(4u<<20))return false;
        for(auto &r:released_)if(r.key==key)return false;
        released_.push_back({key,texture,bytes});released_bytes_+=bytes;
        while(released_bytes_>(16u<<20)){SDL_DestroyTexture(released_.front().texture);released_bytes_-=released_.front().bytes;released_.pop_front();}
        return true;
    }
    SDL_Texture *take_released(uint32_t key,int w,int h){
        for(auto r=released_.begin();r!=released_.end();++r)if(r->key==key){
            SDL_Texture *texture=r->texture;released_bytes_-=r->bytes;released_.erase(r);
            float tw=0,th=0;
            if(SDL_GetTextureSize(texture,&tw,&th) && (int)tw==w && (int)th==h)return texture;
            SDL_DestroyTexture(texture);return nullptr;
        }
        return nullptr;
    }
    // Make textures until `deadline` (emscripten_get_now). False when there is nothing to do.
    bool preload(double deadline){
        if(!EM_ASM_INT({return Module['th175Png']?1:0;})){
            // The page dropped its cache: nothing more is coming, and nothing waits for these.
            if(loading_.texture)drop_preload(loading_);
            for(auto &p:preloaded_)if(p.second.texture)SDL_DestroyTexture(p.second.texture);
            preloaded_.clear();return false;
        }
        bool worked=false;
        while(emscripten_get_now()<deadline){
            if(!loading_.texture){
                uint32_t info[3]={};
                if(!EM_ASM_INT({
                    const cache=Module['th175Png'];const job=cache && cache.next();
                    if(!job)return 0;
                    HEAPU32[$0>>2]=job.key>>>0;HEAPU32[($0>>2)+1]=job.width;HEAPU32[($0>>2)+2]=job.height;
                    return 1;
                },info))return worked;
                worked=true;
                Preload p;p.key=info[0];p.width=(int)info[1];p.height=(int)info[2];
                p.texture=p.width>0 && p.height>0?SDL_CreateTexture(renderer_,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,p.width,p.height):nullptr;
                if(!p.texture){release_preload(p.key,false);continue;}
                p.keep=ProbeGL::wants_level0(p.key);if(p.keep)p.level0.reserve((size_t)p.width*p.height*4);
                loading_=std::move(p);continue;
            }
            const double left=deadline-emscripten_get_now();
            const int count=std::min(preload_chunk(loading_),(int)(left/(preload_ms_per_texel_*loading_.width)));
            if(count<1)break;
            worked=true;
            const double started=emscripten_get_now();
            if(!preload_rows(loading_,count)){drop_preload(loading_);continue;}
            const double ms=emscripten_get_now()-started;
            if((size_t)count*loading_.width>=4096)preload_ms_per_texel_=std::max(1e-6,preload_ms_per_texel_*0.75+0.25*ms/((double)count*loading_.width));
            if(loading_.row==loading_.height){
                EM_ASM({const cache=Module['th175Png'];if(cache)cache.uploaded($0>>>0);},loading_.key);
                const uint32_t key=loading_.key;preloaded_[key]=std::move(loading_);loading_=Preload();
            }
        }
        return worked;
    }
#else
    static void release_texture(SDL_Texture *texture){SDL_DestroyTexture(texture);}
#endif
    std::unique_ptr<Image> image(const std::vector<char> &bytes,bool combine=true,uint32_t key=0,bool strip_only=false) {
        std::unique_ptr<Image> image(new Image);
        if(bytes.size()>=12 && std::memcmp(bytes.data(),"RenderTarget",12)==0) {
            std::istringstream definition(std::string(bytes.begin(),bytes.end()));std::string line;std::getline(definition,line);
            if(!line.empty() && line.back()=='\r')line.pop_back();
            if(line!="RenderTarget")throw std::runtime_error("unsupported resource definition");
            int width=0,height=0;
            while(std::getline(definition,line)) {
                if(!line.empty() && line.back()=='\r')line.pop_back();if(line.empty())continue;
                size_t equal=line.find('=');if(equal==std::string::npos)throw std::runtime_error("invalid RenderTarget property");
                std::string key=line.substr(0,equal),number=line.substr(equal+1);size_t used=0;int value=std::stoi(number,&used);
                if(used!=number.size() || value<=0 || value>8192)throw std::runtime_error("invalid RenderTarget size");
                if(key=="width" && width==0)width=value;
                else if(key=="height" && height==0)height=value;
                else throw std::runtime_error("unsupported/duplicate RenderTarget property: "+key);
            }
            if(width<=0 || height<=0 || (size_t)width*height>16*1024*1024)throw std::runtime_error("invalid RenderTarget dimensions");
            SDL_Texture *texture=SDL_CreateTexture(renderer_,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_TARGET,width,height);
            if(!texture)throw std::runtime_error(error("SDL_CreateTexture target"));
            image->width=width;image->height=height;image->frames.push_back(texture);image->delays.push_back(0);
        } else if(bytes.size()>=6 && (std::memcmp(bytes.data(),"GIF89a",6)==0 || std::memcmp(bytes.data(),"GIF87a",6)==0)) {
            probe_gif::Image decoded=probe_gif::decode(bytes);image->width=decoded.width;image->height=decoded.height;
            for(auto &frame:decoded.frames) {
                if(strip_only){image->delays.push_back(frame.delay_ms);continue;}
                SDL_Surface *surface=SDL_CreateSurfaceFrom(decoded.width,decoded.height,SDL_PIXELFORMAT_RGBA32,frame.rgba.data(),decoded.width*4);
                if(!surface)throw std::runtime_error(error("SDL_CreateSurfaceFrom"));
                SDL_Texture *texture=SDL_CreateTextureFromSurface(renderer_,surface);SDL_DestroySurface(surface);
                if(!texture)throw std::runtime_error(error("SDL_CreateTextureFromSurface"));
                image->frames.push_back(texture);image->delays.push_back(frame.delay_ms);
            }
            image->combined=combine && decoded.frames.size()>1;
            static const bool strips=getenv("TH175_NO_GIF_STRIP")==nullptr;   // experiments: per-frame textures
            if(strips && image->combined && (size_t)decoded.height*decoded.frames.size()<=16384) {
                std::vector<unsigned char> stacked;stacked.reserve((size_t)decoded.width*decoded.height*4*decoded.frames.size());
                for(auto &frame:decoded.frames)stacked.insert(stacked.end(),frame.rgba.begin(),frame.rgba.end());
                SDL_Surface *surface=SDL_CreateSurfaceFrom(decoded.width,decoded.height*(int)decoded.frames.size(),SDL_PIXELFORMAT_RGBA32,stacked.data(),decoded.width*4);
                if(!surface)throw std::runtime_error(error("SDL_CreateSurfaceFrom strip"));
                image->strip=SDL_CreateTextureFromSurface(renderer_,surface);SDL_DestroySurface(surface);
                if(!image->strip)throw std::runtime_error(error("SDL_CreateTextureFromSurface strip"));
            }
        } else {
            if(bytes.size()<8 || std::memcmp(bytes.data(),"\x89PNG\r\n\x1a\n",8)!=0)throw std::runtime_error("unsupported image/resource format");
            SDL_Texture *texture=png(bytes,key);image->frames.push_back(texture);image->delays.push_back(0);
            // Image files are the only textures with a mip chain in the original (d3dx11
            // loads them with every level; GIF strips, render targets and textures made from
            // pixels have one). ProbeGL builds the chain when a shader samples one on units 1-3.
            SDL_SetBooleanProperty(SDL_GetTextureProperties(texture),"th175.mip_chain",true);
            float width,height;if(!SDL_GetTextureSize(texture,&width,&height))throw std::runtime_error(error("SDL_GetTextureSize"));
            image->width=(int)width;image->height=(int)height;
        }
        return image;
    }
    ProbeSDL()=default;
    ProbeSDL(const ProbeSDL&)=delete;
    ~ProbeSDL() {
#ifdef __EMSCRIPTEN__
        if(live_sdl_==this)live_sdl_=nullptr;
        for(auto &r:released_)SDL_DestroyTexture(r.texture);
        for(auto &p:preloaded_)SDL_DestroyTexture(p.second.texture);
        if(loading_.texture)SDL_DestroyTexture(loading_.texture);
#endif
        gl_.reset();
        if(audio_)SDL_DestroyAudioStream(audio_);
        if(renderer_)SDL_DestroyRenderer(renderer_);
        if(window_)SDL_DestroyWindow(window_);
        SDL_Quit();
    }
    void init(bool visible) {
#ifdef __EMSCRIPTEN__
        // Our exported main owns the RAF loop instead of SDL_main's wrapper.
        emscripten_log(EM_LOG_CONSOLE,"WEB_INIT SDL");SDL_SetMainReady();
        live_sdl_=this;
#endif
        if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO))throw std::runtime_error(error("SDL_Init"));
        // SDL's GLES 2 renderer on a GLES 3 context (probe_gl.hpp): WebGL 2 in the browser,
        // GLES 3.2 on the desktop. SDL_RENDER_DRIVER in the environment still wins (the
        // headless checks use SDL's software renderer with the dummy video driver).
        SDL_SetHint(SDL_HINT_RENDER_DRIVER,"opengles2");
        SDL_WindowFlags flags=visible?0:SDL_WINDOW_HIDDEN;
        const char *driver=SDL_GetHint(SDL_HINT_RENDER_DRIVER);
        if(driver && !strcmp(driver,"opengles2")){
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);
#ifdef __EMSCRIPTEN__
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,0);
#else
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,2);
#endif
            // Keep the requested GLES 3 context: the GLES renderer otherwise
            // recreates a plain window with its default GLES 2.0 attributes.
            flags|=SDL_WINDOW_OPENGL;
        }
#ifdef __EMSCRIPTEN__
        emscripten_log(EM_LOG_CONSOLE,"WEB_INIT WebGL2 window");
#endif
        if(!SDL_CreateWindowAndRenderer("th175 Linux prototype",1280,720,flags,&window_,&renderer_))
            throw std::runtime_error(error("SDL_CreateWindowAndRenderer"));
#ifdef __EMSCRIPTEN__
        emscripten_log(EM_LOG_CONSOLE,"WEB_INIT audio");
#endif
#ifdef __EMSCRIPTEN__
        worklet_=EM_ASM_INT({return Module['th175Audio']?1:0;})!=0;
#endif
        if(!worklet_){
            SDL_AudioSpec spec={SDL_AUDIO_F32,2,48000};
            audio_=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);
            if(!audio_)throw std::runtime_error(error("SDL_OpenAudioDeviceStream"));
            if(!SDL_ResumeAudioStreamDevice(audio_))throw std::runtime_error(error("SDL_ResumeAudioStreamDevice"));
        }
        clear(0,0,0,255);present();
        printf("SDL video=%s audio=%s renderer=%s\n",SDL_GetCurrentVideoDriver(),worklet_?"audioworklet":SDL_GetCurrentAudioDriver(),SDL_GetRendererName(renderer_));
    }
    bool worklet()const{return worklet_;}
    void volume(float value) {
#ifdef __EMSCRIPTEN__
        if(worklet_){gain_=value;EM_ASM({Module['th175Audio'].gain($0);},value);printf("SDL master_volume=%g verified=%g\n",value,gain_);return;}
#endif
        if(!SDL_SetAudioStreamGain(audio_,value))throw std::runtime_error(error("SDL_SetAudioStreamGain"));
        printf("SDL master_volume=%g verified=%g\n",value,SDL_GetAudioStreamGain(audio_));
    }
    float volume() {return worklet_?gain_:SDL_GetAudioStreamGain(audio_);}
    bool is_fullscreen() {return (SDL_GetWindowFlags(window_)&SDL_WINDOW_FULLSCREEN)!=0;}
    int screen_metric(int index) {
        const SDL_DisplayMode *mode=SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window_));
        if(!mode)throw std::runtime_error(error("SDL_GetCurrentDisplayMode"));
        if(index==0)return mode->w;if(index==1)return mode->h;
        throw std::runtime_error("only screen width/height metrics are implemented");
    }
    void client_size(int width,int height) {
        if(width<=0 || height<=0 || !SDL_SetWindowSize(window_,width,height))throw std::runtime_error(error("SDL_SetWindowSize"));
        // Renderer size watches are updated by the video event pump. Make a
        // requested client rectangle visible to immediate diagnostic rendering.
        SDL_SyncWindow(window_);SDL_PumpEvents();
        printf("SDL client_size=%dx%d\n",width,height);
    }
    void fullscreen(bool enabled) {
        if(!SDL_SetWindowFullscreen(window_,enabled))throw std::runtime_error(error("SDL_SetWindowFullscreen"));
        SDL_SyncWindow(window_);
        printf("SDL fullscreen=%s\n",enabled?"true":"false");
    }
    void clear(unsigned char r,unsigned char g,unsigned char b,unsigned char a) {
        if(!SDL_SetRenderDrawColor(renderer_,r,g,b,a) || !SDL_RenderClear(renderer_))
            throw std::runtime_error(error("SDL_RenderClear"));
    }
    void poll(){SDL_Event event;while(SDL_PollEvent(&event)){if(event.type==SDL_EVENT_QUIT || event.type==SDL_EVENT_WINDOW_CLOSE_REQUESTED)quit_=true;}}
    // A live gamepad as an XINPUT_STATE (packet number, wButtons, triggers, thumbs)
    // for XInput slot 0-3: the connected gamepads in SDL's order. False when the
    // slot has no gamepad. The gamepad subsystem starts on first use.
    // Defined in tools/entry_probe.cpp, the only caller: the launcher's source check (INPUT-04)
    // reads the compiled translation units for the normalized gamepad calls.
    bool gamepad(int slot,unsigned char state[16]);
    bool quit()const{return quit_;}
    // At most ~0.2 s waits for the device: a run faster than real time (oracle
    // replays) or a display above 60 Hz otherwise queued audio without bound
    // (about 4 KB per frame) and played it later and later.
    void queue_audio(const std::vector<float> &pcm){if(pcm.empty())return;
#ifdef __EMSCRIPTEN__
        // Outside the browser session's loop the whole mix goes out as effects.
        if(worklet_){EM_ASM({Module['th175Audio'].effects(HEAPF32,$0,$1,0);},pcm.data(),(int)(pcm.size()/2));return;}
#endif
        if(SDL_GetAudioStreamQueued(audio_)>(int)(48000*2*sizeof(float)/5))return;
        if(!SDL_PutAudioStreamData(audio_,pcm.data(),pcm.size()*sizeof(float)))throw std::runtime_error(error("SDL_PutAudioStreamData"));}
    void present() {
        if(!SDL_RenderPresent(renderer_))throw std::runtime_error(error("SDL_RenderPresent"));

    }
#ifdef __EMSCRIPTEN__
    // Tells the page's cache the script opened this file (also a hint for what comes next).
    bool cache_ready(uint32_t key){
        return EM_ASM_INT({
            const cache=Module['th175Png'];
            return cache && cache.ready($0>>>0) ? 1 : 0;
        },key);
    }
    // The texture for a file that needs no decoding: kept from an earlier load or made between frames.
    SDL_Texture *ready_texture(uint32_t key,uint32_t w,uint32_t h){
        if(!w || !h || w>2048 || h>2048)return nullptr;
        if(SDL_Texture *texture=take_shared(key,(int)w,(int)h))return texture;
        if(SDL_Texture *texture=take_released(key,(int)w,(int)h)){share(key,texture);return texture;}
        std::vector<unsigned char> level0;
        SDL_Texture *texture=take_preload(key,(int)w,(int)h,&level0);
        if(texture){
            ProbeGL::schedule_mips(key,std::move(level0),(int)w,(int)h);
            SDL_SetNumberProperty(SDL_GetTextureProperties(texture),"th175.key",key);
            share(key,texture);
        }
        return texture;
    }
    bool has_texture(uint32_t key)const{
        if(!key)return false;
        for(auto &r:released_)if(r.key==key)return true;
        return shared_.count(key) || preloaded_.count(key) || (loading_.texture && loading_.key==key);
    }
    // A PNG file's image from its header alone, when its texture is ready; empty otherwise.
    std::unique_ptr<Image> ready_image(uint32_t key,const std::vector<char> &header){
        if(!key || header.size()<24 || std::memcmp(header.data(),"\x89PNG\r\n\x1a\n\0\0\0\rIHDR",16))return {};
        cache_ready(key);
        const auto *p=(const unsigned char*)header.data();
        const auto be32=[](const unsigned char *s){return (uint32_t(s[0])<<24)|(s[1]<<16)|(s[2]<<8)|s[3];};
        SDL_Texture *texture=ready_texture(key,be32(p+16),be32(p+20));
        if(!texture)return {};
        std::unique_ptr<Image> image(new Image);image->frames.push_back(texture);image->delays.push_back(0);
        SDL_SetBooleanProperty(SDL_GetTextureProperties(texture),"th175.mip_chain",true);
        image->width=(int)be32(p+16);image->height=(int)be32(p+20);
        return image;
    }
#endif
    SDL_Texture *png(const std::vector<char> &bytes,uint32_t key=0) {
        SDL_Surface *surface=nullptr;
#ifdef __EMSCRIPTEN__
        // Only immutable mounted PNGs can seed this cache. All resource handles
        // stay on the ordinary loading path.
        const bool ready=key && bytes.size()>=24 && cache_ready(key);
        if(key && bytes.size()>=24){
            const auto *p=(const unsigned char*)bytes.data();
            const auto be32=[](const unsigned char *s){return (uint32_t(s[0])<<24)|(s[1]<<16)|(s[2]<<8)|s[3];};
            if(SDL_Texture *texture=ready_texture(key,be32(p+16),be32(p+20)))return texture;
        }
        if(ready){
            const auto *p=(const unsigned char*)bytes.data();
            const auto be32=[](const unsigned char *s){return (uint32_t(s[0])<<24)|(s[1]<<16)|(s[2]<<8)|s[3];};
            const uint32_t w=be32(p+16),h=be32(p+20);
            if(w && h && w<=2048 && h<=2048)surface=SDL_CreateSurface(w,h,SDL_PIXELFORMAT_RGBA32);
            if(surface && (surface->pitch!=(int)(w*4) || !EM_ASM_INT({
                return Module['th175Png'].take($0>>>0,$1,$2,$3,HEAPU8) ? 1 : 0;
            },key,w,h,surface->pixels))){
                SDL_DestroySurface(surface);surface=nullptr;
            }
        }
#else
        (void)key;
#endif
        if(!surface)surface=SDL_LoadPNG_IO(SDL_IOFromConstMem(bytes.data(),bytes.size()),true);
        if(!surface)throw std::runtime_error(error("SDL_LoadPNG_IO"));
        // The original uploads every image as R8G8B8A8; an RGB PNG (title/logo_01.png and
        // 43 others) gets alpha 255. Left as RGB24, SDL makes an RGBX texture whose alpha the
        // canvas shaders read as 0, and an alpha-blended plot draws nothing.
        if(surface->format!=SDL_PIXELFORMAT_RGBA32){
            SDL_Surface *rgba=SDL_ConvertSurface(surface,SDL_PIXELFORMAT_RGBA32);SDL_DestroySurface(surface);
            if(!rgba)throw std::runtime_error(error("SDL_ConvertSurface"));
            surface=rgba;
        }
#ifdef __EMSCRIPTEN__
        // A chain the shaders will want is worked out between frames from this copy.
        if(ProbeGL::wants_level0(key) && surface->pitch==surface->w*4){
            const auto *pixels=(const unsigned char*)surface->pixels;
            ProbeGL::schedule_mips(key,std::vector<unsigned char>(pixels,pixels+(size_t)surface->w*surface->h*4),surface->w,surface->h);
        }
#endif
        SDL_Texture *texture=SDL_CreateTextureFromSurface(renderer_,surface);
        SDL_DestroySurface(surface);
        if(!texture)throw std::runtime_error(error("SDL_CreateTextureFromSurface"));
        if(key)SDL_SetNumberProperty(SDL_GetTextureProperties(texture),"th175.key",key);
#ifdef __EMSCRIPTEN__
        share(key,texture);
#endif
        return texture;
    }
    SDL_Texture *dot() {
        SDL_Surface *surface=SDL_CreateSurface(1,1,SDL_PIXELFORMAT_RGBA32);
        if(!surface)throw std::runtime_error(error("SDL_CreateSurface"));
        SDL_FillSurfaceRect(surface,nullptr,0xffffffff);
        SDL_Texture *texture=SDL_CreateTextureFromSurface(renderer_,surface);SDL_DestroySurface(surface);
        if(!texture)throw std::runtime_error(error("SDL_CreateTextureFromSurface"));
        return texture;
    }
    void draw(SDL_Texture *texture,float x,float y,float w,float h) {
        SDL_FRect dest={x,y,w,h};
        if(!SDL_RenderTexture(renderer_,texture,nullptr,&dest))throw std::runtime_error(error("SDL_RenderTexture"));
    }
    void capture(const std::string &path) {
        SDL_Surface *surface=SDL_RenderReadPixels(renderer_,nullptr);
        if(!surface)throw std::runtime_error(error("SDL_RenderReadPixels"));
        bool bmp=path.size()>=4 && path.substr(path.size()-4)==".bmp";
        bool ok=bmp?SDL_SaveBMP(surface,path.c_str()):SDL_SavePNG(surface,path.c_str());SDL_DestroySurface(surface);
        if(!ok)throw std::runtime_error(error("SDL_SavePNG"));
    }
#ifndef __EMSCRIPTEN__
    // As frame_hash, read back one frame late so the GPU is never waited on (ProbeGL).
    bool frame_hash_async(int frame,int &done,std::string &hash){
        int w=0,h=0;if(!SDL_GetRenderOutputSize(renderer_,&w,&h))throw std::runtime_error(error("SDL_GetRenderOutputSize"));
        return gl().hash_window_async(frame,w,h,done,hash);
    }
#endif
    // The picture as the recorder's frame-hashes.txt hashes it (frame_capture.h):
    // MurmurHash3 x86_32 with seeds 0 and 0x9747b28c over one u32 R | G << 8 | B << 16
    // per pixel, rows top to bottom; 16 hex digits.
    std::string frame_hash() {
        SDL_Surface *surface=SDL_RenderReadPixels(renderer_,nullptr);
        if(!surface)throw std::runtime_error(error("SDL_RenderReadPixels"));
        if(surface->format!=SDL_PIXELFORMAT_RGBA32){
            SDL_Surface *rgba=SDL_ConvertSurface(surface,SDL_PIXELFORMAT_RGBA32);SDL_DestroySurface(surface);
            if(!rgba)throw std::runtime_error(error("SDL_ConvertSurface"));
            surface=rgba;
        }
        auto rotl=[](Uint32 x,int r){return (x<<r)|(x>>(32-r));};
        auto fmix=[](Uint32 h){h^=h>>16;h*=0x85ebca6bu;h^=h>>13;h*=0xc2b2ae35u;h^=h>>16;return h;};
        Uint32 h1=0,h2=0x9747b28cu,len=0;
        for(int y=0;y<surface->h;++y){
            const Uint8 *row=(const Uint8 *)surface->pixels+(size_t)y*surface->pitch;
            for(int x=0;x<surface->w;++x,row+=4){
                Uint32 k=(Uint32)row[0]|(Uint32)row[1]<<8|(Uint32)row[2]<<16;
                k*=0xcc9e2d51u;k=rotl(k,15);k*=0x1b873593u;
                h1^=k;h1=rotl(h1,13);h1=h1*5+0xe6546b64u;
                h2^=k;h2=rotl(h2,13);h2=h2*5+0xe6546b64u;
                len+=4;
            }
        }
        SDL_DestroySurface(surface);
        char out[17];snprintf(out,sizeof out,"%08x%08x",fmix(h1^len),fmix(h2^len));
        return out;
    }
    void verify_test_pixels() {
        SDL_Surface *surface=SDL_RenderReadPixels(renderer_,nullptr);
        if(!surface)throw std::runtime_error(error("SDL_RenderReadPixels"));
        Uint8 r,g,b,a;bool ok=SDL_ReadSurfacePixel(surface,0,0,&r,&g,&b,&a) && r==20 && g==30 && b==40 && a==255;
        ok=ok && SDL_ReadSurfacePixel(surface,40,40,&r,&g,&b,&a) && r==210 && g==60 && b==40 && a==255;
        SDL_DestroySurface(surface);
        if(!ok)throw std::runtime_error("SDL selftest pixel mismatch");
    }
    int queue_test_wav(const std::string &path) {
        SDL_AudioSpec source;Uint8 *pcm=nullptr;Uint32 length=0;
        if(!SDL_LoadWAV(path.c_str(),&source,&pcm,&length))throw std::runtime_error(error("SDL_LoadWAV"));
        SDL_AudioSpec dest={SDL_AUDIO_F32,2,48000};Uint8 *converted=nullptr;int bytes=0;
        bool ok=SDL_ConvertAudioSamples(&source,pcm,(int)length,&dest,&converted,&bytes);SDL_free(pcm);
        if(!ok)throw std::runtime_error(error("SDL_ConvertAudioSamples"));
        ok=SDL_PutAudioStreamData(audio_,converted,bytes);SDL_free(converted);
        if(!ok)throw std::runtime_error(error("SDL_PutAudioStreamData"));
        return bytes;
    }
    int queued() {return SDL_GetAudioStreamQueued(audio_);}
    void selftest(const std::string &png_path,const std::string &wav_path) {
        if(worklet_)throw std::runtime_error("the backend test plays through SDL audio");
        volume(0.25f);fullscreen(false);clear(20,30,40,255);
        SDL_Texture *texture=dot();SDL_SetTextureColorMod(texture,210,60,40);
        draw(texture,20,30,80,50);SDL_DestroyTexture(texture);
        verify_test_pixels();capture(png_path);present();
        int bytes=queue_test_wav(wav_path),first=queued();
        SDL_Delay(250);int last=queued();
        if(volume()!=0.25f || first<=0 || last>=first)throw std::runtime_error("SDL selftest: stream gain/consumption mismatch");
        printf("SDL_SELFTEST gain=%g queued_bytes=%d first=%d remaining=%d screenshot=%s\n",volume(),bytes,first,last,png_path.c_str());
    }
};
#endif
