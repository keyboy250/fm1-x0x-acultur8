// SPDX-License-Identifier: GPL-3.0-only
import {MEMORY_BUILD as build} from './observer-memory-budget.mjs';
const bytes=n=>n===null||n===undefined?'Unavailable':n.toLocaleString('en-US')+' B';
const el=(tag,text,cls)=>{const e=document.createElement(tag);if(text!==undefined)e.textContent=text;if(cls)e.className=cls;return e;};
export function createMemoryOverview(host){
 const container=el('div',undefined,'memory-overview');host.append(container);
 container.append(el('h4','Firmware build budget · '+build.version),el('p','Linker measurements for the native firmware. These are not a live free-memory reading from an FM-1.','observer-muted'));
 for(const [label,used,total,kind]of [['Application flash',build.imageBytes,build.imageCapacity,'image'],['Ordinary RAM · .data + .bss',build.ramStaticBytes,build.ramRegionBytes,'ram'],['Linked pool region',build.poolLinkedBytes,build.poolRegionBytes,'pool']]){
  const block=el('div',undefined,'memory-budget');block.dataset.budget=kind;
  const title=el('div',undefined,'memory-budget-title');title.append(el('strong',label),el('span',bytes(used)+' / '+bytes(total)));
  const meter=el('div',undefined,'memory-meter');meter.setAttribute('role','meter');meter.setAttribute('aria-label',label+' build allocation');meter.setAttribute('aria-valuenow',String(used));meter.setAttribute('aria-valuemin','0');meter.setAttribute('aria-valuemax',String(total));const bar=el('span');bar.style.width=(100*used/total)+'%';meter.append(bar);
  block.append(title,meter,el('p',bytes(total-used)+(kind==='image'?' application-slot spare':' linker-region remainder'),'memory-remainder'));container.append(block);
 }
 container.append(el('p','RAM figures exclude live stack/allocator high-water measurements. The pool remainder is separate from ordinary RAM; do not add these into a single “free RAM” figure.','observer-muted'));
 container.append(el('h4','Running emulator · measured allocation'));
 const note=el('p','Waiting for emulator memory readback.','observer-muted'),list=el('dl'),fields={};container.append(note,list);
 for(const [key,label]of [['linear','WASM linear memory allocated'],['pages','WASM pages · 64 KiB each'],['project','Live project structure · C sizeof'],['objects','Current saved-object payloads'],['capacity','Current object-slot capacity']]){const value=el('dd','Unavailable');fields[key]=value;list.append(el('dt',label),value);}
 container.append(el('p','WASM allocation is reserved emulator address space, not its used heap or the FM-1’s RAM use. Object payload totals exclude previous copies, journals, wide banks and browser overhead.','observer-muted'));
 const unknown=el('dl');for(const [label,value]of [['Emulator used/free heap','Not exposed by this core'],['Runtime stack high-water','Not exposed by this core'],['Browser JS / DOM / audio total','Not measured here'],['Physical FM-1 live memory','No device connection']])unknown.append(el('dt',label),el('dd',value));container.append(unknown);
 container.append(el('p','Build evidence: TARGET_REVIEW.json and save-build.log · native image '+build.nativeSha256.slice(0,12),'memory-evidence'));
 function update(memory){
  if(!memory){note.textContent='Live values unavailable. The reference build budget above remains valid as a build-time record.';for(const value of Object.values(fields)){value.textContent='Unavailable';delete value.dataset.bytes;}return;}
  note.textContent=memory.firmware===Number(build.firmware.split('_')[1])?'Read from the main '+build.version+' emulator session.':'Live emulator allocation; the native build budget above is a separate '+build.version+' reference.';
  fields.linear.textContent=bytes(memory.linearBytes);fields.linear.dataset.bytes=String(memory.linearBytes);fields.pages.textContent=memory.linearPages.toLocaleString('en-US');fields.project.textContent=bytes(memory.projectStructureBytes);fields.objects.textContent=bytes(memory.currentObjectPayloadBytes);fields.capacity.textContent=bytes(memory.currentObjectCapacityBytes);
 }
 update(null);return {container,update};
}
