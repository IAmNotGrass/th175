// web/audio-output.mjs (the page) and web/audio-worklet.mjs (the audio thread) run together in
// Node, on one simulated clock: 128-frame render quanta, and 60 Hz game ticks as the browser
// loop runs them (at most four owed ticks per callback, the rest of a long frame lost). The game
// side stands in for Mixer::mix(800,true) and tools/probe_web_audio.hpp tick(). A BGM's samples
// carry their own frame number, so the output shows exactly which frames played.
//   node tools/test_audio_worklet.mjs
import assert from 'node:assert/strict';

let Processor=null,nextPort=null,thread=null;
globalThis.AudioWorkletProcessor=class{constructor(){this.port=nextPort;}};
globalThis.registerProcessor=(name,cls)=>{assert.equal(name,'th175-output');Processor=cls;};
await import('../web/audio-worklet.mjs');
function pair(){
  const make=()=>({queue:[],onmessage:null,deliver(){for(const data of this.queue.splice(0))this.onmessage?.({data});}});
  const a=make(),b=make();
  a.postMessage=data=>b.queue.push(structuredClone(data));
  b.postMessage=data=>a.queue.push(structuredClone(data));
  return [a,b];
}
globalThis.AudioWorkletNode=class{
  constructor(){const [page,worker]=pair();this.port=page;nextPort=worker;thread=new Processor();}
  connect(){}disconnect(){}
};
const {prepareAudio}=await import('../web/audio-output.mjs');
const context=rate=>({sampleRate:rate,audioWorklet:{addModule:async()=>{}},destination:{}});
assert.equal(await prepareAudio(context(44100)),null);   // SDL resamples; the worklet does not
const setup=()=>prepareAudio(context(48000));

const S=48000,SCALE=2**-24;   // BGM frame n plays as n * 2^-24 on the left, negated on the right

// One BGM voice as the mixer steps it, decoded as Mixer::mix and probe_web_audio::tick decode it,
// and each tick's effects.
class Game {
  constructor(output,{total=0,loopBegin=0,loopEnd=Infinity,repeats=1,effects=()=>0}={}){
    Object.assign(this,{output,total,loopBegin,loopEnd,repeats,effects});
    this.base=1600;this.heap=new Float32Array(this.base+2*total);this.ticks=0;
    for(let i=0;i<total;++i){this.heap[this.base+2*i]=i*SCALE;this.heap[this.base+2*i+1]=-i*SCALE;}
    this.voice=null;this.serial=0;this.decoded=0;this.complete=false;this.muted=false;
    this.time=-800;   // game time run so far, in frames of the clock
    this.stopped=[];
  }
  // Plays and stops come from the script during a tick: they go out with that tick.
  play(){
    if(this.voice)this.stopped.push(this.voice.serial);
    this.voice={serial:++this.serial,pos:0,repeats:this.repeats};this.decoded=0;this.complete=false;this.decode(4800);
  }
  stop(){if(this.voice){this.stopped.push(this.voice.serial);this.voice=null;}}
  decode(to){this.decoded=Math.min(this.total,Math.max(this.decoded,to));this.complete=this.decoded>=this.total;}
  tick(){
    for(let i=0;i<800;++i)this.heap[2*i]=this.heap[2*i+1]=this.effects(this.ticks,i);
    ++this.ticks;
    this.output.begin(this.muted);
    this.output.effects(this.heap,0,800,this.heap.subarray(0,1600).every(x=>x===0)?1:0);
    for(const serial of this.stopped.splice(0))this.output.stop(serial);
    const v=this.voice;
    if(v){
      this.decode(v.pos+800+4800);
      for(let left=800;left>0;){
        const end=Math.min(this.total,this.loopEnd);
        if(v.pos>=end){if(v.repeats===1 || this.loopBegin>=end){this.voice=null;break;}if(v.repeats>1)--v.repeats;v.pos=this.loopBegin;continue;}
        const n=Math.min(left,end-v.pos);v.pos+=n;left-=n;
      }
    }
    if(this.voice){
      const v=this.voice,at=this.output.position(v.serial),from=at>=0?at:v.pos;
      if(!this.complete)this.decode(Math.min(Math.max(this.decoded+1600,from+9600),from+96000));
      this.output.track(this.heap,v.serial,this.base*4,this.decoded,this.complete?1:0,1,this.loopBegin,
        this.loopEnd===Infinity?-1:this.loopEnd,v.repeats,v.pos);
    }
    this.output.end();
  }
}

