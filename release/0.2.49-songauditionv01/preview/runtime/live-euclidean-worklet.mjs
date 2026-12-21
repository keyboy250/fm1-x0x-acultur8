// SPDX-License-Identifier: GPL-3.0-only
export function liveEuclideanMessage(p,m){
 if(m.type!=='live-euclidean-command')return false;
 const reply={type:'live-euclidean-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 const uint=x=>Number.isInteger(x)&&x>=0&&x<=0xffffffff;
 if(!uint(m.request)||!m.request||m.abi!==1||!uint(m.pattern)||m.pattern>=32||!uint(m.voice)||m.voice>=24||!['read','set','scope'].includes(m.op)){p.port.postMessage(reply);return true;}
 if(m.generation!==p.loadGeneration||m.session!==p.loadGeneration||p.loading||p.editOwner!==null||p.compositionManualReview){reply.result=-3;p.port.postMessage(reply);return true;}
 const ex=p.ex;
 if(ex?.web_le_version?.()!==1){reply.result=-2;p.port.postMessage(reply);return true;}
 if(m.op==='scope'&&!ex.web_le_curve){reply.result=-2;p.port.postMessage(reply);return true;}
 if(m.op==='set'){
  if(!uint(m.field)||m.field>=33||!uint(m.value)||m.value>255){p.port.postMessage(reply);return true;}
  reply.result=ex.web_le_set(m.pattern,m.voice,m.field,m.value);
 }else reply.result=0;
 if(reply.result===0){
  if(ex.web_le_get(m.pattern,m.voice)!==33)throw Error('Euclidean configuration readback failed');
  reply.settings=Array.from(new Uint8Array(ex.memory.buffer,ex.web_le_buffer(),33));
  reply.pattern=m.pattern;reply.voice=m.voice;reply.expanded=!!ex.web_le_context();
  if(ex.web_le_curve){reply.curves=[];reply.phases=[];reply.wave_values=[];reply.playing=!!ex.web_le_playing();
  for(let q=0;q<4;q++){if(ex.web_le_curve(m.pattern,m.voice,q)!==33)throw Error('LFO preview failed');reply.curves.push(Array.from(new Uint32Array(ex.memory.buffer,ex.web_le_buffer(),33)));reply.phases.push(ex.web_le_phase(m.pattern,m.voice,q));reply.wave_values.push(ex.web_le_point(m.pattern,m.voice,q));}}

  const n=ex.web_le_effective(m.pattern,m.voice);reply.effective=n&&(reply.expanded||m.voice>=22)?Array.from(new Uint8Array(ex.memory.buffer,ex.web_le_buffer(),n)):null;
  if(ex.web_le_position?.(m.pattern,m.voice)===8){
   const a=Array.from(new Uint8Array(ex.memory.buffer,ex.web_le_buffer(),8));
   if(a[0]===1)reply.position={abi:1,playing:!!a[1],activePattern:a[2],step:a[3],length:a[4],rate:a[5],independent:!!a[6],valid:!!a[7]};
  }
 }
 p.port.postMessage(reply);return true;
}
