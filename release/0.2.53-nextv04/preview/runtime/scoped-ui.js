// SPDX-License-Identifier: GPL-3.0-only
import {decode,nodeIndex,effective} from './scoped-schema.mjs?v=standalone253-8619edea';
import {commandKeys} from './scoped-worklet.mjs?v=standalone253-8619edea';
const $=id=>document.getElementById(id),inputs={},checks={},pending=new Map();
let state=null,frame=null,serial=0,busy=false,uncertain=false,preview=null,ackRevision=0;
function field(key,label,min,max,value,choices,container){
 const wrap=document.createElement('label');wrap.textContent=label;
 const input=document.createElement(choices?'select':'input');input.id='scoped-'+key;
 if(choices)choices.forEach((text,i)=>{const opt=document.createElement('option');opt.value=i;opt.textContent=text;input.append(opt);});
 else{input.type='number';input.min=min;input.max=max;input.step=1;}
 input.value=value;inputs[key]=input;wrap.append(input);$(container).append(wrap);
 input.addEventListener('change',()=>{preview=null;$('scoped-notes').textContent='No preview yet.';if(['pattern','bass'].includes(key)&&state)window.fm1ControlSend({type:'scoped-view',generation:state.generation,pattern:Number(inputs.pattern.value)-1,bass:Number(inputs.bass.value)});render();});
}
for(const args of [['pattern','Pattern',1,32,1],['bass','Synth',0,1,0,['Synth 1','Synth 2']],['block','Explicit block',1,192,1],['scope','Scope',0,6,0,['Composition','Block','Pattern','Lane','Note generator','Note parameter','Seed parameter']],['step','Step',1,64,1]])field(...[...args.slice(0,5),args[5],'scoped-targets']);
for(const args of [['mode','Pitch domain',0,4,1,['Generator scale','Project key','Block chord','Scale and chord','Chromatic']],['amount','Maximum changed notes',0,64,8],['seed','Seed',0,0xffffffff,1]])field(...[...args.slice(0,5),args[5],'scoped-recipes']);
function selection(){
 const n=key=>Number(inputs[key].value),pattern=n('pattern')-1,bass=n('bass'),block=n('block')-1,scope=n('scope'),step=n('step')-1;
 if(Object.values(inputs).some(x=>x.value===''||!Number.isInteger(Number(x.value)))||nodeIndex(scope,pattern,bass,block)===null||step<0||step>63||n('mode')<0||n('mode')>4||n('amount')<0||n('amount')>64||n('seed')<0||n('seed')>0xffffffff)return null;
 return {pattern,bass,block,scope,step,node:nodeIndex(scope,pattern,bass,block),mode:n('mode'),amount:n('amount'),seed:n('seed')};
}
function say(text){$('scoped-status').textContent=text;}
function locked(){return busy||uncertain||!state||state.lockRevision<ackRevision||frame?.sync?.playing||!!frame?.synthContext||!!frame?.variant?.info?.values?.[2];}
function render(){
 const s=selection(),disabled=locked()||!s;
 $('scoped-selectors').disabled=busy||uncertain;$('scoped-locks').disabled=$('scoped-recipe').disabled=disabled;
 for(const key of ['preview','undo','redo','save'])$('scoped-'+key).disabled=disabled;
 for(const key of ['apply','discard'])$('scoped-'+key).disabled=disabled||!preview;
 if(!state||!s)return;
 const local=state.nodes[s.node],slot=s.pattern*2+s.bass,e=effective(state,s.pattern,s.bass,s.block);
 if(!busy&&state.lockRevision>=ackRevision){
  for(const [key,bit] of [['note',1],['seed',2],['whole',4]]){checks[key].checked=!!(local&bit);checks[key].disabled=(key==='note'&&s.scope===6)||(key==='seed'&&s.scope===5);}
  checks.key.checked=!!state.keyScale;checks.step.checked=state.steps[slot][s.step];
 }
 $('scoped-effective').textContent=`Effective: note ${e.notes[s.step]?'locked':'free'} at step ${s.step+1}; seed ${e.seed?'locked':'free'}; whole generator ${e.whole?'locked':'free'}. Readback revision ${state.lockRevision}.`;
 const r=state.status;
 $('scoped-runtime').textContent=`Runtime readback is for pattern ${Math.floor(r.slot/2)+1}, synth ${r.slot%2+1}. Configured seed ${r.seed}; ${r.rngMatches?'runtime RNG '+r.rng:'runtime RNG unavailable for this pattern'}. Last automatic result: ${r.origin===255?'none':['OK','invalid context','empty domain','locked-note conflict'][r.result]+' from pattern '+(r.origin+1)}. Active pattern ${r.activePattern+1}; ${r.activeBlock===255?'no active arrangement block':'active block '+(r.activeBlock+1)}.`;
}
async function request(op,values={}){
 if(!state)throw Error('Engine readback unavailable.');
 const generation=state.generation,request=++serial,m=Object.fromEntries(commandKeys.map(k=>[k,0]));Object.assign(m,{type:'scoped-command',abi:1,op,request,generation},values);
 return new Promise((resolve,reject)=>{const timer=setTimeout(()=>{if(pending.delete(request)){uncertain=true;preview=null;render();reject(Error('No acknowledgement. Reload before editing again.'));}},5000);pending.set(request,{resolve,reject,timer,generation});window.fm1ControlSend(m);});
}
async function action(op,values={}){
 if(locked())return;busy=true;render();
 try{
  const reply=await request(op,values);if(reply.result<0)throw Error(({'-1':'Invalid request.','-2':'This operation is unsupported or conflicts with a locked note.','-3':'Stop playback and release other editors.','-8':'Preview is stale. Preview again.'})[reply.result]||`Engine refused (${reply.result}).`);
  ackRevision=reply.lockRevision;
  if(op===2){preview={token:reply.token,revision:reply.revision,lockRevision:reply.lockRevision};$('scoped-notes').textContent=`Preview: ${reply.report.changed} notes change; ${reply.report.locked} locked; seed ${reply.report.seed}. Pitches: ${reply.notes.slice(0,reply.length).join(', ')}.`;say('Preview acknowledged. Review pitches, then Apply.');}
  else{preview=null;if(op===7)say(reply.result===2?'Review the native format warning. Press SEL to save or HOME to cancel.':'Save accepted by engine; browser storage acknowledgement is shown in project status.');else say(op===3?'Preview applied.':op===4?'Preview discarded.':'Change acknowledged by engine.');}
 }catch(error){preview=null;say(error.message);}finally{busy=false;render();}
}
for(const [key,label] of [['note','Local note lock'],['seed','Local seed lock'],['whole','Local whole-scope lock'],['key','Global key/scale lock'],['step','Selected step pitch lock']]){
 const wrap=document.createElement('label'),input=document.createElement('input');input.type='checkbox';input.id='scoped-lock-'+key;checks[key]=input;wrap.append(input,document.createTextNode(label));$('scoped-fields').append(wrap);
 input.addEventListener('change',()=>{const s=selection();if(!s||!state)return;const bit={note:1,seed:2,whole:4}[key];const v=input.checked?1:0;
  action(1,key==='key'?{kind:2,value:v}:key==='step'?{kind:1,index:s.pattern,a:s.bass,b:s.step,value:v}:{kind:0,index:s.node,value:(state.nodes[s.node]&~bit)|(v?bit:0)});
 });
}
$('scoped-preview').addEventListener('click',()=>{const s=selection();if(s)action(2,{pattern:s.pattern,bass:s.bass,block:s.block,mode:s.mode,amount:s.amount,seed:s.seed});});
for(const [name,op] of [['apply',3],['discard',4],['undo',5],['redo',6],['save',7]])$('scoped-'+name).addEventListener('click',()=>action(op,op<5?{token:preview?.token??0}:{}));
window.addEventListener('fm1-marked',event=>{
 const m=event.detail;if(m?.type==='scoped-reply'){
  const p=pending.get(m.request);if(!p||m.generation!==p.generation)return;clearTimeout(p.timer);pending.delete(m.request);p.resolve(m);
 }else if(m?.type==='frame'){
  const next=decode(m.scopedLocks);if(state&&next&&next.generation!==state.generation){
   for(const p of pending.values()){clearTimeout(p.timer);p.reject(Error('Engine restarted; operation was not replayed.'));}pending.clear();preview=null;uncertain=false;ackRevision=0;
  }
  if(!state&&next)say('Saved locks read from the shared engine.');
  state=next;frame=m;if(preview&&(!state||preview.revision!==state.revision||preview.lockRevision!==state.lockRevision))preview=null;render();
 }
});
render();
