"""Ordinary finite particle weight formula from the actual second-loop source fragment."""
from pathlib import Path
import subprocess
import sys
import tempfile

def expression(path):
    source=Path(path).read_text()
    start=source.index("void Particle::computeWeights()")
    start=source.index("    weights.count = 0;",start)
    end=source.index("        weights.append(p, weight);",start)
    part=source[start:end]
    start=part.index("        const float radius") if "        const float radius" in part else part.index("        float weight =")
    return part[start:]+"        return weight;\n"
prefix=r"""
#include <cassert>
#include <cstring>
#include <initializer_list>
#include <cmath>
"""
control=r"""
int main(){
    unsigned count=0;
    for (float radius : {1.f,8.f,16.f,32.f,64.f})
        for (int i=0;i<=128;++i) {
            float distance=i*.5f;
            float a=original(radius,distance),b=candidate(radius,distance);
            assert(std::memcmp(&a,&b,sizeof(float))==0);
            assert(std::isfinite(a));
            ++count;
        }
    return count==645?0:1;
}
"""
with tempfile.TemporaryDirectory() as t:
    root=Path(t);source=root/"weights.cpp"
    source.write_text(prefix+"float original(float interactionRadius,float distance){\n"+expression(sys.argv[1])+"}\n"
                     +"float candidate(float interactionRadius,float distance){\n"+expression(sys.argv[2])+"}\n"+control)
    subprocess.run(["g++","-std=c++17","-O2","-fno-fast-math",str(source),"-o",str(root/"weights")],check=True)
    subprocess.run([str(root/"weights")],check=True)
print("645 ordinary finite weight cases agree bitwise")
