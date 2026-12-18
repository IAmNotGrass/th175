// Image quad arithmetic reconstructed from native composition Image methods.
#ifndef TH175_PROBE_CANVAS_MATH_HPP
#define TH175_PROBE_CANVAS_MATH_HPP
#include <array>
#include <cmath>
#include <stdexcept>
namespace probe_canvas {
inline float f32(double value){volatile float rounded=(float)value;return rounded;}
struct Transform {
    bool clipped=false,centered=false,scaled_before=false,rotated=false,scaled_after=false;
    std::array<float,4> clip={{0,0,-1,-1}}; // x,y,width,height
    std::array<float,2> center={{0,0}},before={{1,1}},after={{1,1}},translate={{0,0}};
    std::array<float,2> origin={{0,0}};   // the canvas origin at draw time (ints in the original)
    float angle=0;
    void scale(float x,float y){if(rotated){after={{x,y}};scaled_after=true;}else{before={{x,y}};scaled_before=true;}}
    void rotate(float z){angle=z;rotated=true;}
};
using Quad=std::array<std::array<float,4>,4>;
inline Quad transform_quad(Quad quad,const Transform &t,int screen_width,int screen_height){
    if(screen_width<=0 || screen_height<=0)throw std::runtime_error("invalid screen geometry dimensions");
    const double cosine=std::cos((double)t.angle),sine=std::sin((double)t.angle);
    // Image/Sprite keep the position as (-w/2 + x, h/2 - y) (prepare, then translate
    // 0f380100/0f381640); draw (0f380150/0f381690) takes away the canvas origin there:
    // (b0 - ox) and (oy + b4), each rounded to single. Subtracting the origin from the
    // translation first rounds differently (a vertex 2 ulps off moved a 1/256 snap).
    float bx=f32(screen_width*-0.5),by=f32(screen_height*0.5);
    bx=f32(bx+(double)t.translate[0]);by=f32(by-(double)t.translate[1]);
    bx=f32(bx-(double)t.origin[0]);by=f32((double)t.origin[1]+by);
    for(auto &point:quad){
        if(t.centered){point[0]=f32(point[0]-(double)t.center[0]);point[1]=f32(point[1]+(double)t.center[1]);}
        if(t.scaled_before){point[0]=f32(point[0]*(double)t.before[0]);point[1]=f32(point[1]*(double)t.before[1]);}
        if(t.rotated){double x=point[0],y=point[1];point[0]=f32(x*cosine-y*sine);point[1]=f32(x*sine+y*cosine);}
        if(t.scaled_after){point[0]=f32(point[0]*(double)t.after[0]);point[1]=f32(point[1]*(double)t.after[1]);}
        float x=f32(bx+(double)point[0]),y=f32(by+(double)point[1]);
        point[0]=f32(f32(x+(double)x)/(double)screen_width);point[1]=f32(f32(y+(double)y)/(double)screen_height);
    }
    return quad;
}
// strip_height>0: the texture is a GIF strip; v = f32((strip_offset + y) / strip_height).
inline Quad geometry(int texture_width,int texture_height,const Transform &t,int screen_width,int screen_height,int strip_offset=0,int strip_height=0){
    if(texture_width<=0 || texture_height<=0 || screen_width<=0 || screen_height<=0)throw std::runtime_error("invalid canvas geometry dimensions");
    float w=(float)texture_width,h=(float)texture_height,u=0,v=0,u2=1,v2=1;
    if(t.clipped){w=t.clip[2]<0?w:t.clip[2];h=t.clip[3]<0?h:t.clip[3];
        u=f32(t.clip[0]/(double)texture_width);v=f32(t.clip[1]/(double)texture_height);
        u2=f32(f32(t.clip[0]+(double)w)/(double)texture_width);v2=f32(f32(t.clip[1]+(double)h)/(double)texture_height);}
    if(strip_height>0){float y=t.clipped?t.clip[1]:0.0f;v=f32((strip_offset+(double)y)/strip_height);v2=f32((strip_offset+(double)f32(y+(double)h))/strip_height);}
    Quad quad={{{{0,0,u,v}},{{w,0,u2,v}},{{w,-h,u2,v2}},{{0,-h,u,v2}}}};
    return transform_quad(quad,t,screen_width,screen_height);
}
inline Quad sprite_geometry(int texture_width,int texture_height,const std::array<float,6> &r,const Transform &t,int screen_width,int screen_height,int strip_offset=0,int strip_height=0){
    if(texture_width<=0 || texture_height<=0)throw std::runtime_error("invalid sprite texture dimensions");
    float x=r[0],y=r[1],w=r[2]<0?(float)texture_width:r[2],h=r[3]<0?(float)texture_height:r[3];
    float cx=r[4],cy=r[5];
    if(t.clipped){
        x=f32(t.clip[0]+(double)r[0]);float clipped_width=f32(f32(x+(double)t.clip[2])-(double)x);
        if(x<0){clipped_width=f32(clipped_width+(double)x);x=0;}
        y=f32(t.clip[1]+(double)r[1]);w=clipped_width<=r[2]?clipped_width:r[2];
        h=f32(f32(y+(double)t.clip[3])-(double)y);
        // Observed native Sprite clipping adjusts width for a negative top.
        if(y<0){w=f32(w+(double)y);y=0;}
        w=w<=r[2]?w:r[2];if(w<0)w=(float)texture_width;if(h<0)h=(float)texture_height;
        cx=cy=0;
    }
    float u=f32(x/(double)texture_width),v=f32(y/(double)texture_height);
    float u2=f32(f32(x+(double)w)/(double)texture_width),v2=f32(f32(y+(double)h)/(double)texture_height);
    if(strip_height>0){v=f32((strip_offset+(double)y)/strip_height);v2=f32((strip_offset+(double)f32(y+(double)h))/strip_height);}
    float left=f32(0.0-(double)cx),right=f32(w-(double)cx),top=f32(cy+0.0),bottom=f32(cy-(double)h);
    Quad quad={{{{left,top,u,v}},{{right,top,u2,v}},{{right,bottom,u2,v2}},{{left,bottom,u,v2}}}};
    Transform sprite_transform=t;sprite_transform.angle=-t.angle;
    return transform_quad(quad,sprite_transform,screen_width,screen_height);
}

}
#endif
