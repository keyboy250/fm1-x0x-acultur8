import { randomUUID } from 'node:crypto';
import { readFile } from 'node:fs/promises';
import path from 'node:path';
import { parseArgs } from 'node:util';
import { installCandidate, inspectCandidate } from './public-session.mjs';
import { validatePackage } from './windows-updater.mjs';

export async function runInstaller(argv, { makeBackend, ask, print, localAppData }) {
  const { values, positionals } = parseArgs({
    args: argv,
    options: { python: { type: 'string', default: 'python' }, 'python-deps': { type: 'string' } },
    allowPositionals: true,
  });
  const [command, filename] = positionals;
  if (positionals.length !== 2 || !['inspect', 'install'].includes(command)) {
    throw new Error('Usage: node fm1-updater.mjs <inspect|install> <pinned-fwsc> [--python <path>]');
  }
  if (command === 'install' && !path.isAbsolute(localAppData || '')) {
    throw new Error('Windows LocalAppData is required for the update journal');
  }
  const firmware = await readFile(filename);
  validatePackage(firmware);
  const transport = makeBackend(values, command === 'install' ? 'attended-install' : 'identity-only');
  let result;
  try {
    if (command === 'inspect') {
      const { snapshot, ...plan } = await inspectCandidate(transport, firmware);
      result = { ...plan, status: 'PASS_READ_ONLY_INSTALL_REVIEW' };
    } else {
      const session = randomUUID();
      const journalRoot = path.join(localAppData, '3loomin8', 'firmware-updates');
      let custody;
      const receipt = await installCandidate({
        transport, firmware, journalRoot, operatorSession: session,
        async confirmCustody(phase, plan) {
          if (phase === 'application') {
            print(`Detected ${plan.source} on ${plan.port}. The target is ${plan.target}.`);
            print(`Update records are kept under ${journalRoot}.`);
            print('Verify HOME with playback stopped and REC off. Close other MIDI clients and disconnect any other FM‑1.');
            print('Keep this same unit and cable in view and connected throughout the update.');
            if (await ask('Type INSTALL to start the firmware update, or press Enter to exit. ') !== 'INSTALL') {
              throw new Error('Installation canceled before any update command');
            }
            custody = { session, originalDisconnected: true, directCableUnchanged: true, secondUnitInSight: true };
          }
          return custody;
        },
      });
      result = { status: 'FIRMWARE_IDENTITY_VERIFIED', ...receipt };
    }
  } finally {
    await transport.close();
  }
  print(JSON.stringify(result, null, 2));
  return result;
}
