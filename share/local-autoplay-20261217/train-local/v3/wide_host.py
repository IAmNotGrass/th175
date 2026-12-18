"""Linux story prefix snapshots and per-character neural rollouts."""
import league
import late_practice as late
import os, subprocess, queue, threading, json, hashlib, shutil, time
from route import rt, home, digest, goals
from wide_net import Server

def show(*args):print(time.strftime('%T'),*args,flush=True)

class Host:
    def __init__(self,role,state,db,width,slot=None,actor=None):
        self.role=role
        self.stage=state['stage']
        self.final=self.stage==len(goals[role]['stages'])
        self.width=width
        self.dir=db/role/('live-'+slot if slot else 'live')
        self.dir.mkdir(parents=True,exist_ok=True)
        rp=db/role/state['input']
        self.sha=digest(rp)
        assert self.sha==state['sha']
        self.cut=state['cut']
        self.cp=state.get('cp')
        src=(home/f'campaign/{role}-{self.stage}.nut').read_text()
        if 'rd_step(s);' not in src: raise ValueError('Missing recurrent policy')
        if self.cp:
            cp=','.join('['+json.dumps(k)+']='+json.dumps(v) for k,v in self.cp.items())
            src=src.replace('local AE_CHECKPOINT={};','local AE_CHECKPOINT={'+cp+'};')
        self.template=late.adapt(src,role,self.stage,home)
        env=dict(os.environ,SDL_VIDEO_DRIVER='dummy',SDL_AUDIO_DRIVER='dummy',SDL_RENDER_DRIVER='software',
                 TH175_NODRAW='1',AE_FORK_AT=str(self.cut))
        env.pop('AE_OBSERVE',None)
        program='fast/sampler' if int(env.get('AE_SLOTS','0')) else 'work/entry-probe/entry_probe-sdl'
        self.server=Server('/tmp/rdqn-%s-%s-%s.sock'%(os.getpid(),role,slot or 'live'),width,actor)
        env['AE_INFER_SOCKET']=self.server.path
        program='fast/wide'
        self.p=subprocess.Popen([program,'mounts','lib/script/boot.nut','--sdl',
            '--invoke-main','--startup','--play',str(rp),'--user-data',str(self.dir),'--frames',str(self.cut+(60000 if self.final else 36000)),
            '--no-liquid-streams'],cwd=home,env=env,stdin=subprocess.PIPE,stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,text=True,errors='replace',start_new_session=True)
        self.ready=False
        self.q=queue.Queue()
        def watch():
            for line in self.p.stderr:
                if line.startswith(('READY ','DONE ','THREADS ')):self.q.put(line.strip())
                elif 'error' in line.lower():show(role,line.strip()[:160])
            self.q.put('EXIT')
        threading.Thread(target=watch,daemon=True).start()
        self.started=time.monotonic()
    def close(self):
        self.server.close()
        self.p.stdin.close()
        try:self.p.wait(1)
        except subprocess.TimeoutExpired:
            import signal
            os.killpg(self.p.pid,signal.SIGTERM)
            self.p.wait()
    def run(self,role,doc,turn):
        if not self.ready:
            status=self.q.get(timeout=900)
            if status!='READY '+str(self.cut):raise RuntimeError(status)
            self.ready=True
        template=self.template
        assert 'local AE_EPSILON=0.0;' in template and 'local AE_SEED=1234;' in template

        wide='model' in doc
        if wide:
            net=template[:template.index("local rd_trace=")]+(home/"wide_features.nut").read_text()+"\n"+template[template.index("local function legal_mask"):]
            if 'teacher' in doc:
                self.server.actor.configure(doc['teacher'],doc['primary'])
            self.server.begin(doc['model'])
        else:
            net=template.replace('@WEIGHTS@',json.dumps(doc['params'],separators=(',',':')))
        mixed=wide and 'primary' in doc
        if mixed:legacy=net if 'teacher' in doc else league.reference(role,template)
        sims=[]
        self.records=[]
        start=time.monotonic()
        # Slot 1 repeats slot 0 (the greedy control) only every 8th batch, as a fork check;
        # otherwise it explores like slots 2+ with its own seed and epsilon.
        control=turn%8==0
        for i in range(self.width):
            d=self.dir/'playback'/f'worker{i}'
            d.mkdir(parents=True,exist_ok=True)
            for name in ('save.dat','system.dat'):
                if (d.parent/name).is_file():shutil.copyfile(d.parent/name,d/name)
            (d/'log').unlink(missing_ok=True)
            # Two identical greedy controls guard the fork before training.
            greedy=i==0 or (i==1 and control)
            seed=1234 if greedy else (turn*10007+i*197+1234)%2147483647
            eps=0. if greedy else (.025,.05,.1,.16,.22,.3,.38,.47,.6)[(turn+i-2)%9]
            reference=mixed and (i in (2,4) or (i not in (3,5) and not doc['primary']))
            if mixed and i in (3,5):
                seed,eps=sims[-1][2:4]
            policy=(legacy if reference else net).replace('local AE_SEED=1234;',f'local AE_SEED={seed};').replace(
                  'local AE_EPSILON=0.0;',f'local AE_EPSILON={eps};')
            (d/'agent.nut').write_text(policy.replace('@INDEX@',str(i)))
            sims.append((i,d,seed,eps,reference))
        self.p.stdin.write(str(self.width)+'\n')
        self.p.stdin.flush()
        status=self.q.get(timeout=300)
        if status!=f'DONE {self.width} {self.width}':
            raise RuntimeError(status+' '+(sims[0][1]/'log').read_text(errors='replace')[-180:])
        episodes=[]
        for i,d,seed,eps,reference in sims:
            text=(d/'log').read_text(errors='replace')
            if i==0:baseline=text
            if i==1 and control and text!=baseline:raise RuntimeError('control mismatch')
            lines=text.splitlines()
            metrics=[l.split() for l in lines if l.startswith('stage7 sample AE2_METRIC ')]
            if not metrics:continue
            if self.cp:
                first=metrics[0]
                for k,j in [('stage',3),('phase',4),('hp',7),('ehp',5),('frame',23)]:
                    if float(first[j])!=self.cp[k]:raise RuntimeError('checkpoint '+k)
            if not any('PRACTICE_ENTRY ' in line and 'difficulty=hard ' in line for line in lines):
                continue
            rows=[]
            for line in lines:
                if not line.startswith('stage7 sample Q2TD '):continue
                a=line.split()
                s,act,nxt,done,dur,mask,frame=map(int,(a[3],a[4],a[6],a[7],a[8],a[10],a[12]))
                if not 0<=act<6 or not 0<=mask<64 or not(done or mask) or dur<=0:
                    raise RuntimeError('invalid transition')
                rows.append(dict(s=s,a=act,next=nxt,terminal=bool(done),duration=dur,nextMask=mask,frame=frame,r=float(a[5])))
            if not rows:continue
            if wide:
                obs=self.server.log[i]
                if len(obs)<len(rows):raise ValueError('missing decision log')
                for k,r in enumerate(rows):
                    s,features,mask,reset=obs[k]
                    if s!=r['s'] or not (mask & (1<<r['a'])) or bool(reset)!=(not k or rows[k-1]['terminal']):
                        raise ValueError(('decision alignment',i,k,s,r,mask,reset))
                    r['x']=features
                    r['mask']=mask
                    if not r['terminal'] and k+1<len(obs):
                        if obs[k+1][0]!=r['next']:raise ValueError('broken sequence')
                        r['nx']=obs[k+1][1]
                if not rows[-1]['terminal'] and 'nx' not in rows[-1]:rows.pop()
                if not rows:continue
            lost='ZERO_FALL_VIOLATION' in text
            win=('ROUTE_SETTLED ' in text and 'ROUTE_ENDING ' in text if self.final else 'PRACTICE_COMPLETE ' in text)
            if any(int(float(m[15])) for m in metrics):lost=True
            ends=[int(l.split()[-1]) for l in lines if l.startswith('stage7 sample ROUTE_STOP ')]
            win=win and not lost and bool(ends)
            live=[a for a in metrics if float(a[7])>0 and float(a[6])>1 and float(a[5])>0 and int(a[3])==self.stage]
            if not live:continue
            best=max((int(a[4]),1.-float(a[5])/float(a[6])+.003*float(a[7])) for a in live)
            if role=='flandre' and self.stage==6:
                from blood_policy import blood_score
                best=blood_score(live,best)
            hp=next((int(x.split('hp=')[1].split()[0])for x in lines if 'PRACTICE_COMPLETE ' in x),int(live[-1][7]))
            if 'teacher' in doc:
                from duel_routes import options
                cp,finish_cp=options(live,self.cut)
            else:
                cp,finish_cp=late.pick(live,self.cut,role,self.stage)
            pad='\n'.join(l for l in lines if l.startswith('PAD '))
            sig=hashlib.sha256((self.sha+str(self.cut)+pad).encode()).hexdigest()
            lost_hp=0
            finish=ends[-1] if ends else int(metrics[-1][-1])
            if doc.get('records'):
                last_hp=None
                for m in metrics:
                    now=int(float(m[7]))
                    if int(m[3])==self.stage and float(m[6])>1 and now>0:
                        if last_hp is not None:lost_hp+=max(0,last_hp-now)
                        last_hp=now
                    else:last_hp=None
                finish=next((int(l.split()[-1]) for l in lines
                             if l.startswith('stage7 sample PRACTICE_COMPLETE ')),finish)
            episodes.append((dict(episodeId=f'story-{role}-{self.stage}-{turn}-{i}',hash=sig,transitions=rows),
                dict(score=[int(win),hp if win else 0,*best],damage=lost_hp,finish=finish,clear=win,cp=cp,late=finish_cp,hp=hp,turn=turn,seed=seed,
                     eps=eps,pad=pad,slot=i,reference=reference,actor=doc['oldHash'] if reference else doc['sha256'],end=ends[-1] if ends else int(metrics[-1][-1]),digest=sig,fall=lost)))
        self.records=episodes
        unique={ep['hash']:(ep,run) for ep,run in episodes}
        if not unique:raise RuntimeError('no valid story transitions for '+role)
        return list(unique.values()),round(time.monotonic()-start,2)
