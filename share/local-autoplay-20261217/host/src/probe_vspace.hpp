// VSpace collision space reconstructed from vspace.avs (base 01320000); rules in
// notes/20 (registration, commit, restore) and notes/24 (queries).
//
// Entities keep three 29-int snapshots like the native (current, previous,
// older) including each snapshot's cached geometry and dirty flag, because
// feedback and one-way barriers read those stale copies. Candidates are every
// entity linked into the native quadtree (root cell or any cell); the narrow
// phase decides contacts, so only their order can differ from the native,
// which walks quadtree cells (registration order is used here).
#ifndef TH175_PROBE_VSPACE_HPP
#define TH175_PROBE_VSPACE_HPP
#include <squirrel.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <set>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "probe_animation.hpp"

namespace probe_vspace {
// Flat view of an entity's current parameters (notes/20, test_vspace_native).
struct Entity {
    int32_t x=0,y=0,left=0,top=0,width=0,height=0,shape=0;
    int32_t dx=0,dy=0;uint32_t flags=0,mask=0xffffffffu,barrier=15;
    float angle=0,scale_x=1,scale_y=1;
    void position(int32_t xx,int32_t yy){dx=(int32_t)((uint32_t)xx-(uint32_t)x);dy=(int32_t)((uint32_t)yy-(uint32_t)y);x=xx;y=yy;}
};
// One native snapshot: [0..9] parameters, +0x28..+0x54 geometry, +0x58 dirty,
// [0x17..0x18] movement, [0x19..0x1c] bounds left/right/top/bottom.
struct Snap {
    int32_t x=0,y=0,left=0,top=0,width=0,height=0,shape=0;float angle=0,sx=1,sy=1;
    std::array<int32_t,12> g{};bool dirty=true;int32_t dx=0,dy=0;std::array<int32_t,4> b{};
};
using Params = probe_animation::Params;

class Space {
public:
    struct Ref {
        HSQUIRRELVM vm=nullptr;HSQOBJECT object;
        Ref(){sq_resetobject(&object);}
        Ref(HSQUIRRELVM v,HSQOBJECT o):vm(v),object(o){sq_addref(vm,&object);}
        Ref(const Ref &r):vm(r.vm),object(r.object){if(vm)sq_addref(vm,&object);}
        Ref(Ref &&r):vm(r.vm),object(r.object){r.vm=nullptr;sq_resetobject(&r.object);}
        Ref& operator=(Ref r){std::swap(vm,r.vm);std::swap(object,r.object);return *this;}
        ~Ref(){if(vm)sq_release(vm,&object);}
        bool empty()const{return vm==nullptr;}
    };
    struct Node {
        uint32_t id=0;Snap cur,prev,older;uint32_t flags=0,mask=0xffffffffu,barrier=15;
        Ref instance;Node *parent=nullptr;uint32_t bit=0;std::vector<Node*> subs;
        bool initialized=false,offscreen=false,alive=true;
        // Quadtree node: level -1 is unlinked; `listed` is false for nodes a world
        // change left in a dropped cell array (they stay unreachable).
        // Unlinked: level -1 and code all ones, as 01323aa0 and the constructor leave it.
        int level=-1;uint64_t code=~0ull;bool listed=false;std::list<Node*>::iterator where;std::array<int32_t,4> node_bounds{};
        std::vector<Node*> contacts,filtered;
        Entity view;
        // A root entity without original bounds (no seed): its first computed
        // bounds also stand in for the older and previous snapshots' copies.
        bool unset_bounds=false;
        // [0x7e..0x80], [0x82..0x83]: the candidates of the last collection and
        // the space revision they belong to (01324a80).
        std::vector<Node*> cache;uint64_t cache_version=0;
        unsigned lookups=0;std::array<int32_t,4> first_b{};   // fresh-barrier statistics
    };
    // 01324650 leaves a new entity's current bounds [0x19..0x1c] uninitialized
    // (the block comes from game.exe's malloc and keeps what it held before).
    // The first two lookups copy them into the older snapshot that one-way
    // barriers test. An oracle run supplies the original's values in creation
    // order (recorder vspace-memory.bin, 'A' records); see notes/24. Without
    // them a new root entity's first computed bounds are used instead: in
    // reimu-2 that agrees with the original in 336 of 371 such barrier checks,
    // zero bounds in 35.
    struct Seed{uint32_t frame;std::array<int32_t,4> b;};
    std::vector<Seed> seeds;size_t next_seed=0;bool seeds_lost=false;
    std::function<uint32_t()> current_frame;
    uint64_t fresh_checks=0,fresh_zero_differs=0,fresh_real_differs=0;
private:
    struct Stack {HSQUIRRELVM v;SQInteger top;Stack(HSQUIRRELVM vm):v(vm),top(sq_gettop(vm)){}~Stack(){sq_settop(v,top);}};
    HSQUIRRELVM owner_=nullptr;
    std::map<uint32_t,std::unique_ptr<Node>> nodes_;   // every entity incl. sub-shapes
    std::vector<Node*> order_;                         // native entity list order
    std::vector<uint32_t> removed_;                    // unregistered this frame
    std::vector<Node*> destroyed_;                     // freed at the next frame(), as 013248e0 / avs_interactive
    // Handles start at 0x40000000: the original's are heap addresses, so a small
    // serial could equal an ordinary script integer (a rand() result, a count)
    // and the trace comparison would read that integer as a handle.
    uint32_t serial_=0x3fffffff;unsigned commits_=0;
    int32_t view_x_=0,view_y_=0,view_w_=1920,view_h_=1080;
    // +0x3d8 (the quadtree's +0xa8): bumped by every link, unlink, move to the
    // root cell, destroy and world change; candidate caches are keyed by it.
    uint64_t revision_=0;
    // Linear quadtree (01323350): world side = max(w,h) + 2*margin; level k
    // cells start at offset[k]; an unwritten offset stays 0 like the native.
    int32_t world_=1024,margin_=0,depth_=0,unit_x_=1,unit_y_=1;uint64_t total_=1;std::array<uint64_t,24> offset_{};
    std::map<uint64_t,std::list<Node*>> cells_;
    // 01323f40: a cell whose walk yields more than 48 entities keeps that list and
    // later walks copy it instead of the live list. Unlinking a node from the cell
    // and placing a node into it (01323800) clear it; moving a node into the root
    // (setters, off-world entities with offscreen) does not, so the root can miss
    // entities moved there after the walk (kanako-easy frame 60,030).
    std::map<uint64_t,std::vector<Node*>> snapshots_;
    static uint64_t morton(uint32_t x,uint32_t y){uint64_t r=0;for(int i=0;i<32;++i){r|=(uint64_t)((x>>i)&1u)<<(2*i);r|=(uint64_t)((y>>i)&1u)<<(2*i+1);}return r;}
    void build_tree(int32_t w,int32_t h,int32_t d,int32_t margin){
        int32_t s=std::max(w,h);
        if(d<0){d=0;uint32_t u=(uint32_t)s;if(u>=0x81){do{u>>=1;++d;}while(0x80<u);}}
        if(d>=9)d=8;
        offset_.fill(0);total_=1;margin_=margin;world_=s+margin*2;
        int levels=0,lv=0;uint64_t p2=1;
        for(lv=0;lv<d+2;++lv){
            p2=1ull<<lv;offset_[lv]=total_-1;total_+=1ull<<(2*lv);
            if((int64_t)world_/(int64_t)p2*2<100)break;
            ++levels;
        }
        // p2 doubles at the top of each pass (01323350), so a loop that runs out
        // without the size break leaves it at its last pass, 2^(d+1), not 2^(d+2):
        // the unit is then world / 2^d (Murasa's 1600x384, depth 4: 116, not 58).
        int64_t half=(int64_t)(p2/2);if(half<=0)half=1;
        depth_=levels;unit_x_=(int32_t)(world_/half);unit_y_=(int32_t)(world_/half);
        if(unit_x_<=0)unit_x_=unit_y_=1;
        if(debug_frame()>=0){fprintf(stderr,"VSDEBUG build_tree w=%d h=%d d=%d margin=%d -> world=%d depth=%d unit=%d total=%llu offsets",w,h,d,margin,world_,depth_,unit_x_,(unsigned long long)total_);
            for(int i=0;i<=depth_+1&&i<24;++i)fprintf(stderr," %llu",(unsigned long long)offset_[i]);fprintf(stderr,"\n");}
    }

