// SPDX-License-Identifier: GPL-3.0-only
import {followSnapshot} from './follow-worklet.mjs';
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
export function memorySnapshot(p){
 const ex=p.ex,mem=p.mem??ex?.memory;if(!ex||!mem?.buffer)throw Error('Emulator memory is unavailable');
 const linearBytes=mem.buffer.byteLength;
 let projectStructureBytes=null,currentObjectSizes=null,currentObjectCapacityBytes=null;
 if(ex.web_le_sizes){const n=ex.web_le_sizes(0);if(!uint(n))throw Error('Invalid project size');projectStructureBytes=n;}
 if(ex.web_nobj&&ex.web_store_len&&ex.web_store_max){
  const count=ex.web_nobj(),max=ex.web_store_max();if(!uint(count)||count>32||!uint(max)||max>131072)throw Error('Unsupported object storage layout');
  currentObjectSizes=Array.from({length:count},(_,i)=>{const n=ex.web_store_len(i);if(!Number.isInteger(n)||n< -1||n>max)throw Error('Invalid saved-object size');return n<0?null:n;});currentObjectCapacityBytes=count*max;
 }
 return {linearBytes,linearPages:linearBytes/65536,projectStructureBytes,currentObjectSizes,currentObjectPayloadBytes:currentObjectSizes===null?null:currentObjectSizes.reduce((sum,n)=>sum+(n??0),0),currentObjectCapacityBytes,firmware:followSnapshot(ex)?.firmware??null};
}
export function observerMemoryMessage(p,m){
 if(m.type!=='observer-memory-command')return false;
 const r={type:'observer-memory-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 if(m.abi!==1||!uint(m.request)||!m.request||m.op!=='read'){p.port.postMessage(r);return true;}
 if(p.loading||m.generation!==p.loadGeneration||m.session!==p.loadGeneration||p.editOwner!==null||p.compositionManualReview){r.result=-3;p.port.postMessage(r);return true;}
 try{r.memory=memorySnapshot(p);r.result=0;}catch(error){r.result=-2;r.message=error.message;}
 p.port.postMessage(r);return true;
}
