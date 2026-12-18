#!/usr/bin/env node
// The launcher's build of th175 (eagler-touhou: launcher/scripts/build-runtime.mjs
// --game=th175, which runs this from ports/th175 with EMSDK set). Builds the browser host
// with tools/build_web_probe.py (no game files) and assembles the directory Runtime in
// build-eagler/: th175.html, the launcher shell, the host, the shader compiler, the package
// reader, the audio output (AudioWorklet), licences, manifest.json and runtime-files.json, and
// inside the eagler-touhou tree its replay player (common/browser/local-replay.mjs).
// Inside the eagler-touhou tree it also runs the launcher's own Runtime checks; on its own it
// only builds.
//
//   EMSDK=/path/to/emsdk [TH175_VENDOR=/path/to/vendor] node tools/build-eagler.mjs
//   node tools/build-eagler.mjs --print-inputs
import {spawnSync} from 'node:child_process';
import {createHash} from 'node:crypto';
import {copyFileSync, existsSync, mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync} from 'node:fs';
import {dirname, resolve} from 'node:path';
import {pathToFileURL} from 'node:url';

const root = resolve(import.meta.dirname, '..');
const launcherLib = resolve(root, '../../launcher/lib');
const inMonorepo = existsSync(resolve(launcherLib, 'runtime-release.mjs'));
const sources = ['tools/entry_probe.cpp', 'tools/probe_squtil.cpp', 'tools/web_png_decoder.cpp'];
const flags = ['-O3', '-flto', '-g2', '-ffp-contract=off', '-mno-nontrapping-fptoint', '-fno-strict-aliasing', '-fwasm-exceptions',
  '--use-port=sdl3', '--use-port=vorbis', '-std=c++17', '-DTH175_SDL', '-DSQ_EXCLUDE_DEFAULT_MEMFUNCTIONS',
  '-sMODULARIZE=1', '-sEXPORT_ES6=1', '-sMIN_WEBGL_VERSION=2', '-sMAX_WEBGL_VERSION=2'];
const runtimeFiles = ['th175.html', 'eagler-shell.mjs', 'launcher-input.mjs', 'packages.mjs', 'package-worker.mjs', 'shader-runtime.mjs',
  'shader-compiler.mjs', 'shader-compiler.wasm', 'th175.mjs', 'th175.wasm',
  'png-warmup.mjs', 'png-worker.mjs', 'png-decoder.mjs', 'png-decoder.wasm', 'audio-output.mjs', 'audio-worklet.mjs'];

if (process.argv.includes('--print-inputs')) {
  if (!inMonorepo) throw Error('--print-inputs needs the eagler-touhou tree (tools/build/runtime-inputs.mjs)');
  const {headerInputs, printRuntimeInputs} = await import(pathToFileURL(resolve(root, '../../tools/build/runtime-inputs.mjs')).href);
  const web = readdirSync(resolve(root, 'web')).map(name => resolve(root, 'web', name));
  await printRuntimeInputs({workspace: root, root, sources,
    headers: [...headerInputs(resolve(root, 'tools')).filter(path => /[\\/](?:probe_[^\\/]+|frame_clock)\.hpp$/.test(path)), ...web,
      ...['build_web_probe.py', 'build_web_shaders.py', 'web_shader_compiler.cpp', 'web-shader/CMakeLists.txt', 'build-eagler.mjs',
        'prepare_freetype.py', 'prepare_giflib.py', 'prepare_squirrel.py', 'run_entry_probe.py'].map(name => resolve(root, 'tools', name)),
      resolve(root, '../../common/include/eagler/audio/WebSfx.hpp')],
    flags});
}

const sdk = process.env.TH175_EMSDK || process.env.EMSDK;
if (!sdk) throw Error('Set EMSDK, or build through eagler-touhou with --emsdk');
const python = process.env.TH_PYTHON || process.env.PYTHON || (process.platform === 'win32' ? 'python' : 'python3');
const web = resolve(root, 'build/web'), output = resolve(root, 'build-eagler');
const run = spawnSync(python, ['-I', resolve(root, 'tools/build_web_probe.py'), '--sdk', sdk, '--assets', 'none', '--work', web],
  {stdio: 'inherit', env: process.env, windowsHide: true});
if (run.error) throw run.error;
if (run.status !== 0) throw Error('TH175 web build failed: ' + run.status);

