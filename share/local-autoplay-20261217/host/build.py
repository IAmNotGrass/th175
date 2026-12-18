"""Rebuild the hard-training hosts fast/sampler and fast/wide (lost with the cloud box).

usage: python3 -I -B build.py [--out DIR] [--build-json PATH] [--only sampler|wide] [--portable DIR]

--portable DIR: binaries for another Linux (e.g. a rented Ubuntu 22.04 box), to be unpacked so
that --out ends up at DIR there. They carry this machine's 32-bit glibc and SDL3 in --out/lib
(same libm results as here) and load them through DIR/lib/ld-linux.so.2; libstdc++ is static.

Sources: src/ holds tools/entry_probe.cpp, tools/probe_*.hpp and tools/recorder/ at a7a2168,
the base the cloud trainer was built from (the autoplay branch never changed tools/, and the
four probe_trace.hpp anchors of the handoff's fast.py exist there and not at main HEAD).
What the trainer expects of the hosts, and what is added here:

- @STAGE7 notes: an agent's frame(n) may return "@STAGE7 <note>" strings among its keys;
  each becomes the stderr line "stage7 sample <note> frame <n>". "@TH175REC_STOP" ends the run.
- PAD lines: while the agent plays, "PAD <frame> <vk>..." whenever its set of held keys changes
  (route.compose turns them back into replay keys).
- AE_OBSERVE=1 with --play and --autoplay: the agent also runs during the replay, as an
  observer: its notes are logged, its keys ignored (route.events).
- AE_FORK_AT=<cut> with --play: the replay runs to frame <cut>, the host prints
  "READY <cut>" on stderr, then reads widths from stdin. For width N it forks N workers;
  worker i plays on from <cut> with <user-data>/playback/worker<i>/agent.nut, saves in that
  folder and stderr in its log; then "DONE <N> <workers that exited 0>". EOF ends the host.
  Entity bounds recorded for frames from the cut on are dropped (they belong to the prefix's
  own future), and the audio device is closed first so that no thread is forked away (with
  any other thread left, the host prints "THREADS <n>" instead of READY and exits).
  "EXTEND <key file> <next cut>" on stdin instead of a width: the replay goes on with the
  file's "<frame> <vk> <hold>" keys and forks again at <next cut> (READY <next cut>), so a
  search that extends its route does not replay it from the start (challenge/search.py).
- From the handoff's fast.py: the AE_SLOTS slot locks (fast/slot-<k>, shared by all hosts),
  full buffering of a worker's stderr, no present() with TH175_NODRAW, and the trace calls
  skipped when there is no trace file.
- TH175_NODRAW: pixel shaders are created without GL (name and constants only); the
  trainer's hosts run on SDL's software renderer and pass no --shader-map.
- fast/wide is fast/sampler plus wide_bridge.hpp (the ae_infer socket client), as the
  handoff's build_wide.py makes it.
"""
import argparse
import json
import shutil
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
HANDOFF = HERE.parent / 'share/hard-handoff-20261216'


def sub(text, old, new, count=1):
    n = text.count(old)
    if n != count:
        raise SystemExit(f'anchor found {n} times, expected {count}: {old[:90]!r}')
    return text.replace(old, new)


def patch_trace(s):
    # fast.py: a replay switches the trace state on; record nothing without a trace file.
    for old, new in [
        ('const bool record = s.on;', 'const bool record = s.on && s.out;'),
        ('    u8(TAG_SET);', '    if(!s.out)return;\n    u8(TAG_SET);'),
        ('if (!s.on) return sq_call(', 'if (!s.on || !s.out) return sq_call('),
        ('if (!s.on) return sq_wakeupvm(', 'if (!s.on || !s.out) return sq_wakeupvm('),
    ]:
        s = sub(s, old, new)
    return s


def patch_sdl(s):
    s = sub(s, '    void volume(float value) {\n',
            '    // Sampler: closed before forking, so the forked workers inherit no audio thread.\n'
            '    void close_audio(){if(audio_){SDL_DestroyAudioStream(audio_);audio_=nullptr;}}\n'
            '    void volume(float value) {if(!audio_)return;\n')
    s = sub(s, '    float volume() {return SDL_GetAudioStreamGain(audio_);}',
            '    float volume() {return audio_?SDL_GetAudioStreamGain(audio_):1.0f;}')
    s = sub(s, '    void queue_audio(const std::vector<float> &pcm){if(pcm.empty())return;',
            '    void queue_audio(const std::vector<float> &pcm){if(pcm.empty() || !audio_)return;')
    return s


