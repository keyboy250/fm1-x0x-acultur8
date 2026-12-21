// MIDI codec only. The caller owns port selection and sends the returned bytes.
import { crc32 } from 'node:zlib';

const header = [0xf0, 0x7d, 0x46, 0x4c, 56];
const controls = Object.freeze({arm:117, start:118, stop:119});
export const statusFields = Object.freeze([
  'firmware', 'view', 'overlay', 'autosave', 'dirty', 'playing', 'rec', 'armed',
  'audition', 'row', 'bar', 'loops', 'pattern', 'savedSongRows', 'epoch',
]);

export function statusRequest(token) {
  if (!Number.isInteger(token) || token < 0 || token > 127) throw new RangeError('MIDI token must be 0–127');
  return Uint8Array.of(...header, 1, token, 0xf7);
}

export function auditionCC(action) {
  if (!Object.hasOwn(controls, action)) throw new RangeError('Expected arm, start or stop');
  return Uint8Array.of(0xbf, controls[action], 127);
}

function word(packet, offset) {
  if (packet[offset+4] > 15) throw new Error('Invalid status word');
  return (packet[offset] + (packet[offset+1] << 7) + (packet[offset+2] << 14) +
    (packet[offset+3] << 21) + packet[offset+4] * 0x10000000) >>> 0;
}

export function decodeStatus(packet, token) {
  statusRequest(token); // Reject invalid correlation tokens before accepting a reply.
  if (!header.every((byte, i) => byte === packet[i]) || packet[6] !== token) return null;
  if (packet.at(-1) !== 0xf7 || packet[5] !== 1 || packet.length < 14 ||
      packet.slice(1,-1).some(byte => byte > 127)) throw new Error('Invalid audition status frame');
  const crcOffset = packet.length - 6;
  if (word(packet, crcOffset) !== crc32(packet.slice(1, crcOffset))) throw new Error('Audition status CRC mismatch');
  if (packet[7]) {
    if (packet.length !== 14) throw new Error('Invalid audition status refusal');
    throw new Error('Audition status refused with code ' + packet[7]);
  }
  if (packet[8] !== statusFields.length || crcOffset !== 9 + statusFields.length * 5)
    throw new Error('Invalid audition status schema');
  return Object.fromEntries(statusFields.map((field,i) => [field,word(packet,9+i*5)]));
}
