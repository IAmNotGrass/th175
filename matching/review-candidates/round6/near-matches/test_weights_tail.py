"""Ordinary final classification and pressure values from the actual public source fragment."""
from pathlib import Path
import subprocess
import sys
import tempfile
def tail(path):
    s=Path(path).read_text()
    start=s.index("void Particle::computeWeights()")
    end=s.index("\n// Both coordinate",start)
    fragment=s[start:end]
    pos=fragment.index("    const float pressure") if "    const float pressure" in fragment else fragment.index("    state50 =")
    return fragment[pos:fragment.rfind("}")]
head=r"""
#include <cassert>
#include <cstring>
#include <initializer_list>
struct Particle { float state50; bool state48; float value30; 
 void original(float,float); void candidate(float,float);
};
"""
end=r"""
int main(){
 unsigned count=0;
 for(float pressureScale:{.5f,1.f,1.5f,2.f,4.f})
  for(int i=0;i<=128;++i) {
   float total=i*.0625f;
   Particle a{0,false,5.f},b{0,false,5.f};
   a.original(total,pressureScale);b.candidate(total,pressureScale);
   assert(a.state48==b.state48 && a.value30==b.value30);
   assert(a.state48==(total<1.4f*1.4f));
   assert(a.value30==(a.state48?0.f:5.f));
   assert(std::memcmp(&a.state50,&b.state50,sizeof(float))==0);
   ++count;
  }
 return count==645?0:1;
}
"""
with tempfile.TemporaryDirectory() as t:
    root=Path(t); c=root/"tail.cpp"
    c.write_text(head+"void Particle::original(float total,float pressureScale){\n"+tail(sys.argv[1])+"}\n"
                   +"void Particle::candidate(float total,float pressureScale){\n"+tail(sys.argv[2])+"}\n"+end)
    subprocess.run(["g++","-std=c++17","-O2","-fno-fast-math",str(c),"-o",str(root/"tail")],check=True)
    subprocess.run([str(root/"tail")],check=True)
print("645 ordinary particle final-state cases agree; adjacent stores not observed")
