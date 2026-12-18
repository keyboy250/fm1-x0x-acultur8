// SPDX-License-Identifier: GPL-3.0-only
const uint=v=>Number.isInteger(v)&&v>=0&&v<=0xffffffff;
export function euclideanGroupMessage(p,m){
 if(m.type!=='euclidean-group-command')return false;
 const reply={type:'euclidean-group-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 if(m.abi===1&&uint(m.request)&&m.request&&Array.isArray(m.payload)&&m.payload.length>=12&&m.payload.length<=8072&&Array.from(m.payload).every(v=>uint(v)&&v<128)){
  if(m.generation!==p.loadGeneration||p.loading||p.editOwner!==null)reply.result=-3;
  else if(!p.ex?.web_euclidean_group_exchange)reply.result=-2;
  else{const ex=p.ex,ptr=ex.web_euclidean_group_input();if(!uint(ptr)||!ptr||ptr+m.payload.length>ex.memory.buffer.byteLength)throw Error('Invalid Euclidean input buffer.');new Uint8Array(ex.memory.buffer,ptr,m.payload.length).set(m.payload);const out=ex.web_euclidean_group_exchange(m.payload.length,p.loadGeneration);if(!uint(out)||!out||out%4||out+20>ex.memory.buffer.byteLength)throw Error('Invalid Euclidean reply pointer.');const w=new Uint32Array(ex.memory.buffer,out,5);if(w[0]!==1||w[3]!==p.loadGeneration||w[2]>77||!w[4]||w[4]+w[2]>ex.memory.buffer.byteLength)throw Error('Invalid Euclidean reply bounds.');reply.result=w[1];if(reply.result===0)reply.payload=Array.from(new Uint8Array(ex.memory.buffer,w[4],w[2]));}
 }
 p.port.postMessage(reply);return true;
}
