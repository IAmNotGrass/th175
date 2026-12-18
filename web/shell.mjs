import createTh175 from './th175.mjs';
import {warmPngs} from './png-warmup.mjs';
import {prepareAudio} from './audio-output.mjs';
import {prepareShaderRuntime} from './shader-runtime.mjs';
import {mountTouchPad} from './touch-pad.mjs';
const canvas=document.querySelector('#canvas'),button=document.querySelector('#start'),status=document.querySelector('#status');
const configureOracle=typeof window.th175ConfigureOracle==='function'?window.th175ConfigureOracle:null;
let core,loading=false,saving=false,failed=false,playing=null,replayError='';
// A replay of the replay mod (.rpy or .th175r, notes/25): the chunks this page reads are INFO
// (frames) and GAME (the game.exe, data.cga, data.cgb it was recorded with). The host
// checks the rest when it loads it (probe_replay.hpp).
function readReplay(bytes){
  const view=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength),text=new TextDecoder();
  if(bytes.length<12||text.decode(bytes.subarray(0,8))!=='TH175RPL')throw Error('不是本游戏的录像文件（.rpy 或 .th175r）');
  const format=view.getUint32(8,true);if(format!==1&&format!==2)throw Error('不支持的录像格式版本 '+format);
  const replay={frames:0,game:[]};
  try{
    for(let at=12;at+8<=bytes.length;){
      const tag=text.decode(bytes.subarray(at,at+4)),size=view.getUint32(at+4,true),body=at+8;
      if(size>bytes.length-body)throw RangeError();
      if(tag==='END ')break;
      if(tag==='INFO')replay.frames=view.getUint32(body+8,true);
      if(tag==='GAME')for(let i=0,count=view.getUint32(body,true),p=body+4;i<count;i++){
        const length=view.getUint16(p,true),name=text.decode(bytes.subarray(p+2,p+2+length));p+=2+length;
        const fileSize=Number(view.getBigUint64(p,true)),sha256=Array.from(bytes.subarray(p+8,p+40),n=>n.toString(16).padStart(2,'0')).join('');p+=40;
        if(p>body+size||sha256.length!==64)throw RangeError();
        replay.game.push({name,size:fileSize,sha256});
      }
      at=body+size;
    }
  }catch(error){if(error instanceof RangeError)throw Error('录像文件不完整或已损坏');throw error;}
  return replay;
}
// Why the replay cannot be played on these game files (null when it can), as th175rec.exe
// and run_entry_probe.py --play check: same name, size and SHA-256 for each file it lists.
function versionProblem(replay,game){
  for(const want of replay.game){
    const have=game.find(row=>row.name===want.name.toLowerCase());
    if(!have)return '缺少 '+want.name;
    if(have.size!==want.size)return `${want.name} 是 ${have.size} 字节，录像的是 ${want.size} 字节`;
    if(have.sha256!==want.sha256)return `${want.name} 不是录像用的版本（SHA-256 ${have.sha256.slice(0,16)}…，录像的是 ${want.sha256.slice(0,16)}…）`;
  }
  return null;
}
// One request to the package worker, answered by a message of type `done`.
async function askPackageWorker(message,done){
  const worker=new Worker(new URL('./package-worker.mjs',import.meta.url),{type:'module'});
  try{
    return await new Promise((resolve,reject)=>{
      worker.onerror=event=>reject(Error(event.message||'版本核对 Worker 失败'));
      worker.onmessage=({data})=>{
        if(data.type==='progress')status.textContent='核对游戏版本 '+Math.floor(data.loadedBytes/data.totalBytes*100)+'%';
        else if(data.type===done)resolve(data);
        else if(data.type==='error')reject(Error(data.error));
      };
      worker.postMessage(message);
    });
  }finally{worker.terminate();}
}
const describeSelectedPackages=async files=>(await askPackageWorker({type:'describe',files:Array.from(files)},'described')).files;
// The original's pixel shaders as DXVK made them, in their WebGL 2 versions
// (th175-shaders.json from tools/dxvk_shaders.py, notes/30 "网页的画面"): with them the
// pictures are the original's frame by frame. Each is keyed as the host's shader map is and
// names the SHA-256 of the .fx it was made from; it is used only on that .fx.
const bundleSchema='th175/dxvk-shaders-webgl/1';
function readShaderBundle(text){
  let bundle;try{bundle=JSON.parse(text);}catch{throw Error('原版着色器文件不是 JSON');}
  const plain=value=>typeof value==='string'&&value.length>0&&value.length<256&&!/[\t\n\r]/.test(value);
  if(bundle?.schema!==bundleSchema||!Array.isArray(bundle.shaders)||!bundle.shaders.length||bundle.shaders.length>256)throw Error('原版着色器文件格式不对（要 '+bundleSchema+'）');
  for(const shader of bundle.shaders){
    if(!plain(shader?.path)||!/^[a-f0-9]{8}$/.test(shader.hash)||!plain(shader.entry)||!plain(shader.profile)||!/^[a-f0-9]{64}$/.test(shader.sourceSha256)
      ||typeof shader.glsl!=='string'||!shader.glsl.startsWith('#version 300 es\n')||shader.glsl.length>1<<20)throw Error('原版着色器文件格式不对：'+(plain(shader?.path)?shader.path:'条目无效'));
  }
  return bundle.shaders;
}
// The same check on prepared local assets, which are already in the file system.
async function mountedShaderProblem(shaders){
  for(const shader of shaders){
    let bytes;try{bytes=core.FS.readFile('/assets/'+shader.hash);}catch{return '游戏里没有 '+shader.path;}
    const digest=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes)),n=>n.toString(16).padStart(2,'0')).join('');
    if(digest!==shader.sourceSha256)return shader.path+' 与生成着色器时的不同';
  }
  return null;
}
// Into the file system and a second --shader-map, whose rows replace the page's own translations.
function installShaders(shaders,args){
  core.FS.mkdirTree('/original-shaders');
  shaders.forEach((shader,i)=>core.FS.writeFile('/original-shaders/'+i+'.frag',shader.glsl));
  core.FS.writeFile('/original-shaders.tsv',shaders.map((shader,i)=>`${shader.hash}\t${shader.entry}\t${shader.profile}\t/original-shaders/${i}.frag\n`).join(''));
  args.push('--shader-map','/original-shaders.tsv');
}
const sync=populate=>new Promise((resolve,reject)=>core.FS.syncfs(populate,error=>error?reject(error):resolve()));
async function loadAssets(){
  const response=await fetch('./assets.json');if(!response.ok)throw Error('本机游戏资源清单未准备');
  const manifest=await response.json();if(manifest.schema!=='th175/private-browser-assets/1')throw Error('资源清单格式不符');
  let cursor=0,loaded=0;
  await Promise.all(Array.from({length:6},async()=>{while(cursor<manifest.files.length){
    const file=manifest.files[cursor++];if(!/^\/(?:assets|shaders)\/[a-f0-9]{8}(?:\.frag)?$|^\/(?:mount|shaders)\.tsv$/.test(file.path))throw Error('资源路径无效');
    const response=await fetch(file.url);if(!response.ok)throw Error('无法读取本机资源 '+response.status);
    const bytes=new Uint8Array(await response.arrayBuffer());if(bytes.length!==file.bytes)throw Error('资源大小不符');
    const hash=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes)),n=>n.toString(16).padStart(2,'0')).join('');
    if(hash!==file.sha256)throw Error('资源校验失败');
    core.FS.mkdirTree(file.path.slice(0,file.path.lastIndexOf('/'))||'/');core.FS.writeFile(file.path,bytes,{canOwn:true});
    loaded+=bytes.length;status.textContent='准备资源 '+Math.floor(loaded/manifest.totalBytes*100)+'%';
  }}));
}
async function loadSelectedPackages(files){
  core.FS.mkdirTree('/assets');const hashes=[];
  const worker=new Worker(new URL('./package-worker.mjs',import.meta.url),{type:'module'});
  try{
    core.th175Import=await new Promise((resolve,reject)=>{
      worker.onerror=event=>reject(Error(event.message||'资源导入 Worker 失败'));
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
          }else if(data.type==='progress')status.textContent='导入原版资源 '+Math.floor(data.loadedBytes/data.totalBytes*100)+'%';
          else if(data.type==='done')resolve(data.result);
          else if(data.type==='error')reject(Error(data.error));
        }catch(error){reject(error);}
      };
      status.textContent='正在检查三个原版资源包…';
      worker.postMessage({type:'import',files:Array.from(files)});
    });
  }finally{worker.terminate();}
  core.FS.writeFile('/mount.tsv',hashes.sort().map(hash=>hash+'\t/assets/'+hash+'\n').join(''));
  console.log('LOCAL_PACKAGE_IMPORT '+JSON.stringify(core.th175Import));
  status.textContent='正在准备图形编译器…';await prepareShaderRuntime(core);
}
const picker=document.querySelector('#packages'),replayPicker=document.querySelector('#replay'),shaderPicker=document.querySelector('#shaders');
const pickers=[picker,replayPicker,shaderPicker];
let shaderNote='';
const configuration=await (await fetch('./runtime-config.json')).json();
if(!configuration.localAssets){status.textContent='请选择三个原版文件';button.disabled=true;}
const chosen=()=>{
  const replay=replayPicker.files.length>0;button.textContent=replay?'播放录像':'打开标题';
  button.disabled=!configuration.localAssets&&picker.files.length!==3;
  status.textContent=(picker.files.length?'已选择 '+picker.files.length+' 个原版文件':'使用本机准备的游戏资源')+(replay?'，录像 '+replayPicker.files[0].name:'')+(shaderPicker.files.length?'，原版着色器':'')+(button.disabled?'':'，点击'+button.textContent+'开始');
};
for(const element of pickers)element.addEventListener('change',chosen);
button.addEventListener('click',async()=>{
  if(loading || core)return;loading=true;button.disabled=true;for(const element of pickers)element.disabled=true;
  try{
    const audioContext=new AudioContext({sampleRate:48000});await audioContext.resume();
    let replayBytes=null,shaders=null;
    if(shaderPicker.files.length){
      shaders=readShaderBundle(await shaderPicker.files[0].text());
      if(picker.files.length){
        status.textContent='核对原版着色器…';
        const {problem}=await askPackageWorker({type:'check-shaders',files:Array.from(picker.files),shaders:shaders.map(({path,hash,sourceSha256})=>({path,hash,sourceSha256}))},'checked-shaders');
        if(problem)throw Error('原版着色器不能用在这份游戏上：'+problem);
      }
    }
    if(replayPicker.files.length){
      replayBytes=new Uint8Array(await replayPicker.files[0].arrayBuffer());playing=readReplay(replayBytes);
      // Prepared local assets carry the game files they were extracted from (build_web_probe.py).
      const game=picker.files.length?await describeSelectedPackages(picker.files):configuration.game;
      if(!game)throw Error('本机资源没有记下游戏版本，无法核对录像');
      const problem=versionProblem(playing,game);if(problem)throw Error('录像不能在这份游戏上播放：'+problem);
    }
    const options={canvas,noInitialRun:true,SDL3:{audioContext},print:line=>console.log(line),printErr:line=>{console.error(line);if(/^REPLAY_ERROR /.test(line))replayError=line.slice(13).replace(/^\/replay\.th175r: /,'');},onAbort:message=>{if(core)core.th175Status={...(core.th175Status||{}),phase:'failed',error:String(message)};status.textContent='运行停止：'+message;}};
    if(new URL(location.href).searchParams.has('traceImports'))options.instantiateWasm=(imports,receive)=>{
      for(const table of Object.values(imports))for(const [name,fn] of Object.entries(table))if(typeof fn==='function')table[name]=(...args)=>{try{return fn(...args);}catch(error){if(error!=='unwind')console.error('WASM_IMPORT_ERROR',name,error);throw error;}};
      WebAssembly.instantiateStreaming(fetch('./th175.wasm'),imports).then(({instance,module})=>receive(instance,module)).catch(console.error);return {};
    };
    core=await createTh175(options);
    window.th175Module=core;core.FS.mkdirTree('/userdata');
    if(!configureOracle){core.FS.mount(core.IDBFS,{},'/userdata');await sync(true);}
    if(picker.files.length)await loadSelectedPackages(picker.files);else await loadAssets();status.textContent='正在启动…';canvas.focus();
    const args=['/mount.tsv','lib/script/boot.nut','--sdl','--invoke-main','--show-window','--frames','4294967295','--shader-map','/shaders.tsv','--user-data','/userdata'];
    if(shaders){
      const problem=picker.files.length?null:await mountedShaderProblem(shaders);
      if(problem)throw Error('原版着色器不能用在这份游戏上：'+problem);
      installShaders(shaders,args);shaderNote='（原版着色器 '+shaders.length+' 个）';
      console.log('ORIGINAL_SHADERS '+shaders.length);
    }
    // --play runs to the replay's last frame; its starting saves go to /userdata/playback,
    // never over the player's own (entry_probe.cpp).
    if(replayBytes){core.FS.writeFile('/replay.th175r',replayBytes);args.splice(args.indexOf('--frames'),2,'--play','/replay.th175r');}
    warmPngs(core);core.th175Audio=await prepareAudio(audioContext);
    // One-shot effects go through WebSfx on SDL3.audioContext, the worklet's (tools/entry_probe.cpp
    // web_effects); they hold and are dropped with this output.
    core.th175Audio?.attach(core);
    core.callMain(configureOracle?configureOracle(core,args):args);
    if(!core.th175Status)throw Error(replayError?'录像无法播放：'+replayError:'游戏未进入帧循环');
    button.hidden=true;document.querySelector('#import').hidden=true;
    if(!playing&&!configureOracle)mountTouchPad(canvas);
  }catch(error){
    console.error(error);status.textContent='启动失败：'+error.message;
    // Refused before the game started (a replay of another version): choose again.
    if(!core){playing=null;button.disabled=false;for(const element of pickers)element.disabled=false;}
    else{failed=true;button.textContent='请刷新后重试';}
  }
  finally{loading=false;}
});
canvas.addEventListener('pointerdown',()=>{canvas.focus();void core?.SDL3?.audioContext?.resume();});
window.addEventListener('keydown',event=>{if(document.activeElement===canvas && ['ArrowUp','ArrowDown','ArrowLeft','ArrowRight','Space'].includes(event.code))event.preventDefault();});
setInterval(async()=>{
  if(!core || loading || failed)return;
  const state=core.th175Status;
  if(state?.phase==='failed')status.textContent='运行停止：'+state.error;
  else if(playing)status.textContent=(state?.phase==='stopped'?'录像播放完毕（'+state.frames+' 帧）':'正在播放录像 '+(state?.frames||0)+' / '+playing.frames+' 帧')+shaderNote;
  else if(state?.phase==='running')status.textContent=(state.frames<1500?'正在播放启动画面…':'游戏运行中')+shaderNote;
  if(!configureOracle && core.th175SaveDirty && !saving){saving=true;core.th175SaveDirty=false;try{await sync(false);}catch(error){core.th175SaveDirty=true;console.error('SAVE_SYNC_ERROR',error);}finally{saving=false;}}
},250);

document.addEventListener('visibilitychange',()=>{const audio=core?.SDL3?.audioContext;if(!audio)return;const change=document.hidden?audio.suspend():audio.resume();void change.catch(console.error);});
