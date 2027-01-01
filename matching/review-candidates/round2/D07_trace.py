"""Source-bound compile-only trace comparison for D07 input registration."""
import argparse
from hashlib import sha256
from pathlib import Path
import re
import subprocess

BASE = r'''using Vm=void*;
using Callback=int(*)(Vm);
#define INPUT_LABEL(name) #name
struct Event { int kind=0,a=0,b=0; const char* text=nullptr; bool hasVm=false; };
struct MockScript {
 Event e[2048]{}; unsigned n=0; bool hasVm; int slotStatus;
 constexpr void record(int k,Vm vm=nullptr,int a=0,int b=0,const char* text=nullptr){e[n++]={k,a,b,text,vm!=nullptr};}
 constexpr Vm rootVm(){record(1);return hasVm?this:nullptr;}
 constexpr void pushRoot(Vm vm){record(2,vm);}
 constexpr void pushConstants(Vm vm){record(3,vm);}
 constexpr void pushString(Vm vm,const char* t,int n){record(4,vm,n,0,t);}
 constexpr void pushClosure(Vm vm,Callback fn,int arg){record(5,vm,fn(nullptr),arg);}
 constexpr void pushInteger(Vm vm,int n){record(6,vm,n);}
 constexpr int newSlot(Vm vm,int arg,int flags){record(7,vm,arg,flags);return slotStatus;}
 constexpr int setSlot(Vm vm,int arg){record(8,vm,arg);return slotStatus;}
 constexpr void popCount(Vm vm,int n){record(9,vm,n);}
};
'''
HARNESS = r'''
constexpr bool sameText(const char* a,const char* b) {
 if(!a || !b) return !a && !b;
 while(*a || *b) {if(*a++ != *b++) return false;} return true;
}
constexpr bool compare(bool root,int slotStatus) {
 MockScript a{{},0,root,slotStatus},b{{},0,root,slotStatus};
 int x=oldRegister(&a), y=newRegister(&b);
 if(x!=0 || y!=0 || a.n!=b.n || a.n!=1+5*(15+207)) return false;
 if(b.e[0].kind!=1) return false;
 for(unsigned i=0;i<a.n;++i) {
   auto e=a.e[i],f=b.e[i];
   if(e.kind!=f.kind || e.a!=f.a || e.b!=f.b || e.hasVm!=f.hasVm || !sameText(e.text,f.text)) return false;
   if(i>0 && f.hasVm!=root) return false;
 }
 for(unsigned j=0;j<15;++j) {
   unsigned i=1+5*j;
   if(b.e[i].kind!=2 || b.e[i+1].kind!=4 || b.e[i+1].a!=-1 ||
      b.e[i+2].kind!=5 || b.e[i+2].a!=int(j+1) || b.e[i+2].b!=0 ||
      b.e[i+3].kind!=7 || b.e[i+3].a!=-3 || b.e[i+3].b!=0 ||
      b.e[i+4].kind!=9 || b.e[i+4].a!=1) return false;
 }
 for(unsigned j=0;j<207;++j) {
   unsigned i=1+5*(15+j);
   if(b.e[i].kind!=3 || b.e[i+1].kind!=4 || b.e[i+1].a!=-1 ||
      b.e[i+2].kind!=6 || b.e[i+3].kind!=8 || b.e[i+3].a!=-3 ||
      b.e[i+4].kind!=9 || b.e[i+4].a!=1) return false;
 }
 return true;
}
static_assert(oldRegister(nullptr)==int(0x80004005u) && newRegister(nullptr)==int(0x80004005u),"null service contract");
static_assert(compare(false,-7) && compare(false,0) && compare(true,-7) && compare(true,0),"registration sequence changed");
'''


def transform(x, prefix, keys):
    a = x[x.index('__forceinline void bindFunction'):x.index('extern "C" int __cdecl scriptAssign(Vm vm)')]
    return (a.replace('__forceinline void bindFunction(Vm','constexpr void '+prefix+'BindFunction(MockScript* script, Vm',1)
             .replace('__forceinline void bindCode(Vm','constexpr void '+prefix+'BindCode(MockScript* script, Vm',1)
             .replace('__declspec(noinline) int registerScript()','constexpr int '+prefix+'Register(MockScript* script)',1)
             .replace('bindFunction(vm, ',prefix+'BindFunction(script, vm, ')
             .replace('bindCode(vm, ',prefix+'BindCode(script, vm, ')
             .replace('extern "C" int __cdecl','extern "C" constexpr int')
             .replace('#include "keys.hpp"',keys,1))


def fixture(old, new, keys):
    names=re.findall(r'script\w+',old[old.index('extern "C" int __cdecl scriptAssign(Vm);'):old.index('__declspec(noinline) int registerScript')])
    base=BASE+'\n'.join(f'extern "C" constexpr int {name}(Vm){{return {i+1};}}' for i,name in enumerate(names))+'\n'
    return base+'\n'+transform(old,'old',keys)+'\n'+transform(new,'new',keys)+HARNESS


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before",type=Path)
    parser.add_argument("after",type=Path)
    parser.add_argument("keys",type=Path)
    parser.add_argument("--compiler",default="clang++")
    args=parser.parse_args()
    test=fixture(*(p.read_text(encoding="utf-8") for p in (args.before,args.after,args.keys)))
    print("fixture sha256",sha256(test.encode()).hexdigest(),flush=True)
    raise SystemExit(subprocess.run([args.compiler,"--target=i686-pc-windows-msvc","-x","c++","-std=c++17","-fconstexpr-steps=20000000","-Wall","-Wextra","-Werror","-fsyntax-only","-"],input=test,text=True).returncode)
