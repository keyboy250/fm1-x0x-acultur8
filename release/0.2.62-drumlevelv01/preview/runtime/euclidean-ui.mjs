// SPDX-License-Identifier: GPL-3.0-only
import {captureRecoverySalvage} from './euclidean-journal-salvage.mjs';
import {createDurableEuclideanGroupClient} from './euclidean-group-durable.mjs';
import {DurableEuclideanClient} from './euclidean-pending-journal.mjs';
const el=id=>document.getElementById('eu-'+id);
const names=[...['BD','SD','LT','MT','HT','RS','CP','CH','OH','CR','RD'].map(n=>'Nine-oh-nine '+n),...['BD','SD','LT','MT','HT','RS / Clave','CP / Maracas','CB','CY','OH','CH'].map(n=>'Eight-oh-eight '+n),'Three-oh-three A','Three-oh-three B'];
names.forEach((name,lane)=>el('lane').add(new Option(name,lane)));
let session,busy=false,changes=0,reviewKind=null,selection=0;
const single=new DurableEuclideanClient({session:()=>session,allowed:()=>window.fm1Main?.projectWriter===true});
const batch=createDurableEuclideanGroupClient({session:()=>session,allowed:()=>window.fm1Main?.projectWriter===true});
const hasPending=()=>!!(single.pending||batch.pending);
const salvageCache=new Map();
const storageIssue=()=>single.storageError||batch.storageError;
const recovery=()=>el('recovery-kind').value==='group'?batch:single;
const status=text=>el('status').textContent=text;
const ready=()=>!!session&&!session.loading&&!session.closed&&!session.loadWait;
function render(){
 if(!recovery().pending&&hasPending())el('recovery-kind').value=single.pending?'single':'group';
 const pending=recovery().pending,available=ready()&&!busy&&single.initialized&&batch.initialized&&!storageIssue();
 el('recovery-kind').disabled=busy;el('salvage').disabled=busy;el('salvage-apply').disabled=busy||!salvageCache.get(el('recovery-kind').value)?.compatiblePendingJSON;
 el('form').disabled=!available||hasPending();
 el('apply').disabled=!available||hasPending()||!reviewKind||!changes;
 el('import').disabled=busy||hasPending()||!single.initialized||!batch.initialized||!!storageIssue();el('storage-retry').disabled=busy;
 el('export').disabled=busy||!pending;
 el('result').disabled=!available||!pending||pending.status==='retired-session';
 el('retry').disabled=!available||!pending||['expired','conflict','retired-session'].includes(pending.status);
 el('reconcile').disabled=busy||!!storageIssue()||!pending||!['expired','conflict','retired-session'].includes(pending.status)||!el('ack').checked;
 el('pending').textContent=pending?'Apply '+pending.id+': '+pending.status+'. The original request is retained for recovery; keep an exported copy too. New Euclidean edits are blocked until this is resolved.':'No unresolved Euclidean Apply.';
 if(window.fm1LiveEuclideanBlocking?.()){el('form').disabled=true;for(const id of ['retry','import'])el(id).disabled=true;}
}
function invalidate(){selection++;batch.disconnect();single.disconnect();changes=0;reviewKind=null;el('rows').replaceChildren();render();}
function number(id){const input=el(id);if(!input.value||!input.validity.valid||!Number.isInteger(input.valueAsNumber))throw Error('Check '+id+'.');return input.valueAsNumber;}
async function action(fn,readOnly=false){if(busy)return;busy=true;render();try{if(!readOnly&&window.fm1LiveEuclideanBlocking?.())throw Error('Resolve live rhythm recovery before another Euclidean edit.');await fn();}catch(error){changes=0;reviewKind=null;status(error.message+(hasPending()?' The original Apply remains recorded; check its result or export recovery.':''));}finally{busy=false;render();window.dispatchEvent(new Event('fm1-stopped-euclidean'));}}
function download(record,name){const url=URL.createObjectURL(new Blob([typeof record==='string'?record:JSON.stringify(record,null,2)],{type:'application/json'}));const a=document.createElement('a');a.href=url;a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);}
function accepted(result,grouped=false){changes=0;reviewKind=null;if(result.pending){status('Apply has no recorded result yet. Keep the recovery record; retry sends only the original request.');return;}status(result.state.rc===0?result.state.changed+(grouped?' Euclidean gate changes applied as one Undo step. Save project to keep them.':' Euclidean gate changes acknowledged. Undo is available; Save project to keep them.'):'Native Apply refused ('+result.state.rc+'). Review the project and preview again.');}
el('form').addEventListener('input',()=>{invalidate();status('Selection changed. Preview again.');});
el('preview').onclick=()=>action(async()=>{
 if(!ready()||hasPending())throw Error('Resolve pending Apply before editing.');
 invalidate();const serial=selection,range=Number(el('range').value),selected=Number(el('lane').value),hits=number('hits'),rotation=number('rotation'),pattern=number('pattern')-1,block=number('block')===0?255:number('block')-1;
 if(range===0){
  await single.connect();const snapshot=await session.request('rhythm-command',{abi:1,op:'snapshot',pattern,block});
  if(snapshot.result!==0||snapshot.words?.length!==2070)throw Error('Rhythm snapshot unavailable. Stop playback and try again.');
  const result=await single.preview({pattern,block,lane:selected,steps:snapshot.words[8+65*selected],hits,rotation});
  if(serial!==selection)throw Error('Project input changed. Preview again.');
  const r=result.state;changes=r.changed;reviewKind='single';const li=document.createElement('li');li.textContent=names[selected]+': '+hits+' hits in '+r.length+' steps, rotation '+rotation+'. '+(r.exact?'Exact rhythm.':r.hits+' note onsets; '+r.locked+' protected changes and '+r.ties+' ties preserved.');el('rows').replaceChildren(li);
 }else{
  const lanes=names.map((_,i)=>i).filter(i=>range===3||(range===1?i<11:i>=11&&i<22));
  // A save may refresh the project fingerprint between read-only pages.
  // Restart the entire preview once; never relax the native Apply witness.
  await batch.connect();let result;for(let attempt=0;attempt<2;attempt++){try{result=await batch.preview({pattern,block,recipes:lanes.map(lane=>({lane,hits,rotation}))});break;}catch(error){if(attempt||serial!==selection||!error.message.startsWith('Project changed.'))throw error;}}
  if(serial!==selection)throw Error('Project input changed. Preview again.');changes=result.changes.length;reviewKind='group';
  el('rows').replaceChildren(...result.summaries.map(r=>{const li=document.createElement('li');li.textContent=names[r.lane]+': '+r.requestedHits+' hits in '+r.steps+' steps, rotation '+r.rotation+'. '+(r.exact?'Exact rhythm.':r.resultingHits+' note onsets; '+r.protectedChanges+' protected changes and '+r.tiesPreserved+' ties preserved.');return li;}));
 }
 status(changes+' reviewed gate changes. Pitches, accents and slides are preserved.');
});
el('apply').onclick=()=>action(async()=>{const kind=reviewKind;reviewKind=null;if(kind==='single')accepted(await single.apply());else if(kind==='group')accepted(await batch.apply(),true);else throw Error('Preview before applying.');});
for(const [id,op] of [['undo',5],['redo',6]])el(id).onclick=()=>action(async()=>{if(hasPending())throw Error('Resolve pending Apply before history changes.');invalidate();const reply=await session.request('synth-command',{abi:1,op,target:0,voice:0,index:0,value:0});if(reply.result!==0)throw Error('History refused ('+reply.result+').');status('Native '+(op===5?'Undo':'Redo')+' accepted.');});
el('result').onclick=()=>action(async()=>{const owner=recovery();await owner.connect();accepted(await owner.recover(),owner===batch);},true);
el('retry').onclick=()=>action(async()=>{const owner=recovery();await owner.connect();accepted(await owner.retryPending(),owner===batch);});
el('export').onclick=()=>action(async()=>{const owner=recovery();download(owner.exportRecovery(),'euclidean-'+(owner===batch?'group-':'')+'apply-'+owner.pending.id+'-recovery.json');status('Recovery record downloaded. Keep it with your project backup.');},true);
el('import').onchange=()=>action(async()=>{const file=el('import').files?.[0];el('import').value='';if(!file)return;if(file.size>262144)throw Error('Recovery file is too large.');const data=JSON.parse(await file.text()),kind=['ac8-euclidean-group-pending','ac8-euclidean-native-group-pending'].includes(data.kind)?'group':data.kind==='ac8-euclidean-pending'?'single':null;if(!kind)throw Error('Invalid pending recovery');el('recovery-kind').value=kind;const owner=recovery();await owner.restoreRecovery(data);if(ready())await owner.connect();status('Recovery record loaded. Check result first; importing never applies a rhythm.');});
el('salvage').onclick=()=>action(async()=>{const kind=el('recovery-kind').value,owner=recovery();salvageCache.delete(kind);const captured=await captureRecoverySalvage({namespace:owner.journal.journal.namespace,canonicalize:owner.canonicalize});salvageCache.set(kind,captured);download(captured,'euclidean-'+kind+'-journal-snapshot.json');status(captured.snapshotPresent?'Recovery snapshot exported. Original storage was kept; this does not repair or apply it.':'Recovery snapshot export contains metadata only: the known snapshot key was absent. Other stores were not read.');},true);
el('salvage-apply').onclick=()=>action(async()=>{const kind=el('recovery-kind').value,captured=salvageCache.get(kind);if(!captured?.compatiblePendingJSON)throw Error('Export a snapshot with a compatible Apply first.');download(captured.compatiblePendingJSON,'euclidean-'+kind+'-captured-apply.json');status('Compatible Apply exported from the captured snapshot. Its CRC and shape were checked; no engine request was sent.');},true);
el('ack').onchange=render;el('recovery-kind').onchange=render;
el('storage-retry').onclick=()=>action(async()=>{await Promise.all([single.retryStorage(),batch.retryStorage()]);status(hasPending()?'Saved Apply recovery restored. Check its result or export it.':'Euclidean recovery storage is ready.');},true);
el('reconcile').onclick=()=>action(async()=>{const owner=recovery(),record=await owner.retirePending({id:owner.pending?.id,acknowledgeUnresolved:el('ack').checked});download({kind:'ac8-euclidean-reconciliation',acknowledgedUnresolved:true,record},'euclidean-apply-'+record.id+'-reconciled.json');el('ack').checked=false;invalidate();status('Unresolved record reconciled and downloaded. Review the project before a new preview.');},true);
function setup(){session=window.fm1Main?.session;invalidate();status(hasPending()?'Pending Apply retained across the engine change. Check its result or export recovery.':storageIssue()?'Recovery storage needs attention. Retry it or export its snapshot.':ready()?'Choose a sound and preview.':'Switch on the emulator to preview Euclidean rhythm.');render();}
window.addEventListener('fm1-engine-session',setup);
window.addEventListener('fm1-edit-intent',()=>{if(reviewKind){invalidate();status('Project input changed. Preview again.');}});
window.addEventListener('beforeunload',event=>{if(hasPending()){event.preventDefault();event.returnValue='';}});
if(window.fm1Main)setup();else window.addEventListener('fm1-page-initialized',setup,{once:true});

action(async()=>{await Promise.all([single.initialize(),batch.initialize()]);status(hasPending()?'Saved Apply recovery restored. Check its result or export it.':'Euclidean recovery storage is ready. Switch on and preview a sound.');},true);

window.fm1StoppedEuclideanBlocking=()=>busy||!single.initialized||!batch.initialized||!!storageIssue()||hasPending();
window.addEventListener('fm1-live-recovery',()=>{render();if(window.fm1LiveEuclideanBlocking?.()){el('form').disabled=true;for(const id of ['retry','import'])el(id).disabled=true;}});
