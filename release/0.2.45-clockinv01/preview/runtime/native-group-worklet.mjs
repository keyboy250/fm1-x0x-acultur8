// SPDX-License-Identifier: GPL-3.0-only
// Private browser transport for the current native group consumer. No MIDI API.
const uint=v=>Number.isInteger(v)&&v>=0&&v<=0xffffffff;
export function nativeGroupMessage(p,m){
 if(m.type!=='euclidean-native-group-command')return false;
 const reply={type:'euclidean-native-group-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 if(m.abi===1&&uint(m.request)&&m.request&&m.pageRequest===m.request&&uint(m.op)&&m.op<=3&&uint(m.applyId)&&Array.isArray(m.boot)&&m.boot.length===4&&Array.from(m.boot).every(uint)&&Array.isArray(m.payload)&&m.payload.length===(m.op===1?104:m.op===2?224:0)&&Array.from(m.payload).every(v=>uint(v)&&v<256)){
  if(m.generation!==p.loadGeneration||m.session!==p.loadGeneration||p.loading||p.editOwner!==null)reply.result=-3;
  else if(!p.ex?.web_native_group_command||!p.ex?.web_native_group_input)reply.result=-2;
  else{const ex=p.ex,mem=ex.memory.buffer,ptr=ex.web_native_group_input();if(!uint(ptr)||!ptr||ptr+224>mem.byteLength)throw Error('Invalid native group input bounds.');new Uint8Array(mem,ptr,m.payload.length).set(m.payload);const out=ex.web_native_group_command(m.op,m.payload.length,p.loadGeneration,...m.boot,m.applyId);if(!uint(out)||!out||out%4||out+20>ex.memory.buffer.byteLength)throw Error('Invalid native group reply pointer.');const w=new Uint32Array(ex.memory.buffer,out,5);if(w[0]!==1||w[1]!==m.op||w[3]!==p.loadGeneration||w[4]>184||out+20+w[4]*4>ex.memory.buffer.byteLength)throw Error('Invalid native group reply extent.');reply.result=w[2];if(reply.result===0){const words=Array.from(new Uint32Array(ex.memory.buffer,out+20,w[4]));if(m.op===0?words.length!==7:m.op===1?(words.length!==1&&words.length!==184)||((words[0]|0)===0)!==(words.length===184):words.length!==4||words[0]!==1)throw Error('Invalid native group reply shape.');reply.words=words;}}
 }
 p.port.postMessage(reply);return true;
}
