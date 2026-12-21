// SPDX-License-Identifier: GPL-3.0-only
import {FOLLOW_FIRMWARE} from './follow-control.mjs';
const u32=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
export function followSnapshot(e){
 if(!e?.web_follow_snapshot)return null;
 const p=e.web_follow_snapshot();if(!p||p%4||p+72>e.memory.buffer.byteLength)throw Error('Invalid Follow snapshot');
 const w=Array.from(new Uint32Array(e.memory.buffer,p,18));
 if(w[0]!==0x10001||w[10]!==FOLLOW_FIRMWARE)throw Error('Unsupported Follow firmware');
 const [protocol,generation,role,source,state,tickLo,tickHi,ageSamples,flags,pending,firmware,epoch,master,playing,transportPending,queueWords]=w;
 return {protocol,generation,role,source,state,tickLo,tickHi,ageSamples,flags,pending,firmware,epoch,master,playing,transportPending,queueWords};
}
export function followMessage(p,m){
 const r={type:'follow-reply',request:m.request,generation:p.loadGeneration,result:-1};
 if(m.abi!==1||!u32(m.request)||!m.request||!['read','apply'].includes(m.op)){p.port.postMessage(r);return;}
 if(p.loading||m.session!==p.loadGeneration||m.generation!==p.loadGeneration||p.editOwner!==null||p.compositionManualReview){r.result=-3;p.port.postMessage(r);return;}
 try{const e=p.ex;if(m.op==='read')r.result=0;
 else if(m.expected&&['firmware','generation','epoch','role','source'].every(k=>u32(m.expected[k]))&&[0,3].includes(m.role)){
  const s=m.expected;r.result=e.web_follow_request(s.firmware,s.generation,s.epoch,s.role|(s.source<<2),m.role);
 }
 r.status=followSnapshot(e);if(!r.status)r.result=-1;
 }catch(error){r.result=-1;r.message=String(error.message);}
 p.port.postMessage(r);
}
