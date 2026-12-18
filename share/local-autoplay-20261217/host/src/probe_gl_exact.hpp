// Exact float arithmetic for WebGL 2 shaders (ESSL 3.00), which lack GLES 3.2's
// `precise` and fma. The original's shaders run as DXVK's SPIR-V, where every float
// operation is exact (NoContraction) and fxc's mad is a fused multiply-add; the desktop
// host keeps both with precise and fma (tools/dxvk_shaders.py, probe_gl.hpp). Here:
//
//  - th175_x(v) returns v through an integer xor with a uniform the host never sets
//    (uniforms start at 0). The compiler cannot see through it, so an operation whose
//    operands come through th175_x cannot be fused with, or rewritten together with,
//    the operations that made them: what precise does for a single operation.
//  - th175_fma(a, b, c) is a*b+c rounded once (to nearest even), computed in integers
//    from the bits: the 48-bit product from 12-bit limbs, the addend aligned with a
//    sticky bit, then normalized and rounded. Denormal inputs and results flush to a
//    signed zero, as on the GPU the original runs on; Inf/NaN inputs, zero or denormal
//    factors and a zero or denormal addend take the plain operations, which agree there.
//    On this Intel GPU (Mesa 26.3) the hardware fma is exactly that: fmaf with
//    denormals flushed (tools/test_gl_exact.cpp, 6.3 million triples).
//
// The ESSL here is shared by the browser build (probe_gl.hpp) and the check that
// compares it with the GPU's own fma (tools/test_gl_exact.cpp).
#ifndef TH175_PROBE_GL_EXACT_HPP
#define TH175_PROBE_GL_EXACT_HPP
#include <string>

