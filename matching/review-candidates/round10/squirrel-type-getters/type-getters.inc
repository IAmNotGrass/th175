// Minimal verified ordinary type metadata methods. See README for Squirrel v3.1 source and copyright.
struct GeneratorObject { virtual unsigned type() const; };
unsigned GeneratorObject::type() const { return 0x08000400u; }
struct OuterObject { virtual unsigned type() const; };
unsigned OuterObject::type() const { return 0x08020000u; }