    static void property(HSQUIRRELVM v,const Ref &object,const char *key){
        sq_pushobject(v,object.object);sq_pushstring(v,key,-1);
        if(SQ_FAILED(sq_get(v,-2)))throw std::runtime_error(std::string("\"")+key+"\" is not found.");
    }
    static int32_t integer(HSQUIRRELVM v,const Ref &object,const char *key){
        Stack stack(v);property(v,object,key);SQInteger value;
        if(SQ_FAILED(sq_getinteger(v,-1,&value)))throw std::runtime_error(std::string("VSpace integer property required: ")+key);return value;
    }
    static float number(HSQUIRRELVM v,const Ref &object,const char *key){
        Stack stack(v);property(v,object,key);SQFloat value;
        if(SQ_FAILED(sq_getfloat(v,-1,&value)))throw std::runtime_error(std::string("VSpace numeric property required: ")+key);return value;
    }
    static void set(HSQUIRRELVM v,const Ref &object,const char *key,int32_t value){
        Stack stack(v);sq_pushobject(v,object.object);sq_pushstring(v,key,-1);sq_pushinteger(v,value);
        if(SQ_FAILED(sq_newslot(v,-3,SQFalse)))throw std::runtime_error("VSpace restore requires writable object fields");
    }
    static void set(HSQUIRRELVM v,const Ref &object,const char *key,float value){
        Stack stack(v);sq_pushobject(v,object.object);sq_pushstring(v,key,-1);sq_pushfloat(v,value);
        if(SQ_FAILED(sq_newslot(v,-3,SQFalse)))throw std::runtime_error("VSpace restore requires writable object fields");
    }
    Node *find(uint32_t id){auto i=nodes_.find(id);return i==nodes_.end()||!i->second->alive?nullptr:i->second.get();}
    // TH175_VSPACE_DEBUG=<frame>: print every lookup of that frame with its
    // candidates; TH175_VSPACE_WATCH=<id>,...: print those nodes' cell changes.
    // Diagnostics only (stderr), no effect on behaviour.
    // TH175_VSPACE_DEBUG=<frame> or <from>-<to>.
    static long debug_frame(){static long f=[]{const char *e=getenv("TH175_VSPACE_DEBUG");return e?atol(e):-1L;}();return f;}
    static long debug_last(){static long f=[]{const char *e=getenv("TH175_VSPACE_DEBUG");const char *d=e?strchr(e,'-'):nullptr;return d?atol(d+1):debug_frame();}();return f;}
    bool debugging()const{if(debug_frame()<0||!current_frame)return false;long f=(long)current_frame();return f>=debug_frame()&&f<=debug_last();}
    static bool watched(uint32_t id){static std::vector<uint32_t> w=[]{std::vector<uint32_t> r;const char *e=getenv("TH175_VSPACE_WATCH");
        for(const char *p=e;p&&*p;){char *end;unsigned long v=strtoul(p,&end,0);if(end==p)break;r.push_back((uint32_t)v);p=*end?end+1:end;}return r;}();
        return std::find(w.begin(),w.end(),id)!=w.end();}
    void watch_event(const char *what,const Node &n){if(watched(n.id))fprintf(stderr,"VSWATCH frame=%u %s id=%#x level=%d code=%llu rev=%llu\n",current_frame?current_frame():0,what,n.id,n.level,(unsigned long long)n.code,(unsigned long long)revision_);}

