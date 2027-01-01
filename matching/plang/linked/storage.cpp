// Keep the globals together in a normal archive member after the CRT.
struct IUnknown;
struct Allocator;
struct Logger;
namespace AVS {
namespace PLangEx {
struct Script;
Script *script;
IUnknown *extra;
void *vmObject;
IUnknown *service3, *service1, *service4;
} // namespace PLangEx
} // namespace AVS
Allocator *allocator;
namespace AVS {
namespace PLangEx {
IUnknown *service2;
Logger *logger;
struct ScriptObject {
    int type;
    void *value;
};
ScriptObject vmClass;
int instanceCount;
long long bufferCount;
} // namespace PLangEx
} // namespace AVS
long long allocationCount;
extern "C" {
unsigned long long printfFlags;
}
