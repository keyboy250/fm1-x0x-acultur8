import { withUpdateJournal } from './update-journal.mjs';
import { runUpdate } from './windows-updater.mjs';

const phases = ['application', 'loader', 'verification'];
const normalize = value => typeof value === 'string' ? value.trim().toUpperCase() : '';

export function endpoint(snapshot, phase) {
  if (!Number.isSafeInteger(snapshot?.sequence) || snapshot.sequence < 0 ||
      !Array.isArray(snapshot.devices) || snapshot.devices.length !== 1) {
    throw new Error('Expected fresh inventory with exactly one FM-1');
  }
  const device = snapshot.devices[0];
  const location = normalize(device.usbLocation);
  const parent = normalize(device.pnpParent);
  if (device.phase !== phase || !location.includes('USBROOT(') || !location.includes('#USB(') ||
      !parent || !device.inputId || !device.outputId ||
      normalize(device.inputParent) !== parent || normalize(device.outputParent) !== parent) {
    throw new Error('Windows MIDI endpoints lack a common physical USB parent');
  }
  return { sequence: snapshot.sequence, location, parent, inputId: device.inputId, outputId: device.outputId };
}

function confirmCustody(snapshot, operatorSession) {
  const custody = snapshot?.custody;
  if (!custody || custody.session !== operatorSession ||
      custody.originalDisconnected !== true || custody.directCableUnchanged !== true ||
      custody.secondUnitInSight !== true) {
    throw new Error('Continuous attended custody could not be confirmed');
  }
}

function confirmTransition(snapshot, previous, current) {
  const events = snapshot.events;
  if (snapshot.completeEventWindow !== true || !Array.isArray(events) || events.length !== 2) {
    throw new Error('Expected one complete USB removal and arrival');
  }
  const [removed, arrived] = events;
  if (removed.kind !== 'removed' || arrived.kind !== 'arrived' ||
      !Number.isSafeInteger(removed.sequence) || !Number.isSafeInteger(arrived.sequence) ||
      !(previous.sequence < removed.sequence && removed.sequence < arrived.sequence &&
        arrived.sequence <= current.sequence) ||
      normalize(removed.location) !== previous.location ||
      normalize(arrived.location) !== current.location ||
      normalize(removed.parent) !== previous.parent || normalize(arrived.parent) !== current.parent) {
    throw new Error('USB transition does not match the attended device and port');
  }
}

/**
 * Attended alternative for devices without a stable USB identifier.
 * The caller supplies live custody confirmations and complete Windows
 * Plug and Play snapshots. This module does not collect events or open a
 * browser MIDI session. An interrupted transaction stays held for review.
 */
export function runAttendedUpdate({
  journalRoot, unitKey, operatorSession, approvedPort, collectInventory, ...options
}) {
  if (typeof operatorSession !== 'string' || !/^[A-Za-z0-9-]{1,80}$/.test(operatorSession) ||
      !normalize(approvedPort)) throw new Error('Attended session and approved USB port required');
  if (options.resumeIntent) throw new Error('Attended update cannot automatically resume');
  return withUpdateJournal(journalRoot, unitKey, normalize(approvedPort), async journal => {
    if (journal.resumeIntent) throw new Error('Prior attended attempt is held for recovery review');
    let previous;
    let index = 0;
    const resolveRoute = async phase => {
      if (phase !== phases[index]) throw new Error('Unexpected attended update phase');
      const snapshot = await collectInventory(phase, previous?.sequence);
      confirmCustody(snapshot, operatorSession);
      const current = endpoint(snapshot, phase);
      if (current.location !== normalize(approvedPort)) throw new Error('USB location changed');
      if (previous) confirmTransition(snapshot, previous, current);
      previous = current;
      index++;
      return { inputId: current.inputId, outputId: current.outputId };
    };

    // Check custody and the approved port before recording or sending an upgrade.
    const initialRoute = await resolveRoute('application');
    const routeBinding = JSON.stringify(['attended-v02', operatorSession, previous.location]);
    const receipt = await runUpdate({
      ...options, routeBinding,
      recordIntent: journal.recordIntent,
      resolveRoute: phase => phase === 'application' ? initialRoute : resolveRoute(phase),
    });
    await journal.recordCompletion(receipt);
    return receipt;
  });
}