    // ---- quadtree membership (01323800 insert, 01323aa0 unlink, setters' relink)
    void unlink(Node &n){
        if(n.level==-1)return;
        snapshots_.erase(offset_[std::min(n.level,23)]+n.code);
        if(n.listed){auto c=cells_.find(offset_[std::min(n.level,23)]+n.code);if(c!=cells_.end())c->second.erase(n.where);n.listed=false;}
        watch_event("unlink",n);n.level=-1;n.code=~0ull;++revision_;
    }
    void link(Node &n,int level,uint64_t code,bool placed=false){
        if(placed)snapshots_.erase(offset_[std::min(level,23)]+code);
        auto &list=cells_[offset_[std::min(level,23)]+code];list.push_front(&n);n.where=list.begin();n.listed=true;n.level=level;n.code=code;++revision_;watch_event("link",n);
    }
    void to_root(Node &n){if(n.level!=0){unlink(n);link(n,0,0);}}
    // A changed shape-relevant field: unshaped entities leave the tree; shaped
    // ones not already in the root cell move there (also unlinked ones).
    void relink_changed(Node &n){if(n.cur.shape==0)unlink(n);else if(n.level!=0)to_root(n);}
    void insert(Node &n,int32_t l,int32_t t,int32_t r,int32_t b){
        int32_t L=l+margin_,T=t+margin_,R=r+margin_,B=b+margin_;
        if(L<0||R<0||world_<=L||world_<=R||T<0||B<0||world_<=T||world_<=B){if(n.offscreen)to_root(n);else unlink(n);return;}
        n.node_bounds={{l,t,r,b}};
        uint64_t c1=morton((uint32_t)(L/unit_x_),(uint32_t)(T/unit_y_)),c2=morton((uint32_t)(R/unit_x_),(uint32_t)(B/unit_y_));
        int level=depth_;
        while(c1!=c2){--level;c1>>=2;c2>>=2;if(level<1){level=0;c1=0;break;}}
        if(c1<total_){
            if(n.level==level&&n.code==c1)return;
            unlink(n);link(n,level,c1,true);return;
        }
        if(n.level!=0)to_root(n);
    }
    // 01323b40: ancestors (parent first), the node's own cell, then descendant
    // cells breadth-first, children 0..3; each cell newest first.
    void collect(const Node &q,std::vector<Node*> &out){
        // Cell index = level offset (a 32-bit int, sign-extended) + code, in
        // 64-bit arithmetic; the native skips a negative index or one >= total.
        // An unlinked node (level -1, code all ones) reads "offset[-1]", the
        // high word of the total, and its descendant codes wrap around to the
        // cells of the lower levels, several times over (reimu-2 frame 66,267).
        auto take=[&](int level,uint64_t code){
            uint64_t base=level<0?(uint64_t)(uint32_t)(total_>>32):(uint64_t)(int64_t)(int32_t)offset_[std::min(level,23)];
            uint64_t index=base+code;if((int64_t)index<0||index>=total_)return;
            auto snap=snapshots_.find(index);if(snap!=snapshots_.end()){out.insert(out.end(),snap->second.begin(),snap->second.end());return;}
            auto c=cells_.find(index);if(c==cells_.end())return;
            size_t start=out.size();for(Node *e:c->second)out.push_back(e);
            if(out.size()-start>48)snapshots_[index].assign(out.begin()+start,out.end());
        };
        int level=q.level;uint64_t code=q.code;size_t stored=0;
        for(int l=level-1;l>=0;--l){if(stored>=total_)break;take(l,code>>(2*(level-l)));++stored;}
        take(level,code);++stored;
        std::vector<uint64_t> frontier{code};
        for(int l=level+1;l<=depth_;++l){
            std::vector<uint64_t> next;
            for(uint64_t c:frontier)for(uint64_t k=0;k<4;++k){if(stored>=total_)break;next.push_back(c<<2|k);take(l,c<<2|k);++stored;}
            frontier.swap(next);
        }
    }

