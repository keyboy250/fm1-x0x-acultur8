// SPDX-License-Identifier: GPL-3.0-only
import {OP,createLiveRemoteTransport} from './live-remote-main.mjs';
import {DurableLiveRemoteClient,canonicalLivePending,LIVE_PENDING_NAMESPACE} from './live-remote-pending.mjs';
import {captureRecoverySalvage} from './euclidean-journal-salvage.mjs';
const $=id=>document.getElementById('live-'+id),provider=()=>window.fm1Main?.session;
const names=[...['Kick','Snare','Low tom','Mid tom','High tom','Rim','Clap','Closed hat','Open hat','Crash','Ride'].map(s=>'Nine-oh-nine '+s),...['Kick','Snare','Low tom','Mid tom','High tom','Rim / Clave','Clap / Maracas','Cowbell','Cymbal','Open hat','Closed hat'].map(s=>'Eight-oh-eight '+s),'Synth A','Synth B'];
names.forEach((s,i)=>$('lane').add(new Option(s,i)));
let busy=false,initialized=false,storageError=null,pending=null,cycles=null,review=null,queryId=1000;
const writer=()=>window.fm1Main?.projectWriter===true;
const client=new DurableLiveRemoteClient({provider,allowed:writer}),raw=createLiveRemoteTransport(provider);
const ready=()=>{const s=provider();return !!s&&!s.loading&&!s.loadWait&&!s.closed&&!!s.euclideanIdentity;};
const older=()=>window.fm1StoppedEuclideanBlocking?.()!==false;
const same=(a,b)=>JSON.stringify(a)===JSON.stringify(b);
const matching=ctx=>{try{return same(ctx,raw.identity());}catch{return false;}};
const nextQuery=()=>{if(queryId===0xffffffff)throw Error('Reload before another status query.');return ++queryId;};
const status=text=>$('status').textContent=text;
window.fm1LiveEuclideanBlocking=()=>busy||!initialized||!!storageError||!!pending;
function paint(){
 const available=ready()&&writer()&&initialized&&!storageError&&!busy&&!older(),owned=pending&&matching(pending.context);
 $('form').disabled=!available||!!pending;
 $('preview').disabled=!available||!!pending||!cycles;
 $('arm').disabled=!available||!!pending||!review||review.state!==2||!matching(review.context);
 $('check').disabled=busy||!ready()||!!storageError||(!pending&&!review);
 $('retry').disabled=!available||!owned;
 $('cancel').disabled=!available||!(owned&&pending.op!==OP.CANCEL||!pending&&review&&matching(review.context));
 $('export').disabled=busy||!pending;$('salvage').disabled=busy;$('storage').disabled=busy;
 $('import').disabled=busy||!initialized||!!pending||!!storageError||!writer();
 $('archive').disabled=busy||!pending||!$('ack').checked||!writer();
 $('pending').textContent=storageError?'Recovery storage needs attention. Export its snapshot before investigating.':pending?'Operation '+pending.args.id+': '+(['','Preview','Schedule','Cancel'][pending.op])+'. '+(owned?'The exact request is retained.':'This record belongs to another engine or route; it cannot be replayed here.'):'No unresolved live operation.';
 $('review').textContent=review?'Ticket '+review.ticket+': '+review.recipe.lanes.length+' sounds, '+(review.changed??'unconfirmed')+' gate changes. '+(review.state===2?'Ready to schedule.':review.state===5?'Terminal result; preview again for another edit.':'Waiting for native readback.'):'No rhythm reviewed.';
}
const notify=()=>{paint();window.dispatchEvent(new Event('fm1-live-recovery'));};
async function refresh(){try{const text=await client.load();pending=text?JSON.parse(text):null;storageError=null;initialized=true;}catch(e){storageError=e;initialized=true;throw e;}}
async function action(fn,readOnly=false){if(busy)return;busy=true;notify();try{if(!readOnly&&older())throw Error('Resolve existing stopped Euclidean recovery first.');await fn();}catch(e){status(e.message);}finally{try{await refresh();}catch(e){status(e.message);}busy=false;notify();}}
function number(id){const el=$(id);if(!el.validity.valid||!Number.isInteger(el.valueAsNumber))throw Error('Check '+id+'.');return el.valueAsNumber;}
function download(value,name){const text=typeof value==='string'?value:JSON.stringify(value,null,2),url=URL.createObjectURL(new Blob([text],{type:'application/json'})),a=document.createElement('a');a.href=url;a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(url),1000);}
async function newId(){const caps=await raw.exchange(OP.CAPS,{id:nextQuery()});if(caps.code||caps.data[1]!==1||caps.data[2]===0xffffffff)throw Error('Live session is unavailable or exhausted.');return caps.data[2]+1;}
async function snapshot(){if(!review||!matching(review.context))throw Error('Preview belongs to another engine or route.');const r=await raw.exchange(OP.STATUS,{id:nextQuery(),ticket:review.ticket});if(r.code||r.data.length!==27)throw Error('Native status unavailable ('+r.code+').');review.state=r.data[21]>>>24;review.changed=r.data[3];review.result=r.data[4]|0;return r;}
async function pollPreview(){for(let i=0;i<12;i++){await snapshot();if(review.state===2||review.state===5)break;await new Promise(r=>setTimeout(r,20));}status(review.state===2?'Preview ready. Choose a beat or bar and schedule it.':review.state===5?'Preview retired ('+review.result+'). Read the project and preview again.':'Preview accepted; check status before scheduling.');}
$('cycles').onclick=()=>action(async()=>{if(pending)throw Error('Resolve the pending operation first.');const pattern=number('pattern')-1,block=number('block')?number('block')-1:255,r=await provider().request('rhythm-command',{abi:1,op:'snapshot',pattern,block});if(r.result||r.words?.length!==2070)throw Error('Stop playback before reading sound cycles.');cycles={pattern,block,lengths:names.map((_,lane)=>r.words[8+65*lane])};review=null;status('Sound cycles read. Start playback, then preview the live rhythm.');});
$('form').addEventListener('input',e=>{if(e.target.id==='live-unit'){status(review?.state===2?'Boundary changed. The reviewed rhythm is ready to schedule.':'Boundary changed. Preview the rhythm before scheduling.');paint();return;}review=null;if(['live-pattern','live-block'].includes(e.target.id))cycles=null;status('Recipe changed. Preview again before scheduling.');paint();});
$('preview').onclick=()=>action(async()=>{
 if(pending||!cycles)throw Error('Read sound cycles and resolve pending recovery first.');const scope=$('scope').value,one=Number($('lane').value),hits=number('hits'),rotation=number('rotation');
 const lanes=names.map((_,i)=>i).filter(i=>scope==='all'||scope==='one'&&i===one||scope==='909'&&i<11||scope==='808'&&i>=11&&i<22||scope==='synths'&&i>=22);
 const recipe={pattern:cycles.pattern,block:cycles.block,lanes:lanes.map(lane=>({lane,steps:cycles.lengths[lane],hits,rotation}))};
 const context=raw.identity(),r=await client.send(OP.PREVIEW,{id:await newId(),recipe});if(r.code)throw Error('Preview envelope refused ('+r.code+'). Recovery was kept.');const resolved=await client.resolve(nextQuery(),nextQuery());if(!resolved.resolved)throw Error('Preview acknowledgement needs recovery.');if((r.data[2]|0)!==0)throw Error('Native Preview refused ('+(r.data[2]|0)+'). Confirm playback and current cycles.');review={ticket:r.data[1],recipe,context,state:1};await pollPreview();
});
$('arm').onclick=()=>action(async()=>{if(!review||review.state!==2||pending)throw Error('A ready preview is required.');const r=await client.send(OP.ARM,{id:await newId(),ticket:review.ticket,unit:Number($('unit').value)});if(r.code||(r.data[2]|0)!==0)throw Error('Schedule was refused. Check recovery result.');status('Schedule accepted for the next '+($('unit').value==='24'?'beat':'bar')+'. Check status to confirm completion.');});
$('check').onclick=()=>action(async()=>{
 if(!pending){await pollPreview();return;}const original=pending,r=await client.resolve(nextQuery(),nextQuery());if(!r.resolved){status('No verified completion yet. Keep this operation for result checks or export.');return;}
 if(original.op===OP.PREVIEW&&(r.receipt.data[2]|0)===0){review={ticket:r.receipt.data[1],recipe:original.args.recipe,context:original.context,state:1};await pollPreview();return;}
 const rc=r.status?r.status.data[4]|0:r.receipt.data[2]|0;status(rc===0?'Rhythm edit completed as one Undo step. Save project to keep it.':rc===-20?'Pending rhythm cancelled; no late edit will be applied.':'Operation ended without applying ('+rc+'). Review the project before another edit.');review=null;
},true);
$('retry').onclick=()=>action(async()=>{const r=await client.retry();status(r.code?'Exact retry refused ('+r.code+'). Keep the recovery record.':'Exact original request acknowledged. Check status to confirm its outcome.');});
$('cancel').onclick=()=>action(async()=>{let receipt;if(pending)receipt=await client.cancelPending(await newId(),nextQuery());else if(review)receipt=await client.send(OP.CANCEL,{id:await newId(),ticket:review.ticket});else throw Error('No operation to cancel.');if(receipt.code||(receipt.data[2]|0)!==0)throw Error('Cancel was refused. Check the recorded result.');const r=await client.resolve(nextQuery(),nextQuery());if(!r.resolved)status('Cancel accepted; check its terminal result.');else{const rc=r.status?r.status.data[4]|0:r.receipt.data[2]|0;status(rc===-20?'Pending rhythm cancelled; no late edit will be applied.':rc===0?'The original edit had already completed. Cancel does not undo it; inspect the project and use Undo if needed.':'Operation ended ('+rc+'). Inspect the project before another edit.');}review=null;});
$('export').onclick=()=>action(async()=>{download(await client.exportRecovery(),'live-rhythm-operation-'+pending.args.id+'.json');status('Exact pending operation exported. No edit was sent.');},true);
$('salvage').onclick=()=>action(async()=>{const raw=await captureRecoverySalvage({namespace:LIVE_PENDING_NAMESPACE,canonicalize:canonicalLivePending});download(raw,'live-rhythm-recovery-snapshot.json');status('Recovery snapshot exported; original storage was kept.');},true);
$('storage').onclick=()=>action(async()=>{await refresh();status(pending?'Recovery restored. Check its result or export it.':'Live recovery storage is ready.');},true);
$('import').onchange=()=>action(async()=>{const file=$('import').files?.[0];$('import').value='';if(!file)return;if(file.size>16384)throw Error('Recovery file is too large.');const text=canonicalLivePending(await file.text());await client.journal.prepare(text,writer);review=null;status('Recovery imported. Check the result first; import never sends an edit.');},true);
$('ack').onchange=paint;
$('archive').onclick=()=>action(async()=>{if(!pending||!$('ack').checked)throw Error('Review and acknowledge the unresolved operation first.');const text=await client.exportRecovery(),j=client.journal.journal,s=await j.snapshot();if(s.current===null||canonicalLivePending(s.current)!==text)throw Error('Recovery changed. Review its current record before archiving.');download(text,'live-rhythm-unresolved-operation-'+pending.args.id+'.json');await j.write({expectedRevision:s.revision,expectedCurrent:s.current,current:null,retain:[{kind:'recovery',value:text}],allowed:writer});$('ack').checked=false;review=null;status('Unresolved record archived and exported. Inspect the project before another edit.');},true);
window.addEventListener('fm1-engine-session',()=>{client.retire();cycles=review=null;paint();});
window.addEventListener('fm1-stopped-euclidean',paint);window.addEventListener('fm1-project-storage',paint);
window.addEventListener('beforeunload',e=>{if(pending||storageError){e.preventDefault();e.returnValue='';}});
action(async()=>{await window.fm1Main?.storage;await refresh();status(pending?'Saved live operation restored. Check its result or export it.':'Live recovery storage is ready. Read sound cycles while stopped.');},true);