// Runs the clock from `at` for `seconds`. The page's callbacks come every `every` frames except
// during stalls ([start, length], in frames).
function run(game,output,seconds,{at=0,stalls=[],every=800,each}={}){
  const left=[],right=[];let now=at;
  const stalled=t=>stalls.some(([s,n])=>t>=s && t<s+n);
  for(const end=at+seconds*S;now<end;now+=128){
    if(now%every<128 && !stalled(now)){
      if(now-game.time>4*800)game.time=now-4*800;
      output.port.deliver();
      while(now-game.time>=800){game.tick();game.time+=800;}
    }
    thread.port.deliver();
    const outs=[[new Float32Array(128),new Float32Array(128)]];
    thread.process([],outs);left.push(...outs[0][0]);right.push(...outs[0][1]);
    each?.();
  }
  return {left,right,now};
}
// The frames the mixer's loop rule plays, from 0.
function* sequence({total,loopBegin=0,loopEnd=Infinity,repeats=1}){
  const end=Math.min(total,loopEnd);
  for(let f=0,r=repeats;;){
    yield f;
    if(++f>=end){if(r===1 || loopBegin>=end)return;if(r>1)--r;f=loopBegin;}
  }
}
const frames=samples=>samples.map(x=>Math.round(x/SCALE));
function follows(got,track,label){
  const want=sequence(track);
  for(let i=0;i<got.length;++i){const w=want.next();assert.equal(got[i],w.done?0:w.value,label+' at output frame '+i);}
}

