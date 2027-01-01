struct BufferDesc { unsigned bytes, usage, bind, cpuAccess, misc, stride; };
struct Counters { int clear=0; int resourceRelease=0; int dataRelease=0; int create=0; };
struct State { unsigned size; int* resource; int* data; };
struct Device { Counters& counts; int handle=1; constexpr int createBuffer(const BufferDesc*, const void*, int** out){ ++counts.create; *out=&handle; return 0; } };
struct Buffer {
    State* state;
    Device* bufferDevice;
    Counters& counts;
    constexpr int clearData(){ ++counts.clear; if (state->resource) { ++counts.resourceRelease; state->resource=nullptr; } if (state->data) ++counts.dataRelease; state->size=0; return 0; }
    constexpr int resize(unsigned, unsigned);
};
constexpr int Buffer::resize(unsigned bytes, unsigned) {
    if (state->resource && state->size == bytes)
        return 0;
    clearData();
    state->data = nullptr;
    state->size = bytes;
    BufferDesc desc = {};
    desc.bind = 4;
    desc.bytes = bytes < 256 ? 256 : bytes;
    desc.usage = 0;
    desc.cpuAccess = 0;
    return bufferDevice->createBuffer(&desc, nullptr, &state->resource);
}
constexpr bool size_changed(){ Counters c{}; Device dev{c}; int previousResource=1, previousData=2; State state{256,&previousResource,&previousData}; Buffer b{&state,&dev,c}; return b.resize(512,0)==0&&c.clear==1&&c.resourceRelease==1&&c.dataRelease==1&&c.create==1&&state.size==512&&state.data==nullptr&&state.resource==&dev.handle; }
constexpr bool unchanged(){ Counters c{}; Device dev{c}; int previousResource=1, previousData=2; State state{256,&previousResource,&previousData}; Buffer b{&state,&dev,c}; return b.resize(256,0)==0&&c.clear==0&&c.resourceRelease==0&&c.dataRelease==0&&c.create==0&&state.data==&previousData&&state.resource==&previousResource; }
constexpr bool fresh(){ Counters c{}; Device dev{c}; State state{0,nullptr,nullptr}; Buffer b{&state,&dev,c}; return b.resize(128,0)==0&&c.clear==1&&c.resourceRelease==0&&c.dataRelease==0&&c.create==1&&state.data==nullptr&&state.size==128; }
static_assert(size_changed()); static_assert(unchanged()); static_assert(fresh());