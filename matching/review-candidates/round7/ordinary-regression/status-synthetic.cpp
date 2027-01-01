// Standalone invented fixture for the status contract, not a target adapter.
namespace subject {
using IntegerSink = void (*)(void *, int);
using FloatSink = void (*)(void *, float);
namespace { struct Example { int i{}; float f{}; } example; IntegerSink sink_i; FloatSink sink_f; }
void install(IntegerSink i, FloatSink f) { sink_i = i; sink_f = f; }
void set_state(int i, float f) { example = {i,f}; }
int loop_state() { return example.i; }
float scalar_state() { return example.f; }
int read_loop(void *channel) { sink_i(channel, example.i); return 1; }
int read_scalar(void *channel) { sink_f(channel, example.f); return 1; }
}
