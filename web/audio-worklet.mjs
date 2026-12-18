// The game's sound output on the audio thread, fed by web/audio-output.mjs.
//
// Sound effects come mixed for each 60 Hz tick and play in arrival order from a short queue,
// so they stay in step with the picture; when the page's thread stops, they stop.
// Music plays here from decoded chunks the page sends ahead of time, the way the original
// streams BGM on its audio thread (audio_xa2): it goes on through a long frame on the page's
// thread. The game still steps every voice itself (what scripts read: position, loop count,
// spectrum), and this side follows its plays, stops, volumes and loop points; after frames the
// game could not catch up on, the music heard is ahead of the game's own position, as in the
// original, whose music keeps real time.
const CHUNK=4096;          // frames per music chunk (web/audio-output.mjs)
const AHEAD=96000;         // music the page keeps sent ahead of the play position (2 s)
const EFFECTS_MAX=9600;    // a tick arriving with 200 ms queued is dropped, as SDL's queue was capped
const EFFECTS_START=2400;  // after running dry, effects start again once three ticks are queued,
const EFFECTS_TRIM=3200;   // ... and the oldest beyond four ticks (what a long frame owed) are dropped
const FADE=64;             // frames faded in where effects start again
const SILENT=96000;        // no tick for 2 s: the page has stopped, so the music holds too

// The chunks a voice may still need: around its position, and the start of its loop.
// web/audio-output.mjs keeps the same rule for what it has sent.
function keep(v,index){
  const from=index*CHUNK,to=from+CHUNK;
  if(to>v.pos-CHUNK && from<v.pos+AHEAD+CHUNK)return true;
  return v.repeats!==1 && v.loopBegin<Math.min(v.total,v.loopEnd) && to>v.loopBegin && from<v.loopBegin+AHEAD+CHUNK;
}