NAMESPACE = r'''// ---- hard-training sampler state (work/autoplay-models/host/build.py) ----
namespace ae_sampler {
static unsigned fork_at=getenv("AE_FORK_AT")?(unsigned)strtoul(getenv("AE_FORK_AT"),nullptr,10):0;
static bool observe=getenv("AE_OBSERVE")!=nullptr && getenv("AE_OBSERVE")[0]=='1';
static bool stop=false,child=false;
}
'''

SAMPLER = r'''
// ---- hard-training sampler (work/autoplay-models/host/build.py) ----
static void ae_sampler_fork(HSQUIRRELVM v){
    auto &h=host(v);auto &replay=th175_trace::state();const unsigned cut=ae_sampler::fork_at;
    {auto &s=h.space.seeds;size_t keep=0;while(keep<s.size() && s[keep].frame<cut)++keep;s.resize(keep);}
    if(h.sdl)h.sdl->close_audio();
    // The audio device thread may take a moment to end after its stream is destroyed.
    int threads=0;
    for(int wait=0;wait<300;++wait){
        threads=0;
        if(DIR *d=opendir("/proc/self/task")){while(dirent *e=readdir(d))if(e->d_name[0]!='.')++threads;closedir(d);}
        if(threads==1)break;
        usleep(10000);
    }
    fflush(stdout);
    // A thread would not survive the fork: say so instead of READY (wide_host then stops).
    if(threads!=1){fprintf(stderr,"THREADS %d\n",threads);fflush(stderr);_exit(90);}
    fprintf(stderr,"READY %u\n",cut);fflush(stderr);
    const std::string base=h.user_data;   // <user-data>/playback
    char line[512];
    while(fgets(line,sizeof line,stdin)){
        // EXTEND <key file> <next cut>: the replay goes on with these keys ("<frame> <vk> <hold>"
        // lines, none before this cut) and forks again at <next cut> (challenge/search.py).
        if(!strncmp(line,"EXTEND ",7)){
            char path[400];unsigned next=0,fr=0,vk=0,hold=0;
            FILE *f=sscanf(line+7,"%399s %u",path,&next)==2 && next>cut?fopen(path,"r"):nullptr;
            if(!f){fprintf(stderr,"SAMPLER_BAD_EXTEND\n");fflush(stderr);_exit(84);}
            while(fscanf(f,"%u %u %u",&fr,&vk,&hold)==3){
                if(fr<cut || !hold){fclose(f);fprintf(stderr,"SAMPLER_BAD_EXTEND\n");fflush(stderr);_exit(84);}
                replay.keys.push_back({fr,vk,hold});
            }
            fclose(f);
            ae_sampler::fork_at=next;
            return;   // the parent replays on and comes back here at <next cut>
        }
        int width=atoi(line);
        if(width<1 || width>64){fprintf(stderr,"SAMPLER_BAD_WIDTH %d\n",width);fflush(stderr);_exit(89);}
        std::vector<pid_t> kids;
        fflush(stdout);fflush(stderr);
        for(int i=0;i<width;++i){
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
                if(pid!=0 && token>=0)close(token);
            if(pid<0){fprintf(stderr,"SAMPLER_FORK_FAILED %d\n",errno);fflush(stderr);break;}
            if(pid==0){
                const std::string dir=base+"/worker"+std::to_string(i);
                int fd=open((dir+"/log").c_str(),O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);
                if(fd<0)_exit(85);
                dup2(fd,2);close(fd);
                int none=open("/dev/null",O_RDONLY);if(none>=0){dup2(none,0);close(none);}
                setvbuf(stderr,nullptr,_IOFBF,65536);
                replay.replay=false;
                ae_sampler::child=true;
                h.user_data=dir;h.autoplay_path=dir+"/agent.nut";
                return;   // the worker plays on from frame `cut`
            }
            kids.push_back(pid);
        }
        int ok=0;
        for(pid_t k:kids){int st=0;while(waitpid(k,&st,0)<0 && errno==EINTR){}if(WIFEXITED(st) && WEXITSTATUS(st)==0)++ok;}
        fprintf(stderr,"DONE %d %d\n",width,ok);fflush(stderr);
    }
    fflush(stdout);fflush(stderr);_exit(0);
}
'''


