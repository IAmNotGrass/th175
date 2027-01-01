"""Normal resource geometry from the actual public function fragment; no runtime target."""
from pathlib import Path
import subprocess
import sys
import tempfile
files = [Path(p).read_text() for p in sys.argv[1:3]]
def body(source):
    start = source.index("__declspec(noinline) int initializeResource(")
    first = source.index("    state->originalWidth", start)
    last = source.index("    resource->finalize();", first)
    return source[first:last]
preamble = r"""
#include <array>
#include <cassert>
struct Corner { float x,y,u,v; };
struct State { int originalWidth,width,originalHeight,height; Corner vertices[4]; };
struct Source {
    int w,h; int widthCalls=0,heightCalls=0;
    int width(){++widthCalls;return w;}
    int height(){++heightCalls;return h;}
};
"""
control=r"""
void check(const State& s,int w,int h) {
    assert(s.originalWidth==w&&s.width==w&&s.originalHeight==h&&s.height==h);
    const Corner expected[]={{0,0,0,0},{float(w),0,1,0},{float(w),-float(h),1,1},{0,-float(h),0,1}};
    for (unsigned i=0;i!=4;++i) {
        const auto &a=s.vertices[i], &b=expected[i];
        assert(a.x==b.x&&a.y==b.y&&a.u==b.u&&a.v==b.v);
    }
}
int main(){
    for(int w : {1,16,320,1024}) for(int h : {1,32,240,768}) {
        State a{},b{};Source x{w,h},y{w,h};
        original(&a,&x);candidate(&b,&y);
        assert(x.widthCalls==1&&x.heightCalls==1&&y.widthCalls==1&&y.heightCalls==1);
        check(a,w,h);check(b,w,h);
    }
}
"""
with tempfile.TemporaryDirectory() as t:
    root=Path(t); cpp=root/"geometry.cpp"
    cpp.write_text(preamble+"void original(State*state,Source*source){\n"+body(files[0])+"}\n"
                            +"void candidate(State*state,Source*source){\n"+body(files[1])+"}\n"+control)
    subprocess.run(["g++","-std=c++17","-O2",str(cpp),"-o",str(root/"geometry")],check=True)
    subprocess.run([str(root/"geometry")],check=True)
print("16 ordinary resource size/vertex cases per source pass")
