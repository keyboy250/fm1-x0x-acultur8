// SPDX-License-Identifier: GPL-3.0-only
export function staggerMessage(p,m){
 if(m.type!=='stagger-command')return false;
 const r={type:'stagger-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 const uint=x=>Number.isInteger(x)&&x>=0&&x<=0xffffffff;
 if(!uint(m.request)||!m.request||m.abi!==1||!uint(m.pattern)||m.pattern>=32||!uint(m.synth)||m.synth>=2||!['read','set'].includes(m.op)){p.port.postMessage(r);return true;}
 if(m.generation!==p.loadGeneration||m.session!==p.loadGeneration||p.loading||p.editOwner!==null||p.compositionManualReview){r.result=-3;p.port.postMessage(r);return true;}
 const ex=p.ex;if(!ex?.web_sm_get){r.result=-2;p.port.postMessage(r);return true;}
 if(m.op==='set'){
  const max=[1,5,7,7,1,1];if(!uint(m.field)||m.field>=6||!uint(m.value)||m.value>max[m.field]){p.port.postMessage(r);return true;}
  r.result=ex.web_sm_set(m.pattern,m.synth,m.field,m.value);
 }else r.result=0;
 if(r.result===0){if(ex.web_sm_get(m.pattern,m.synth)!==5)throw Error('Stagger readback failed');r.settings=Array.from(new Uint8Array(ex.memory.buffer,ex.web_le_buffer(),5));r.stage=ex.web_sm_stage(m.pattern,m.synth);r.playing=!!ex.web_le_playing();r.pattern=m.pattern;r.synth=m.synth;}
 p.port.postMessage(r);return true;
}
