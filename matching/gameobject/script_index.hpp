#pragma once
namespace AVS {
namespace GameObject {
struct ScriptFactoryEntry;
struct ScriptFactoryMap {
    ScriptFactoryEntry *root;
    unsigned count;
    struct Location {
        ScriptFactoryEntry *parent;
        unsigned side;
    };
    __declspec(noinline) ScriptFactoryEntry *insert(Location, ScriptFactoryEntry *) noexcept;
    void eraseTree(ScriptFactoryMap *, ScriptFactoryEntry *) noexcept;
};
} // namespace GameObject
} // namespace AVS
