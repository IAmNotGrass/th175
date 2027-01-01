// Independent ordinary positive-winding convex synthetic geometry only.
#include <array>
#include <algorithm>
#include <iostream>
#define __declspec(x)
#define __fastcall
struct GeometryState { struct Shape { int x[4],y[4],left,right,top,bottom; } geometry{}; };
__declspec(noinline) bool __fastcall polygonPolygon(GeometryState *a, GeometryState *b) {
    const auto &u = a->geometry;
    const auto &v = b->geometry;
    if (u.right < v.left || u.left > v.right ||
        u.bottom < v.top || u.top > v.bottom)
        return false;

    for (int i = 0; i < 4; ++i) {
        const double x = u.x[i], y = u.y[i];
        int inside = 0;
        for (int j = 0; j < 4; ++j) {
            const double ax = v.x[j], ay = v.y[j];
            const int next = (j + 1) % 4;
            const double bx = v.x[next], by = v.y[next];
            const double normalY = -(bx - ax);
            double projection = normalY * (y - ay);
            const double normalX = by - ay;
            projection += (x - ax) * normalX;
            if (projection <= 0.0)
                ++inside;
        }
        if (inside == 4)
            return true;
    }

    for (int i = 0; i < 4; ++i) {
        const double x = v.x[i], y = v.y[i];
        int inside = 0;
        for (int j = 0; j < 4; ++j) {
            const double ax = u.x[j], ay = u.y[j];
            const int next = (j + 1) % 4;
            const double bx = u.x[next], by = u.y[next];
            const double normalY = -(bx - ax);
            double projection = normalY * (y - ay);
            const double normalX = by - ay;
            projection += (x - ax) * normalX;
            if (projection <= 0.0)
                ++inside;
        }
        if (inside == 4)
            return true;
    }
    return false;
}
struct Point { int x,y; };
using Quad=std::array<Point,4>;
GeometryState prepared(const Quad&q){
    GeometryState p;auto&g=p.geometry;
    g.left=g.right=q[0].x;g.top=g.bottom=q[0].y;
    for(int i=0;i<4;++i){
        g.x[i]=q[i].x;g.y[i]=q[i].y;
        g.left=std::min(g.left,g.x[i]);g.right=std::max(g.right,g.x[i]);
        g.top=std::min(g.top,g.y[i]);g.bottom=std::max(g.bottom,g.y[i]);
    }return p;
}
bool candidate(const Quad&a,const Quad&b){auto x=prepared(a),y=prepared(b);return polygonPolygon(&x,&y);}
bool inside(const Quad&q,Point p){
    for(unsigned i=0;i<4;++i){
        auto a=q[i],b=q[(i+1)%4];
        long long cross=1LL*(b.x-a.x)*(p.y-a.y)-1LL*(b.y-a.y)*(p.x-a.x);
        if(cross<0)return false;
    }
    return true;
}
// Independent semantic reference: any contained vertex in either direction.
bool reference(const Quad&a,const Quad&b){
    for(auto p:a)if(inside(b,p))return true;
    for(auto p:b)if(inside(a,p))return true;
    return false;
}
// Independent general filled convex polygon SAT, without historical restriction to vertices.
bool sat(const Quad&a,const Quad&b){
    auto axes=[&](const Quad&q){
        for(unsigned i=0;i<4;++i){
            auto p=q[i],r=q[(i+1)%4];
            const long long x=1LL*p.y-r.y,y=1LL*r.x-p.x;
            if(!x&&!y)continue;
            auto dot=[&](Point v){return x*v.x+y*v.y;};
            auto alo=dot(a[0]),ahi=alo,blo=dot(b[0]),bhi=blo;
            for(unsigned j=1;j<4;++j){
                auto av=dot(a[j]),bv=dot(b[j]);
                alo=std::min(alo,av);ahi=std::max(ahi,av);
                blo=std::min(blo,bv);bhi=std::max(bhi,bv);
            }
            if(ahi<blo||bhi<alo)return false;
        }
        return true;
    };
    return axes(a)&&axes(b);
}
Quad rectangle(int x,int y,int w,int h){return {{{x,y},{x+w,y},{x+w,y+h},{x,y+h}}};}
bool checked(const Quad&a,const Quad&b,bool expected){
    return candidate(a,b)==expected&&candidate(b,a)==expected&&reference(a,b)==expected;
}
int main(){
    const Quad horizontal=rectangle(0,4,10,2), vertical=rectangle(4,0,2,10);
    if(!checked(horizontal,vertical,false)||!sat(horizontal,vertical))return 1;
    const Quad outer=rectangle(0,0,20,20), inner=rectangle(3,3,10,10);
    if(!checked(outer,inner,true)||!sat(outer,inner))return 2;
    if(!checked(outer,rectangle(20,20,4,5),true)||
       !checked(outer,rectangle(20,4,4,5),true)||
       !checked(outer,rectangle(21,4,4,5),false))return 3;
    // Duplicate-leading triangle is a valid nonzero-area convex cycle; zero edge naturally counts.
    const Quad triangle={{{0,0},{0,0},{12,0},{0,12}}};
    if(!checked(triangle,rectangle(2,2,2,2),true)||
       !checked(triangle,rectangle(6,6,2,2),true)||
       !checked(triangle,rectangle(9,9,2,2),false))return 4;
    unsigned cases=8,genericDifference=1,reverseChecks=8,triangleCases=3;
    for(int ox:{20,300,900})for(int oy:{20,200,500})
    for(int w:{2,5,8})for(int h:{2,5,8}){
        const Quad shapes[]={
            rectangle(ox,oy,10*w,10*h),
            {{{ox,oy-5*h},{ox+5*w,oy},{ox,oy+5*h},{ox-5*w,oy}}},
            {{{ox,oy},{ox+3*w,oy+4*w},{ox+3*w-4*h,oy+4*w+3*h},{ox-4*h,oy+3*w}}},
            {{{ox,oy},{ox+10*w,oy},{ox+8*w,oy+10*h},{ox+w,oy+8*h}}},
            {{{ox,oy},{ox,oy},{ox+10*w,oy},{ox,oy+10*h}}}
        };
        for(unsigned i=0;i<5;++i)for(unsigned j=0;j<5;++j)
        for(int x=-15;x<=10*w+15;x+=5)for(int y=-15;y<=10*h+15;y+=5){
            auto a=shapes[i],b=shapes[j];
            for(auto& p:b){p.x+=x;p.y+=y;}
            bool expected=reference(a,b);
            if(!checked(a,b,expected))return 5;
            const bool full=sat(a,b);
            if(expected&&!full)return 6;
            if(expected!=full)++genericDifference;
            ++cases;++reverseChecks;
            if(i==4||j==4)++triangleCases;
        }
    }
    if(genericDifference<=1)return 7;
    std::cout<<cases<<" ordinary historical polygon cases checked both directions; "
             <<genericDifference<<" differ from general SAT; "<<triangleCases<<" duplicate-leading triangle cases\n";
    return reverseChecks==cases?0:8;
}
