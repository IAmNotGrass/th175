#!/usr/bin/env node
// Local shader inputs are kept in ignored work/. No copyrighted fixtures here.
import assert from 'node:assert/strict';
import {readFile,writeFile,mkdir} from 'node:fs/promises';
import {createHash} from 'node:crypto';
import {resolve} from 'node:path';
import {pathToFileURL} from 'node:url';
import {adaptShader,decodeShader} from '../web/shader-runtime.mjs';
import {pathHash} from '../web/packages.mjs';
const project=resolve(new URL('..',import.meta.url).pathname),output=resolve(process.argv[2]||project+'/work/web-shader-tests');await mkdir(output,{recursive:true});
const {default:create}=await import(pathToFileURL(resolve(process.argv[3]||project+'/work/web-standalone')+'/shader-compiler-node.mjs'));   // the Node build of the Runtime's compiler (tools/web-shader)
const compiler=await create();
for(const source of ['broken shader','float4 main(float2 uv:TEXCOORD7):SV_Target{return float4(uv,0,1);}','cbuffer A{float4 a;};cbuffer B{float4 b;};float4 main():SV_Target{return a+b;}'])assert.equal(compiler.convert(source).ok,false);
const mixed='cbuffer C{int i;uint u;bool b;float f;float2 v;float2 pad;float a[2];row_major float4x4 m;};float4 main():SV_Target{return float4((i==1065353216 && u==1073741824 && b)?v.x:0,a[1],m[2][1],f);}';
const fixture=compiler.convert(mixed);assert.equal(fixture.ok,true,fixture.error);assert.equal(fixture.layoutVerified,true);await writeFile(output+'/mixed.frag',fixture.glsl);
const manifest=JSON.parse(await readFile(project+'/work/extract/manifest.json')),reports=JSON.parse(await readFile(project+'/work/entry-probe/shaders/report.json'));
const results=[],bindings=[];
for(const row of reports){
  const hash=pathHash(row.name),asset=manifest.effective[hash],bytes=await readFile(project+'/work/extract/'+asset.package+'/'+asset.file);
  const digest=createHash('sha256').update(bytes).digest('hex'),started=performance.now();
  const converted=compiler.convert(adaptShader(row.name,decodeShader(bytes),digest));
  assert.equal(converted.ok,true,row.name+': '+converted.error);assert.equal(converted.layoutVerified,true);assert.equal(converted.syntaxVerified,true);
  await writeFile(output+'/'+hash+'.frag',converted.glsl);bindings.push(hash+'\tmain\tps_4_0\t'+output+'/'+hash+'.frag\n');results.push({name:row.name,hash,layout:converted.layout,milliseconds:performance.now()-started});
}
assert.equal(results.length,44);
await writeFile(output+'/cache.tsv',bindings.join(''));await writeFile(output+'/result.json',JSON.stringify({success:true,converted:results.length,negativeCases:3,mixed:true,files:results},null,2)+'\n');
console.log('WEB_SHADER_CONVERSION '+JSON.stringify({success:true,converted:results.length,negativeCases:3,mixed:true,milliseconds:results.reduce((n,r)=>n+r.milliseconds,0)}));