    // ---- 01321880: geometry of `s` from the entity's current parameters
    static double cosine(float a){return std::cos((double)a);}
    static double sine(float a){return std::sin((double)a);}
    bool bounds(Node &n,Snap &s){
        if(!s.dirty)return true;
        Node &t=n.parent?*n.parent:n;const Snap &p=n.cur,&tp=t.cur;uint32_t f=n.flags;
        auto rotate=[&](int32_t &x,int32_t &y){double c=cosine(tp.angle),si=sine(tp.angle);double X=x,Y=y;x=(int32_t)(c*X-si*Y);y=(int32_t)(c*Y+si*X);};
        auto finish=[&](int32_t L,int32_t R,int32_t T,int32_t B){insert(n,L,T,R,B);n.cur.b={{L,R,T,B}};s.dirty=false;return true;};
        if(p.shape==1){
            if(!(f&2))return false;
            int32_t x=p.width/2+p.left,y=p.top+p.height/2;
            if(f&0x10)rotate(x,y);
            if(f&0x100){x=(int32_t)((float)x*tp.sx);y=(int32_t)((float)y*tp.sy);}
            x+=tp.x;y+=tp.y;s.g[0]=x;s.g[1]=y;s.g[2]=x;s.g[3]=x;s.g[4]=y;s.g[5]=y;
            return finish(x,x,y,y);
        }
        if(p.shape==2){
            if(!(f&2))return false;
            int32_t r=std::max(p.width,p.height)/2,x=p.left+r,y=p.top+r;
            if(f&0x10)rotate(x,y);
            if(f&0x100){double k=std::max(std::fabs((double)tp.sx),std::fabs((double)tp.sy));r=(int32_t)((double)r*k);x=(int32_t)((double)x*k);y=(int32_t)((double)y*k);}
            x+=tp.x;y+=tp.y;s.g[0]=x;s.g[1]=y;s.g[2]=r;s.g[3]=x-r;s.g[4]=x+r;s.g[5]=y-r;s.g[6]=y+r;
            return finish(x-r,x+r,y-r,y+r);
        }
        if(p.shape<3||p.shape>5||!(f&2))return false;
        std::array<int32_t,4> X,Y;
        if(p.shape==3){
            // Axis-aligned: only the centre rotates.
            int32_t cx=p.left+p.width/2,cy=p.top+p.height/2;
            if(f&0x10)rotate(cx,cy);
            int32_t x0=cx-p.width/2,y0=cy-p.height/2;
            X={{x0,x0+p.width,x0+p.width,x0}};Y={{y0,y0,y0+p.height,y0+p.height}};
        }else{
            X={{p.left,p.left+p.width,p.left+p.width,p.left}};Y={{p.top,p.top,p.top+p.height,p.top+p.height}};
            if(p.shape==5)X[0]=p.left+p.width;
            if((f&0x10)&&tp.angle!=0.0f)for(int i=0;i<4;++i)rotate(X[i],Y[i]);
        }
        if(f&0x100){
            if(tp.sx*tp.sy<0.0f){
                if(p.shape==3?!(0.0f<=tp.sx):tp.sx<0.0f){std::swap(X[0],X[1]);std::swap(X[2],X[3]);}
                else{std::swap(Y[0],Y[3]);std::swap(Y[1],Y[2]);}
            }
            for(int i=0;i<4;++i){X[i]=(int32_t)((float)X[i]*tp.sx);Y[i]=(int32_t)((float)Y[i]*tp.sy);}
        }
        for(int i=0;i<4;++i){X[i]+=tp.x;Y[i]+=tp.y;}
        int32_t L=X[3],R=X[3],T=Y[3],B=Y[3];
        for(int i=0;i<3;++i){L=std::min(L,X[i]);R=std::max(R,X[i]);T=std::min(T,Y[i]);B=std::max(B,Y[i]);}
        for(int i=0;i<4;++i){s.g[i]=X[i];s.g[4+i]=Y[i];}
        s.g[8]=L;s.g[9]=R;s.g[10]=T;s.g[11]=B;
        return finish(L,R,T,B);
    }

    // ---- 01322e80 and helpers (geometry indices: see Snap / notes/24)
    static bool inside_edges(const Snap &poly,double px,double py){
        for(int i=0;i<4;++i){int j=(i+1)%4;double x0=poly.g[i],y0=poly.g[4+i];
            if(-((double)poly.g[4+j]-y0)*(px-x0)+((double)poly.g[j]-x0)*(py-y0)<0.0)return false;}
        return true;
    }
    static int edges_inside(const Snap &poly,double px,double py){
        int n=0;for(int i=0;i<4;++i){int j=(i+1)%4;double x0=poly.g[i],y0=poly.g[4+i];
            if(-((double)poly.g[j]-x0)*(py-y0)+(px-x0)*((double)poly.g[4+j]-y0)<=0.0)++n;}
        return n;
    }
    static bool point_poly(const Snap &pt,const Snap &poly){                       // 01322580
        if(!(poly.g[8]<=pt.g[3]&&pt.g[2]<=poly.g[9]&&poly.g[10]<=pt.g[5]&&pt.g[4]<=poly.g[11]))return false;
        return inside_edges(poly,pt.g[0],pt.g[1]);
    }
    static bool circle_poly(const Snap &c,const Snap &poly){                       // 01322650
        if(c.g[4]<poly.g[8]||poly.g[9]<c.g[3]||c.g[6]<poly.g[10]||poly.g[11]<c.g[5])return false;
        int32_t r=c.g[2],cx=c.g[0],cy=c.g[1];
        for(int i=0;i<4;++i){int32_t a=cy-poly.g[4+i],b=cx-poly.g[i];if(a*a+b*b<=r*r)return true;}
        // The native takes the box centre's y from (miny + maxx) / 2.
        int32_t ox=cx-(poly.g[8]+poly.g[9])/2,oy=cy-(poly.g[10]+poly.g[9])/2;
        if(r*r<oy*oy+ox*ox){
            for(int i=0;i<4;++i){int j=(i+1)%4;double ey=(double)poly.g[4+j]-(double)poly.g[4+i],ex=(double)poly.g[j]-(double)poly.g[i];
                double len=std::sqrt(ey*ey+ex*ex);
                if((-ey/len)*((double)cx-(double)poly.g[i])+((double)cy-(double)poly.g[4+i])*(ex/len)<(double)(-r))return false;}
        }
        return true;
    }
    static bool box_poly(const Snap &a,const Snap &poly){                          // 01322820
        if(!(poly.g[8]<=a.g[9]&&a.g[8]<=poly.g[9]&&poly.g[10]<=a.g[11]&&a.g[10]<=poly.g[11]))return false;
        for(int i=0;i<4;++i){int32_t x=poly.g[i],y=poly.g[4+i];if(a.g[0]<=x&&x<=a.g[2]&&a.g[4]<=y&&y<=a.g[6])return true;}
        for(int i=0;i<4;++i)if(edges_inside(poly,a.g[i],a.g[4+i])==4)return true;
        return false;
    }
    static bool poly_poly(const Snap &a,const Snap &b){                            // 01322a70
        if(!(b.g[8]<=a.g[9]&&a.g[8]<=b.g[9]&&b.g[10]<=a.g[11]&&a.g[10]<=b.g[11]))return false;
        for(int i=0;i<4;++i)if(edges_inside(b,a.g[i],a.g[4+i])==4)return true;
        for(int i=0;i<4;++i)if(edges_inside(a,b.g[i],b.g[4+i])==4)return true;
        return false;
    }
    static bool box_box(const Snap &a,const Snap &b){
        if(!(b.g[8]<=a.g[9]&&a.g[8]<=b.g[9]&&b.g[10]<=a.g[11]&&a.g[10]<=b.g[11]))return false;
        if((a.g[10]<=b.g[10]&&b.g[11]<=a.g[11])||(a.g[8]<=b.g[8]&&b.g[9]<=a.g[9])||(b.g[10]<=a.g[10]&&a.g[11]<=b.g[11])||(b.g[8]<=a.g[8]&&a.g[9]<=b.g[9]))return true;
        for(int i=0;i<4;++i){
            int32_t x=a.g[i],y=a.g[4+i];if(b.g[0]<=x&&x<=b.g[2]&&b.g[4]<=y&&y<=b.g[6])return true;
            x=b.g[i];y=b.g[4+i];if(a.g[0]<=x&&x<=a.g[2]&&a.g[4]<=y&&y<=a.g[6])return true;
        }
        return false;
    }
    bool test(Node &a,Snap &sa,Node &b,Snap &sb){
        if(&a==&b||a.parent==&b||b.parent==&a||a.cur.shape==0||b.cur.shape==0)return false;
        if(!bounds(a,sa)||!bounds(b,sb))return false;
        int s=a.cur.shape,t=b.cur.shape;bool ap=s==4||s==5,bp=t==4||t==5;
        auto circle=[](const Snap &c,int32_t x,int32_t y,int32_t r){int32_t dx=x-c.g[0],dy=y-c.g[1];return dy*dy+dx*dx<=r*r;};
        if(s==1){
            if(t==1)return sa.g[0]==sb.g[0]&&sa.g[1]==sb.g[1];
            if(t==2)return circle(sb,sa.g[0],sa.g[1],sb.g[2]);
            if(t==3)return sb.g[0]<=sa.g[0]&&sa.g[0]<=sb.g[2]&&sb.g[4]<=sa.g[1]&&sa.g[1]<=sb.g[6];
            if(bp)return point_poly(sa,sb);
            return false;
        }
        if(s==2){
            if(t==1)return circle(sa,sb.g[0],sb.g[1],sa.g[2]);
            if(t==2)return circle(sb,sa.g[0],sa.g[1],sb.g[2]+sa.g[2]);
            if(t==3||bp)return circle_poly(sa,sb);
            return false;
        }
        if(s==3){
            if(t==1)return sa.g[0]<=sb.g[0]&&sb.g[0]<=sa.g[2]&&sa.g[4]<=sb.g[1]&&sb.g[1]<=sa.g[6];
            if(t==2)return circle_poly(sb,sa);
            if(t==3)return box_box(sa,sb);
            if(bp)return box_poly(sa,sb);
            return false;
        }
        if(ap){
            if(t==1)return point_poly(sb,sa);
            if(t==2)return circle_poly(sb,sa);
            if(t==3)return box_poly(sb,sa);
            if(bp)return poly_poly(sa,sb);
        }
        return false;
    }

