"""Ordinary synthetic game-menu state regression, not a historical binary score."""
from pathlib import Path
from tempfile import TemporaryDirectory
import argparse
import re
import subprocess

TEMPLATE = r'''
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
@STATUS@
static KeyStatus keyStatus[128];
static int holdMaxFrame=30, waitRelease[4], invalidPeriod[4];
static bool keyboardFocus=true;
static int buttons[128];
struct GameButtons { int read(int i) { return buttons[i]; } };
static GameButtons game; static GameButtons *mapper=&game;
static unsigned long checks=0, scenarios=0;
static void check(bool yes, const char *message) {
    ++checks;
    if (!yes) { std::fprintf(stderr, "%s: check %lu in scenario %lu\n", message, checks, scenarios); std::exit(1); }
}
static void frame(bool focusLost=false,bool hadMisses=false){
@GROUP_LOOP@
}
static int published(unsigned k) { return (k%32>=4 && waitRelease[k/32]) ? 0 : keyStatus[k].current; }
static void reset(){
    keyboardFocus=true; holdMaxFrame=30; ++scenarios;
    for(int i=0;i<128;i++) { buttons[i]=0; keyStatus[i]={0,0,-1,false,0,0}; }
    for(int g=0;g<4;g++) { waitRelease[g]=invalidPeriod[g]=0; }
}
static void isolation(int key){
    for(int g=0;g<4;g++) if(g!=key/32)
        check(waitRelease[g]==0 && invalidPeriod[g]==0,"other group counters untouched");
    for(int i=0;i<128;i++) if(i!=key)
        check(keyStatus[i].current==0 && published(i)==0,"other buttons not synthesized");
}
int main(){
    for(int key=0;key<128;key++) if(key%32<4) for(int wait=1;wait<=5;wait++){
        reset(); waitRelease[key/32]=wait; buttons[key]=1;
        frame(); check(waitRelease[key/32]==0 && published(key)==1,"direction does not keep action gate");
        frame(); check(published(key)==2,"direction held count"); isolation(key);
    }
    for(int key=0;key<128;key++) if(key%32>=4) for(int wait=1;wait<=5;wait++){
        reset(); waitRelease[key/32]=wait; buttons[key]=1;
        for(int f=1;f<=wait+1;f++){
            frame(); int remaining=wait-f>0?wait-f:0;
            check(waitRelease[key/32]==remaining,"action gate countdown");
            check(keyStatus[key].current==f && published(key)==(remaining?0:f),"action held count before and after gate");
        }
        waitRelease[key/32]=5; buttons[key]=0;
        frame(); check(waitRelease[key/32]==0 && published(key)==0,"action release clears gate"); isolation(key);
    }
    for(int key=0;key<128;key++) for(int length=1;length<=4;length++){
        reset(); buttons[key]=1; frame(); frame(); invalidPeriod[key/32]=length;
        for(int f=0;f<length;f++){
            frame(); check(keyStatus[key].current==0 && published(key)==0,"invalid group zeroes logical hold");
            check(keyStatus[key].previous==(f==0?2:0),"previous records pre-invalidation state");
        }
        frame(); check(keyStatus[key].current==1 && published(key)==1,"hold restarts after invalid period"); isolation(key);
    }
    for(int key=0;key<128;key++) for(int window: {1,2,5,30}) for(int duration=1;duration<=window+2;duration++)
      for(int tracked=0;tracked<2;tracked++) for(int had=0;had<2;had++) for(int stillHeld=0;stillHeld<2;stillHeld++){
        reset(); holdMaxFrame=window; keyStatus[key].tracked=tracked;
        frame(true,false); buttons[key]=1;
        for(int f=0;f<duration;f++) frame(true,true);
        bool replay=tracked && had && duration<=window;
        buttons[key]=stillHeld;
        frame(false,had);
        check(keyStatus[key].current==(replay?1:(stillHeld?duration+1:0)),"focus recovery replay timing");
        check(keyStatus[key].previous==duration,"replay preserves previous held count");
        check(keyStatus[key].repeat==-1,"focus recovery consumed the replay state");
        frame(); check(published(key)==(stillHeld?(replay?2:duration+2):0),"no second recovery replay"); isolation(key);
    }
    for(int key=0;key<128;key++) if(key%32>=4) {
        reset(); keyStatus[key].tracked=true; frame(true,false); buttons[key]=1; frame(true,true);
        waitRelease[key/32]=5; buttons[key]=0; frame(false,true);
        check(waitRelease[key/32]==0 && published(key)==1,"idle gate clears before replaying buffered action");
    }
    std::printf("%lu scenarios, %lu checks\n",scenarios,checks);
}
'''

def fixture(text):
    status_start = text.index("struct KeyStatus {")
    status_end = text.index("extern KeyStatus keyStatus", status_start)
    interactive = text.index('extern "C" __declspec(noinline) int __stdcall avs_interactive()')
    loop_start = text.index("    for (unsigned short group = 0; group < 4; ++group) {", interactive)
    loop_end = text.index("    if (script)", loop_start)
    loop = text[loop_start:loop_end]
    calls = set(re.findall(r"\b([A-Za-z_]\w*)\s*\(", loop))
    if not ("mapper->read(index)" in loop and calls <= {"for", "if", "read"}):
        raise ValueError("public reducer boundary/call set changed; review before synthetic execution")
    return TEMPLATE.replace("@STATUS@", text[status_start:status_end]).replace("@GROUP_LOOP@", loop)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="already-public matching/input/model.cpp")
    parser.add_argument("--compiler", default="g++", help="host C++ compiler")
    args = parser.parse_args()
    with TemporaryDirectory(prefix="menu-state-synthetic-") as temporary:
        d = Path(temporary)
        src, exe = d / "fixture.cpp", d / "fixture"
        src.write_text(fixture(args.source.read_text()))
        for opt in ("-O0", "-O2"):
            subprocess.run([args.compiler, "-std=c++14", opt, str(src), "-o", str(exe)], check=True)
            print(args.compiler, opt, flush=True)
            result = subprocess.run([str(exe)], capture_output=True, check=True, text=True)
            if result.stdout.strip() != "48368 scenarios, 6470080 checks":
                raise RuntimeError(f"unexpected synthetic coverage: {result.stdout.strip()}")
            print(result.stdout, end="")

if __name__ == "__main__":
    main()
