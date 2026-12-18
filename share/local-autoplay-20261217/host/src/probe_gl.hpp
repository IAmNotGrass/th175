// Shader execution within SDL's GLES 2 renderer, on a GLES 3 context: WebGL 2 in the
// browser and a GLES 3.2 context on the desktop (eagler-touhou reconstruction.md asks for
// SDL3 + GLES 3 everywhere; SDL's desktop OpenGL renderer only gives a legacy
// compatibility context). TH175_GLES marks what the two share; __EMSCRIPTEN__ is left
// for what WebGL 2 lacks (GLES 3.2's precise and fma).
#ifndef TH175_PROBE_GL_HPP
#define TH175_PROBE_GL_HPP
#define TH175_GLES 1
#include <SDL3/SDL.h>
#include <GLES3/gl3.h>
#include "probe_gl_exact.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

class ProbeGL {
#define GL_FN(result,name,args) using name##Type=result (*)args;name##Type name=nullptr;
    GL_FN(const GLubyte*,GetString,(GLenum))
    GL_FN(void,GetIntegerv,(GLenum,GLint*))
    GL_FN(void,GetBooleanv,(GLenum,GLboolean*))
    GL_FN(GLboolean,IsEnabled,(GLenum))
    GL_FN(GLenum,GetError,())
    GL_FN(void,Enable,(GLenum)) GL_FN(void,Disable,(GLenum))
    GL_FN(void,BlendFuncSeparate,(GLenum,GLenum,GLenum,GLenum))
    GL_FN(void,BlendEquationSeparate,(GLenum,GLenum))
    GL_FN(void,ColorMask,(GLboolean,GLboolean,GLboolean,GLboolean))
    GL_FN(GLuint,CreateShader,(GLenum))
    GL_FN(void,ShaderSource,(GLuint,GLsizei,const GLchar*const*,const GLint*))
    GL_FN(void,CompileShader,(GLuint))
    GL_FN(void,GetShaderiv,(GLuint,GLenum,GLint*))
    GL_FN(void,GetShaderInfoLog,(GLuint,GLsizei,GLsizei*,GLchar*))
    GL_FN(void,DeleteShader,(GLuint))
    GL_FN(GLuint,CreateProgram,())
    GL_FN(void,AttachShader,(GLuint,GLuint)) GL_FN(void,LinkProgram,(GLuint))
    GL_FN(void,GetProgramiv,(GLuint,GLenum,GLint*))
    GL_FN(void,GetProgramInfoLog,(GLuint,GLsizei,GLsizei*,GLchar*))
    GL_FN(void,DeleteProgram,(GLuint)) GL_FN(void,UseProgram,(GLuint))
    GL_FN(void,GetActiveUniform,(GLuint,GLuint,GLsizei,GLsizei*,GLint*,GLenum*,GLchar*))
    GL_FN(GLint,GetUniformLocation,(GLuint,const GLchar*))
    GL_FN(void,GetActiveUniformsiv,(GLuint,GLsizei,const GLuint*,GLenum,GLint*))
    GL_FN(void,GetActiveUniformBlockiv,(GLuint,GLuint,GLenum,GLint*))
    GL_FN(void,UniformBlockBinding,(GLuint,GLuint,GLuint))
    GL_FN(void,BindBufferBase,(GLenum,GLuint,GLuint))
    GL_FN(void,BindBufferRange,(GLenum,GLuint,GLuint,GLintptr,GLsizeiptr))
    GL_FN(void,GetInteger64i_v,(GLenum,GLuint,GLint64*))
    GL_FN(void,Uniform1i,(GLint,GLint)) GL_FN(void,Uniform2f,(GLint,GLfloat,GLfloat))
    GL_FN(void,GenVertexArrays,(GLsizei,GLuint*)) GL_FN(void,BindVertexArray,(GLuint)) GL_FN(void,DeleteVertexArrays,(GLsizei,const GLuint*))
    GL_FN(void,GenBuffers,(GLsizei,GLuint*)) GL_FN(void,BindBuffer,(GLenum,GLuint)) GL_FN(void,BufferData,(GLenum,GLsizeiptr,const void*,GLenum)) GL_FN(void,DeleteBuffers,(GLsizei,const GLuint*))
    GL_FN(void,EnableVertexAttribArray,(GLuint)) GL_FN(void,VertexAttribPointer,(GLuint,GLint,GLenum,GLboolean,GLsizei,const void*))
    GL_FN(void,GenFramebuffers,(GLsizei,GLuint*)) GL_FN(void,BindFramebuffer,(GLenum,GLuint)) GL_FN(void,FramebufferTexture2D,(GLenum,GLenum,GLenum,GLuint,GLint)) GL_FN(GLenum,CheckFramebufferStatus,(GLenum)) GL_FN(void,DeleteFramebuffers,(GLsizei,const GLuint*))
    GL_FN(void,GenSamplers,(GLsizei,GLuint*)) GL_FN(void,SamplerParameteri,(GLuint,GLenum,GLint)) GL_FN(void,BindSampler,(GLuint,GLuint)) GL_FN(void,DeleteSamplers,(GLsizei,const GLuint*))
    GL_FN(void,ActiveTexture,(GLenum)) GL_FN(void,BindTexture,(GLenum,GLuint)) GL_FN(void,GetIntegeri_v,(GLenum,GLuint,GLint*))
    GL_FN(void,Viewport,(GLint,GLint,GLsizei,GLsizei)) GL_FN(void,Scissor,(GLint,GLint,GLsizei,GLsizei)) GL_FN(void,DrawArrays,(GLenum,GLint,GLsizei))
    GL_FN(void,ClearColor,(GLfloat,GLfloat,GLfloat,GLfloat)) GL_FN(void,Clear,(GLbitfield))
    GL_FN(void,ClearBufferfv,(GLenum,GLint,const GLfloat*))
    GL_FN(void,PixelStorei,(GLenum,GLint))
    GL_FN(void,ReadPixels,(GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,void*))
    GL_FN(void,TexImage2D,(GLenum,GLint,GLint,GLsizei,GLsizei,GLint,GLenum,GLenum,const void*))
#ifndef __EMSCRIPTEN__
    GL_FN(void*,MapBufferRange,(GLenum,GLintptr,GLsizeiptr,GLbitfield)) GL_FN(GLboolean,UnmapBuffer,(GLenum))
#endif
#undef GL_FN
    SDL_Renderer *renderer_;SDL_GLContext context_;
    GLuint vao_=0,vbo_=0,ubo_=0,fbo_=0,sampler_=0,default_sampler_=0,default_mip_sampler_=0;
    // Canvas outputs whose framebuffer has been checked once (an SDL target texture keeps its
    // format), and the count of batch error checks: both queries wait for the GPU process.
    std::unordered_set<GLuint> complete_;unsigned error_checks_=0;
    GLuint pack_[2]={};int pack_frame_[2]={-1,-1},pack_w_[2]={},pack_h_[2]={};
    SDL_Texture *zero_=nullptr;  // 1x1 (0,0,0,0) for shader slots no texture is bound to
    std::array<int32_t,4> scissor_={{0,0,0,0}};std::array<int,2> scissor_screen_={{1,1}};bool scissor_on_=false;
    // What raw GL hands back to SDL's renderer. Bindings, the viewport and the enables are read
    // back: WebGL answers those from its own bookkeeping. Nothing else is, since any other query
    // waits for the GPU process (0.2-0.7 ms each in Chrome, ~30 per batch). The scissor box,
    // blend function and equation and clear colour need no restoring: SDL_FlushRenderer, which
    // starts every batch (activate), marks SDL's copies stale and SDL sets them again before
    // it next draws. The colour mask and pack state go back to the only values they hold
    // outside a batch (SDL sets pack alignment 1 when it starts and never changes either), and
    // uniform buffers are only ever bound whole.
    struct State {
        ProbeGL &g;GLint program,draw,read,viewport[4],vao,array,active,texture[4],sampler[4],packbuffer;GLint uniformbuffer,uniformslot;
#ifdef TH175_GLES
        const GLenum caps[4]={GL_BLEND,GL_SCISSOR_TEST,GL_DEPTH_TEST,GL_CULL_FACE};
#else
        const GLenum caps[5]={GL_BLEND,GL_SCISSOR_TEST,GL_DEPTH_TEST,GL_CULL_FACE,GL_FRAMEBUFFER_SRGB};
#endif
        GLboolean enabled[sizeof(caps)/sizeof(*caps)];
        State(ProbeGL &gl):g(gl) {
            g.GetIntegerv(GL_CURRENT_PROGRAM,&program);g.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);g.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
            g.GetIntegerv(GL_VIEWPORT,viewport);g.GetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);g.GetIntegerv(GL_ARRAY_BUFFER_BINDING,&array);
            g.GetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&packbuffer);g.GetIntegerv(GL_ACTIVE_TEXTURE,&active);
            for(int i=0;i<4;++i){g.ActiveTexture(GL_TEXTURE0+i);g.GetIntegerv(GL_TEXTURE_BINDING_2D,&texture[i]);
#ifdef TH175_GLES
                // WebGL2 queries sampler binding on the active texture unit;
                // getIndexedParameter only accepts UBO/transform-feedback slots.
                g.GetIntegerv(GL_SAMPLER_BINDING,&sampler[i]);
#else
                g.GetIntegeri_v(GL_SAMPLER_BINDING,i,&sampler[i]);
#endif
            }
            g.GetIntegerv(GL_UNIFORM_BUFFER_BINDING,&uniformbuffer);g.GetIntegeri_v(GL_UNIFORM_BUFFER_BINDING,0,&uniformslot);
            for(size_t i=0;i<sizeof(caps)/sizeof(*caps);++i)enabled[i]=g.IsEnabled(caps[i]);
        }
        ~State() {
            g.UseProgram(program);g.BindFramebuffer(GL_DRAW_FRAMEBUFFER,draw);g.BindFramebuffer(GL_READ_FRAMEBUFFER,read);g.Viewport(viewport[0],viewport[1],viewport[2],viewport[3]);
            g.BindVertexArray(vao);g.BindBuffer(GL_ARRAY_BUFFER,array);g.BindBuffer(GL_PIXEL_PACK_BUFFER,packbuffer);g.PixelStorei(GL_PACK_ALIGNMENT,1);g.PixelStorei(GL_PACK_ROW_LENGTH,0);g.PixelStorei(GL_PACK_SKIP_ROWS,0);g.PixelStorei(GL_PACK_SKIP_PIXELS,0);
            g.BindBufferBase(GL_UNIFORM_BUFFER,0,uniformslot);g.BindBuffer(GL_UNIFORM_BUFFER,uniformbuffer);
            for(int i=0;i<4;++i){g.ActiveTexture(GL_TEXTURE0+i);g.BindTexture(GL_TEXTURE_2D,texture[i]);g.BindSampler(i,sampler[i]);}g.ActiveTexture(active);
            g.ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);for(size_t i=0;i<sizeof(caps)/sizeof(*caps);++i){if(enabled[i])g.Enable(caps[i]);else g.Disable(caps[i]);}
        }
    };
    GLuint stage(GLenum type,const std::string &source) {
        GLuint shader=CreateShader(type);const GLchar *text=source.c_str();ShaderSource(shader,1,&text,nullptr);CompileShader(shader);
        GLint ok;GetShaderiv(shader,GL_COMPILE_STATUS,&ok);
        if(!ok){char log[8192]={};GetShaderInfoLog(shader,sizeof(log),nullptr,log);DeleteShader(shader);throw std::runtime_error(std::string("GL shader compile: ")+log);}return shader;
    }
    void activate() {
        if(!SDL_FlushRenderer(renderer_))throw std::runtime_error(SDL_GetError());
        if(SDL_GL_GetCurrentContext()!=context_)throw std::runtime_error("SDL OpenGL renderer context is not current");
    }
    ProbeGL &prepare_draw_batch(SDL_Texture *target) {
        if(SDL_GetRenderTarget(renderer_)!=target)throw std::runtime_error("canvas SDL target is not selected");
        // SDL may change texture bindings while creating the fallback texture.
        if(!zero_){zero_=SDL_CreateTexture(renderer_,SDL_PIXELFORMAT_ABGR8888,SDL_TEXTUREACCESS_STATIC,1,1);
            const unsigned char none[4]={0,0,0,0};if(!zero_ || !SDL_UpdateTexture(zero_,nullptr,none,4))throw std::runtime_error("cannot create the unbound-slot texture");}
        activate();
        return *this;
    }
    // An image file (ProbeSDL marks them "th175.mip_chain") gets its mip chain the first
    // time a shader reads it on units 1-3: the original's default sampler there is
    // trilinear with no LOD limit, and its image textures carry every level.
    // The original's levels (recorder --capture-draws, -tK-mMM.cap) are a bilinear
    // resample of the previous level in float32: texel c reads as c * (1/255.0f), each
    // axis samples at i*r + (r-1)/2 (r = old/new size), a(1-t)+bt across the row pair
    // then down the column pair, and the result is rounded half to even from v*255.
    // That is every texel of the halving levels; a 45 -> 22 step differs in about 1 in
    // 1,000 channels (notes/28 round 7).
    static std::vector<unsigned char> mip_level(const std::vector<unsigned char> &in,int w,int h,int nw,int nh){
        struct Tap{int i0,i1;float t;};
        auto taps=[](int n,int m){std::vector<Tap> out((size_t)m);const float r=(float)n/(float)m;const float half=(r-1.0f)*0.5f;
            for(int i=0;i<m;++i){const float p=(float)i*r;const float s=p+half;const float base=std::floor(s);const int i0=(int)base;const float t=s-base;
                out[(size_t)i]={std::max(i0,0),std::min(i0+1,n-1),t};}
            return out;};
        auto lerp=[](float a,float b,float t){const float u=1.0f-t;const float x=a*u;const float y=b*t;return x+y;};
        static float unit[256];static bool ready=false;if(!ready){const float inv=1.0f/255.0f;for(int c=0;c<256;++c)unit[c]=(float)c*inv;ready=true;}
        std::vector<Tap> tx=taps(w,nw),ty=taps(h,nh);std::vector<unsigned char> out((size_t)nw*nh*4);
        for(int y=0;y<nh;++y)for(int x=0;x<nw;++x)for(int c=0;c<4;++c){
            const Tap &u=tx[(size_t)x],&v=ty[(size_t)y];
            auto at=[&](int xx,int yy){return unit[in[((size_t)yy*w+xx)*4+c]];};
            const float top=lerp(at(u.i0,v.i0),at(u.i1,v.i0),u.t),bottom=lerp(at(u.i0,v.i1),at(u.i1,v.i1),u.t);
            const float value=lerp(top,bottom,v.t)*255.0f;
            out[((size_t)y*nw+x)*4+c]=(unsigned char)std::nearbyint(value);
        }
        return out;
    }
    bool ensure_mips(SDL_Texture *source,GLuint id){
        SDL_PropertiesID props=SDL_GetTextureProperties(source);
        if(!SDL_GetBooleanProperty(props,"th175.mip_chain",false))return false;
        if(SDL_GetBooleanProperty(props,"th175.mipmapped",false))return true;
        float fw=0,fh=0;if(!SDL_GetTextureSize(source,&fw,&fh))throw std::runtime_error(SDL_GetError());
        int w=(int)fw,h=(int)fh;std::vector<unsigned char> level((size_t)w*h*4);
        // Level 0 back from the GPU (GLES has no glGetTexImage), through a private framebuffer.
        // Every pack/unpack setting is reset for these transfers and restored after (SDL's
        // own readbacks leave e.g. GL_PACK_ROW_LENGTH set).
        const GLenum store[]={GL_PACK_ALIGNMENT,GL_PACK_ROW_LENGTH,GL_PACK_SKIP_ROWS,GL_PACK_SKIP_PIXELS,
                              GL_UNPACK_ALIGNMENT,GL_UNPACK_ROW_LENGTH,GL_UNPACK_SKIP_ROWS,GL_UNPACK_SKIP_PIXELS,GL_UNPACK_IMAGE_HEIGHT,GL_UNPACK_SKIP_IMAGES};
        GLint saved[10];for(int i=0;i<10;++i){GetIntegerv(store[i],&saved[i]);PixelStorei(store[i],store[i]==GL_PACK_ALIGNMENT || store[i]==GL_UNPACK_ALIGNMENT?1:0);}
        GLint fb,active,bound,packbuffer,unpackbuffer;GetIntegerv(GL_FRAMEBUFFER_BINDING,&fb);GetIntegerv(GL_ACTIVE_TEXTURE,&active);
        GetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&packbuffer);GetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING,&unpackbuffer);
        BindBuffer(GL_PIXEL_PACK_BUFFER,0);BindBuffer(GL_PIXEL_UNPACK_BUFFER,0);
        GLuint read=0;GenFramebuffers(1,&read);BindFramebuffer(GL_FRAMEBUFFER,read);FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,id,0);
        ReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,level.data());
        BindFramebuffer(GL_FRAMEBUFFER,(GLuint)fb);DeleteFramebuffers(1,&read);
        ActiveTexture(GL_TEXTURE3);GetIntegerv(GL_TEXTURE_BINDING_2D,&bound);BindTexture(GL_TEXTURE_2D,id);
        // TH175_MIPDUMP=DIR also writes every level as DIR/mip-<texture>-<level>.rgba (u32 width, height, RGBA).
        const char *dump=getenv("TH175_MIPDUMP");
        for(int n=0;;++n){
            if(dump){std::string path=std::string(dump)+"/mip-"+std::to_string(id)+"-"+std::to_string(n)+".rgba";
                if(FILE *out=fopen(path.c_str(),"wb")){uint32_t head[2]={(uint32_t)w,(uint32_t)h};fwrite(head,4,2,out);fwrite(level.data(),1,level.size(),out);fclose(out);}}
            if(w==1 && h==1)break;
            const int nw=std::max(w/2,1),nh=std::max(h/2,1);level=mip_level(level,w,h,nw,nh);w=nw;h=nh;
#ifdef TH175_GLES
            TexImage2D(GL_TEXTURE_2D,n+1,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,level.data());
#else
            TexImage2D(GL_TEXTURE_2D,n+1,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,level.data());
#endif
        }
        for(int i=0;i<10;++i)PixelStorei(store[i],saved[i]);
        BindBuffer(GL_PIXEL_PACK_BUFFER,(GLuint)packbuffer);BindBuffer(GL_PIXEL_UNPACK_BUFFER,(GLuint)unpackbuffer);
        BindTexture(GL_TEXTURE_2D,(GLuint)bound);ActiveTexture((GLenum)active);
        SDL_SetBooleanProperty(props,"th175.mipmapped",true);
        return true;
    }
    static GLuint texture(SDL_Texture *texture) {
#ifdef TH175_GLES
        Sint64 id=SDL_GetNumberProperty(SDL_GetTextureProperties(texture),SDL_PROP_TEXTURE_OPENGLES2_TEXTURE_NUMBER,0);
#else
        Sint64 id=SDL_GetNumberProperty(SDL_GetTextureProperties(texture),SDL_PROP_TEXTURE_OPENGL_TEXTURE_NUMBER,0);
#endif
        SDL_PropertiesID props=SDL_GetTextureProperties(texture);
        if(id<=0)throw std::runtime_error("SDL texture has no OpenGL texture object; use a renderer-native format");
#ifndef TH175_GLES
        if(SDL_GetNumberProperty(props,SDL_PROP_TEXTURE_OPENGL_TEXTURE_TARGET_NUMBER,0)!=GL_TEXTURE_2D || SDL_GetFloatProperty(props,SDL_PROP_TEXTURE_OPENGL_TEX_W_FLOAT,0)!=1 || SDL_GetFloatProperty(props,SDL_PROP_TEXTURE_OPENGL_TEX_H_FLOAT,0)!=1)throw std::runtime_error("shader texture requires normalized GL_TEXTURE_2D coordinates");
#else
        if(SDL_GetNumberProperty(props,SDL_PROP_TEXTURE_OPENGLES2_TEXTURE_TARGET_NUMBER,GL_TEXTURE_2D)!=GL_TEXTURE_2D)throw std::runtime_error("WebGL requires a 2D texture");
#endif
        return (GLuint)id;
    }
