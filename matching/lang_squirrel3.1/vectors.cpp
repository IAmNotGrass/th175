// Squirrel 3.1 squtils.h. These are the three observed x86 allocation
// strides. Other trivial element types can share the same destructor.
extern "C" void __cdecl sq_free_impl(void *, unsigned) noexcept(false);
namespace AVS {
namespace ABI {
struct LineInfo {
    int line, instruction;
};
struct Instruction;
struct ExceptionTrap {
    int stackBase, stackSize;
    Instruction *ip;
    int target;
};

template<class T> struct SqVector {
    T *values;
    unsigned size, allocated;

    ~SqVector();

    __forceinline void destroy() {
        if (allocated) {
            for (unsigned i = 0; i < size; ++i)
                values[i].~T();
            sq_free_impl(values, allocated * sizeof(T));
        }
    }
};
static_assert(sizeof(SqVector<int>) == 12 && sizeof(LineInfo) == 8 &&
              sizeof(ExceptionTrap) == 16, "x86 vector and element sizes");

template<> SqVector<int>::~SqVector() { destroy(); }
template<> SqVector<LineInfo>::~SqVector() { destroy(); }
template<> SqVector<ExceptionTrap>::~SqVector() { destroy(); }
} // namespace ABI
} // namespace AVS
