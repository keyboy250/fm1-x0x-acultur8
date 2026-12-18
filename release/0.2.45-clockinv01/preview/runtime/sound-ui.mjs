// SPDX-License-Identifier: GPL-3.0-only
import {SoundClient,soundFields} from './sound-client.mjs';
import {ManualProtectionClient} from './manual-protection-client.mjs';
const el=id=>document.getElementById('filter-'+id),form=el('form');
const sounds=['PS-909 BD','PS-909 SD','PS-909 LT','PS-909 MT','PS-909 HT','PS-909 RS','PS-909 CP','PS-909 CH','PS-909 OH','PS-909 CR','PS-909 RD','PS-808 BD','PS-808 SD','PS-808 LT','PS-808 MT','PS-808 HT','PS-808 RS / Clave','PS-808 CP / Maracas','PS-808 CB','PS-808 CY','PS-808 OH','PS-808 CH','303 A','303 B'];
sounds.forEach((name,lane)=>el('lane').add(new Option(name,lane)));
let session,client,protection,snapshot,targets=[],view=0,busy=false,reading=false,revision=null;
const number=id=>{const input=el(id);if(!input.value||!input.validity.valid||!Number.isInteger(input.valueAsNumber))throw Error('Check '+id+'.');return input.valueAsNumber;};
function buttons(){const ready=!!client&&!busy&&!session.loading&&!session.closed;form.disabled=!ready;el('apply').disabled=!ready||!client.review?.edits.length;el('undo').disabled=el('redo').disabled=!ready;}
async function refresh(){
 const ticket=++view;client?.invalidate();snapshot=null;el('preview').disabled=el('apply').disabled=true;
 if(!client||session.loading||session.closed){el('result').textContent='Switch on to preview.';buttons();return;}
 reading=true;try{
  const field=el('field').value,index=soundFields.indexOf(field),lane=Number(el('lane').value),source=await client.read(field),drum=index>=4,range=el('selection').selectedIndex;
  const unsupported=drum&&(lane>=22||index===5&&source.rows[lane][3]===255);
  const paths=[[0,6,0,0,0],[0,7,0,lane,0],...(!unsupported?[[0,8,0,lane,index]]:[])];
  const state=await protection.read(unsupported?[]:[[1,index,0,255,lane,255]],paths);
  if(ticket!==view)return;if(source.context.some((v,i)=>v!==state.context[i]))throw Error('Sound settings changed. Read again.');
  snapshot=state;targets=paths;revision=source.context[1];['whole','sound','param'].forEach((id,i)=>{el(id).checked=!!state.locals[i];el(id).disabled=i===2&&unsupported;});
  el('option-label').textContent=index>=2?'Include sends at zero':'Include bypassed filter settings';el('inactive').parentElement.hidden=drum;
  el('preview').textContent=drum?'Preview drum settings':index>=2?'Preview FX sends':'Preview filters';el('apply').textContent=drum?'Apply drum settings':index>=2?'Apply FX sends':'Apply filter changes';
  el('lock-status').textContent=(unsupported?'Selected sound has no '+field+' field. ':state.values[0]?'Selected field is protected by native locks. ':'Selected field is unprotected. ')+'Native project locks · shared Undo/Redo · Save to retain.';
  const invalidRange=drum&&(range===3||range===0&&lane>=22);el('preview').disabled=busy||invalidRange;
  el('result').textContent=invalidRange?'Select a drum voice or kit for tuning and decay.':'Ready to preview.';buttons();
 }catch(error){if(ticket===view){el('result').textContent=error.message;['whole','sound','param'].forEach(id=>el(id).disabled=true);}}
 finally{if(ticket===view)reading=false;}
}
async function action(fn,keepReview=false){
 if(busy||!client)return;const owner=client,generation=session.generation;busy=true;++view;buttons();
 try{const text=await fn();if(owner===client&&session.generation===generation)el('result').textContent=text;}
 catch(error){if(owner===client&&session.generation===generation){client.invalidate();el('result').textContent=error.message;}}
 finally{if(owner===client&&session.generation===generation){busy=false;buttons();if(!keepReview)refresh();}}
}
form.addEventListener('input',event=>{
 if(event.target===el('field'))el('inactive').checked=false;
 const index=['whole','sound','param'].findIndex(id=>el(id)===event.target);
 if(index>=0){const state=snapshot,target=targets[index],value=Number(event.target.checked);if(!state||!target){refresh();return;}action(async()=>{await protection.set(state,target,value);return 'Native sound lock updated.';});}
 else refresh();
});
el('preview').onclick=()=>action(async()=>{
 const lane=Number(el('lane').value),field=el('field').value,index=soundFields.indexOf(field),range=el('selection').selectedIndex;
 const selected=sounds.map((_,i)=>i).filter(i=>(index<4||i<22)&&[i===lane,i<11,i>=11&&i<22,i>=22,true][range]);
 const result=await client.preview({field,selected,seed:number('seed'),amount:number('amount'),includeInactive:el('inactive').checked});
 const detail=result.changes.slice(0,24).map(c=>{const row=result.rows[c.lane],alternate=['Low conga','Mid conga','High conga','Clave','Maracas'],name=index>=4&&row[6]===1?alternate[c.lane-13]:sounds[c.lane];return name+' '+(index===5&&row[7]?'tail':field)+': '+c.before+' → '+c.after+(index<2?' Hz':' / 127');}).join(', ');
 return result.changes.length+' changes, '+result.protectedSounds+' protected, '+result.skipped+' skipped, '+result.unavailable+' unavailable. '+(result.liveMismatch.length?'Active/saved mismatch on '+result.liveMismatch.map(i=>sounds[i]).join(', ')+'. ':'')+detail;
},true);
el('apply').onclick=()=>action(async()=>{const count=await client.apply();return count+' reviewed sound changes applied.';},true);
for(const [id,op] of [['undo',5],['redo',6]])el(id).onclick=()=>action(async()=>{client.invalidate();const reply=await session.request('synth-command',{abi:1,op,target:0,voice:0,index:0,value:0});if(reply.result!==0)throw Error('Native history refused ('+reply.result+').');return 'Native history accepted.';});
function setup(){++view;client?.invalidate();snapshot=null;revision=null;busy=reading=false;session=window.fm1Main?.session;client=session&&!session.loading&&!session.closed?new SoundClient(session):null;protection=client?new ManualProtectionClient(session):null;buttons();refresh();}
window.addEventListener('fm1-engine-session',setup);
window.addEventListener('fm1-edit-intent',()=>{if(client?.review){client.invalidate();el('apply').disabled=true;el('result').textContent='Project input changed. Preview sound settings again.';}});
window.addEventListener('fm1-marked',event=>{const m=event.detail;if(m.type==='frame'&&client&&!busy&&!reading&&(!snapshot||m.variant?.info?.revision!==undefined&&m.variant.info.revision!==revision))refresh();});
if(window.fm1Main)setup();else window.addEventListener('fm1-page-initialized',setup,{once:true});
