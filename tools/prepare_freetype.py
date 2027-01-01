#!/usr/bin/env python3
"""Fetch pinned upstream FreeType 2.10.4 source into work/vendor, with no system installation.

The original font_ft.avs links FreeType statically; its glyph coverage matches
2.10.4 texel for texel and differs from 2.10.0 and from 2.11.1 and later (notes/28
round 13), so the port builds this version from source with its default
configuration (include/freetype/config/ftmodule.h and ftoption.h as shipped).
`objects()` compiles the library for a given compiler (the Linux host, the web
build) and keeps the objects until the source, command, selected compiler driver or tracked SDK settings change."""
import argparse
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import stat
import subprocess
import sys
import tarfile
import tempfile
import urllib.request

CACHE_SCHEMA = 4
VERSION = '2.10.4'
SHA256 = '86a854d8905b19698bbc8f23b860bc104246ce4854dcea8e3b0fb21284f75784'
URL = f'https://download.savannah.gnu.org/releases/freetype/freetype-{VERSION}.tar.xz'
# docs/INSTALL.ANY of 2.10.4: the base layer and every module of the default ftmodule.h.
SOURCES = [f'src/base/{name}.c' for name in (
    'ftsystem', 'ftinit', 'ftdebug', 'ftbase', 'ftbbox', 'ftbdf', 'ftbitmap', 'ftcid', 'ftfstype', 'ftgasp', 'ftglyph',
    'ftgxval', 'ftmm', 'ftotval', 'ftpatent', 'ftpfr', 'ftstroke', 'ftsynth', 'fttype1', 'ftwinfnt')] + [
    'src/autofit/autofit.c', 'src/bdf/bdf.c', 'src/cff/cff.c', 'src/cid/type1cid.c', 'src/gzip/ftgzip.c', 'src/lzw/ftlzw.c',
    'src/pcf/pcf.c', 'src/pfr/pfr.c', 'src/psaux/psaux.c', 'src/pshinter/pshinter.c', 'src/psnames/psnames.c',
    'src/raster/raster.c', 'src/sfnt/sfnt.c', 'src/smooth/smooth.c', 'src/truetype/truetype.c', 'src/type1/type1.c',
    'src/type42/type42.c', 'src/winfonts/winfnt.c']


def root(vendor):
    return vendor / f'freetype-{VERSION}'


def tree_contents(directory):
    """Relative names, types, modes and bytes of an unpacked source tree."""
    entries = {}

    def visit(path):
        name = path.relative_to(directory).as_posix()
        mode = path.lstat().st_mode
        permissions = stat.S_IMODE(mode)
        if stat.S_ISLNK(mode):
            entries[name] = ('link', os.readlink(path))
        elif stat.S_ISDIR(mode):
            entries[name] = ('directory', permissions)
            for child in sorted(path.iterdir()):
                visit(child)
        elif stat.S_ISREG(mode):
            entries[name] = ('file', permissions, hashlib.sha256(path.read_bytes()).hexdigest())
        else:
            raise ValueError(f'Unexpected FreeType source entry: {name}')

    visit(directory)
    return entries


def prepare(vendor):
    """Prepare upstream source, preserving an existing cache on mismatch.

    Callers must serialize writers. Archive identity is independent of the
    later object-cache fingerprint.
    """
    vendor = vendor.resolve(); vendor.mkdir(parents=True, exist_ok=True)
    archive = vendor / f'freetype-{VERSION}.tar.xz'
    if not archive.exists():
        temporary = archive.with_suffix('.partial')
        with urllib.request.urlopen(URL, timeout=60) as response, temporary.open('wb') as output:
            while block := response.read(1024 * 1024): output.write(block)
        temporary.replace(archive)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != SHA256:
        raise ValueError('FreeType archive checksum mismatch')
    destination = root(vendor)
    with tempfile.TemporaryDirectory(prefix='freetype-reference-', dir=vendor) as temporary:
        reference = Path(temporary) / destination.name
        with tarfile.open(archive, 'r:xz') as source:
            source.extractall(temporary, filter='data')
        if (not reference.is_dir() or reference.is_symlink()
                or any(not (reference / name).is_file() for name in SOURCES)
                or not (reference / 'include/ft2build.h').is_file()):
            raise ValueError('FreeType source tree is incomplete')
        if destination.exists() or destination.is_symlink():
            if not destination.is_dir() or destination.is_symlink():
                raise ValueError('FreeType source tree differs from pinned archive; existing cache preserved')
            expected, actual = tree_contents(reference), tree_contents(destination)
            changes = sorted(name for name in expected.keys() | actual.keys()
                             if expected.get(name) != actual.get(name))
            if changes:
                raise ValueError(f'FreeType source tree differs from pinned archive: {", ".join(changes)}; existing cache preserved')
        else:
            reference.rename(destination)
    return destination


def driver_identity(executable):
    selected = Path(executable).absolute()
    driver = selected.resolve(strict=True)
    digest = hashlib.sha256()
    with driver.open('rb') as stream:
        while block := stream.read(1024 * 1024):
            digest.update(block)
    return {'selected_path': str(selected), 'driver_path': str(driver),
            'driver_sha256': digest.hexdigest()}


