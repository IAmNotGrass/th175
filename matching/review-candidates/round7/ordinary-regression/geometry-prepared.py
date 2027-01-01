#!/usr/bin/env python3
"""Exercise already-public, prepared ordinary VSpace geometry; no target runtime."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX = r"""
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <algorithm>
#define __fastcall
#define __declspec(x)
"""
BRIDGE = r"""
struct Entity : GeometryState { Entity *parent; };
static unsigned prepareCalls = 0;
bool prepareShape(Entity *e, GeometryState *g) {
    assert(e == g && !g->dirty);
    ++prepareCalls;
    return true;
}
// Cross-shape helpers are explicitly outside the tested subset.
bool circlePolygon(GeometryState *, GeometryState *) { std::abort(); }
bool boxPolygon(GeometryState *, GeometryState *) { std::abort(); }
bool polygonPolygon(GeometryState *, GeometryState *) { std::abort(); }
unsigned overlapQueries = 0;
"""
CASES = r"""
static unsigned dispatchChecks=0,directChecks=0;
static Entity point(int x,int y) {
    Entity e{}; e.shape=1; auto &g=e.geometry;
    g.x[0]=g.x[2]=g.x[3]=x; g.x[1]=g.y[0]=g.y[1]=y; return e;
}
static Entity circle(int x,int y,int r) {
    Entity e{}; e.shape=2; auto &g=e.geometry;
    g.x[0]=x; g.x[1]=y; g.x[2]=r;
    g.left=x-r; g.right=x+r; g.top=y-r; g.bottom=y+r; return e;
}
static void bounds(Entity &e,const int x[4],const int y[4]) {
    auto &g=e.geometry;
    for(int i=0;i<4;++i){g.x[i]=x[i];g.y[i]=y[i];}
    g.left=*std::min_element(x,x+4); g.right=*std::max_element(x,x+4);
    g.top=*std::min_element(y,y+4); g.bottom=*std::max_element(y,y+4);
}
static Entity rect(int l,int t,int w,int h) {
    Entity e{}; e.shape=3;
    const int x[]={l,l+w,l+w,l},y[]={t,t,t+h,t+h}; bounds(e,x,y); return e;
}
static Entity diamond(int x0,int y0,int r) {
    Entity e{};e.shape=4;
    const int x[]={x0,x0+r,x0,x0-r},y[]={y0-r,y0,y0+r,y0}; bounds(e,x,y);return e;
}
static Entity rightup(int l,int t,int w,int h) {
    Entity e{};e.shape=5;
    const int x[]={l+w,l+w,l+w,l},y[]={t,t,t+h,t+h};bounds(e,x,y);return e;
}
static void pair(Entity a,Entity b,bool expected) {
    assert(overlapShapes(&a,&a,&b,&b)==expected);
    assert(overlapShapes(&b,&b,&a,&a)==expected); dispatchChecks+=2;
}
static void polygonPoint(Entity p,Entity q,bool expected) {
    assert(pointPolygon(&p,&q)==expected); ++directChecks; pair(p,q,expected);
}
static int square(int v){return v*v;}
int main(){
 for(int cx=-2;cx<=2;++cx)for(int cy=-2;cy<=2;++cy)
  for(int x=-5;x<=5;++x)for(int y=-5;y<=5;++y)
   pair(point(cx,cy),point(x,y),x==cx&&y==cy);
 for(int cx=-2;cx<=2;cx+=2)for(int cy=-2;cy<=2;cy+=2)
  for(int r=1;r<=3;++r)for(int x=-5;x<=5;++x)for(int y=-5;y<=5;++y){
   const int d=square(x-cx)+square(y-cy);
   pair(circle(cx,cy,r),point(x,y),d<=square(r));
   for(int other=1;other<=3;++other)
    pair(circle(cx,cy,r),circle(x,y,other),d<=square(r+other));
  }
 struct Box{int l,t,w,h;};std::vector<Box> boxes;
 for(int l=-2;l<=2;++l)for(int t=-2;t<=2;++t)
  for(int w=1;w<=3;++w)for(int h=1;h<=3;++h){
   boxes.push_back({l,t,w,h});
   for(int x=-5;x<=5;++x)for(int y=-5;y<=5;++y)
    pair(rect(l,t,w,h),point(x,y),x>=l&&x<=l+w&&y>=t&&y<=t+h);
  }
 for(const auto a:boxes)for(const auto b:boxes){
  const bool hit=std::max(a.l,b.l)<=std::min(a.l+a.w,b.l+b.w)
             &&std::max(a.t,b.t)<=std::min(a.t+a.h,b.t+b.h);
  pair(rect(a.l,a.t,a.w,a.h),rect(b.l,b.t,b.w,b.h),hit);
 }
 for(int cx=-2;cx<=2;cx+=2)for(int cy=-2;cy<=2;cy+=2)
  for(int r=1;r<=4;++r)for(int x=-5;x<=5;++x)for(int y=-5;y<=5;++y)
   polygonPoint(point(x,y),diamond(cx,cy,r),std::abs(x-cx)+std::abs(y-cy)<=r);
 for(int l=-2;l<=2;l+=2)for(int t=-2;t<=2;t+=2)
  for(int w=1;w<=4;++w)for(int h=1;h<=4;++h)
   for(int x=-5;x<=5;++x)for(int y=-5;y<=5;++y){
    const bool in=x>=l&&x<=l+w&&y>=t&&y<=t+h&&h*(x-l)+w*(y-t)>=w*h;
    polygonPoint(point(x,y),rightup(l,t,w,h),in);
   }
 assert(overlapQueries==dispatchChecks&&prepareCalls==2*dispatchChecks);
 assert(dispatchChecks==231446 && directChecks==21780);
 std::printf("dispatch=%u direct-point-polygon=%u total=%u\n",dispatchChecks,directChecks,dispatchChecks+directChecks);
}
"""
def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="already-public matching/vspace/model.cpp")
    parser.add_argument("--compiler", action="append", help="defaults to g++ and clang++")
    args = parser.parse_args()
    public_source = args.source.read_text()
    a = public_source.index("struct GeometryState {")
    b = public_source.index("\n};", a) + 3
    types = public_source[a:b]
    a = public_source.index("bool __fastcall prepareShape(Entity *, GeometryState *);")
    b = public_source.index("\nbool VSpace::overlaps(", a)
    algorithm = public_source[a:b]
    with TemporaryDirectory(prefix="vspace-normal-geometry-") as tmp:
        d = Path(tmp)
        fixture, binary = d / "fixture.cpp", d / "fixture"
        fixture.write_text(PREFIX + types + "\n" + BRIDGE + algorithm + "\n" + CASES)
        for compiler in args.compiler or ("g++", "clang++"):
            for opt in ("-O0", "-O2"):
                subprocess.run([compiler, "-std=c++14", opt, "-Wall", "-Wextra",
                                "-pedantic-errors", str(fixture), "-o", str(binary)], check=True)
                print(compiler, opt, flush=True)
                subprocess.run([str(binary)], check=True)

if __name__ == "__main__":
    main()
