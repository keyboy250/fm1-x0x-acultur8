import { mkdir, open, readFile, unlink } from 'node:fs/promises';
import path from 'node:path';
import { packageSha256, sourceIdentities, targetIdentity } from './release-pin.mjs';

const previousRelease = Object.freeze({
  source: 'FM-1_9000194',
  target: 'FM-1_9000245',
  sha256: 'b3d78e84b5af2d8e433e19fbc6b47b62f8a3785b7935e35f7abcd043353f2411',
});
const previousVersionedRelease = Object.freeze({
  source: 'FM-1_9000245',
  target: 'FM-1_9000246',
  sha256: 'c1ad03b67101f48fe375e7a10ffdcaf9dafd47c6982fbea9001ad2a318159dbf',
});
const previousSongTemplate = Object.freeze({
  source: 'FM-1_9000246',
  target: 'FM-1_9000248',
  sha256: 'cca2d917585c1484ff4f6d439afda6a2cf57b2517505bfa6d0b06bddba028d0b',
});

const previousPatternRelease = Object.freeze({
  source: 'FM-1_9000255',
  target: 'FM-1_9000256',
  sha256: '61837c0fc794c86aa4dc3e5118433003b58c79f841e432c078561c2f910101d9',
});
const previousAutosafeRelease = Object.freeze({
  source: 'FM-1_9000256',
  target: 'FM-1_9000257',
  sha256: 'ea2545e032c167667c683f5f57901d6216a4ec63fa54d3e8586b47fa673d8d9a',
});
const previousPatternReadRelease = Object.freeze({
  source: 'FM-1_9000257',
  target: 'FM-1_9000258',
  sha256: 'a1eb5b52d4699972740cd938372178e9b16d364cd729586f54c9176e54e84344',
});
const previousFreezeRelease = Object.freeze({
  source: 'FM-1_9000258',
  target: 'FM-1_9000260',
  sha256: '632ff533030978b9643f1a1f81a36dc7a6d5f035eb0c67c5856276896991b68c',
});

const previousFreezeUndoRelease = Object.freeze({
  source: 'FM-1_9000260',
  target: 'FM-1_9000261',
  sha256: 'b6ef15a859745d93fd5170b2dcb855e07eda6347f3b12a22c3b47d71fd4943ac',
});

function receiptMatchesIntent(receipt, intent) {
  return receipt?.finalIdentity === intent.target &&
    ['source', 'target', 'sha256', 'routeBinding'].every(key => receipt[key] === intent[key]);
}

function valid(intent) {
  if (!sourceIdentities.includes(intent?.source) || intent.target !== targetIdentity ||
      intent.sha256 !== packageSha256) {
    throw new Error('Invalid FM-1 update intent');
  }
  const binding = intent.routeBinding;
  if (typeof binding !== 'string' || !binding || binding.length > 2048) {
    throw new Error('Invalid FM-1 route binding');
  }
  return { source: intent.source, target: intent.target, sha256: intent.sha256, routeBinding: binding };
}

async function appendOnce(file, entry) {
  const handle = await open(file, 'wx', 0o600);
  try {
    await handle.writeFile(JSON.stringify(entry) + '\n', 'utf8');
    await handle.sync();
  } finally {
    await handle.close();
  }
}

async function readOptional(file) {
  try {
    const entry = JSON.parse(await readFile(file, 'utf8'));
    if (entry === null || typeof entry !== 'object' || Array.isArray(entry)) {
      throw new Error('Invalid journal record');
    }
    return entry;
  } catch (error) {
    if (error.code === 'ENOENT') return undefined;
    throw error;
  }
}

