// The game inside the eagler-touhou launcher (launcher/docs/GAME_ADAPTER_CONTRACT.md there):
// protocol eagler-touhou/1 to the parent page, the player's game.exe, data.cga and data.cgb
// as original-file resources, saves in /savesth175. The game itself starts as on the
// standalone page (shell.mjs): the packages are decrypted in a worker into /assets.
// In the launcher's replay workspace (options.replayViewer) it plays .rpy replays of the
// original (the replay mod's, notes/25) from the player's replay folder: each replay runs from
// the game's start in a fresh instance of the host, stepped by the launcher's replay player
// (local-replay.mjs, copied in by tools/build-eagler.mjs), which pauses, changes speed and seeks
// (backwards by starting the replay again and running ahead without drawing).
import createTh175 from './th175.mjs';
import {warmPngs} from './png-warmup.mjs';
import {prepareAudio} from './audio-output.mjs';
import {prepareShaderRuntime} from './shader-runtime.mjs';
import {launcherInput} from './launcher-input.mjs';

const game='th175',protocol='eagler-touhou/1',query=new URLSearchParams(location.search);
const epoch=Number(query.get('runtimeEpoch')),validEpoch=Number.isSafeInteger(epoch)&&epoch>0;
const saveRoot='/savesth175',saveFiles=['save.dat','system.dat'],originalNames=['game.exe','data.cga','data.cgb'];
const build=/*TH175_EAGLER_BUILD*/{version:'development',completeGame:true};
let canvas=document.querySelector('#canvas');
const loading=document.querySelector('#loading'),panel=document.querySelector('#error');
const originals=new Map(),input=launcherInput(key);
let core=null,launched=false,stopping=false,failed=false,firstFrame=false,suspended=false,music='none',options={},commands=Promise.resolve(),health=0;
let audioContext=null,compiledWasm=null,assetHashes=[],mountTable='',replayCore=null,localReplay=null,replayRate=1,gameFiles=null;

const emit=(event,fields={})=>parent.postMessage({protocol,game,epoch,...(event?{event}:{}),...fields},location.origin);
const sync=populate=>new Promise((resolve,reject)=>core.FS.syncfs(populate,error=>error?reject(error):resolve()));
function fatal(e){
  if(failed)return;failed=true;clearInterval(health);
  const message=e?.message||String(e);
  input.clear();
  try{core?._th175_pause(1);}catch{}
  try{localReplay?.close();replayCore?.th175Audio?.hold(true);}catch{}
  console.error('TH175 runtime failure',e);
  panel.textContent=message;loading.textContent='';
  emit('error',{error:message,stack:String(e?.stack||'').slice(0,32768)});
}

