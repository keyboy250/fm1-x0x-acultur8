// SPDX-License-Identifier: GPL-3.0-only
import {OP,STATUS,uint,equal,bootWords,recipeCopy,encodeRequest,decodeRequest,decodeReply,nativeState} from './euclidean-wire.mjs';
const copy=v=>JSON.parse(JSON.stringify(v));
const freeze=v=>{if(v&&typeof v==='object'){Object.values(v).forEach(freeze);Object.freeze(v);}return v;};
const need=(v,m)=>{if(!v)throw Error(m);};
function identityCopy(value){need(value&&value.verifiedFreshIdentity===true&&uint(value.generation)&&(typeof value.route==='string'||uint(value.route))&&value.route!=='','Verified transport identity required');return freeze({boot:bootWords(value.boot),generation:value.generation,route:value.route,verifiedFreshIdentity:true});}
export class EuclideanSessionClient{
 #exchange;#identity;#timeout;#context=null;#caps=null;#review=null;#pending=null;#last=null;#query=0;#serial=0;#issued=0;#issuedBoot=null;#busy=false;
 constructor({exchange,identity,timeoutMs=5000}){need(typeof exchange==='function'&&typeof identity==='function','Explicit transport and verified identity provider required');need(Number.isInteger(timeoutMs)&&timeoutMs>=1&&timeoutMs<=60000,'Invalid exchange timeout');this.#exchange=exchange;this.#identity=identity;this.#timeout=timeoutMs;}
 get pending(){return this.#pending?copy(this.#pending):null;}
 get lastResult(){return this.#last?copy(this.#last):null;}
 get connected(){return !!this.#caps;}
 #queryId(){need(this.#query<0xffffffff,'Query IDs exhausted');return ++this.#query;}
 #check(ctx){need(this.#context===ctx&&equal(identityCopy(this.#identity()),ctx),'Transport context retired');}
 async #rpc(ctx,op,id,payload){this.#check(ctx);let timer;const work=Promise.resolve().then(()=>{this.#check(ctx);return this.#exchange(Uint8Array.from(payload),copy(ctx));});let raw;try{raw=await Promise.race([work,new Promise((_,reject)=>{timer=setTimeout(()=>reject(Error('Exchange timeout')),this.#timeout);})]);}finally{clearTimeout(timer);}this.#check(ctx);const reply=decodeReply(raw);need(reply.op===op&&reply.id===id&&equal(reply.boot,ctx.boot),'Reply correlation or boot identity mismatch');return reply;}
 #ready(){need(this.#caps&&this.#context,'Connect a verified transport first');this.#check(this.#context);return this.#context;}
 disconnect(){this.#context=null;this.#caps=null;this.#review=null;this.#serial++;if(this.#pending)this.#pending.status='unknown';}
 async connect(){
  const ctx=identityCopy(this.#identity());this.#context=ctx;this.#caps=null;this.#review=null;this.#serial++;
  try{const id=this.#queryId(),reply=await this.#rpc(ctx,OP.CAPS,id,encodeRequest(OP.CAPS,{id}));need(reply.code===0,'Capabilities refused');const d=reply.data;need(d[0]===1&&d[1]===1&&d[2]===8&&d[3]===67&&d[4]===102&&d[6]===0x1ffffff&&d[7]===0xffffff,'Unsupported or unready session');
   const key=JSON.stringify(ctx.boot);if(this.#issuedBoot!==key){this.#issued=0;this.#issuedBoot=key;}this.#issued=Math.max(this.#issued,d[5]);
   if(this.#pending){if(equal(this.#pending.boot,ctx.boot)){this.#issued=Math.max(this.#issued,this.#pending.id);this.#pending.status='unknown';}else this.#pending.status='retired-session';}
   this.#caps=freeze({highwater:d[5],gateLanes:d[6],activeMainParts:d[7],cacheEntries:d[2]});return copy(this.#caps);
  }catch(error){if(this.#context===ctx){this.#context=null;this.#caps=null;}throw error;}
 }
 async preview(input){
  const ctx=this.#ready();need(!this.#pending,'Resolve pending Apply first');const serial=++this.#serial;this.#review=null;const recipe=recipeCopy(input),id=this.#queryId();
  const reply=await this.#rpc(ctx,OP.PREVIEW,id,encodeRequest(OP.PREVIEW,{id,boot:ctx.boot,recipe}));need(serial===this.#serial,'Preview superseded');need(reply.code===0,'Preview envelope refused');const state=nativeState(reply.data,recipe);need(state.rc===0,'Native preview refused: '+state.rc);
  this.#review=freeze({context:ctx,recipe,body:reply.data.slice(),state});return copy({recipe,state});
 }
 async apply(){
  const ctx=this.#ready();need(!this.#pending&&!this.#busy,'Apply already pending');const review=this.#review;need(review&&review.context===ctx,'Fresh preview required');need(this.#issued<0xffffffff,'Mutation IDs exhausted');
  const id=++this.#issued,payload=encodeRequest(OP.APPLY,{id,boot:ctx.boot,recipe:review.recipe,witness:review.state.witness});this.#review=null;this.#serial++;
  this.#pending={version:1,kind:'ac8-euclidean-pending',boot:ctx.boot.slice(),id,request:Array.from(payload),recipe:copy(review.recipe),expectedBody:review.body.slice(),status:'unknown'};
  return this.#sendPending(ctx);
 }
 #finish(reply,body){
  const p=this.#pending;need(p,'No pending mutation');need(reply.code===0,'Apply envelope refused: '+reply.code);const state=nativeState(body,p.recipe);
  if(state.rc===0)need(equal(body,p.expectedBody),'Applied state differs from preview');
  this.#last=freeze({id:p.id,boot:p.boot.slice(),recipe:copy(p.recipe),state,acknowledged:true,persisted:false});this.#pending=null;return copy(this.#last);
 }
 #failureStatus(reply){if(this.#pending&&reply){if(reply.code===STATUS.EXPIRED)this.#pending.status='expired';else if(reply.code===STATUS.CONFLICT)this.#pending.status='conflict';else if(reply.code===STATUS.SESSION||reply.code===STATUS.NO_SESSION)this.#pending.status='retired-session';}}
 async #sendPending(ctx){
  need(!this.#busy,'Pending exchange already active');const p=this.#pending;need(p&&equal(p.boot,ctx.boot),'Pending request belongs to a retired session');this.#busy=true;
  try{const reply=await this.#rpc(ctx,OP.APPLY,p.id,p.request);this.#failureStatus(reply);return this.#finish(reply,reply.data);}finally{this.#busy=false;}
 }
 async retryPending(){const ctx=this.#ready();need(this.#pending&&this.#pending.status!=='expired'&&this.#pending.status!=='conflict'&&this.#pending.status!=='retired-session','Pending request cannot be retried');return this.#sendPending(ctx);}
 async recover(){
  const ctx=this.#ready();need(!this.#busy&&this.#pending,'No recoverable pending mutation');const p=this.#pending;need(equal(p.boot,ctx.boot),'Pending request belongs to a retired session');this.#busy=true;
  try{const id=this.#queryId(),reply=await this.#rpc(ctx,OP.RESULT,id,encodeRequest(OP.RESULT,{id,boot:ctx.boot,target:p.id}));if(reply.code===0||reply.code===STATUS.MISSING||reply.code===STATUS.EXPIRED)need(reply.data[0]===p.id,'Wrong result target');this.#failureStatus(reply);
   if(reply.code===STATUS.MISSING){need(reply.data[0]===p.id,'Wrong result target');p.status='unknown';return {pending:true,status:'unknown',id:p.id};}
   if(reply.code===STATUS.EXPIRED)need(reply.data[0]===p.id,'Wrong result target');need(reply.code===0,'Result unavailable: '+reply.code);need(reply.data[0]===p.id,'Wrong result target');return this.#finish(reply,reply.data.slice(1));
  }finally{this.#busy=false;}
 }
 exportRecovery(){need(this.#pending,'No pending mutation to export');return JSON.stringify(copy(this.#pending),null,2);}
 restoreRecovery(input){
  need(!this.#pending&&!this.#busy,'Pending recovery already present');const data=typeof input==='string'?JSON.parse(input):input;need(data?.version===1&&data.kind==='ac8-euclidean-pending'&&Array.isArray(data.request)&&data.request.length===67&&Array.from(data.request).every(v=>Number.isInteger(v)&&v>=0&&v<128),'Invalid pending recovery');
  const request=decodeRequest(Uint8Array.from(data.request));need(request.op===OP.APPLY,'Recovery must contain original Apply');const w=request.words,boot=bootWords(w.slice(0,4));need(w[4]!==0&&data.id===w[4]&&equal(data.boot,boot),'Recovery identity mismatch');
  const recipe=recipeCopy(data.recipe);const rebuilt=encodeRequest(OP.APPLY,{id:w[4],boot,recipe,witness:w.slice(7)});need(equal(Array.from(rebuilt),data.request),'Recovery recipe mismatch');
  const state=nativeState(data.expectedBody,recipe);need(state.rc===0&&equal(state.witness,w.slice(7)),'Recovery preview witness mismatch');
  this.#pending={version:1,kind:'ac8-euclidean-pending',boot,id:w[4],request:data.request.slice(),recipe:copy(recipe),expectedBody:data.expectedBody.slice(),status:'unknown'};this.#review=null;this.#serial++;
  if(this.#context){if(equal(boot,this.#context.boot))this.#issued=Math.max(this.#issued,w[4]);else this.#pending.status='retired-session';}return this.pending;
 }
 retirePending({id,acknowledgeUnresolved}={}){need(!this.#busy&&this.#pending&&id===this.#pending.id&&acknowledgeUnresolved===true&&['expired','conflict','retired-session'].includes(this.#pending.status),'Explicit reconciliation acknowledgement required');const record=this.pending;this.#pending=null;this.#caps=null;this.#review=null;this.#serial++;return record;}
}
