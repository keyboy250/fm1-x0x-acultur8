// SPDX-License-Identifier: GPL-3.0-only
import {copySlot,sameSlot,SLOT_COUNT} from './user-slot-data.mjs';
export const SLOT_DATABASE='acultur8-fm1-private-main-native18-user1-v1';
function openDatabase(){return new Promise((resolve,reject)=>{const request=indexedDB.open(SLOT_DATABASE,1);request.onupgradeneeded=()=>request.result.createObjectStore('slots');request.onsuccess=()=>resolve(request.result);request.onerror=()=>reject(request.error??Error('Audio storage unavailable.'));});}
function unpack(value){if(value===undefined||value===null)return null;return copySlot({name:value.name,zones:value.zones?.map(z=>{if(!(z.pcm instanceof ArrayBuffer)||z.pcm.byteLength%2)throw Error('Invalid saved PCM bytes.');return {pcm:new Int16Array(z.pcm),rate:z.rate};})});}
function record(value){const s=copySlot(value);return s===null?null:{name:s.name,zones:s.zones.map(z=>({pcm:z.pcm.buffer.slice(0),rate:z.rate}))};}
export class UserSlotStore{
 constructor(open=openDatabase){this.open=open;}
 async transaction(mode,run,{signal,allowed=()=>true}={}){
  const db=await this.open();
  try{return await new Promise((resolve,reject)=>{
   if(signal?.aborted||!allowed()){reject(Error('Audio operation was retired.'));return;}
   const tx=db.transaction('slots',mode);let result;
   const abort=()=>{try{tx.abort();}catch{}};const cleanup=()=>signal?.removeEventListener('abort',abort);
   tx.oncomplete=()=>{cleanup();resolve(result);};tx.onabort=tx.onerror=()=>{cleanup();reject(tx.error??Error('Audio storage transaction did not complete.'));};
   signal?.addEventListener('abort',abort,{once:true});
   try{run(tx.objectStore('slots'),v=>result=v);}catch(error){abort();cleanup();reject(error);}
  });}finally{db.close();}
 }
 async load(){
  const raw=await this.transaction('readonly',(store,set)=>{const values=Array(SLOT_COUNT);set(values);for(let k=0;k<SLOT_COUNT;k++){const request=store.get(k);request.onsuccess=()=>values[k]=request.result;}});
  return raw.map(unpack);
 }
 async save(k,value,options={}){
  if(!Number.isInteger(k)||k<0||k>=SLOT_COUNT)throw Error('Invalid audio storage slot.');const sample=copySlot(value),data=record(sample);
  await this.transaction('readwrite',store=>{if(data===null)store.delete(k);else store.put(data,k);},options);
  const stored=await this.transaction('readonly',(store,set)=>{const request=store.get(k);request.onsuccess=()=>set(request.result);},options);
  if(!sameSlot(unpack(stored),sample))throw Error('Saved audio could not be verified.');return true;
 }
}
