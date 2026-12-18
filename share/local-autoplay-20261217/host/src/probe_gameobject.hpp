// Script-backed AVS object tree. No physics, animation, or collision is implied.
#ifndef TH175_PROBE_GAMEOBJECT_HPP
#define TH175_PROBE_GAMEOBJECT_HPP
#include <squirrel.h>
#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <cstdint>
#include <stdexcept>

class ProbeGameObjects {
    struct Ref {
        HSQUIRRELVM vm=nullptr;HSQOBJECT object;
        Ref(){sq_resetobject(&object);}
        Ref(HSQUIRRELVM v,HSQOBJECT o):vm(v),object(o){sq_addref(vm,&object);}
        Ref(const Ref &r):vm(r.vm),object(r.object){if(vm)sq_addref(vm,&object);}
        Ref(Ref &&r):vm(r.vm),object(r.object){r.vm=nullptr;sq_resetobject(&r.object);}
        Ref &operator=(Ref r){std::swap(vm,r.vm);std::swap(object,r.object);return *this;}
        ~Ref(){if(vm)sq_release(vm,&object);}
        bool empty()const{return sq_isnull(object);}
    };
    struct Stack {HSQUIRRELVM vm;SQInteger top;Stack(HSQUIRRELVM v):vm(v),top(sq_gettop(v)){}~Stack(){sq_settop(vm,top);}};
    struct Node {
        uint32_t id=0,parent=0,prev=0,next=0,child=0,last=0,group=0xffffffffu;
        bool linked=false,removing=false,killed=false;
        Ref instance;std::array<Ref,7> callback;std::array<Ref,3> overload;
    };
    struct Factory {Ref closure,environment;};
    HSQUIRRELVM owner_=nullptr;
    std::map<std::string,Factory> factories_;
    std::map<uint32_t,std::shared_ptr<Node>> nodes_;
public:
    size_t node_count()const{return nodes_.size();}   // memory report
private:
    uint32_t first_=0,last_=0,serial_=0,active_group_=0xefffffffu;
    int32_t limit_frames_=-1,stop_frames_=0;
    bool clearing_=false;
    static SQInteger noop(HSQUIRRELVM){return 0;}
    Ref ref(HSQUIRRELVM v,SQInteger index){HSQOBJECT o;sq_getstackobj(v,index,&o);return Ref(owner_,o);}
    static std::string error(HSQUIRRELVM v){sq_getlasterror(v);const SQChar *s=nullptr;std::string result="gameobject callback failed";if(sq_gettype(v,-1)==OT_STRING&&SQ_SUCCEEDED(sq_getstring(v,-1,&s)))result=s;sq_pop(v,1);return result;}
    std::shared_ptr<Node> get(uint32_t id)const{auto found=nodes_.find(id);return found==nodes_.end()?std::shared_ptr<Node>():found->second;}
    Ref member(HSQUIRRELVM v,const Ref &object,const char *key,bool insert=false){
        Stack stack(v);sq_pushobject(v,object.object);sq_pushstring(v,key,-1);
        if(SQ_SUCCEEDED(sq_get(v,-2)))return ref(v,-1);
        if(insert){sq_pushstring(v,key,-1);sq_newclosure(v,noop,0);sq_newslot(v,-3,SQFalse);}
        return Ref();
    }
    // gameobject.avs calls construct/destruct/interactive/determination/plot/message/kill
    // and ignores the result: the VM's error handler has already printed a raised error,
    // the object stays in the tree and the walk goes on (yorigami-easy frame 43,877:
    // p_jyoon_a3fire.interactive fails in check.nut, _gameobject_interactive returns 0
    // and the object runs again the next frame). Factory failures still throw (no object).
    void call(HSQUIRRELVM v,const Ref &function,const Ref &instance){
        if(function.empty())return;Stack stack(v);sq_pushobject(v,function.object);sq_pushobject(v,instance.object);
        sq_call(v,1,SQFalse,SQTrue);
    }
    void unlink(uint32_t id){
        auto n=get(id);if(!n||!n->linked)return;
        if(n->prev){auto p=get(n->prev);if(p)p->next=n->next;}else if(n->parent){auto p=get(n->parent);if(p)p->child=n->next;}else first_=n->next;
        if(n->next){auto p=get(n->next);if(p)p->prev=n->prev;}else if(n->parent){auto p=get(n->parent);if(p)p->last=n->prev;}else last_=n->prev;
        n->parent=n->prev=n->next=0;n->linked=false;
    }
    void append_root(const std::shared_ptr<Node> &n){n->prev=last_;if(auto p=get(last_))p->next=n->id;else first_=n->id;last_=n->id;n->linked=true;}
    void invoke(HSQUIRRELVM v,const std::shared_ptr<Node> &n,int slot){
        if(!n||n->killed)return;Ref function=slot>=2&&slot<=4&&!n->overload[slot-2].empty()?n->overload[slot-2]:n->callback[slot];Ref object=n->instance;call(v,function,object);
    }
public:
    void initialize(HSQUIRRELVM v){owner_=v;}
    void close(){nodes_.clear();factories_.clear();first_=last_=0;}
    size_t size()const{return nodes_.size();}
    void register_factory(HSQUIRRELVM v,const std::string &name,SQInteger closure,SQInteger env){Factory f;f.closure=ref(v,closure);f.environment=ref(v,env);factories_[name]=std::move(f);}
    static uint32_t handle(HSQUIRRELVM v,SQInteger index){
        if(sq_gettype(v,index)==OT_NULL)return 0;SQUserPointer p=nullptr;
        if(SQ_FAILED(sq_getuserpointer(v,index,&p)))throw std::runtime_error("gameobject handle must be a userpointer or null");
        return (uint32_t)(uintptr_t)p;
    }
    SQInteger push(HSQUIRRELVM v,uint32_t id){auto n=get(id);if(!n){sq_pushnull(v);return 1;}sq_pushobject(v,n->instance.object);return 1;}
    SQInteger spawn(HSQUIRRELVM v,const std::string &name,SQInteger env){
        auto found=factories_.find(name);if(found==factories_.end()){sq_pushnull(v);return 1;}
        Factory factory=found->second;Ref environment=ref(v,env),instance;
        {Stack stack(v);sq_pushobject(v,factory.closure.object);sq_pushobject(v,factory.environment.object);sq_pushstring(v,name.c_str(),-1);sq_pushobject(v,environment.object);
            if(SQ_FAILED(sq_call(v,3,SQTrue,SQTrue)))throw std::runtime_error(error(v));
            if(sq_gettype(v,-1)==OT_NULL){sq_pushnull(v);return 0;}
            if(sq_gettype(v,-1)!=OT_TABLE)throw std::runtime_error("gameobject factory must return a table or null");instance=ref(v,-1);}
        if(serial_==0x7fffffffu)throw std::runtime_error("gameobject handle space exhausted");  // high half reserved for CGS
        auto n=std::make_shared<Node>();n->id=++serial_;n->instance=instance;
        const char *keys[]={"construct","destruct","interactive","determination","plot","message","kill"};
        for(int i=0;i<7;++i)n->callback[i]=member(v,instance,keys[i],true);
        nodes_[n->id]=n;append_root(n);
        {Stack stack(v);sq_pushobject(v,instance.object);sq_pushstring(v,"native_handle",-1);sq_pushuserpointer(v,(void*)(uintptr_t)n->id);sq_newslot(v,-3,SQFalse);}
        try{invoke(v,n,0);}catch(...){
            // A partially constructed object can also fail during destruction.
            // Release it, while keeping the first failure as the caller error.
            try{remove(v,n->id);}catch(...){}throw;
        }
        printf("GAMEOBJECT spawn class=%s handle=%u active=%u\n",name.c_str(),n->id,(unsigned)nodes_.size());sq_pushobject(v,instance.object);return 1;
    }
    void remove(HSQUIRRELVM v,uint32_t id){
        auto n=get(id);if(!n||n->removing)return;n->removing=true;
        try{Ref object=n->instance;Ref function=member(v,object,"destruct");call(v,function,object);}catch(...){unlink(id);nodes_.erase(id);throw;}
        unlink(id);nodes_.erase(id);
    }
    void detach(uint32_t id){unlink(id);}
    void add_child(uint32_t parent,uint32_t id){
        auto n=get(id);auto p=get(parent);if(!n)return;if(parent&&!p)throw std::runtime_error("invalid gameobject parent");
        for(auto ancestor=p;ancestor;ancestor=get(ancestor->parent))if(ancestor->id==id)throw std::runtime_error("gameobject parent cycle");
        unlink(id);if(!p){append_root(n);return;}n->parent=parent;n->prev=p->last;if(auto last=get(p->last))last->next=id;else p->child=id;p->last=id;n->linked=true;
    }
    uint32_t root()const{return first_;}
    uint32_t relation(uint32_t id,int kind)const{
        auto n=get(id);if(!n)return 0;
        switch(kind){case 0:return n->child;case 1:return n->parent;case 2:return n->next;case 3:return n->prev;default:break;}
        if(n->child)return n->child;if(n->next)return n->next;
        while(n->parent){n=get(n->parent);if(!n)return 0;if(n->next)return n->next;}return 0;
    }
    void set_group(uint32_t id,uint32_t mask){auto n=get(id);if(n&&!n->killed)n->group=mask;}
    // _gameobject_capture_interface (0f3c4fb0 -> 0f3c2e80, also run at spawn): the
    // callbacks are read again from the instance. A missing one gets a no-op
    // closure slotted into the instance and keeps the callback cached before.
    void capture(HSQUIRRELVM v,uint32_t id){
        auto n=get(id);if(!n)return;
        const char *keys[]={"construct","destruct","interactive","determination","plot","message","kill"};
        for(int i=0;i<7;++i){Ref function=member(v,n->instance,keys[i],true);if(!function.empty())n->callback[i]=function;}
    }
    void overload(HSQUIRRELVM v,uint32_t id,uint32_t mask,const char *key){auto n=get(id);if(!n)return;const int bits[]={1,4,2};for(int i=0;i<3;++i)if(mask&bits[i])n->overload[i]=key?member(v,n->instance,key):Ref();}
    void limit(int32_t frames,uint32_t group){limit_frames_=frames;active_group_=group;}
    void stop(int32_t frames){stop_frames_=frames;}
    uint32_t active_group()const{return stop_frames_>0?0:active_group_;}
    void interactive(HSQUIRRELVM v){
        if(limit_frames_>0&&--limit_frames_<1){limit_frames_=-1;active_group_=0xefffffffu;}
        if(stop_frames_>0){--stop_frames_;return;}
        for(uint32_t id=first_;id;){auto n=get(id);uint32_t next=relation(id,4);if(n&&(n->group&active_group_))invoke(v,n,2);id=next;}
        for(uint32_t id=first_;id;){auto n=get(id);uint32_t next=relation(id,4);invoke(v,n,3);id=next;}
    }
    void plot(HSQUIRRELVM v){for(uint32_t id=first_;id;){auto n=get(id);uint32_t next=relation(id,4);invoke(v,n,4);id=next;}}
    void clear(HSQUIRRELVM v){
        if(clearing_)throw std::runtime_error("recursive gameobject clear");
        std::vector<uint32_t> order;for(uint32_t id=first_;id;id=relation(id,4))order.push_back(id);
        clearing_=true;try{for(uint32_t id:order){auto n=get(id);if(!n||n->killed)continue;n->killed=true;Ref function=n->callback[6],object=n->instance;call(v,function,object);}}catch(...){clearing_=false;throw;}
        clearing_=false;first_=last_=0;for(auto &entry:nodes_){entry.second->linked=false;entry.second->parent=entry.second->prev=entry.second->next=0;}
    }
};
#endif
