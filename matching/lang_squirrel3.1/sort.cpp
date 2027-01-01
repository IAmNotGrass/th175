#include "class_object.hpp"

namespace AVS {
namespace ABI {
extern "C" {
int __cdecl sq_fn_07a00(Vm *);
void __cdecl sq_fn_09620(Vm *, int);
void __cdecl sq_fn_093b0(Vm *);
int __cdecl sq_fn_0b5d0(Vm *, int, unsigned, unsigned);
int __cdecl sq_fn_098f0(Vm *, int, int *);
void __cdecl sq_fn_0a090(Vm *, int);
extern const char compareFailed[], compareNumeric[], compareInconsistent[];
}

// A private call in the Squirrel 3.1 heap sort. The VM owns both
// values and the comparison result must be an integer.
static __declspec(noinline) bool sortCompare(Vm *vm, Value &left, Value &right,
                                             int callback, int &result) {
    if (callback < 0)
        return vm->compare(&left, &right, &result);

    int saved = sq_fn_07a00(vm);
    sq_fn_09620(vm, callback);
    sq_fn_093b0(vm);
    vm->push(&left);
    vm->push(&right);
    if (sq_fn_0b5d0(vm, 3, 1, 0) < 0) {
        if (vm->lastError.type != 0x08000010)
            vm->raiseError(compareFailed);
        return false;
    }
    if (sq_fn_098f0(vm, -1, &result) < 0) {
        vm->raiseError(compareNumeric);
        return false;
    }
    sq_fn_0a090(vm, saved);
    return true;
}

static inline void swapValues(Value &a, Value &b) {
    unsigned tag = a.type;
    unsigned bits = a.bits;
    a.type = b.type;
    a.bits = b.bits;
    b.type = tag;
    b.bits = bits;
}

// The sift loop keeps the private comparison calls in their array context.
// Valid indices and their doubles fit int. Callbacks leave the array and
// compared values alive. Only sortCompare is registered in this unit.
bool sift(Vm *vm, ArrayObject *array, int root, int end, int callback) {
    int result;
    for (int child = 2 * root; child <= end; child = 2 * root) {
        Value *values = static_cast<Value *>(array->items);
        int chosen = child;
        if (child != end) {
            if (!sortCompare(vm, values[child], values[child + 1], callback, result))
                return false;
            if (result <= 0)
                ++chosen;
        }
        values = static_cast<Value *>(array->items);
        if (!sortCompare(vm, values[root], values[chosen], callback, result))
            return false;
        if (result >= 0)
            break;
        if (chosen == root) {
            vm->raiseError(compareInconsistent);
            return false;
        }
        values = static_cast<Value *>(array->items);
        swapValues(values[root], values[chosen]);
        root = chosen;
    }
    return true;
}

} // namespace ABI
} // namespace AVS
