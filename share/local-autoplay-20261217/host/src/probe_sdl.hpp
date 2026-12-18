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
        // `frames` keeps one texture per frame as well, for the rest of the host.
        SDL_Texture *strip=nullptr;bool combined=false;
        // Live images, for the host's --memstat report.
        static std::set<const Image*> &live(){static std::set<const Image*> images;return images;}
        Image(){live().insert(this);}
        Image(const Image&)=delete;Image &operator=(const Image&)=delete;
        ~Image(){live().erase(this);for(SDL_Texture *texture:frames)SDL_DestroyTexture(texture);if(strip)SDL_DestroyTexture(strip);}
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
    std::unique_ptr<Image> image(const std::vector<char> &bytes,bool combine=true) {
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
            SDL_Texture *texture=png(bytes);image->frames.push_back(texture);image->delays.push_back(0);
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
        SDL_AudioSpec spec={SDL_AUDIO_F32,2,48000};
        audio_=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&spec,nullptr,nullptr);
        if(!audio_)throw std::runtime_error(error("SDL_OpenAudioDeviceStream"));
        if(!SDL_ResumeAudioStreamDevice(audio_))throw std::runtime_error(error("SDL_ResumeAudioStreamDevice"));
        clear(0,0,0,255);present();
        printf("SDL video=%s audio=%s renderer=%s\n",SDL_GetCurrentVideoDriver(),SDL_GetCurrentAudioDriver(),SDL_GetRendererName(renderer_));
    }
    void volume(float value) {
        if(!SDL_SetAudioStreamGain(audio_,value))throw std::runtime_error(error("SDL_SetAudioStreamGain"));
        printf("SDL master_volume=%g verified=%g\n",value,SDL_GetAudioStreamGain(audio_));
    }
    float volume() {return SDL_GetAudioStreamGain(audio_);}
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
    bool gamepad(int slot,unsigned char state[16]){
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
    bool quit()const{return quit_;}
    // At most ~0.2 s waits for the device: a run faster than real time (oracle
    // replays) or a display above 60 Hz otherwise queued audio without bound
    // (about 4 KB per frame) and played it later and later.
    void queue_audio(const std::vector<float> &pcm){if(pcm.empty())return;
        if(SDL_GetAudioStreamQueued(audio_)>(int)(48000*2*sizeof(float)/5))return;
        if(!SDL_PutAudioStreamData(audio_,pcm.data(),pcm.size()*sizeof(float)))throw std::runtime_error(error("SDL_PutAudioStreamData"));}
    void present() {
        if(!SDL_RenderPresent(renderer_))throw std::runtime_error(error("SDL_RenderPresent"));

    }
    SDL_Texture *png(const std::vector<char> &bytes) {
        SDL_Surface *surface=SDL_LoadPNG_IO(SDL_IOFromConstMem(bytes.data(),bytes.size()),true);
        if(!surface)throw std::runtime_error(error("SDL_LoadPNG_IO"));
        // The original uploads every image as R8G8B8A8; an RGB PNG (title/logo_01.png and
        // 43 others) gets alpha 255. Left as RGB24, SDL makes an RGBX texture whose alpha the
        // canvas shaders read as 0, and an alpha-blended plot draws nothing.
        if(surface->format!=SDL_PIXELFORMAT_RGBA32){
            SDL_Surface *rgba=SDL_ConvertSurface(surface,SDL_PIXELFORMAT_RGBA32);SDL_DestroySurface(surface);
            if(!rgba)throw std::runtime_error(error("SDL_ConvertSurface"));
            surface=rgba;
        }
        SDL_Texture *texture=SDL_CreateTextureFromSurface(renderer_,surface);
        SDL_DestroySurface(surface);
        if(!texture)throw std::runtime_error(error("SDL_CreateTextureFromSurface"));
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
