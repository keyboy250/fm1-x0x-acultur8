// SPDX-License-Identifier: GPL-3.0-only
// Browser-private transport. C owns all project validation and transactions.
const uint = n => Number.isInteger(n) && n >= 0 && n <= 0xffffffff;
export function rhythmMessage(p,m){
 if(m.type!=='rhythm-command')return false;
 const reply={type:'rhythm-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 if(m.abi!==1||!uint(m.request)||!m.request||!uint(m.pattern)||m.pattern>=32||!uint(m.block)||(m.block!==255&&m.block>=192)||(m.op!=='snapshot'&&m.op!=='apply')){
  p.port.postMessage(reply);return true;
 }
 if(m.generation!==p.loadGeneration||p.loading||p.editOwner!==null)reply.result=-3;
 else if(!p.ex?.web_rhythm_snapshot||!p.ex?.web_rhythm_apply)reply.result=-2;
 else if(m.op==='snapshot'){
  const ptr=p.ex.web_rhythm_snapshot(m.pattern,m.block);
  if(!ptr)reply.result=-3;
  else {reply.result=0;reply.words=Array.from(new Uint32Array(p.ex.memory.buffer,ptr,2070));}
 }else if(['fingerprint','revision','epoch','lockrev','field','lanes'].every(k=>uint(m[k]))&&m.field<=4&&m.lanes>0&&m.lanes<0x2000000&&Array.isArray(m.edits)&&m.edits.length<=(m.field>=3?25:1600)&&m.edits.every(uint)){
  const ptr=p.ex.web_rhythm_edit_buffer();
  new Uint32Array(p.ex.memory.buffer,ptr,m.edits.length).set(m.edits);
  reply.result=p.ex.web_rhythm_apply(m.pattern,m.block,m.fingerprint,m.revision,m.epoch,m.lockrev,m.field,m.lanes,m.edits.length);
 }
 p.port.postMessage(reply);return true;
}