def emscripten_settings(driver_script, compiler, env):
    """Hash explicit settings for the SDK layout used by the Web build."""
    script = Path(driver_script['driver_path'])
    sdk = script.parents[2]
    config = sdk / '.emscripten'
    effective = os.environ if env is None else env
    keys = ('EM_CONFIG', 'EMCC_CFLAGS')
    if os.name == 'nt' and any(key.upper() in keys and key not in keys for key in effective):
        return None
    flags = effective.get('EMCC_CFLAGS')
    try:
        arguments = [*compiler[2:], *shlex.split(flags or '')]
    except ValueError:
        return None
    if any(arg == '--em-config' or arg.startswith('--em-config=') for arg in arguments):
        return None
    selected = effective.get('EM_CONFIG')
    # A default, alternative, inline or linked config may depend on data
    # outside this SDK. Allow the compiler to handle it, but do not reuse
    # or advertise a cache identity we cannot establish here.
    if selected != os.fspath(config):
        return None
    try:
        if config.is_symlink() or not config.is_file() or config.resolve(strict=True) != config:
            return None
        content = hashlib.sha256(config.read_bytes()).hexdigest()
    except OSError:
        return None
    return {'config_path_sha256': hashlib.sha256(os.fsencode(config)).hexdigest(),
            'config_sha256': content,
            'cflags_sha256': None if flags is None else hashlib.sha256(os.fsencode(flags)).hexdigest()}


def gcc_has_external_includes(identity, env):
    """Recognize the native GCC C compiler's untracked external include paths."""
    if not sys.platform.startswith('linux'):
        return False
    selected = Path(identity['selected_path']).name
    driver = Path(identity['driver_path']).name
    gcc_name = r'gcc(?:-[0-9]+(?:\.[0-9]+)*)?'
    if not re.fullmatch(gcc_name, selected):
        return False
    if not re.fullmatch(r'(?:[A-Za-z0-9_]+-linux-gnu-)?' + gcc_name, driver):
        return False
    effective = os.environ if env is None else env
    return any(effective.get(name) for name in ('CPATH', 'C_INCLUDE_PATH'))


def compiler_fingerprint(compiler, env):
    """Identify the selected compiler driver and tracked explicit SDK settings."""
    search_path = os.environ.get('PATH', os.defpath) if env is None else env.get('PATH', os.defpath)
    executable = shutil.which(compiler[0], path=search_path)
    if executable is None:
        raise FileNotFoundError(f'Compiler not found: {compiler[0]}')
    identity = driver_identity(executable)
    if gcc_has_external_includes(identity, env):
        # These directories are outside the captured sources. Their contents
        # may change even when the search path has not.
        identity['gcc_external_includes'] = True
    # A Python-launched compiler such as emcc.py has an explicit driver script.
    python_driver = any(re.fullmatch(r'python(?:[0-9]+(?:\.[0-9]+)*)?(?:\.exe)?', Path(path).name.lower())
                        for path in (identity['selected_path'], identity['driver_path']))
    if python_driver and len(compiler) > 1 and Path(compiler[1]).suffix == '.py':
        identity['driver_script'] = driver_identity(compiler[1])
        script = identity['driver_script']
        if Path(script['driver_path']).parts[-3:] == ('upstream', 'emscripten', 'emcc.py'):
            identity['emscripten_settings'] = emscripten_settings(script, compiler, env)
    version = subprocess.run([*compiler, '--version'], env=env, check=True,
                             stdout=subprocess.PIPE, stderr=subprocess.STDOUT).stdout
    identity['version_sha256'] = hashlib.sha256(version).hexdigest()
    return identity


def objects(source_root, out, compiler, env=None, jobs=8):
    """Compile SOURCES with `compiler` (a command list ending before the file
    arguments) into `out`; reuse them while the tracked inputs are the same."""
    out.mkdir(parents=True, exist_ok=True)
    identity = compiler_fingerprint(compiler, env)
    cacheable = (identity.get('emscripten_settings', True) is not None
                 and not identity.get('gcc_external_includes', False))
    files = []
    for path in sorted(source_root.rglob('*')):
        if path.suffix in ('.c', '.h') and path.is_file():
            files.append((path.relative_to(source_root).as_posix(),
                          hashlib.sha256(path.read_bytes()).hexdigest()))
    # Keep the spelling given to the compiler as well as the working directory.
    path_context = {'source_argument': str(source_root), 'cwd': str(Path.cwd())}
    inputs = json.dumps([CACHE_SCHEMA, compiler, identity, path_context, files],
                        sort_keys=True, separators=(',', ':'))
    stamp = out / 'freetype.json'
    fingerprint = hashlib.sha256(inputs.encode()).hexdigest()
    result = [out / (Path(name).stem + '.o') for name in SOURCES]
    if stamp.is_symlink():
        raise ValueError('FreeType object-cache stamp is a symbolic link; existing link preserved')
    previous = {}
    if cacheable and stamp.is_file():
        try:
            previous = json.loads(stamp.read_text(encoding='utf-8'))
        except (json.JSONDecodeError, UnicodeDecodeError):
            pass
        if not isinstance(previous, dict):
            previous = {}
    if (cacheable and previous.get('schema') == CACHE_SCHEMA and previous.get('fingerprint') == fingerprint
            and all(p.is_file() for p in result)):
        return result
    stamp.unlink(missing_ok=True)
    command = lambda name, obj: [*compiler, '-DFT2_BUILD_LIBRARY', '-I', str(source_root / 'include'), '-c', str(source_root / name), '-o', str(obj)]
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        for future in [pool.submit(subprocess.run, command(name, obj), env=env, check=True) for name, obj in zip(SOURCES, result)]:
            future.result()
    if cacheable:
        stamp.write_text(json.dumps({'schema': CACHE_SCHEMA, 'fingerprint': fingerprint, 'version': VERSION, 'compiler': compiler}, indent=2) + '\n')
    return result


def main():
    project = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--vendor', type=Path, default=project / 'work/vendor')
    args = parser.parse_args()
    destination = prepare(args.vendor)
    print(f'FreeType {VERSION} archive verified: {SHA256}; source ready: {destination}')


if __name__ == '__main__': main()