// 1. A looping BGM plays every frame in order through stalls of 0.1, 0.5 and 1.5 s on the page
//    (once two seconds are decoded ahead), while the audio thread keeps a bounded set of chunks.
{
  const output=await setup(),track={total:300000,loopBegin:30000,loopEnd:200000,repeats:0};
  const game=new Game(output,track);game.play();
  let most=0;
  const r=run(game,output,14,{stalls:[[3*S,4800],[5*S,24000],[8*S,72000]],
    each:()=>{for(const v of thread.voices.values())most=Math.max(most,v.chunks.size);}});
  follows(frames(r.left),track,'looping BGM');
  assert(r.right.every((x,i)=>x===-r.left[i]));
  assert.equal(thread.stats.starved,0);
  assert(most<=2*Math.ceil(96000/4096)+6,'chunks held: '+most);
  assert(game.ticks<14*60-60,'the long stalls lost game time');
}
// 2. A BGM that ends: the game's voice ends a little before the audio thread's, which plays it out.
{
  const output=await setup(),track={total:100000};
  const game=new Game(output,track);game.play();
  const r=run(game,output,3);
  assert.equal(game.voice,null);
  follows(frames(r.left),track,'ending BGM');
  assert.equal(thread.voices.size,0);
}
// 3. Stop, play again, pause (hold) and a page that stops for longer than two seconds.
{
  const output=await setup(),track={total:400000,loopBegin:1000,loopEnd:390000,repeats:0};
  const game=new Game(output,track);game.play();
  let r=run(game,output,1);
  const before=frames(r.left);follows(before,track,'before stop');
  game.stop();
  r=run(game,output,0.5,{at:r.now});
  assert(frames(r.left).slice(2048).every(x=>x===0));
  assert.equal(thread.voices.size,0);
  game.play();
  r=run(game,output,1,{at:r.now});
  follows(frames(r.left),track,'played again');
  const played=frames(r.left);
  output.hold(true);
  r=run(game,output,0.5,{at:r.now,stalls:[[r.now,0.5*S]]});
  assert(r.left.every(x=>x===0));
  output.hold(false);
  r=run(game,output,1,{at:r.now});
  follows([...played,...frames(r.left)],track,'after a pause');
  const resumed=[...played,...frames(r.left)];
  r=run(game,output,4,{at:r.now,stalls:[[r.now+S/2,3*S]]});
  const quiet=frames(r.left).filter(x=>x===0).length;
  assert(quiet>=0.9*S && quiet<=1.3*S,'silent after two seconds of no ticks: '+quiet);
  follows([...resumed,...frames(r.left).filter(x=>x!==0)],track,'after the page stopped');
}
// 4. Mute and master volume: the music keeps its place while muted.
{
  const output=await setup(),track={total:400000};
  const game=new Game(output,track);game.play();
  let r=run(game,output,1);const first=frames(r.left);
  game.muted=true;r=run(game,output,0.5,{at:r.now});
  assert(frames(r.left).slice(2048).every(x=>x===0));
  const mutedFrames=r.left.length;   // 188 quanta
  game.muted=false;output.gain(0.5);
  r=run(game,output,0.5,{at:r.now});
  const tail=r.left.slice(2048).map(x=>Math.round(x*2/SCALE));
  assert.equal(tail[0],first.length+mutedFrames+2048);
  for(let i=1;i<tail.length;++i)assert.equal(tail[i],tail[i-1]+1);
}
// 5. Effects: in order, never dry while the page keeps up (one tick a callback, or two at
//    30 Hz), and after a long frame the owed ticks are not played late: at most four ticks queue.
const value=(tick,i)=>(tick*800+i+1)*SCALE;
for(const every of [800,1600]){
  const output=await setup();
  const game=new Game(output,{effects:value});
  let most=0,r=run(game,output,3,{every,each:()=>{if(thread.effectsOn)most=Math.max(most,thread.effectFrames);}});
  assert.equal(thread.stats.dry,0);
  r=run(game,output,2,{at:r.now,every,stalls:[[r.now+S/2,0.2*S]],each:()=>{if(thread.effectsOn)most=Math.max(most,thread.effectFrames);}});
  assert.equal(thread.stats.dry,1);assert.equal(thread.stats.trimmed,0);
  assert(most<=3200+every,'effects queued: '+most);
  const got=frames(r.left);
  let last=0,fade=0;
  for(let i=0;i<got.length;++i){
    if(got[i]===0){fade=64;continue;}
    if(fade>0){--fade;continue;}
    assert(got[i]>last,'effects out of order at '+i);last=got[i];
  }
}
// More ticks at once than the browser loop ever owes (four) start with the newest four.
{
  const output=await setup(),game=new Game(output,{effects:value});
  for(let i=0;i<8;++i)game.tick();
  const r=run(game,output,0.2,{stalls:[[0,S]]});
  assert.equal(thread.stats.trimmed,4*800);
  const got=frames(r.left).filter(x=>x!==0);
  assert.equal(got.length,4*800-1);assert.equal(got[63],4*800+65);assert.equal(got.at(-1),8*800);
}
// 6. The launcher's levels (web/eagler-shell.mjs eaglerSetAudioLevels): the music and the effects
//    mixed here scale apart, under the game's master volume, and the music keeps its place.
{
  const output=await setup(),game=new Game(output,{total:400000});game.play();
  let r=run(game,output,1);
  output.levels(0.5,0);
  r=run(game,output,0.5,{at:r.now});
  const tail=r.left.slice(2048).map(x=>Math.round(x*2/SCALE));
  assert(tail[0]>S);
  for(let i=1;i<tail.length;++i)assert.equal(tail[i],tail[i-1]+1);
}
{
  const output=await setup(),game=new Game(output,{effects:()=>0.5});
  output.levels(0,0.5);output.gain(0.5);
  const r=run(game,output,1);
  assert(r.left.slice(-4096).every(x=>x===0.125));
}
// The one-shot effects the game plays through WebSfx (tools/entry_probe.cpp web_effects) hold,
// resume and are dropped with this output.
{
  const output=await setup(),calls=[];
  output.attach({_th175_sfx_hold:on=>calls.push('hold '+on),_th175_sfx_clear:()=>calls.push('clear')});
  output.hold(true);output.hold(false);output.resync();output.close();
  assert.deepEqual(calls,['hold 1','hold 0','clear','clear']);
}
console.log('audio worklet: looping through stalls, end of track, stop, pause, page stop, mute, volume, launcher levels, effects queue and WebSfx hold passed');
