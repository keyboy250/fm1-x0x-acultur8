// SPDX-License-Identifier: GPL-3.0-only
import {CompositionClient} from './composition-client.mjs';
const el=id=>document.getElementById('comp-'+id),form=document.getElementById('composition-form');
let session,client,busy=false,running=false,polling=false;
const number=id=>{const input=el(id);if(!input.value||!input.validity.valid||!Number.isInteger(input.valueAsNumber))throw Error('Check '+id+'.');return input.valueAsNumber;};
function buttons(){const ready=!!client&&!busy&&!session.loading&&!session.closed;form.disabled=!ready;el('preview').disabled=!ready;el('apply').disabled=!ready||running||!client.review?.count;el('schedule').disabled=!ready||!client.review?.count;el('note-parts').disabled=!el('notes').value;el('schedule').textContent=running?'Apply at boundary':'Start and apply at boundary';}
function invalidate(){client?.invalidate();el('results').replaceChildren();buttons();}
async function action(fn){if(busy||!client)return;const owner=client,generation=session.generation;busy=true;buttons();try{await fn(()=>owner===client&&session.generation===generation);}catch(error){if(owner===client&&session.generation===generation){invalidate();el('status').textContent=error.message;}}finally{if(owner===client&&session.generation===generation){busy=false;buttons();}}}
function showBoundary(value){const reasons=['Idle','Waiting for the boundary.','Applied at pulse '+value.applied+' of the bar.','Canceled by Stop.','Canceled by Continue.','Canceled by restart.','Clock source changed.','Position changed.','Project or sound changed.','Locks changed.','Engine or Undo history busy.','Waiting for Start.'];el('live-status').textContent='Schedule '+value.ticket+'. '+(reasons[value.state]??'Unknown state.');}
form.addEventListener('input',event=>{if(event.target!==el('boundary')){invalidate();el('status').textContent='Settings changed. Preview composition again.';}});
el('preview').onclick=()=>action(async current=>{
 const fields={};for(const domain of ['rhythm','drum','strip','send','progression','notes'])if(el(domain).value)fields[domain]=el(domain).value;
 const block=number('block'),result=await client.preview({pattern:number('pattern')-1,block:block?block-1:255,seed:number('seed'),amount:number('amount'),fields,noteParts:Number(el('note-parts').value),includeInactive:el('inactive').checked});
 if(!current())return;
 el('results').replaceChildren(...result.sections.map(s=>{const li=document.createElement('li');li.textContent=s.domain+' '+s.field+': '+s.changes.length+' changes, '+s.protected+' protected, '+s.skipped+' skipped. '+s.changes.slice(0,32).map(c=>(s.domain==='notes'?'303 '+(c.bass?'B':'A')+' step '+(c.step+1):s.domain==='progression'?'Block '+(c.block+1):'Lane '+((c.lane??c.owner)+1)+(c.step===undefined?'':' step '+(c.step+1)))+': '+c.before+' → '+c.after).join(', ')+(s.seeds?.length?' Seeds: '+s.seeds.map(s=>(s.bass?'B':'A')+' '+s.before+' → '+s.after).join(', '):'');return li;}));
 el('status').textContent=result.count+' proposed changes across '+result.sections.length+' fields. Apply uses one native Undo step.';
});
el('apply').onclick=()=>action(async current=>{const result=await client.apply();if(!current())return;el('status').textContent=result.count+' reviewed changes applied as one native Undo step.';});
el('schedule').onclick=()=>action(async current=>{const result=await client.apply(Number(el('boundary').value));if(!current())return;el('status').textContent=result.count+' reviewed changes scheduled.';showBoundary(result.status);});
function setup(){client?.reset();busy=polling=running=false;session=window.fm1Main?.session;client=session&&!session.loading&&!session.closed?new CompositionClient(session):null;el('results').replaceChildren();el('status').textContent=client?'Choose fields and preview.':'Switch on to preview.';el('live-status').textContent='';buttons();}
window.addEventListener('fm1-engine-session',setup);
window.addEventListener('fm1-edit-intent',()=>{if(client?.review){invalidate();el('status').textContent='Project input changed. Preview composition again.';}});
window.addEventListener('fm1-marked',event=>{
 const m=event.detail;
 if(m.type==='composition-boundary'){const accepted=client?.boundary(m);if(accepted)showBoundary(accepted);}
 if(m.type!=='frame')return;running=!!m.sync?.playing;buttons();
 if(client?.armed&&!polling){const owner=client,generation=session.generation;polling=true;owner.status().then(status=>{if(owner!==client||generation!==session.generation)return;const accepted=owner.boundary({...status,generation});if(accepted)showBoundary(accepted);}).catch(error=>{if(owner===client)el('live-status').textContent=error.message;}).finally(()=>{if(owner===client)polling=false;});}
});
if(window.fm1Main)setup();else window.addEventListener('fm1-page-initialized',setup,{once:true});
