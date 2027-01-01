// SPDX-License-Identifier: GPL-3.0-only
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
export function stripMessage(p,m){
 if(m.type!=='strip-review-command')return false;
 const reply={type:'strip-review-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 if(m.abi!==1||!uint(m.request)||!m.request||(m.op!=='snapshot'&&m.op!=='apply')){p.port.postMessage(reply);return true;}
 if(m.generation!==p.loadGeneration||p.loading||p.editOwner!==null)reply.result=-3;
 else if(!p.ex?.web_strip_preview_snapshot||!p.ex?.web_strip_apply)reply.result=-2;
 else if(m.op==='snapshot'){
  const ptr=p.ex.web_strip_preview_snapshot();
  if(!ptr)reply.result=-3;
  else{reply.result=0;reply.words=Array.from(new Uint32Array(p.ex.memory.buffer,ptr,155));reply.audio=Array.from({length:150},(_,i)=>p.ex.web_strip_audio_value(Math.floor(i/6),i%6));}
 }else if(['fingerprint','revision','epoch','lockrev','index','includeBypassed'].every(k=>uint(m[k]))&&m.index<=1&&m.includeBypassed<=1&&Array.isArray(m.edits)&&m.edits.length<=25&&m.edits.every(uint)){
  new Uint32Array(p.ex.memory.buffer,p.ex.web_strip_edits(),m.edits.length).set(m.edits);
  reply.result=p.ex.web_strip_apply(m.fingerprint,m.revision,m.epoch,m.lockrev,m.index,m.includeBypassed,m.edits.length);
 }
 p.port.postMessage(reply);return true;
}
