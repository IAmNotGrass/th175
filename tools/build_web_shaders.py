#!/usr/bin/env python3
"""Build Khronos HLSL -> ESSL tools as Wasm; no game/extraction input required."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import tarfile
import tempfile
import urllib.request

SOURCES=[
    ('glslang','168d452a4f460d24b588fed08477a81c44ee27a1','c167b2474af06cbab93abae8249efaf88fb79a09f30488e2a24d399e4258ce7a','glslang'),
    ('SPIRV-Tools','b707790a898e44038547df54580022fc1cf89c3d','05d8af89737bde57571c48dbd36714c9f520a69623e14de72c3be6b600e277d6','spirv-tools'),
    ('SPIRV-Headers','29981f65241605e08b0ede4cfeb999fe3b723c6a','232899f1ad4104fb5bc377b94596c7621575eee62ad9a9e8f929b63a7dd8a7ad','spirv-headers'),
    ('SPIRV-Cross','6c09849fe88c48eaed08413aa022aaa136a3a057','b81b9956289950570953738e666a031ca32ff64e4fc925eba89f227c42109518','spirv-cross'),
]

def windows_tar_member(member, path):
    checked = tarfile.data_filter(member, path)
    if checked is not None:
        # Extended-length Windows paths require backslash separators.
        return checked.replace(name=checked.name.replace('/', '\\'))
    return None


def extraction_root_for(root):
    extraction_root = root.resolve()
    if os.name == 'nt':
        # Some upstream shader fixture paths exceed Windows MAX_PATH.
        absolute = str(extraction_root)
        if not absolute.startswith('\\\\?\\'):
            if absolute.startswith('\\\\'):
                absolute = 'UNC\\' + absolute[2:]
            extraction_root = Path('\\\\?\\' + absolute)
    return extraction_root


def cache_directory(path):
    """Whether an existing path is an ordinary, non-linked directory."""
    try:
        info = path.lstat()
    except FileNotFoundError:
        return False
    reparse = getattr(info, 'st_file_attributes', 0) & getattr(stat, 'FILE_ATTRIBUTE_REPARSE_POINT', 0)
    if not stat.S_ISDIR(info.st_mode) or reparse:
        raise ValueError(f'Invalid shader source directory: {path}; existing cache preserved')
    return True


def source_tree_identity(directory):
    entries = {}

    def visit(path):
        name = path.relative_to(directory).as_posix()
        info = path.lstat()
        mode = info.st_mode
        if stat.S_ISLNK(mode):
            entries[name] = ('link', os.readlink(path))
        elif getattr(info, 'st_file_attributes', 0) & getattr(stat, 'FILE_ATTRIBUTE_REPARSE_POINT', 0):
            raise ValueError(f'Unexpected shader source reparse entry: {name}')
        elif stat.S_ISDIR(mode):
            entries[name] = ('directory',)
            for child in sorted(path.iterdir()):
                visit(child)
        elif stat.S_ISREG(mode):
            digest = hashlib.sha256()
            with path.open('rb') as stream:
                while block := stream.read(1024 * 1024):
                    digest.update(block)
            executable = bool(mode & stat.S_IXUSR) if os.name == 'posix' else None
            entries[name] = ('file', executable, digest.hexdigest())
        else:
            raise ValueError(f'Unexpected shader source entry: {name}')

    visit(directory)
    return entries


def ensure_source_directory(archive, directory):
    """Validate a prepared cache against an already verified archive.

    Callers must serialize writers. Names, types, file bytes, literal links and
    the POSIX file owner-executable bit are checked, not other modes, timestamp,
    owner or hard-link inode identity.
    """
    extraction_root = extraction_root_for(directory.parent)
    cached = extraction_root / directory.name
    cache_directory(cached)
    with tempfile.TemporaryDirectory(dir=extraction_root) as staging:
        with tarfile.open(archive) as source:
            source.extractall(staging, filter=windows_tar_member if os.name == 'nt' else 'data')
        reference = Path(staging) / directory.name
        if not cache_directory(reference):
            raise ValueError(f'Shader archive does not contain {directory.name}')
        expected = source_tree_identity(reference)
        if cache_directory(cached):
            actual = source_tree_identity(cached)
            changes = sorted(name for name in expected.keys() | actual.keys()
                             if expected.get(name) != actual.get(name))
            if changes:
                raise ValueError(f'Shader source tree differs from pinned archive: {directory.name}: '
                                 f'{", ".join(changes)}; existing cache preserved')
        else:
            reference.replace(cached)
    return directory


def build_environment(sdk):
    """Resolve the directly invoked tools before preparing dependency sources."""
    if sdk is None:
        raise ValueError('Emscripten SDK path is required')
    emcmake = sdk / 'upstream/emscripten/emcmake.py'
    config = sdk / '.emscripten'
    if not emcmake.is_file():
        raise ValueError(f'Emscripten emcmake.py missing: {emcmake}')
    if not config.is_file():
        raise ValueError(f'Emscripten configuration missing: {config}')
    env = os.environ.copy()
    env.update(EMSDK=str(sdk), EM_CONFIG=str(config))
    cmake = shutil.which('cmake', path=env.get('PATH', os.defpath))
    if cmake is None:
        raise ValueError('CMake executable not found on PATH')
    return env, str(emcmake), str(Path(cmake).absolute())


def publish_tools(target, output, directories, metadata):
    """Publish one complete ordinary tool output, with the completion record last.

    Callers must serialize publication to the same output and keep the inputs
    stable. A failed replacement may leave some new files, but must not leave
    an old completion record.
    """
    tool_names = tuple(name + '.' + suffix
                       for name in ('shader-compiler', 'shader-compiler-node')
                       for suffix in ('mjs', 'wasm'))
    files = [(target / name, Path(name)) for name in tool_names]
    if len(directories) != 4:
        raise ValueError('Shader tool publication requires four dependency directories')
    for name, directory in zip(('glslang', 'spirv-tools', 'spirv-headers', 'spirv-cross'), directories):
        preferred = directory / 'LICENSE.txt'
        license_file = preferred if preferred.exists() or preferred.is_symlink() else directory / 'LICENSE'
        files.append((license_file, Path('licenses') / (name + '.txt')))
    for source, relative in files:
        if source.is_symlink() or not source.is_file() or not source.stat().st_size:
            raise ValueError(f'Shader tool output or license missing/empty: {source} ({relative})')

    licenses = output / 'licenses'
    for directory in (output, licenses):
        if directory.is_symlink() or (directory.exists() and not directory.is_dir()):
            raise ValueError(f'Invalid shader tool output directory: {directory}')
    marker = output / 'shader-tools.json'
    for destination in (marker, *(output / relative for _, relative in files)):
        if destination.is_symlink() or (destination.exists() and not destination.is_file()):
            raise ValueError(f'Invalid shader tool output file: {destination}')

    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='shader-publish-', dir=output.parent) as temporary:
        staging = Path(temporary)
        (staging / 'licenses').mkdir()
        for source, relative in files:
            shutil.copyfile(source, staging / relative)
        for _, relative in files:
            staged = staging / relative
            if staged.is_symlink() or not staged.is_file() or not staged.stat().st_size:
                raise ValueError(f'Staged shader tool output or license missing/empty: {relative}')
        if metadata.get('wasmBytes') != (staging / 'shader-compiler.wasm').stat().st_size:
            raise ValueError('Shader tool output size changed before publication')
        staged_marker = staging / marker.name
        staged_marker.write_text(json.dumps(metadata, indent=2) + '\n')

        output.mkdir(parents=True, exist_ok=True)
        licenses.mkdir(exist_ok=True)
        marker.unlink(missing_ok=True)
        for _, relative in files:
            (staging / relative).replace(output / relative)
        staged_marker.replace(marker)



def tool_build_directory(project, sdk):
    """Keep CMake configuration state separate for each selected SDK path."""
    selection = json.dumps([str(sdk), str(sdk.absolute())], separators=(',', ':'))
    identity = hashlib.sha256(selection.encode()).hexdigest()
    return project / 'work/web-shader-build' / identity


def build(project,sdk,output):
    env, emcmake, cmake = build_environment(sdk)
    root=Path(os.environ.get('TH175_VENDOR') or project/'work/vendor').resolve()/'shader-sources';root.mkdir(parents=True,exist_ok=True)
    directories=[]
    for name,commit,digest,archive_name in SOURCES:
        archive=root/(archive_name+'.tar.gz')
        if not archive.exists():
            temporary=archive.with_suffix('.partial')
            with urllib.request.urlopen(f'https://codeload.github.com/KhronosGroup/{name}/tar.gz/{commit}',timeout=60) as response,temporary.open('wb') as stream:shutil.copyfileobj(response,stream)
            temporary.replace(archive)
        if hashlib.sha256(archive.read_bytes()).hexdigest()!=digest:raise ValueError(name+' archive checksum mismatch')
        directory=root/(name+'-'+commit)
        directories.append(ensure_source_directory(archive, directory))
    target=tool_build_directory(project,sdk)
    subprocess.run([sys.executable,emcmake,cmake,'-S',str(project/'tools/web-shader'),'-B',str(target),'-G','Ninja','-DCMAKE_BUILD_TYPE=Release','-DCMAKE_CXX_FLAGS=-O2 -fwasm-exceptions','-DCMAKE_C_FLAGS=-O2 -fwasm-exceptions',f'-DGLSLANG_SOURCE={directories[0]}',f'-DCROSS_SOURCE={directories[3]}',f'-DTOOLS_SOURCE={directories[1]}',f'-DHEADERS_SOURCE={directories[2]}'],env=env,check=True)
    subprocess.run([cmake,'--build',str(target),'--target','shader-compiler','shader-compiler-node','--parallel','4'],env=env,check=True)
    metadata=dict(schema='th175/web-shader-tools/1',embeddedGameAssets=False,sources=[dict(name=n,commit=c,archiveSha256=h) for n,c,h,_ in SOURCES],sourceSha256=hashlib.sha256((project/'tools/web_shader_compiler.cpp').read_bytes()+(project/'tools/web-shader/CMakeLists.txt').read_bytes()).hexdigest(),wasmBytes=(target/'shader-compiler.wasm').stat().st_size)
    publish_tools(target, output, directories, metadata)
    print('WEB_SHADER_TOOLS '+json.dumps(metadata),flush=True)

if __name__=='__main__':
    project=Path(__file__).resolve().parent.parent
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk',type=Path,default=project/'work/vendor/emsdk')
    parser.add_argument('--output',type=Path,default=project/'work/web-probe')
    args=parser.parse_args();build(project,args.sdk.resolve(),args.output.resolve())
