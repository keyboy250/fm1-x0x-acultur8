// SPDX-License-Identifier: GPL-3.0-only
import {uint,equal,bootWords,STATUS} from './euclidean-wire.mjs';
import {euclideanMask} from './euclidean-preview.mjs';
import {RhythmClient} from './rhythm-client.mjs';
export const NATIVE_GROUP_PENDING_KIND='ac8-euclidean-native-group-pending';
const need=(v,m)=>{if(!v)throw Error(m);};
const copy=v=>JSON.parse(JSON.stringify(v));
const bytes=(a,n)=>Array.isArray(a)&&a.length===n&&Array.from(a).every(v=>uint(v)&&v<256);
const words=a=>{const b=new Uint8Array(a.length*4),v=new DataView(b.buffer);a.forEach((x,i)=>v.setUint32(i*4,x,true));return Array.from(b);};
function validateRequest(q){
 need(bytes(q,104)&&q[0]===1&&q[1]<32&&(q[2]<192||q[2]===255)&&q[3]>=1&&q[3]<=25,'Invalid native group recipe');let last=-1;
 for(let i=0;i<25;i++){const [lane,n,k,r]=q.slice(4+i*4,8+i*4);if(i<q[3]){need(lane>last&&lane<25&&n>=1&&n<=64&&k<=n&&r<n,'Noncanonical native group lane');last=lane;}else need(!(lane||n||k||r),'Nonzero native group tail');}
 return q.slice();
}
function validateState(s,q){
 need(bytes(s,612),'Invalid native group state');const v=new DataView(Uint8Array.from(s).buffer);need(v.getUint32(0,true)===1&&v.getUint32(4,true)===q[3],'Native group state scope mismatch');let total=0;
 for(let i=0;i<25;i++){const b=12+24*i;if(i>=q[3]){need(s.slice(b,b+24).every(x=>x===0),'Nonzero native state tail');continue;}
  const n=q[5+4*i],mask=euclideanMask(n,q[6+4*i],q[7+4*i]);need(s[b]===1&&s[b+1]===n&&s[b+2]<=n&&s[b+3]<=n&&s[b+4]<=n&&s[b+5]<=n&&s[b+6]<=1&&s[b+7]===0,'Invalid native lane state');let hits=0;
  for(let j=0;j<64;j++){const req=(v.getUint32(b+8+(j>>5)*4,true)>>>(j&31))&1,eff=(v.getUint32(b+16+(j>>5)*4,true)>>>(j&31))&1;need(req===(j<n?mask[j]:0)&&(j<n||eff===0),'Native rhythm masks disagree');hits+=eff;}
  need(hits===s[b+2],'Native hit count mismatch');total+=s[b+3];
 }
 need(v.getUint32(8,true)===total,'Native changed count mismatch');return total;
}
export function canonicalNativeGroupPending(input){
 const d=typeof input==='string'?JSON.parse(input):input;need(d?.version===1&&d.kind===NATIVE_GROUP_PENDING_KIND&&uint(d.id)&&d.id>0,'Invalid native group recovery');const boot=bootWords(d.boot),q=validateRequest(d.recipe);
 need(bytes(d.witness,120)&&equal(d.witness.slice(16),q)&&bytes(d.request,224)&&equal(d.request,[...q,...d.witness]),'Recovery must retain the exact native request and witness');validateState(d.expectedState,q);
 return {version:1,kind:NATIVE_GROUP_PENDING_KIND,boot,id:d.id,request:d.request.slice(),recipe:q,witness:d.witness.slice(),expectedState:d.expectedState.slice(),status:'unknown'};
}
export class NativeEuclideanGroupClient{
 constructor(session,{beforeApply=async()=>{},timeoutMs=5000}={}){need(typeof beforeApply==='function'&&Number.isInteger(timeoutMs)&&timeoutMs>=1&&timeoutMs<=60000,'Invalid native exchange options');this.session=typeof session==='function'?session:()=>session;this.beforeApply=beforeApply;this.timeoutMs=timeoutMs;this.context=null;this.caps=null;this.review=null;this.record=null;this.last=null;this.issued=0;this.issuedBoot=null;this.serial=0;this.busy=false;}
 identity(){const s=this.session(),i=s?.euclideanIdentity;need(s&&!s.closed&&!s.loading&&!s.loadWait&&i?.validated===true&&uint(s.generation)&&(typeof i.route==='string'||uint(i.route))&&i.route!=='','Wait for the current verified engine session.');return {boot:bootWords(i.boot),generation:s.generation,route:i.route,verifiedFreshIdentity:true};}
 check(ctx){need(this.context===ctx&&equal(this.identity(),ctx),'Transport context retired');}
 ready(){need(this.caps&&this.context,'Connect a verified transport first');this.check(this.context);return this.context;}
 get pending(){return this.record?copy(this.record):null;}
 get lastResult(){return this.last?copy(this.last):null;}
 get connected(){return !!this.caps;}
 invalidateReview(){this.review=null;this.serial++;}
 disconnect(){this.context=null;this.caps=null;this.invalidateReview();if(this.record)this.record.status='unknown';}
 async rpc(ctx,op,payload=[],applyId=0){
  this.check(ctx);let timer,active=true;const work=Promise.resolve().then(async()=>{this.check(ctx);if(op===2)await this.beforeApply(payload.slice(),copy(ctx));this.check(ctx);need(active,'Native exchange retired before dispatch');const s=this.session();return s.request('euclidean-native-group-command',{abi:1,op,applyId,boot:ctx.boot.slice(),payload:payload.slice()});});
  let r;try{r=await Promise.race([work,new Promise((_,reject)=>{timer=setTimeout(()=>reject(Error('Exchange timeout')),this.timeoutMs);})]);}finally{active=false;clearTimeout(timer);}this.check(ctx);
  need(r&&uint(r.result)&&r.result<=11,'Invalid native group transport response');need(r.result===0,'Native group transport unavailable ('+r.result+').');need(Array.isArray(r.words)&&Array.from(r.words).every(uint),'Invalid native group words');return r.words;
 }
 async connect(){const ctx=this.identity();this.context=ctx;this.caps=null;this.invalidateReview();try{const w=await this.rpc(ctx,0);need(equal(w.slice(0,6),[1,8,104,120,612,16])&&w.length===7,'Unsupported native group session');const key=JSON.stringify(ctx.boot);if(key!==this.issuedBoot){this.issued=0;this.issuedBoot=key;}this.issued=Math.max(this.issued,w[6]);if(this.record){if(equal(this.record.boot,ctx.boot)){this.issued=Math.max(this.issued,this.record.id);this.record.status='unknown';}else this.record.status='retired-session';}this.caps={highwater:w[6],cacheEntries:8,atomicGroup:1,gateLanes:0x1ffffff};return copy(this.caps);}catch(e){if(this.context===ctx){this.context=null;this.caps=null;}throw e;}}
 async preview(input){
  const ctx=this.ready();need(!this.record,'Resolve pending Apply first');input=copy(input);this.invalidateReview();const serial=this.serial,s=this.session(),rhythm=new RhythmClient(s),result=await rhythm.previewEuclidean(input),review=rhythm.review;this.check(ctx);need(serial===this.serial&&this.session()===s&&review,'Group preview superseded');
  const summaries=result.summaries.slice().sort((a,b)=>a.lane-b.lane),q=Array(104).fill(0);q.splice(0,4,1,input.pattern,input.block??255,summaries.length);summaries.forEach((r,i)=>q.splice(4+4*i,4,r.lane,r.steps,r.requestedHits,r.rotation));validateRequest(q);
  const w=await this.rpc(ctx,1,q);need(serial===this.serial,'Group preview superseded');need(w.length===184&&w[0]===0,'Native group preview refused ('+(w[0]|0)+').');const state=words(w.slice(1,154)),witness=words(w.slice(154));
  // Native project/queue and browser composition/lock contexts are distinct.
  // Bracket native preview with the same browser context; retain the full
  // native witness unchanged for Apply rather than translating either one.
  const after=await s.request('rhythm-command',{abi:1,op:'snapshot',pattern:input.pattern,block:input.block??255});this.check(ctx);need(serial===this.serial&&after.result===0&&after.words?.length===2070&&equal(after.words.slice(3,7),review.witness)&&equal(witness.slice(16),q),'Project changed. Preview rhythm again.');const changed=validateState(state,q);need(changed===result.changes.length,'Native group preview differs from reviewed edits');summaries.forEach((r,i)=>{const b=12+24*i;need(state[b+2]===r.resultingHits&&state[b+4]===r.protectedChanges&&state[b+5]===r.tiesPreserved&&!!state[b+6]===r.exact,'Native lane preview differs from reviewed edits');});
  this.review={context:ctx,recipe:q,witness,expectedState:state};return copy(result);
 }
 async apply(){const ctx=this.ready();need(!this.record&&!this.busy,'Apply already pending');const r=this.review;need(r&&r.context===ctx,'Fresh preview required');need(this.issued<0xffffffff,'Mutation IDs exhausted');this.record=canonicalNativeGroupPending({version:1,kind:NATIVE_GROUP_PENDING_KIND,boot:ctx.boot,id:++this.issued,recipe:r.recipe,witness:r.witness,request:[...r.recipe,...r.witness],expectedState:r.expectedState});this.invalidateReview();return this.send(ctx);}
 finish(w){const p=this.record;need(p&&w.length===4&&w[0]===1&&w[1]<=11,'Invalid native group receipt');const code=w[1];if(code){need(w[2]===0&&w[3]===0,'Invalid refused native receipt');if(code===STATUS.MISSING){p.status='unknown';return {pending:true,status:'unknown',id:p.id};}if(code===STATUS.EXPIRED)p.status='expired';else if(code===STATUS.CONFLICT)p.status='conflict';else if(code===STATUS.SESSION||code===STATUS.NO_SESSION)p.status='retired-session';throw Error('Native group result unavailable: '+code);}
  const rc=w[2]|0,expected=validateState(p.expectedState,p.recipe);need(rc===0?w[3]===expected:rc>=-8&&rc<=-1&&w[3]===0,'Native group result differs from preview');this.last={id:p.id,boot:p.boot.slice(),recipe:p.recipe.slice(),state:{rc,changed:w[3]},acknowledged:true,persisted:false};this.record=null;return copy(this.last);
 }
 async send(ctx){need(!this.busy&&this.record&&equal(this.record.boot,ctx.boot),'Pending request belongs to a retired session');this.busy=true;try{return this.finish(await this.rpc(ctx,2,this.record.request,this.record.id));}finally{this.busy=false;}}
 retryPending(){const ctx=this.ready();need(this.record&&!['expired','conflict','retired-session'].includes(this.record.status),'Pending request cannot be retried');return this.send(ctx);}
 async recover(){const ctx=this.ready();need(!this.busy&&this.record&&equal(this.record.boot,ctx.boot),'No recoverable pending mutation');this.busy=true;try{return this.finish(await this.rpc(ctx,3,[],this.record.id));}finally{this.busy=false;}}
 exportRecovery(){need(this.record,'No pending mutation to export');return JSON.stringify(copy(this.record),null,2);}
 restoreRecovery(input){need(!this.record&&!this.busy,'Pending recovery already present');const p=canonicalNativeGroupPending(input);this.record=p;this.invalidateReview();if(this.context){if(equal(p.boot,this.context.boot))this.issued=Math.max(this.issued,p.id);else p.status='retired-session';}return this.pending;}
 retirePending({id,acknowledgeUnresolved}={}){need(!this.busy&&this.record&&id===this.record.id&&acknowledgeUnresolved===true&&['expired','conflict','retired-session'].includes(this.record.status),'Explicit reconciliation acknowledgement required');const p=this.pending;this.record=null;this.caps=null;this.invalidateReview();return p;}
}
