// SPDX-License-Identifier: GPL-3.0-only
export const SLOT_COUNT=3,SLOT_ZONES=16,SLOT_MAX=2*(0x14000-512),SLOT_RATE=22050;
export function copySlot(sample){
 if(sample===null)return null;
 if(!sample||typeof sample.name!=='string'||!(/^[A-Z0-9]{1,8}$/).test(sample.name)||!Array.isArray(sample.zones)||!sample.zones.length||sample.zones.length>SLOT_ZONES)throw Error('Invalid saved sample metadata.');
 let total=0;const zones=sample.zones.map(z=>{
  if(!z||!(z.pcm instanceof Int16Array)||!z.pcm.length||z.rate!==SLOT_RATE||typeof SharedArrayBuffer!=='undefined'&&z.pcm.buffer instanceof SharedArrayBuffer)throw Error('Invalid sample PCM or rate.');
  total+=z.pcm.length;if(total>SLOT_MAX)throw Error('Sample exceeds slot capacity.');return {pcm:z.pcm.slice(),rate:SLOT_RATE};
 });return {name:sample.name,zones};
}
export function copySlots(samples){if(!Array.isArray(samples)||samples.length!==SLOT_COUNT)throw Error('Incomplete saved audio bank.');return samples.map(copySlot);}
export function sameSlot(a,b){return a===null||b===null?a===b:a.name===b.name&&a.zones.length===b.zones.length&&a.zones.every((z,i)=>z.rate===b.zones[i].rate&&z.pcm.length===b.zones[i].pcm.length&&z.pcm.every((n,j)=>n===b.zones[i].pcm[j]));}