class Output extends AudioWorkletProcessor {
  constructor(){
    super();
    this.effects=[];this.effectFrames=0;this.effectOffset=0;this.effectsOn=false;this.fade=0;
    // serial -> {pos, repeats, volume, loopBegin, loopEnd, total, last, chunks: Map(index -> interleaved stereo)}
    this.voices=new Map();
    // gain: the game's master volume; music and effectsLevel: the launcher's own levels.
    this.gain=1;this.music=1;this.effectsLevel=1;this.muted=false;this.held=false;this.quiet=0;this.quanta=0;
    this.stats={starved:0,dry:0,trimmed:0,dropped:0,low:Infinity};
    this.port.onmessage=({data})=>this.message(data);
  }
  message(m){
    switch(m.op){
    case 'batch':for(const op of m.ops)this.message(op);break;
    case 'effects':   // a tick's sound effects: pcm, or none for a silent tick
      this.quiet=0;
      if(this.effectFrames+m.frames<=EFFECTS_MAX){this.effects.push(m);this.effectFrames+=m.frames;}
      else ++this.stats.dropped;
      break;
    case 'play':
      this.voices.set(m.serial,{pos:m.pos??0,repeats:m.repeats,volume:m.volume,loopBegin:m.loopBegin,loopEnd:m.loopEnd,
        total:m.total,last:false,chunks:new Map()});
      break;
    case 'stop':this.voices.delete(m.serial);break;
    case 'volume':{const v=this.voices.get(m.serial);if(v)v.volume=m.volume;break;}
    case 'total':{const v=this.voices.get(m.serial);if(v)v.total=m.total;break;}
    case 'last':{const v=this.voices.get(m.serial);if(v)v.last=true;break;}
    case 'chunk':{const v=this.voices.get(m.serial);if(v && keep(v,m.index))v.chunks.set(m.index,m.pcm);break;}
    case 'gain':this.gain=m.gain;break;
    case 'levels':this.music=m.music;this.effectsLevel=m.effects;break;
    case 'muted':this.muted=m.muted;break;
    case 'hold':this.held=m.on;if(m.on)this.dropEffects();break;
    case 'reset':this.voices.clear();this.dropEffects();break;
    }
  }
  dropEffects(){this.effects=[];this.effectFrames=0;this.effectOffset=0;this.effectsOn=false;}
  // Leaves the oldest queued effects out, keeping `frames`.
  trim(frames){
    while(this.effectFrames>frames){
      const block=this.effects[0],left=block.frames-this.effectOffset,cut=Math.min(left,this.effectFrames-frames);
      this.effectFrames-=cut;this.stats.trimmed+=cut;
      if(cut===left){this.effects.shift();this.effectOffset=0;}else this.effectOffset+=cut;
    }
  }
  process(_inputs,outputs){
    const out=outputs[0],left=out[0],right=out[1]??out[0],n=left.length;
    left.fill(0);if(right!==left)right.fill(0);
    if(!this.held && this.quiet>=SILENT)this.dropEffects();
    if(this.held || this.quiet>=SILENT){this.report();return true;}
    this.quiet+=n;
    // Music, with the mixer's loop rule (tools/probe_audio.hpp Mixer::mix): at the end, a voice
    // with repeats 1 (or a loop start at or past the end) stops, others go to the loop start,
    // counting down repeats above 1. A chunk not here yet holds the voice where it is; one the
    // page will no longer send ends it.
    for(const [serial,v] of this.voices){
      for(let i=0;i<n;){
        const end=Math.min(v.total,v.loopEnd);
        if(v.pos>=end){
          if(v.repeats===1 || v.loopBegin>=end){this.voices.delete(serial);break;}
          if(v.repeats>1)v.repeats--;
          v.pos=v.loopBegin;continue;
        }
        const index=Math.floor(v.pos/CHUNK),chunk=v.chunks.get(index),at=v.pos-index*CHUNK;
        const count=chunk?Math.min(n-i,chunk.length/2-at,end-v.pos):0;
        if(count<=0){if(v.last)this.voices.delete(serial);else ++this.stats.starved;break;}
        if(!this.muted){
          const g=v.volume*this.music;
          for(let j=0;j<count;++j){left[i+j]+=chunk[2*(at+j)]*g;right[i+j]+=chunk[2*(at+j)+1]*g;}
        }
        v.pos+=count;i+=count;
      }
    }
    // Sound effects.
    if(!this.effectsOn && this.effectFrames>=EFFECTS_START){
      this.trim(EFFECTS_TRIM);this.effectsOn=true;this.fade=FADE;
    }
    if(this.effectsOn)this.stats.low=Math.min(this.stats.low,this.effectFrames);
    for(let i=0;this.effectsOn && i<n;){
      const block=this.effects[0];
      if(!block){this.effectsOn=false;++this.stats.dry;break;}
      const at=this.effectOffset,count=Math.min(n-i,block.frames-at),pcm=block.pcm;
      if(pcm)for(let j=0;j<count;++j){
        const g=(this.fade>0?1-this.fade--/FADE:1)*this.effectsLevel;
        left[i+j]+=pcm[2*(at+j)]*g;right[i+j]+=pcm[2*(at+j)+1]*g;
      }else this.fade=Math.max(0,this.fade-count);
      i+=count;this.effectOffset+=count;this.effectFrames-=count;
      if(this.effectOffset>=block.frames){this.effects.shift();this.effectOffset=0;}
    }
    // The mixer clamps the sum; the master volume applies after that (SDL's stream gain).
    for(let j=0;j<n;++j){
      left[j]=Math.max(-1,Math.min(1,left[j]))*this.gain;
      if(right!==left)right[j]=Math.max(-1,Math.min(1,right[j]))*this.gain;
    }
    this.report();
    return true;
  }
  // Every 24 quanta (64 ms at 48 kHz): where each voice is, and which chunks it lets go.
  report(){
    if(++this.quanta%24)return;
    const voices=[];
    for(const [serial,v] of this.voices){
      voices.push([serial,v.pos,v.repeats]);
      for(const index of v.chunks.keys())if(!keep(v,index))v.chunks.delete(index);
    }
    this.port.postMessage({op:'at',voices,queued:this.effectsOn?this.effectFrames:null,stats:this.stats});
  }
}
registerProcessor('th175-output',Output);
