import {newEuclideanBoot,validEuclideanIdentity} from './euclidean-session-worklet.mjs';
// SPDX-License-Identifier: GPL-3.0-only
// Page callbacks retain their original port and browser generation. Native
// clock/route counters are independent and are never substituted for this ID.
const uint=n=>Number.isInteger(n)&&n>0&&n<=0xffffffff;
export class MainSession {
 constructor(port,{message=()=>{},transition=()=>{},audio=()=>undefined,schedule=(fn,ms)=>setTimeout(fn,ms),cancel=id=>clearTimeout(id)}={}){this.euclideanIdentity=null;this.port=port;this.message=message;this.transition=transition;this.audio=audio;this.generation=0;this.minimumGeneration=1;this.loading=true;this.closed=false;this.serial=0;this.pending=new Map();this.loadSerial=0;this.loadWait=null;this.schedule=schedule;this.cancel=cancel;}
 suspend(){this.loading=true;this.minimumGeneration=this.generation+1;this.rejectPending('Engine session is changing.');this.transition({generation:this.generation,loading:true});}
 rejectPending(text){for(const p of this.pending.values()){clearTimeout(p.timer);p.reject(Error(text));}this.pending.clear();}
 adopt(generation,retained=false,details={}){
  if(this.closed||!uint(generation)||generation<this.minimumGeneration||generation<this.generation)return false;
  if(generation===this.generation&&!this.loading)return true;
  this.rejectPending('Engine session changed. Review again.');this.generation=generation;this.loading=false;this.euclideanIdentity=validEuclideanIdentity(details.euclidean,generation);
  this.transition({generation,retained,...details,loading:false});return true;
 }
 replace(wasm,image,master=0,{savedIdle=false}={}){
  if(this.closed||this.loading||this.loadWait||!this.generation)return Promise.reject(Error('Wait for a current engine before replacing it.'));
  if(this.generation===0xffffffff||this.loadSerial===0xffffffff)return Promise.reject(Error('Reload before replacing the engine again.'));
  if(!(wasm instanceof ArrayBuffer||ArrayBuffer.isView(wasm))||!Number.isInteger(master)||master<0||master>4096||typeof savedIdle!=='boolean')return Promise.reject(Error('Invalid replacement payload.'));
  let userSlots,euclideanBoot;try{userSlots=this.audio();euclideanBoot=newEuclideanBoot();}catch(error){return Promise.reject(error);}
  const id=++this.loadSerial,previous=this.generation;
  return new Promise((resolve,reject)=>{
   const wait={id,previous,target:previous+1,resolve,reject,timer:null};this.loadWait=wait;
   wait.timer=this.schedule(()=>{if(this.loadWait===wait){wait.reject(Error('Replacement acknowledgement unavailable. Controls remain retired until verified readback or reload.'));wait.timedOut=true;}},10000);
   try{this.port.postMessage({type:'load',wasm,image,master,euclideanBoot,resetInput:true,loadRequest:id,...(savedIdle?{requireSavedIdle:true}: {}),...(userSlots===undefined?{}:{userSlots})});}
   catch(error){this.cancel(wait.timer);wait.reject(error);wait.timedOut=true;}
  });
 }
 capture(){
  const port=this.port,generation=this.generation;
  return message=>{
   if(this.closed||this.loading||!generation||this.port!==port||this.generation!==generation||message.type==='load')return false;
   const cleanup=['midi-ack','midi-cancel'].includes(message.type)||message.type==='midi-route'&&message.ready===false;
   if(this.loadWait&&(!cleanup||this.loadWait.started))return false;
   if(message.generation!==undefined&&message.generation!==generation||message.session!==undefined&&message.session!==generation)return false;
   port.postMessage({...message,generation,session:generation});return true;
  };
 }
 request(type,fields={},replyType=type.replace(/-(command|schema)$/,'')+'-reply',correlation='request'){
  if(this.serial===0xffffffff)return Promise.reject(Error('Reload before sending another request.'));
  const id=++this.serial,send=this.capture();
  return new Promise((resolve,reject)=>{
   const key=replyType+':'+id,timer=setTimeout(()=>{this.pending.delete(key);reject(Error('Engine acknowledgement unavailable. Read the project before retrying.'));},5000);
   this.pending.set(key,{resolve,reject,timer});
   try{if(!send({...fields,type,[correlation]:id,pageRequest:id}))throw Error('Engine session is unavailable or changed.');}
   catch(error){clearTimeout(timer);this.pending.delete(key);reject(error);}
  });
 }
 receive(m){
  if(this.closed||!m||typeof m!=='object')return false;
  const loadReply=['ready','load-failed','load-refused'].includes(m.type),wait=this.loadWait;
  if(m.type==='load-started'){
   if(!wait||m.loadRequest!==wait.id||m.generation!==wait.target||wait.started)return false;
   wait.started=true;this.suspend();return true;
  }
  if(loadReply&&wait&&(m.loadRequest!==wait.id||m.generation!==(m.type==='load-refused'?wait.previous:wait.target)))return false;
  if(loadReply&&wait){
   if(m.type==='load-refused'?wait.started:m.generation<this.minimumGeneration||m.generation<this.generation)return false;
   this.cancel(wait.timer);this.loadWait=null;
  }
  if(m.type==='load-refused'){
   if(!wait||wait.started)return false;
  }else if(m.type==='ready'){if(!this.adopt(m.generation,false,{euclidean:m.euclidean}))return false;}
  else if(m.type==='load-failed'){if(!this.adopt(m.generation,!!m.retainedEngine,{inputRecovery:m.inputRecovery,euclidean:m.euclidean}))return false;}
  else if(this.loading||!this.generation)return false;
  if(m.generation!==undefined&&m.generation!==this.generation||m.session!==undefined&&m.session!==this.generation)return false;
  if(loadReply&&wait){if(m.type==='ready')wait.resolve(m);else{const error=Error(m.message);error.reply=m;wait.reject(error);}}
  const key=m.type+':'+(m.id??m.request),pending=this.pending.get(key);
  if(pending&&m.pageRequest===(m.id??m.request)){clearTimeout(pending.timer);this.pending.delete(key);pending.resolve(m);return true;}
  this.message(m);return true;
 }
 close(){if(this.closed)return;this.closed=true;this.rejectPending('Engine page closed.');if(this.loadWait){this.cancel(this.loadWait.timer);this.loadWait.reject(Error('Engine page closed.'));this.loadWait=null;}this.transition({generation:this.generation,closed:true,loading:true});}
}
