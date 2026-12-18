from pathlib import Path
import subprocess,os,json
p=Path('fast/entry_probe.cpp')
s=p.read_text()
a='static void agent_load(HSQUIRRELVM v){'
b='sq_newtable(t);sq_getstackobj(t,-1,&h.agent_env);'
assert s.count(a)==s.count(b)==1
s=s.replace(a,Path('wide_bridge.hpp').read_text()+'\n'+a)
s=s.replace(b,'''sq_newtable(t);
    if(getenv("AE_INFER_SOCKET")){
        sq_pushstring(t,"ae_infer",-1);sq_newclosure(t,wide_decision,0);
        if(SQ_FAILED(sq_newslot(t,-3,SQFalse)))throw std::runtime_error("agent binding");
    }
    sq_getstackobj(t,-1,&h.agent_env);''')
root=Path.cwd()
target=root/'fast/entry-wide.cpp'
target.write_text(s)
cmd=json.loads(Path('work/entry-probe/build-sdl.json').read_text())['command']
cmd[next(i for i,x in enumerate(cmd) if x.endswith('/entry_probe.cpp'))]=str(target)
cmd[-1]=str(root/'fast/new-wide')
env=dict(os.environ,CPATH=str(root/'build/sdl3-32/usr/include'),PATH=str(root/'build/bin')+':'+os.environ['PATH'])
subprocess.run(cmd,check=True,env=env)
Path('fast/new-wide').replace('fast/wide')
print('built')
