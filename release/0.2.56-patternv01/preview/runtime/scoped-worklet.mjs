// SPDX-License-Identifier: GPL-3.0-only
export const commandKeys=['abi','request','op','pattern','bass','block','mode','amount','seed','kind','index','a','b','value','token'];
export function scopedMessage(processor,m){
 if(m.type==='scoped-view'){
  if(m.generation===processor.loadGeneration&&Number.isInteger(m.pattern)&&m.pattern>=0&&m.pattern<32&&Number.isInteger(m.bass)&&m.bass>=0&&m.bass<2)processor.scopedSlot=m.pattern*2+m.bass;
  return true;
 }
 if(m.type!=='scoped-command')return false;
 const reply={type:'scoped-reply',request:m.request,pageRequest:m.pageRequest,generation:processor.loadGeneration,result:-1};
 const valid=commandKeys.every(k=>Number.isInteger(m[k])&&m[k]>=0&&m[k]<=0xffffffff)&&m.abi===1&&m.op>=1&&m.op<=7&&m.request>0;
 if(valid){
  if(!Number.isInteger(m.generation)||m.generation!==processor.loadGeneration||processor.loading||processor.editOwner!==null)reply.result=-3;
  else if(!processor.ex?.web_scoped_command)reply.result=-2;
  else{
   const p=processor.ex.web_scoped_command(...commandKeys.map(k=>m[k]));
   const words=Array.from(new Uint32Array(processor.mem.buffer,p,78));
   Object.assign(reply,{result:words[2]|0,token:words[3],revision:words[4],lockRevision:words[5],report:{eligible:words[6],changed:words[7],locked:words[8],skipped:words[9],seed:words[10],conflicts:words.slice(11,13)},length:words[13],notes:words.slice(14)});
  }
 }
 processor.port.postMessage(reply);return true;
}