namespace th175_exact {
inline const char *glsl(){
    return
"uniform highp uint th175_zero;\n"
"highp float th175_x(highp float v){return uintBitsToFloat(floatBitsToUint(v)^th175_zero);}\n"
"highp vec2 th175_x(highp vec2 v){return uintBitsToFloat(floatBitsToUint(v)^uvec2(th175_zero));}\n"
"highp vec3 th175_x(highp vec3 v){return uintBitsToFloat(floatBitsToUint(v)^uvec3(th175_zero));}\n"
"highp vec4 th175_x(highp vec4 v){return uintBitsToFloat(floatBitsToUint(v)^uvec4(th175_zero));}\n"
// 64-bit unsigned values as uvec2(low, high). Everything below is straight-line code
// (selects, no branches or early returns): inlined dozens of times into a shader, a
// branching version took the driver seconds to compile.
"highp uvec2 th175_add64(highp uvec2 a,highp uvec2 b){highp uint lo=a.x+b.x;return uvec2(lo,a.y+b.y+(lo<a.x?1u:0u));}\n"
"highp uvec2 th175_sub64(highp uvec2 a,highp uvec2 b){return uvec2(a.x-b.x,a.y-b.y-(a.x<b.x?1u:0u));}\n"
"bool th175_less64(highp uvec2 a,highp uvec2 b){return a.y<b.y||(a.y==b.y&&a.x<b.x);}\n"
// v shifted left by k (0 <= k < 64, nothing shifted out at the top) or right by -k, where
// any 1 shifted out sets bit 0 (sticky).
"highp uvec2 th175_shift64(highp uvec2 v,highp int k){\n"
" highp int l=clamp(k,0,63),r=clamp(-k,0,64);\n"
" highp uint lc=uint(l&31),rc=uint(r&31);\n"
" highp uvec2 left=l<32?uvec2(v.x<<lc,(v.y<<lc)|((v.x>>1u)>>(31u-lc))):uvec2(0u,v.x<<lc);\n"
" highp uint up=(v.y<<1u)<<(31u-rc),out0=(v.x<<1u)<<(31u-rc);\n"   // v.y, v.x << (32 - rc); 0 for rc = 0
" highp uvec2 right=r<32?uvec2((v.x>>rc)|up,v.y>>rc):r<64?uvec2(v.y>>rc,0u):uvec2(0u);\n"
" highp uint lost=r<32?out0:r<64?(v.x|up):(v.x|v.y);\n"
" right.x|=lost!=0u?1u:0u;\n"
" return k>=0?left:right;}\n"
// Index of the highest set bit of x != 0: float(x) is within an ulp, so its exponent is
// the index or one more.
"highp int th175_msb32(highp uint x){highp int e=clamp(int((floatBitsToUint(float(x))>>23)&255u)-127,0,31);return (x>>uint(e))==0u?e-1:e;}\n"
"highp int th175_msb64(highp uvec2 v){return v.y!=0u?32+th175_msb32(v.y):th175_msb32(v.x);}\n"
"highp float th175_fma(highp float a,highp float b,highp float c){\n"
" highp uint ua=floatBitsToUint(a),ub=floatBitsToUint(b),uc=floatBitsToUint(c);\n"
" highp uint ea=(ua>>23)&255u,eb=(ub>>23)&255u,ec=(uc>>23)&255u;\n"
" highp uint ma=(ua&0x7fffffu)|0x800000u,mb=(ub&0x7fffffu)|0x800000u,mc=(uc&0x7fffffu)|0x800000u;\n"
// The 48-bit product from 12-bit limbs (every partial product fits in 25 bits).
" highp uint a1=ma>>12,a0=ma&0xfffu,b1=mb>>12,b0=mb&0xfffu;\n"
" highp uint mid=a1*b0+a0*b1,hi=a1*b1;\n"
" highp uvec2 p=th175_add64(th175_add64(uvec2(a0*b0,0u),uvec2((mid&0xfffffu)<<12,mid>>20)),uvec2((hi&0xffu)<<24,hi>>8));\n"
// p * 2^pe with p in [2^46, 2^48), mc * 2^ce: both placed so that the higher leading bit
// is bit 61; bit 0 is then worth 2^(lead - 61).
" highp int pe=int(ea)+int(eb)-300,ce=int(ec)-150,lead=max(pe+((p.y>>15)!=0u?47:46),ce+23);\n"
" highp uvec2 x=th175_shift64(p,61-lead+pe),y=th175_shift64(uvec2(mc,0u),61-lead+ce);\n"
" bool nx=((ua^ub)&0x80000000u)!=0u,ny=(uc&0x80000000u)!=0u,yx=th175_less64(x,y);\n"
" highp uvec2 s=nx==ny?th175_add64(x,y):yx?th175_sub64(y,x):th175_sub64(x,y);\n"
" bool n=nx==ny?nx:yx?ny:nx;\n"
// Normalized to bit 61: bits 61..38 are the significand, bit 37 rounds, the rest is sticky.
" highp int m=th175_msb64(s);\n"
" highp uvec2 t=th175_shift64(s,61-m);\n"
" highp uint q=t.y>>6;\n"
" q+=((t.y>>5)&1u)!=0u&&((t.y&31u)!=0u||t.x!=0u||(q&1u)!=0u)?1u:0u;\n"
" highp uint carry=q>>24;q>>=carry;\n"
" highp int be=lead+m+int(carry)+66;\n"   // (lead - 61) - (61 - m) + 38 + 150
" highp uint sign=n?0x80000000u:0u;\n"
" highp uint r=be>=255?sign|0x7f800000u:be<=0?sign:sign|(uint(be)<<23)|(q&0x7fffffu);\n"
" highp float pr=a*b;\n"
// Inf/NaN, zero or denormal factors: the separately rounded product is exact (or the
// inputs flush), so the plain operations agree. A zero or denormal addend leaves the
// rounded product, whose sign survives an underflow. Exact cancellation gives +0.
" return (ea==0u||eb==0u||ea==255u||eb==255u||ec==255u)?th175_x(pr)+c:ec==0u?pr:(s.x|s.y)==0u?0.0:uintBitsToFloat(r);}\n"
"highp vec2 th175_fma(highp vec2 a,highp vec2 b,highp vec2 c){return vec2(th175_fma(a.x,b.x,c.x),th175_fma(a.y,b.y,c.y));}\n"
"highp vec3 th175_fma(highp vec3 a,highp vec3 b,highp vec3 c){return vec3(th175_fma(a.xy,b.xy,c.xy),th175_fma(a.z,b.z,c.z));}\n"
"highp vec4 th175_fma(highp vec4 a,highp vec4 b,highp vec4 c){return vec4(th175_fma(a.xy,b.xy,c.xy),th175_fma(a.zw,b.zw,c.zw));}\n";
}
// Inserts the definitions into an ESSL source that uses them, after its precision
// statements (before any function that may call them).
inline std::string with_definitions(const std::string &source){
    if(source.find("th175_x(")==std::string::npos && source.find("th175_fma(")==std::string::npos)return source;
    size_t at=source.find("precision highp int;");
    if(at!=std::string::npos)at=source.find('\n',at);
    else at=source.find('\n');
    if(at==std::string::npos)return source;
    return source.substr(0,at+1)+glsl()+source.substr(at+1);
}
}
#endif
