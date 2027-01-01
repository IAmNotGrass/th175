#ifdef NDEBUG
#error "Status contract tests require assertions"
#endif
#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>
#include <cstddef>

// The separately authorized host test adapter implements this abstract interface.
namespace subject {
using IntegerSink = void (*)(void *, int);
using FloatSink = void (*)(void *, float);
void install(IntegerSink, FloatSink);
void set_state(int, float);
int loop_state();
float scalar_state();
int read_loop(void *);
int read_scalar(void *);
}
namespace {
struct Status { int loops; float scalar; };
struct Event { char kind; std::uint32_t word; };
using Capture = std::vector<Event>;
std::uint32_t bits(float x) {
    std::uint32_t word{};
    static_assert(sizeof word == sizeof x);
    std::memcpy(&word, &x, sizeof word);
    return word;
}
void integer_sink(void *vm, int x) {
    static_cast<Capture *>(vm)->push_back({'i', static_cast<std::uint32_t>(x)});
}
void float_sink(void *vm, float x) {
    static_cast<Capture *>(vm)->push_back({'f', bits(x)});
}
void expect(const Capture &capture, std::size_t count, char kind, std::uint32_t value) {
    assert(capture.size() == count);
    assert(capture.back().kind == kind && capture.back().word == value);
}
void unchanged(Status s) {
    assert(subject::loop_state() == s.loops);
    assert(bits(subject::scalar_state()) == bits(s.scalar));
}
}
int main() {
    subject::install(integer_sink, float_sink);
    Capture a, b;
    const Status states[] = {{0,0.f},{1,1.f/60.f},{1,1.3f},
                             {17,.1f},{17,3.14159f},{0,0.f}};
    for (std::size_t i = 0; i < sizeof states / sizeof *states; i += 2) {
        const auto x = states[i], y = states[i+1];
        const auto oldA = a.size(), oldB = b.size();
        subject::set_state(x.loops, x.scalar);
        assert(subject::read_scalar(&a) == 1); expect(a,oldA+1,'f',bits(x.scalar)); assert(b.size()==oldB); unchanged(x);
        assert(subject::read_loop(&b) == 1); expect(b,oldB+1,'i',x.loops); assert(a.size()==oldA+1); unchanged(x);
        subject::set_state(y.loops, y.scalar);
        assert(subject::read_loop(&a) == 1); expect(a,oldA+2,'i',y.loops); assert(b.size()==oldB+1); unchanged(y);
        assert(subject::read_scalar(&b) == 1); expect(b,oldB+2,'f',bits(y.scalar)); assert(a.size()==oldA+2); unchanged(y);
        assert(subject::read_scalar(&b) == 1); expect(b,oldB+3,'f',bits(y.scalar)); assert(a.size()==oldA+2); unchanged(y);
        assert(subject::read_loop(&a) == 1); expect(a,oldA+3,'i',y.loops); assert(b.size()==oldB+3); unchanged(y);
        assert(subject::read_loop(&b) == 1); expect(b,oldB+4,'i',y.loops); assert(a.size()==oldA+3); unchanged(y);
        assert(subject::read_scalar(&a) == 1); expect(a,oldA+4,'f',bits(y.scalar)); assert(b.size()==oldB+4); unchanged(y);
    }
    assert(a.size()==12 && b.size()==12);
}