    // ---- setters (013258xx): change -> dirty and relink; mask/barrier plain
    void set_position(Node &n,int32_t x,int32_t y){
        if(n.cur.x!=x||n.cur.y!=y)relink_changed(n);
        n.cur.dx=x-n.cur.x;n.cur.dy=y-n.cur.y;n.cur.x=x;n.cur.y=y;
        for(Node *s:n.subs){if(s->cur.shape==0)unlink(*s);else if(s->level!=0)to_root(*s);s->cur.dirty=true;}
        n.cur.dirty=true;
    }
    void set_rect(Node &n,int32_t l,int32_t t,int32_t w,int32_t h){
        if(n.cur.left!=l||n.cur.top!=t||n.cur.width!=w||n.cur.height!=h)relink_changed(n);
        n.cur.left=l;n.cur.top=t;n.cur.width=w;n.cur.height=h;n.cur.dirty=true;
    }
    void set_shape(Node &n,int32_t shape){
        if(n.cur.shape!=shape){if(n.cur.shape==0)unlink(n);else if(n.level!=0)to_root(n);}
        n.cur.shape=shape;n.cur.dirty=true;
    }
    void set_angle(Node &n,float a){
        if(n.cur.angle!=a){if(n.cur.shape==0){unlink(n);n.cur.angle=a;n.cur.dirty=true;return;}if(n.level!=0)to_root(n);}
        n.cur.angle=a;n.cur.dirty=true;
    }
    void set_scale(Node &n,float sx,float sy){
        if(n.cur.sx!=sx||n.cur.sy!=sy)relink_changed(n);
        n.cur.sx=sx;n.cur.sy=sy;
        for(Node *s:n.subs){if(s->cur.shape==0)unlink(*s);else if(s->level!=0)to_root(*s);s->cur.dirty=true;}
        n.cur.dirty=true;
    }
    Node *make(Node *parent){
        auto n=std::unique_ptr<Node>(new Node);n->id=++serial_;Node *p=n.get();nodes_.emplace(p->id,std::move(n));order_.push_back(p);
        bool seeded=false;
        if(!seeds_lost&&next_seed<seeds.size()){
            const Seed &s=seeds[next_seed++];uint32_t at=current_frame?current_frame():s.frame;
            if(s.frame!=at){seeds_lost=true;fprintf(stderr,"vspace seeds: record %zu is from frame %u, host is at frame %u; seeds no longer used\n",next_seed-1,s.frame,at);}
            else{p->cur.b=s.b;seeded=true;}
        }
        p->unset_bounds=!parent&&!seeded;
        if(parent){p->parent=parent;p->cur.x=parent->cur.x;p->cur.y=parent->cur.y;p->flags=parent->flags;p->mask=parent->mask;p->instance=parent->instance;}
        return p;
    }
    void destroy(Node *n){                                                         // 013248e0
        for(Node *s:n->subs)destroy(s);n->subs.clear();
        if(!n->parent)removed_.push_back(n->id);
        n->alive=false;n->instance=Ref();unlink(*n);++revision_;destroyed_.push_back(n);
        order_.erase(std::remove(order_.begin(),order_.end(),n),order_.end());
    }
    Node *sub(Node &n,uint32_t bit){for(Node *s:n.subs)if(s->bit==bit)return s;return nullptr;}
    Node *add_sub(Node &n,uint32_t bit){if(n.subs.size()>=16)return nullptr;Node *s=make(&n);s->bit=bit;s->cur.dirty=true;n.subs.push_back(s);return s;}
    void remove_sub(Node &n,uint32_t bit){
        for(size_t i=0;i<n.subs.size();++i)if(n.subs[i]->bit==bit){destroy(n.subs[i]);n.subs[i]=n.subs.back();n.subs.pop_back();return;}
    }
    void clear_subs(Node &n){for(Node *s:n.subs)destroy(s);n.subs.clear();}
    bool in_view(const Node &n)const{
        if(n.offscreen)return true;
        int32_t l=n.node_bounds[0]-view_x_,t=n.node_bounds[1]-view_y_,r=n.node_bounds[2]-view_x_,b=n.node_bounds[3]-view_y_;
        if(l<0&&r<0)return false;if(view_w_<=l&&view_w_<=r)return false;if(t<0&&b<0)return false;if(view_h_<=t&&view_h_<=b)return false;
        return true;
    }
    void sync_view(Node &n){n.view.x=n.cur.x;n.view.y=n.cur.y;n.view.left=n.cur.left;n.view.top=n.cur.top;n.view.width=n.cur.width;n.view.height=n.cur.height;n.view.shape=n.cur.shape;
        n.view.dx=n.cur.dx;n.view.dy=n.cur.dy;n.view.flags=n.flags;n.view.mask=n.mask;n.view.barrier=n.barrier;n.view.angle=n.cur.angle;n.view.scale_x=n.cur.sx;n.view.scale_y=n.cur.sy;}

public:
    // Keyframe collision parameters of a FramePointer at the given stack index.
    std::function<const Params*(HSQUIRRELVM,SQInteger)> frameset_params;
    uint64_t pair_tests=0;

