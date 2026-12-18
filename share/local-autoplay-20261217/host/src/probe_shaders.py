#!/usr/bin/env python3
"""Prepare local HLSL pixel shaders for desktop GL and GLSL ES 300, with validation.

Derived shaders and reports contain original game content; keep them under work/.
"""
import argparse
import hashlib
import json
import re
from pathlib import Path, PurePosixPath
import subprocess
import sys


def fnv(name):
    value=0x811c9dc5
    for byte in name.encode():value=((value^byte)*0x1000193)&0xffffffff
    return f'{value:08x}'


def block_layout(reflection):
    """Canonical byte layout, independent of compiler-generated type IDs/names."""
    def member_layout(member):
        kind=member['type']
        nested=reflection.get('types',{}).get(kind)
        return (tuple(member_layout(item) for item in nested['members']) if nested else kind,
                member.get('offset'),tuple(member.get('array',[])),member.get('array_stride'),
                member.get('matrix_stride'),member.get('row_major',False))
    return sorted((block['name'],block['block_size'],tuple(member_layout(member) for member in
                  reflection['types'][block['type']]['members'])) for block in reflection.get('ubos',[]))


def startup_shaders(root,manifest):
    """Collect the mounted screen initializer's shader literals without executing it."""
    names=['data/shader/input_guide_text.fx','data/shader/font_border.fx']
    row=manifest['effective'][fnv('data/script/lib/screen.nut')]
    source=(root/row['package']/row['file']).resolve();source.relative_to(root)
    sys.path.insert(0,str(Path(__file__).resolve().parent))
    from sqbc import Closure
    closure=Closure(source.read_bytes(),capture=True)
    for prototype in closure.prototypes:
        for value in prototype['literals']:
            if isinstance(value,str) and value.endswith('.fx') and value not in names:names.append(value)
    return names


def compiler_source(name,raw):
    try:text=raw.decode('utf-8-sig')
    except UnicodeDecodeError:text=raw.decode('cp932')
    changes=[]
    # This shader switches on a float remainder of a rounded positive pixel
    # coordinate. Its only possible values are 0,1,2; an explicit int cast
    # preserves those branches and satisfies glslang's integer switch rule.
    # Restrict this adaptation to the verified asset, never arbitrary switches.
    if name=='data/shader/retro_crt.fx' and hashlib.sha256(raw).hexdigest()=='36c97162cf47f930276218c8bdb7a707c90e7f9d952cbdf812532c1a9f5bea39':
        old='switch (px % 3)'
        if text.count(old)!=1:raise ValueError('retro_crt switch adaptation mismatch')
        text=text.replace(old,'switch ((int)(px % 3))');changes.append('integral-pixel-remainder-switch')
    return text,changes


