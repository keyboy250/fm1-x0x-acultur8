// SPDX-License-Identifier: GPL-3.0-only
// Complete virtual project storage, distinct from device X0XB and user audio.
export const OBJECTS=8,OBJECT_MAX=3840,BANK_BYTES=32768;
export const EUCLIDEAN_BYTES=16160;
export const MAX_IMAGE=32+16*(12+OBJECT_MAX)+BANK_BYTES+EUCLIDEAN_BYTES+4;
export const PAGE_RECOVERY_LIMIT=8;
export const IMAGE_KEY='acultur8-fm1-native21-euclidean172-20261128:project-image-v2';
export function crc32(data,prior=0){let c=(~prior)>>>0;for(const v of data){c^=v;for(let k=0;k<8;k++)c=((c>>>1)^((0-(c&1))&0xedb88320))>>>0;}return (~c)>>>0;}
function bytes(value){if(value instanceof Uint8Array)return value;if(value instanceof ArrayBuffer)return new Uint8Array(value);throw Error('Project image must contain bytes');}
function validateEuclidean(data){
 if(!(data instanceof Uint8Array)||data.length!==EUCLIDEAN_BYTES)throw Error('Invalid Euclidean bank length');
 const v=new DataView(data.buffer,data.byteOffset,data.length),h=Uint8Array.from(data.subarray(0,32));new DataView(h.buffer).setUint32(20,0,true);
 const version=v.getUint16(4,true);if(![1,2].includes(version)||String.fromCharCode(...data.subarray(0,4))!==(version===1?'LEF1':'LEF2')||v.getUint16(6,true)!==32||v.getUint32(8,true)!==data.length||!v.getUint32(12,true)||v.getUint32(16,true)!==crc32(data.subarray(32))||v.getUint32(20,true)!==crc32(h)||v.getUint32(24,true)!==0x04182015||v.getUint32(28,true))throw Error('Invalid Euclidean bank header or checksum');
 for(let record=0;record<768;record++){
  let at=0;const start=32+record*21,read=n=>{let x=0;for(let i=0;i<n;i++,at++)x|=((data[start+(at>>3)]>>(at&7))&1)<<i;return x;};
  read(1);if(read(7)>64)throw Error('Invalid Euclidean hits');read(6);read(6);if(read(5)>28)throw Error('Invalid Euclidean rate');
  for(let q=0;q<4;q++){read(1);if((read(2)|(((data[start+20]>>(q+1))&1)<<2))>(version===1?2:5)||read(7)>67)throw Error('Invalid Euclidean oscillator');read(8);const bits=q===0?7:q===3?5:6,hi=q===0?64:q===3?28:63;if(read(bits)>hi||read(bits)>hi||read(4)>14)throw Error('Invalid Euclidean oscillator range');}
  if(data[start+20]&(version===1?254:224))throw Error('Invalid Euclidean record padding');
 }
}
function validateState(state){
 for(const copy of ['current','previous']){
  if(!Array.isArray(state[copy])||state[copy].length!==OBJECTS)throw Error('Incomplete project object copies');
  for(const item of state[copy])if(item!==null&&(!(item instanceof Uint8Array)||item.length>OBJECT_MAX))throw Error('Invalid project object length');
 }
 if(state.euclidean!=null)validateEuclidean(state.euclidean);
 if(state.banks!==null&&(!(state.banks instanceof Uint8Array)||state.banks.length!==BANK_BYTES))throw Error('Invalid project bank length');
}
export function encodeImage(state){
 validateState(state);
 const length=32+16*12+state.current.concat(state.previous).reduce((n,b)=>n+(b?.length??0),0)+(state.banks?.length??0)+(state.euclidean?.length??0)+4;
 const out=new Uint8Array(length),view=new DataView(out.buffer);out.set([88,48,88,80]);view.setUint16(4,state.euclidean?2:1,true);view.setUint16(6,32,true);view.setUint32(8,length,true);view.setUint32(12,OBJECTS,true);view.setUint32(16,OBJECT_MAX,true);view.setUint32(20,state.banks?.length??0,true);view.setUint32(24,state.euclidean?.length??0,true);view.setUint32(28,crc32(out.subarray(0,28)),true);
 let at=32;
 for(let copy=0;copy<2;copy++)for(let id=0;id<OBJECTS;id++){
  const item=state[copy?'previous':'current'][id];out[at]=copy;out[at+1]=id;view.setInt32(at+4,item===null?-1:item.length,true);view.setUint32(at+8,item===null?0:crc32(item),true);at+=12;
  if(item!==null){out.set(item,at);at+=item.length;}
 }
 if(state.banks){out.set(state.banks,at);at+=state.banks.length;}
 if(state.euclidean){out.set(state.euclidean,at);at+=state.euclidean.length;}
 view.setUint32(at,crc32(out.subarray(0,at)),true);return out;
}
export function decodeImage(value){
 const data=bytes(value);if(data.length<228||data.length>MAX_IMAGE)throw Error('Invalid project image size');
 const view=new DataView(data.buffer,data.byteOffset,data.length);
 if(data[0]!==88||data[1]!==48||data[2]!==88||data[3]!==80||![1,2].includes(view.getUint16(4,true))||view.getUint16(6,true)!==32)throw Error('Unsupported project image version');
 const bankLength=view.getUint32(20,true),euclideanLength=view.getUint32(24,true);
 if(euclideanLength!==(view.getUint16(4,true)===2?EUCLIDEAN_BYTES:0))throw Error('Invalid Euclidean extension length');
 if(view.getUint32(8,true)!==data.length||view.getUint32(12,true)!==OBJECTS||view.getUint32(16,true)!==OBJECT_MAX||(bankLength!==0&&bankLength!==BANK_BYTES)||view.getUint32(28,true)!==crc32(data.subarray(0,28)))throw Error('Invalid project image header');
 if(view.getUint32(data.length-4,true)!==crc32(data.subarray(0,-4)))throw Error('Project image checksum failed');
 const result={current:[],previous:[],banks:null};let at=32;
 for(let copy=0;copy<2;copy++)for(let id=0;id<OBJECTS;id++){
  if(at+12>data.length-4)throw Error('Truncated project object record');
  const n=view.getInt32(at+4,true),hash=view.getUint32(at+8,true);
  if(data[at]!==copy||data[at+1]!==id||view.getUint16(at+2,true)!==0||n< -1||n>OBJECT_MAX)throw Error('Invalid project object record');
  at+=12;if(at+Math.max(n,0)>data.length-4)throw Error('Truncated project object');
  const item=n<0?null:data.slice(at,at+n);if((item===null?0:crc32(item))!==hash)throw Error('Project object checksum failed');
  result[copy?'previous':'current'].push(item);at+=Math.max(n,0);
 }
 if(at+bankLength+euclideanLength+4!==data.length)throw Error('Unexpected project image bytes');
 if(bankLength)result.banks=data.slice(at,at+bankLength);at+=bankLength;
 if(euclideanLength){result.euclidean=data.slice(at,at+euclideanLength);validateEuclidean(result.euclidean);}return result;
}
function runtime(ex){if(ex.web_storage_image_version?.()!==1||ex.web_nobj()!==OBJECTS||ex.web_store_max()!==OBJECT_MAX)throw Error('Incompatible project storage ABI');}
export function captureImage(ex){
 runtime(ex);const state={current:[],previous:[],banks:null};
 for(let copy=0;copy<2;copy++)for(let id=0;id<OBJECTS;id++){
  const n=ex.web_storage_object_read(copy,id);if(n< -1||n>OBJECT_MAX)throw Error('Cannot read complete saved object');
  state[copy?'previous':'current'].push(n<0?null:new Uint8Array(ex.memory.buffer,ex.web_storage_copy_buffer(),n).slice());
 }
 const n=ex.web_wider_bank_export();if(n!==0&&n!==BANK_BYTES)throw Error('Cannot read complete project banks');
 if(n)state.banks=new Uint8Array(ex.memory.buffer,ex.web_wider_bank_buffer(),n).slice();
 if(ex.web_le_version?.()===1){const size=ex.web_le_saved_export();if(size!==0&&size!==EUCLIDEAN_BYTES)throw Error('Cannot capture saved Euclidean settings');if(size)state.euclidean=new Uint8Array(ex.memory.buffer,ex.web_le_buffer(),size).slice();}
 return encodeImage(state);
}
export function restoreImage(ex,value){
 // Validate the entire envelope before touching even the disposable instance.
 const state=decodeImage(value);runtime(ex);
 if(state.euclidean&&ex.web_le_version?.()!==1)throw Error('This engine cannot load Euclidean settings');
 for(let copy=0;copy<2;copy++)for(let id=0;id<OBJECTS;id++){
  const item=state[copy?'previous':'current'][id];if(item)new Uint8Array(ex.memory.buffer,ex.web_storage_copy_buffer(),item.length).set(item);
  if(ex.web_storage_object_import(copy,id,item===null?-1:item.length)!==0)throw Error('Project object import refused');
 }
 if(state.euclidean){new Uint8Array(ex.memory.buffer,ex.web_le_buffer(),EUCLIDEAN_BYTES).set(state.euclidean);if(ex.web_le_saved_import(EUCLIDEAN_BYTES)!==0)throw Error('Euclidean bank import refused');}
 if(state.banks){new Uint8Array(ex.memory.buffer,ex.web_wider_bank_buffer(),BANK_BYTES).set(state.banks);if(ex.web_wider_bank_import(BANK_BYTES)!==0)throw Error('Project bank import refused');}
}
function base64(data){let out='';for(const n of data)out+=String.fromCharCode(n);return btoa(out);}
function fromBase64(text){
 if(text.length%4||!/^[A-Za-z0-9+/]*={0,2}$/.test(text))throw Error('Invalid project storage encoding');
 const raw=atob(text),out=Uint8Array.from(raw,c=>c.charCodeAt(0));if(base64(out)!==text)throw Error('Noncanonical project storage encoding');return out;
}
function decodeStored(raw){
 if(typeof raw!=='string'||raw.length>6+4*Math.ceil(MAX_IMAGE/3)||!raw.startsWith('X0XP1:'))throw Error('Unsupported stored project image');
 const image=fromBase64(raw.slice(6));decodeImage(image);return image;
}
export class SingleImageStore{
 #plans=new WeakMap();
 #resets=new WeakMap();
 #pendingExpected=undefined;
 #pageRecoveries=new Map();#recoverySerial=0;#recoveryReservations=0;
 #saveRecoveries=new WeakMap();
 constructor(storage,key=IMAGE_KEY,{durable=null,allowed=()=>true}={}){this.durable=durable;this.allowed=allowed;this.storage=storage;this.key=key;this.pending=null;this.lastError=null;}
 load(){this.durable?.assertResolved();const raw=this.storage.getItem(this.key);return raw===null?null:decodeStored(raw);}
 commit(value,expected=undefined){
  const image=bytes(value).slice();decodeImage(image);this.pending=image;this.#pendingExpected=expected;
  try{const text='X0XP1:'+base64(image);
   if(expected!==undefined){const current=this.storage.getItem(this.key);if(current!==expected&&current!==text)throw Error('A different saved project is now active. Pending recovery was kept for export; retry did not replace it.');}
   this.storage.setItem(this.key,text);if(this.storage.getItem(this.key)!==text)throw Error('Browser save could not be verified');this.pending=null;this.#pendingExpected=undefined;this.lastError=null;return true;}
  catch(error){this.lastError=error;return false;}
 }
 retry(){return this.pending===null?true:this.commit(this.pending,this.#pendingExpected);}
 recoveryKey(key){return key===this.key+':before-reset'||key===this.key+':before-restore'||typeof key==='string'&&new RegExp('^'+this.key.replace(/[.*+?^${}()|[\]\\]/g,'\\$&')+':recovery:[0-9a-f]{64}$').test(key);}
 salvageKey(key){return typeof key==='string'&&key.startsWith(this.key+':salvage:')&&/^[0-9a-f]{64}$/.test(key.slice((this.key+':salvage:').length));}
 pageRecoveryKey(key){return this.#pageRecoveries.has(key);}
 get pageRecoveryCount(){return this.#pageRecoveries.size;}
 get pageRecoveryBytes(){let n=0;for(const image of this.#pageRecoveries.values())n+=image.length;return n;}
 discardPageRecovery(key){if(!this.#pageRecoveries.delete(key))throw Error('Page recovery copy is missing.');}
 prepareSaveRecovery(value){
  const image=bytes(value).slice();decodeImage(image);
  if(this.#pageRecoveries.size+this.#recoveryReservations>=PAGE_RECOVERY_LIMIT)throw Error('Page recovery space is full. Export and remove a page copy, then Save again.');
  const plan=Object.freeze({});this.#saveRecoveries.set(plan,{image,key:this.key+':page-recovery:'+(++this.#recoverySerial)});++this.#recoveryReservations;return plan;
 }
 holdSaveRecovery(plan){
  const state=this.#saveRecoveries.get(plan);if(!state)return null;
  this.#saveRecoveries.delete(plan);--this.#recoveryReservations;this.#pageRecoveries.set(state.key,state.image);return state.key;
 }
 discardSaveRecovery(plan){if(this.#saveRecoveries.delete(plan))--this.#recoveryReservations;}
 rawCopy(key=this.key){
  if(key!==this.key&&!this.recoveryKey(key)&&!this.salvageKey(key))throw Error('Choose a project recovery copy.');
  const value=this.storage.getItem(key);if(value===null)throw Error('Saved copy is missing.');
  return JSON.stringify({format:'X0XP-RAW1',key,value});
 }
 readBackup(key){const page=this.#pageRecoveries.get(key);if(page)return page.slice();if(!this.recoveryKey(key))throw Error('Choose a saved recovery copy.');const raw=this.storage.getItem(key);if(raw===null)throw Error('Recovery copy is missing.');return decodeStored(raw);}
 backups(){
  const pages=Array.from(this.#pageRecoveries,([key,image])=>({key,bytes:image.length,label:'Page recovery '+key.split(':').at(-1)+' · export before closing',valid:true,pageOnly:true}));
  this.backupError=null;
  try{
  const keys=[this.key+':before-reset',this.key+':before-restore'];
  for(let i=0;i<this.storage.length;i++){const key=this.storage.key(i);if((this.recoveryKey(key)||this.salvageKey(key))&&!keys.includes(key))keys.push(key);}
  const seen=new Set(),result=[];
  for(const key of keys){const raw=this.storage.getItem(key);if(raw===null||seen.has(raw))continue;seen.add(raw);try{const image=decodeStored(raw);result.push({key,bytes:image.length,label:key.endsWith(':before-reset')?'Before reset':key.endsWith(':before-restore')?'Before restore':'Recovery copy '+key.slice(-8),valid:true});}catch(error){result.push({key,label:'Unreadable recovery copy',valid:false,error:error.message});}}
  return pages.concat(result);
  }catch(error){this.backupError=error;if(pages.length)return pages;throw error;}
 }
 async retain(raw){
  if(raw===null)return null;decodeStored(raw);
  const digest=await crypto.subtle.digest('SHA-256',new TextEncoder().encode(raw)),hash=Array.from(new Uint8Array(digest),n=>n.toString(16).padStart(2,'0')).join(''),key=this.key+':recovery:'+hash;
  const prior=this.storage.getItem(key);if(prior!==null&&prior!==raw)throw Error('Recovery copy identity conflict. Saved data was kept.');
  if(prior===null)this.storage.setItem(key,raw);
  if(this.storage.getItem(key)!==raw)throw Error('Recovery copy could not be verified.');if(this.durable)await this.durable.stage([raw]);return key;
 }
 async retainAny(raw){
  if(raw===null)return null;
  try{decodeStored(raw);}catch{
   // JSON escapes unpaired UTF-16 surrogates so identity and raw export remain exact.
   const digest=await crypto.subtle.digest('SHA-256',new TextEncoder().encode(JSON.stringify(raw))),hash=Array.from(new Uint8Array(digest),n=>n.toString(16).padStart(2,'0')).join(''),key=this.key+':salvage:'+hash;
   const prior=this.storage.getItem(key);if(prior!==null&&prior!==raw)throw Error('Raw recovery identity conflict. Saved data was kept.');
   if(prior===null)this.storage.setItem(key,raw);if(this.storage.getItem(key)!==raw)throw Error('Raw recovery copy could not be verified.');if(this.durable)await this.durable.stage([raw]);return key;
  }
  return this.retain(raw);
 }
 guardPending(){if(this.pending!==null)throw Error('Retry or export the pending browser save before recovery.');}
 async prepareReset(){
  if(this.pageRecoveryCount)throw Error('Export and explicitly remove page recovery copies before resetting.');
  this.guardPending();const raw=this.storage.getItem(this.key),backupKey=this.key+':before-reset',prior=this.storage.getItem(backupKey);
  if(raw!==null)decodeStored(raw);if(prior!==null)decodeStored(prior);
  await this.retain(prior);await this.retain(raw);this.guardPending();
  if(this.storage.getItem(this.key)!==raw||this.storage.getItem(backupKey)!==prior)throw Error('Saved data changed. Read it again before resetting.');
  if(raw!==null){this.storage.setItem(backupKey,raw);if(this.storage.getItem(backupKey)!==raw)throw Error('Reset backup could not be verified.');}
  if(this.storage.getItem(this.key)!==raw)throw Error('Saved project changed. Reset refused.');
  const plan=Object.freeze({hadProject:raw!==null});this.#resets.set(plan,{raw});return plan;
 }
 resetBytes(plan){const state=this.#resets.get(plan);if(!state)throw Error('Reset plan expired.');return state.raw===null?null:decodeStored(state.raw);}
 finishReset(plan){
  const state=this.#resets.get(plan);this.#resets.delete(plan);if(!state)throw Error('Reset plan expired.');this.guardPending();
  if(this.storage.getItem(this.key)!==state.raw)throw Error('Saved project changed during native validation. Reset refused.');
  this.storage.removeItem(this.key);if(this.storage.getItem(this.key)!==null)throw Error('Reset could not be confirmed. Recovery copies were retained.');
  return {reset:true,hadProject:state.raw!==null};
 }
 async resetSaved(){const plan=await this.prepareReset();return this.finishReset(plan);}
 discardReset(plan){this.#resets.delete(plan);}
 async prepareRestore(key){
  if(this.pageRecoveryKey(key))return this.prepareImport(this.readBackup(key));
  this.guardPending();if(!this.recoveryKey(key))throw Error('Choose a saved recovery copy.');
  if(this.#pageRecoveries.size+this.#recoveryReservations>=PAGE_RECOVERY_LIMIT)throw Error('Page recovery copies are full. Export and explicitly remove a page copy before another recovery.');
  const raw=this.storage.getItem(key);if(raw===null)throw Error('Recovery copy is missing.');const image=decodeStored(raw),current=this.storage.getItem(this.key),beforeKey=this.key+':before-restore',prior=this.storage.getItem(beforeKey);
  await this.retainAny(prior);await this.retainAny(current);const sourceKey=await this.retain(raw);this.guardPending();
  if(this.storage.getItem(key)!==raw||this.storage.getItem(this.key)!==current||this.storage.getItem(beforeKey)!==prior)throw Error('Recovery data changed. Choose the copy again.');
  if(current!==null){this.storage.setItem(beforeKey,current);if(this.storage.getItem(beforeKey)!==current)throw Error('Current-project recovery copy could not be verified.');}
  if(this.#pageRecoveries.size+this.#recoveryReservations>=PAGE_RECOVERY_LIMIT)throw Error('Page recovery copies are full. Export and explicitly remove a page copy before another recovery.');
  const plan=Object.freeze({bytes:image.length});++this.#recoveryReservations;this.#plans.set(plan,{key:sourceKey,raw,current,selectedKey:key,selectedRaw:key===beforeKey&&current!==null?current:raw,image:image.slice(),reserved:true,pageKey:this.key+':page-recovery:'+(++this.#recoverySerial)});return plan;
 }
 async prepareImport(value){
  this.guardPending();const image=bytes(value).slice();decodeImage(image);const current=this.storage.getItem(this.key);
  const key=await this.retain('X0XP1:'+base64(image));this.guardPending();
  if(this.storage.getItem(this.key)!==current)throw Error('Saved project changed while reviewing import. Review the file again.');
  return this.prepareRestore(key);
 }
 restoreBytes(plan){const state=this.#plans.get(plan);if(!state)throw Error('Recovery plan expired.');return state.image.slice();}
 holdRestore(plan,error){
  const state=this.#plans.get(plan);if(!state)return null;
  if(state.reserved){--this.#recoveryReservations;state.reserved=false;this.#pageRecoveries.set(state.pageKey,state.image);}
  if(this.pending===null){this.pending=state.image.slice();this.#pendingExpected=state.current;this.lastError=error;}
  const pending=this.pending.length===state.image.length&&this.pending.every((v,i)=>v===state.image[i]);
  return {key:state.pageKey,pending};
 }
 finishRestore(plan){
  const state=this.#plans.get(plan);if(!state)throw Error('Recovery plan expired. Choose the copy again.');
  try{
   this.guardPending();
   if(this.storage.getItem(state.key)!==state.raw||this.storage.getItem(state.selectedKey)!==state.selectedRaw||this.storage.getItem(this.key)!==state.current)throw Error('Saved data changed during native validation. Recovery write refused.');
   const saved=this.commit(state.image,state.current);if(!saved)this.holdRestore(plan,this.lastError);return saved;
  }catch(error){const held=this.holdRestore(plan,error);error.recoveryKey=held.key;error.pendingRecovery=held.pending;throw error;}
  finally{this.discardRestore(plan);}
 }
 async commitDurable(value,expected=undefined,allowed=()=>true){
  if(!this.durable)return this.commit(value,expected);
  const image=bytes(value).slice();decodeImage(image);const text='X0XP1:'+base64(image);
  if(this.pending!==null&&!this.pending.every((v,i)=>v===image[i])||this.pending!==null&&this.pending.length!==image.length){
   try{await this.durable.stage([text]);}catch(error){this.lastError=error;return false;}
   this.lastError=Error('Another browser save is pending. Retry or export it first; the newer image was retained as a recovery copy.');return false;
  }
  if(this.pending!==null&&expected===undefined)expected=this.#pendingExpected;
  this.pending=image;this.#pendingExpected=expected;
  try{
   const before=this.storage.getItem(this.key);
   // Keep the first attempt's current-value witness across failed saves. A
   // retry must not adopt an independently changed mirror as its new baseline.
   if(expected===undefined)this.#pendingExpected=before;
   if(expected!==undefined&&before!==expected&&before!==text)throw Error('A different saved project is active. Pending bytes were kept.');
   await this.durable.stage([before,text]);
   if(!allowed()||this.storage.getItem(this.key)!==before)throw Error('Project or writer changed before saving. Pending bytes were kept.');
   this.storage.setItem(this.key,text);if(this.storage.getItem(this.key)!==text)throw Error('Browser project mirror could not be verified.');
   await this.durable.activate(text,allowed);
   if(!allowed()||this.storage.getItem(this.key)!==text)throw Error('Project or writer changed during durable verification. Review the retained copies.');
   this.pending=null;this.#pendingExpected=undefined;this.lastError=null;return true;
  }catch(error){this.lastError=error;return false;}
 }
 async retryDurable(allowed=()=>true){return this.pending===null?true:this.commitDurable(this.pending,this.#pendingExpected,allowed);}
 async finishRestoreDurable(plan,allowed=this.allowed){
  if(!this.durable)return this.finishRestore(plan);
  const state=this.#plans.get(plan);if(!state)throw Error('Recovery plan expired. Choose the copy again.');
  try{
   this.guardPending();
   if(this.storage.getItem(state.key)!==state.raw||this.storage.getItem(state.selectedKey)!==state.selectedRaw||this.storage.getItem(this.key)!==state.current)throw Error('Saved data changed during native validation. Recovery write refused.');
   const saved=await this.commitDurable(state.image,state.current,allowed);if(!saved)this.holdRestore(plan,this.lastError);return saved;
  }catch(error){const held=this.holdRestore(plan,error);error.recoveryKey=held.key;error.pendingRecovery=held.pending;throw error;}
  finally{this.discardRestore(plan);}
 }
 async finishResetDurable(plan,allowed=this.allowed){
  if(!this.durable)return this.finishReset(plan);
  const state=this.#resets.get(plan);if(!state)throw Error('Reset plan expired.');this.guardPending();
  try{
   if(!allowed()||this.storage.getItem(this.key)!==state.raw)throw Error('Saved project or writer changed. Reset refused.');
   await this.durable.activate(null,allowed);
   if(!allowed()||this.storage.getItem(this.key)!==state.raw)throw Error('Saved project changed during durable reset. Recovery copies were kept.');
   this.storage.removeItem(this.key);if(this.storage.getItem(this.key)!==null)throw Error('Durable reset completed; browser mirror needs attention. Recovery copies were kept.');
   return {reset:true,hadProject:state.raw!==null};
  }finally{this.#resets.delete(plan);}
 }
 discardRestore(plan){const state=this.#plans.get(plan);if(state?.reserved)--this.#recoveryReservations;this.#plans.delete(plan);}
}

export {decodeStored};