def patch_probe(s):
    s = '#include <sys/file.h>\n#include <sys/wait.h>\n#include <dirent.h>\n' + s
    s = sub(s, 'static void agent_frame(HSQUIRRELVM v,unsigned frame){',
            NAMESPACE+'static void agent_frame(HSQUIRRELVM v,unsigned frame,bool observing=false){')
    s = sub(s, 'else if(sq_gettype(t,-1)==OT_STRING){const SQChar *name=nullptr;sq_getstring(t,-1,&name);'
               'unsigned k=name?th175_trace::key_code(name):0;if(k>0 && k<256)h.agent_keys[k]=true;}',
            'else if(sq_gettype(t,-1)==OT_STRING){const SQChar *name=nullptr;sq_getstring(t,-1,&name);\n'
            '                if(name && !strncmp(name,"@STAGE7 ",8))fprintf(stderr,"stage7 sample %s frame %u\\n",name+8,frame);\n'
            '                else if(name && !strcmp(name,"@TH175REC_STOP"))ae_sampler::stop=true;\n'
            '                else{unsigned k=name && name[0]?th175_trace::key_code(name):0;if(k>0 && k<256)h.agent_keys[k]=true;}}')
    s = sub(s, '    }else if(sq_gettype(t,-1)!=OT_NULL){sq_settop(t,0);throw std::runtime_error('
               '"autoplay agent frame() must return an array of keys or null");}\n    sq_settop(t,0);\n}\n',
            '    }else if(sq_gettype(t,-1)!=OT_NULL){sq_settop(t,0);throw std::runtime_error('
            '"autoplay agent frame() must return an array of keys or null");}\n    sq_settop(t,0);\n'
            '    if(observing){memset(h.agent_keys,0,sizeof h.agent_keys);return;}\n'
            '    // PAD <frame> <vk>...: the held keys from this frame on (route.compose).\n'
            '    static bool any=false;static bool prev[256]={};\n'
            '    if(!any || memcmp(prev,h.agent_keys,sizeof prev)){\n'
            '        fprintf(stderr,"PAD %u",frame);for(int k=1;k<256;++k)if(h.agent_keys[k])fprintf(stderr," %d",k);fputc(\'\\n\',stderr);\n'
            '        memcpy(prev,h.agent_keys,sizeof prev);any=true;\n'
            '    }\n}\n' + SAMPLER)
    s = sub(s, '    if(!h.autoplay_path.empty() && !replay.replay){if(!h.agent_vm)agent_load(v);agent_frame(v,replay.frame);focused=true;}',
            '    if(!h.autoplay_path.empty() && !replay.replay){if(!h.agent_vm)agent_load(v);agent_frame(v,replay.frame);focused=true;}\n'
            '    else if(!h.autoplay_path.empty() && ae_sampler::observe){if(!h.agent_vm)agent_load(v);agent_frame(v,replay.frame,true);}')
    s = sub(s, '                if(rendered_frames<frame_limit){th175_trace::begin_frame();if(th175_trace::state().on)write_engine_globals(v);}',
            '                if(rendered_frames<frame_limit){th175_trace::begin_frame();if(th175_trace::state().on)write_engine_globals(v);}\n'
            '                if(ae_sampler::fork_at && th175_trace::state().replay && th175_trace::state().frame==ae_sampler::fork_at)ae_sampler_fork(v);')
    s = sub(s, '                update_input(v);if(h.sdl->quit())break;',
            '                update_input(v);if(h.sdl->quit())break;\n'
            '                if(ae_sampler::stop){fflush(stderr);if(ae_sampler::child)_exit(0);break;}')
    s = sub(s, '                h.sdl->present();', '                if(!no_draw)h.sdl->present();')
    # TH175_NODRAW draws nothing: a pixel shader keeps its name and constants, without GL
    # (the trainer's hosts run on the software renderer and pass no --shader-map).
    old_shader = ('    if(found==host(v).shaders.end())return sq_throwerror(v,("pixel shader translation is not in the prepared cache: "+logical+" entry="+entry+" profile="+profile).c_str());\n'
                  '    std::ifstream input(found->second.c_str(),std::ios::binary);if(!input)return sq_throwerror(v,"cannot read translated pixel shader");\n'
                  '    std::string source((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());\n'
                  '    std::unique_ptr<ShaderInstance> instance(new ShaderInstance);\n'
                  '    try{instance->shader=host(v).sdl->gl().compile(source);instance->shader->name=logical;}catch(const std::exception &e){return sq_throwerror(v,e.what());}\n')
    s = sub(s, old_shader,
            '    std::unique_ptr<ShaderInstance> instance(new ShaderInstance);\n'
            '    static const bool no_draw=getenv("TH175_NODRAW")!=nullptr;\n'
            '    if(no_draw){instance->shader=std::make_shared<ProbeGL::Shader>(nullptr);instance->shader->name=logical;}\n'
            '    else{\n' + old_shader.replace('    std::unique_ptr<ShaderInstance> instance(new ShaderInstance);\n', '') + '    }\n')
    s = sub(s, '            printf("FRAME_PUMP frames=%u vmstate=%d\\n",rendered_frames,(int)sq_getvmstate(v));\n'
               '        }catch(const std::exception &e){result=sq_throwerror(v,e.what());}',
            '            printf("FRAME_PUMP frames=%u vmstate=%d\\n",rendered_frames,(int)sq_getvmstate(v));\n'
            '            if(ae_sampler::child){if(!SQ_SUCCEEDED(result)){const SQChar *m=nullptr;sq_getlasterror(v);'
            'if(sq_gettype(v,-1)==OT_STRING)sq_getstring(v,-1,&m);fprintf(stderr,"SAMPLER_SCRIPT_ERROR %s\\n",m?m:"?");}'
            'fflush(stderr);_exit(SQ_SUCCEEDED(result)?0:3);}\n'
            '        }catch(const std::exception &e){if(ae_sampler::child){fprintf(stderr,"SAMPLER_ERROR %s\\n",e.what());'
            'fflush(stderr);_exit(4);}result=sq_throwerror(v,e.what());}')
    return s


