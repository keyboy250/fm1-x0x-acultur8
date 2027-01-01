import { createInterface } from 'node:readline/promises';
import { fileURLToPath } from 'node:url';
import { runInstaller } from './installer-cli.mjs';
import { startBackend } from './winmm-backend.mjs';

const worker = fileURLToPath(new URL('native_midi_worker.py', import.meta.url));
const flags = ['-B', '-X', 'utf8', '-u'];
const bootstrap = "import runpy,sys; from pathlib import Path; " +
  "entry,deps=sys.argv[1:3]; sys.path[:0]=[str(Path(entry).parent),deps]; " +
  "sys.argv=[entry,*sys.argv[3:]]; runpy.run_path(entry,run_name='__main__')";
try {
  if (process.platform !== 'win32') throw new Error('This updater uses Windows WinMM');
  await runInstaller(process.argv.slice(2), {
    localAppData: process.env.LOCALAPPDATA,
    print: console.log,
    makeBackend({ python, 'python-deps': dependencies }, mode) {
      const args = dependencies ? [...flags, '-c', bootstrap, worker, dependencies] : [...flags, worker];
      return startBackend(python, args, mode);
    },
    async ask(prompt) {
      if (!process.stdin.isTTY || !process.stdout.isTTY) throw new Error('Installation requires an attended terminal');
      const terminal = createInterface({ input: process.stdin, output: process.stdout });
      try {
        return await terminal.question(prompt);
      } finally {
        terminal.close();
      }
    },
  });
} catch (error) {
  console.error(error.message);
  process.exitCode = 1;
}
