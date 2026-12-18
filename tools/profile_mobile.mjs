#!/usr/bin/env node
// Measure submitted frames separately from the 60 Hz game clock in a real WebGL2 build.
import {parseArgs} from 'node:util';
import {resolve,basename} from 'node:path';
import {pathToFileURL} from 'node:url';
import {createHash} from 'node:crypto';
import {readFileSync,mkdirSync,writeFileSync} from 'node:fs';
const {values:o}=parseArgs({options:{
  url:{type:'string',default:'http://127.0.0.1:8176/'},game:{type:'string'},replay:{type:'string'},
  browser:{type:'string'},playwright:{type:'string'},work:{type:'string',default:'work/mobile-profile'},
  rates:{type:'string',default:'1'},dpr:{type:'string',default:'2.75'},'use-angle':{type:'string'},
  verify:{type:'string'},compare:{type:'string'},'audio-gaps':{type:'boolean'},
}});
if((o.verify && (!o.replay || !['trace','pixels'].includes(o.verify) || o.rates!=='1')) || (o.compare && !o.verify))
  throw Error('Use --verify trace|pixels with --replay, no throttling and optionally --compare path/to/digest.json');
const url=new URL(o.url),rates=o.rates.split(',').map(Number);
if(!o.game||url.protocol!=='http:'||!['127.0.0.1','localhost'].includes(url.hostname))throw Error('Use --game and a loopback --url');
if(!Number.isFinite(+o.dpr)||+o.dpr<1||+o.dpr>5)throw Error('Use --dpr between 1 and 5');
if(![1,o.replay?3:1].includes(rates.length)||rates.some(r=>!(r>=1&&r<=30)))throw Error('Invalid rate');
const {chromium}=await import(o.playwright?pathToFileURL(resolve(o.playwright)).href:'playwright');
const args=['--autoplay-policy=no-user-gesture-required','--enable-webgl','--enable-gpu'];
if(o['use-angle'])args.push('--use-angle='+o['use-angle']);
const viewport={width:844,height:390};
const report={viewport,rates,windows:[],replay:o.replay?basename(o.replay):null};
if(o.replay){
  const data=readFileSync(o.replay);
  report.sha256=createHash('sha256').update(data).digest('hex');
  for(let at=12;at+8<=data.length;){
    const tag=data.toString('ascii',at,at+4),size=data.readUInt32LE(at+4);
    if(at+8+size>data.length || tag==='END ')break;
    if(tag==='INFO' && size>=12){report.frames=data.readUInt32LE(at+16);break;}
    at+=8+size;
  }
  report.reference=report.sha256==='6615adc3cae72be3ece7f897651695ea7c07fcc941e3d12f5f1ee917d67b2a06';
  if(!report.reference)console.warn('Different replay: check that the frame windows really cover combat before comparing results.');
}
mkdirSync(o.work,{recursive:true});
const save=()=>writeFileSync(resolve(o.work,'report.json'),JSON.stringify(report,null,2)+'\n');
const browser=await chromium.launch({headless:true,executablePath:o.browser,args});
try{await run();}finally{await browser.close();}

