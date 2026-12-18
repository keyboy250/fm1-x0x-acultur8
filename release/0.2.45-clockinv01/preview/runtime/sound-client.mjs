// SPDX-License-Identifier: GPL-3.0-only
import {ManualProtectionClient} from './manual-protection-client.mjs';
import {previewStrips} from './sound-strip-preview.mjs';
import {previewSends} from './sound-send-preview.mjs';
import {previewDrums} from './sound-drum-preview.mjs';
export const soundFields=['highpass','lowpass','reverb','delay','tune','decay'];
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
const words=(w,n)=>Array.isArray(w)&&w.length===n&&w[0]===1&&w.every(uint);
export class SoundClient{
 constructor(session){this.session=session;this.protections=new ManualProtectionClient(session);this.epoch=0;this.review=null;}
 invalidate(){this.epoch++;this.review=null;}
 async read(field){
  const index=soundFields.indexOf(field);if(index<0)throw Error('Unknown sound field.');
  const identity=this.protections.identity(),response=await this.session.request(index<2?'strip-review-command':'drum-send-command',{abi:1,op:'snapshot'});this.protections.current(identity);
  const w=index<2?response.words:index<4?response.sends:response.drums,n=index>=4?181:155,stride=index>=4?8:6,count=index>=4?22:25;
  if(response.result!==0||!words(w,n))throw Error('Sound snapshot unavailable. Stop playback and try again.');
  const audio=index<2?response.audio:response.drumAudio;
  if(!Array.isArray(audio)||audio.length!==(index<2?150:44)||!audio.every(v=>Number.isInteger(v)&&v>=-1&&v<=20000))throw Error('Audio-owner readback unavailable.');
  return {generation:identity.generation,context:w.slice(1,5),rows:Array.from({length:count},(_,lane)=>w.slice(5+lane*stride,5+(lane+1)*stride)),audio:audio.slice()};
 }
 async preview({field,selected,seed,amount,includeInactive=false}){
  this.invalidate();const epoch=this.epoch,index=soundFields.indexOf(field),identity=this.protections.identity();
  if(index<0||!Array.isArray(selected)||!selected.length||!selected.every(n=>uint(n)&&n<(index>=4?22:24))||new Set(selected).size!==selected.length||!uint(seed)||!uint(amount)||amount>24||typeof includeInactive!=='boolean')throw Error('Invalid sound preview recipe.');
  selected=selected.slice();const source=await this.read(field),available=selected.filter(l=>index!==5||source.rows[l][3]!==255);
  const protection=await this.protections.read(available.map(lane=>[1,index,0,255,lane,255]));this.protections.current(identity);
  if(this.epoch!==epoch||source.generation!==identity.generation||source.context.some((v,i)=>v!==protection.context[i]))throw Error('Project changed. Preview sound settings again.');
  const locks=new Uint8Array(25);available.forEach((lane,i)=>locks[lane]=protection.values[i]);
  let result;
  if(index<2){
   const liveMismatch=selected.filter(lane=>source.rows[lane].some((v,i)=>v!==source.audio[lane*6+i]));
   result=previewStrips(source.rows,{selected,field,seed,amount,locks,includeBypassed:includeInactive});
   if(liveMismatch.length)throw Error('Saved and active filter settings differ. Read the sound again.');
  }else if(index<4)result=previewSends(source.rows,{selected,field,seed,amount,locks,includeDry:includeInactive});
  else result=previewDrums(source.rows,source.audio,{selected,field,seed,amount,locks});
  const edits=result.changes.map(c=>index<2?(c.lane<<16)|c.after:(c.lane<<14)|(c.before<<7)|c.after);
  this.review={identity,witness:source.context.slice(),field,index,includeInactive,edits};
  return {generation:identity.generation,context:source.context.slice(),changes:result.changes.map(c=>({...c})),protectedSounds:result.protectedSounds??result.protectedStrips,skipped:result.dry??result.bypassed??0,unavailable:result.unavailable??0,liveMismatch:result.liveMismatch??[],rows:source.rows.map(r=>r.slice())};
 }
 async apply(){
  const review=this.review;this.invalidate();if(!review)throw Error('Preview sound settings before applying.');this.protections.current(review.identity);
  // Recheck current audio-owner agreement before publishing a full strip config.
  if(review.index<2){const now=await this.read(review.field);if(now.context.some((v,i)=>v!==review.witness[i])||review.edits.some(e=>{const lane=e>>>16;return now.rows[lane].some((v,i)=>v!==now.audio[lane*6+i]);}))throw Error('Sound settings changed. Preview again.');}
  this.protections.current(review.identity);
  const [fingerprint,revision,epoch,lockrev]=review.witness;
  const reply=await this.session.request(review.index<2?'strip-review-command':'drum-send-command',{abi:1,op:'apply',fingerprint,revision,epoch,lockrev,...(review.index<2?{index:review.index,includeBypassed:Number(review.includeInactive)}:{field:review.index-2,includeDry:review.index>=4?1:Number(review.includeInactive)}),edits:review.edits.slice()});
  this.protections.current(review.identity);if(reply.result!==0)throw Error('Sound Apply refused ('+reply.result+'). Preview again.');return review.edits.length;
 }
}