    Space(){build_tree(0x400,0x400,6,0);}
    void initialize(HSQUIRRELVM v){owner_=v;}
    void close(){order_.clear();cells_.clear();snapshots_.clear();destroyed_.clear();nodes_.clear();}
    size_t size()const{size_t n=0;for(auto &e:nodes_)if(e.second->alive&&!e.second->parent)++n;return n;}
    size_t node_count()const{return nodes_.size();}   // incl. destroyed ones (memory report)
    unsigned commits()const{return commits_;}
    const Entity* get(uint32_t id){Node *n=find(id);if(!n||n->parent)return nullptr;sync_view(*n);return &n->view;}
    Node *node(uint32_t id){return find(id);}
    // avs_interactive: entities destroyed since the last frame are freed (the
    // native's pending list, 01321660). Other entities' contact lists keep reading
    // them as removed (null); candidate caches holding them are already stale,
    // because every destroy changes the revision.
    void frame(){
        removed_.clear();
        if(destroyed_.empty())return;
        std::set<const Node*> dead(destroyed_.begin(),destroyed_.end());
        for(auto &e:nodes_){Node &n=*e.second;if(dead.count(&n))continue;
            for(Node *&c:n.contacts)if(c&&dead.count(c))c=nullptr;
            for(Node *&c:n.filtered)if(c&&dead.count(c))c=nullptr;
            for(Node *c:n.cache)if(dead.count(c)){n.cache.clear();break;}
        }
        for(Node *d:destroyed_)nodes_.erase(d->id);
        destroyed_.clear();
    }
    // 01323350: nodes in cells move to the root, then the cell array is
    // replaced, so linked nodes keep level 0 but are reachable again only after
    // their bounds are recomputed.
    void world(int32_t w,int32_t h,int32_t depth,int32_t margin){
        if(w<0||h<0)return;
        for(auto &c:cells_)for(Node *n:c.second){n->listed=false;n->level=0;n->code=0;}
        cells_.clear();snapshots_.clear();++revision_;build_tree(w,h,depth,margin);
    }
    void viewport(int32_t x,int32_t y,int32_t w,int32_t h){view_x_=(x+(int32_t)((uint32_t)(x>>31)&63u))&~63;view_y_=(y+(int32_t)((uint32_t)(y>>31)&63u))&~63;view_w_=w;view_h_=h;}
    void enable_offscreen(uint32_t id,bool on){if(Node *n=find(id))n->offscreen=on;}

