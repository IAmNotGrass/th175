#include "../box-polygon-math-oracle/box-polygon-oracle.hpp"
#include <iostream>
#include <array>
#include <algorithm>
#define __declspec(x)
#define __fastcall
struct GeometryState { struct Shape { int x[4],y[4],left,right,top,bottom; } geometry{}; };
__declspec(noinline) bool __fastcall boxPolygon(GeometryState *box, GeometryState *polygon) {
    const auto &u = box->geometry;
    const auto &v = polygon->geometry;
    if (u.right < v.left || u.left > v.right ||
        u.bottom < v.top || u.top > v.bottom)
        return false;

    for (int i = 0; i < 4; ++i) {
        if (v.x[i] >= u.x[0] && v.x[i] <= u.x[2] &&
            v.y[i] >= u.y[0] && v.y[i] <= u.y[2])
            return true;
    }

    const double x3 = v.x[3], y3 = v.y[3];
    for (int i = 0; i < 4; ++i) {
        const double x = u.x[i], y = u.y[i];
        const double x0 = v.x[0], y0 = v.y[0];
        const double x1 = v.x[1], y1 = v.y[1];
        const double x2 = v.x[2], y2 = v.y[2];
        double normalY = -(x1 - x0);
        double projection = normalY * (y - y0);
        double normalX = y1 - y0;
        projection += normalX * (x - x0);
        int inside = projection <= 0.0;

        normalY = -(x2 - x1);
        projection = normalY * (y - y1);
        normalX = y2 - y1;
        projection += normalX * (x - x1);
        if (projection <= 0.0)
            ++inside;

        normalY = -(x3 - x2);
        projection = normalY * (y - y2);
        normalX = y3 - y2;
        projection += normalX * (x - x2);
        if (projection <= 0.0)
            ++inside;

        normalY = -(x0 - x3);
        projection = normalY * (y - y3);
        normalX = y0 - y3;
        projection += normalX * (x - x3);
        if (projection <= 0.0)
            ++inside;
        if (inside == 4)
            return true;
    }
    return false;
}
using Quad=std::array<BoxPoint,4>;
GeometryState prepared(const Quad&q){
    GeometryState p;auto& g=p.geometry;
    g.left=g.right=int(q[0].x);g.top=g.bottom=int(q[0].y);
    for(int i=0;i<4;++i){
        g.x[i]=int(q[i].x);g.y[i]=int(q[i].y);
        g.left=std::min(g.left,g.x[i]);g.right=std::max(g.right,g.x[i]);
        g.top=std::min(g.top,g.y[i]);g.bottom=std::max(g.bottom,g.y[i]);
    }return p;
}
Quad corners(AxisAlignedBox b){
    return {{{b.left,b.top},{b.right,b.top},{b.right,b.bottom},{b.left,b.bottom}}};
}
bool observed(AxisAlignedBox a,const Quad&q){
    auto b=prepared(corners(a)), p=prepared(q);
    return boxPolygon(&b,&p);
}
bool insidePositive(const Quad&q,BoxPoint p){
    for(unsigned i=0;i<4;++i){
        const auto a=q[i],b=q[(i+1)%4];
        long long ex=int(b.x)-int(a.x),ey=int(b.y)-int(a.y);
        long long x=int(p.x)-int(a.x),y=int(p.y)-int(a.y);
        if(ex*y-ey*x<0)return false;
    }
    return true;
}
// Independent model of the supplied historical contract, deliberately
// omitting segment intersection even for two crossing filled shapes.
bool reference(AxisAlignedBox b,const Quad&q){
    auto bounds=prepared(q).geometry;
    if(b.right<bounds.left||b.left>bounds.right||b.bottom<bounds.top||b.top>bounds.bottom)return false;
    for(auto p:q)if(p.x>=b.left&&p.x<=b.right&&p.y>=b.top&&p.y<=b.bottom)return true;
    for(auto p:corners(b))if(insidePositive(q,p))return true;
    return false;
}
int main(){
    const Quad vertical={{{4,0},{6,0},{6,10},{4,10}}};
    const AxisAlignedBox cross{0,4,10,6};
    if(observed(cross,vertical)||reference(cross,vertical)||!boxIntersectsFilledConvexFour(cross,vertical))return 1;
    const Quad square={{{4,4},{10,4},{10,10},{4,10}}};
    if(!observed({2,2,12,12},square)||!observed({6,6,8,8},square))return 2;
    if(!observed({0,4,4,6},square)||!observed({0,0,4,4},square)||observed({0,0,3,3},square))return 3;
    const Quad diamond={{{20,10},{30,20},{20,30},{10,20}}};
    if(observed({29,29,30,30},diamond)||!observed({20,10,20,10},diamond))return 4;
    unsigned cases=8,genericDifference=1,points=1;
    for(int ox:{50,500,1200})for(int oy:{50,400,800})
    for(int w:{2,5})for(int h:{2,5}){
        const Quad shapes[]={
            {{{double(ox),double(oy)},{double(ox+10*w),double(oy)},{double(ox+10*w),double(oy+10*h)},{double(ox),double(oy+10*h)}}},
            {{{double(ox),double(oy-5*h)},{double(ox+5*w),double(oy)},{double(ox),double(oy+5*h)},{double(ox-5*w),double(oy)}}},
            {{{double(ox),double(oy)},{double(ox+3*w),double(oy+4*w)},{double(ox+3*w-4*h),double(oy+4*w+3*h)},{double(ox-4*h),double(oy+3*h)}}},
            {{{double(ox),double(oy)},{double(ox+10*w),double(oy)},{double(ox+8*w),double(oy+10*h)},{double(ox+w),double(oy+8*h)}}}
        };
        for(const auto&q:shapes)
        for(int x=ox-10;x<=ox+10*w+10;x+=5)
        for(int y=oy-10;y<=oy+10*h+10;y+=5)
        for(int bx:{0,5,15})for(int by:{0,5,15}){
            AxisAlignedBox b{double(x),double(y),double(x+bx),double(y+by)};
            const bool result=observed(b,q);
            if(result!=reference(b,q))return 5;
            if(result!=boxIntersectsFilledConvexFour(b,q))++genericDifference;
            ++cases;if(!bx&&!by)++points;
        }
    }
    if(genericDifference<=1)return 6;
    std::cout<<cases<<" ordinary historical-contract box cases checked; "<<genericDifference
             <<" differ from generic filled-shape intersection; "<<points<<" point boxes checked\n";
}
