// SPDX-License-Identifier: GPL-3.0-only
import {copySlot,SLOT_COUNT} from './user-slot-data.mjs';
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
export function slotSnapshot(ex,k){const ptr=ex.web_user_slot_snapshot?.(k);if(!ptr)return null;const words=Array.from(new Uint32Array(ex.memory.buffer,ptr,56));return words[0]===1&&words[1]===k&&words[2]<=16?words:null;}
export function installSlot(ex,k,sample){
 if(!ex.web_user_slot_begin||!ex.web_user_slot_zone||!ex.web_user_slot_commit||!ex.web_user_slot_abort)return -2;
 const name=new Uint8Array(ex.memory.buffer,ex.web_slot_namebuf(),9);name.fill(0);if(sample)for(let i=0;i<sample.name.length;i++)name[i]=sample.name.charCodeAt(i);
 let result=ex.web_user_slot_begin(1,k,sample?.zones.length??0);if(result!==0)return result;
 const token=ex.web_user_slot_token();let committed=false;
 try{
  for(let i=0;i<(sample?.zones.length??0);i++){const z=sample.zones[i];new Int16Array(ex.memory.buffer,ex.web_slot_pcm(),z.pcm.length).set(z.pcm);result=ex.web_user_slot_zone(token,i,z.pcm.length,z.rate);if(result!==0)return result;}
  result=ex.web_user_slot_commit(token);committed=result===0;return result;
 }finally{if(!committed)ex.web_user_slot_abort(token);}
}
export function preloadSlots(ex,samples){for(let k=0;k<SLOT_COUNT;k++)if(samples[k]!==null){const result=installSlot(ex,k,samples[k]);if(result!==0)throw Error('Saved sample '+(k+1)+' could not load ('+result+').');}}
export function userSlotMessage(p,m){
 if(m.type!=='slot-command'&&m.type!=='slot')return false;
 const legacy=m.type==='slot',reply={type:'slot-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 const op=legacy?'replace':m.op,generation=m.generation===undefined&&legacy?1:m.generation;
 if(!uint(m.k)||m.k>=SLOT_COUNT||!['read','replace'].includes(op)||!legacy&&(m.abi!==1||!uint(m.request)||!m.request)){p.port.postMessage(reply);return true;}
 if(legacy&&(!Array.isArray(m.zones)||typeof m.name!=='string')){p.port.postMessage(reply);return true;}
 if(!uint(generation)||generation!==p.loadGeneration||m.session!==undefined&&m.session!==p.loadGeneration||p.loading||!p.ex)reply.result=-3;
 else if(!p.ex.web_user_slot_snapshot)reply.result=-2;
 else if(op==='read'){reply.words=slotSnapshot(p.ex,m.k);reply.result=reply.words?0:-1;}
 else if(p.editOwner!==null)reply.result=-3;
 else{
  let sample;try{sample=copySlot(legacy?(m.zones?.length?{name:m.name,zones:m.zones}:null):m.sample);}catch(error){reply.message=error.message;p.port.postMessage(reply);return true;}
  reply.result=installSlot(p.ex,m.k,sample);
  if(reply.result===0){p.userSlots[m.k]=sample;reply.words=slotSnapshot(p.ex,m.k);}
 }
 p.port.postMessage(reply);return true;
}
