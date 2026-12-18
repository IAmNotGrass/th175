"""Build an optional Linux sampler with a shared running-process limit."""
import json, os, shutil, subprocess
from pathlib import Path

root=Path.cwd()
out=root/'fast'
out.mkdir(exist_ok=True)
for f in (root/'tools').glob('probe_*.hpp'):
    shutil.copyfile(f,out/f.name)
p=out/'probe_trace.hpp'
s=p.read_text()
for old,new in [
    ('const bool record = s.on;', 'const bool record = s.on && s.out;'),
    ('    u8(TAG_SET);', '    if(!s.out)return;\n    u8(TAG_SET);'),
    ('if (!s.on) return sq_call(', 'if (!s.on || !s.out) return sq_call('),
    ('if (!s.on) return sq_wakeupvm(', 'if (!s.on || !s.out) return sq_wakeupvm('),
]:
    assert s.count(old)==1,old
    s=s.replace(old,new)
p.write_text(s)
s=(root/'tools/entry_probe.cpp').read_text()
s='#include <sys/file.h>\n#include <fcntl.h>\n'+s
s=s.replace('                pid_t pid=fork();',r'''
                // An open-file-description lock survives fork and is released
                // on exit, including when a worker times out or is killed.
                int token=-1, slots=getenv("AE_SLOTS")?atoi(getenv("AE_SLOTS")):0;
                if(slots>0){
                    if(slots>60)_exit(87);
                    int tick=0;
                    while(token<0){
                        for(int j=0;j<slots;j++){
                            std::string name="fast/slot-"+std::to_string((j+i+getpid())%slots);
                            int fd=open(name.c_str(),O_CREAT|O_RDWR|O_CLOEXEC,0600);
                            if(fd<0)_exit(86);
                            if(flock(fd,LOCK_EX|LOCK_NB)==0){token=fd;break;}
                            close(fd);
                        }
                        if(token<0){if(++tick>30000)_exit(88);usleep(4000);}
                    }
                }
                pid_t pid=fork();
                if(pid!=0 && token>=0)close(token);''')
assert 'int token=-1' in s
s=s.replace('                    replay.replay=false;', '                    setvbuf(stderr,nullptr,_IOFBF,65536);\n                    replay.replay=false;')
s=s.replace('                h.sdl->present();','                if(!no_draw)h.sdl->present();')
(out/'entry_probe.cpp').write_text(s)
args=json.loads((root/'work/entry-probe/build-sdl.json').read_text())['command']
idx=next(i for i,v in enumerate(args) if v.endswith('/entry_probe.cpp'))
args[idx]=str(out/'entry_probe.cpp')
args[-1]=str(out/'new-sampler')
env=dict(os.environ,CPATH=str(root/'build/sdl3-32/usr/include'),PATH=str(root/'build/bin')+':'+os.environ['PATH'])
subprocess.run(args,env=env,check=True)
(out/'new-sampler').replace(out/'sampler')
print('built')
