#!/usr/bin/env python3
"""Build the portable title host as Wasm and stage a private local browser harness.

Generated assets come from the user's local extraction and stay under ignored work/.
The .wasm/.mjs executable has no embedded original game files.
"""
import argparse
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import sys


def fnv(name):
    value=0x811c9dc5
    for byte in name.encode():value=((value^byte)*0x1000193)&0xffffffff
    return f'{value:08x}'


def stage(project, output, mode, trace):
    root=project/'work/extract';effective=json.loads((root/'manifest.json').read_text())['effective']
    selected=set(effective)
    if mode=='title':
        log=trace.read_text()
        names=set(re.findall(r'^(?:LOAD|RESOURCE) (\S+)',log,re.M))
        names.update(re.findall(r'^FONT loaded (data/\S+)',log,re.M))
        names.update(re.findall(r'^AUDIO loaded type=\d+ path=(\S+)',log,re.M))
        names.add('data/font/default.fnt')
        names.update(directory+'.index' for directory in re.findall(r'^FIND (\S+) pattern=',log,re.M))
        selected={fnv(name) for name in names}|{fnv(name+'.ini') for name in names}
        # Indexes expose the original directory entries; CGS/text files may be
        # read through file() without a resource-load trace line.
        selected.update(key for key,row in effective.items() if row.get('type') in ('txt','json') or row['file'].endswith(('.index','.cgs','.json','.pnut')))
        selected.intersection_update(effective)
    asset_dir=output/'assets';asset_dir.mkdir(exist_ok=True)
    entries=[];total=0
    for key in sorted(selected):
        row=effective[key];source=(root/row['package']/row['file']).resolve();source.relative_to(root.resolve())
        data=source.read_bytes();target=asset_dir/key
        # Independent copies prevent edits in the harness from touching extraction.
        if not target.is_file() or target.read_bytes()!=data:target.write_bytes(data)
        entries.append(dict(path='/assets/'+key,url='assets/'+key,bytes=len(data),sha256=hashlib.sha256(data).hexdigest()))
        total+=len(data)
    (output/'mount.tsv').write_text(''.join(f'{key}\t/assets/{key}\n' for key in sorted(effective)))
    sys.path.insert(0,str(project/'tools'))
    from probe_shaders import prepare
    cache,reports=prepare(root,project/'work/entry-probe/shaders',project/'work/vendor/spirv-cross/usr/bin/spirv-cross')
    if any(not row['success'] for row in reports):raise ValueError('shader translation failed')
    shaders=output/'shaders';shaders.mkdir(exist_ok=True);bindings=[];shader_entries=[]
    for row in reports:
        name=row['name'];source=(cache.parent/name).with_suffix('.es300.frag');key=fnv(name);target=shaders/(key+'.frag');shutil.copyfile(source,target)
        data=target.read_bytes();entries.append(dict(path='/shaders/'+key+'.frag',url='shaders/'+key+'.frag',bytes=len(data),sha256=hashlib.sha256(data).hexdigest()));bindings.append(f'{key}\tmain\tps_4_0\t/shaders/{key}.frag\n')
        shader_entries.append(dict(hash=key,sourceSha256=row['source_sha256'],path='/shaders/'+key+'.frag',url='shaders/'+key+'.frag',bytes=len(data),sha256=hashlib.sha256(data).hexdigest()))
    (output/'shader-assets.json').write_text(json.dumps(dict(schema='th175/private-shader-cache/1',files=shader_entries),separators=(',',':'))+'\n')
    (output/'shaders.tsv').write_text(''.join(bindings))
    for name in ('mount.tsv','shaders.tsv'):
        data=(output/name).read_bytes();entries.append(dict(path='/'+name,url=name,bytes=len(data),sha256=hashlib.sha256(data).hexdigest()))
    manifest=dict(schema='th175/private-browser-assets/1',mode=mode,originalAssets=True,files=entries,totalBytes=sum(row['bytes'] for row in entries))
    (output/'assets.json').write_text(json.dumps(manifest,separators=(',',':'))+'\n')
    print(f'PRIVATE_LOCAL_ASSETS files={len(entries)} bytes={total} mode={mode}',flush=True)
    return manifest


