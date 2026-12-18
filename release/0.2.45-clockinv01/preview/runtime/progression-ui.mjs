// SPDX-License-Identifier: GPL-3.0-only
import {ProgressionClient} from './progression-client.mjs';
import {ManualProtectionClient} from './manual-protection-client.mjs';
const el=id=>document.getElementById('prog-'+id),form=el('form');
let session,client,protection,snapshot,view=0,busy=false,reading=false,length=0,revision=null;
const number=id=>{const input=el(id);if(!input.value||!input.validity.valid||!Number.isInteger(input.valueAsNumber))throw Error('Check '+id+'.');return input.valueAsNumber;};
function locals(){const block=number('block')-1,field=Number(el('field').value==='duration');return [[0,9,0,0,0],[0,10,block,0,0],[0,11,block,0,field]];}
function buttons(){const ready=!!client&&!busy&&!session.loading&&!session.closed;form.disabled=!ready;el('apply').disabled=!ready||!client.review?.edits.length;el('undo').disabled=el('redo').disabled=!ready;}
async function refresh(){
 const ticket=++view;client?.invalidate();snapshot=null;el('preview').disabled=el('apply').disabled=true;
 if(!client||session.loading||session.closed){el('status').textContent='Switch on to preview.';buttons();return;}
 reading=true;try{
  const source=await client.read(),targets=locals(),block=number('block')-1,field=Number(el('field').value==='duration');
  const state=await protection.read([[2,field,0,block,0,255]],targets);
  if(ticket!==view)return;
  if(source.context.some((v,i)=>v!==state.context[i]))throw Error('Arrangement changed. Read again.');
  snapshot=state;revision=source.context[1];length=source.blocks.length;el('length').textContent=length+' active arrangement blocks.';
  ['global','local','param'].forEach((id,i)=>{el(id).checked=!!state.locals[i];el(id).disabled=false;});
  el('lock-status').textContent=(state.values[0]?'Selected field is protected by a native lock. ':'Selected field is unprotected. ')+'Locks use native project history and Save.';
  const first=number('first'),last=number('last');el('preview').disabled=busy||!length||first>last||last>length;
  el('status').textContent=!length?'Create arrangement blocks in the Arrangement editor before previewing.':first>last||last>length?'Select a range within the active arrangement.':'Ready to preview.';buttons();
 }catch(error){if(ticket===view){el('status').textContent=error.message;['global','local','param'].forEach(id=>el(id).disabled=true);}}
 finally{if(ticket===view)reading=false;}
}
async function action(fn,keepReview=false){
 if(busy||!client)return;const owner=client,generation=session.generation;busy=true;++view;buttons();
 try{const text=await fn();if(owner===client&&session.generation===generation)el('status').textContent=text;}
 catch(error){if(owner===client&&session.generation===generation){client.invalidate();el('status').textContent=error.message;}}
 finally{if(owner===client&&session.generation===generation){busy=false;buttons();if(!keepReview)refresh();}}
}
form.addEventListener('input',event=>{
 const index=['global','local','param'].findIndex(id=>el(id)===event.target);
 if(index>=0){const state=snapshot,target=locals()[index],value=Number(event.target.checked);if(!state){refresh();return;}action(async()=>{await protection.set(state,target,value);return 'Native progression lock updated.';});}
 else refresh();
});
el('preview').onclick=()=>action(async()=>{
 const first=number('first')-1,last=number('last')-1;if(first>last||last>=length)throw Error('Select active arrangement blocks.');
 const result=await client.preview({field:el('field').value,selected:Array.from({length:last-first+1},(_,i)=>first+i),seed:number('seed'),amount:number('amount'),includeEmpty:el('empty').checked});
 return result.changes.length+' changes, '+result.protectedBlocks+' protected, '+result.skipped+' skipped. '+result.changes.slice(0,16).map(c=>'Block '+(c.block+1)+' '+c.field+': '+c.before+' → '+c.after).join(', ');
},true);
el('apply').onclick=()=>action(async()=>{const count=await client.apply();return count+' reviewed progression changes applied.';},true);
for(const [id,op] of [['undo',5],['redo',6]])el(id).onclick=()=>action(async()=>{client.invalidate();const reply=await session.request('synth-command',{abi:1,op,target:0,voice:0,index:0,value:0});if(reply.result!==0)throw Error('Native history refused ('+reply.result+').');return 'Native history accepted.';});
function setup(){++view;client?.invalidate();snapshot=null;revision=null;busy=reading=false;session=window.fm1Main?.session;client=session&&!session.loading&&!session.closed?new ProgressionClient(session):null;protection=client?new ManualProtectionClient(session):null;buttons();refresh();}
window.addEventListener('fm1-engine-session',setup);
window.addEventListener('fm1-edit-intent',()=>{if(client?.review){client.invalidate();el('apply').disabled=true;el('status').textContent='Project input changed. Preview progression again.';}});
window.addEventListener('fm1-marked',event=>{const m=event.detail;if(m.type==='frame'&&client&&!busy&&!reading&&(!snapshot||m.variant?.info?.revision!==undefined&&m.variant.info.revision!==revision))refresh();});
if(window.fm1Main)setup();else window.addEventListener('fm1-page-initialized',setup,{once:true});