public:
    // Raw GL owns the context until the batch ends. Restore SDL's bindings
    // before returning to SDL, including when a draw throws.
    class DrawBatch {
        friend class ProbeGL;
        ProbeGL &gl_;
        State state_;
        const bool has_window_target_;
        SDL_Texture *target_=nullptr;
        GLuint output_=0;

        void select_target(SDL_Texture *target) {
            if(target==target_)return;
            if(target){
                output_=texture(target);
                gl_.BindFramebuffer(GL_FRAMEBUFFER,gl_.fbo_);
                gl_.FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,output_,0);
                if(!gl_.complete_.count(output_)){
                    if(gl_.CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)throw std::runtime_error("canvas framebuffer incomplete");
                    gl_.complete_.insert(output_);
                }
            }else{
                if(!has_window_target_)throw std::runtime_error("canvas batch started without a window target");
                gl_.BindFramebuffer(GL_DRAW_FRAMEBUFFER,state_.draw);
                gl_.BindFramebuffer(GL_READ_FRAMEBUFFER,state_.read);
                output_=0;
            }
            target_=target;
        }
    public:
        DrawBatch(ProbeGL &gl,SDL_Texture *target):gl_(gl),state_(gl.prepare_draw_batch(target)),has_window_target_(!target) {
            select_target(target);
        }
        DrawBatch(const DrawBatch&)=delete;
        DrawBatch &operator=(const DrawBatch&)=delete;
        void clear(SDL_Texture *target) {
            select_target(target);
            gl_.Disable(GL_SCISSOR_TEST);
            gl_.ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
            const GLfloat transparent[4]={};
            gl_.ClearBufferfv(GL_COLOR,0,transparent);
        }
        void check_error() const {
#ifdef __EMSCRIPTEN__
            // The error flag stays set until read, so looking once a second (60 batches) still
            // reports an error, a little after the draw that raised it.
            if(gl_.error_checks_++%60)return;
#endif
            GLenum error=gl_.GetError();if(error!=GL_NO_ERROR)throw std::runtime_error("OpenGL canvas draw error: "+std::to_string(error));
        }
    };
    struct Shader {
        ProbeGL *owner;GLuint program=0;GLint block_bytes=0;std::vector<GLint> samplers;std::vector<int> sampler_units;std::vector<float> values;
        std::string name;   // the .fx path, for --trace-frame
        GLint tie=-1;       // th175_tie: unit 0's size when it is point-sampled, for the sampler's rounding (see tie_lookups)
        explicit Shader(ProbeGL *gl):owner(gl){}~Shader(){if(program)owner->DeleteProgram(program);}
        Shader(const Shader&)=delete;
        void clear(){values.clear();}
        void push(float value){if(values.size()>=4096)throw std::runtime_error("shader constant limit exceeded");values.push_back(value);}
        // values holds the 4-byte words of the constant buffer: an integer constant is
        // stored as its bits (copies keep them; nothing does arithmetic on values).
        void push_bits(uint32_t bits){float value;std::memcpy(&value,&bits,4);push(value);}
    };
    explicit ProbeGL(SDL_Renderer *renderer):renderer_(renderer),context_(SDL_GL_GetCurrentContext()) {
#ifdef TH175_GLES
        if(std::string(SDL_GetRendererName(renderer))!="opengles2" || !context_)throw std::runtime_error("pixel shaders require the GLES renderer (WebGL2 in a browser)");
#else
        if(std::string(SDL_GetRendererName(renderer))!="opengl" || !context_)throw std::runtime_error("pixel shaders require the desktop OpenGL renderer");
#endif
#define LOAD(name) name=reinterpret_cast<name##Type>(SDL_GL_GetProcAddress("gl" #name));if(!name)throw std::runtime_error("OpenGL function unavailable: gl" #name);
        LOAD(GetString) LOAD(GetIntegerv) LOAD(GetBooleanv) LOAD(IsEnabled) LOAD(GetError) LOAD(Enable) LOAD(Disable) LOAD(ColorMask) LOAD(BlendFuncSeparate) LOAD(BlendEquationSeparate)
        LOAD(CreateShader) LOAD(ShaderSource) LOAD(CompileShader) LOAD(GetShaderiv) LOAD(GetShaderInfoLog) LOAD(DeleteShader)
        LOAD(CreateProgram) LOAD(AttachShader) LOAD(LinkProgram) LOAD(GetProgramiv) LOAD(GetProgramInfoLog) LOAD(DeleteProgram) LOAD(UseProgram)
        LOAD(GetActiveUniform) LOAD(GetUniformLocation) LOAD(Uniform1i) LOAD(Uniform2f)
        LOAD(GetActiveUniformsiv) LOAD(GetActiveUniformBlockiv) LOAD(UniformBlockBinding) LOAD(BindBufferBase) LOAD(BindBufferRange) LOAD(GetInteger64i_v)
        LOAD(GenVertexArrays) LOAD(BindVertexArray) LOAD(DeleteVertexArrays) LOAD(GenBuffers) LOAD(BindBuffer) LOAD(BufferData) LOAD(DeleteBuffers) LOAD(EnableVertexAttribArray) LOAD(VertexAttribPointer)
        LOAD(TexImage2D) LOAD(GenFramebuffers) LOAD(BindFramebuffer) LOAD(FramebufferTexture2D) LOAD(CheckFramebufferStatus) LOAD(DeleteFramebuffers)
        LOAD(GenSamplers) LOAD(SamplerParameteri) LOAD(BindSampler) LOAD(DeleteSamplers) LOAD(ActiveTexture) LOAD(BindTexture) LOAD(GetIntegeri_v)
        LOAD(Viewport) LOAD(Scissor) LOAD(DrawArrays) LOAD(ClearColor) LOAD(Clear) LOAD(ClearBufferfv) LOAD(PixelStorei) LOAD(ReadPixels)
#ifndef __EMSCRIPTEN__
        LOAD(MapBufferRange) LOAD(UnmapBuffer)
#endif
#undef LOAD
        GLint major=0,minor=0;GetIntegerv(GL_MAJOR_VERSION,&major);GetIntegerv(GL_MINOR_VERSION,&minor);
#ifdef TH175_GLES
        if(major<3)throw std::runtime_error("WebGL2 / GLES 3.0 is required for pixel shaders");
#else
        if(major<3 || (major==3 && minor<3))throw std::runtime_error("OpenGL 3.3 is required for pixel shaders");
#endif
        activate();State state(*this);GenVertexArrays(1,&vao_);GenBuffers(1,&vbo_);GenBuffers(1,&ubo_);GenFramebuffers(1,&fbo_);GenSamplers(1,&sampler_);
        SamplerParameteri(sampler_,GL_TEXTURE_MIN_FILTER,GL_NEAREST);SamplerParameteri(sampler_,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        SamplerParameteri(sampler_,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);SamplerParameteri(sampler_,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        // composition binds a sampler to slot 0 only (the canvas filter); a shader's
        // textures 1-3 read through D3D11's default sampler state: linear, clamp
        // (recorder per-draw capture, notes/28 round 6).
        GenSamplers(1,&default_sampler_);
        SamplerParameteri(default_sampler_,GL_TEXTURE_MIN_FILTER,GL_LINEAR);SamplerParameteri(default_sampler_,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        SamplerParameteri(default_sampler_,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);SamplerParameteri(default_sampler_,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        // The default sampler is trilinear with no LOD limit, and image textures carry a
        // full mip chain in the original (graphics_dx11 loads them through d3dx11), so an
        // image read on units 1-3 samples its mips (notes/28 round 7).
        GenSamplers(1,&default_mip_sampler_);
        SamplerParameteri(default_mip_sampler_,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);SamplerParameteri(default_mip_sampler_,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        SamplerParameteri(default_mip_sampler_,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);SamplerParameteri(default_mip_sampler_,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        printf("GL shader backend version=%s\n",GetString(GL_VERSION));
    }
    ~ProbeGL(){if(zero_)SDL_DestroyTexture(zero_);if(sampler_)DeleteSamplers(1,&sampler_);if(default_sampler_)DeleteSamplers(1,&default_sampler_);if(default_mip_sampler_)DeleteSamplers(1,&default_mip_sampler_);if(fbo_)DeleteFramebuffers(1,&fbo_);if(ubo_)DeleteBuffers(1,&ubo_);if(vbo_)DeleteBuffers(1,&vbo_);if(vao_)DeleteVertexArrays(1,&vao_);if(pack_[0])DeleteBuffers(2,pack_);}
    // The picture hash of frame_capture.h (MurmurHash3 x86_32, seeds 0 and 0x9747b28c, one
    // u32 R | G << 8 | B << 16 per pixel, rows top to bottom) over RGBA rows.
    static std::string picture_hash(const unsigned char *pixels,int width,int height,size_t stride,bool bottom_up){
        auto rotl=[](uint32_t x,int r){return (x<<r)|(x>>(32-r));};
        auto fmix=[](uint32_t h){h^=h>>16;h*=0x85ebca6bu;h^=h>>13;h*=0xc2b2ae35u;h^=h>>16;return h;};
        uint32_t h1=0,h2=0x9747b28cu,len=0;
        for(int y=0;y<height;++y){
            const unsigned char *row=pixels+(size_t)(bottom_up?height-1-y:y)*stride;
            for(int x=0;x<width;++x,row+=4){
                uint32_t k=(uint32_t)row[0]|(uint32_t)row[1]<<8|(uint32_t)row[2]<<16;
                k*=0xcc9e2d51u;k=rotl(k,15);k*=0x1b873593u;
                h1^=k;h1=rotl(h1,13);h1=h1*5+0xe6546b64u;
                h2^=k;h2=rotl(h2,13);h2=h2*5+0xe6546b64u;
                len+=4;
            }
        }
        char out[17];snprintf(out,sizeof out,"%08x%08x",fmix(h1^len),fmix(h2^len));
        return out;
    }
#ifndef __EMSCRIPTEN__
    // The window's picture (the frame just drawn), hashed without waiting for the GPU: this
    // frame is read into one of two pixel pack buffers and the other one, holding the frame
    // before, is mapped and hashed. frame < 0 only collects the last one. Returns true with
    // done/hash set when a frame was hashed.
    bool hash_window_async(int frame,int width,int height,int &done,std::string &hash){
        activate();State state(*this);
        if(!pack_[0])GenBuffers(2,pack_);
        int mine=frame>=0?(frame&1):-1;
        BindFramebuffer(GL_READ_FRAMEBUFFER,0);
        PixelStorei(GL_PACK_ALIGNMENT,1);PixelStorei(GL_PACK_ROW_LENGTH,0);PixelStorei(GL_PACK_SKIP_ROWS,0);PixelStorei(GL_PACK_SKIP_PIXELS,0);
        if(mine>=0){
            BindBuffer(GL_PIXEL_PACK_BUFFER,pack_[mine]);
            if(pack_w_[mine]!=width||pack_h_[mine]!=height){BufferData(GL_PIXEL_PACK_BUFFER,(GLsizeiptr)width*height*4,nullptr,GL_STREAM_READ);pack_w_[mine]=width;pack_h_[mine]=height;}
            ReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
            pack_frame_[mine]=frame;
        }
        bool got=false;
        for(int i=0;i<2;++i){
            if(i==mine || pack_frame_[i]<0 || (mine>=0 && pack_frame_[i]>frame))continue;
            BindBuffer(GL_PIXEL_PACK_BUFFER,pack_[i]);
            const auto *pixels=(const unsigned char*)MapBufferRange(GL_PIXEL_PACK_BUFFER,0,(GLsizeiptr)pack_w_[i]*pack_h_[i]*4,GL_MAP_READ_BIT);
            if(!pixels)throw std::runtime_error("cannot map the frame readback buffer");
            hash=picture_hash(pixels,pack_w_[i],pack_h_[i],(size_t)pack_w_[i]*4,true);
            UnmapBuffer(GL_PIXEL_PACK_BUFFER);
            done=pack_frame_[i];pack_frame_[i]=-1;got=true;
        }
        GLenum error=GetError();if(error!=GL_NO_ERROR)throw std::runtime_error("frame readback error "+std::to_string(error));
        return got;
    }
#endif
    // Point sampling near a texel boundary: the original's sampler (D3D11 through DXVK
    // on this GPU) truncates the normalized coordinate to 22 fractional bits, scales it
    // by the texture size and rounds that to the nearest 1/256 of a texel before taking
    // its floor, so a sample a little less than 1/512 of a texel below a boundary takes
    // the next texel (a sprite at a half pixel, a 0.5x scale, the liquid canvas at
    // x + 0.5, the edges of rotated sprites). The sampler here truncates. Every lookup on
    // texture unit 0 (the only point-sampled one) therefore picks the texel the same way,
    // in integers (a float product is too coarse near a tie), and reads it at its centre
    // when th175_tie holds the texture size (the canvas filter is point); it is 0
    // otherwise. Only the lookup moves: shaders that compute with the coordinate itself
    // (fades, the fireballs' polar mapping) are unchanged (notes/28 rounds 7, 9, 11 and
    // 16). TH175_NO_TIE_BIAS turns it off for comparison.
    static std::string tie_lookups(const std::string &fragment){
        std::vector<std::string> unit0;
        for(size_t at=fragment.find("uniform sampler2D ");at!=std::string::npos;at=fragment.find("uniform sampler2D ",at+1)){
            size_t start=at+18,end=fragment.find(';',start);if(end==std::string::npos)break;
            std::string name=fragment.substr(start,end-start);size_t c=name.find("Combined");int unit=0;
            if(c!=std::string::npos){size_t digit=name.find_first_of("0123456789",c+8);if(digit!=std::string::npos)unit=name[digit]-'0';}
            if(unit==0)unit0.push_back(name);
        }
        size_t main_at=fragment.find("void main(");
        if(unit0.empty() || main_at==std::string::npos)return fragment;
        std::string out=fragment.substr(0,main_at)+
            // highp: ESSL shaders may default to mediump, too coarse for 1/256 of a texel.
            "uniform highp vec2 th175_tie;\n"
            // round(trunc(c * 2^22) * size / 2^14) in 1/256 texels, split so no product passes 32 bits;
            // coordinates outside [0, 1) (left to the sampler's addressing) keep the plain rounding.
            "highp float th175_point1(highp float c,highp float w){\n"
            " if(c<0.0||c>=1.0)return (floor(floor(c*w*256.0+0.5)/256.0)+0.5)/w;\n"
            " highp uint t=uint(c*4194304.0),n=uint(w),a=(t>>12u)*n,b=(t&4095u)*n+8192u;\n"
            " highp uint q=(a>>2u)+((((a&3u)<<12u)+b)>>14u);\n"
            " return (float(q>>8u)+0.5)/w;}\n"
            "highp vec2 th175_point(highp vec2 c){if(th175_tie.x<=0.0)return c;return vec2(th175_point1(c.x,th175_tie.x),th175_point1(c.y,th175_tie.y));}\n"
            "highp vec4 th175_texture(highp sampler2D s,highp vec2 c){return texture(s,th175_point(c));}\n"
            "highp vec4 th175_textureLod(highp sampler2D s,highp vec2 c,highp float l){return textureLod(s,th175_point(c),l);}\n"+fragment.substr(main_at);
        for(auto &name:unit0)for(const char *fn:{"texture(","textureLod("}){
            std::string from=std::string(fn)+name+",",to=std::string("th175_")+fn+name+",";
            for(size_t at=out.find(from,main_at);at!=std::string::npos;at=out.find(from,at+to.size()))out.replace(at,from.size(),to);
        }
        return out;
    }
    // HLSL atan2: the original compiles its .fx at run time with D3DX11CompileFromMemory
    // (d3dx11_43, so Microsoft's d3dcompiler_43), which expands atan2 into a fixed
    // polynomial and quadrant fixes; the GL driver's atan differs from it in the last
    // bits, and the sphere's linear lookups turn that into scattered +-1 pixels (notes/28
    // round 14). Two-argument atan calls get that expansion, instruction for instruction.
    //
    // sin/cos: fxc leaves them as the DXBC sincos instruction, and DXVK (the original runs
    // on DXVK here) lowers sincos to its own approximation instead of the driver's sin and
    // cos: |x| * 4/pi split into octant and fraction, an odd polynomial with fma for
    // sin(t*pi/4), the other function as sqrt(1 - s*s) by inversesqrt, then the octant's
    // swap and signs (the SPIR-V it emits for liquid0.fx, notes/28 round 15). Its error is
    // about 2e-4, so the liquid's refraction coordinate lands on the other side of a
    // 1/256 filter step for whole rows. The desktop's GLES 3.2 gets the same operations with
    // `precise` and fma (core in ESSL 3.20), so the driver neither fuses nor rewrites them; WebGL 2
    // has neither and gets th175_x and th175_fma instead (probe_gl_exact.hpp).
    static std::string fxc_intrinsics(const std::string &fragment_in){
        std::string fragment=fragment_in;
#ifndef __EMSCRIPTEN__
        // Where a sum of two products feeds sin/cos or a texture coordinate, the driver fuses
        // whichever product it likes (and may move a constant term), while DXVK runs the mad
        // fxc chose; with the sin/cos below now matching, that choice decides the 1/256 filter
        // step on parts of rows (notes/28 round 15). fxc's choice follows its own scheduling
        // (liquid0 fuses the right product, a division being a reciprocal multiply only
        // afterwards; steam_fluctuation the right; wavelet the left), so only the verified
        // translations are rewritten, by exact text, to the operations in DXVK's SPIR-V.
        using Rewrite=std::pair<std::string,std::string>;
        std::vector<std::vector<Rewrite>> fused={
            // liquid0.fx: x / 640.0 + sin(y * 0.3 + frame) * 0.005 + 1.0
            {{"_258.x = mod(((gl_FragCoord.x * 0.001562500023283064365386962890625) + (sin((gl_FragCoord.y * 0.300000011920928955078125) + _60.frame) * 0.004999999888241291046142578125)) + 1.0, 1.0);",
              "precise float th175_x = gl_FragCoord.x * 0.001562500023283064365386962890625;"
              "precise float th175_u = fma(sin(fma(gl_FragCoord.y, 0.300000011920928955078125, _60.frame)), 0.004999999888241291046142578125, th175_x) + 1.0;"
              "_258.x = mod(th175_u, 1.0);"}},
            // steam_fluctuation.fx: cos(y * 10 + frame * 0.02)
            {{"cos((input_texcord.y * 10.0) + (float(_38.frame) * 0.0199999995529651641845703125))",
              "cos(fma(float(_38.frame), 0.0199999995529651641845703125, input_texcord.y * 10.0))"}},
        };
        // ground_wave.fx, wavelet.fx (centre 0.9) and wavelet2.fx (centre 0.5):
        // dist = sqrt(pow(c.x, 2) + pow(c.y, 2)) is dp2 to fxc, fma(y, y, x * x) in DXVK;
        // w = (sin(dist * 50 + frame / 10.0) * 0.5 + 0.5) * wa * (1 - dist); the lookup at
        // TexCd * (1 - w) + centre * w, where fxc fuses 1 - w as fma(-w', 1 - dist, 1)
        // although w is used twice (the driver will not fuse it then).
        for(auto names:{std::array<const char*,4>{"_118","_136","_153","0.89999997615814208984375"},std::array<const char*,4>{"_117","_135","_152","0.5"}}){
            const std::string v=names[0],d=names[1],w=names[2],c=names[3];
            fused.push_back({
                {"float "+d+" = sqrt(pow("+v+".x, 2.0) + pow("+v+".y, 2.0));",
                 "precise float "+d+" = sqrt(fma("+v+".y, "+v+".y, "+v+".x * "+v+".x));"},
                {"float "+w+" = (((sin(("+d+" * 50.0) + (float(_44.frame) * 0.100000001490116119384765625)) * 0.5) + 0.5) * _44.wa) * (1.0 - "+d+");",
                 "precise float th175_w = fma(sin(fma("+d+", 50.0, float(_44.frame) * 0.100000001490116119384765625)), 0.5, 0.5) * _44.wa;"
                 "precise float "+w+" = (1.0 - "+d+") * th175_w;"
                 "precise float th175_k = fma(-th175_w, 1.0 - "+d+", 1.0);"
                 "precise vec2 th175_c = fma(input_texcord, vec2(th175_k), vec2("+w+" * "+c+"));"},
                {"texture(SPIRV_Cross_Combinedg_texg_sampler, (input_texcord * (1.0 - "+w+")) + vec2("+c+" * "+w+"))",
                 "texture(SPIRV_Cross_Combinedg_texg_sampler, th175_c)"}});
        }
        // A shader's rewrites apply together, and only when each text occurs exactly once.
        for(auto &group:fused){
            bool all=true;
            for(auto &r:group){size_t at=fragment.find(r.first);if(at==std::string::npos || fragment.find(r.first,at+1)!=std::string::npos){all=false;break;}}
            if(all)for(auto &r:group)fragment.replace(fragment.find(r.first),r.first.size(),r.second);
        }
#endif
        size_t main_at=fragment.find("void main(");
        if(main_at==std::string::npos)return fragment;
        auto ident=[](char c){return std::isalnum((unsigned char)c) || c=='_';};
        std::vector<std::pair<size_t,std::pair<size_t,const char*>>> edits;  // position, (length, replacement)
        bool atan2=false,trig=false;
        for(size_t at=fragment.find("atan(",main_at);at!=std::string::npos;at=fragment.find("atan(",at+5)){
            if(at>0 && ident(fragment[at-1]))continue;
            int depth=0;bool comma=false;
            for(size_t i=at+4;i<fragment.size();++i){char c=fragment[i];
                if(c=='(')++depth;else if(c==')'){if(--depth==0)break;}else if(c==',' && depth==1)comma=true;}
            if(comma){edits.push_back({at,{4,"th175_atan2"}});atan2=true;}
        }
        for(const char *name:{"sin(","cos("})
            for(size_t at=fragment.find(name,main_at);at!=std::string::npos;at=fragment.find(name,at+4)){
                if(at>0 && ident(fragment[at-1]))continue;
                edits.push_back({at,{3,name[0]=='s'?"th175_sin":"th175_cos"}});trig=true;
            }
        if(edits.empty())return fragment;
        typedef std::pair<size_t,std::pair<size_t,const char*>> Edit;std::sort(edits.begin(),edits.end(),[](const Edit &a,const Edit &b){return a.first>b.first;});
        std::string out=fragment;
        for(auto &e:edits)out.replace(e.first,e.second.first,e.second.second);
        std::string definitions;
        if(atan2)definitions+=
            "highp float th175_atan2(highp float y,highp float x){\n"
            "highp float t=(1.0/max(abs(y),abs(x)))*min(abs(y),abs(x));highp float s=t*t;\n"
            "highp float p=s*0.0208350997+-0.0851330012;p=s*p+0.180141002;p=s*p+-0.330299497;p=s*p+0.999866009;\n"
            "highp float q=abs(x)<abs(y)?(p*t)*-2.0+1.57079637:0.0;highp float a=t*p+q;\n"
            "a=(x< -x?-3.14159274:0.0)+a;\n"
            "return (min(y,x)< -min(y,x) && max(y,x)>= -max(y,x))?-a:a;}\n"
            "highp vec2 th175_atan2(highp vec2 y,highp vec2 x){return vec2(th175_atan2(y.x,x.x),th175_atan2(y.y,x.y));}\n"
            "highp vec3 th175_atan2(highp vec3 y,highp vec3 x){return vec3(th175_atan2(y.xy,x.xy),th175_atan2(y.z,x.z));}\n"
            "highp vec4 th175_atan2(highp vec4 y,highp vec4 x){return vec4(th175_atan2(y.xy,x.xy),th175_atan2(y.zw,x.zw));}\n";
        if(trig){
#ifdef __EMSCRIPTEN__
            // WebGL 2: one operation per value, each through th175_x, and th175_fma.
            auto exact=[](const char *name,const std::string &value){return std::string("highp float ")+name+"=th175_x("+value+");\n";};
            definitions+=
                "highp vec2 th175_sincos(highp float x){\n"
                +exact("xs","abs(x)*1.27323949")
                +exact("fr","fract(xs)")+
                "uint q=xs>4294967296.0?0xffffffffu:uint(max(xs,0.0));\n"
                +exact("t1","1.0-fr")+exact("t","(q&1u)==0u?fr:t1")
                +exact("t2","t*t")+exact("t4","t2*t2")+exact("t6","t4*t2")
                +exact("p6","t6*-3.65762025e-05")
                +exact("p4","th175_fma(t4,0.00249039452,p6)")+exact("p2","th175_fma(t2,-0.0807455108,p4)")+exact("p","p2+0.785398185")
                +exact("s","p*t")+exact("ns","-s")+exact("c2","th175_fma(ns,s,1.0)")
                +exact("r","inversesqrt(c2)")+exact("c","c2*r")+
#else
            const std::string precise="precise ",fma="fma";
            definitions+=
                "highp vec2 th175_sincos(highp float x){\n"
                +precise+"highp float xs=abs(x)*1.27323949;\n"
                +precise+"highp float fr=fract(xs);\n"
                "uint q=xs>4294967296.0?0xffffffffu:uint(max(xs,0.0));\n"
                +precise+"highp float t=(q&1u)==0u?fr:1.0-fr;\n"
                +precise+"highp float t2=t*t;\n"+precise+"highp float t4=t2*t2;\n"+precise+"highp float t6=t4*t2;\n"
                +precise+"highp float p=t6*-3.65762025e-05;\n"
                "p="+fma+"(t4,0.00249039452,p);p="+fma+"(t2,-0.0807455108,p);p=p+0.785398185;\n"
                +precise+"highp float s=p*t;\n"
                +precise+"highp float c2="+fma+"(-s,s,1.0);\n"
                +precise+"highp float c=c2*inversesqrt(c2);\n"
#endif
                "bool swap=((q+1u)&2u)==0u;highp float a=swap?s:c;highp float b=swap?c:s;\n"
                "bool negative=(floatBitsToInt(x)<0)!=((q&4u)!=0u);\n"
                "return vec2(negative?-a:a,((q+2u)&4u)==0u?b:-b);}\n"
                "highp float th175_sin(highp float x){return th175_sincos(x).x;}\n"
                "highp float th175_cos(highp float x){return th175_sincos(x).y;}\n";
            for(const char *f:{"sin","cos"})definitions+=std::string()+
                "highp vec2 th175_"+f+"(highp vec2 x){return vec2(th175_"+f+"(x.x),th175_"+f+"(x.y));}\n"
                "highp vec3 th175_"+f+"(highp vec3 x){return vec3(th175_"+f+"(x.xy),th175_"+f+"(x.z));}\n"
                "highp vec4 th175_"+f+"(highp vec4 x){return vec4(th175_"+f+"(x.xy),th175_"+f+"(x.zw));}\n";
        }
        out.insert(main_at,definitions);
        return out;
    }
    std::unique_ptr<Shader> compile(const std::string &fragment_in) {
        activate();
        const std::string fragment=tie_lookups(fxc_intrinsics(fragment_in));
        const char *vertex="#version 330\nlayout(location=0) in vec2 vertex_position;layout(location=1) in vec2 vertex_uv;layout(location=2) in vec4 vertex_color;out vec4 input_color;out vec2 input_texcord;void main(){gl_Position=vec4(vertex_position,0,1);input_texcord=vertex_uv;input_color=vertex_color;}";
        std::string vertex_source=vertex,fragment_source=fragment;
#ifdef TH175_GLES
        // GLSL 3.30 sources (builtins, and the prepared game shaders on the desktop) become
        // ESSL with highp defaults; the browser's game shaders are already ESSL. The desktop
        // context is GLES 3.2, whose ESSL 3.20 has the precise and fma fxc_intrinsics uses.
#ifdef __EMSCRIPTEN__
        const char *version="#version 300 es";
#else
        const char *version="#version 320 es";
#endif
        auto essl=[version](std::string &source){if(source.compare(0,12,"#version 330")==0)source.replace(0,12,std::string(version)+"\nprecision highp float;\nprecision highp int;");};
        essl(vertex_source);essl(fragment_source);
#endif
#ifdef __EMSCRIPTEN__
        // th175_x / th175_fma: the DXVK shaders' WebGL 2 versions and the sincos above.
        fragment_source=th175_exact::with_definitions(fragment_source);
#endif
        GLuint vs=stage(GL_VERTEX_SHADER,vertex_source),fs=0;
        try {fs=stage(GL_FRAGMENT_SHADER,fragment_source);}catch(...){DeleteShader(vs);throw;}
        std::unique_ptr<Shader> shader(new Shader(this));shader->program=CreateProgram();AttachShader(shader->program,vs);AttachShader(shader->program,fs);LinkProgram(shader->program);DeleteShader(vs);DeleteShader(fs);
        GLint ok;GetProgramiv(shader->program,GL_LINK_STATUS,&ok);if(!ok){char log[8192]={};GetProgramInfoLog(shader->program,sizeof(log),nullptr,log);throw std::runtime_error(std::string("GL shader link: ")+log);}
        GLint blocks=0;GetProgramiv(shader->program,GL_ACTIVE_UNIFORM_BLOCKS,&blocks);
        if(blocks>1)throw std::runtime_error("multiple constant blocks are not implemented");
        if(blocks){GetActiveUniformBlockiv(shader->program,0,GL_UNIFORM_BLOCK_DATA_SIZE,&shader->block_bytes);
            if(shader->block_bytes<=0 || shader->block_bytes>16384)throw std::runtime_error("invalid shader constant block size");
            UniformBlockBinding(shader->program,0,0);}
        GLint count;GetProgramiv(shader->program,GL_ACTIVE_UNIFORMS,&count);
        for(GLint i=0;i<count;++i){char name[1024]={};GLint size,block=-1;GLenum type;GLuint index=(GLuint)i;
            GetActiveUniformsiv(shader->program,1,&index,GL_UNIFORM_BLOCK_INDEX,&block);
            if(block!=-1)continue; // Block members are uploaded as raw binary32 bytes, including int fields.
            GetActiveUniform(shader->program,i,sizeof(name),nullptr,&size,&type,name);GLint location=GetUniformLocation(shader->program,name);
            if(type==GL_SAMPLER_2D && size==1){
                // SPIRV-Cross names a combined sampler "SPIRV_Cross_Combined<texture><sampler>";
                // the game's textures are g_tex (t0), t0/t1 (balloon.fx) or tex0..tex2, so the
                // first digit after "Combined" is the texture register (none: register 0).
                int unit=0;std::string uniform=name;size_t at=uniform.find("Combined");
                if(at!=std::string::npos){size_t digit=uniform.find_first_of("0123456789",at+8);
                    if(digit!=std::string::npos){if(uniform[digit]>'3')throw std::runtime_error("unsupported texture binding");unit=uniform[digit]-'0';}}
                shader->samplers.push_back(location);shader->sampler_units.push_back(unit);
            }
            else if(!strcmp(name,"th175_tie"))shader->tie=location;
            else if(!strcmp(name,"th175_zero")){}   // never set: 0, unknown to the compiler (probe_gl_exact.hpp)
            else throw std::runtime_error(std::string("unsupported shader uniform: ")+name);
        }
        return shader;
    }
    // Non-destructive quad drawing. Coordinates/UVs are supplied in native order
    // TL, TR, BR, BL; the caller has selected the SDL render target.
    using Quad=std::array<std::array<float,4>,4>;
    // The canvas clipping area (probe_canvas.hpp Canvas::scissor) for the next draws.
    // graphics_dx11 state 0x10000 turns the scissor off for all -1 and for the whole
    // screen (0, 0, width, height); any other rect is a D3D11 scissor in target pixels.
    void set_scissor(const std::array<int32_t,4> &rect,int screen_width,int screen_height){
        scissor_=rect;scissor_screen_={{screen_width,screen_height}};
        scissor_on_=!(rect[0]==-1 && rect[1]==-1 && rect[2]==-1 && rect[3]==-1)
                 && !(rect[0]==0 && rect[1]==0 && rect[2]==screen_width && rect[3]==screen_height);
    }
    void draw(Shader &shader,const std::vector<SDL_Texture*> &sources,SDL_Texture *target,int width,int height,
              const Quad &quad,const std::array<float,4> &color,int blend,int filter,DrawBatch *batch=nullptr) {
        if(sources.empty())throw std::runtime_error("unsupported canvas output/sampler count");
        std::vector<std::array<float,4>> points(quad.begin(),quad.end());
        draw_primitive(shader,sources,target,width,height,points,color,blend,filter,GL_TRIANGLE_FAN,batch);
    }
    // canvas.line (composition 0f376ff0 kind 2): a two-vertex line list in NDC,
    // the vertex colour only (the built-in pixel shader is `mov o0, v1`).
    // GL_LINES rasterises by the diamond-exit rule, which also lights the pixel a
    // segment starts in; the original's lines (DXVK on Vulkan) light the pixels of
    // the major-axis parallelogram instead. So the pixels are chosen here and drawn
    // as small quads around their centres. Each endpoint's window coordinate is the
    // exact ndc*size/2 + size/2 cut to binary32 toward zero, then snapped to 1/256
    // pixel with ties to even; a column (x-major, |dx| >= |dy|) or row whose centre
    // lies in [min, max) of the snapped endpoints lights the one pixel whose centre
    // is in [line - 1/2, line + 1/2) across it. This matched every pixel of the 38
    // stage-title line draws captured from 19 frames; rounding to nearest, or
    // separate multiply and add roundings, each missed some (notes/28 round 18).
    void draw_line(Shader &shader,SDL_Texture *target,int width,int height,
                   float x0,float y0,float x1,float y1,const std::array<float,4> &color,int blend,DrawBatch *batch=nullptr) {
        auto snap=[](float ndc,int size,bool flip)->int64_t {
            // a*half is exact in double; TwoSum gives the sum's rounding error, so
            // value+error is the exact window coordinate (y down for D3D).
            const double half=size*0.5,a=(flip?-(double)ndc:(double)ndc)*half;
            const double value=a+half,bb=value-a,error=(a-(value-bb))+(half-bb);
            float window=(float)value;const double w=window;
            if((w>0 && (w>value || (w==value && error<0))) || (w<0 && (w<value || (w==value && error>0))))
                window=std::nextafter(window,0.0f);
            const double t=(double)window*256.0,low=std::floor(t),fraction=t-low;
            return (int64_t)low+(fraction>0.5 || (fraction==0.5 && std::fmod(low,2.0)!=0)?1:0);
        };
        int64_t ax=snap(x0,width,false),ay=snap(y0,height,true),bx=snap(x1,width,false),by=snap(y1,height,true);
        std::vector<std::array<float,4>> points;
        auto pixel=[&](int64_t column,int64_t row){
            if(column<0 || row<0 || column>=width || row>=height)return;
            float l=(float)((column+0.25)*2.0/width-1.0),r=(float)((column+0.75)*2.0/width-1.0);
            float t=(float)(1.0-(row+0.25)*2.0/height),b=(float)(1.0-(row+0.75)*2.0/height);
            for(auto &p:{std::array<float,2>{{l,t}},{{r,t}},{{r,b}},{{l,t}},{{r,b}},{{l,b}}})points.push_back({{p[0],p[1],0,0}});
        };
        // Walk the major axis u; v is the minor axis. ceil(v/256)-1 is the pixel whose
        // centre lies in [v-1/2, v+1/2).
        auto walk=[&](int64_t u0,int64_t v0,int64_t u1,int64_t v1,bool x_major){
            if(u1<u0){std::swap(u0,u1);std::swap(v0,v1);}
            int64_t du=u1-u0,dv=v1-v0;
            for(int64_t c=(u0-128+255)>>8;c*256+128<u1;++c){
                int64_t num=v0*du+dv*(c*256+128-u0),den=du*256; // v/256 = num/den, den > 0
                int64_t q=num>=0?(num+den-1)/den:-((-num)/den);  // ceil
                if(x_major)pixel(c,q-1);else pixel(q-1,c);
            }
        };
        if(ax==bx && ay==by)return;
        if(std::llabs(bx-ax)>=std::llabs(by-ay))walk(ax,ay,bx,by,true);else walk(ay,ax,by,bx,false);
        if(points.empty())return;
        draw_primitive(shader,{},target,width,height,points,color,blend,1,GL_TRIANGLES,batch);
    }
private:
    void draw_primitive(Shader &shader,const std::vector<SDL_Texture*> &sources,SDL_Texture *target,int width,int height,
              const std::vector<std::array<float,4>> &points,const std::array<float,4> &color,int blend,int filter,GLenum mode,DrawBatch *batch) {
        if(width<=0 || height<=0 || sources.size()>4)throw std::runtime_error("unsupported canvas output/sampler count");
        if(filter!=1 && filter!=2)throw std::runtime_error("canvas filter supports point(1) or linear(2)");
        if(blend<0 || blend>5)throw std::runtime_error("canvas blend mode outside 0..5");
        std::unique_ptr<DrawBatch> single;
        if(!batch){single.reset(new DrawBatch(*this,target));batch=single.get();}
        if(&batch->gl_!=this)throw std::runtime_error("canvas batch belongs to a different renderer");
        batch->select_target(target);
        std::vector<GLuint> inputs;bool mipmapped[4]={};
        for(auto *source:sources){
            GLuint input=texture(source);
            if(input==batch->output_)throw std::runtime_error("canvas source/target feedback is invalid");
            if(!inputs.empty())mipmapped[inputs.size()]=ensure_mips(source,input);
            inputs.push_back(input);
        }
        Viewport(0,0,width,height);for(GLenum cap:batch->state_.caps)Disable(cap);ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        if(scissor_on_){
            // Target pixels, top row first: SDL target textures keep their top row at low
            // GL Y. The window framebuffer counts from the bottom and may be a scaled
            // copy of the screen.
            int64_t l=scissor_[0],t=scissor_[1],r=scissor_[2],b=scissor_[3];
            if(!target){l=l*width/scissor_screen_[0];r=r*width/scissor_screen_[0];
                const int64_t top=t*height/scissor_screen_[1],bottom=b*height/scissor_screen_[1];t=height-bottom;b=height-top;}
            Enable(GL_SCISSOR_TEST);Scissor((GLint)l,(GLint)t,(GLsizei)std::max<int64_t>(0,r-l),(GLsizei)std::max<int64_t>(0,b-t));
        }
        // Native DX11 alpha descriptor stays ONE + ONE for all composition modes.
        const GLenum src[6]={GL_ONE,GL_SRC_ALPHA,GL_SRC_ALPHA,GL_SRC_ALPHA,GL_ZERO,GL_DST_COLOR};
        const GLenum dst[6]={GL_ZERO,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE,GL_SRC_COLOR,GL_ONE};
        Enable(GL_BLEND);BlendFuncSeparate(src[blend],dst[blend],GL_ONE,GL_ONE);
        BlendEquationSeparate(blend==3?GL_FUNC_REVERSE_SUBTRACT:GL_FUNC_ADD,GL_FUNC_ADD);
        UseProgram(shader.program);for(size_t i=0;i<inputs.size();++i){ActiveTexture(GL_TEXTURE0+i);BindTexture(GL_TEXTURE_2D,inputs[i]);BindSampler(i,!i?sampler_:mipmapped[i]?default_mip_sampler_:default_sampler_);}
        SamplerParameteri(sampler_,GL_TEXTURE_MIN_FILTER,filter==1?GL_NEAREST:GL_LINEAR);SamplerParameteri(sampler_,GL_TEXTURE_MAG_FILTER,filter==1?GL_NEAREST:GL_LINEAR);
        for(size_t i=0;i<shader.samplers.size();++i){int unit=shader.sampler_units[i];
            if((size_t)unit>=inputs.size()){
                if(unit<0 || unit>=4)throw std::runtime_error("shader texture slot outside the four saved units");
                // An unbound source reads as transparent black.
                ActiveTexture(GL_TEXTURE0+unit);BindTexture(GL_TEXTURE_2D,texture(zero_));BindSampler(unit,unit?default_sampler_:sampler_);}
            Uniform1i(shader.samplers[i],unit);}
        if(shader.tie>=0){static const bool tie_bias=getenv("TH175_NO_TIE_BIAS")==nullptr;float w=0,h=0;
            if(tie_bias && filter==1 && !sources.empty())SDL_GetTextureSize(sources[0],&w,&h);
            Uniform2f(shader.tie,w>0 && h>0?w:0.0f,w>0 && h>0?h:0.0f);}
        if(shader.block_bytes){std::vector<float> constants((size_t)(shader.block_bytes+3)/4,0);
            std::copy_n(shader.values.begin(),std::min(constants.size(),shader.values.size()),constants.begin());
            BindBuffer(GL_UNIFORM_BUFFER,ubo_);BufferData(GL_UNIFORM_BUFFER,constants.size()*sizeof(float),constants.data(),GL_STREAM_DRAW);BindBufferBase(GL_UNIFORM_BUFFER,0,ubo_);}
        std::vector<float> vertices(points.size()*8);
        for(size_t i=0;i<points.size();++i){for(size_t j=0;j<4;++j)vertices[i*8+j]=points[i][j];
            // SDL target textures store their top row at low GL Y, as static uploads do.
            if(target)vertices[i*8+1]=-vertices[i*8+1];
            for(size_t j=0;j<4;++j)vertices[i*8+4+j]=color[j];}
        BindVertexArray(vao_);BindBuffer(GL_ARRAY_BUFFER,vbo_);BufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(float),vertices.data(),GL_STREAM_DRAW);
        for(int i=0;i<3;++i){EnableVertexAttribArray(i);VertexAttribPointer(i,i==2?4:2,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(uintptr_t)(i*2*sizeof(float)));}
        DrawArrays(mode,0,(GLsizei)points.size());
        if(single)single->check_error();
    }
public:
    void draw(Shader &shader,SDL_Texture *source,SDL_Texture *target,int width,int height,
              const Quad &quad,const std::array<float,4> &color,int blend,int filter){
        draw(shader,std::vector<SDL_Texture*>{source},target,width,height,quad,color,blend,filter);
    }
    std::vector<unsigned char> render(Shader &shader,SDL_Texture *source,SDL_Texture *target,int width,int height,const std::array<float,4> &color) {
        if(width<=0 || height<=0 || (size_t)width*height>16*1024*1024)throw std::runtime_error("invalid shader output dimensions");
        if(shader.samplers.size()>1)throw std::runtime_error("shader drawing currently accepts one texture sampler");
        activate();State state(*this);GLuint input=texture(source),output=texture(target);if(input==output)throw std::runtime_error("shader source/target feedback is invalid");
        BindFramebuffer(GL_FRAMEBUFFER,fbo_);FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,output,0);
        if(CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)throw std::runtime_error("shader framebuffer incomplete");
        Viewport(0,0,width,height);for(GLenum cap:state.caps)Disable(cap);ColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        // Use glClearBufferfv rather than changing SDL's cached glClearColor state.
        const GLfloat zero[4]={};ClearBufferfv(GL_COLOR,0,zero);
        UseProgram(shader.program);ActiveTexture(GL_TEXTURE0);BindTexture(GL_TEXTURE_2D,input);BindSampler(0,sampler_);
        SamplerParameteri(sampler_,GL_TEXTURE_MIN_FILTER,GL_NEAREST);SamplerParameteri(sampler_,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        for(GLint location:shader.samplers)Uniform1i(location,0);
        if(shader.tie>=0)Uniform2f(shader.tie,0.0f,0.0f);
        if(shader.block_bytes){std::vector<float> constants((size_t)(shader.block_bytes+3)/4,0);
            std::copy_n(shader.values.begin(),std::min(constants.size(),shader.values.size()),constants.begin());
            BindBuffer(GL_UNIFORM_BUFFER,ubo_);BufferData(GL_UNIFORM_BUFFER,constants.size()*sizeof(float),constants.data(),GL_STREAM_DRAW);BindBufferBase(GL_UNIFORM_BUFFER,0,ubo_);}

        std::vector<float> vertices;const float quad[4][4]={{-1,-1,0,1},{1,-1,1,1},{-1,1,0,0},{1,1,1,0}};
        for(const auto &point:quad){vertices.insert(vertices.end(),point,point+4);vertices.insert(vertices.end(),color.begin(),color.end());}
        BindVertexArray(vao_);BindBuffer(GL_ARRAY_BUFFER,vbo_);BufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(float),vertices.data(),GL_STREAM_DRAW);
        for(int i=0;i<3;++i){EnableVertexAttribArray(i);VertexAttribPointer(i,i==2?4:2,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(uintptr_t)(i*2*sizeof(float)));}
        DrawArrays(GL_TRIANGLE_STRIP,0,4);BindBuffer(GL_PIXEL_PACK_BUFFER,0);PixelStorei(GL_PACK_ALIGNMENT,1);PixelStorei(GL_PACK_ROW_LENGTH,0);PixelStorei(GL_PACK_SKIP_ROWS,0);PixelStorei(GL_PACK_SKIP_PIXELS,0);std::vector<unsigned char> pixels((size_t)width*height*4);ReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        GLenum error=GetError();if(error!=GL_NO_ERROR)throw std::runtime_error("OpenGL shader draw error: "+std::to_string(error));
        for(int y=0;y<height/2;++y)for(int x=0;x<width*4;++x)std::swap(pixels[(size_t)y*width*4+x],pixels[(size_t)(height-y-1)*width*4+x]);
        return pixels;
    }
};
#endif
