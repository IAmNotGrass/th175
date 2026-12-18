// The page's half of the game's sound output; web/audio-worklet.mjs plays it on the audio thread.
// tools/probe_web_audio.hpp calls Module.th175Audio every 60 Hz tick with the tick's sound
// effects, then each BGM voice the game is playing and as much of its track as is decoded; the
// tick goes to the audio thread as one message, so a render quantum never falls between a
// play and its first chunk.
// The audio thread reports where each voice is; chunks of the track go out up to two seconds
// ahead of that, again after a loop, so music keeps playing through a long frame here.
// Without AudioWorklet, or at a rate other than the mixer's 48 kHz, the game keeps SDL's output
// (a ScriptProcessor on this thread).
const CHUNK=4096,AHEAD=96000;

// web/audio-worklet.mjs keep(): the chunks it holds on to.
function keep(t,pos,index){
  const from=index*CHUNK,to=from+CHUNK;
  if(to>pos-CHUNK && from<pos+AHEAD+CHUNK)return true;
  return t.repeats!==1 && t.loopBegin<Math.min(t.total,t.loopEnd) && to>t.loopBegin && from<t.loopBegin+AHEAD+CHUNK;
}

class AudioOutput {
  constructor(node){
    this.node=node;this.port=node.port;this.tracks=new Map();this.muted=false;this.ticks=0;this.batch=null;this.transfers=[];
    this.lowQueued=Infinity;this.stats={chunks:0};
    // The game's module, for the one-shot effects it plays through WebSfx (tools/entry_probe.cpp
    // web_effects): they hold, resume and are dropped with this output.
    this.module=null;
    this.port.onmessage=({data})=>{
      if(data.op!=='at')return;
      for(const [serial,pos,repeats] of data.voices){const t=this.tracks.get(serial);if(t){t.at=pos;t.repeats=repeats;}}
      if(data.queued!==null)this.lowQueued=Math.min(this.lowQueued,data.queued);
      Object.assign(this.stats,data.stats);
    };
  }
  send(message,transfer){
    if(!this.batch){this.port.postMessage(message,transfer??[]);return;}
    this.batch.push(message);if(transfer)this.transfers.push(...transfer);
  }
  // The effects queue's smallest level while playing since the last call, in ms (the launcher's
  // audio-health), or null.
  takeLowQueuedMs(){const low=this.lowQueued;this.lowQueued=Infinity;return Number.isFinite(low)?low/48:null;}
  effects(heap,ptr,frames,silent){
    if(silent){this.send({op:'effects',frames});return;}
    const pcm=heap.slice(ptr>>2,(ptr>>2)+2*frames);
    this.send({op:'effects',frames,pcm},[pcm.buffer]);
  }
  stop(serial){if(this.tracks.delete(serial))this.send({op:'stop',serial});}
  begin(muted){
    ++this.ticks;this.batch=[];this.transfers=[];muted=!!muted;
    if(muted!==this.muted){this.muted=muted;this.send({op:'muted',muted});}
  }
  // Where the audio thread is in this voice, or -1 before it has said.
  position(serial){return this.tracks.get(serial)?.at??-1;}
  track(heap,serial,ptr,decoded,complete,volume,loopBegin,loopEnd,repeats,gamePos){
    if(loopEnd<0)loopEnd=Infinity;
    let t=this.tracks.get(serial);
    if(!t){
      t={at:-1,repeats,loopBegin,loopEnd,total:Infinity,volume,sent:new Set(),ticks:0};this.tracks.set(serial,t);
      // After resync() a voice starts where the game has it; otherwise at the start, as before.
      this.send({op:'play',serial,repeats,volume,loopBegin,loopEnd,total:Infinity,...(this.resyncing?{pos:gamePos}:{})});
    }
    t.ticks=this.ticks;
    if(volume!==t.volume){t.volume=volume;this.send({op:'volume',serial,volume});}
    if(complete && t.total===Infinity){t.total=decoded;this.send({op:'total',serial,total:decoded});}
    const pos=t.at>=0?t.at:gamePos,end=Math.min(t.total,t.loopEnd);
    // Nothing to send until the audio thread moves or more is decoded.
    const plan=pos+','+decoded+','+t.total+','+t.repeats;
    if(plan===t.plan)return;
    t.plan=plan;
    for(const index of t.sent)if(!keep(t,pos,index))t.sent.delete(index);
    const base=ptr>>2;
    const send=(from,to)=>{
      for(let index=Math.floor(from/CHUNK);index*CHUNK<to;++index){
        if(t.sent.has(index))continue;
        const first=index*CHUNK,last=Math.min(first+CHUNK,decoded);
        if(last<=first || (last-first<CHUNK && !complete))return;   // not decoded yet
        const pcm=heap.slice(base+2*first,base+2*last);
        this.send({op:'chunk',serial,index,pcm},[pcm.buffer]);
        t.sent.add(index);++this.stats.chunks;
      }
    };
    send(pos,Math.min(pos+AHEAD,end));
    if(t.repeats!==1 && t.loopBegin<end && pos+AHEAD>end)send(t.loopBegin,t.loopBegin+(pos+AHEAD-end));
  }
  // Voices not reported this tick ended in the game: the audio thread plays what it has of them.
  end(){
    this.resyncing=false;
    for(const [serial,t] of this.tracks)if(t.ticks!==this.ticks){this.tracks.delete(serial);this.send({op:'last',serial});}
    const ops=this.batch,transfers=this.transfers;this.batch=null;this.transfers=[];
    if(ops?.length)this.port.postMessage({op:'batch',ops},transfers);
  }
  gain(value){this.send({op:'gain',gain:value});}
  // The launcher's music and effects levels (0-1); WebSfx effects get theirs from the launcher.
  levels(music,effects){this.send({op:'levels',music,effects});}
  attach(module){this.module=module;}
  hold(on){this.port.postMessage({op:'hold',on:!!on});this.module?._th175_sfx_hold?.(on?1:0);}
  // After ticks the game ran without output (a replay seeking or at another speed): the audio
  // thread drops what it plays, and the next tick starts each voice where the game has it.
  resync(){this.tracks.clear();this.port.postMessage({op:'reset'});this.module?._th175_sfx_clear?.();this.resyncing=true;}
  close(){
    this.port.postMessage({op:'reset'});
    try{this.module?._th175_sfx_clear?.();}catch{}
    try{this.node.disconnect();}catch{}
    this.port.onmessage=null;
  }
}

// Loads the worklet into the page's AudioContext; null keeps SDL's output.
export async function prepareAudio(context){
  try{
    if(!context?.audioWorklet || context.sampleRate!==48000)return null;
    await context.audioWorklet.addModule(new URL('./audio-worklet.mjs',import.meta.url).href);
    const node=new AudioWorkletNode(context,'th175-output',{numberOfInputs:0,numberOfOutputs:1,outputChannelCount:[2]});
    node.connect(context.destination);
    return new AudioOutput(node);
  }catch(error){
    console.warn('AUDIO_WORKLET unavailable, keeping SDL audio:',error);
    return null;
  }
}
