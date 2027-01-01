struct OGG {
    unsigned calls=0;
    constexpr void bufferCompleted(){++calls;}
    class CallBack {
        OGG *owner;
      public:
        constexpr explicit CallBack(OGG *resource):owner(resource){}
        virtual constexpr void __stdcall bufferEnd(void *);
    };
};
constexpr void __stdcall OGG::CallBack::bufferEnd(void *) {
    owner->bufferCompleted();
}
using Receiver=void(OGG::*)();
static_assert(__is_same(decltype(&OGG::bufferCompleted),Receiver));
struct Trace{unsigned first,second;int token;};
constexpr Trace exercise(bool useNull,bool whichOwner,bool both=false){
    OGG a,b; OGG::CallBack first(&a), second(&b);
    int token=41;
    void *context=useNull?nullptr:static_cast<void *>(&token);
    if(whichOwner)second.bufferEnd(context);else first.bufferEnd(context);
    if(both)second.bufferEnd(context);
    return {a.calls,b.calls,token};
}
static_assert(exercise(true,false).first==1&&exercise(true,false).second==0);
static_assert(exercise(false,false).first==1&&exercise(false,false).second==0&&exercise(false,false).token==41);
static_assert(exercise(true,true).first==0&&exercise(true,true).second==1);
static_assert(exercise(false,true).first==0&&exercise(false,true).second==1&&exercise(false,true).token==41);
static_assert(exercise(false,false,true).first==1&&exercise(false,false,true).second==1);
