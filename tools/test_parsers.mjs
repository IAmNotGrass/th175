// Builds and runs tools/test_regex.cpp and tools/test_number.cpp: the host's own answers for
// _regex_match/_regex_search and for timeline numbers must be the C++ library's. The reference
// has to be the library the web build links, so both are compiled with the project's em++
// (EMXX, or work/vendor/emsdk, with absolute paths: a different config path makes Emscripten
// clear its whole cache) and run in Node. Without Emscripten the host's CXX (or g++) is used.
import {execFileSync} from 'node:child_process';
import {existsSync, mkdtempSync, rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join, resolve} from 'node:path';
import {fileURLToPath} from 'node:url';

const tools = fileURLToPath(new URL('.', import.meta.url));
const emsdk = resolve(tools, '../work/vendor/emsdk');
const emxx = process.env.EMXX || (existsSync(join(emsdk, 'upstream/emscripten/em++')) ? join(emsdk, 'upstream/emscripten/em++') : '');
const temp = mkdtempSync(join(tmpdir(), 'th175-parsers-'));
try {
  for (const [name, done] of [['test_regex', 'REGEX_OK'], ['test_number', 'NUMBER_OK']]) {
    const source = resolve(tools, name + '.cpp');
    let out;
    if (emxx) {
      const program = join(temp, name + '.js');
      const env = process.env.EMXX ? process.env : {...process.env, EMSDK: emsdk, EM_CONFIG: join(emsdk, '.emscripten')};
      execFileSync(emxx, ['-std=c++17', '-O2', '-fwasm-exceptions', '-I', tools, source, '-o', program],
        {stdio: 'inherit', env, windowsHide: true, timeout: 300000});
      out = execFileSync(process.execPath, [program], {encoding: 'utf8', windowsHide: true, timeout: 300000});
    } else {
      const program = join(temp, process.platform === 'win32' ? name + '.exe' : name);
      execFileSync(process.env.CXX || 'g++', ['-std=c++17', '-O2', '-I', tools, source, '-o', program],
        {stdio: 'inherit', windowsHide: true, timeout: 300000});
      out = execFileSync(program, [], {encoding: 'utf8', windowsHide: true, timeout: 300000});
    }
    process.stdout.write(out);
    if (!out.includes(done)) throw new Error(name + ' did not finish');
  }
} finally {
  rmSync(temp, {recursive: true, force: true});
}
