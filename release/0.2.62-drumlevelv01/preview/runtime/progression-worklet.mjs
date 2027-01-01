// SPDX-License-Identifier: GPL-3.0-only
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
export function progressionMessage(p,m){
 if(m.type!=='progression-command')return false;
 const reply={type:'progression-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 if(m.abi!==1||!uint(m.request)||!m.request||(m.op!=='snapshot'&&m.op!=='apply')){
  p.port.postMessage(reply);return true;
 }
 if(m.generation!==p.loadGeneration||p.loading||p.editOwner!==null)reply.result=-3;
 else if(!p.ex?.web_progression_snapshot||!p.ex?.web_progression_apply)reply.result=-2;
 else if(m.op==='snapshot'){
  const ptr=p.ex.web_progression_snapshot();
  if(!ptr)reply.result=-3;
  else{
   const header=Array.from(new Uint32Array(p.ex.memory.buffer,ptr,10));
   if(header[0]===1&&header[5]<=192){reply.result=0;reply.words=Array.from(new Uint32Array(p.ex.memory.buffer,ptr,10+2*header[5]));}
  }
 }else if(['fingerprint','revision','epoch','lockrev','duration'].every(k=>uint(m[k]))&&m.duration<=1&&Array.isArray(m.edits)&&m.edits.length<=192&&m.edits.every(uint)){
  const ptr=p.ex.web_progression_edits();
  new Uint32Array(p.ex.memory.buffer,ptr,m.edits.length).set(m.edits);
  reply.result=p.ex.web_progression_apply(m.fingerprint,m.revision,m.epoch,m.lockrev,m.duration,m.edits.length);
 }
 p.port.postMessage(reply);return true;
}