def patch_wide(s):
    a = 'static void agent_load(HSQUIRRELVM v){'
    b = 'sq_newtable(t);sq_getstackobj(t,-1,&h.agent_env);'
    s = sub(s, a, (HANDOFF / 'wide_bridge.hpp').read_text() + '\n' + a)
    return sub(s, b, '''sq_newtable(t);
    if(getenv("AE_INFER_SOCKET")){
        sq_pushstring(t,"ae_infer",-1);sq_newclosure(t,wide_decision,0);
        if(SQ_FAILED(sq_newslot(t,-3,SQFalse)))throw std::runtime_error("agent binding");
    }
    sq_getstackobj(t,-1,&h.agent_env);''')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', type=Path, default=HERE / 'fast')
    ap.add_argument('--build-json', type=Path, default=ROOT / 'work/entry-probe/build-sdl.json',
                    help='compiler command line of the SDL host (only read)')
    ap.add_argument('--only', choices=('sampler', 'wide'))
    ap.add_argument('--portable', help='absolute path the --out folder will have on the target')
    args = ap.parse_args()
    gen = HERE / 'gen'
    gen.mkdir(exist_ok=True)
    args.out.mkdir(parents=True, exist_ok=True)
    src = HERE / 'src'
    for f in src.glob('probe_*.hpp'):
        shutil.copyfile(f, gen / f.name)
    (gen / 'probe_trace.hpp').write_text(patch_trace((src / 'probe_trace.hpp').read_text()))
    (gen / 'probe_sdl.hpp').write_text(patch_sdl((src / 'probe_sdl.hpp').read_text()))
    sampler = patch_probe((src / 'entry_probe.cpp').read_text())
    (gen / 'sampler.cpp').write_text(sampler)
    (gen / 'wide.cpp').write_text(patch_wide(sampler))
    base = json.loads(args.build_json.read_text())['command']
    cpp = next(i for i, x in enumerate(base) if x.endswith('/entry_probe.cpp'))
    assert base[-2] == '-o'
    for name in ('sampler', 'wide'):
        if args.only and args.only != name:
            continue
        cmd = list(base)
        cmd[cpp] = str(gen / f'{name}.cpp')
        cmd[-1] = str(args.out / f'new-{name}')
        if args.portable:
            cmd = [x for x in cmd if not x.startswith('-Wl,-rpath,')]
            cmd[-2:-2] = ['-static-libstdc++', '-static-libgcc', '-Wl,-rpath,$ORIGIN/lib',
                          f'-Wl,--dynamic-linker={args.portable}/lib/ld-linux.so.2']
        print('building', name, flush=True)
        subprocess.run(cmd, check=True)
        (args.out / f'new-{name}').replace(args.out / name)
    if args.portable:
        lib = args.out / 'lib'
        lib.mkdir(exist_ok=True)
        for f in ('ld-linux.so.2', 'libc.so.6', 'libm.so.6'):
            shutil.copyfile(Path('/usr/lib32') / f, lib / f)
        shutil.copyfile(ROOT / 'work/vendor/sdl3-32/usr/lib32/libSDL3.so.0', lib / 'libSDL3.so.0')
        for f in lib.iterdir():
            f.chmod(0o755)
    print('built', args.out)


if __name__ == '__main__':
    main()