    uint32_t add(HSQUIRRELVM v,SQInteger index,uint32_t flags,int32_t /*space_id*/){
        // Native 01324650 accepts but never reads its third stack argument.
        if(serial_==0x7fffffffu)throw std::runtime_error("VSpace handle space exhausted");
        HSQOBJECT object;sq_getstackobj(v,index,&object);Node *n=make(nullptr);n->flags=flags;n->instance=Ref(owner_,object);return n->id;
    }
    void remove(uint32_t id){Node *n=find(id);if(n&&!n->parent)destroy(n);}
    void commit(HSQUIRRELVM v,uint32_t id){
        Node *found=find(id);if(!found||found->parent)return;Ref instance=found->instance;uint32_t f=found->flags;
        // Read everything before changing the entity, as the native wrapper does.
        int32_t x=0,y=0,l=0,t=0,w=0,h=0,shape=0,barrier=15;uint32_t mask=0;float sx=1,sy=1,angle=0;bool frameset=false;const Params *params=nullptr;
        if(f&1){x=integer(v,instance,"x");y=integer(v,instance,"y");}
        if(f&0x100){sx=number(v,instance,"scale_x");sy=number(v,instance,"scale_y");}
        if(f&2){l=integer(v,instance,"left");t=integer(v,instance,"top");w=integer(v,instance,"width");h=integer(v,instance,"height");}
        if(f&8)shape=integer(v,instance,"shape");
        if(f&0x80)mask=(uint32_t)integer(v,instance,"maskbits");
        if(f&0x200)barrier=integer(v,instance,"barrier");
        if(f&0x10)angle=number(v,instance,"angle");
        if(f&0x40){
            Stack stack(v);property(v,instance,"frameset");frameset=true;
            params=frameset_params?frameset_params(v,-1):nullptr;
        }
        // A property getter may unregister this entity while sq_get runs.
        Node *n=find(id);if(!n)return;
        if(f&1)set_position(*n,x,y);
        if(f&0x100)set_scale(*n,sx,sy);
        if(f&2)set_rect(*n,l,t,w,h);
        if(f&8)set_shape(*n,shape);
        if(f&0x80)n->mask=mask;
        if(f&0x200)n->barrier=(uint32_t)barrier;
        if(f&0x10)set_angle(*n,angle);
        if(frameset){
            // 013274e0: one sub-shape per keyframe collision record (bit 1<<k).
            if(!params)clear_subs(*n);
            else for(int k=0;k<16;++k){
                uint32_t bit=1u<<k;
                if(k<params->count&&params->collisions[k].shape!=0){
                    const probe_animation::Collision &c=params->collisions[k];
                    Node *s=sub(*n,bit);if(!s)s=add_sub(*n,bit);if(!s)continue;
                    set_shape(*s,c.shape);set_rect(*s,(int32_t)c.left,(int32_t)c.top,(int32_t)c.width,(int32_t)c.height);
                    set_angle(*s,c.angle);s->mask=mask;
                }else remove_sub(*n,bit);
            }
        }
        ++commits_;
    }
    void restore(HSQUIRRELVM v,uint32_t id){
        Node *n=find(id);if(!n||n->parent)return;Ref instance=n->instance;const Snap c=n->cur;uint32_t f=n->flags;
        if(f&1){set(v,instance,"x",c.x);set(v,instance,"y",c.y);}
        if(f&2){set(v,instance,"left",c.left);set(v,instance,"top",c.top);set(v,instance,"width",c.width);set(v,instance,"height",c.height);}
        if(f&8)set(v,instance,"shape",c.shape);
        if(f&0x10)set(v,instance,"angle",c.angle);
        // Native restore intentionally excludes mask, barrier and scale.
    }