rmSync(output, {recursive: true, force: true});
mkdirSync(resolve(output, 'licenses'), {recursive: true});
for (const name of runtimeFiles) copyFileSync(resolve(web, name), resolve(output, name));
// The launcher's replay player, which web/eagler-shell.mjs drives in the replay workspace.
if (inMonorepo) copyFileSync(resolve(root, '../../common/browser/local-replay.mjs'), resolve(output, 'local-replay.mjs'));
// Licences of the host, shader compiler and worker decoder.
const vendors = resolve(process.env.TH175_VENDOR || resolve(root, 'work/vendor'));
const ports = resolve(sdk, 'upstream/emscripten/cache/ports');
const licences = {
  'th175.txt': resolve(root, 'LICENSE'),
  'squirrel.txt': resolve(vendors, 'squirrel-3.1/COPYRIGHT'),
  'freetype.txt': resolve(vendors, 'freetype-2.10.4/docs/FTL.TXT'),
  'giflib.txt': resolve(vendors, 'giflib-6.1.3/COPYING'),
  'sdl3.txt': resolve(ports, 'sdl3/SDL-release-3.4.2/LICENSE.txt'),
  'libogg.txt': resolve(ports, 'ogg/libogg-1.3.5/COPYING'),
  'libvorbis.txt': resolve(ports, 'vorbis/libvorbis-1.3.7/COPYING'),
};
for (const name of readdirSync(resolve(web, 'licenses'))) licences[name] = resolve(web, 'licenses', name);
for (const [name, path] of Object.entries(licences)) {
  if (!existsSync(path)) throw Error('licence not found: ' + path);
  copyFileSync(path, resolve(output, 'licenses', name));
}

// The build's identity in the shell's runtime-info: the source commit and the host's hash.
const commit = spawnSync('git', ['-C', root, 'log', '-1', '--format=%H', '--', '.'], {encoding: 'utf8'}).stdout?.trim() || null;
const wasm = createHash('sha256').update(readFileSync(resolve(output, 'th175.wasm'))).digest('hex');
const identity = {version: commit ? commit.slice(0, 12) : 'local', sourceCommit: commit, wasmSha256: wasm, completeGame: true};
const shell = resolve(output, 'eagler-shell.mjs'), marker = "/*TH175_EAGLER_BUILD*/{version:'development',completeGame:true}";
const text = readFileSync(shell, 'utf8');
if (text.split(marker).length !== 2) throw Error('eagler-shell.mjs build marker not found');
writeFileSync(shell, text.replace(marker, JSON.stringify(identity)));
writeFileSync(resolve(output, 'manifest.json'), JSON.stringify({game: 'th175', protocol: 'eagler-touhou/1', version: identity.version,
  features: {thprac: false, languages: false, focusHitbox: false}}, null, 2) + '\n');

// runtime-files.json lists every file with its size and SHA-256, as the launcher packs it.
const files = {}, scripts = [];
const walk = (directory = '') => {
  for (const entry of readdirSync(resolve(output, directory), {withFileTypes: true}).sort((a, b) => a.name.localeCompare(b.name))) {
    const name = directory ? `${directory}/${entry.name}` : entry.name;
    if (entry.isDirectory()) { walk(name); continue; }
    if (name === 'runtime-files.json') continue;
    const bytes = readFileSync(resolve(output, name));
    files[name] = {bytes: bytes.length, sha256: createHash('sha256').update(bytes).digest('hex')};
    if (/\.(?:html|m?js)$/.test(name)) scripts.push({name, source: bytes.toString('utf8')});
  }
};
walk();
if (inMonorepo) {
  const load = name => import(pathToFileURL(resolve(launcherLib, name)).href);
  const {runtimeFileNames, directoryFeatureAttestation} = await load('runtime-release.mjs');
  const {assertRuntimeDataShell} = await load('runtime-data-provider.mjs');
  const {assertRuntimeProtocolSources} = await load('runtime-protocol-shell.mjs');
  runtimeFileNames('th175', files);
  await directoryFeatureAttestation('th175', output);
  assertRuntimeDataShell(readFileSync(resolve(output, 'th175.html'), 'utf8'), 'th175', 'normal');
  assertRuntimeProtocolSources(scripts, 'th175', 'normal');
}
writeFileSync(resolve(output, 'runtime-files.json'), JSON.stringify({schema: 'eagler-touhou/runtime-directory/1', files}, null, 2) + '\n');
console.log(`TH175 Runtime: ${Object.keys(files).length} files in ${output}${inMonorepo ? ', launcher checks passed' : ''}`);
