"""Play 「剛欲な挑戦」 (the challenge mode) with the story-trained per-role networks.

usage (any cwd):
  ../.venv/bin/python -B challenge.py ROLE [--difficulty normal] [--eps 0] [--seed 1234] [--frames 400000] [--tag NAME]

The agent is the role's last story-stage template (train/campaign/<role>-<last>.nut, adapted
and given the wide features exactly as wide_host.Host does), with these changes:

- Every challenge fight is mapped to the story stage in which this role meets that enemy
  (variants such as kogasa_w, marisa_b, b_toutetu use the base enemy; an enemy the role never
  meets uses the last stage). AE_TARGET follows that stage, so the template treats the fight
  as its own stage; the phase counter restarts with every fight.
- No stop on a knockdown, no practice/ending stop: the game itself ends the run.
- Menus, talk, the walk-on parts, Okina's item offers and the result screens are driven by a
  small navigator (title -> difficulty -> story select -> role -> 剛欲な挑戦). Items are taken as
  the menu offers them (confirm the current choice).
- The run stops when the game is back at the title after the challenge started.

The host is fast/wide from the training root, live (no --play): saves come from a copy of
work/oracle/challenge-saves (toutetu ending present, every character open).
Weights come from challenge/models/<role> (a snapshot of the rental's candidates).
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
TRAIN = HERE.parent / 'train'
HOSTDIR = HERE.parent / 'host'
SAVES = HERE.parents[1] / 'oracle' / 'challenge-saves'
# Flandre's challenge entry needs all three of her endings (story_select); the oracle save has only C.
SAVES_FOR = {'flandre': HERE / 'saves-flandre'}


def saves(role):
    return SAVES_FOR.get(role, SAVES)
sys.path[:0] = [str(TRAIN), str(TRAIN / 'v3'), str(HOSTDIR)]

DIFFICULTY = {'easy': -1, 'normal': 0, 'hard': 1}  # title.difficulty, wraps at both ends
LAST = {'reimu': 6, 'marisa': 6, 'kanako': 7, 'murasa': 7, 'yorigami_js': 7, 'flandre': 6, 'toutetu': 8}
# Bosses met in each story stage (from the stage event scripts; the role's own names removed).
STORY = {
    'reimu': {1: ['marisa'], 2: ['kogasa'], 3: ['yuugi'], 4: ['kanako'], 5: ['utuho'], 6: ['toutetu']},
    'marisa': {1: ['reimu'], 2: ['yamame'], 3: ['yuugi'], 4: ['murasa'], 5: ['niwatari'], 6: ['toutetu']},
    'kanako': {1: ['yamame'], 2: ['reimu'], 3: ['jyoon'], 4: ['murasa'], 5: ['niwatari'], 6: ['toutetu'], 7: ['toutetu']},
    'murasa': {1: ['marisa'], 2: ['kogasa'], 3: ['jyoon'], 4: ['kanako'], 5: ['utuho'], 6: ['toutetu'], 7: ['toutetu']},
    'yorigami_js': {1: ['yuugi'], 2: ['niwatari'], 3: ['utuho'], 4: ['kanako'], 5: ['flandre'], 6: ['toutetu'], 7: ['toutetu']},
    'flandre': {1: ['marisa', 'reimu', 'yuugi'], 2: ['kogasa', 'murasa', 'yamame'], 3: ['jyoon', 'kanako', 'niwatari'],
                4: ['utuho'], 5: ['toutetu'], 6: ['toutetu']},
    'toutetu': {1: ['marisa'], 2: ['yamame'], 3: ['yuugi'], 4: ['kanako'], 5: ['reimu', 'utuho'], 6: ['reimu'],
                7: ['flandre'], 8: ['okina']},
}
VARIANT = {'kogasa_w': 'kogasa', 'kanako_w': 'kanako', 'marisa_b': 'marisa', 'yamame_b': 'yamame',
           'reimu_b': 'reimu', 'b_toutetu': 'toutetu', 'okina_vs': 'okina'}
ENEMIES = ['marisa', 'kogasa', 'yamame', 'yuugi', 'kanako', 'murasa', 'kogasa_w', 'kanako_w', 'jyoon', 'marisa_b',
           'yamame_b', 'utuho', 'niwatari', 'toutetu', 'b_toutetu', 'okina_vs', 'reimu', 'reimu_b', 'flandre']


def stage_map(role):
    first = {}
    for st, names in sorted(STORY[role].items()):
        for name in names:
            if name == 'toutetu' or name not in first:
                first[name] = st  # toutetu: its last (strongest) appearance
    out = {}
    for e in ENEMIES:
        base = VARIANT.get(e, e)
        out[e] = first.get(base, LAST[role])
    return out


WRAPPER = r'''
// ---- challenge navigator (challenge.py); one table, since the template is near the locals limit ----
local CN={diff=@DIFFINDEX@,until=@UNTIL@,nohit=@NOHIT@,limit=@LIMIT@,first=-1,final=false,life=-1,ends=0,next=0,started=false,label="",event="",moves=0,stop=false,result=false,ending=-1,fight_hp=-1,
  classes="",free=-1,out=[],
  items={attack_option=1,spell_reload=1,combo_option=1,ground_graze=1,critical_up=1,break_shot=1,
    graze_cancel_shot=1,water_shot=1,air_graze=1,life_maxup=1,spell_shot=1,just_counter=1,water_up=1}};
CN.upd<-function(pane,name){local f=ar(pane,name);return f!=null && ar(pane,"func_update")==f;};
CN.tap<-function(n,key,gap=26){CN.next=n+gap;return [key];};
CN.session<-function(){return ar(ar(::getroottable(),"lib"),"session_data");};
CN.list<-function(x){
  local out="";
  if(x==null)return "-";
  try{foreach(i,v in x){local t=typeof v;out+=(out.len()?",":"")+(t=="string"||t=="integer"||t=="float"||t=="bool"?""+v:t);}}catch(err){return "?";}
  return out.len()?out:"-";
};
CN.summary<-function(){
  local s=CN.session(),o=ar(ar(ar(ar(::getroottable(),"scene"),"contents"),"battle_stage"),"obj");
  return "stage_number="+an(s,"stage_number",-1)+" enemy="+CH.who()+" diff="+ar(s,"difficulty_name","-")+
    " hp="+an(ar(o,"player"),"life",-1)+" life_max="+an(s,"life_max",-1)+" keep_life="+an(s,"keep_life",-1)+
    " damage="+an(s,"total_damage",-1)+" time="+an(s,"total_play_time",-1)+" continues="+an(s,"continue_count",-1)+
    " score="+an(s,"score",-1)+" spell_break="+an(s,"total_spell_break",-1)+" combo="+an(s,"max_combo",-1)+
    " challenge_lv="+an(s,"challenge_lv",-1)+" items="+CN.list(ar(s,"item_slot"));
};
CN.record<-function(){
  local s=CN.session(),saved=ar(ar(ar(::getroottable(),"savedata"),"gouyoku_result"),ar(s,"difficulty_name","-"));
  local mine=ar(saved,AE_ROLE),out="";
  if(mine==null)return "record=-";
  try{foreach(k,v in mine){local t=typeof v;out+=" record."+k+"="+(t=="string"||t=="integer"||t=="float"||t=="bool"?""+v:t);}}catch(err){}
  return out.len()?out.slice(1):"record=?";
};
CN.scan<-function(n){
  // Okina's offers are field objects; the player takes one by touching it.
  local found=[],names={},actor=::_gameobject_get_root();
  for(local i=0;i<800 && actor!=null;++i){
    local cls="";try{cls=actor.get_classname();}catch(err){}
    if(typeof cls=="string"){names[cls]<-1;if(cls in CN.items)found.append([cls,an(actor,"x"),an(actor,"y")]);}
    local h=ar(actor,"native_handle");
    actor=h!=null?::_gameobject_get_nextrecursive(h):null;
  }
  local list="";foreach(k,v in names)list+=k+",";
  if(list!=CN.classes){CN.classes=list;CN.out.append("CH_CLASSES "+list);}
  return found;
};
CN.walk<-function(n,ev,p){
  // Walk-on parts of the challenge: collect any offered item, then walk right to the exit.
  if(ar(p,"enable_input")!=true){CN.free=-1;return n%40<2?["RIGHT","Z"]:["RIGHT"];}
  if(CN.free<0)CN.free=n;
  local shop=ev.find("gouyoku_interlude")==0;
  local items=shop?CN.scan(n):[];
  local x=an(p,"x"),y=an(p,"y");
  if(items.len()>0){
    // Life max up also heals 20; otherwise the nearest offer.
    local best=items[0];
    foreach(it in items){
      local better=(it[0]=="life_maxup")!=(best[0]=="life_maxup")?it[0]=="life_maxup":aa(it[1]-x)<aa(best[1]-x);
      if(better)best=it;
    }
    if(n%30==0){
      local all="";foreach(it in items)all+=it[0]+"@"+it[1]+","+it[2]+" ";
      CN.out.append("CH_ITEM_SEEK "+best[0]+" player "+x+" "+y+" offers "+all);
    }
    local keys=[],dx=best[1]-x;
    if(dx>4)keys.append("RIGHT");else if(dx< -4)keys.append("LEFT");
    // Jump under it; at the top of a short jump press again (second jump / upward dash).
    local ground=ar(p,"ground")==true,rising=an(p,"vy")< -1.5;
    if(best[2]<y-24 && aa(dx)<40 && (ground && n%20<6 || !ground && !rising && y>best[2]+8 && n%8<3)){keys.append("UP");keys.append("Z");}
    return keys;
  }
  // Give a late offer time to appear before leaving.
  if(shop && n-CN.free<150)return [];
  return ["RIGHT"];
};
CN.frame<-function(n){
  local root=::getroottable(),scene=ar(root,"scene"),label=ar(scene,"current_label","-"),c=ar(scene,"contents");
  if(CN.first<0)CN.first=n;
  if(typeof label!="string")label="-";
  if(label=="title"){}
  else if(label=="superimpose" || an(ar(c,"superimpose"),"state")==2)label="superimpose";
  else if(an(ar(c,"story_select"),"state")==2)label="story_select";
  else if(an(ar(c,"stage_result"),"state")==2)label="stage_result";
  else if(an(ar(c,"ending"),"state")==2)label="ending";
  else if(an(ar(c,"story_event"),"state")==1)label="story_event";
  local out=[],keys=null,story=ar(c,"story_event"),ev=ar(story,"event_id","-");
  if(typeof ev!="string")ev="-";
  if(label!=CN.label){CN.label=label;CN.result=false;out.append("CH_SCENE "+label+" "+CN.summary());}
  if(label=="story_event" && ev!=CN.event){
    CN.event=ev;CN.started=true;out.append("CH_EVENT "+ev+" "+CN.summary());
    // The last fight is won: the ending and the record follow (no time limit from here on).
    if(ev=="gouyoku_finalwin" && !CN.final){CN.final=true;out.append("CH_FINAL "+CN.summary());}
    // Branch search (search.py): a worker hands over at the next interlude.
    if(CN.until>=0 && CN.ends>=CN.until && ev=="gouyoku_interlude"){out.append("CH_CUT "+CN.summary());CN.stop=true;}
  }
  if(label=="title"){
    if(CN.started){out.append("CH_END title "+CN.summary()+" "+CN.record());CN.stop=true;}
    else if(n>=1450 && n>=CN.next){
      local t=ar(c,"title");
      if(CN.upd(t,"update_menu1")){
        local d=an(t,"difficulty",-9);
        out.append("CH_TITLE difficulty="+ar(t,"difficulty","-")+" want="+CN.diff);
        if(d>CN.diff)keys=CN.tap(n,"LEFT");
        else if(d>=-1 && d<CN.diff)keys=CN.tap(n,"RIGHT");
        else keys=CN.tap(n,"Z",75);
      }else if(CN.upd(t,"update_demo0")||CN.upd(t,"update_demo1")||CN.upd(t,"update_menu"))keys=CN.tap(n,"Z");
    }
  }else if(label=="story_select"){
    local m=ar(c,"story_select");
    if(n>=CN.next && CN.upd(m,"update_select_char")){
      if(ar(m,"is_gouyoku_selectable")!=true){out.append("CH_BLOCKED locked");CN.stop=true;}
      else{
        local sel=ar(m,"selector"),idx=an(sel,"index",-1),who=ar(ar(m,"charname_tbl"),idx);
        if(who==AE_ROLE)keys=CN.tap(n,"Z",85);
        else if(CN.moves>an(sel,"num_items",0)+1){out.append("CH_BLOCKED character");CN.stop=true;}
        else{++CN.moves;keys=CN.tap(n,"RIGHT");}
      }
    }else if(n>=CN.next && CN.upd(m,"update_stage_select")){
      local sel=ar(m,"sel_stage"),idx=an(sel,"index",-1),cnt=an(sel,"num_items",-1);
      if(idx>=0 && cnt>0)keys=idx!=cnt-1?CN.tap(n,"UP"):CN.tap(n,"Z",85);
    }
  }else if(label=="story_event"){
    local fight=ev.find("gouyoku")==0 && chapter(ev,an(CN.session(),"stage_number",-1))>0;
    local o=ar(ar(c,"battle_stage"),"obj"),p=ar(o,"player"),e=ar(o,"enemy");
    local live=fight && an(story,"scene_id",-1)==1 && an(e,"life_max")>1;
    if(fight){
      keys=story_frame(n);
      if(live && CN.fight_hp<0){CN.fight_hp=an(p,"life");out.append("CH_FIGHT begin st="+AE_TARGET+" emax="+an(e,"life_max")+" "+CN.summary());}
      if(live){
        // Every HP loss; the branch search (search.py) rewinds to before the first one.
        local life=an(p,"life");
        if(CN.life>=0 && life<CN.life){
          out.append("CH_HIT hp="+life+" was="+CN.life+" ehp="+an(e,"life")+" emax="+an(e,"life_max"));
          if(CN.nohit)CN.stop=true;
        }
        CN.life=life;
      }else CN.life=-1;
    }
    if(!live){
      if(CN.fight_hp>=0){
        out.append("CH_FIGHT end hp="+an(p,"life")+" ehp="+an(e,"life")+" emax="+an(e,"life_max")+" "+CN.summary());
        CN.fight_hp=-1;++CN.ends;
        if(an(p,"life")<=0 && CN.until>=0)CN.stop=true;
      }
      local notes=[];
      if(keys!=null)foreach(k in keys)if(typeof k=="string" && k.find("@")==0)notes.append(k);
      if(an(ar(c,"talk"),"state")==1)keys=n%12<2?["Z"]:[];
      else keys=CN.walk(n,ev,p);
      keys.extend(notes);
    }
  }else if(label=="superimpose"){
    keys=n%30<2?["X"]:null;
  }else if(label=="stage_result"){
    if(!CN.result){
      CN.result=true;
      local win=ar(ar(c,"stage_result"),"is_win");
      out.append("CH_RESULT win="+win+" "+CN.summary());
      // A lost challenge has no retry: the run is over.
      if(win!=true && CN.started)CN.stop=true;
    }
    keys=n%30<2?["Z"]:null;
  }else if(label=="ending"){
    if(CN.ending<0)CN.ending=n;
    keys=n-CN.ending>780 && an(ar(c,"ending"),"state")>=1?["ESC"]:(n%29<2?["Z"]:null);
  }
  if(CN.until>=0 && CN.limit>0 && n-CN.first>(CN.final?4*CN.limit:CN.limit) && !CN.stop){out.append("CH_STALL "+CN.summary());CN.stop=true;}
  foreach(note in CN.out)out.append(note);
  CN.out.clear();
  if(out.len()>0 || CN.stop){
    keys=keys==null?[]:clone keys;
    foreach(note in out)keys.append("@STAGE7 "+note);
    if(CN.stop)keys.append("@TH175REC_STOP");
  }
  return keys;
};
function frame(n){
  // An error (e.g. "AE2 checkpoint mismatch") becomes a note, so the log says what went wrong.
  try{return CN.frame.call(this,n);}
  catch(err){return ["@STAGE7 CH_ERROR "+err,"@TH175REC_STOP"];}
}
'''


def once(src, old, new):
    if src.count(old) != 1:
        raise ValueError('template anchor %r found %d times' % (old[:60], src.count(old)))
    return src.replace(old, new)


def build(role, difficulty, eps=0.0, seed=1234, until=-1, index=0, nohit=False, limit=0, cp=None):
    import late_practice as late
    from route import home
    stage = LAST[role]
    src = (TRAIN / f'campaign/{role}-{stage}.nut').read_text()
    template = late.adapt(src, role, stage, home)
    net = template[:template.index('local rd_trace=')] + (TRAIN / 'wide_features.nut').read_text() + '\n' + \
        template[template.index('local function legal_mask'):]
    net = once(net, 'local AE_DIFFICULTY="hard";', f'local AE_DIFFICULTY="{difficulty}";')
    net = once(net, 'local AE_ALLOWED=0;', 'local AE_ALLOWED=1;')
    net = re.sub(r'local AE_WIN="[^"]*";', 'local AE_WIN="-";', net, count=1)
    net = re.sub(r'local AE_NEXT="[^"]*";', 'local AE_NEXT="-";', net, count=1)
    net = re.sub(r'local AE_ENDING="[^"]*";', 'local AE_ENDING="-";', net, count=1)
    net = re.sub(r'local AE_LAST_STAGE=\d+;', 'local AE_LAST_STAGE=99;', net, count=1)
    mapping = stage_map(role)
    table = '{' + ','.join(f'["{k}"]={v}' for k, v in mapping.items()) + '}'
    hook = (
        f'local CH={{map={table},dflt={LAST[role]},fight=-1,seen=-1,\n'
        '  quiet={gouyoku_begin=1,gouyoku_interlude=1,gouyoku_interlude_okina=1,gouyoku_finalwin=1}};\n'
        'CH.who<-function(){\n'
        '    local s=ar(ar(::getroottable(),"lib"),"session_data"),list=ar(s,"stage_list"),k=an(s,"stage_number",-1),who=null;\n'
        '    if(list!=null && k>=0)try{who=list[k];}catch(err){}\n'
        '    if(typeof who!="string")who=ar(s,"enemy_select","-");\n'
        '    return typeof who=="string"?who:"-";\n'
        '};\n'
        'local function chapter(ev,native_stage){\n'
        '    if(typeof ev=="string" && ev.find("gouyoku")==0){\n'
        '        if(ev in CH.quiet || ev.find("_win")!=null || ev.find("_stage1")!=null)return 0;\n'
        '        local who=CH.who();\n'
        '        CH.fight=native_stage;\n'
        '        AE_TARGET=who in CH.map?CH.map[who]:CH.dflt;\n'
        '        return AE_TARGET;\n'
        '    }\n')
    net = once(net, 'local function chapter(ev,native_stage){\n', hook)
    net = once(net, 'if(st!=astage || ct!=acont){astage=st;',
               'if(st!=astage || ct!=acont || CH.fight!=CH.seen){CH.seen=CH.fight;astage=st;')
    if len(re.findall(r'^function frame\(n\)\{', net, re.M)) != 1:
        raise ValueError('expected one frame(n) in the template')
    net = re.sub(r'^function frame\(n\)\{', 'local function story_frame(n){', net, count=1, flags=re.M)
    net = once(net, 'local AE_SEED=1234;', f'local AE_SEED={seed};')
    net = once(net, 'local AE_EPSILON=0.0;', f'local AE_EPSILON={eps};')
    net = net.replace('@INDEX@', str(index))
    # Checkpoints come from printed metric rows (late_practice.checkpoint truncates to integers), and
    # items make HP fractional, so compare the measured values to within one point.
    net = once(net, '''       an(p,"life")!=AE_CHECKPOINT.hp || an(e,"life")!=AE_CHECKPOINT.ehp ||
       an(e,"life_max")!=AE_CHECKPOINT.emax || an(p,"water_pre_charge")!=AE_CHECKPOINT.water ||
       an(p,"dash_limit")!=AE_CHECKPOINT.energy)throw "AE2 checkpoint mismatch";''',
               '''       aa(an(p,"life")-AE_CHECKPOINT.hp)>=1 || aa(an(e,"life")-AE_CHECKPOINT.ehp)>=1 ||
       aa(an(e,"life_max")-AE_CHECKPOINT.emax)>=1 || aa(an(p,"water_pre_charge")-AE_CHECKPOINT.water)>=1 ||
       aa(an(p,"dash_limit")-AE_CHECKPOINT.energy)>=1)throw "AE2 checkpoint mismatch";''')
    # A mid-fight start keeps the checkpoint's phase: the fight is the one the hook just saw.
    net = once(net, 'astage=st;acont=ct;aphase=AE_CHECKPOINT.phase.tointeger();',
               'astage=st;acont=ct;aphase=AE_CHECKPOINT.phase.tointeger();CH.seen=CH.fight;')
    if cp:
        # Mid-fight start: the template checks this state at the first frame and takes the phase from it.
        net = once(net, 'local AE_CHECKPOINT={};', 'local AE_CHECKPOINT={' + ','.join(
            '[' + json.dumps(k) + ']=' + json.dumps(v) for k, v in cp.items()) + '};')
    return net + WRAPPER.replace('@DIFFINDEX@', str(DIFFICULTY[difficulty])).replace('@UNTIL@', str(until)).replace('@NOHIT@', 'true' if nohit else 'false').replace('@LIMIT@', str(limit))


def load(role):
    import torch
    import wide_net
    import duel_net
    folder = HERE / 'models' / role
    old = torch.load(folder / 'v2.pt', map_location='cpu', weights_only=True)
    info = torch.load(folder / 'train.pt', map_location='cpu', weights_only=True)
    teacher = wide_net.Network()
    teacher.load_state_dict(old['online'])
    model = duel_net.Dueling()
    model.load_state_dict(info['online'])
    assert wide_net.sha(model) == info['sha256'] and wide_net.sha(teacher) == old['sha256']
    primary = json.loads((folder / 'league.json').read_text())['wide']
    return dict(model=model, teacher=teacher, primary=primary, updates=info['updates'], sha256=info['sha256'])


def parse(lines):
    """Summarize the run from its stderr notes."""
    out = dict(events=[], fights=[], results=[], end=None, blocked=None, errors=[])
    for line in lines:
        if not line.startswith('stage7 sample CH_'):
            if 'error' in line.lower() or 'AE2 ' in line:
                out['errors'].append(line.strip()[:300])
            continue
        body = line[len('stage7 sample '):].strip()
        frame = int(body.rsplit(' frame ', 1)[1]) if ' frame ' in body else -1
        body = body.rsplit(' frame ', 1)[0]
        kind, _, rest = body.partition(' ')
        fields = dict(x.split('=', 1) for x in rest.split() if '=' in x)
        word = rest.split()[0] if rest else ''
        if kind == 'CH_EVENT':
            out['events'].append((frame, word, fields.get('stage_number'), fields.get('enemy'), fields.get('hp')))
        elif kind == 'CH_FIGHT':
            out['fights'].append((frame, word, fields))
        elif kind == 'CH_RESULT':
            out['results'].append((frame, fields))
        elif kind == 'CH_END':
            out['end'] = (frame, fields)
        elif kind == 'CH_BLOCKED':
            out['blocked'] = (frame, word)
    return out


def run(role, difficulty='hard', eps=0.0, seed=1234, frames=400000, tag=None, quiet=False):
    import torch
    torch.set_num_threads(1)
    import smoke_sample  # noqa: F401  (stubs torch.cuda.current_stream for the CPU)
    from smoke_sample import CPUPair
    from wide_net import Server
    tag = tag or f'{role}-{difficulty}-s{seed}-e{eps}'
    rundir = HERE / 'runs' / tag
    if rundir.exists():
        shutil.rmtree(rundir)
    (rundir / 'user').mkdir(parents=True)
    for name in ('save.dat', 'system.dat'):
        shutil.copyfile(saves(role) / name, rundir / 'user' / name)
    agent = rundir / 'agent.nut'
    agent.write_text(build(role, difficulty, eps, seed))
    doc = load(role)
    actor = CPUPair(1)
    sock = f'/tmp/challenge-{os.getpid()}-{tag}.sock'
    server = Server(sock, 1, actor)
    actor.configure(doc['teacher'], doc['primary'])
    server.begin(doc['model'])
    env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy', SDL_RENDER_DRIVER='software',
               TH175_NODRAW='1', AE_INFER_SOCKET=sock)
    for k in ('AE_OBSERVE', 'AE_FORK_AT', 'AE_SLOTS'):
        env.pop(k, None)
    cmd = ['fast/wide', 'mounts', 'lib/script/boot.nut', '--sdl', '--invoke-main', '--startup',
           '--user-data', str(rundir / 'user'), '--autoplay', str(agent), '--frames', str(frames),
           '--no-liquid-streams', '--record-input', str(rundir / 'input.txt')]
    t0 = time.monotonic()
    log = open(rundir / 'stderr.log', 'w')
    p = subprocess.Popen(cmd, cwd=TRAIN, env=env, stdin=subprocess.DEVNULL, stdout=open(rundir / 'stdout.log', 'w'),
                         stderr=subprocess.PIPE, text=True, errors='replace', start_new_session=True)
    lines = []

    def pump():
        for line in p.stderr:
            log.write(line)
            if line.startswith('stage7 sample CH_') or 'error' in line.lower():
                lines.append(line)
                if not quiet and line.startswith('stage7 sample CH_'):
                    print(tag, line.strip()[14:260], flush=True)
    th = threading.Thread(target=pump, daemon=True)
    th.start()
    code = p.wait()
    th.join(5)
    log.close()
    server.close()
    summary = parse(lines)
    summary.update(role=role, difficulty=difficulty, eps=eps, seed=seed, tag=tag, exit=code,
                   seconds=round(time.monotonic() - t0, 1), decisions=len(server.log[0]),
                   model=dict(primary=doc['primary'], updates=doc['updates'], sha256=doc['sha256']))
    (rundir / 'summary.json').write_text(json.dumps(summary, indent=1, ensure_ascii=False))
    return summary


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('role')
    ap.add_argument('--difficulty', default='hard', choices=sorted(DIFFICULTY))
    ap.add_argument('--eps', type=float, default=0.0)
    ap.add_argument('--seed', type=int, default=1234)
    ap.add_argument('--frames', type=int, default=400000)
    ap.add_argument('--tag')
    ap.add_argument('--build-only', type=Path)
    a = ap.parse_args()
    if a.build_only:
        a.build_only.write_text(build(a.role, a.difficulty, a.eps, a.seed))
        return
    s = run(a.role, a.difficulty, a.eps, a.seed, a.frames, a.tag)
    won = sum(1 for f in s['fights'] if f[1] == 'end' and f[2].get('hp', '0') not in ('0', '-1') and f[2].get('ehp') in ('0',))
    print(json.dumps(dict(tag=s['tag'], exit=s['exit'], seconds=s['seconds'], end=s['end'], blocked=s['blocked'],
                          fights=len([f for f in s['fights'] if f[1] == 'begin']), won=won,
                          errors=s['errors'][:5]), ensure_ascii=False))


if __name__ == '__main__':
    main()