// Original files: the launcher hands each one over as a same-origin URL. They stay Blobs
// (outside the Wasm heap) until the worker decrypts them into /assets at launch.
async function resource(r){
  const name=/^\/(game\.exe|data\.cga|data\.cgb)$/i.exec(r?.path??'')?.[1]?.toLowerCase();
  if(!name)throw Error('Unsupported TH175 resource path: '+r?.path);
  const url=new URL(r.url,location.href);
  if(url.origin!==location.origin||!['http:','https:','blob:'].includes(url.protocol))throw Error('Invalid resource origin');
  const response=await fetch(url);if(!response.ok)throw Error('TH175 resource HTTP '+response.status);
  const blob=await response.blob(),expected=r.bytes??r.size;
  if(!blob.size||(expected!=null&&blob.size!==expected))throw Error('Invalid TH175 resource size: '+name);
  originals.set(name,new File([blob],name));
}
async function importOriginals(){
  core.FS.mkdirTree('/assets');const hashes=[];
  const worker=new Worker(new URL('./package-worker.mjs',import.meta.url),{type:'module'});
  try{
    core.th175Import=await new Promise((resolve,reject)=>{
      worker.onerror=event=>reject(Error(event.message||'TH175 package worker failed'));
      worker.onmessage=({data})=>{
        try{
          if(data.type==='batch'){
            const assets=core.th175Assets??=new Map();
            for(const row of data.entries){
              const path='/assets/'+row.hash;
              core.FS.writeFile(path,row.bytes,{canOwn:true});
              assets.set(parseInt(row.hash,16),row.bytes);
              hashes.push(row.hash);
            }
            worker.postMessage({type:'ack'});
          }else if(data.type==='progress'){
            loading.textContent='正在准备游戏数据… '+Math.floor(data.loadedBytes/data.totalBytes*100)+'%';
            emit('transfer',{mode:'runtime',loaded:data.loadedBytes,total:data.totalBytes});
          }
          else if(data.type==='done')resolve(data.result);
          else if(data.type==='error')reject(Error(data.error));
        }catch(error){reject(error);}
      };
      worker.postMessage({type:'import',files:originalNames.map(name=>originals.get(name))});
    });
  }finally{worker.terminate();}
  assetHashes=hashes.sort();mountTable=assetHashes.map(hash=>hash+'\t/assets/'+hash+'\n').join('');
  core.FS.writeFile('/mount.tsv',mountTable);
}
// One compile of th175.wasm for every instance (the game, and each replay run).
function instantiateWasm(imports,done){
  compiledWasm??=WebAssembly.compileStreaming(fetch(new URL('./th175.wasm',import.meta.url)));
  compiledWasm.then(module=>WebAssembly.instantiate(module,imports).then(instance=>done(instance,module)))
    .catch(error=>{compiledWasm=null;fatal(error);});
  return {};
}
async function createCore(target,printErr=line=>console.error(line)){
  let created=null;
  created=await createTh175({canvas:target,noInitialRun:true,SDL3:{audioContext},instantiateWasm,print:line=>console.log(line),printErr,
    onAbort:message=>{if(created)created.th175Status={...(created.th175Status||{}),phase:'failed',error:String(message)};}});
  return created;
}

// Keys the launcher forwards while it owns the focus reach SDL as the page's own keys do.
const keyNames={Space:' ',Enter:'Enter',Escape:'Escape',Backspace:'Backspace',Tab:'Tab',ShiftLeft:'Shift',ShiftRight:'Shift',ControlLeft:'Control',ControlRight:'Control',AltLeft:'Alt',AltRight:'Alt',ArrowUp:'ArrowUp',ArrowDown:'ArrowDown',ArrowLeft:'ArrowLeft',ArrowRight:'ArrowRight'};
function key(code,down){
  const name=keyNames[code]??(/^Key[A-Z]$/.test(code)?code.slice(3).toLowerCase():/^Digit[0-9]$/.test(code)?code.slice(5):code);
  window.dispatchEvent(new KeyboardEvent(down?'keydown':'keyup',{code,key:name,bubbles:true,cancelable:true}));
}

