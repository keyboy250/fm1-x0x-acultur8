// SPDX-License-Identifier: GPL-3.0-only
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
function validRecipe(r){
 if(!r||!['pattern','block','includeInactive','parts','protectedParts','seed','amount','mode'].every(k=>uint(r[k]))||r.pattern>=32||(r.block!==255&&r.block>=192)||r.includeInactive>1||r.parts>3||(r.protectedParts&~r.parts)||r.amount>16||r.mode>255||!Array.isArray(r.context)||r.context.length!==4||!r.context.every(uint)||!Array.isArray(r.groups)||r.groups.length!==5)return false;
 return r.groups.every((g,domain)=>g&&uint(g.field)&&g.field<=[4,1,1,1,1][domain]&&Array.isArray(g.edits)&&g.edits.length<=16&&g.edits.every(word=>{
  if(!uint(word))return false;
  if(domain===0)return g.field===1?(word>>>7)<4:(word>>>7)<24;
  if(domain===1)return (word>>>14)<22;
  if(domain===2)return (word>>>16)<24;
  if(domain===3)return (word>>>14)<24;
  return (word>>>12)<192;
 }));
}
function install(ex,r,expected){
 const words=new Uint32Array(ex.memory.buffer,ex.web_composition_input(),90);words.fill(0);
 r.groups.forEach((g,i)=>{words[i*18]=g.field;words[i*18+1]=g.edits.length;words.set(g.edits,i*18+2);});
 if(expected)new Uint32Array(ex.memory.buffer,ex.web_composition_note_expected(),140).set(expected);
}
function run(ex,r,preview){return ex.web_composition_run(...r.context,r.pattern,r.block,r.includeInactive,r.parts,r.protectedParts,r.seed,r.amount,r.mode,preview);}
function clockIdentity(ex){
 const ptr=ex.web_clock_snapshot?.(0x10001);if(!ptr)return null;
 const w=new Uint32Array(ex.memory.buffer,ptr,10);return w[0]===0x10001&&!w[9]&&!(w[8]&1)?[w[1],w[2],w[3]]:null;
}
function status(ex){const w=Array.from(new Uint32Array(ex.memory.buffer,ex.web_composition_status(),4));return {ticket:w[0],state:w[1],due:w[2],applied:w[3]};}
export function compositionReset(p){
 if(p.compositionFollow)p.port.postMessage({type:'composition-boundary',generation:p.loadGeneration-1,ticket:p.compositionFollow,state:6,due:0,applied:0xffffffff});
 p.compositionManualReview=null;p.compositionFollow=0;p.compositionLastBoundary='';
}
export function compositionBoundary(p){
 if(!p.compositionFollow||!p.ex?.web_composition_status)return;
 const value=status(p.ex);if(value.ticket!==p.compositionFollow)return;
 const key=JSON.stringify(value);if(key===p.compositionLastBoundary)return;p.compositionLastBoundary=key;
 p.port.postMessage({type:'composition-boundary',generation:p.loadGeneration,...value});
 if(value.state!==1&&value.state!==11)p.compositionFollow=0;
}
export function compositionTransactionMessage(p,m){
 if(m.type!=='composition-transaction-command')return false;
 const reply={type:'composition-transaction-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 if(m.abi!==1||!uint(m.request)||!m.request||!['preview','apply','schedule','cancel','lock-cancel','status'].includes(m.op)){p.port.postMessage(reply);return true;}
 if(m.generation!==p.loadGeneration||p.loading||p.editOwner!==null)reply.result=-3;
 else if(!p.ex?.web_composition_run)reply.result=-2;
 else if(m.op==='status'){reply.result=0;reply.status=status(p.ex);}
 else if(m.op==='cancel'||m.op==='lock-cancel'){
  if(uint(m.token)&&(!m.token||m.token===p.compositionManualReview?.token)){p.compositionManualReview=null;if(m.op==='lock-cancel')p.ex.web_composition_lock_cancel();else p.ex.web_composition_session_retire();reply.result=0;reply.status=status(p.ex);}
 }else if(m.op==='preview'){
  p.compositionManualReview=null;
  if(validRecipe(m.recipe)&&((p.compositionManualSerial??0)<0xffffffff)){
   const identity=clockIdentity(p.ex);if(!identity){reply.result=-3;p.port.postMessage(reply);return true;}
   const recipe=JSON.parse(JSON.stringify(m.recipe));install(p.ex,recipe);
   reply.result=run(p.ex,recipe,1);
   if(reply.result===0){
    p.ex.web_composition_session_retire();
    const expected=Array.from(new Uint32Array(p.ex.memory.buffer,p.ex.web_composition_note_review(),140));
    const token=p.compositionManualSerial=(p.compositionManualSerial??0)+1;
    p.compositionManualReview={token,generation:p.loadGeneration,recipe,expected,clock:identity};reply.token=token;reply.notes=expected;
   }
  }
 }else{
  const review=p.compositionManualReview;
  if(uint(m.token)&&m.token&&review?.token===m.token&&review.generation===p.loadGeneration&&(m.op!=='schedule'||m.spacing===24||m.spacing===96)){
   p.compositionManualReview=null;
   const identity=clockIdentity(p.ex);
   if(!identity||identity.some((v,i)=>v!==review.clock[i])){reply.result=-8;p.port.postMessage(reply);return true;}
   install(p.ex,review.recipe,review.expected);
   reply.result=run(p.ex,review.recipe,m.op==='schedule'?m.spacing:0);
   if(m.op==='schedule'&&reply.result===0){reply.status=status(p.ex);p.compositionFollow=reply.status.ticket;p.compositionLastBoundary='';}
  }
 }
 p.port.postMessage(reply);return true;
}
