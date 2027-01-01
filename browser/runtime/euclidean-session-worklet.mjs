// SPDX-License-Identifier: GPL-3.0-only
const uint=v=>Number.isInteger(v)&&v>=0&&v<=0xffffffff;
export function newEuclideanBoot(){const boot=Array.from(crypto.getRandomValues(new Uint32Array(4)));if(!boot.some(Boolean))throw Error('Engine identity unavailable.');return boot;}
function info(ex,generation){const ptr=ex.web_euclidean_identity();if(!uint(ptr)||!ptr||ptr%4||ptr+28>ex.memory.buffer.byteLength)throw Error('Invalid Euclidean identity pointer.');const w=Array.from(new Uint32Array(ex.memory.buffer,ptr,7));if(w[0]!==1||w[5]!==generation||w[6]!==1||!w.slice(1,5).some(Boolean))throw Error('Euclidean identity mismatch.');return {version:1,boot:w.slice(1,5),route:w[5],validated:true};}
export function openEuclidean(ex,generation,boot){
 const names=['web_euclidean_identity','web_euclidean_open','web_euclidean_rebind','web_euclidean_input','web_euclidean_exchange'];if(!names.some(n=>typeof ex[n]==='function'))return null;if(!names.every(n=>typeof ex[n]==='function')||!uint(generation)||!generation)throw Error('Incomplete Euclidean endpoint.');
 const ptr=ex.web_euclidean_identity();if(!uint(ptr)||!ptr||ptr%4||ptr+28>ex.memory.buffer.byteLength)throw Error('Invalid Euclidean identity pointer.');const ready=new Uint32Array(ex.memory.buffer,ptr,7)[6];
 if(ready){if(ex.web_euclidean_rebind(generation)!==0)throw Error('Euclidean route could not be rebound.');}
 else{if(!Array.isArray(boot)||boot.length!==4||!Array.from(boot).every(uint)||!boot.some(Boolean)||ex.web_euclidean_open(...boot,generation)!==0)throw Error('Euclidean engine identity could not be established.');}
 return info(ex,generation);
}
export function euclideanSessionMessage(p,m){
 if(m.type!=='euclidean-session-command')return false;
 const reply={type:'euclidean-session-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 if(m.abi===1&&uint(m.request)&&m.request&&Array.isArray(m.payload)&&m.payload.length>=12&&m.payload.length<=67&&Array.from(m.payload).every(v=>uint(v)&&v<128)){
  if(m.generation!==p.loadGeneration||p.loading||p.editOwner!==null)reply.result=-3;
  else if(!p.ex?.web_euclidean_exchange)reply.result=-2;
  else{const ex=p.ex,ptr=ex.web_euclidean_input();if(!uint(ptr)||!ptr||ptr+m.payload.length>ex.memory.buffer.byteLength)throw Error('Invalid Euclidean input buffer.');new Uint8Array(ex.memory.buffer,ptr,m.payload.length).set(m.payload);const out=ex.web_euclidean_exchange(m.payload.length,p.loadGeneration);if(!uint(out)||!out||out%4||out+20>ex.memory.buffer.byteLength)throw Error('Invalid Euclidean reply pointer.');const w=new Uint32Array(ex.memory.buffer,out,5);if(w[0]!==1||w[3]!==p.loadGeneration||w[2]>102||!w[4]||w[4]+w[2]>ex.memory.buffer.byteLength)throw Error('Invalid Euclidean reply bounds.');reply.result=w[1];if(reply.result===0)reply.payload=Array.from(new Uint8Array(ex.memory.buffer,w[4],w[2]));}
 }
 p.port.postMessage(reply);return true;
}
export function validEuclideanIdentity(value,generation){if(!value||value.version!==1||value.validated!==true||value.route!==generation||!Array.isArray(value.boot)||value.boot.length!==4||!Array.from(value.boot).every(uint)||!value.boot.some(Boolean))return null;return Object.freeze({...value,boot:Object.freeze(value.boot.slice())});}