def prepare(extracted, out, cross, names=None):
    root,out,cross=extracted.resolve(),out.resolve(),cross.resolve()
    if not cross.is_file():raise ValueError('SPIRV-Cross missing; run tools/prepare_spirv_cross.py')
    manifest=json.loads((root/'manifest.json').read_text());out.mkdir(parents=True,exist_ok=True)
    names=names if names is not None else startup_shaders(root,manifest)
    tool_hash=hashlib.sha256(Path(__file__).read_bytes()+cross.read_bytes()+subprocess.check_output(['glslangValidator','--version'])).hexdigest()
    reports=[];mounts=[]
    for name in names:
        logical=PurePosixPath(name)
        if logical.is_absolute() or '..' in logical.parts or '\\' in name or '\t' in name:raise ValueError(f'invalid shader path: {name}')
        row=manifest['effective'][fnv(name)];source=(root/row['package']/row['file']).resolve();source.relative_to(root)
        raw=source.read_bytes();fingerprint=hashlib.sha256(raw+tool_hash.encode()).hexdigest()
        target=(out/name).with_suffix('');target.parent.mkdir(parents=True,exist_ok=True)
        files={key:Path(str(target)+suffix) for key,suffix in [('spirv','.spv'),('glsl','.gl330.frag'),('essl','.es300.frag'),('reflection','.reflection.json'),('stamp','.pipeline.json')]}
        report=None
        if files['stamp'].is_file():
            old=json.loads(files['stamp'].read_text())
            if old.get('fingerprint')==fingerprint and old.get('success') and all(p.is_file() for p in files.values()):report=old
        if report is None:
            report={'name':name,'fingerprint':fingerprint,'source_sha256':hashlib.sha256(raw).hexdigest(),'commands':[],'success':False}
            def run(command):
                result=subprocess.run([str(x) for x in command],capture_output=True,text=True,timeout=30)
                report['commands'].append({'argv':[str(x) for x in command],'exit':result.returncode,'output':result.stdout+result.stderr})
                return result.returncode==0
            text,report['adaptations']=compiler_source(name,raw)
            compiler_input=Path(str(target)+'.input.hlsl');compiler_input.write_text(text)
            if run(['glslangValidator','-D','-V','-S','frag','-e','main','--auto-map-locations','--hlsl-iomap','--hlsl-offsets','-fhlsl_functionality1',
                    '--shift-texture-binding','0','--shift-sampler-binding','16','--shift-ubo-binding','32',compiler_input,'-o',files['spirv']]) and run(['spirv-val',files['spirv']]):
                assembly=Path(str(target)+'.spvasm')
                ok=run([cross,files['spirv'],'--reflect','--output',files['reflection']]) and run(['spirv-dis','--raw-id',files['spirv'],'-o',assembly])
                rename=[]
                if ok:
                    reflection=json.loads(files['reflection'].read_text())
                    # Semantic decorations belong to variable IDs, not struct member spellings.
                    # Locations alone cannot distinguish TEXCOORD0 from unsupported TEXCOORD7.
                    disassembly=assembly.read_text()
                    semantics=dict(re.findall(r'OpDecorateString %(\d+) UserSemantic "([^"]+)"',disassembly))
                    locations=dict(re.findall(r'OpDecorate %(\d+) Location (\d+)',disassembly))
                    inputs={int(locations[key]):semantic.upper() for key,semantic in semantics.items()
                            if key in locations and not semantic.upper().startswith('SV_')}
                    supported={'COLOR':('vec4','input_color'),'COLOR0':('vec4','input_color'),
                               'TEXCOORD':('vec2','input_texcord'),'TEXCOORD0':('vec2','input_texcord')}
                    used=set()
                    for attribute in reflection.get('inputs',[]):
                        semantic=inputs.get(attribute['location'],'')
                        match=supported.get(semantic)
                        if not match or match[0]!=attribute['type'] or match[1] in used:
                            report['interface_error']='unsupported vertex input: '+attribute['name']+' semantic='+semantic
                            ok=False;break
                        used.add(match[1]);rename+=['--rename-interface-variable','in',str(attribute['location']),match[1]]
                    if len(reflection.get('ubos',[]))>1:
                        report['interface_error']='multiple constant blocks are not implemented';ok=False
                if ok:
                    # HLSL locals that are read before being written (ending_pic.fx's `ave`)
                    # start at zero in the original's shaders; GLSL leaves them undefined (notes/28 round 8).
                    for key,flags in [('glsl',['--version','330','--no-es','--no-420pack-extension']),('essl',['--version','300','--es'])]:
                        converted=run([cross,files['spirv'],*flags,'--force-zero-initialized-variables',*rename,'--output',files[key]])
                        ok=converted and run(['glslangValidator','-S','frag',files[key]]) and ok
                    # Recompile the std140 GLSL and compare its reflected byte layout to
                    # HLSL. Refuse a cache entry if offsets/array or matrix strides change.
                    if ok:
                        roundtrip=Path(str(target)+'.layout.spv');layout=Path(str(target)+'.layout.json')
                        ok=run(['glslangValidator','-G','--auto-map-bindings','--auto-map-locations',files['glsl'],'-o',roundtrip]) and run([cross,roundtrip,'--reflect','--output',layout])
                        if ok and block_layout(reflection)!=block_layout(json.loads(layout.read_text())):
                            report['layout_error']='HLSL and GLSL constant byte layouts differ';ok=False
                report['success']=ok
            files['stamp'].write_text(json.dumps(report,indent=2)+'\n')
        reports.append(report)
        if report['success']:mounts.append(f'{fnv(name)}\tmain\tps_4_0\t{files["glsl"]}\n')
    (out/'cache.tsv').write_text(''.join(mounts));(out/'report.json').write_text(json.dumps(reports,indent=2)+'\n')
    return out/'cache.tsv',reports


def main():
    project=Path(__file__).resolve().parent.parent
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('shaders',nargs='*')
    parser.add_argument('--extract',type=Path,default=project/'work/extract')
    parser.add_argument('--out',type=Path,default=project/'work/shader-probe')
    parser.add_argument('--cross',type=Path,default=project/'work/vendor/spirv-cross/usr/bin/spirv-cross')
    args=parser.parse_args()
    cache,reports=prepare(args.extract,args.out,args.cross,args.shaders or None)
    for report in reports:print(json.dumps({'name':report['name'],'success':report['success']}))
    print(cache)
    return int(any(not r['success'] for r in reports))


if __name__=='__main__':raise SystemExit(main())
