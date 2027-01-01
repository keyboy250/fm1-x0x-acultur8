// SPDX-License-Identifier: GPL-3.0-only
// Private byte transport only. Does not request MIDI access or rewrite recovery.
const uint=v=>Number.isInteger(v)&&v>=0&&v<=0xffffffff;
export function groupWireMessage(p,m){
 if(m.type!=='euclidean-group-wire-command')return false;
 const reply={type:'euclidean-group-wire-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 if(m.abi===1&&uint(m.request)&&m.request&&m.pageRequest===m.request&&Array.isArray(m.payload)&&m.payload.length>=7&&m.payload.length<=182&&Array.from(m.payload).every(v=>uint(v)&&v<256)){
  if(m.generation!==p.loadGeneration||m.session!==p.loadGeneration||p.loading||p.editOwner!==null)reply.result=-3;
  else if(!p.ex?.web_group_wire_input||!p.ex?.web_group_wire_command)reply.result=-2;
  else{const ex=p.ex,ptr=ex.web_group_wire_input();if(!uint(ptr)||!ptr||ptr+182>ex.memory.buffer.byteLength)throw Error('Invalid group wire input bounds.');new Uint8Array(ex.memory.buffer,ptr,m.payload.length).set(m.payload);const out=ex.web_group_wire_command(m.payload.length,p.loadGeneration);if(!uint(out)||!out||out%4||out+16>ex.memory.buffer.byteLength)throw Error('Invalid group wire reply pointer.');const h=new Uint32Array(ex.memory.buffer,out,4);if(h[0]!==1||h[1]>11||h[2]!==p.loadGeneration||h[3]>827||out+16+h[3]>ex.memory.buffer.byteLength)throw Error('Invalid group wire reply extent.');reply.result=h[1];if(reply.result===0){if(h[3]<37)throw Error('Invalid group wire reply length.');reply.payload=Array.from(new Uint8Array(ex.memory.buffer,out+16,h[3]));}}
 }
 p.port.postMessage(reply);return true;
}
