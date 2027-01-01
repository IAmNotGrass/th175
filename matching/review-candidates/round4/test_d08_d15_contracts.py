"""Source-bound D08/D15 contracts. Compile only synthetic controller/VM objects."""
from argparse import ArgumentParser
from pathlib import Path
import subprocess
import tempfile


def section(path, start, end):
    source = path.read_text(encoding="utf-8")
    i = source.index(start)
    return source[i:source.index(end, i)]


def seed_callback(path):
    return section(path, 'extern "C" int __cdecl seedCallback',
                   'extern "C" int __cdecl nextCallback').replace('extern "C" int __cdecl ', "int ")


INPUT_PRELUDE = r'''
#include <cassert>
#include <cstring>
#include <vector>
struct State {
    unsigned short buttons=0;
    int lx=0,ly=0,oldLx=0,oldLy=0,rx=0,oldRx=0,ry=0,oldRy=0,tx=0,oldTx=0,ty=0,oldTy=0;
    int markers[4]={-1,-1,-1,-1};
};
struct IDevice {
    virtual bool pressed(unsigned char)=0;
    virtual unsigned short keyState(unsigned char)=0;
};
struct XInput:IDevice {
    int index=0; bool enabled=true; State state;
    bool pressed(unsigned char) override;
    unsigned short keyState(unsigned char) override;
};
struct DirectInput:IDevice {
    bool device=true,enabled=true; State state; unsigned parameters[4]={500,500,500,500};
    bool pressed(unsigned char) override;
    unsigned short keyState(unsigned char) override;
};
inline void _ReadWriteBarrier() {}
IDevice *devices[256]={};
int deviceCount=1;
struct InputMapper {
    unsigned char counts[256]={};
    unsigned short keys[256][16]={};
    unsigned short lastKey=0;
    short read(unsigned char);
    unsigned short pressed(unsigned char);
};
'''
INPUT_MAIN = r'''
template<class Device> int checkDigital(Device &device,const int *gate) {
    InputMapper mapper;
    mapper.counts[42]=1; devices[0]=&device;
    int witnessed=0;
    for(int k=16;k<32;++k) {
        mapper.keys[42][0]=k;
        for(int bit=0;bit<16;++bit) {
            device.state.buttons=static_cast<unsigned short>(1u<<bit);
            bool pressed=gate[k-16]==bit;
            unsigned short raw=(bit==31-k);
            assert(device.pressed(k)==pressed);
            assert(device.keyState(k)==raw);
            assert(mapper.read(42)==pressed);
            assert(mapper.pressed(42)==(pressed && raw));
            if(pressed) {
                assert(raw==0);
                ++witnessed;
            }
        }
        if(gate[k-16]>=0) {
            device.state.buttons=static_cast<unsigned short>((1u<<gate[k-16])|(1u<<(31-k)));
            assert(mapper.read(42)==1 && mapper.pressed(42)==1);
        }
    }
    return witnessed;
}
int checkInput() {
    const int x[]={12,13,14,15,8,9,6,7,5,4,-1,-1,-1,-1,-1,-1};
    const int d[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};
    XInput xi; DirectInput di;
    assert(checkDigital(xi,x)==10);
    assert(checkDigital(di,d)==16);
    xi.enabled=false; xi.state.buttons=0xffff;
    di.enabled=false; di.state.buttons=0xffff;
    for(int k=16;k<32;++k)
        assert(!xi.pressed(k) && !xi.keyState(k) && !di.pressed(k) && !di.keyState(k));
    return 0;
}
'''

VM_PRELUDE = r'''
struct Value {
    unsigned type,bits;
    template<class T> T payloadAs() const { T payload; std::memcpy(&payload,&bits,sizeof(T)); return payload; }
};
struct ProviderVm {
    Value input; int base=1;
    Value *absolute(int) { return &input; }
    Value *relative(int) { return &input; }
};
using Vm=ProviderVm;
'''

MOCK = r'''
struct Generator {
    int calls=0; unsigned received=0;
    int seed(unsigned value) { ++calls; received=value; return 19; }
};
struct Script {
    Generator *object=nullptr;
    std::vector<int> writes;
    int getInstance(ProviderVm*,int,Generator** out,void*) { *out=object; return 0; }
    int integer(ProviderVm *vm,int index,unsigned *out) {
        return sq_fn_098f0(vm,index,reinterpret_cast<int*>(out));
    }
    void pushInteger(ProviderVm*,int value) { writes.push_back(value); }
    int error(ProviderVm*,const char*) { return -7; }
};
struct SeedResult {
    int status,calls;
    unsigned received;
    std::vector<int> writes;
    bool operator==(const SeedResult &rhs) const {
        return status==rhs.status && calls==rhs.calls && received==rhs.received && writes==rhs.writes;
    }
};
SeedResult evaluate(Script *&script,int(*callback)(ProviderVm*),Value value,bool hasInstance=true) {
    ProviderVm vm{value}; Generator generator; Script host;
    if(hasInstance)host.object=&generator;
    script=&host;
    const int status=callback(&vm);
    SeedResult result{status,generator.calls,generator.received,host.writes};
    script=nullptr;
    return result;
}
unsigned asBits(float value) { unsigned bits; std::memcpy(&bits,&value,sizeof(bits)); return bits; }
'''

