"""Ordinary source-bound Graphics resource-pair setter mock. No actual graphics or MessageBeep."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile

source = Path(sys.argv[1]).read_text()
start = source.index("extern const Id setPixelResourcePairInterfaceId")
end = source.index("struct SmallResourceState", start)
method = source[start:end]
for signature in (
    "s7(unsigned, unsigned, IUnknown *const *)",
    "s18(unsigned, unsigned, IUnknown *const *, const unsigned *, const unsigned *)",
    "s19(IUnknown *, unsigned, unsigned)",
):
    assert signature in source
library_id = re.search(r"extern const Id resourcePairInterfaceId = [^;]+;", source)[0]
prefix = r"""
#include <cassert>
#include <functional>
#include <string>
#include <vector>
#include <cstring>
#define __declspec(x)
#define __stdcall
struct Id { unsigned words[4]; };
std::vector<std::string> trace;
using Callback = std::function<void()>;
Callback beepHook;
struct IUnknown {
    virtual int query(const Id &, void **) = 0;
    virtual unsigned retain() = 0;
    virtual unsigned release() = 0;
    virtual ~IUnknown() = default;
};
struct ResourcePairState {
    IUnknown *buffers[4]{};
    int vertexStride = 0;
};
extern const Id resourcePairInterfaceId;
struct ResourcePair : IUnknown {
    std::string name;
    ResourcePairState *state;
    unsigned refs = 1;
    ResourcePair(const char *n, ResourcePairState *p): name(n), state(p) {}
    int query(const Id &id, void **out) override {
        trace.push_back(name+".query");
        assert(std::memcmp(&id, &resourcePairInterfaceId, sizeof(Id)) == 0);
        *out = this; retain(); return 0;
    }
    unsigned retain() override { trace.push_back(name+".retain"); return ++refs; }
    unsigned release() override { trace.push_back(name+".release"); return --refs; }
};
struct Other : IUnknown {
    std::string name;
    unsigned refs=1;
    Other(const char *n): name(n) {}
    int query(const Id &, void **) override { trace.push_back(name+".query"); return -1; }
    unsigned retain() override { trace.push_back(name+".retain"); return ++refs; }
    unsigned release() override { trace.push_back(name+".release"); return --refs; }
};
struct GraphicsState { IUnknown *pixel=nullptr; };
struct Graphics { GraphicsState *state; IUnknown *pixel=nullptr; int setPixel(IUnknown *); };
struct Context {
    IUnknown *vertex=nullptr,*index=nullptr,*constant=nullptr;
    unsigned stride=0,offset=0,format=0;
    Callback afterVertex;
    void s18(unsigned slot,unsigned n,IUnknown *const *b,const unsigned *s,const unsigned *o) {
        assert(slot==0 && n==1); trace.push_back("s18");
        vertex=b[0]; stride=*s; offset=*o;
        if(afterVertex) afterVertex();
    }
    void s19(IUnknown *b,unsigned f,unsigned o) {
        assert(o==0); trace.push_back("s19"); index=b; format=f;
    }
    void s7(unsigned slot,unsigned n,IUnknown *const *b) {
        assert(slot==0 && n==1); trace.push_back("s7"); constant=b[0];
    }
};
Context device;
Context *context=&device;
extern "C" int MessageBeep(unsigned value) {
    assert(value==0); trace.push_back("beep.mock");
    if(beepHook) beepHook();
    return 1;
}
"""
suffix = r"""
void expected(std::initializer_list<std::string> e) {
    assert(trace==std::vector<std::string>(e));
    trace.clear();
}
int main() {
    assert(std::memcmp(&setPixelResourcePairInterfaceId,&resourcePairInterfaceId,sizeof(Id))==0);
    assert(&setPixelResourcePairInterfaceId!=&resourcePairInterfaceId);
    Other v("v"),i("i"),c("c"),v2("v2"),i2("i2"),c2("c2"),c3("c3"),unsupported("other");
    ResourcePairState aState{{&v,&i,&c,nullptr},24}, bState{{&v2,&i2,&c2,nullptr},32};
    GraphicsState defaults;
    Graphics g{&defaults};
    ResourcePair a("a",&aState),b("b",&bState),empty("empty",nullptr);
    // New selection: held reference survives the separate query lease.
    assert(g.setPixel(&a)==0 && g.pixel==&a && a.refs==2);
    expected({"a.retain","a.query","a.retain","s18","s19","s7","a.release"});
    assert(device.vertex==&v && device.index==&i && device.constant==&c &&
           device.stride==24 && device.offset==0 && device.format==0x39);
    // Same selection still performs query/bind, without replacing held reference.
    assert(g.setPixel(&a)==0 && a.refs==2);
    expected({"a.query","a.retain","s18","s19","s7","a.release"});
    // Switching releases old held ref then acquires the new one.
    assert(g.setPixel(&b)==0 && a.refs==1 && b.refs==2);
    expected({"a.release","b.retain","b.query","b.retain","s18","s19","s7","b.release"});
    assert(device.vertex==&v2 && device.index==&i2 && device.constant==&c2 && device.stride==32);
    // Ordinary unsupported interface remains selected but no GPU calls occur.
    assert(g.setPixel(&unsupported)==0 && g.pixel==&unsupported && b.refs==1 && unsupported.refs==2);
    expected({"b.release","other.retain","other.query"});
    // Present pair with no stored state skips binds, balances the query lease.
    assert(g.setPixel(&empty)==0 && empty.refs==2 && unsupported.refs==1);
    expected({"other.release","empty.retain","empty.query","empty.retain","empty.release"});
    // No current/default object: release selection and stop; repeating is a no-op.
    assert(g.setPixel(nullptr)==0 && !g.pixel && empty.refs==1);
    expected({"empty.release"});
    assert(g.setPixel(nullptr)==0 && !g.pixel); expected({});
    // A valid pair whose index buffer is not allocated uses the mock beep.
    ResourcePairState pending{{&v,nullptr,&c,nullptr},12};
    ResourcePair missing("missing",&pending);
    assert(g.setPixel(&missing)==0 && missing.refs==2);
    expected({"missing.retain","missing.query","missing.retain","s18","s19","beep.mock","s7","missing.release"});
    assert(device.index==nullptr && device.constant==&c);
    // Instrument two state changes to distinguish the specified independent reads.
    ResourcePairState first{{&v,&i,&c,nullptr},44},second{{&v2,nullptr,&c2,nullptr},50},
                      third{{nullptr,&i2,&c3,nullptr},60};
    ResourcePair changing("changing",&first);
    device.afterVertex=[&]{ changing.state=&second; };
    beepHook=[&]{ changing.state=&third; };
    assert(g.setPixel(&changing)==0 && missing.refs==1 && changing.refs==2);
    expected({"missing.release","changing.retain","changing.query","changing.retain","s18","s19","beep.mock","s7","changing.release"});
    assert(device.vertex==&v && device.stride==44 && device.index==nullptr && device.constant==&c3);
    device.afterVertex={}; beepHook={};
    assert(g.setPixel(nullptr)==0 && changing.refs==1); expected({"changing.release"});
}
"""
with tempfile.TemporaryDirectory() as tmp:
    p=Path(tmp)
    unit=p/"mock.cpp"
    unit.write_text(prefix+library_id+"\n"+method+suffix)
    subprocess.run(["g++","-std=c++17","-O2","-Wall","-Wextra",str(unit),"-o",str(p/"mock")],check=True)
    subprocess.run([str(p/"mock")],check=True)
print("9 ordinary setter sequence cases plus final clearing passed")