async function run(){
  report.browser=browser.version();
  const context=await browser.newContext({isMobile:true,hasTouch:true,viewport,deviceScaleFactor:Number(o.dpr)});
  await context.route('**/*',r=>new URL(r.request().url()).origin===url.origin?r.continue():r.abort());
  const page=await context.newPage(),cdp=await context.newCDPSession(page);
  page.on('pageerror',err=>console.error(err.message));
  // --audio-gaps: an AudioWorklet behind the game's output (its own AudioWorklet, web/audio-worklet.mjs,
  // or SDL's ScriptProcessor) records every run of exact silence of 4 render quanta (10.7 ms) or more
  // in what it outputs. Silence while music plays is a dropout.
  if(o['audio-gaps'])await page.addInitScript(()=>{
    window.audioGaps={runs:[],ready:false,error:null};
    const code=`class R extends AudioWorkletProcessor{constructor(){super();this.run=0;this.start=0;}
      process(inputs){const ch=inputs[0];let silent=true;
        if(ch&&ch.length)outer:for(const c of ch)for(let i=0;i<c.length;i++)if(c[i]!==0){silent=false;break outer;}
        if(silent){if(!this.run)this.start=currentTime;this.run++;}
        else if(this.run){if(this.run>=4)this.port.postMessage({start:this.start,ms:this.run*128/sampleRate*1000});this.run=0;}
        return true;}}registerProcessor('gap-recorder',R);`;
    const url=URL.createObjectURL(new Blob([code],{type:'text/javascript'}));
    const Node=window.AudioWorkletNode;
    const record=(ctx,node)=>ctx.audioWorklet.addModule(url).then(()=>{
      const rec=new Node(ctx,'gap-recorder'),mute=ctx.createGain();mute.gain.value=0;
      node.connect(rec);rec.connect(mute);mute.connect(ctx.destination);
      rec.port.onmessage=e=>{const s=window.th175Module?.th175Status;
        window.audioGaps.runs.push({ms:+e.data.ms.toFixed(1),frame:s?.frames,scene:s?.scene});};
      window.audioGaps.ready=true;
    }).catch(e=>{window.audioGaps.error=String(e);});
    const create=AudioContext.prototype.createScriptProcessor;
    AudioContext.prototype.createScriptProcessor=function(...args){const node=create.apply(this,args);record(this,node);return node;};
    window.AudioWorkletNode=class extends Node{constructor(ctx,name,options){super(ctx,name,options);if(name==='th175-output')record(ctx,this);}};
  });
  // Verification is a separate run. GPU readback must not affect the benchmark.
  if(o.verify){
    report.shadow=[];
    page.on('console',msg=>{
      if(/^(SHADOW |KEY_REPLAY )/.test(msg.text()))report.shadow.push(msg.text());
    });
    await page.addInitScript(trace=>{
      window.th175ConfigureOracle=(core,args)=>{
        const result=[...args,'--frame-hashes','/pixels.txt'];
        const jobs=[],block=new Uint8Array(1<<20);
        const add=bytes=>jobs.push(crypto.subtle.digest('SHA-256',bytes).then(buf=>
          Array.from(new Uint8Array(buf),v=>v.toString(16).padStart(2,'0')).join('')));
        let used=0,total=0;
        if(trace){
          const dev=core.FS.makedev(80,0);
          core.FS.registerDevice(dev,{write(_stream,bytes,offset,length){
            // Wasm views can be invalidated on growth. Consume synchronously.
            let left=length;
            while(left>0){
              const n=Math.min(left,block.length-used);
              block.set(bytes.subarray(offset,offset+n),used);
              offset+=n;used+=n;left-=n;
              if(used===block.length){add(block);used=0;}
            }
            total+=length;return length;
          }});
          core.FS.mkdev('/trace.bin',0o666,dev);
          result.push('--trace','/trace.bin');
        }
        window.mobileDigest=async()=>{
          if(used)add(block.subarray(0,used));
          const frames=core.FS.readFile('/pixels.txt',{encoding:'utf8'}).trim();
          return {status:core.th175Status,warmup:core.th175PngStats,total,blocks:await Promise.all(jobs),
            pixels:frames?frames.split('\n'):[]};
        };
        return result;
      };
    },o.verify==='trace');
  }
  // The sound effects the host started through eagler-touhou's WebSfx (tools/entry_probe.cpp
  // web_effects, builds that have it): each plays on an AudioBufferSourceNode, the worklet on none.
  if(o.verify)await page.addInitScript(()=>{
    window.webSfxStarts=0;
    const create=BaseAudioContext.prototype.createBufferSource;
    BaseAudioContext.prototype.createBufferSource=function(...args){++window.webSfxStarts;return create.apply(this,args);};
  });
  await page.goto(url.href);
  await page.locator('#packages').setInputFiles(['game.exe','data.cga','data.cgb'].map(n=>resolve(o.game,n)));
  if(o.replay)await page.locator('#replay').setInputFiles(resolve(o.replay));
  await page.locator('#start').tap();
  if(o.verify){
    await page.waitForFunction(()=>{
      const s=window.th175Module?.th175Status,text=document.querySelector('#status').textContent;
      if(s?.phase==='failed'||/^(启动失败|运行停止)/.test(text))throw Error(s?.error||text);
      return s?.phase==='stopped';
    },null,{timeout:Math.max(240000,report.frames*120)});
    const digest=await page.evaluate(()=>window.mobileDigest());
    report.webSfxStarts=await page.evaluate(()=>window.webSfxStarts);
    const {status,pixels,blocks,total}=digest;
    if(!report.frames || status.frames!==report.frames || pixels.length!==status.frames-1 ||
       pixels.some((row,i)=>!row.startsWith((i+1)+' ')) || (o.verify==='trace' && !total))throw Error('Incomplete replay');
    const reference=o.compare && JSON.parse(readFileSync(o.compare,'utf8'));
    writeFileSync(resolve(o.work,'digest.json'),JSON.stringify({sha256:report.sha256,...digest})+'\n');
    console.log('VERIFY',report.sha256,status.frames,'frames',pixels.length,'pictures',total,'trace bytes',blocks.length,'blocks',digest.warmup,report.shadow,'WebSfx starts',report.webSfxStarts);
    if(reference){
      if(reference.sha256!==report.sha256 || reference.status.frames!==status.frames)throw Error('Wrong reference replay or length');
      const frame=pixels.findIndex((p,i)=>reference.pixels[i]!==p);
      if(frame>=0 || reference.pixels.length!==pixels.length)throw Error('Picture mismatch at frame '+(frame<0?pixels.length+1:frame+1));
      if(o.verify==='trace'){
        const block=blocks.findIndex((v,i)=>reference.blocks[i]!==v);
        if(block>=0 || reference.total!==total || reference.blocks.length!==blocks.length)
          throw Error('Trace mismatch at 1 MiB block '+(block<0?blocks.length:block));
      }
      report.match=true;
    }
    report.completed=true;save();return;
  }
  const reach=async frame=>{
    await page.waitForFunction(f=>{
      const s=window.th175Module?.th175Status;
      if(s?.phase==='failed'||s?.phase==='stopped'||/^(启动失败|运行停止)/.test(document.querySelector('#status').textContent))
        throw Error(s?.error||document.querySelector('#status').textContent);
      return s?.frames>=f;
    },frame,{timeout:240000});
  };
  await reach(100);
  report.device=await page.evaluate(()=>{
    const gl=document.querySelector('canvas').getContext('webgl2');
    const ext=gl.getExtension('WEBGL_debug_renderer_info');
    return {renderer:ext?gl.getParameter(ext.UNMASKED_RENDERER_WEBGL):gl.getParameter(gl.RENDERER),
      size:[gl.drawingBufferWidth,gl.drawingBufferHeight],dpr:devicePixelRatio};
  });
  console.log(report.device);save();
  const rate=async value=>cdp.send('Emulation.setCPUThrottlingRate',{rate:value});
  const begin=()=>page.evaluate(()=>{
    const m=window.th175Module;
    m._th175_perf(1);
    window.sampleStart={t:performance.now(),frame:m.th175Status.frames,scene:m.th175Status.scene,gaps:window.audioGaps?.runs.length??0,
      output:m.th175Audio?{...m.th175Audio.stats}:null};
  });
  const end=async (name,slowdown)=>{
    const win=await page.evaluate(()=>{
      const m=window.th175Module,start=window.sampleStart;
      const seconds=(performance.now()-start.t)/1000;
      m._th175_perf(1);
      const p=m.th175Perf,s=m.th175Status;
      const presents=p.calls-p.perCall[0];
      return {from:start.frame,to:s.frames,scene:[start.scene,s.scene],seconds,logicFps:p.ticks/seconds,
        submitFps:presents/seconds,presents,heap:s.wasmHeapMiB,warmup:m.th175PngStats,performance:p,
        audioGaps:window.audioGaps?{ready:window.audioGaps.ready,error:window.audioGaps.error,runs:window.audioGaps.runs.slice(start.gaps)}:undefined,
        // The worklet output (web/audio-worklet.mjs) over the window: quanta a BGM waited for a chunk,
        // times the effects queue ran dry, effect frames dropped where it started again.
        output:m.th175Audio&&start.output?Object.fromEntries(['starved','dry','trimmed','dropped','chunks']
          .map(k=>[k,(m.th175Audio.stats[k]??0)-(start.output[k]??0)])):undefined};
    });
    report.windows.push({name,slowdown,...win});save();
    console.log(name,slowdown,win.from,win.to,win.scene,'logic',win.logicFps.toFixed(1),'submit',win.submitFps.toFixed(1),
      'max gap',win.performance.presentGapMax,'late',win.performance.presentsLate,'cost',win.performance.meanMs,
      'mips',win.performance.mips,...(win.audioGaps?['silences',win.audioGaps.runs.map(r=>r.ms+'ms@'+r.frame)]:[]),
      ...(win.output?['output',win.output]:[]));
  };
  const sample=async(name,index,from,to)=>{
    const r=rates[index]??rates[0];
    await reach(from);await begin();await reach(to);await end(name,r);
  };
  if(o.replay){
    // Fixed Reimu Hard stage 1 windows. Never modify replay time or skip game frames.
    await reach(900);await rate(rates[0]);
    await sample('menu-load',0,1100,4100);
    await sample('fight-a',0,4400,5300);
    await rate(rates[1]??rates[0]);
    await sample('fight-b',1,5500,6400);
    await rate(rates[2]??rates[0]);
    await sample('fight-c',2,6600,7500);
    await rate(1);
    await page.screenshot({path:resolve(o.work,'battle.png')});
  }else{
    await reach(1500);
    await rate(rates[0]);
    await sample('title',0,1800,2520);
    const press=async(bit,hold=5)=>{
      const box=await page.locator('[data-action="'+bit+'"]').boundingBox();
      if(!box)throw Error('Missing touch button');
      const point={x:box.x+box.width/2,y:box.y+box.height/2,id:1};
      const touch=(type,...touchPoints)=>cdp.send('Input.dispatchTouchEvent',{type,touchPoints});
      await touch('touchStart',point);
      const f=await page.evaluate(()=>window.th175Module.th175Status.frames);
      await reach(f+hold);await touch('touchEnd');await reach(f+120);
    };
    await begin();
    for(let i=0;i<3;i++)await press(1);
    await end('select-load',rates[0]);
    if(await page.evaluate(()=>window.th175Module.th175Status.scene==='title'))throw Error('Touch controls did not leave the title');
    const base=await page.evaluate(()=>window.th175Module.th175Status.frames);
    await sample('select',0,base+30,base+630);
    await page.screenshot({path:resolve(o.work,'select.png')});
    await begin();await press(1);await press(1);
    await end('enter-story',rates[0]);
    await page.screenshot({path:resolve(o.work,'story.png')});
  }
  report.completed=true;save();
}