def web_vm_source(source):
    """Inline the common successful reads at the pinned VM's three hot opcodes.

    Only the temporary Wasm translation unit is specialized. A failed lookup
    has made no write and still goes through SQVM::Get for delegates, root
    fallback, metamethods and errors. Never cache a slot across instructions.
    """
    lookups = {
        'Get(o, key, temp_reg,0,arg2)': 'web_read(o,key,temp_reg,arg2)',
        'Get(STK(arg2), ci->_literals[arg1], temp_reg, 0,arg2)': 'web_read(STK(arg2),ci->_literals[arg1],temp_reg,arg2)',
        'Get(STK(arg1), STK(arg2), temp_reg, 0,arg1)': 'web_read(STK(arg1),STK(arg2),temp_reg,arg1)',
    }
    # Use the VM's own accessors, including weak-reference dereferencing and
    # instance field/method resolution. Keep the caller's temp_reg + swap.
    marker = 'const SQInstruction &_i_ = *ci->_ip++;'
    fast = """
            auto web_read = [this](const SQObjectPtr &obj, const SQObjectPtr &key,
                                   SQObjectPtr &result, SQInteger index) __attribute__((always_inline)) {
                if (type(obj)==OT_TABLE && _table(obj)->Get(key,result)) return true;
                if (type(obj)==OT_INSTANCE && _instance(obj)->Get(key,result)) return true;
                if (type(obj)==OT_ARRAY && type(key)==OT_INTEGER &&
                    _array(obj)->Get(_integer(key),result)) return true;
                return Get(obj,key,result,0,index);
            };"""
    for old,new in [(marker,marker+fast), *lookups.items()]:
        if source.count(old)!=1:
            raise ValueError('Unexpected Squirrel 3.1 dispatch source: '+old)
        source=source.replace(old,new)
    return source


