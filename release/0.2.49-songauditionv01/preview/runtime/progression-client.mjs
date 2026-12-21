// SPDX-License-Identifier: GPL-3.0-only
import {ManualProtectionClient} from './manual-protection-client.mjs';
import {progressionPreview} from './progression-preview.mjs';
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
export class ProgressionClient{
 constructor(session){this.session=session;this.protections=new ManualProtectionClient(session);this.epoch=0;this.review=null;}
 invalidate(){this.epoch++;this.review=null;}
 async read(){
  const identity=this.protections.identity();
  const response=await this.session.request('progression-command',{abi:1,op:'snapshot'});this.protections.current(identity);
  const w=response.words;if(response.result!==0||!Array.isArray(w)||w.length<10||w[0]!==1||w[5]>192||w.length!==10+2*w[5]||!w.every(uint))throw Error('Progression snapshot unavailable. Stop playback and try again.');
  return {generation:identity.generation,context:w.slice(1,5),blocks:Array.from({length:w[5]},(_,i)=>({degree:w[10+i*2],duration:w[11+i*2]})),degreeMask:w[9],key:w[6],mode:w[7],parent:w[8]};
 }
 async preview({field,selected,seed,amount,includeEmpty=false}){
  this.invalidate();const epoch=this.epoch,identity=this.protections.identity();
  if(!['degree','duration'].includes(field)||!Array.isArray(selected)||!selected.length||selected.length>192||!selected.every(n=>uint(n)&&n<192)||new Set(selected).size!==selected.length||!uint(seed)||!uint(amount)||amount>192||typeof includeEmpty!=='boolean')throw Error('Invalid progression preview recipe.');
  selected=selected.slice();const source=await this.read();
  if(selected.some(n=>n>=source.blocks.length))throw Error('Select active arrangement blocks.');
  const protection=await this.protections.read(selected.map(block=>[2,Number(field==='duration'),0,block,0,255]));
  this.protections.current(identity);
  if(this.epoch!==epoch||source.generation!==identity.generation||source.context.some((v,i)=>v!==protection.context[i]))throw Error('Project changed. Preview progression again.');
  const locks=new Map(selected.map((block,i)=>[block,protection.values[i]===1]));
  const result=progressionPreview(source,{field,selected,seed,amount,includeEmpty,locked:(_,block)=>locks.get(block)});
  const edits=result.changes.map(c=>(c.block<<12)|(c.before<<6)|c.after);
  this.review={identity,witness:source.context.slice(),duration:Number(field==='duration'),edits};
  return {generation:identity.generation,context:source.context.slice(),changes:result.changes.map(c=>({...c})),protectedBlocks:result.protectedBlocks,skipped:result.skipped};
 }
 async apply(){
  const review=this.review;this.invalidate();if(!review)throw Error('Preview progression before applying.');this.protections.current(review.identity);
  const [fingerprint,revision,epoch,lockrev]=review.witness;
  const reply=await this.session.request('progression-command',{abi:1,op:'apply',fingerprint,revision,epoch,lockrev,duration:review.duration,edits:review.edits.slice()});
  this.protections.current(review.identity);if(reply.result!==0)throw Error('Progression Apply refused ('+reply.result+'). Preview again.');return review.edits.length;
 }
}
