"""Continuous Hard routes. Host replays are provisional until a native audit."""
from pathlib import Path
import hashlib, json, os, subprocess, sys, tempfile, time
import rectrace as rt
import save_codec as codec
home=Path(__file__).resolve().parent
read=lambda p:json.loads(Path(p).read_bytes())
digest=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest()
goals=read(home/'goals.json')

def initial(role,path):
    goal=goals[role]
    saves=[dict(name=n,data=(home/'fixtures'/role/n).read_bytes()) for n in ('save.dat','system.dat')]
    path.write_bytes(rt.encode_replay(dict(goal['info'],frames=1),goal['game'],saves,[],[],{},[],vbnd=[]))

def compose(parent,cut,pad,end,dest):
    rp=rt.read_replay(parent)
    if rp['pads'] or rp['raw_keys'] or rp['dinput']:raise ValueError('non-keyboard prefix')
    keys=[(f,k,min(hold,cut-f)) for f,k,hold in rp['keys'] if f<cut]
    held={}
    prev=cut-1
    prefix=[line for line in pad.splitlines() if int(line.split()[1])<=end]
    for line in prefix+['PAD '+str(end+1)]:
        _,f,*codes=line.split()
        f=int(f)
        assert f>prev and f>=cut
        prev=f
        new=set(map(int,codes)) if f<=end else set()
        for k in list(held):
            if k not in new:
                start=held.pop(k)
                keys.append((start,k,f-start))
        for k in new:held.setdefault(k,f)
    assert not held
    bounds=[row for row in rp['vbnd'] or [] if row[0]<cut]
    # Never copy checksums for an earlier recording into newly sampled frames.
    raw=rt.encode_replay(dict(rp['info'],frames=end),rp['game'],rp['saves'],sorted(keys),[],{},[],vbnd=bounds)
    dest.write_bytes(raw)
    assert rt.read_replay(dest)['keys']==sorted(keys)

def events(role,path,track_scene=False):
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        probe=Path(tmp)/'observe.nut'
        src=(home/'observe.nut').read_text().replace('@ROLE@',role)
        if track_scene:
            src=src.replace('if(previous==key)return null;', 'local seen=key+" "+getv(s,"scene_id",-1); if(previous==seen)return null;')
            src=src.replace('previous=key;', 'previous=seen;')
            if 'previous=seen;' not in src:raise ValueError('missing scene observer')
        probe.write_text(src)
        env=dict(os.environ,SDL_VIDEO_DRIVER='dummy',SDL_AUDIO_DRIVER='dummy',SDL_RENDER_DRIVER='software',
                 TH175_NODRAW='1',AE_OBSERVE='1')
        env.pop('AE_FORK_AT',None)
        p=subprocess.run(['fast/sampler','mounts','lib/script/boot.nut','--sdl','--invoke-main','--startup',
            '--play',str(path.resolve()),'--user-data',tmp,'--no-liquid-streams','--autoplay',str(probe)],
            cwd=home,env=env,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE,timeout=1200)
        if p.returncode:raise RuntimeError(str(p.stderr[-500:]))
        lines=[s.split(' ')[3:] for s in p.stderr.decode(errors='ignore').splitlines() if s.startswith('stage7 sample CHECK ')]
        return lines,(Path(tmp)/'playback/save.dat').read_bytes()

def check(role,stage,path,rows,save=None):
    goal=goals[role]
    assert 1<=stage<=len(goal['stages'])
    body=rt.read_replay(path)
    if body['game']!=goal['game'] or not rows:raise ValueError('wrong build or missing events')
    events_seen=[]
    for ev,ct,diff,hp,eh,mx,scene,tag,frame in rows:
        if float(ct)>0 or (int(scene)==1 and float(mx)>1 and float(hp)==0):
            raise ValueError('continue or defeat at '+frame)
        if ev.startswith(role+'_stage') and diff.lower()!='hard':
            raise ValueError('wrong difficulty '+diff)
        if not events_seen or events_seen[-1]!=ev:events_seen.append(ev)
    pos=0
    for i,entry in enumerate(goal['stages'][:stage],1):
        pos=events_seen.index(entry,pos)+1
        if role=='toutetu' and i in (2,3,4,5):
            # These chapters end when the next one begins.
            if goal['stages'][i] not in events_seen[pos:] and entry+'_win' not in events_seen[pos:]:
                raise ValueError('missing story transition')
        else:
            pos=events_seen.index(entry+'_win',pos)+1
    result=dict(role=role,difficulty='hard',stages=stage,frames=body['info']['frames'],
                sha256=digest(path),falls=0,events=events_seen,windowsVerified=False)
    if stage<len(goal['stages']):return result
    ending=goal['ending']
    if ending not in events_seen[pos:]:raise ValueError('missing correct ending')
    def table(data):
        kind,entries=codec.decode(data)
        assert kind==codec.TABLE
        return dict(dict(entries)[b'0'][1])
    before=table(next(s['data'] for s in body['saves'] if s['name']=='save.dat'))
    after=table(save)
    def field(t,k,r):
        return dict(t.get(k.encode(),(codec.TABLE,[]))[1]).get(r.encode())
    for k,r in [('ending_count',ending.removeprefix('ending/')),('character_clear_count',role)]:
        prev=field(before,k,r)
        actual=field(after,k,r)
        if not actual or actual[1]<=(prev[1] if prev else 0):
            raise ValueError('no settlement for '+k)
    if not field(after,'score_hard',role) or (role!='flandre' and not field(after,'time_hard',role)):
        raise ValueError('no hard result')
    result.update(ending=ending,settled=True,finalSave=hashlib.sha256(save).hexdigest())
    return result

def verify(role,stage,path):
    rows,save=events(role,path)
    return check(role,stage,path,rows,save)
