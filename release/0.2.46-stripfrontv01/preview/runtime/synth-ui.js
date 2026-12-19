// SPDX-License-Identifier: GPL-3.0-only
// Browser editor; all authoritative values and source ownership come from C.
const $=id=>document.getElementById(id);
const labels=['Engine','PHASE shape','PHASE colour','PHASE drive','Octave fold','Fold lowest MIDI note','Fold highest MIDI note','Note source','ARP note 1','ARP note 2','ARP note 3','ARP note 4'];
const limits=[1,7,127,15,1,127,127,1,127,127,127,127];
const owners=['NONE','SEQ','MIDI','PLAY'];
const inputs=[],requests=new Map(),drafts=new Map();
let serial=0,frame=null,working=false,uncertain=false,generation=0,saveReview=false;
for(let part=0;part<2;part++){
  const group=document.createElement('fieldset');group.id=`synth-controls-${part}`;group.disabled=true;
  const legend=document.createElement('legend');legend.textContent=`Synth ${part+1}`;group.append(legend);
  labels.forEach((text,index)=>{
    const label=document.createElement('label');label.textContent=text;
    const input=document.createElement([0,4,7].includes(index)?'select':'input');
    input.id=`synth-${part}-${index}`;input.dataset.part=part;input.dataset.index=index;
    if(input.tagName==='SELECT'){
      const choices=index===0?['Classic','PHASE']:index===4?['Off','On']:['Pattern','ARP 4'];
      choices.forEach((title,value)=>{const o=document.createElement('option');o.value=value;o.textContent=title;input.append(o);});
    }else{input.type='number';input.min=0;input.max=limits[index];input.step=1;}
    if(input.type==='number'){
      input.addEventListener('input',()=>drafts.set(input,input.value));
      const commit=()=>{if(drafts.has(input)){input.value=drafts.get(input);drafts.delete(input);edit(input);}};
      input.addEventListener('change',commit);input.addEventListener('blur',commit);
    }else input.addEventListener('change',()=>edit(input));
    inputs.push(input);label.append(input);group.append(label);
  });
  const state=document.createElement('p');state.id=`synth-owner-${part}`;group.append(state);$('synth-parts').append(group);
}
function say(text,error=false){$('synth-status').textContent=text;$('synth-status').classList.toggle('synth-error',error);}
function supported(){return frame?.synth?.length===2&&frame.synth.every(s=>s?.abi===1&&s.section===100&&s.values?.length===13);}
function locked(){return working||uncertain||!supported()||frame.sync?.playing||!!frame.synthContext||!!frame.variant?.info?.values?.[2];}
let recoveryTarget=null;
const recoverButton=document.createElement('button');recoverButton.id='synth-recover';recoverButton.type='button';recoverButton.textContent='Recover synth editor';recoverButton.hidden=true;recoverButton.disabled=true;$('synth-status').after(recoverButton);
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
    $(`synth-controls-${part}`).disabled=locked();
    $(`synth-owner-${part}`).textContent=supported()?`Voice from ${owners[frame.synth[part].values[12]]??'UNKNOWN'}`:'State unavailable.';
  }
  for(const input of inputs){
    const values=frame?.synth?.[Number(input.dataset.part)]?.values;
    if(values&&!drafts.has(input)&&document.activeElement!==input)input.value=String(values[Number(input.dataset.index)]);
  }
  for(const id of ['synth-undo','synth-redo','synth-save'])$(id).disabled=locked();
}
function request(op,target=0,index=0,value=0,recover=false){
  const request=(++serial)>>>0,current=generation;
  return new Promise((resolve,reject)=>{
    const timer=setTimeout(()=>{if(requests.delete(request)){uncertain=true;render();reject(new Error('No engine acknowledgement. Use Recover synth editor to read current settings before editing again.'));}},5000);
    requests.set(request,{resolve,reject,timer,current});
    window.fm1ControlSend({type:'synth-command',abi:1,op,request,target,voice:0,index,value,...(recover?{recover:true}:{})});
  });
}
async function edit(input){
  if(locked()){render();return;}
  const part=Number(input.dataset.part),index=Number(input.dataset.index),value=Number(input.value);
  if(input.value===''||!Number.isInteger(value)||value<0||value>limits[index]){say(`Enter a whole value from 0 to ${limits[index]}.`,true);input.value=frame.synth[part].values[index];return;}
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
for(const [id,op] of [['synth-undo',5],['synth-redo',6],['synth-save',7]])$(id).addEventListener('click',async()=>{
  if(locked())return;working=true;render();const turn=generation;
  try{const reply=await request(op);saveReview=reply.result===2;say(saveReview?'Review the format warning on the FM1 screen. Press SEL to save or HOME to cancel.':op===7?'Project save acknowledged by the engine.':`${op===5?'Undo':'Redo'} acknowledged by the engine.`);}
  catch(error){if(turn===generation)say(error.message,true);}finally{if(turn===generation){working=false;render();}}
});
window.addEventListener('fm1-engine-session',()=>{
  generation++;recoveryTarget=null;for(const r of requests.values()){clearTimeout(r.timer);r.reject(new Error('Engine restarted; edit not replayed.'));}
  requests.clear();drafts.clear();frame=null;working=uncertain=saveReview=false;render();say('Reading synth settings from the engine…');
});
window.addEventListener('fm1-store',event=>{
  if(!saveReview)return;
  saveReview=false;say(event.detail.saved?'Project saved in this browser.':'Engine saved, but browser storage failed. Keep this page open to preserve the current state.',!event.detail.saved);
});
window.addEventListener('fm1-marked',event=>{
  const m=event.detail;
  if(m.type==='synth-reply'){
    const r=requests.get(m.request);if(!r)return;
    if(r.current!==generation){r.reject(new Error('Engine restarted; edit not replayed.'));return;}
    if(m.result<0){requests.delete(m.request);clearTimeout(r.timer);const errors={'-1':'Invalid synth setting or fold bounds.','-2':'Synth controls are unavailable in this build.','-3':'Stop playback, release notes and finish any on-screen confirmation before trying again.','-4':'Project is protected. Load a supported project before editing.','-5':'History or storage is full.','-6':'Save failed; inspect the FM1 screen and reload before retrying.'};r.reject(new Error(errors[m.result]??`Engine refused (${m.result}).`));}
    else r.ack=m; // Keep controls locked until C publishes applied progress.
  }
  if(m.type==='frame'){
    const previous=frame;frame=m;const info=m.variant?.info,read=info?.values?.[4];
    if(saveReview&&(previous?.synthContext&8)&&!(m.synthContext&8)&&!m.store){saveReview=false;say('Save confirmation closed without a browser save.');}
    if(supported()&&$('synth-status').textContent==='Reading synth settings from the engine…')say('Synth settings loaded from the shared engine.');
    for(const [id,r] of requests)if(r.ack&&Number.isInteger(read)&&((read-r.ack.ticket)|0)>=0&&((info.revision-r.ack.revision)|0)>=0){
      requests.delete(id);clearTimeout(r.timer);r.resolve(r.ack);
    }
    render();
  }
});
