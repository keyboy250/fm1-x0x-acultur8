// SPDX-License-Identifier: GPL-3.0-only
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
const panel=new Set(['buttons','keys','enc','master','master-step']);
const producer=new Set(['clock-command','clock-source-retire','clock-input','clock-status','midi-route','midi-cancel','midi-drain','midi-ack','cc-input-route','cc-input-batch']);
export function acceptProducerSession(p,m){
 if(!producer.has(m.type))return null;
 // Browser engine identity is independent of native clock/route generations.
 // A replacement may legitimately reuse every native counter from its parent.
 const session=m.session===undefined?1:m.session;
 const result=!uint(session)||session!==p.loadGeneration?-104:p.loading||!p.ex?-102:0;
 if(result)p.port.postMessage({type:'producer-session-reply',messageType:m.type,request:m.request,session:p.loadGeneration,result});
 return result===0;
}
export function retireComposition(p){p.ex?.web_composition_session_retire?.();p.compositionManualReview=null;}
export function releaseRetainedControls(p){
 if(!p.ex)return null;
 p.ex.web_buttons(0);p.ex.web_keys(0);
 const owner=p.editOwner;let result=0;
 if(owner){
  const command=owner==='synth'?p.ex.web_synth_command:owner==='modulation'?p.ex.web_modulation_command:owner==='constraints'?p.ex.web_constraints_command:p.ex.web_variant_command;
  const request=owner.startsWith('variant-')?(Number(owner.slice(8))*0x40000000)>>>0:0;
  if(typeof command!=='function')result=-2;
  else{const ptr=command(1,4,request,0,0,0,0);result=new DataView(p.ex.memory.buffer,ptr,16).getInt32(12,true);}
  if(result>=0)p.editOwner=null;
 }
 return {released:true,owner,ownerClosed:!p.editOwner,result};
}
export function acceptPanelInput(p,m){
 if(!panel.has(m.type))return null;
 const generation=m.generation===undefined?1:m.generation;
 if(p.loading||!p.ex||!uint(generation)||generation!==p.loadGeneration)return false;
 const valid=m.type==='buttons'||m.type==='keys'?uint(m.mask):m.type==='enc'?Number.isInteger(m.role)&&m.role>=0&&m.role<7&&Number.isInteger(m.n)&&m.n>=-0x80000000&&m.n<=0x7fffffff:m.type==='master'?Number.isInteger(m.value)&&m.value>=0&&m.value<=4096:Number.isInteger(m.delta)&&m.delta>=-4096&&m.delta<=4096;
 if(!valid)return false;
 // Output MASTER is orthogonal to the project. New panel gestures/navigation
 // supersede a composition plan before the next UI scan or audio boundary.
 if((m.type==='buttons'||m.type==='keys')&&m.mask||m.type==='enc'&&m.n)retireComposition(p);
 return true;
}
export function validateEngine(ex){
 const functions=['web_boot','web_master','web_project_load_result','web_store_writes','web_render','web_out_l','web_out_r','web_lit_buttons','web_lit_keys','web_dim_keys','web_blits','web_fb','web_review_version','web_review_route','web_review_schema','web_review_label','web_storage_image_version','web_clock_version'];
 if(!(ex.memory instanceof WebAssembly.Memory)||!functions.every(k=>typeof ex[k]==='function')||ex.web_review_version()!==0x10001||ex.web_storage_image_version()!==1||ex.web_clock_version()!==0x10001)throw Error('This emulator engine is incompatible with the page.');
 const ptr=ex.web_review_schema();
 if(!uint(ptr)||!ptr||ptr%4||ptr+128>ex.memory.buffer.byteLength)throw Error('The emulator control schema is invalid.');
 const words=new Uint32Array(ex.memory.buffer,ptr,32);
 if(words[0]!==1||words[1]!==28||words[2]!==7||words[3]!==6||Array.from(words.slice(4)).some(w=>(w>>>16)>(w&65535)))throw Error('The emulator control schema is invalid.');
}
