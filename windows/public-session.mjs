import { createHash } from 'node:crypto';
import { endpoint, runAttendedUpdate } from './windows-attended-session.mjs';
import { validatePackage, withMidi } from './windows-updater.mjs';
import { sourceIdentities, targetIdentity } from './release-pin.mjs';

export async function inspectCandidate(transport, firmware) {
  validatePackage(firmware);
  const snapshot = await transport.snapshot('application');
  const device = endpoint(snapshot, 'application');
  const source = await withMidi(transport.access, device, undefined, (_, identity) => identity);
  if (!sourceIdentities.includes(source)) throw new Error('Unsupported source firmware');
  return { snapshot, source, target: targetIdentity, port: device.location };
}

export async function installCandidate({ transport, firmware, journalRoot, operatorSession, confirmCustody }) {
  const plan = await inspectCandidate(transport, firmware);
  const unitKey = createHash('sha256').update(plan.port.trim().toUpperCase()).digest('hex');
  return runAttendedUpdate({
    access: transport.access, firmware, source: plan.source, approvedPort: plan.port,
    journalRoot, unitKey, operatorSession,
    async collectInventory(phase, previousSequence) {
      const snapshot = phase === 'application' ? plan.snapshot : await transport.snapshot(phase, previousSequence);
      const custody = await confirmCustody(phase, plan);
      return { ...snapshot, custody };
    },
  });
}
