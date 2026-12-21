// SPDX-License-Identifier: GPL-3.0-only
import {RhythmClient} from './rhythm-client.mjs';
import {ManualProtectionClient} from './manual-protection-client.mjs';
const el=id=>document.getElementById('rh-'+id),form=document.getElementById('rhythm-form');
const fields=['gate','accent','slide','length','rate'];
const names=[...['BD','SD','LT','MT','HT','RS','CP','CH','OH','CR','RD'].map(n=>'PS-909 '+n),...['BD','SD','LT','MT','HT','RS / Clave','CP / Maracas','CB','CY','OH','CH'].map(n=>'PS-808 '+n),'303 A','303 B'];
names.forEach((name,lane)=>el('lane').add(new Option(name,lane)));
let session,client,protection,snapshot,local,view=0,busy=false,reading=false;
function number(id){const input=el(id);if(!input.value||!input.validity.valid||!Number.isInteger(input.valueAsNumber))throw Error('Check '+id+'.');return input.valueAsNumber;}
function selection(){return {pattern:number('pattern')-1,block:number('block')===0?255:number('block')-1,lane:Number(el('lane').value),step:number('step')-1,field:fields.indexOf(el('field').value)};}
function path(s){switch(el('scope').selectedIndex){case 0:return [0,0,0,0,0];case 1:return s.block===255?null:[0,1,s.block,0,0];case 2:return [0,2,s.pattern,0,0];case 3:return [0,3,s.pattern,s.lane,0];case 4:return [0,5,s.pattern,s.lane,s.field];case 5:return s.field>=3?null:[1,[1,2,3][s.field],s.pattern,s.lane,s.step];}}
function buttons(){const ready=!!client&&!busy&&!session.loading&&!session.closed;form.disabled=!ready;el('apply').disabled=!ready||!client.review?.edits.length;el('lock-undo').disabled=el('lock-redo').disabled=!ready;}
async function refresh(){
 const ticket=++view;client?.invalidate();snapshot=local=null;el('apply').disabled=el('lock').disabled=el('preview').disabled=true;
 if(!client||session.loading||session.closed){el('result').textContent='Switch on the emulator to preview a pattern.';buttons();return;}
 reading=true;try{
  const s=selection(),timing=s.field>=3,unsupported=s.field===2&&s.lane<22;
  el('step').disabled=timing;el('scope').options[5].disabled=timing;
  if(timing&&el('scope').selectedIndex===5){el('scope').selectedIndex=4;return refresh();}
  const target=path(s),readable=target&&!(unsupported&&el('scope').selectedIndex>=4);
  const state=await protection.read(unsupported?[]:[[0,s.field,s.pattern,s.block,s.lane,timing?255:s.step]],readable?[target]:[]);
  if(ticket!==view)return;snapshot=state;local=readable?target:null;
  el('lock').checked=!!state.locals[0];el('lock').disabled=!local||busy;
  el('lock-status').textContent='Native project locks · use Save project to keep changes.';
  el('effective').textContent=unsupported?'This lane has no slide field.':state.values[0]?'Protected by a native saved lock or inherited scope.':'Selected cell is unprotected.';
  const range=el('range').selectedIndex,partialAccent=s.field===1&&range===0&&s.lane<22,incompatible=s.field===2&&(range===1||range===2||range===0&&unsupported);
  el('preview').disabled=busy||partialAccent||incompatible;
  el('result').textContent=partialAccent?'Select the whole kit to preview its shared accents.':incompatible?'Select a synth or All lanes to preview slides.':'Ready to preview.';buttons();
 }catch(error){if(ticket===view){el('result').textContent=error.message;el('lock-status').textContent='Native lock readback unavailable.';}}
 finally{if(ticket===view)reading=false;}
}
async function action(fn,keepReview=false){
 if(busy||!client)return;const owner=client,generation=session.generation;busy=true;++view;buttons();
 try{const text=await fn();if(owner!==client||session.generation!==generation)return;el('result').textContent=text;}
 catch(error){if(owner===client&&session.generation===generation){client.invalidate();el('result').textContent=error.message;}}
 finally{if(owner===client&&session.generation===generation){busy=false;buttons();if(!keepReview)refresh();}}
}
form.addEventListener('input',event=>{
 if(event.target===el('lock')){const state=snapshot,target=local,value=Number(el('lock').checked);if(!state||!target){refresh();return;}action(async()=>{await protection.set(state,target,value);return 'Native lock updated.';});}
 else refresh();
});
el('preview').onclick=()=>action(async()=>{
 const s=selection(),range=el('range').selectedIndex,lanes=range===0?[s.lane]:names.map((_,i)=>i).filter(i=>range===3||(range===1?i<11:i>=11&&i<22));
 const result=await client.preview({pattern:s.pattern,block:s.block,field:fields[s.field],lanes,seed:number('seed'),amount:number('amount')});
 return result.changes.length+' changes, '+result.protectedCells+' protected, '+result.tiesPreserved+' ties preserved. '+result.changes.slice(0,16).map(c=>(c.field==='accent'?['PS-909 kit','PS-808 kit','303 A','303 B'][c.owner]:names[c.owner])+(c.step===undefined?' '+c.field:' step '+(c.step+1))+': '+c.before+' → '+c.after).join(', ');
},true);
el('apply').onclick=()=>action(async()=>{const count=await client.apply();return count+' reviewed changes applied.';},true);
for(const [id,op] of [['lock-undo',5],['lock-redo',6]])el(id).onclick=()=>action(async()=>{client.invalidate();const r=await session.request('synth-command',{abi:1,op,target:0,voice:0,index:0,value:0});if(r.result!==0)throw Error('Native history refused ('+r.result+').');return 'Native '+(op===5?'Undo':'Redo')+' accepted.';});
function setup(){++view;client?.invalidate();busy=reading=false;snapshot=local=null;session=window.fm1Main?.session;client=session&&!session.loading&&!session.closed?new RhythmClient(session):null;protection=client?new ManualProtectionClient(session):null;buttons();refresh();}
window.addEventListener('fm1-engine-session',setup);
window.addEventListener('fm1-edit-intent',()=>{if(client?.review){client.invalidate();el('apply').disabled=true;el('result').textContent='Project input changed. Preview rhythm again.';}});
window.addEventListener('fm1-marked',event=>{if(event.detail.type==='frame'&&client&&!snapshot&&!busy&&!reading&&!client.review)refresh();});
if(window.fm1Main)setup();else window.addEventListener('fm1-page-initialized',setup,{once:true});
