// SPDX-License-Identifier: GPL-3.0-only
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
export function drumSendMessage(p,m){
 if(m.type!=='drum-send-command')return false;
 const reply={type:'drum-send-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 if(m.abi!==1||!uint(m.request)||!m.request||(m.op!=='snapshot'&&m.op!=='apply')){p.port.postMessage(reply);return true;}
 if(m.generation!==p.loadGeneration||p.loading||p.editOwner!==null)reply.result=-3;
 else if(!p.ex?.web_send_snapshot||!p.ex?.web_drum_preview_snapshot)reply.result=-2;
 else if(m.op==='snapshot'){
  const sends=p.ex.web_send_snapshot(),drums=p.ex.web_drum_preview_snapshot();
  if(!sends||!drums)reply.result=-3;
  else{
   reply.result=0;reply.sends=Array.from(new Uint32Array(p.ex.memory.buffer,sends,155));reply.drums=Array.from(new Uint32Array(p.ex.memory.buffer,drums,181));
   reply.drumAudio=Array.from({length:44},(_,i)=>{const lane=Math.floor(i/2),index=reply.drums[5+lane*8+2+i%2];return index===255?255:p.ex.web_drum_audio_value(lane,index);});
   reply.sendAudio=Array.from({length:44},(_,i)=>{const lane=Math.floor(i/2),index=reply.sends[5+lane*6+2+i%2];return p.ex.web_drum_audio_value(lane,index);});
  }
 }else if(['fingerprint','revision','epoch','lockrev','field','includeDry'].every(k=>uint(m[k]))&&m.field<=3&&m.includeDry<=1&&Array.isArray(m.edits)&&m.edits.length<=(m.field>=2?22:25)&&m.edits.every(uint)){
  new Uint32Array(p.ex.memory.buffer,p.ex.web_send_edits(),m.edits.length).set(m.edits);
  reply.result=p.ex.web_send_apply(m.fingerprint,m.revision,m.epoch,m.lockrev,m.field,m.includeDry,m.edits.length);
 }
 p.port.postMessage(reply);return true;
}
