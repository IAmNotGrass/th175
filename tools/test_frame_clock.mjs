// Builds and runs tools/test_frame_clock.cpp (the browser loop's 60 Hz clock) with the host's C++
// compiler: CXX, or g++. The launcher's presentation check runs this from ports/th175.
import {execFileSync} from 'node:child_process';
import {mkdtempSync, rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join, resolve} from 'node:path';
import {fileURLToPath} from 'node:url';

const tools = fileURLToPath(new URL('.', import.meta.url));
const temp = mkdtempSync(join(tmpdir(), 'th175-frame-clock-'));
try {
  const program = join(temp, process.platform === 'win32' ? 'test.exe' : 'test');
  execFileSync(process.env.CXX || 'g++', ['-std=c++17', '-O2', '-UNDEBUG', '-I', tools,
    resolve(tools, 'test_frame_clock.cpp'), '-o', program], {stdio: 'inherit', windowsHide: true, timeout: 60000});
  const out = execFileSync(program, [], {encoding: 'utf8', windowsHide: true, timeout: 60000});
  if (!out.includes('FRAME_CLOCK_OK')) throw new Error('frame clock test did not finish');
  process.stdout.write(out);
} finally {
  rmSync(temp, {recursive: true, force: true});
}
