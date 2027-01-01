#ifndef _MSC_VER
#define __cdecl __attribute__((cdecl))
#define __stdcall __attribute__((stdcall))
#endif
#include "script_api.hpp"
static_assert(__builtin_offsetof(ScriptApi, pop) == 104);
static_assert(__builtin_offsetof(ScriptApi, remove) == 112);
static_assert(__builtin_offsetof(ScriptApi, top) == 116);
static_assert(__builtin_offsetof(ScriptApi, closure) == 152);
static_assert(__builtin_offsetof(ScriptApi, pushString) == 172);
static_assert(__builtin_offsetof(ScriptApi, pushInteger) == 180);
static_assert(__builtin_offsetof(ScriptApi, getString) == 232);
static_assert(__builtin_offsetof(ScriptApi, getInteger) == 236);
static_assert(__builtin_offsetof(ScriptApi, setReleaseHook) == 268);
static_assert(__builtin_offsetof(ScriptApi, setInstance) == 296);
static_assert(__builtin_offsetof(ScriptApi, getInstance) == 300);
static_assert(__builtin_offsetof(ScriptApi, newClass) == 308);
static_assert(__builtin_offsetof(ScriptApi, createInstance) == 312);
static_assert(__builtin_offsetof(ScriptApi, pushRoot) == 348);
static_assert(__builtin_offsetof(ScriptApi, newSlot) == 368);
static_assert(__builtin_offsetof(ScriptApi, error) == 476);
static_assert(__builtin_offsetof(ScriptApi, getObject) == 492);
static_assert(__builtin_offsetof(ScriptApi, pushObject) == 496);
static_assert(__builtin_offsetof(ScriptApi, addRef) == 500);
static_assert(__is_same(decltype(ScriptApi::getString), int(__cdecl *)(Vm *, int, const char **)));
static_assert(__is_same(decltype(ScriptApi::newSlot), int(__cdecl *)(Vm *, int, int)));
static_assert(__is_same(decltype(ScriptApi::getInstance), int(__cdecl *)(Vm *, int, void **, void *)));
static_assert(__is_same(decltype(ScriptApi::getObject), int(__cdecl *)(Vm *, int, ScriptObject *)));
static_assert(__is_same(decltype(&ScriptApi::getState), int(ScriptApi::*)()));

#include <cstdio>
#include <cstdint>
#include <cstring>
struct Id {};
struct Vm {};
static Vm token;
static int ordinary=77, pushed=0, stringIndex=0, instanceIndex=0, objectIndex=0, intIndex=0;
static const char text[]="ordinary";
struct Mock final : ScriptApi {
    int __stdcall query(const Id &,void **) override{return 0;}
    unsigned __stdcall retain() override{return 1;}
    unsigned __stdcall release() override{return 1;}
    int setState(int) override{return 0;}
    int getState() override{return reinterpret_cast<int>(&token);}
    ScriptApi* dispose(unsigned) override{return this;}
};
int __cdecl topMock(Vm *v){return v==&token?4:0;}
int __cdecl integerMock(Vm *v,int i,int *out){if(v!=&token)return -1;intIndex=i;*out=ordinary;return 0;}
int __cdecl stringMock(Vm *v,int i,const char **out){if(v!=&token)return -1;stringIndex=i;*out=text;return 0;}
int __cdecl instanceMock(Vm *v,int i,void **out,void *){if(v!=&token)return -1;instanceIndex=i;*out=&ordinary;return 0;}
int __cdecl objectMock(Vm *v,int i,ScriptObject *out){if(v!=&token)return -1;objectIndex=i;out->type=1;out->value=12;return 0;}
void __cdecl pushMock(Vm *v,int value){if(v==&token)pushed=value;}
extern "C" { ScriptApi *squirrel, *scriptApi, *fileScript, *script; }
int main(){
 Mock mock{};
 mock.top=topMock;mock.getInteger=integerMock;mock.getString=stringMock;mock.getInstance=instanceMock;mock.getObject=objectMock;mock.pushInteger=pushMock;
 squirrel=scriptApi=fileScript=script=&mock;
 Vm *v=reinterpret_cast<Vm*>(script->getState());
 unsigned checks=0,fail=0;
 auto check=[&](bool ok){++checks;if(!ok)++fail;};
 check(v==&token);
 check(squirrel->top(v)==4);
 int value=0;check(scriptApi->getInteger(v,2,&value)==0&&value==77&&intIndex==2);
 const char* str=nullptr;check(fileScript->getString(v,3,&str)==0&&str==text&&stringIndex==3);
 void* inst=nullptr;check(squirrel->getInstance(v,1,&inst,nullptr)==0&&inst==&ordinary&&instanceIndex==1);
 ScriptObject obj{};check(scriptApi->getObject(v,4,&obj)==0&&obj.type==1&&obj.value==12&&objectIndex==4);
 fileScript->pushInteger(v,36);check(pushed==36);
 std::printf("%u ordinary host-ABI mock checks, %u failures\n",checks,fail);
 return fail!=0;
}
