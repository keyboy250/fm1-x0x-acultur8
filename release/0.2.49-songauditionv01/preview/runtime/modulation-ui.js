// SPDX-License-Identifier: GPL-3.0-only
// Browser editor; all authoritative values and source ownership come from C.
const $=id=>document.getElementById(id);
import {fields,valid,decode} from './modulation-schema.mjs?v=standalone249-ad6da5f9';
const inputs=[],requests=new Map(),drafts=new Map();
let serial=0,frame=null,working=false,uncertain=false,generation=0,saveReview=false;
for(let part=0;part<2;part++){
  const group=document.createElement('fieldset');group.id=`modulation-controls-${part}`;group.disabled=true;
  const legend=document.createElement('legend');legend.textContent=`Synth ${part+1}`;group.append(legend);
  fields.forEach((field,index)=>{
    const label=document.createElement('label');label.textContent=field.label;
    const input=document.createElement(field.choices?'select':'input');
    input.id=`modulation-${part}-${index}`;input.dataset.part=part;input.dataset.index=index;
    if(field.choices){
      field.choices.forEach((title,value)=>{const o=document.createElement('option');o.value=index===20?title:value;o.textContent=title;input.append(o);});
    }else{input.type='number';input.min=field.min/field.scale;input.max=field.max/field.scale;input.step=1/field.scale;}
    if(input.type==='number'){
      input.addEventListener('input',()=>drafts.set(input,input.value));
      const commit=()=>{if(drafts.has(input)){input.value=drafts.get(input);drafts.delete(input);edit(input);}};
      input.addEventListener('change',commit);input.addEventListener('blur',commit);
    }else input.addEventListener('change',()=>edit(input));
    inputs.push(input);label.append(input);group.append(label);
  });
  const state=document.createElement('p');state.id=`modulation-owner-${part}`;group.append(state);$('modulation-parts').append(group);
}
function say(text,error=false){$('modulation-status').textContent=text;$('modulation-status').classList.toggle('modulation-error',error);}
function supported(){return Number.isInteger(frame?.modulationGeneration)&&frame.modulation.length===2&&frame.modulation.every(Boolean);}
function locked(){return working||uncertain||!supported()||frame.sync?.playing||!!frame.synthContext||!!frame.variant?.info?.values?.[2];}
let recoveryTarget=null;
const recoverButton=document.createElement('button');recoverButton.id='modulation-recover';recoverButton.type='button';recoverButton.textContent='Recover modulation editor';recoverButton.hidden=true;recoverButton.disabled=true;$('modulation-status').after(recoverButton);
function recoveryReady(){const session=window.fm1Main?.session;return uncertain&&!working&&supported()&&session&&!session.loading&&!session.closed&&frame?.generation===session.generation&&!frame.sync?.playing&&!(frame.synthContext&~8)&&!frame.variant?.info?.values?.[2]&&!saveReview;}
recoverButton.addEventListener('click',async()=>{
 if(!recoveryReady())return;const turn=generation;let recovered=false;working=true;render();say('Reading the current editor transaction…');
 try{await request(4,0,0,0,true);if(turn!==generation)return;
  if(!supported()||frame.synthContext||frame.sync?.playing)throw Error('Release controls, turn REC off and finish any confirmation before recovering again.');
  uncertain=false;drafts.clear();recovered=true;say('Editor recovered. Current settings read back; no edit replayed.');
 }catch(error){if(turn===generation){uncertain=true;say(error.message,true);}}
 finally{if(turn===generation){working=false;render();if(recovered)(recoveryTarget??inputs[0])?.focus();}}
});
function render(){
  recoverButton.hidden=!uncertain;recoverButton.disabled=!recoveryReady();
  for(let part=0;part<2;part++){
    $(`modulation-controls-${part}`).disabled=locked();
    const state=frame?.modulation?.[part];
    $(`modulation-owner-${part}`).textContent=state?`Configuration ${state.accepted===state.initialized?'initialized':'waiting for render'}  |  step ${state.cursor===32?'-':state.cursor+1}  |  synchronized LFO clock ${state.syncRunning?'running':'held/stopped'}`:'State unavailable.';
  }
  for(const input of inputs){
    const values=frame?.modulation?.[Number(input.dataset.part)]?.values;
    if(values&&!drafts.has(input)&&document.activeElement!==input)input.value=String(values[Number(input.dataset.index)]/fields[Number(input.dataset.index)].scale);
  }
  for(const id of ['modulation-undo','modulation-redo','modulation-save'])$(id).disabled=locked();
}
function request(op,target=0,index=0,value=0,recover=false){
  const request=(++serial)>>>0,current=generation;
  return new Promise((resolve,reject)=>{
    const timer=setTimeout(()=>{if(requests.delete(request)){uncertain=true;render();reject(new Error('No engine acknowledgement. Use Recover modulation editor to read current settings before editing again.'));}},5000);
    requests.set(request,{resolve,reject,timer,current});
    window.fm1ControlSend({type:'modulation-command',abi:1,op,request,target,voice:0,index,value,generation:frame.modulationGeneration,...(recover?{recover:true}:{})});
  });
}
async function edit(input){
  if(locked()){render();return;}
  const part=Number(input.dataset.part),index=Number(input.dataset.index),raw=Number(input.value)*fields[index].scale,value=Math.round(raw);
  if(input.value===''||Math.abs(raw-value)>1e-7||!valid(index,value)){say(`Enter ${fields[index].min/fields[index].scale} to ${fields[index].max/fields[index].scale} in steps of ${1/fields[index].scale}.`,true);input.value=frame.modulation[part].values[index]/fields[index].scale;return;}
  recoveryTarget=input;working=true;render();let began=false;const turn=generation;
  try{
    await request(3);began=true;await request(1,part,index,value);
    say('Edit acknowledged by the shared engine.');
  }catch(error){if(turn===generation)say(error.message,true);}
  finally{
    if(turn===generation){
      if(began&&!uncertain)try{await request(4);}catch(error){say(error.message,true);}
      working=false;input.blur();render();
    }
  }
}
for(const [id,op] of [['modulation-undo',5],['modulation-redo',6],['modulation-save',7]])$(id).addEventListener('click',async()=>{
  if(locked())return;working=true;render();const turn=generation;
  try{const reply=await request(op);saveReview=reply.result===2;say(saveReview?'Review the format warning on the FM1 screen. Press SEL to save or HOME to cancel.':op===7?'Project save acknowledged by the engine.':`${op===5?'Undo':'Redo'} acknowledged by the engine.`);}
  catch(error){if(turn===generation)say(error.message,true);}finally{if(turn===generation){working=false;render();}}
});
window.addEventListener('fm1-engine-session',()=>{
  generation++;recoveryTarget=null;for(const r of requests.values()){clearTimeout(r.timer);r.reject(new Error('Engine restarted; edit not replayed.'));}
  requests.clear();drafts.clear();frame=null;working=uncertain=saveReview=false;render();say('Reading modulation settings from the engine…');
});
window.addEventListener('fm1-store',event=>{
  if(!saveReview)return;
  saveReview=false;say(event.detail.saved?'Project saved in this browser.':'Engine saved, but browser storage failed. Keep this page open to preserve the current state.',!event.detail.saved);
});
window.addEventListener('fm1-marked',event=>{
  const m=event.detail;
  if(m.type==='modulation-reply'){
    const r=requests.get(m.request);if(!r)return;
    if(r.current!==generation){r.reject(new Error('Engine restarted; edit not replayed.'));return;}
    if(m.result<0){requests.delete(m.request);clearTimeout(r.timer);const errors={'-1':'Invalid modulation setting or fold bounds.','-2':'Synth controls are unavailable in this build.','-3':'Stop playback, release notes and finish any on-screen confirmation before trying again.','-4':'Project is protected. Load a supported project before editing.','-5':'History or storage is full.','-6':'Save failed; inspect the FM1 screen and reload before retrying.'};r.reject(new Error(errors[m.result]??`Engine refused (${m.result}).`));}
    else r.ack=m; // Keep controls locked until C publishes applied progress.
  }
  if(m.type==='frame'){
    const previous=frame;frame={...m,modulation:m.modulation?.map((data,part)=>decode(part,data))};const info=m.variant?.info,read=info?.values?.[4];
    if(saveReview&&(previous?.synthContext&8)&&!(m.synthContext&8)&&!m.store){saveReview=false;say('Save confirmation closed without a browser save.');}
    if(supported()&&$('modulation-status').textContent==='Reading modulation settings from the engine…')say('Synth settings loaded from the shared engine.');
    for(const [id,r] of requests)if(r.ack&&Number.isInteger(read)&&((read-r.ack.ticket)|0)>=0&&((info.revision-r.ack.revision)|0)>=0){
      requests.delete(id);clearTimeout(r.timer);r.resolve(r.ack);
    }
    render();
  }
});