    // ---- 01324a80: collect contacts of `n` with entities whose maskbits meet `mask`
    void lookup(Node &n,uint32_t mask,uint32_t submask){
        if(!n.parent){n.older=n.prev;n.prev=n.cur;if(!n.initialized)n.older=n.cur;n.initialized=true;++n.lookups;}
        else{n.cur.dx=n.parent->cur.dx;n.cur.dy=n.parent->cur.dy;}
        n.contacts.clear();
        if(mask==0)return;
        // Candidates are collected again only after the quadtree changed (or
        // when none were found). The check comes before this entity's own
        // bounds update, so a node that leaves the tree right here still uses
        // its last list, without the view check.
        bool cached=n.cache_version==revision_&&!n.cache.empty();
        if(!cached){n.cache.clear();n.cache_version=revision_;}
        if(n.cur.shape!=0){
            bounds(n,n.cur);
            if(n.unset_bounds&&!n.cur.dirty){n.older.b=n.cur.b;n.prev.b=n.cur.b;n.unset_bounds=false;}
            if(!n.parent&&n.lookups==1)n.first_b=n.cur.b;
            std::vector<Node*> candidates;
            if(cached)candidates=n.cache;
            else if(in_view(n)){collect(n,candidates);n.cache=candidates;}
            if(debugging()){
                fprintf(stderr,"VSDEBUG lookup frame=%u id=%#x parent=%#x level=%d code=%llu mask=%#x cached=%d rev=%llu cands=%zu:",current_frame?current_frame():0,n.id,n.parent?n.parent->id:0,n.level,(unsigned long long)n.code,mask,(int)cached,(unsigned long long)revision_,candidates.size());
                for(Node *e:candidates)fprintf(stderr," %#x@%d/%llu",e->id,e->level,(unsigned long long)e->code);fprintf(stderr,"\n");}
            for(Node *e:candidates){
                if(!(e->mask&mask)||e==&n)continue;
                bool pass=e->barrier==15;
                if(!pass){
                    bounds(*e,e->cur);
                    int32_t dx,dy;
                    if(!n.parent){dx=n.prev.x-n.older.x;dy=n.prev.y-n.older.y;}
                    else{dx=n.parent->prev.x-n.parent->older.x;dy=n.parent->prev.y-n.parent->older.y;
                        n.older.b={{n.cur.b[0]-dx,n.cur.b[1]-dx,n.cur.b[2]-dy,n.cur.b[3]-dy}};}
                    auto check=[&](const std::array<int32_t,4> &o){
                        uint32_t v=e->barrier&0xc,h=e->barrier&3;bool vertical=true;
                        if(v==4)vertical=dy>=0&&o[3]<e->cur.b[2];
                        else if(v==8)vertical=dy<1&&e->cur.b[3]<o[2];
                        if(!vertical)return false;
                        if(h==1)return dx>=0&&o[1]<e->cur.b[0];
                        if(h==2)return dx<1&&e->cur.b[1]<o[0];
                        return true;
                    };
                    pass=check(n.older.b);
                    if(!n.parent&&n.lookups<=2){
                        ++fresh_checks;
                        if(check(std::array<int32_t,4>{})!=pass)++fresh_zero_differs;
                        if(check(n.first_b)!=pass)++fresh_real_differs;
                    }
                }
                if(pass){++pair_tests;if(test(n,n.cur,*e,e->cur)&&e->parent!=&n)n.contacts.push_back(e);}
            }
        }
        std::vector<Node*> subs=n.subs;
        for(Node *s:subs){
            if(!s->alive||!(s->bit&submask))continue;
            lookup(*s,mask,0xffffffffu);
            for(Node *c:s->contacts)if(std::find(n.contacts.begin(),n.contacts.end(),c)==n.contacts.end())n.contacts.push_back(c);
        }
        if(debugging()){
            fprintf(stderr,"VSDEBUG contacts id=%#x mask=%#x:",n.id,mask);
            for(Node *c:n.contacts)fprintf(stderr," %#x@%d/%llu(m%#x b%u p%#x)",c->id,c->level,(unsigned long long)c->code,c->mask,c->barrier,c->parent?c->parent->id:0);fprintf(stderr,"\n");}
    }
    bool lookup_collisions(uint32_t id,uint32_t mask,uint32_t submask){Node *n=find(id);if(!n)return false;lookup(*n,mask,submask);return !n->contacts.empty();}
    // 01324f00: contacts removed this frame read as empty; filter keeps root
    // entities and sub-shapes whose bit meets it.
    std::vector<Node*> contact_list(uint32_t id,uint32_t filter){
        Node *n=find(id);std::vector<Node*> out;if(!n)return out;
        for(Node *&c:n->contacts)if(c&&(!c->alive||std::find(removed_.begin(),removed_.end(),c->parent?c->parent->id:c->id)!=removed_.end()))c=nullptr;
        if(filter==0){return n->contacts;}
        for(Node *c:n->contacts)if(c&&std::find(out.begin(),out.end(),c)==out.end()&&(!c->parent||(c->bit&filter)))out.push_back(c);
        n->filtered=out;return out;
    }
    // 01325420: probe each requested direction by `distance` (bits 1 -x, 2 +x, 4 -y, 8 +y).
    uint32_t direction_test(uint32_t id,uint32_t dirs,int32_t distance,uint32_t mask,uint32_t submask){
        Node *n=find(id);if(!n||n->parent)return 0;
        Snap older=n->older,prev=n->prev;int32_t x=n->cur.x,y=n->cur.y;uint32_t result=0;std::vector<Node*> all;
        const int32_t steps[4][2]={{-distance,0},{distance,0},{0,-distance},{0,distance}};
        for(int i=0;i<4;++i){
            if(!(dirs&(1u<<i)))continue;
            set_position(*n,x+steps[i][0],y+steps[i][1]);lookup(*n,mask,submask);
            if(!n->contacts.empty()){result|=1u<<i;all.insert(all.end(),n->contacts.begin(),n->contacts.end());}
        }
        set_position(*n,x,y);n->older=older;n->prev=prev;n->contacts=all;
        return result;
    }
    // 013250a0: the furthest position between the older and previous snapshots
    // that touches none of the contacts (their barrier read as 15).
    bool feedback(uint32_t id,uint32_t submask,int32_t &ox,int32_t &oy){
        Node *n=find(id);if(!n||n->parent||!n->initialized)return false;
        if(n->older.x==n->prev.x&&n->older.y==n->prev.y){ox=n->older.x;oy=n->older.y;return true;}
        std::vector<Node*> contacts=n->contacts;
        auto hits=[&](Node &e,Snap &snap){
            if(test(*n,snap,e,e.cur))return true;
            for(Node *s:n->subs)if((s->bit&submask)&&test(*s,s->cur,e,e.cur))return true;
            return false;
        };
        for(Node *c:contacts){
            bool live=c&&c->alive;
            if(live&&test(*n,n->older,*c,c->cur)){ox=n->older.x;oy=n->older.y;return true;}
            set_position(*n,n->older.x,n->older.y);
            if(live)for(Node *s:n->subs)if((s->bit&submask)&&test(*s,s->cur,*c,c->cur)){ox=n->older.x;oy=n->older.y;return true;}
        }
        int32_t lo_x=n->older.x,lo_y=n->older.y,hi_x=n->prev.x,hi_y=n->prev.y,last_x=lo_x,last_y=lo_y;
        int32_t sum_x=hi_x+lo_x,sum_y=hi_y+lo_y,good_x=lo_x,good_y=lo_y;
        for(;;){
            int32_t mx=sum_x/2,my=sum_y/2;
            if(mx==last_x&&my==last_y){
                ox=good_x;oy=good_y;set_position(*n,good_x,good_y);
                n->prev.x=n->older.x=good_x;n->prev.y=n->older.y=good_y;n->cur.dirty=n->older.dirty=n->prev.dirty=true;
                return true;
            }
            set_position(*n,mx,my);bool hit=false;
            for(Node *c:contacts){
                if(!c||!c->alive)continue;
                uint32_t saved=c->barrier;c->barrier=15;hit=hits(*c,n->cur);c->barrier=saved;
                if(hit)break;
            }
            if(hit){sum_x=mx+lo_x;sum_y=my+lo_y;hi_x=mx;hi_y=my;}
            else{sum_x=mx+hi_x;sum_y=my+hi_y;lo_x=good_x=mx;lo_y=good_y=my;}
            last_x=mx;last_y=my;
        }
    }
    bool script_object(uint32_t id,HSQOBJECT &out){Node *n=find(id);if(!n||n->instance.empty())return false;out=n->instance.object;return true;}
    void move(uint32_t id,int32_t x,int32_t y){if(Node *n=find(id))set_position(*n,x,y);}

    // 01325a30: translate the whole position history without changing velocity.
    void shift_position(uint32_t id, uint32_t dx, uint32_t dy) {
        Node *n = find(id);
        if (!n) return;
        for (Snap *s : {&n->cur, &n->prev, &n->older}) {
            s->x = static_cast<int32_t>(s->x + dx);
            s->y = static_cast<int32_t>(s->y + dy);
            s->b[0] = static_cast<int32_t>(s->b[0] + dx);
            s->b[1] = static_cast<int32_t>(s->b[1] + dx);
            s->b[2] = static_cast<int32_t>(s->b[2] + dy);
            s->b[3] = static_cast<int32_t>(s->b[3] + dy);
            s->dirty = true;
        }
        bounds(*n, n->cur);
    }
};
}
#endif
