// SPDX-License-Identifier: GPL-3.0-only
// Only C snapshots/results supply mute state, clock holds and scheduling.
const $=id=>document.getElementById(id);
const sounds=['PS-909 BD','PS-909 SD','PS-909 LT','PS-909 MT','PS-909 HT','PS-909 RS','PS-909 CP','PS-909 CH','PS-909 OH','PS-909 CR','PS-909 RD','PS-808 BD','PS-808 SD','PS-808 LT','PS-808 MT','PS-808 HT','PS-808 RS / Clave','PS-808 CP / Maracas','PS-808 CB','PS-808 CY','PS-808 OH','PS-808 CH','Synth 1','Synth 2'];
const fades=['Instant','Quarter note','Half note','One bar','Two bars'],launches=['Now','Next beat','Next bar'];
const controls=[];let state=null,pending=null,serial=0,saveReview=false,uncertain=false,nameState=null,nameDraft=null,motionState=null;
const nameControls=[];
function say(text,error=false){$('performance-status').textContent=text;$('performance-status').classList.toggle('performance-error',error);}
function select(id,label,choices,kind,index){
  const s=document.createElement('select');s.id=id;s.setAttribute('aria-label',label);
  choices.forEach((text,value)=>{const o=document.createElement('option');o.value=value;o.textContent=text;s.append(o);});
  s.addEventListener('change',()=>send(kind,index,Number(s.value)));controls.push({element:s,kind,index});return s;
}
function toggle(id,label,kind,index){
  const c=document.createElement('input');c.type='checkbox';c.id=id;c.setAttribute('aria-label',label);
  c.addEventListener('change',()=>send(kind,index,Number(c.checked)));controls.push({element:c,kind,index});return c;
}
sounds.forEach((sound,index)=>{
  const tr=document.createElement('tr'),name=document.createElement('th');name.scope='row';name.textContent=sound;tr.append(name);
  const cells=[toggle(`performance-mute-${index}`,`Mute ${sound}`,1,index),toggle(`performance-solo-${index}`,`Solo ${sound}`,2,index),select(`performance-member-${index}`,`Group for ${sound}`,['None','Group 1','Group 2','Group 3','Group 4'],4,index),select(`performance-fade-${index}`,`Sound fade for ${sound}`,fades,5,index)];
  for(const control of cells){const td=document.createElement('td');td.append(control);tr.append(td);}const gain=document.createElement('td');gain.id=`performance-gain-${index}`;gain.textContent='Unavailable';tr.append(gain);$('performance-lanes').append(tr);
});
for(let index=0;index<4;index++){
  const f=document.createElement('fieldset'),legend=document.createElement('legend');legend.textContent=`Group ${index+1}`;f.append(legend);
  for(const [text,control] of [['Mute group',toggle(`performance-group-${index}`,`Mute group ${index+1}`,3,index)],['Fade',select(`performance-group-fade-${index}`,`Fade for group ${index+1}`,fades,6,index)],['Launch',select(`performance-launch-${index}`,`Launch for group ${index+1}`,launches,7,index)]]){const label=document.createElement('label');label.textContent=text;label.append(control);f.append(label);}
  legend.id=`performance-group-name-${index}`;
  const input=document.createElement('input');input.id=`performance-name-${index}`;input.maxLength=8;input.setAttribute('aria-label',`Name for group ${index+1}`);input.autocomplete='off';
  input.addEventListener('input',()=>{if(nameDraft?.index===index){nameDraft.value=input.value;nameDraft.invalid=!/^[ -~]{0,8}$/.test(input.value);render();}});
  const button=(text,action)=>{const b=document.createElement('button');b.type='button';b.textContent=text;b.addEventListener('click',action);f.append(b);return b;};
  f.append(input);
  const rename=button('Rename',()=>{if(busy()||!namesAvailable()||state.readback[2]||state.readback[3])return;nameDraft={index,value:nameState.names[index].trimEnd(),epoch:nameState.epoch,clock:nameState.clock,generation:nameState.generation};render();input.focus();});
  const apply=button('Apply name',()=>{if(!nameDraft||nameDraft.index!==index||nameDraft.invalid||nameDraft.stale||baseBusy()||state.readback[2]||state.readback[3])return;const request=(0x80000000|(++serial&0x7fffffff))>>>0;arm({request,kind:13,name:nameDraft.value.padEnd(8,' '),index});say('Waiting for native name admission…');window.fm1ControlSend({type:'group-name-command',abi:1,request,generation:nameDraft.generation,group:index,name:pending.name,epoch:nameDraft.epoch,clock:nameDraft.clock});});
  const cancel=button('Cancel name',()=>{if(pending)return;nameDraft=null;render();say('Name draft cancelled.');});
  nameControls.push({input,rename,apply,cancel,index});
  const p=document.createElement('p');p.id=`performance-group-state-${index}`;f.append(p);$('performance-groups').append(f);
}
function available(){return state?.abi===1&&state.readback?.length===16&&state.membership?.length===24;}
function baseBusy(){return !!pending||uncertain||!available()||state.protected||!!(state.context&24);}
function busy(){return !!nameDraft||baseBusy();}
function namesAvailable(){return nameState?.abi===1&&nameState.generation===state?.generation&&nameState.epoch===state?.readback?.[7]&&nameState.clock===state?.readback?.[8]&&nameState.names?.length===4&&nameState.names.every(n=>typeof n==='string'&&/^[ -~]{8}$/.test(n));}
function render(){
  const rb=state?.readback;
  for(const {input,rename,apply,cancel,index} of nameControls){
    const editing=nameDraft?.index===index,ready=namesAvailable();
    if(!editing)input.value=ready?nameState.names[index].trimEnd():'';
    input.disabled=!editing||baseBusy();rename.disabled=busy()||!ready||!!rb?.[2]||!!rb?.[3];
    apply.disabled=!editing||baseBusy()||!!nameDraft?.invalid||!!nameDraft?.stale||!!rb?.[2]||!!rb?.[3];cancel.disabled=!editing||!!pending;
    $(`performance-group-name-${index}`).textContent=ready?(nameState.names[index].trimEnd()||`Group ${index+1}`):`Group ${index+1}`;
    for(let lane=0;lane<24;lane++)$(`performance-member-${lane}`).options[index+1].textContent=ready?(nameState.names[index].trimEnd()||`Group ${index+1}`):`Group ${index+1}`;
  }
  for(const {element,kind,index} of controls){
    const config=kind>=4;const value=!rb?0:kind===1?(rb[10]>>>index)&1:kind===2?(rb[11]>>>index)&1:kind===3?(rb[12]>>>index)&1:kind===4?state.membership[index]:kind===5?state.laneFade[index]:kind===6?state.groupFade[index]:state.launch[index];
    if(element.type==='checkbox')element.checked=!!value;else element.value=String(value);
    element.disabled=busy()||(config?!!rb?.[2]:!rb?.[1])||!!rb?.[3];
  }
  $('performance-enable').checked=!!rb?.[1];$('performance-enable').disabled=busy()||!!rb?.[2]||!!rb?.[3];
  $('performance-undo').disabled=busy()||!!rb?.[2]||!state?.configInfo?.[2];
  $('performance-redo').disabled=busy()||!!rb?.[2]||!state?.configInfo?.[3];
  $('performance-save').disabled=busy()||!!rb?.[2]||!!state?.context;
  $('performance-clock').textContent=rb?`${rb[1]?'Enabled':'Disabled'} · ${rb[2]?'playing':'stopped'} · ${rb[3]?`clock held (current causes ${rb[4]}, latched ${rb[5]})`:'clock available'} · tick ${rb[6]} · epoch ${rb[7]} · clock generation ${rb[8]}`:'Waiting for native clock state.';
  const coherent=motionState?.version===1&&motionState.bytes===200&&motionState.generation===state?.generation&&motionState.state?.length===16&&motionState.state.every((v,i)=>v===rb?.[i])&&motionState.gain?.length===24&&motionState.gain.every(v=>Number.isFinite(v)&&v>=0&&v<=1)&&motionState.launchTick?.length===4;
  for(let i=0;i<24;i++)$(`performance-gain-${i}`).textContent=coherent?`${Math.round(motionState.gain[i]*1000)/10}% · ${rb[3]?'held':!rb[2]?'stopped':motionState.movingMask&(1<<i)?'changing':'steady'}`:'Unavailable';
  for(let i=0;i<4;i++)$(`performance-group-state-${i}`).textContent=rb?`${(rb[12]>>>i)&1?'Muted intent':'Open intent'}${(rb[13]>>>i)&1?coherent?' · waiting · tick '+motionState.launchTick[i]:' · waiting for launch boundary':''}`:'Unavailable';
}
function failure(result,kind){
  if(result===-100)return 'Invalid browser control value.';
  if(result===-101)return 'Mute controls are unavailable in this build.';
  if(result===-102)return 'Finish the current panel gesture or on-screen confirmation first.';
  if(result===-103)return 'Project is protected. Load a supported project before editing.';
  if(result===-104)return 'The engine was replaced. Read fresh state before editing; this command was not replayed.';
  if(kind<=3){return ({0:'Native command queue is full. Read the current state before trying again.','-1':'Invalid mute control.','-2':'Enable the mute controller before sending intent.','-3':'The native clock or transport is held. Intent was refused.','-4':'Native command tokens are exhausted.','-5':'Arbitrary seek is unsupported.','-6':'Settings changed before admission. Read the fresh state before trying again.'})[result]??`Native refusal (${result}).`;}
  return ({'-1':'Invalid group setting.','-2':'Settings changed before admission. Read the fresh state before trying again.','-3':'Stop playback and let pending launches and fades finish before changing configuration.','-4':'Configuration epoch is exhausted.','-5':'No group-settings history is available.'})[result]??`Native refusal (${result}).`;
}
function arm(command){
  pending=command;command.timer=setTimeout(()=>{if(pending===command){pending=null;uncertain=true;say('No final native acknowledgement. Restart the panel and read fresh state before editing; this command will not be replayed.',true);render();}},5000);render();
}
function finish(){if(pending)clearTimeout(pending.timer);pending=null;render();}
function send(kind,index=0,value=0){
  if(busy()){render();return;}
  const request=(0x80000000|(++serial&0x7fffffff))>>>0;
  arm({request,kind});say('Waiting for native admission…');
  window.fm1ControlSend({type:'performance-command',abi:1,generation:state.generation,kind,request,index,value,epoch:state.readback[7],clock:state.readback[8]});
}
$('performance-enable').addEventListener('change',()=>send(8,0,Number($('performance-enable').checked)));
$('performance-undo').addEventListener('click',()=>send(9));$('performance-redo').addEventListener('click',()=>send(10));
$('performance-save').addEventListener('click',()=>{
  if(busy())return;const request=(0xc0000000|(++serial&0x3fffffff))>>>0;arm({request,kind:12});
  window.fm1ControlSend({type:'synth-command',abi:1,op:7,request,target:0,voice:0,index:0,value:0});
});
window.addEventListener('fm1-engine-session',()=>{finish();state=null;nameState=nameDraft=motionState=null;saveReview=uncertain=false;render();say('Reading native mute state…');});
window.addEventListener('fm1-store',event=>{if(saveReview){saveReview=false;say(event.detail.saved?'Project configuration saved in this browser.':'Browser storage failed. Keep this page open to preserve current state.',!event.detail.saved);}});
window.addEventListener('fm1-marked',event=>{
  const m=event.detail;
  if(m.type==='group-name-reply'&&pending?.kind===13&&m.request===pending.request){
    if(m.generation!==nameDraft?.generation)return;
    if(m.result!==0){if(nameDraft)nameDraft.stale=true;say(failure(m.result,13)+' Cancel and reopen the name editor.',true);finish();}
    else {pending.nameAck=true;say('Name admitted. Waiting for coherent native readback…');}return;
  }
  if(m.type==='synth-reply'&&pending?.kind===12&&m.request===pending.request){
    saveReview=m.result===2;say(saveReview?'Review the native format warning. Press SEL to save or HOME to cancel.':m.result<0?'Native save refused. Check the FM1 screen and current transport state.':'Native project save acknowledged.',m.result<0);finish();return;
  }
  if(m.type==='performance-reply'&&pending?.request===m.request){
    const live=pending.kind<=3;
    if(live&&m.result===1){pending.token=m.token;say(`Intent queued · token ${m.token}. Waiting for the native result.`);}
    else if((live&&m.result!==1)||(!live&&m.result!==0)){say(failure(m.result,pending.kind),true);finish();}
    else {pending.epoch=m.epoch;pending.clock=m.clock;}
    return;
  }
  if(m.type!=='frame')return;
  const old=state;state=m.performance??null;nameState=m.groupNames??null;motionState=m.performanceMotion??null;
  if(nameDraft&&state&&nameDraft.generation!==state.generation){nameDraft=null;finish();}
  if(pending?.kind===13&&pending.nameAck&&namesAvailable()&&nameDraft&&nameState.clock===nameDraft.clock&&nameState.epoch>=nameDraft.epoch&&nameState.names[pending.index]===pending.name){nameDraft=null;say('Group name acknowledged by the native engine.');finish();}
  if(!available()){render();return;}
  if(saveReview&&(old?.context&8)&&!(state.context&8)&&!m.store){saveReview=false;say('Save confirmation closed without a browser save.');}
  if($('performance-status').textContent==='Reading native mute state…')say('Mute controls loaded from the shared native engine.');
  const result=state.result;
  if(result){$('performance-result').textContent=result[0]===2?`Token ${result[1]} expired from native history.`:result[0]===1?`Token ${result[1]} was never issued in this engine.`:`Token ${result[1]} · ${['','QUEUED','CHANGED','NO CHANGE','STALE','HELD','UNAVAILABLE','INVALID','FULL','UNSUPPORTED'][result[2]]??'UNKNOWN'} · tick ${result[8]}. Intent acknowledgement does not establish completed fading.`;}
  if(pending?.token&&result?.[1]===pending.token){
    if(result[0]!==0){say('Native result is no longer available. Read current masks; this command will not be replayed.',true);finish();}
    else if(result[2]!==1){say([2,3].includes(result[2])?'Native intent acknowledged. Any quantized launch or fade continues on the native clock.':`Native result ${result[2]} refused or retired this intent.`,![2,3].includes(result[2]));finish();}
  }else if(pending?.epoch!==undefined&&state.readback[7]===pending.epoch&&state.readback[8]===pending.clock){say('Group settings acknowledged by the native engine.');finish();}
  render();
});
render();
