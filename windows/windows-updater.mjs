import { createHash } from 'node:crypto';
import { Link, handshake, UPGRADE, Updater } from './ota-core.mjs';
import { logicalImage, productOf } from './package.mjs';
import { packageSha256, sourceIdentities, targetIdentity } from './release-pin.mjs';

export function validatePackage(firmware) {
  const raw = Uint8Array.from(firmware);
  const sha256 = createHash('sha256').update(raw).digest('hex');
  if (sha256 !== packageSha256 || productOf(raw) !== targetIdentity) {
    throw new Error('Package pin mismatch');
  }
  return logicalImage(raw);
}

export async function withMidi(access, route, expectedIdentity, action) {
  const input = access.inputs.get(route?.inputId);
  const output = access.outputs.get(route?.outputId);
  if (!input || !output || input.state !== 'connected' || output.state !== 'connected' ||
      input.connection !== 'closed' || output.connection !== 'closed') {
    throw new Error('Selected MIDI ports must be connected and closed');
  }
  let link;
  try {
    await input.open();
    await output.open();
    link = new Link(input, output);
    const identity = await handshake(link, 1);
    if (!identity?.text || (expectedIdentity && identity.text !== expectedIdentity)) {
      throw new Error('Selected route reported an unexpected identity');
    }
    return await action(link, identity.text);
  } finally {
    link?.close();
    const outcomes = await Promise.allSettled([
      Promise.resolve().then(() => input.close()),
      Promise.resolve().then(() => output.close()),
    ]);
    if (outcomes.some(result => result.status !== 'fulfilled') ||
        input.connection !== 'closed' || output.connection !== 'closed') {
      throw new Error('MIDI port cleanup could not be confirmed');
    }
  }
}

export async function runUpdate({ access, firmware, source, resolveRoute, recordIntent, routeBinding }) {
  if (!sourceIdentities.includes(source)) throw new Error('Unsupported source firmware');
  if (typeof recordIntent !== 'function' || typeof routeBinding !== 'string' || !routeBinding) {
    throw new Error('A durable intent recorder and an attended route are required');
  }
  const image = validatePackage(firmware);
  const intent = Object.freeze({ source, target: targetIdentity, sha256: packageSha256, routeBinding });
  const updater = new Updater(null);
  async function transfer(phase, identity, finish, idleMs) {
    const route = await resolveRoute(phase);
    await withMidi(access, route, identity, async (link) => {
      if (phase === 'application') await recordIntent(intent);
      if (!await link.send(UPGRADE)) throw new Error('Upgrade request failed');
      const result = await updater.serve(link, image, finish, idleMs);
      if (!result.finished) throw new Error('Transfer did not complete');
    });
  }
  await transfer('application', source, 0xE0000000, 8000);
  await transfer('loader', 'ota-FM-1_900', 0xF0000000, 30000);
  await withMidi(access, await resolveRoute('verification'), targetIdentity, () => {});
  return Object.freeze({ ...intent, finalIdentity: targetIdentity });
}
