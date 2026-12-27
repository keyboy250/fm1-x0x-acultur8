// SPDX-License-Identifier: GPL-3.0-only
import {ManualProtectionClient} from './manual-protection-client.mjs';
import {previewRhythm} from './rhythm-preview.mjs';
import {previewEuclidean} from './euclidean-preview.mjs';
const fields=['gate','accent','slide','length','rate'];
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
export class RhythmClient{
 constructor(session){this.session=session;this.protections=new ManualProtectionClient(session);this.epoch=0;this.review=null;}
 invalidate(){this.epoch++;this.review=null;}
 async previewEuclidean({pattern,block=255,recipes}){
  if(!Array.isArray(recipes)||!recipes.length)throw Error('Choose Euclidean sound lanes.');
  return this.preview({pattern,block,field:'gate',lanes:recipes.map(r=>r?.lane),seed:1,amount:0,euclidean:recipes});
 }
 async preview({pattern,block=255,field,lanes,seed,amount,euclidean}){
  this.invalidate();const epoch=this.epoch,identity=this.protections.identity(),index=fields.indexOf(field);
  if(!uint(pattern)||pattern>=32||!uint(block)||(block!==255&&block>=192)||index<0||!Array.isArray(lanes)||!lanes.length||!lanes.every(n=>uint(n)&&n<(euclidean!==undefined&&index===0?25:24))||new Set(lanes).size!==lanes.length||!uint(seed)||!uint(amount)||amount>1600)throw Error('Invalid rhythm preview recipe.');
  if(euclidean!==undefined&&(!Array.isArray(euclidean)||index!==0))throw Error('Invalid Euclidean gate recipe.');
  const recipes=euclidean?.map(r=>({...r}));
  lanes=lanes.slice();
  const response=await this.session.request('rhythm-command',{abi:1,op:'snapshot',pattern,block});this.protections.current(identity);
  const w=response.words;if(response.result!==0||!Array.isArray(w)||w.length!==2070||w[0]!==1||w[7]!==25||!w.every(uint))throw Error('Rhythm snapshot unavailable. Stop playback and try again.');
  const witness=w.slice(3,7),queries=[],keys=[];
  for(const lane of lanes){
   if(field==='slide'&&lane<22)continue;
   for(let step=0;step<(index>=3?1:64);step++){queries.push([0,index,pattern,block,lane,index>=3?255:step]);keys.push(lane*64+step);}
  }
  const protection=await this.protections.read(queries);
  if(this.epoch!==epoch||protection.generation!==identity.generation||witness.some((v,i)=>v!==protection.context[i]))throw Error('Project changed. Preview rhythm again.');
  const locked=new Map(keys.map((k,i)=>[k,protection.values[i]===1]));
  const source={independentLanes:!!w[2],laneTimingActive:!!w[2019],nativeWhole:w.slice(1889,1891).map(Boolean),
   rows:Array.from({length:25},(_,lane)=>({length:w[8+lane*65],gates:w.slice(9+lane*65,9+lane*65+(lane===24&&!w[2]?32:64)),rate:w[2020+lane*2],allowedRates:w[2021+lane*2]})),
   accents:Array.from({length:4},(_,i)=>w.slice(1633+i*64,1633+(i+1)*64)),slides:[w.slice(1891,1955),w.slice(1955,2019)]};
  const lockedCell=(_,lane,step)=>locked.get(lane*64+step);
  const result=recipes?previewEuclidean(source,{recipes:recipes.map(r=>({...r,steps:r.steps??source.rows[r.lane]?.length})),locked:lockedCell}):previewRhythm(source,{seed,amount,lanes,field,locked:lockedCell});
  const edits=result.changes.map(c=>(c.owner<<7)|(index>=3?c.after:(c.step<<1)|c.after));
  this.review={identity,epoch,witness,pattern,block,index,mask:lanes.reduce((n,l)=>n|(1<<l),0),edits};
  // The caller receives display data, never the private native Apply recipe.
  return {changes:result.changes.map(c=>({...c})),protectedCells:recipes?result.summaries.reduce((n,r)=>n+r.protectedChanges,0):result.protectedCells,tiesPreserved:recipes?result.summaries.reduce((n,r)=>n+r.tiesPreserved,0):result.tiesPreserved,outsideScope:recipes?0:result.outsideScope,...(recipes?{summaries:result.summaries.map(r=>({...r}))}:{}),context:witness.slice(),generation:identity.generation};
 }
 async apply(){
  const review=this.review;this.invalidate();if(!review)throw Error('Preview rhythm before applying.');
  this.protections.current(review.identity);
  const [fingerprint,revision,epoch,lockrev]=review.witness;
  const reply=await this.session.request('rhythm-command',{abi:1,op:'apply',pattern:review.pattern,block:review.block,fingerprint,revision,epoch,lockrev,field:review.index,lanes:review.mask,edits:review.edits.slice()});
  this.protections.current(review.identity);if(reply.result!==0)throw Error('Rhythm Apply refused ('+reply.result+'). Preview again.');
  return review.edits.length;
 }
}
