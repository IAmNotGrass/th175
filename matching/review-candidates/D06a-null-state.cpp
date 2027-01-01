struct Counters { int clear = 0; int resourceRelease = 0; int dataRelease = 0; int stateDelete = 0; };
struct State { Counters& counts; bool resource; bool data; constexpr ~State(){ ++counts.stateDelete; } };
struct Buffer {
    State* state;
    Counters& counts;
    constexpr Buffer(Counters& c, bool allocationOk, bool r=true, bool d=true): state(allocationOk?new State{c,r,d}:nullptr), counts(c) {}
    constexpr int clearData() { ++counts.clear; if (state->resource) ++counts.resourceRelease; if (state->data) ++counts.dataRelease; return 0; }
    constexpr ~Buffer();
};
constexpr Buffer::~Buffer() {
    if (!state)
        return;
    clearData();
    if (state)
        delete state;
}
constexpr bool missing_state() { Counters c{}; {Buffer b(c,false);} return c.clear==0&&c.resourceRelease==0&&c.dataRelease==0&&c.stateDelete==0; }
constexpr bool populated_state() { Counters c{}; {Buffer b(c,true,true,true);} return c.clear==1&&c.resourceRelease==1&&c.dataRelease==1&&c.stateDelete==1; }
constexpr bool empty_state() { Counters c{}; {Buffer b(c,true,false,false);} return c.clear==1&&c.resourceRelease==0&&c.dataRelease==0&&c.stateDelete==1; }
static_assert(missing_state()); static_assert(populated_state()); static_assert(empty_state());