SEED_MAIN = r'''
int main() {
    checkInput();
    const Value numeric[]={{0x05000002,0},{0x05000002,1},{0x05000002,unsigned(-123)},
         {0x05000004,asBits(2.75f)},{0x05000004,asBits(-7.25f)}};
    for (Value v:numeric) {
        auto a=evaluate(OldStandalone::script,OldStandalone::seedCallback,v);
        auto b=evaluate(NewStandalone::script,NewStandalone::seedCallback,v);
        auto c=evaluate(OldLinked::script,OldLinked::seedCallback,v);
        auto d=evaluate(NewLinked::script,NewLinked::seedCallback,v);
        assert(a==b && c==d && a==c);
        assert(a.status==1 && a.calls==1 && a.writes==std::vector<int>{19});
    }
    for(unsigned tag:{0x01000001u,0x01000008u,0x08000010u}) {
        ProviderVm vm{{tag,0x12345678}};
        int sentinel=0x2468;
        assert(sq_fn_098f0(&vm,2,&sentinel)==-1 && sentinel==0x2468);
        assert(sq_fn_098f0(&vm,-1,&sentinel)==-1 && sentinel==0x2468);
        // Never run the old callback on a known non-writing failure: it would read
        // an uninitialized automatic value. Only query the actual provider and
        // run the optional candidate.
        auto a=evaluate(NewStandalone::script,NewStandalone::seedCallback,vm.input);
        auto b=evaluate(NewLinked::script,NewLinked::seedCallback,vm.input);
        assert(a==b && a.status==-1 && a.calls==0 && a.writes.empty());
    }
    auto invalid=evaluate(NewStandalone::script,NewStandalone::seedCallback,numeric[0],false);
    assert(invalid.status==-7 && !invalid.calls && invalid.writes.empty());
    auto invalid_linked=evaluate(NewLinked::script,NewLinked::seedCallback,numeric[0],false);
    assert(invalid==invalid_linked);
}
'''

NAMESPACE_DECL = '''
using Vm = ProviderVm*;
using ::Generator;
Script *script=nullptr;
'''

def main():
    parser=ArgumentParser()
    parser.add_argument("baseline",type=Path)
    parser.add_argument("candidate",type=Path)
    parser.add_argument("--compiler",default="c++")
    args=parser.parse_args()
    input_source=args.baseline/"matching/input/model.cpp"
    host_source=args.baseline/"matching/lang_squirrel3.1/model.cpp"
    parts=[INPUT_PRELUDE,
           section(input_source,"unsigned short DirectInput::keyState","// Snapshot these axes"),
           section(input_source,"bool DirectInput::pressed","extern void *keyboardWindow;"),
           section(input_source,"bool XInput::pressed","bool XInput::enable"),
           section(input_source,"short InputMapper::read","short InputMapper::last"),
           INPUT_MAIN,VM_PRELUDE]
    provider=section(host_source,'extern "C" int __cdecl sq_fn_098f0','\n}')
    parts.append(provider.replace('extern "C" int __cdecl ',"int ")+"\n}")
    parts.append(MOCK)
    for root,prefix in ((args.baseline,"Old"),(args.candidate,"New")):
        for path,suffix in (("matching/random/script.cpp","Standalone"),("matching/random/linked/script.cpp","Linked")):
            declarations=(NAMESPACE_DECL+'const char *seedError="invalid instance";' if suffix=="Standalone"
                          else NAMESPACE_DECL+'struct Labels{const char *seedError;}; const Labels labels{"invalid instance"};')
            parts.extend([f"namespace {prefix}{suffix} {{",declarations,seed_callback(root/path),"}"])
    parts.append(SEED_MAIN)
    with tempfile.TemporaryDirectory() as temporary:
        source=Path(temporary)/"source_contracts.cpp"
        executable=Path(temporary)/"source_contracts"
        source.write_text("\n".join(parts), encoding="utf-8")
        subprocess.run([args.compiler,"-std=c++17","-O2","-Wall","-Wextra","-pedantic",str(source),
                        "-o",str(executable)],check=True)
        subprocess.run([str(executable)],check=True)
    print("PASS: 512 digital one-hot mapper cases, 26 two-bit cases, 5 numeric seed old/new, 3 provider no-write and candidate-only failures")


if __name__=="__main__":
    main()
