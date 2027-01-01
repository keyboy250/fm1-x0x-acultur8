// SPDX-License-Identifier: GPL-3.0-only
import {ManualProtectionClient} from './manual-protection-client.mjs';
import {compositionDomains,noteModes,protectionQueries,planComposition} from './composition-plan.mjs';
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
export class CompositionClient{
 constructor(session){this.session=session;this.protections=new ManualProtectionClient(session);this.epoch=0;this.review=null;this.armed=null;}
 invalidate(){this.epoch++;this.review=null;}
 reset(){this.invalidate();this.armed=null;}
 async preview(q){
  this.invalidate();const epoch=this.epoch,identity=this.protections.identity();
  if(!q||!uint(q.pattern)||q.pattern>=32||!uint(q.block)||(q.block!==255&&q.block>=192)||!uint(q.seed)||!uint(q.amount)||q.amount>16||typeof q.includeInactive!=='boolean'||!q.fields||!Object.keys(q.fields).length||!Object.entries(q.fields).every(([d,f])=>d==='notes'?noteModes.includes(f)&&uint(q.noteParts)&&q.noteParts>=1&&q.noteParts<=3:compositionDomains[d]?.includes(f)))throw Error('Invalid composition recipe.');
  q={...q,fields:{...q.fields}};
  const view=await this.session.request('composition-view-command',{abi:1,mask:31,audio:1,pattern:q.pattern,block:q.block});this.protections.current(identity);
  if(view.result!==0||!Array.isArray(view.context)||view.context.length!==4||!view.context.every(uint)||!Array.isArray(view.rows)||view.rows.length!==5||view.rows[4]?.[5]>192||view.rows.some((w,i)=>!Array.isArray(w)||w.length!==[2070,181,155,155,10+2*(view.rows[4]?.[5]??193)][i]||w[0]!==1||!w.every(uint))||!Array.isArray(view.drumAudio)||view.drumAudio.length!==44||!view.drumAudio.every(v=>uint(v)&&(v<=127||v===255))||!Array.isArray(view.stripAudio)||view.stripAudio.length!==150||!view.stripAudio.every(v=>uint(v)&&v<=20000))throw Error('Coherent composition snapshot unavailable.');
  const queries=protectionQueries(view,q),protection=await this.protections.read(queries);this.protections.current(identity);
  if(this.epoch!==epoch||view.context.some((v,i)=>v!==protection.context[i]))throw Error('Project changed. Preview composition again.');
  const plan=planComposition(view,q,queries,protection.values);
  const recipe={context:view.context.slice(),pattern:q.pattern,block:q.block,includeInactive:Number(q.includeInactive),parts:q.fields.notes?q.noteParts:0,protectedParts:0,seed:q.seed,amount:q.amount,mode:q.fields.notes?noteModes.indexOf(q.fields.notes):0,groups:plan.groups};
  this.protections.current(identity);const reply=await this.session.request('composition-transaction-command',{abi:1,op:'preview',recipe});this.protections.current(identity);
  if(reply.result!==0||!uint(reply.token)||!reply.token||!Array.isArray(reply.notes)||reply.notes.length!==140||!reply.notes.every(uint))throw Error('Native composition Preview refused ('+reply.result+').');
  if(this.epoch!==epoch){await this.session.request('composition-transaction-command',{abi:1,op:'cancel',token:reply.token});throw Error('Composition settings changed. Preview again.');}
  let count=plan.sections.reduce((n,s)=>n+s.changes.length,0);
  if(q.fields.notes){
   const changes=[],seeds=[];let protectedNotes=0,skipped=0;
   for(let bass=0;bass<2;bass++)if(q.noteParts&(1<<bass)){
    const row=reply.notes.slice(bass*70,(bass+1)*70);protectedNotes+=row[2];skipped+=row[3];if(row[0]!==row[1])seeds.push({bass,before:row[0],after:row[1]});
    for(let step=0;step<64;step++){const before=row[6+step]&255,after=row[6+step]>>>8;if(before!==after)changes.push({bass,step,before,after});}
   }
   plan.sections.push({domain:'notes',field:q.fields.notes,changes,seeds,protected:protectedNotes,skipped});count+=changes.length+seeds.length;
  }
  this.review={identity,token:reply.token,count};this.armed=null;
  return {generation:identity.generation,sections:plan.sections,count,context:view.context.slice()};
 }
 async apply(spacing=0){
  if(![0,24,96].includes(spacing))throw Error('Choose an immediate, beat or bar boundary.');
  const review=this.review;this.invalidate();if(!review||!review.count)throw Error('Preview a nonempty composition before applying.');this.protections.current(review.identity);
  const reply=await this.session.request('composition-transaction-command',{abi:1,op:spacing?'schedule':'apply',token:review.token,...(spacing?{spacing}: {})});this.protections.current(review.identity);
  if(reply.result!==0)throw Error('Native composition '+(spacing?'schedule':'Apply')+' refused ('+reply.result+'). Preview again.');
  if(spacing){if(!reply.status||!uint(reply.status.ticket)||!reply.status.ticket)throw Error('Boundary acknowledgement unavailable. Read status before proceeding.');this.armed={identity:review.identity,ticket:reply.status.ticket};}
  return {count:review.count,status:reply.status??null};
 }
 boundary(message){const a=this.armed;if(!a||message.generation!==a.identity.generation||message.ticket!==a.ticket||!['ticket','state','due','applied'].every(k=>uint(message[k]))||message.state>11)return null;try{this.protections.current(a.identity);}catch{return null;}if(![1,11].includes(message.state))this.armed=null;return message;}
 async status(){const identity=this.protections.identity(),reply=await this.session.request('composition-transaction-command',{abi:1,op:'status'});this.protections.current(identity);if(reply.result!==0||!reply.status||!['ticket','state','due','applied'].every(k=>uint(reply.status[k]))||reply.status.state>11)throw Error('Native boundary status unavailable.');return reply.status;}
}
