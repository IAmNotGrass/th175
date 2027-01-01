#include "../circle-polygon-math-oracle/circle-convex-oracle.hpp"
#include <array>
#include <cmath>
#include <iostream>
#include <algorithm>
#define __declspec(x)
#define __fastcall
struct GeometryState { struct Shape { int x[4],y[4],left,right,top,bottom; } geometry{}; };
__declspec(noinline) bool __fastcall circlePolygon(GeometryState *circle, GeometryState *polygon) {
    const auto &c = circle->geometry;
    const auto &q = polygon->geometry;
    if (c.y[0] < q.left || c.x[3] > q.right ||
        c.y[2] < q.top || c.y[1] > q.bottom)
        return false;

    const int x = c.x[0], y = c.x[1];
    const int radius = c.x[2];
    const int radiusSquared = radius * radius;
    for (int i = 0; i < 4; ++i) {
        const int dx = x - q.x[i], dy = y - q.y[i];
        if (dy * dy + dx * dx <= radiusSquared)
            return true;
    }

    const int middleX = (q.left + q.right) / 2;
    // The historical midpoint uses right, not bottom, for its Y coordinate.
    const int middleY = (q.top + q.right) / 2;
    const int dx = x - middleX, dy = y - middleY;
    if (dy * dy + dx * dx <= radiusSquared)
        return true;

    for (int i = 0; i < 4; ++i) {
        const int a = i % 4;
        const double ax = q.x[a], ay = q.y[a];
        const int b = (i + 1) % 4;
        const double bx = q.x[b], by = q.y[b];
        const double edgeX = bx - ax, edgeY = by - ay;
        const double length = sqrt(edgeY * edgeY + edgeX * edgeX);
        const double normalX = -edgeY / length;
        const double normalY = edgeX / length;
        double projection = normalX * (x - ax);
        projection += normalY * (y - ay);
        if (projection < -radius)
            return false;
    }
    return true;
}
using Quad=std::array<GeometryPoint,4>;
long long distance2(long long x,long long y){return x*x+y*y;}
GeometryState packCircle(int x,int y,int r){
    GeometryState c;
    c.geometry.x[0]=x;c.geometry.x[1]=y;c.geometry.x[2]=r;
    c.geometry.x[3]=x-r;c.geometry.y[0]=x+r;
    c.geometry.y[1]=y-r;c.geometry.y[2]=y+r;
    return c;
}
GeometryState packPolygon(const Quad&q){
    GeometryState p;auto& g=p.geometry;
    g.left=g.right=int(q[0].x);g.top=g.bottom=int(q[0].y);
    for(int i=0;i<4;++i){
        g.x[i]=int(q[i].x);g.y[i]=int(q[i].y);
        g.left=std::min(g.left,g.x[i]);g.right=std::max(g.right,g.x[i]);
        g.top=std::min(g.top,g.y[i]);g.bottom=std::max(g.bottom,g.y[i]);
    }
    return p;
}
// Independently expressed bounded integer geometry oracle of the supplied
// historical semantic stages. Half-plane tolerance is checked through
// cross-product squaring (no candidate's normalized floating evaluation).
bool historyIdeal(int x,int y,int r,const Quad&q,bool anomalousY=true){
    auto g=packPolygon(q).geometry;
    if(x+r<g.left||x-r>g.right||y+r<g.top||y-r>g.bottom)return false;
    const auto r2=distance2(r,0);
    for(auto p:q)if(distance2(x-int(p.x),y-int(p.y))<=r2)return true;
    const int mx=(g.left+g.right)/2;
    const int my=(g.top+(anomalousY?g.right:g.bottom))/2;
    if(distance2(x-mx,y-my)<=r2)return true;
    for(unsigned i=0;i<4;++i){
        auto a=q[i],b=q[(i+1)%4];
        long long ex=int(b.x)-int(a.x),ey=int(b.y)-int(a.y);
        long long cross=ex*(y-int(a.y))-ey*(x-int(a.x));
        if(cross<0&&cross*cross>r2*distance2(ex,ey))return false;
    }
    return true;
}
bool actual(int x,int y,int r,const Quad&q){
    auto circle=packCircle(x,y,r), polygon=packPolygon(q);
    return circlePolygon(&circle,&polygon);
}
int main(){
    const Quad square={{{100,100},{120,100},{120,120},{100,120}}};
    if(!actual(96,96,5,square)||circleIntersectsFilledConvexFour({96,96},5,square))return 1; // finite corner false positive by face normals
    if(!actual(96,96,6,square)||!circleIntersectsFilledConvexFour({96,96},6,square))return 2;
    if(!actual(110,96,4,square)||actual(110,95,4,square)||!actual(110,110,0,square))return 3;
    const Quad thin={{{120,100},{180,160},{176,164},{116,104}}};
    if(!actual(148,140,1,thin)||!historyIdeal(148,140,1,thin,true)||
       historyIdeal(148,140,1,thin,false)||circleIntersectsFilledConvexFour({148,140},1,thin))return 4;
    // Signed integer midpoint division toward zero (negative valid finite map coordinates).
    const Quad negative={{{-181,-160},{-121,-100},{-125,-96},{-185,-156}}};
    const auto g=packPolygon(negative).geometry;
    if((g.top+g.right)/2!=-140)return 5;
    if(actual(-153,-140,1,negative)!=historyIdeal(-153,-140,1,negative))return 6;
    unsigned compared=6,differentIdeal=0,differentGeneric=0,midpointDifference=0,nearBoundary=0;
    for(int ox:{10,100,900})for(int oy:{10,200,500})
    for(int w:{2,4,8})for(int h:{2,4,8})
    for(int x=ox-4*h-12;x<=ox+3*w+12;x+=4)
    for(int y=oy-12;y<=oy+4*w+3*h+12;y+=4)
    for(int r:{0,1,4,8,16}){
        const Quad q={{{double(ox),double(oy)},{double(ox+3*w),double(oy+4*w)},{double(ox+3*w-4*h),double(oy+4*w+3*h)},{double(ox-4*h),double(oy+3*h)}}};
        bool a=actual(x,y,r,q), ideal=historyIdeal(x,y,r,q);
        if(a!=ideal){
            ++differentIdeal;
            bool equality=false;
            for(unsigned i=0;i<4;++i){
                long long ex=int(q[(i+1)%4].x)-int(q[i].x),ey=int(q[(i+1)%4].y)-int(q[i].y);
                long long c=ex*(y-int(q[i].y))-ey*(x-int(q[i].x));
                equality=equality||(c<=0&&c*c==1LL*r*r*distance2(ex,ey));
            }
            if(!equality)return 7;
            ++nearBoundary;
        }
        if(a!=circleIntersectsFilledConvexFour({double(x),double(y)},r,q))++differentGeneric;
        if(ideal!=historyIdeal(x,y,r,q,false))++midpointDifference;
        ++compared;
    }
    if(!differentGeneric || !midpointDifference || differentIdeal!=nearBoundary)return 8;
    std::cout<<compared<<" ordinary historical-semantics scenarios checked; exact mathematical ideal discrepancies "<<differentIdeal
             <<" (all exact half-plane tangencies); generic-geometry differences "<<differentGeneric
             <<"; anomalous midpoint effect "<<midpointDifference<<"\n";
}
