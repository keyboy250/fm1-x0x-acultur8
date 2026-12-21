// SPDX-License-Identifier: GPL-3.0-only
import {fields,lockNames,valid,decode,noteName} from './constraints-schema.mjs?v=standalone249-ad6da5f9';
const $=id=>document.getElementById(id),inputs=new Map(),locks=[],drafts=new Map(),pending=new Map();
let frame=null,state=null,working=false,uncertain=false,serial=0,generation=0,saveReview=false,awaitingSave=false,storedResult=null;
for(let index=0;index<fields.length;index++){
  if(index===5)continue;const field=fields[index],label=document.createElement('label');label.textContent=field.label;
  const input=document.createElement(field.choices?'select':'input');input.id=`constraints-${index}`;
  if(field.choices)field.choices.forEach((text,value)=>{const option=document.createElement('option');option.value=value;option.textContent=text;input.append(option);});
  else{input.type='number';input.min=field.min;input.max=field.max;input.step=1;}
  if(input.type==='number'){
    input.addEventListener('input',()=>drafts.set(index,input.value));
    const commit=()=>{if(drafts.has(index)){input.value=drafts.get(index);drafts.delete(index);edit(index,input.value);}};
    input.addEventListener('change',commit);input.addEventListener('blur',commit);
  }else input.addEventListener('change',()=>edit(index,input.value));
  inputs.set(index,input);label.append(input);
  if([1,2,6].includes(index)){const output=document.createElement('output');output.id=`constraints-hint-${index}`;label.append(output);}
  $('constraints-fields').append(label);
}
lockNames.forEach((text,bit)=>{
  const label=document.createElement('label'),input=document.createElement('input');input.type='checkbox';input.id=`constraints-lock-${bit}`;
  input.addEventListener('change',()=>{if(state)edit(5,(state.values[5]&~(1<<bit))|(input.checked?1<<bit:0));});
  locks.push(input);label.append(input,document.createTextNode(text));$('constraints-lock-fields').append(label);
});
function say(text,error=false){$('constraints-status').textContent=text;$('constraints-status').classList.toggle('constraints-error',error);}
function locked(){return working||uncertain||!state||frame?.sync?.playing||!!frame?.synthContext||!!frame?.variant?.info?.values?.[2]||state.channel<16||state.cleanupPending;}
let recoveryTarget=null;
const recoverButton=document.createElement('button');recoverButton.id='constraints-recover';recoverButton.type='button';recoverButton.textContent='Recover pad-limit editor';recoverButton.hidden=true;recoverButton.disabled=true;$('constraints-status').after(recoverButton);
function recoveryReady(){const session=window.fm1Main?.session;return uncertain&&!working&&!!state&&!state.cleanupPending&&state.channel>=16&&session&&!session.loading&&!session.closed&&frame?.generation===session.generation&&!frame.sync?.playing&&!(frame.synthContext&~8)&&!frame.variant?.info?.values?.[2]&&!saveReview;}
recoverButton.addEventListener('click',async()=>{
 if(!recoveryReady())return;const turn=generation;let recovered=false;working=true;render();say('Reading the current editor transaction…');
 try{await request(4,0,0,state.generation,true);if(turn!==generation)return;
  if(!!!state&&!state.cleanupPending&&state.channel>=16||frame.synthContext||frame.sync?.playing)throw Error('Release controls, turn REC off and finish any confirmation before recovering again.');
  uncertain=false;drafts.clear();recovered=true;say('Editor recovered. Current settings read back; no edit replayed.');
 }catch(error){if(turn===generation){uncertain=true;say(error.message,true);}}
 finally{if(turn===generation){working=false;render();if(recovered)(recoveryTarget??inputs.get(0))?.focus();}}
});
function render(){
  recoverButton.hidden=!uncertain;recoverButton.disabled=!recoveryReady();
  $('constraints-controls').disabled=$('constraints-locks').disabled=locked();
  for(const name of ['reset','undo','redo','save'])$(`constraints-${name}`).disabled=locked();
  for(const [index,input] of inputs)if(state&&!drafts.has(index)&&document.activeElement!==input)input.value=String(state.values[index]);
  locks.forEach((input,bit)=>{input.checked=!!(state?.values[5]&(1<<bit));});
  for(const index of [1,2])$(`constraints-hint-${index}`).textContent=state?noteName(state.values[index]):'';
  $('constraints-hint-6').textContent=state?`0x${state.values[6].toString(16).toUpperCase().padStart(8,'0')}`:'';
  $('constraints-owned').textContent=state?`${state.count}: ${state.notes.filter(n=>n<128).map(n=>`${n} (${noteName(n)})`).join(', ')||'None'}`:'Unavailable';
  $('constraints-channel').textContent=state?(state.channel<16?String(state.channel+1):'Off'):'Unavailable';
  $('constraints-midi-state').textContent=state?`${['Ready','No chord','Range has no notes','Channel conflict','Disconnected','Output disabled','Constraint conflict'][state.reason]}${state.cleanupPending?' | Cleanup pending':''}`:'Unavailable';
}
function request(op,index=0,value=0,engine=state?.generation,recover=false){
  const request=++serial,current=generation;
  return new Promise((resolve,reject)=>{
    const timer=setTimeout(()=>{if(pending.delete(request)){uncertain=true;render();reject(Error('No engine acknowledgement. Use Recover pad-limit editor to read current settings before editing again.'));}},5000);
    pending.set(request,{resolve,reject,timer,current,engine});
    // Signed command transport preserves all32 seed bits. Other fields stay nonnegative.
    window.fm1ControlSend({type:'constraints-command',abi:1,op,request,target:0,voice:0,index,value:value|0,generation:engine,...(recover?{recover:true}:{})});
  });
}
async function gesture(changes){
  if(locked())return;const turn=generation,engine=state.generation;working=true;render();let began=false;
  try{
    await request(3,0,0,engine);began=true;
    for(const [index,value] of changes){if(turn!==generation)throw Error('Engine restarted; edit not replayed.');await request(1,index,value,engine);}
    if(turn===generation)say('Pad limits acknowledged by the shared engine.');
  }catch(error){if(turn===generation)say(error.message,true);}
  finally{
    if(turn===generation){
      if(began&&!uncertain)try{await request(4,0,0,engine);}catch(error){say(error.message,true);}
      working=false;for(const input of inputs.values())input.blur();render();
    }
  }
}
function edit(index,raw){
  if(locked()){render();return;}const value=Number(raw);
  if(raw===''||!valid(index,value)){say(`Enter a whole number from ${fields[index].min} to ${fields[index].max}.`,true);render();return;}
  if(index===1&&value>state.values[2]||index===2&&value<state.values[1]){say('Lowest note must not exceed highest note.',true);render();return;}
  recoveryTarget=inputs.get(index)??null;return gesture([[index,value]]);
}
$('constraints-reset').addEventListener('click',()=>gesture([2,1,3,4,5,6,0].map(index=>[index,fields[index].default])));
for(const [name,op] of [['undo',5],['redo',6],['save',7]])$(`constraints-${name}`).addEventListener('click',async()=>{
  if(locked())return;const turn=generation,engine=state.generation;working=true;render();
  if(op===7){awaitingSave=true;storedResult=null;}
  try{
    const reply=await request(op,0,0,engine);if(turn!==generation)return;
    saveReview=op===7&&reply.result===2;
    if(saveReview)say('Review the native format warning. Press SEL to save or HOME to cancel.');
    else if(op===7){awaitingSave=false;if(storedResult===null)say('Project save acknowledged by the engine.');else storedMessage(storedResult);}
    else say(`${op===5?'Undo':'Redo'} acknowledged by the engine.`);
  }catch(error){if(turn===generation){awaitingSave=saveReview=false;say(error.message,true);}}
  finally{if(turn===generation){working=false;render();}}
});
function storedMessage(saved){say(saved?'Project saved in this browser.':'Browser storage failed. Keep this page open and use project recovery.',!saved);}
window.addEventListener('fm1-store',event=>{
  if(!awaitingSave&&!saveReview)return;storedResult=!!event.detail.saved;storedMessage(storedResult);awaitingSave=saveReview=false;
});
window.addEventListener('fm1-engine-session',()=>{
  generation++;recoveryTarget=null;for(const r of pending.values()){clearTimeout(r.timer);r.reject(Error('Engine restarted; request not replayed.'));}
  pending.clear();drafts.clear();frame=state=null;working=uncertain=saveReview=awaitingSave=false;storedResult=null;render();say('Reading pad limits from the engine...');
});
window.addEventListener('fm1-marked',event=>{
  const m=event.detail;
  if(m.type==='constraints-reply'){
    const r=pending.get(m.request);if(!r||r.current!==generation)return;
    if(m.result<0){pending.delete(m.request);clearTimeout(r.timer);r.reject(Error(({'-1':'Invalid setting or note range.','-2':'Pad limits unavailable in this build.','-3':'Stop playback, release controls and finish MIDI cleanup before editing.','-4':'Project is protected; load a supported project.','-5':'History or storage is full.','-6':'Save failed; inspect the native screen before retrying.'})[m.result]??`Engine refused (${m.result}).`));}
    else r.ack=m;
  }
  if(m.type==='frame'){
    const previous=frame;frame=m;state=decode(m.constraints);
    if(saveReview&&(previous?.synthContext&8)&&!(m.synthContext&8)&&!m.store){saveReview=awaitingSave=false;say('Save confirmation closed without a browser save.');}
    if(state&&$('constraints-status').textContent==='Reading pad limits from the engine...')say('Pad limits loaded from the shared engine.');
    const info=m.variant?.info,read=info?.values?.[4];
    for(const [id,r] of pending)if(r.ack&&state?.generation===r.engine&&Number.isInteger(read)&&((read-r.ack.ticket)|0)>=0&&((info.revision-r.ack.revision)|0)>=0){pending.delete(id);clearTimeout(r.timer);r.resolve(r.ack);}
    render();
  }
});