def main():
    project=Path(__file__).resolve().parent.parent
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--sdk',type=Path,default=project/'work/vendor/emsdk')
    p.add_argument('--work',type=Path,default=project/'work/web-probe')
    p.add_argument('--assets',choices=('title','all','none'),default='title')
    p.add_argument('--trace-log',type=Path,default=project/'work/entry-probe/title-window-final.log')
    p.add_argument('--game-dir',type=Path,default=Path.home()/'.local/share/Steam/steamapps/common/th175',
        help='with prepared assets: the game the extraction came from; the page checks replays against its files')
    args=p.parse_args();sdk=args.sdk.resolve();output=args.work.resolve();output.mkdir(parents=True,exist_ok=True)
    compiler=sdk/'upstream/emscripten/em++.py';config=sdk/'.emscripten'
    if not compiler.is_file() or not config.is_file():p.error('Install and activate Emscripten in --sdk first')
    env=os.environ.copy();env.update(EMSDK=str(sdk),EM_CONFIG=str(config),EMCC_CORES='4')
    # TH175_VENDOR: where the pinned dependency sources are (default work/vendor), e.g. for
    # the launcher's build of ports/th175 (tools/build-eagler.mjs).
    vendors=Path(os.environ.get('TH175_VENDOR') or project/'work/vendor').resolve()
    vendor=vendors/'squirrel-3.1';gif=vendors/'giflib-6.1.3'
    # Dependency sources are named from the vendor directory, wherever it is.
    source_name=lambda path:('vendor/'+path.relative_to(vendors).as_posix()) if path.is_relative_to(vendors) else path.relative_to(project).as_posix()
    sys.path.insert(0,str(Path(__file__).resolve().parent))
    from run_entry_probe import squirrel_as_original
    from prepare_giflib import prepare as prepare_giflib
    from prepare_squirrel import verify as verify_squirrel
    squirrel_as_original(vendor);verify_squirrel(vendor)
    # GIFLIB, FreeType and the shader tools are fetched against pinned checksums when missing.
    gif=prepare_giflib(vendors)
    sources=[project/'tools/entry_probe.cpp',project/'tools/probe_squtil.cpp',*sorted((vendor/'squirrel').glob('*.cpp')),*[vendor/'sqstdlib'/(name+'.cpp') for name in ('sqstdaux','sqstdmath','sqstdstring','sqstdrex')]]
    # -mno-nontrapping-fptoint: out-of-range and NaN float->int conversions give
    # INT_MIN like x86 cvttss2si (the original), not wasm's saturating result
    # (+inf -> INT_MAX, NaN -> 0); reimu-2 frame 73,557 depends on it (notes/22).
    # FreeType 2.10.4 from source, as the original font_ft (tools/prepare_freetype.py), not Emscripten's port.
    from prepare_freetype import prepare as prepare_freetype, objects as freetype_objects
    freetype=prepare_freetype(vendors)
    common=['-O2','-g2','-ffp-contract=off','-mno-nontrapping-fptoint','-fno-strict-aliasing','-fwasm-exceptions','--use-port=sdl3','--use-port=vorbis','-I',str(freetype/'include')]
    objects=freetype_objects(freetype,output/'freetype',[sys.executable,str(sdk/'upstream/emscripten/emcc.py'),'-O2','-mno-nontrapping-fptoint','-fwasm-exceptions'],env=env,jobs=4)
    for name in ('dgif_lib','gifalloc','gif_err','openbsd-reallocarray'):
        source=gif/(name+'.c');obj=output/(name+'.o');objects.append(obj)
        subprocess.run([sys.executable,str(sdk/'upstream/emscripten/emcc.py'),'-O2','-mno-nontrapping-fptoint','-DHAVE_REALLOCARRAY','-I',str(gif),'-c',str(source),'-o',str(obj)],env=env,check=True)
    # Optimize across VM/host boundaries while retaining the original FP and conversion flags:
    # the host and VM are compiled to LTO bitcode and optimized together at link time, but the
    # link itself is not -flto. With -flto at the link Emscripten links its LTO system libraries,
    # built with nontrapping-fptoint, and the WebAssembly backend gives every function the union
    # of the module's features, so -mno-nontrapping-fptoint stops applying and float->int
    # conversions saturate (NaN -> 0); the stage result's calc_bonus depends on it (notes/22).
    # eagler-touhou's shared headers: common/include when this is ports/th175 in its tree, or
    # EAGLER_COMMON. The host sends sound effects to its WebSfx output when they are there (AUDIO-07).
    eagler_common=Path(os.environ['EAGLER_COMMON']) if os.environ.get('EAGLER_COMMON') else project.parent.parent/'common'
    eagler_include=['-I',str((eagler_common/'include').resolve())] if (eagler_common/'include/eagler/audio/WebSfx.hpp').is_file() else []
    compile_command=[sys.executable,str(compiler),*common,'-O3','-flto','-std=c++17','-include','cmath','-include','limits','-DTH175_SDL','-DSQ_EXCLUDE_DEFAULT_MEMFUNCTIONS','-I',str(vendor/'include'),'-I',str(vendor/'squirrel'),'-I',str(gif),*eagler_include,'-c']
    link_command=[sys.executable,str(compiler),*common,'-O3',
        '-sMODULARIZE=1','-sEXPORT_ES6=1','-sEXPORT_NAME=createTh175','-sENVIRONMENT=web','-sINVOKE_RUN=0','-sEXIT_RUNTIME=0',
        '-sALLOW_MEMORY_GROWTH=1','-sINITIAL_MEMORY=134217728','-sMAXIMUM_MEMORY=2147483648','-sSTACK_SIZE=4194304',
        '-sMIN_WEBGL_VERSION=2','-sMAX_WEBGL_VERSION=2','-sGL_ENABLE_GET_PROC_ADDRESS=1','-sASSERTIONS=0','--emit-symbol-map',
        '-sEXPORTED_RUNTIME_METHODS=FS,IDBFS,callMain,requestFullscreen','-lidbfs.js','-o',str(output/'th175.mjs')]
    command=dict(compile=compile_command,sources=[source_name(path) for path in sources],link=link_command)
    print('BUILD_WEB Emscripten / SDL3 / WebGL2 / Wasm OGG',flush=True)
    bitcode=output/'lto';bitcode.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='th175-sqvm-') as tmp:
        original=vendor/'squirrel/sqvm.cpp'
        vm=Path(tmp)/'sqvm.cpp'
        vm.write_text(web_vm_source(original.read_text(encoding='utf-8')),encoding='utf-8')
        units=[(vm if path==original else path,bitcode/f'{index:02d}-{path.stem}.o') for index,path in enumerate(sources)]
        def compile_unit(unit):
            subprocess.run([*compile_command,str(unit[0]),'-o',str(unit[1])],env=env,check=True)
        with concurrent.futures.ThreadPoolExecutor(4) as pool:list(pool.map(compile_unit,units))
        subprocess.run([*link_command[:2],*[str(obj) for _,obj in units],*map(str,objects),*link_command[2:]],env=env,check=True)
    # The VM and the probe_* runtimes must keep x86 conversions (SDL, libc and Vorbis may saturate).
    text=subprocess.run([str(sdk/'upstream/bin'/('wasm-dis.exe' if os.name=='nt' else 'wasm-dis')),str(output/'th175.wasm')],env=env,check=True,capture_output=True,text=True).stdout
    own=re.compile(r'\$"?(SQVM::|sq_|default_delegate_|probe_[a-z]+::)')
    saturating=sorted(body.split('(',1)[0].strip() for body in text.split('\n (func ')[1:] if own.match(body) and 'trunc_sat' in body)
    if saturating:raise ValueError('saturating float->int conversions (x86 gives INT_MIN) in '+', '.join(saturating[:8]))
    # Background decode only. Do not instantiate the full game or a GL context in the worker.
    decoder=project/'tools/web_png_decoder.cpp'
    subprocess.run([sys.executable,str(compiler),'-O2','-fwasm-exceptions','--use-port=sdl3',
        '-I',str(gif),str(decoder),*map(str,objects),'--no-entry',
        '-sMODULARIZE=1','-sEXPORT_ES6=1','-sENVIRONMENT=worker','-sFILESYSTEM=0',
        '-sEXPORTED_FUNCTIONS=_malloc,_free','-sEXPORTED_RUNTIME_METHODS=HEAPU8',
        '-sINITIAL_MEMORY=16777216','-sALLOW_MEMORY_GROWTH=1','-sMAXIMUM_MEMORY=33554432',
        '-o',str(output/'png-decoder.mjs')],env=env,check=True)
    # Exercise the same real GPU pixel checks used by the Linux reference.
    check_command=[sys.executable,str(compiler),*common,'-std=c++17','-I',str(gif),str(project/'tools/test_canvas_runtime.cpp'),*map(str,objects),
        '-sMODULARIZE=1','-sEXPORT_ES6=1','-sENVIRONMENT=web','-sINVOKE_RUN=0','-sEXIT_RUNTIME=0','-sALLOW_MEMORY_GROWTH=1','-sSTACK_SIZE=4194304',
        '-sMIN_WEBGL_VERSION=2','-sMAX_WEBGL_VERSION=2','-sGL_ENABLE_GET_PROC_ADDRESS=1','-sASSERTIONS=1',
        '-sEXPORTED_RUNTIME_METHODS=callMain,requestFullscreen','-o',str(output/'canvas-checks.mjs')]
    subprocess.run(check_command,env=env,check=True)
    shader_check_command=[*check_command]
    shader_check_command[shader_check_command.index(str(project/'tools/test_canvas_runtime.cpp'))]=str(project/'tools/test_shader_runtime.cpp')
    shader_check_command[shader_check_command.index('-sEXPORTED_RUNTIME_METHODS=callMain,requestFullscreen')]='-sEXPORTED_RUNTIME_METHODS=FS,callMain,requestFullscreen'
    shader_check_command[-1]=str(output/'shader-checks.mjs')
    subprocess.run(shader_check_command,env=env,check=True)
    for name in ('index.html','shell.mjs','touch-pad.css','touch-pad.mjs','packages.mjs','package-worker.mjs',
                 'shader-runtime.mjs','th175.html','eagler-shell.mjs','launcher-input.mjs','png-worker.mjs','png-warmup.mjs',
                 'audio-output.mjs','audio-worklet.mjs'):
        shutil.copyfile(project/'web'/name,output/name)
    config=dict(localAssets=args.assets!='none')
    if config['localAssets']:
        # A replay names the game files it was recorded with (size, SHA-256); with prepared
        # assets the page has no package files to hash, so it checks against these.
        config['game']=[]
        for name in ('game.exe','data.cga','data.cgb'):
            digest=hashlib.sha256()
            with open(args.game_dir/name,'rb') as f:
                for block in iter(lambda:f.read(1<<20),b''):digest.update(block)
            config['game'].append(dict(name=name,size=(args.game_dir/name).stat().st_size,sha256=digest.hexdigest()))
    (output/'runtime-config.json').write_text(json.dumps(config)+'\n')
    sys.path.insert(0,str(project/'tools'))
    from build_web_shaders import build as build_shaders
    build_shaders(project,sdk,output)
    sources.append(decoder)
    if args.assets!='none':stage(project,output,args.assets,args.trace_log)
    metadata=dict(architecture='wasm32-webgl2',completeGame=False,embeddedGameAssets=False,compiler=subprocess.check_output([sys.executable,str(compiler),'--version'],env=env,text=True).splitlines()[0],command=command,wasmBytes=(output/'th175.wasm').stat().st_size,sourceHashes={source_name(path):hashlib.sha256(path.read_bytes()).hexdigest() for path in [*sources,*sorted((project/'tools').glob('probe_*.hpp')),*sorted((project/'web').glob('*')),project/'tools/build_web_probe.py',project/'tools/build_web_shaders.py',project/'tools/web_shader_compiler.cpp',project/'tools/web-shader/CMakeLists.txt',project/'tools/test_shader_runtime.cpp',project/'tools/test_canvas_runtime.cpp']})
    (output/'build.json').write_text(json.dumps(metadata,indent=2)+'\n');print(json.dumps({key:metadata[key] for key in ('architecture','wasmBytes','embeddedGameAssets')}))
    return 0


if __name__=='__main__':
    try:raise SystemExit(main())
    except (OSError,ValueError,subprocess.CalledProcessError) as error:raise SystemExit(str(error))