async function verifyPriorTransaction(directory, unitKey, approvedPort, release, suffix = '') {
  const saved = await readOptional(path.join(directory, `intent${suffix}.json`));
  const completed = await readOptional(path.join(directory, `complete${suffix}.json`));
  if (!saved && !completed) return;
  if (!completed) throw new Error('Prior attended attempt is held for recovery review');

  const intent = saved?.intent;
  if (saved?.unitKey !== unitKey || completed.unitKey !== unitKey ||
      !intent || !receiptMatchesIntent(completed.receipt, intent)) {
    throw new Error('Prior completion does not match its recorded intent and unit');
  }
  if (intent.target === targetIdentity) throw new Error('The completed transaction must be retained for review');
  if (!Object.keys(release).every(key => intent[key] === release[key]) ||
      typeof intent.routeBinding !== 'string') {
    throw new Error('Unsupported prior completed transaction; retain it for review');
  }
  const route = JSON.parse(intent.routeBinding);
  if (!Array.isArray(route) || route.length !== 3 || route[0] !== 'attended-v02' ||
      typeof route[1] !== 'string' || !/^[A-Za-z0-9-]{1,80}$/.test(route[1]) || route[2] !== approvedPort) {
    throw new Error('Prior completion belongs to a different USB route');
  }
}

/**
 * Host-side journal. The admitted unit key must come from physical topology
 * evidence supplied by the host. A crash leaves a shared per-unit lock for review.
 */
export async function withUpdateJournal(root, unitKey, approvedPort, action) {
  if (typeof unitKey !== 'string' || !/^[A-Za-z0-9-]{1,80}$/.test(unitKey)) {
    throw new Error('An admitted unit key is required');
  }
  const recordKey = unitKey.toUpperCase();
  const directory = path.resolve(root, 'fm1-unit-' + recordKey);
  await mkdir(directory, { recursive: true });
  const lock = path.join(directory, 'active.lock');
  const intentFile = path.join(directory, `intent-${targetIdentity}.json`);
  const completeFile = path.join(directory, `complete-${targetIdentity}.json`);
  await appendOnce(lock, { process: process.pid });
  try {
    await verifyPriorTransaction(directory, recordKey, approvedPort, previousRelease);
    await verifyPriorTransaction(directory, recordKey, approvedPort, previousVersionedRelease,
      `-${previousVersionedRelease.target}`);
    await verifyPriorTransaction(directory, recordKey, approvedPort, previousSongTemplate,
      `-${previousSongTemplate.target}`);
    await verifyPriorTransaction(directory, recordKey, approvedPort, previousPatternRelease,
      `-${previousPatternRelease.target}`);
    await verifyPriorTransaction(directory, recordKey, approvedPort, previousAutosafeRelease,
      `-${previousAutosafeRelease.target}`);
    await verifyPriorTransaction(directory, recordKey, approvedPort, previousPatternReadRelease,
      `-${previousPatternReadRelease.target}`);
    await verifyPriorTransaction(directory, recordKey, approvedPort, previousFreezeRelease,
      `-${previousFreezeRelease.target}`);
    await verifyPriorTransaction(directory, recordKey, approvedPort, previousFreezeUndoRelease,
      '-' + previousFreezeUndoRelease.target);
    const completed = await readOptional(completeFile);
    if (completed) throw new Error('The completed transaction must be retained for review');
    const saved = await readOptional(intentFile);
    if (saved && saved.unitKey !== recordKey) throw new Error('Intent belongs to another unit');
    let intent = saved ? valid(saved.intent) : undefined;
    let active = true;
    const requireActive = () => {
      if (!active) throw new Error('The journal lease is closed');
    };
    try {
      return await action({
        resumeIntent: intent && Object.freeze({ ...intent }),
        async recordIntent(entry) {
          requireActive();
          if (intent) throw new Error('This unit already has a recorded intent');
          const checked = valid(entry);
          await appendOnce(intentFile, { unitKey: recordKey, intent: checked });
          intent = checked;
        },
        async recordCompletion(receipt) {
          requireActive();
          if (!intent || !receiptMatchesIntent(receipt, intent)) {
            throw new Error('Completion differs from the recorded intent');
          }
          await appendOnce(completeFile, { unitKey: recordKey, receipt });
        },
      });
    } finally {
      active = false;
    }
  } finally {
    await unlink(lock);
  }
}

