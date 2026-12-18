#!/usr/bin/env node
// Interactive browser diagnostic for the original menu/scene bytecode.
import {mkdir,writeFile} from 'node:fs/promises';
import {appendFileSync} from 'node:fs';
import {createInterface} from 'node:readline';
import {resolve} from 'node:path';
import {pathToFileURL} from 'node:url';
const args=process.argv.slice(2),option=(key,fallback)=>{const i=args.indexOf(key);return i<0?fallback:args[i+1];};
const {chromium}=await import(pathToFileURL(resolve(option('--playwright',process.env.TH175_PLAYWRIGHT_MODULE))));
const work=resolve(option('--work','work/web-story-probe'));await mkdir(work,{recursive:true});await writeFile(work+'/console.log','');
const logs=[];const browser=await chromium.launch({headless:true,executablePath:option('--browser',process.env.TH175_BROWSER),args:['--no-sandbox','--enable-unsafe-swiftshader','--use-angle=swiftshader']});
const page=await browser.newPage({viewport:{width:1340,height:850}});
page.on('console',message=>{logs.push(message.text());appendFileSync(work+'/console.log',message.type()+': '+message.text()+'\n');});page.on('pageerror',error=>{logs.push(String(error));appendFileSync(work+'/console.log','PAGE_ERROR '+error+'\n');});
let serial=0;
async function snapshot(label){const state=await page.evaluate(()=>({status:window.th175Module?.th175Status,message:document.querySelector('#status').textContent}));const file=String(serial++).padStart(2,'0')+'-'+label+'.png';await page.screenshot({path:work+'/'+file});await writeFile(work+'/state.json',JSON.stringify(state,null,2));console.log(JSON.stringify({file,...state,lastLogs:logs.slice(-12)}));return state;}
try{
  await page.goto(option('--url','http://127.0.0.1:8176/'));
  const directory=option('--import-dir','/home/grass1337/.local/share/Steam/steamapps/common/th175');
  await page.locator('#packages').setInputFiles(['game.exe','data.cga','data.cgb'].map(name=>resolve(directory,name)));
  await page.getByRole('button',{name:'打开标题'}).click();
  await page.waitForFunction(()=>window.th175Module?.th175Status?.frames>=1800||window.th175Module?.th175Status?.phase==='failed'||/^(启动失败|运行停止)/.test(document.querySelector('#status').textContent),{},{timeout:240000});
  await snapshot('title');console.log('READY commands: key z, key ArrowDown, status, quit');
  const automatic=option('--keys','');
  if(automatic){
    for(const key of automatic.split(',')){
      const before=await page.evaluate(()=>window.th175Module.th175Status.frames);
      await page.locator('canvas').click();await page.keyboard.down(key);await page.waitForTimeout(90);await page.keyboard.up(key);
      await page.waitForFunction(before=>window.th175Module.th175Status.phase==='failed'||window.th175Module.th175Status.frames>=before+120,before,{timeout:45000});
      const state=await snapshot(key.replace(/[^a-z0-9]/gi,'_'));if(state.status.phase==='failed')break;
    }
  }
  for await(const line of createInterface({input:process.stdin,terminal:false})){
    const command=line.trim();if(command==='quit')break;
    if(command.startsWith('key ')){const before=await page.evaluate(()=>window.th175Module.th175Status.frames);const key=command.slice(4);await page.locator('canvas').click();await page.keyboard.down(key);await page.waitForTimeout(90);await page.keyboard.up(key);await page.waitForFunction(before=>window.th175Module.th175Status.phase==='failed'||window.th175Module.th175Status.frames>=before+120,before,{timeout:45000});await snapshot(key.replace(/[^a-z0-9]/gi,'_'));}
    else await snapshot('status');
  }
}finally{await browser.close();}
