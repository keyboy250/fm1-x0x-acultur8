// SPDX-License-Identifier: GPL-3.0-only
import {retireComposition} from './boot-input.mjs';
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
const tuple=(a,n)=>Array.isArray(a)&&a.length===n&&a.every(uint);
const same=(a,b)=>a.every((v,i)=>v===b[i]);
function context(ex){
 const ptr=ex.web_composition_snapshot_batch(1,0,255);if(!ptr)return null;
 const row=new Uint32Array(ex.memory.buffer,ptr,5)[0];if(!row)return null;
 const w=new Uint32Array(ex.memory.buffer,row,8);return w[0]===1?Array.from(w.slice(3,7)):null;
}
export function manualProtectionMessage(p,m){
 if(m.type!=='manual-protection-command')return false;
 const reply={type:'manual-protection-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 const send=()=>{p.port.postMessage(reply);return true;};
 if(m.abi!==1||!uint(m.request)||!m.request||!['read','set'].includes(m.op))return send();
 if(!uint(m.generation)||m.generation!==p.loadGeneration||m.session!==undefined&&m.session!==p.loadGeneration||p.loading||p.editOwner!==null){reply.result=-3;return send();}
 const ex=p.ex;
 if(!ex?.web_manual_protection||!ex.web_manual_hierarchy||!ex.web_manual_step||!ex.web_composition_snapshot_batch){reply.result=-2;return send();}
 if(m.context!==undefined&&!tuple(m.context,4))return send();
 if(m.op==='read'){
  if(!Array.isArray(m.queries)||!Array.isArray(m.locals)||m.queries.length+m.locals.length>64||!m.queries.every(a=>tuple(a,6))||!m.locals.every(a=>tuple(a,5)&&a[0]<=1))return send();
 }else if(!tuple(m.context,4)||!tuple(m.local,5)||m.local[0]>1||!uint(m.value)||m.value>1)return send();
 const before=context(ex);if(!before){reply.result=-3;return send();}
 if(m.context&&!same(before,m.context)){reply.result=-8;return send();}
 if(m.op==='read'){
  const values=m.queries.map(a=>ex.web_manual_protection(...a));
  const locals=m.locals.map(([kind,...a])=>(kind===0?ex.web_manual_hierarchy:ex.web_manual_step)(1,0,...a,0));
  if([...values,...locals].some(v=>v!==0&&v!==1))return send();
  const after=context(ex);if(!after||!same(before,after)){reply.result=-8;return send();}
  Object.assign(reply,{result:0,context:after,values,locals});
 }else{
  const [kind,...a]=m.local;
  reply.result=(kind===0?ex.web_manual_hierarchy:ex.web_manual_step)(1,1,...a,m.value);
  if(reply.result===0){
   const after=context(ex);
   if(!after){reply.result=-3;return send();}
   if(after[3]!==before[3])retireComposition(p);
   reply.context=after;
  }
 }
 return send();
}