// save.dat, system.dat and replays in replay/ (the launcher's replay workspace).
const replayName=/^replay\/[a-zA-Z0-9_(). -]+\.(?:rpy|th175r)$/;
function userPath(value){
  if(typeof value!=='string'||value.includes('\\'))throw Error('Invalid save path');
  const path=value.replace(/^\/savesth175\//,'').replace(/^\//,'');
  if(!saveFiles.includes(path)&&!(replayName.test(path)&&!path.includes('..')&&path.length<=240))throw Error('Invalid save path');
  return path;
}
async function stop(status='success'){
  if(stopping||!launched)return;stopping=true;clearInterval(health);
  try{localReplay?.close();localReplay=null;closeReplayCore();core._th175_pause(1);input.clear();await sync(false);launched=false;emit('exit',{code:0,status});}
  finally{stopping=false;}
}
function watch(){
  let frames=0,last=performance.now(),gap=0,previous=last;
  const tick=time=>{gap=Math.max(gap,time-previous);previous=time;if(launched)requestAnimationFrame(tick);};
  requestAnimationFrame(tick);
  health=setInterval(()=>{
    const state=core.th175Status;if(!state)return;
    if(state.phase==='failed'){fatal(Error(state.error||'TH175 stopped'));return;}
    if(!firstFrame&&state.frames>=1){firstFrame=true;loading.textContent='';emit('first-frame');}
    if(state.phase==='stopped'){void stop().catch(fatal);return;}
    const now=performance.now(),seconds=(now-last)/1000;
    emit('frame-health',{fps:(state.frames-frames)/seconds,simulationFps:(state.frames-frames)/seconds,maxGapMs:gap});
    const audio=core.SDL3?.audioContext;
    emit('audio-health',{backend:core.th175Audio?'worklet':'script',minQueuedMs:core.th175Audio?.takeLowQueuedMs()??undefined,ready:!!audio,suspended:audio?.state!=='running',musicEnabled:music!=='none',outputLatencyMs:audio?.outputLatency!=null?audio.outputLatency*1000:undefined});
    frames=state.frames;last=now;gap=0;
    if(core.th175SaveDirty){core.th175SaveDirty=false;void sync(false).catch(error=>{core.th175SaveDirty=true;console.error('SAVE_SYNC_ERROR',error);});}
  },1000);
}

// ---- replays (the launcher's replay workspace)
// The replay mod's file (tools/recorder/replay.h): "TH175RPL", u32 format, then chunks (u32 tag,
// u32 length, payload) ending with END and the CRC-32 of everything before it.
const crcTable=Array.from({length:256},(_,n)=>{let c=n;for(let k=0;k<8;++k)c=c&1?0xedb88320^(c>>>1):c>>>1;return c>>>0;});
const crc32=(bytes,end)=>{let c=~0;for(let i=0;i<end;++i)c=crcTable[(c^bytes[i])&255]^(c>>>8);return ~c>>>0;};
function readReplay(bytes){
  const view=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength),text=new TextDecoder();
  if(bytes.length<12||text.decode(bytes.subarray(0,8))!=='TH175RPL')throw Error('不是东方刚欲异闻的录像文件');
  const format=view.getUint32(8,true);if(format<1||format>2)throw Error('不支持的录像格式版本 '+format);
  const replay={format,frames:0,flags:0,time:null,game:[],saves:[]};
  for(let at=12;;){
    if(at+8>bytes.length)throw Error('录像文件不完整');
    const tag=text.decode(bytes.subarray(at,at+4)),length=view.getUint32(at+4,true),start=at+8;
    if(length>bytes.length-start)throw Error('录像文件不完整');
    if(tag==='END '){
      if(length!==4||view.getUint32(start,true)!==crc32(bytes,at))throw Error('录像文件已损坏（校验不符）');
      if(start+4!==bytes.length)throw Error('录像文件末尾有多余数据');
      return replay;
    }
    let p=start;const end=start+length;
    const need=n=>{if(p+n>end)throw Error('录像 '+tag.trim()+' 块不完整');const q=p;p+=n;return q;};
    const u8=()=>bytes[need(1)],u16=()=>view.getUint16(need(2),true),u32=()=>view.getUint32(need(4),true);
    const str=()=>{const n=u16();return text.decode(bytes.subarray(need(n),p));};
    const hex=n=>Array.from(bytes.subarray(need(n),p),b=>b.toString(16).padStart(2,'0')).join('');
    if(tag==='INFO'){u32();u32();replay.frames=u32();replay.flags=u32();replay.time=Array.from({length:6},u16);}
    else if(tag==='GAME')for(let n=u32();n>0;--n){const name=str().toLowerCase(),size=Number(view.getBigUint64(need(8),true));replay.game.push({name,size,sha256:hex(32)});}
    else if(tag==='SAVE')for(let n=u32();n>0;--n){const name=str(),size=u32(),sha256=hex(32),embedded=u8()!==0,absent=size===0xffffffff;
      if(embedded&&!absent)need(size);replay.saves.push({name,absent,embedded});}
    at=end;
  }
}
const clock=frames=>{const t=Math.floor(frames/60);return Math.floor(t/60)+':'+String(t%60).padStart(2,'0');};
function describeReplay(path){
  const replay=readReplay(core.FS.readFile(saveRoot+'/'+userPath(path)));
  const t=replay.time,date=t&&t[0]?`${t[0]}/${String(t[1]).padStart(2,'0')}/${String(t[2]).padStart(2,'0')} ${String(t[3]).padStart(2,'0')}:${String(t[4]).padStart(2,'0')}`:undefined;
  // The format has no character, difficulty or score: the whole session is one entry.
  return {name:'',character:-1,difficulty:-1,...(date?{date}:{}),stages:[{id:1,label:'全程 '+clock(replay.frames),score:null,frames:replay.frames}]};
}
// As th175rec.exe checks before it starts: the same game files, and starting saves inside the file.
function hashOriginals(){
  return gameFiles??=new Promise((resolve,reject)=>{
    const worker=new Worker(new URL('./package-worker.mjs',import.meta.url),{type:'module'});
    worker.onerror=event=>{worker.terminate();reject(Error(event.message||'TH175 package worker failed'));};
    worker.onmessage=({data})=>{
      if(data.type==='described'){worker.terminate();resolve(data.files);}
      else if(data.type==='error'){worker.terminate();reject(Error(data.error));}
    };
    worker.postMessage({type:'describe',files:originalNames.map(name=>originals.get(name))});
  }).catch(error=>{gameFiles=null;throw error;});
}
async function checkReplay(replay){
  if(!replay.frames)throw Error('录像没有记录任何帧');
  for(const save of replay.saves)if(!save.absent&&!save.embedded)throw Error('录像没有附带起始存档（'+save.name+'），不能在这里播放');
  const local=new Map((await hashOriginals()).map(file=>[file.name,file]));
  for(const want of replay.game){
    const have=local.get(want.name);
    if(have&&(have.size!==want.size||have.sha256!==want.sha256))throw Error('这份录像来自另一版本的游戏（'+want.name+' 不同）');
  }
}
// A replay runs in its own instance of the host on a fresh canvas, from the game's start.
// SDL3's Emscripten mouse code adds listeners to the document that SDL_Quit leaves in place;
// each would keep a finished instance (its whole Wasm memory) alive. The window and document
// listeners an instance adds while it runs go with it.
let listenerOwner=null;
for(const target of [window,document]){
  const add=target.addEventListener;
  target.addEventListener=function(type,listener,options){listenerOwner?.push([this,type,listener,options]);return add.call(this,type,listener,options);};
}
function asOwner(list,run){const outer=listenerOwner;listenerOwner=list;try{return run();}finally{listenerOwner=outer;}}
// AUDIO-07: the one-shot effects the game plays through eagler-touhou's WebSfx (tools/entry_probe.cpp
// web_effects) go out on Module.SDL3.audioContext, as in the other ports: the worklet's context
// (createCore), perhaps the launcher's shared one. They hold and are dropped with the worklet's output.
let audioLevels={music:1,effects:1};
function connectAudio(module){
  const output=module.th175Audio;if(!output)return;
  output.attach(module);output.levels(audioLevels.music,audioLevels.effects);
}
function closeReplayCore(){
  const previous=replayCore;if(!previous)return;
  replayCore=null;delete window.th175ReplayModule;
  try{asOwner(previous.th175Listeners,()=>previous._th175_replay_close());}catch(error){console.error(error);}
  for(const [target,type,listener,options] of previous.th175Listeners)target.removeEventListener(type,listener,options);
  previous.th175Listeners.length=0;
  try{previous.th175Audio?.close();}catch{}
  try{previous.th175Canvas.getContext('webgl2')?.getExtension('WEBGL_lose_context')?.loseContext();}catch{}
}
async function startReplayCore(bytes){
  closeReplayCore();
  const fresh=canvas.cloneNode(false);canvas.replaceWith(fresh);canvas=fresh;
  fresh.addEventListener('webglcontextlost',event=>{event.preventDefault();if(event.target===canvas&&replayCore)fatal(Error('WebGL context lost; restart the game.'));});
  let error='';
  const listeners=[];listenerOwner=listeners;
  let next;
  try{next=await createCore(fresh,line=>{console.error(line);if(/^(REPLAY_ERROR|WEB_FRAME_ERROR)/.test(line))error=line;});}
  finally{listenerOwner=null;}
  next.th175Canvas=fresh;next.th175Assets=core.th175Assets;next.th175Listeners=listeners;
  next.FS.mkdirTree('/assets');
  for(const hash of assetHashes)next.FS.writeFile('/assets/'+hash,core.th175Assets.get(parseInt(hash,16)),{canOwn:true});
  next.FS.writeFile('/mount.tsv',mountTable);
  await prepareShaderRuntime(next);
  next.th175Audio=await prepareAudio(audioContext);next.th175Audio?.hold(true);connectAudio(next);
  next._th175_mute_bgm(music==='none'?1:0);
  next.FS.mkdirTree('/replay-data');next.FS.writeFile('/replay.rpy',bytes);
  asOwner(listeners,()=>next.callMain(['/mount.tsv','lib/script/boot.nut','--sdl','--invoke-main','--show-window','--play','/replay.rpy','--shader-map','/shaders.tsv','--user-data','/replay-data']));
  if(!next._th175_replay_hold()){
    replayCore=next;closeReplayCore();
    throw Error('录像无法开始播放'+(error?'：'+error:''));
  }
  replayCore=next;window.th175ReplayModule=next;   // for development, as window.th175Module
}
// The replay workspace imports, renames and deletes replays while it runs; the game itself
// does not run there (each replay has its own instance and saves), so only saves stay locked.
const replayFileInViewer=path=>!!options.replayViewer&&path.startsWith('replay/');
async function replayPlayer(){
  if(localReplay)return localReplay;
  const {createLocalReplay}=await import('./local-replay.mjs');
  // Sound plays only at normal speed; after ticks without it the output starts each voice
  // again where the game has it.
  let audioOn=false,missed=false,opened=null;
  localReplay=createLocalReplay({
    inspect:async path=>describeReplay(path),
    async open(path){
      // A restart (seeking back) opens the same path again, which may have been renamed or
      // deleted in the meantime.
      const file=saveRoot+'/'+userPath(path);
      const bytes=core.FS.analyzePath(file).exists||opened?.path!==path?core.FS.readFile(file):opened.bytes;
      opened={path,bytes};
      await checkReplay(readReplay(bytes));
      audioOn=missed=false;
      await startReplayCore(bytes);
    },
    // A rename or move in the workspace while this replay plays: it keeps playing from memory.
    relocate(from,to){if(opened?.path===from)opened={path:to,bytes:opened.bytes};},
    step(render){
      if(!replayCore)return false;
      if(!audioOn)missed=true;
      const current=replayCore;
      return asOwner(current.th175Listeners,()=>current._th175_replay_step(render?1:0,audioOn?1:0))===1;
    },
    state(){
      const c=replayCore;
      return c?{frame:c._th175_replay_frame(),total:c._th175_replay_total(),ended:!!c._th175_replay_ended(),stage:1,startStage:1}
        :{frame:0,total:0,ended:true,stage:1,startStage:1};
    },
    stopLoop(){},
    audioState({paused,hidden,seeking,ended}){
      const on=!paused&&!hidden&&!seeking&&!ended&&replayRate===1,output=replayCore?.th175Audio;
      if(on!==audioOn){
        if(on&&missed){output?.resync();missed=false;}
        output?.hold(!on);audioOn=on;
      }
      return true;
    },
    onState:playback=>emit('runtime-info',{playback}),
    onError:fatal,
  });
  return localReplay;
}

