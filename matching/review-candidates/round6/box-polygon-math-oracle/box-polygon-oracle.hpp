// Independent ordinary filled-shape geometry, not an AVS ABI or historical implementation.
// Inputs: normalized closed AABB and cyclic vertices of a nonzero-area convex
// four-slot polygon. Adjacent duplicate vertices permitted; tangency overlaps.
#pragma once
#include <algorithm>
#include <array>
struct BoxPoint { double x,y; };
struct AxisAlignedBox { double left,top,right,bottom; };
inline bool boxIntersectsFilledConvexFour(const AxisAlignedBox &b,const std::array<BoxPoint,4>& q) {
    const std::array<BoxPoint,4> corners={{{b.left,b.top},{b.right,b.top},{b.right,b.bottom},{b.left,b.bottom}}};
    auto separates=[&](double ax,double ay){
        if(ax==0.&&ay==0.)return false;
        auto project=[&](BoxPoint p){return p.x*ax+p.y*ay;};
        double blo=project(corners[0]),bhi=blo,qlo=project(q[0]),qhi=qlo;
        for(unsigned i=1;i<4;++i){
            const auto bp=project(corners[i]),qp=project(q[i]);
            blo=std::min(blo,bp);bhi=std::max(bhi,bp);
            qlo=std::min(qlo,qp);qhi=std::max(qhi,qp);
        }
        return bhi<qlo||qhi<blo;
    };
    if(separates(1.,0.)||separates(0.,1.))return false;
    for(unsigned i=0;i<4;++i){
        const auto a=q[i],c=q[(i+1)%4];
        if(separates(a.y-c.y,c.x-a.x))return false;
    }
    return true;
}
