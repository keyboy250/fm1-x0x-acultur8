// SPDX-License-Identifier: GPL-3.0-only
import {NativeReviewClient} from './native-review-client.mjs';
const $=id=>document.getElementById(id);
const choices={0:['Variation','Regenerate'],2:['Current pattern','All patterns'],3:['Selected sound','Selected part','All main sounds'],4:['All blocks','Current block']};
const kinds=['','Project state','Sound setting','Extended setting','Chord degree','Block duration','Live tempo','Saved tempo','Drum gate','Bass pitch','Bass gate','Bass accent','Bass slide'];
let client=null,busy=false,fields=[],pageKind=3,pageOffset=0,pageTotal=0,baseline=null;
const status=text=>{$('native-status').textContent=text;};
function contextHelp(){
 const include=fields[6]?.input.value==='1',length=window.x0xLast?.variant?.arrangement?.values?.[1];
 $('native-context-help').textContent=length===0&&!include?'No arrangement blocks reference these rows. To review standalone saved patterns, explicitly turn Include unused patterns (UNUSED) on, or create an arrangement first.':'Keep patterns and sounds in scope. Allow shared settings (SHARED) is permission, not a scope bypass; a refused proposal changes nothing.';
}
function controls(){
 contextHelp();
 const ready=!!client?.fields&&!busy;
 $('native-origin').disabled=$('native-config').disabled=!ready;
 for(const action of ['preview','undo','redo','save'])$('native-'+action).disabled=!ready;
 for(const action of ['apply','changes','reasons'])$('native-'+action).disabled=!ready||!client?.review;
 $('native-cancel').disabled=!ready||!client.staged;
 $('native-prev').disabled=!ready||!client?.review||pageOffset===0;
 $('native-next').disabled=!ready||!client?.review||pageOffset+6>=pageTotal;
 $('native-voice').disabled=Number($('native-part').value)>=2;
}
function invalidate(){client?.invalidate();$('native-rows').replaceChildren();$('native-page').textContent='';pageOffset=pageTotal=0;controls();}
function inputNumber(id){const input=$(id);if(!input.validity.valid||!Number.isInteger(input.valueAsNumber))throw Error('Check '+input.closest('label').textContent.trim()+'.');return input.valueAsNumber;}
function configFields(schema){
 fields=schema.map((field,index)=>{
  const name=index===5?'Allow shared settings (SHARED)':index===6?'Include unused patterns (UNUSED)':field.name;
  const label=document.createElement('label');label.textContent=name+' ';
  let input;
  if(choices[index]||field.max===1){input=document.createElement('select');(choices[index]??['Off','On']).forEach((name,value)=>input.add(new Option(name,value)));input.value=String(field.value);}
  else{input=document.createElement('input');input.type='number';input.min=0;input.max=field.max;input.step=1;input.value=field.value;}
  input.id='native-field-'+index;input.setAttribute('aria-label',name);input.addEventListener('input',()=>{invalidate();status('Settings changed. Preview again.');});label.append(input);return {label,input};
 });$('native-fields').replaceChildren(...fields.map(f=>f.label));
}
async function action(fn){if(busy)return;busy=true;controls();try{await fn();}catch(error){invalidate();status(error.message);}finally{busy=false;controls();}}
function value(word,type){if(type===2){const bytes=new ArrayBuffer(4),view=new DataView(bytes);view.setUint32(0,word,true);return String(view.getFloat32(0,true));}return String(type===1?word|0:word);}
async function showPage(kind,offset){
 const r=await client.page(kind,offset);pageKind=kind;pageOffset=offset;pageTotal=r.total;
 $('native-rows').replaceChildren(...r.rows.map(row=>{
  const li=document.createElement('li');
  if(kind===3){
   const scope=[row.pattern<32?'Pattern '+(row.pattern+1):'',row.block<192?'block '+(row.block+1):'',row.step<64?'step '+(row.step+1):''].filter(Boolean).join(' · ');
   li.textContent=(kinds[row.kind]??'Setting')+(scope?' · '+scope:'')+': '+value(row.before,row.valueKind)+' → '+value(row.after,row.valueKind);
  }else li.textContent='Reason '+row.reason+' · domain '+row.domain+(row.pattern<32?' · pattern '+(row.pattern+1):'')+(row.block<192?' · block '+(row.block+1):'')+' · detail '+row.detail;
  return li;
 }));
 $('native-page').textContent=(kind===3?'Changes':'Reasons')+': '+(r.total?offset+1:0)+'–'+r.next+' of '+r.total;controls();
}
async function setup(){
 const session=window.fm1Main?.session;if(!session||session.loading)return;
 client=new NativeReviewClient(session);const owner=client;status('Reading composition controls…');controls();
 try{const schema=await owner.schema();if(owner!==client)return;configFields(schema);status('Choose settings, then preview.');controls();}catch(error){if(owner===client)status(error.message);}
}
function voices(){const selected=$('native-voice').selectedIndex,names=Number($('native-part').value)===1?['BD','SD','LT','MT','HT','RS / Clave','CP / Maracas','CB','CY','OH','CH']:['BD','SD','LT','MT','HT','RS','CP','CH','OH','CR','RD'];$('native-voice').replaceChildren(...names.map((name,value)=>new Option(name,value)));$('native-voice').selectedIndex=Math.max(0,selected);}
for(const id of ['native-part','native-pattern','native-voice','native-block'])$(id).addEventListener('input',()=>{if(id==='native-part')voices();invalidate();status('Starting point changed. Preview again.');});
voices();
$('native-preview').onclick=()=>action(async()=>{
 invalidate();const part=Number($('native-part').value),block=inputNumber('native-block');
 const config=fields.map(({input})=>input.tagName==='SELECT'?Number(input.value):inputNumber(input.id));
 const r=await client.preview({part,pattern:inputNumber('native-pattern')-1,voice:part<2?Number($('native-voice').value):0,block:block?block-1:255},config);
 baseline=window.x0xLast?.variant?.info?.revision;status(r.total+' changes ready. Protected '+r.summary.protected+'; skipped '+r.summary.skipped+'; conflicts '+r.summary.conflicts+'.');await showPage(3,0);
});
$('native-apply').onclick=()=>action(async()=>{const r=await client.apply();status(r.state===3?'Reviewed composition applied. Undo is available.':'Apply acknowledged; read the current project.');$('native-rows').replaceChildren();$('native-page').textContent='';});
$('native-cancel').onclick=()=>action(async()=>{await client.discard();invalidate();status('Review discarded.');});
for(const [id,op] of [['undo',5],['redo',6],['save',7]])$('native-'+id).onclick=()=>action(async()=>{
 invalidate();const type=op===7?'synth-command':'variant-command';const r=await window.fm1Main.session.request(type,{abi:1,op,target:0,voice:0,index:0,value:0});if(r.result<0)throw Error('Engine refused '+id+' ('+r.result+').');status(r.result===2?'Save needs native format confirmation. Press SEL to confirm or HOME to cancel.':id==='save'?'Engine Save accepted. Browser persistence is reported under Project storage.':id==='undo'?'Undo accepted.':'Redo accepted.');
});
$('native-changes').onclick=()=>action(()=>showPage(3,0));$('native-reasons').onclick=()=>action(()=>showPage(4,0));
$('native-next').onclick=()=>action(()=>showPage(pageKind,pageOffset+6));$('native-prev').onclick=()=>action(()=>showPage(pageKind,Math.max(0,pageOffset-6)));
window.addEventListener('fm1-engine-session',event=>{client?.reset();client=null;invalidate();if(!event.detail.loading)setup();else status('Engine session is changing.');});
window.addEventListener('fm1-edit-intent',()=>{if(client?.review){invalidate();status('Project input changed. Preview again.');}});
window.addEventListener('fm1-marked',event=>{const m=event.detail;if(m.type==='frame')contextHelp();if(client?.review&&m.type==='frame'&&baseline!==undefined&&m.variant?.info?.revision!==baseline){invalidate();status('Project changed. Preview again.');}});
async function storageReady(){
 try{const store=await window.fm1Main.storage;
  const render=()=>{if(window.fm1ProjectStorageBusy?.()){$('project-storage-status').textContent='Saving browser project. Keep this page open until storage is verified.';$('project-export').disabled=$('project-storage-retry').disabled=true;return;}let image;try{image=store.readOnly?store.exportImage():(store.pending??store.load());}catch(error){$('project-export').disabled=$('project-storage-retry').disabled=true;$('project-storage-status').textContent=(store.readOnly?store.reason+' ':'')+'Saved image needs recovery: '+error.message;return;}
   $('project-storage-status').textContent=store.readOnly?store.reason:store.pending?'Browser save failed. Keep this page open; export or retry the pending saved image. '+(store.lastError?.message??''):image?'Complete saved browser image is readable ('+image.length+' bytes).':'No browser image has been saved yet.';
   $('project-export').disabled=!image;$('project-storage-retry').disabled=!!store.readOnly||!store.pending;
  };render();window.addEventListener('fm1-project-storage',render);
  $('project-storage-retry').onclick=async()=>{try{await window.fm1RetryProjectStorage();render();}catch(error){$('project-storage-status').textContent=error.message;}};
  $('project-export').onclick=()=>{try{const image=store.readOnly?store.exportImage():(store.pending??store.load());if(!image)return;const url=URL.createObjectURL(new Blob([image],{type:'application/octet-stream'})),link=document.createElement('a');link.href=url;link.download='fm1-browser-saved-project.x0xp';document.body.append(link);link.click();link.remove();setTimeout(()=>URL.revokeObjectURL(url),60000);$('project-file-status').textContent='Prepared '+image.length+' saved bytes. Download requested. USER1 audio is separate.';}catch(error){$('project-file-status').textContent='Project export refused: '+error.message;render();}};
 }catch(error){$('project-storage-status').textContent=error.message;}
}
if(window.fm1Main){storageReady();setup();}else window.addEventListener('fm1-page-initialized',()=>{storageReady();setup();},{once:true});
controls();