function handleInput(m){
  const active=launched&&!stopping&&!failed&&!suspended&&!document.hidden&&!options.replayViewer;
  switch(m.command){
  case 'keyboard':if(active)input.keyboard(m.code,m.down===true);break;
  case 'keyboard-clear':input.clearKeyboard();break;
  case 'touch-cancel':input.cancelTouch();break;
  case 'touch-controls':if(active&&options.touchEnabled!==false)input.controls(m);break;
  case 'direct-touch':if(active&&options.touchEnabled!==false)input.direct(m);break;
  default:return false;
  }
  return true;
}
// Only unacknowledged input can skip the async resource/save command queue.
if(validEpoch&&parent!==window)window.__eaglerDirectInputBridge=Object.freeze({
  schema:'eagler-touhou/direct-input/1',protocol,game,epoch,origin:location.origin,
  submit(m){
    if(m?.protocol!==protocol||m.game!==game||m.epoch!==epoch||m.request!=null||!launched)return false;
    return handleInput(m);
  },
});

async function command(m){
  if(handleInput(m))return {};
  switch(m.command){
  case 'configure':
    if(launched)throw Error('Cannot configure a running game');
    if(!['ogg','none'].includes(m.music))throw Error('Unsupported TH175 music mode');
    music=m.music;options={...(m.options||{})};
    input.controls({touchSensitivity:options.touchSensitivity});
    for(const r of [...(m.sharedResources||[]),...(m.runtimeResources||[]),...(m.resources||[])])await resource(r);
    return {};
  case 'resources':for(const r of m.resources||[])await resource(r);return {};
  case 'launch':{
    if(launched)return {};
    const missing=originalNames.filter(name=>!originals.has(name));
    if(missing.length)throw Error('TH175 original files are missing: '+missing.join(', '));
    loading.textContent='正在准备游戏数据…';await importOriginals();
    if(options.replayViewer){
      // The replay workspace: nothing runs until a replay is opened (playback "open").
      loading.textContent='';launched=true;firstFrame=true;
      emit('runtime-info',{renderer:'SDL3 / WebGL2 / C++',architecture:'wasm32-webgl2',...build});
      emit('first-frame');return {};
    }
    loading.textContent='正在准备图形编译器…';await prepareShaderRuntime(core);
    core._th175_mute_bgm(music==='none'?1:0);core._th175_pause(0);
    loading.textContent='正在启动…';canvas.focus();
    const args=['/mount.tsv','lib/script/boot.nut','--sdl','--invoke-main','--show-window','--frames','4294967295','--shader-map','/shaders.tsv','--user-data',saveRoot];
    // Development: with localStorage "th175.recordInput" set to "1", the session writes the keys
    // the game reads to /record/input.txt (the format of tools/run_recorder.py --input) and keeps
    // the saves it started from in /record/saves, so it can be played on the original.
    if(localStorage.getItem('th175.recordInput')==='1'){
      core.FS.mkdirTree('/record/saves');
      for(const name of saveFiles){const path=saveRoot+'/'+name;if(core.FS.analyzePath(path).exists)core.FS.writeFile('/record/saves/'+name,core.FS.readFile(path));}
      args.push('--record-input','/record/input.txt');
    }
    // Development: localStorage "th175.playReplay" holding a .rpy or .th175r (base64) plays it instead,
    // to its last frame, with the starting saves it carries (as the standalone page's --play).
    const replay=localStorage.getItem('th175.playReplay');
    if(replay){core.FS.writeFile('/replay.th175r',Uint8Array.from(atob(replay),c=>c.charCodeAt(0)));args.splice(args.indexOf('--frames'),2,'--play','/replay.th175r');}
    warmPngs(core);
    core.callMain(args);
    if(!core.th175Status)throw Error('TH175 did not enter its frame loop');
    launched=true;firstFrame=false;
    emit('runtime-info',{renderer:'SDL3 / WebGL2 / C++',architecture:'wasm32-webgl2',...build});
    watch();return {};
  }
  case 'playback':{
    if(m.action!=='inspect'&&(!launched||!options.replayViewer))throw Error('Open the shared Replay workspace first');
    const player=await replayPlayer();
    // Sound follows the speed (see replayPlayer); the player checks the value itself.
    if(m.action==='rate'&&[0,.5,1,2,4,8].includes(m.value))replayRate=m.value;
    if(m.action==='open')replayRate=1;
    return player.command(m);
  }
  case 'exit':await stop();return {};
  case 'sync':if(launched)await sync(false);return {};
  case 'list':{
    const files=[];
    for(const name of saveFiles){const path=saveRoot+'/'+name;if(core.FS.analyzePath(path).exists)files.push({path:name,size:core.FS.stat(path).size});}
    if(core.FS.analyzePath(saveRoot+'/replay').exists)for(const name of core.FS.readdir(saveRoot+'/replay')){
      const path='replay/'+name;try{userPath(path);}catch{continue;}
      const stat=core.FS.stat(saveRoot+'/'+path);if(core.FS.isFile(stat.mode))files.push({path,size:stat.size,modifiedAt:stat.mtime?.getTime()});
    }
    return {files};
  }
  case 'read':return {bytes:Array.from(core.FS.readFile(saveRoot+'/'+userPath(m.path)))};
  case 'write':{
    const path=userPath(m.path),bytes=new Uint8Array(m.bytes||[]);
    if(launched&&!replayFileInViewer(path))throw Error('Exit the game before importing saves');
    if(!bytes.length||bytes.length>(path.startsWith('replay/')?64:16)*1024*1024)throw Error('Invalid save size');
    if(path.startsWith('replay/')){readReplay(bytes);core.FS.mkdirTree(saveRoot+'/replay');}
    core.FS.writeFile(saveRoot+'/'+path,bytes);await sync(false);return {};
  }
  case 'remove':{
    const path=userPath(m.path);
    if(launched&&!replayFileInViewer(path))throw Error('Exit the game before removing saves');
    core.FS.unlink(saveRoot+'/'+path);await sync(false);return {};
  }
  default:throw Error('Unsupported Runtime command');
}}
window.addEventListener('message',event=>{
  const m=event.data;
  if(event.source!==parent||event.origin!==location.origin||m?.protocol!==protocol||m.game!==game||!validEpoch||m.epoch!==epoch||typeof m.command!=='string')return;
  commands=commands.then(async()=>{
    if(await initialized===false)return;
    try{const result=await command(m);if(typeof m.request==='string')emit(undefined,{request:m.request,ok:true,...result});}
    catch(e){if(typeof m.request==='string')emit(undefined,{request:m.request,ok:false,error:String(e?.message||e)});else fatal(e);}
  }).catch(fatal);
});
window.addEventListener('blur',input.clear);
window.addEventListener('pagehide',event=>{if(!event.persisted){core?.th175Audio?.close();replayCore?.th175Audio?.close();}suspended=true;input.clear();try{core?._th175_pause(1);}catch{}if(core)void sync(false).catch(()=>{});});
window.addEventListener('pageshow',event=>{
  if(!event.persisted||!suspended)return;
  suspended=false;
  if(launched&&!failed&&!stopping)core._th175_pause(0);
});
document.addEventListener('visibilitychange',()=>{if(document.hidden)input.clear();const audio=core?.SDL3?.audioContext;if(!audio)return;void (document.hidden?audio.suspend():audio.resume()).catch(()=>{});});
for(const type of ['pointerdown','keydown'])window.addEventListener(type,()=>{canvas.focus();void core?.SDL3?.audioContext?.resume().catch(()=>{});},{capture:true});
canvas.addEventListener('webglcontextlost',event=>{event.preventDefault();if(event.target===canvas)fatal(Error('WebGL context lost; restart the game.'));});
const initialized=(async()=>{
  if(!validEpoch||parent===window)throw Error('Launch TH175 through eagler-touhou');
  audioContext=parent.__touhouAudioContext??new AudioContext({sampleRate:48000});
  core=await createCore(canvas);
  window.th175Module=core;core.th175Audio=await prepareAudio(audioContext);connectAudio(core);
  // The launcher's music and effects levels (eagler-touhou launcher/app/services/runtime-audio-mix.ts
  // reads Module): the worklet applies them to the music and the effects it mixes; WebSfx effects
  // go through the launcher's own effects gain.
  core.eaglerSetAudioLevels=(music,effects)=>{
    audioLevels={music,effects};
    for(const module of [core,replayCore])module?.th175Audio?.levels(music,effects);
  };
  window.Module=core;
  core.FS.mkdirTree(saveRoot);core.FS.mount(core.IDBFS,{},saveRoot);await sync(true);
  emit('ready',{saveRoot});
})().catch(e=>{fatal(e);return false;});
