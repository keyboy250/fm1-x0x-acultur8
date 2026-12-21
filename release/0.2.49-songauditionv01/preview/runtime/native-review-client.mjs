// SPDX-License-Identifier: GPL-3.0-only
// Presentation-side staging only. Capture witnesses and project ownership stay C-private.
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
export class NativeReviewClient {
 constructor(session){this.session=session;this.fields=null;this.staged=null;this.review=null;this.busy=false;this.revision=0;this.beginSerial=0;}
 invalidate(){this.review=null;this.revision++;}
 reset(){this.invalidate();this.staged=null;this.fields=null;}
 async schema(){const r=await this.session.request('native-review-schema',{abi:1},'native-review-schema-reply','id');this.check(r,'schema');if(!Array.isArray(r.fields)||r.fields.length!==28||r.fields.some(f=>typeof f.name!=='string'||!uint(f.max)||f.max>255||!uint(f.value)||f.value>f.max))throw Error('Invalid native control schema.');this.fields=r.fields;return r.fields;}
 check(reply,action){if(reply.result!==0){const error=Error('Engine refused '+action+' ('+reply.result+').'+(reply.error?' Native stage '+reply.error.stage+', detail '+reply.error.detail+'.':''));error.reply=reply;throw error;}return reply;}
 command(kind,op,fields={}){return this.session.request('native-review-command',{abi:1,kind,op,request:0,token:0,sequence:0,slot:0,word:0,offset:0,...fields},'native-review-reply','id');}
 async discard(){this.invalidate();const staged=this.staged;this.staged=null;if(staged)await this.command(1,2,{token:staged.token});}
 async preview(origin,config){
  if(this.busy)throw Error('Wait for the current review request.');
  if(!this.fields||!Array.isArray(config)||config.length!==28||config.some((v,i)=>!uint(v)||v>this.fields[i].max))throw Error('Check the composition settings.');
  if(!origin||!['part','pattern','voice','block'].every(k=>uint(origin[k]))||origin.part>=4||origin.pattern>=32||(origin.part<2?origin.voice>=11:origin.voice!==0)||(origin.block!==255&&origin.block>=192))throw Error('Check the composition origin.');
  this.busy=true;this.invalidate();const revision=this.revision,generation=this.session.generation;
  const values=config.slice(),context={...origin};
  try{
   const current=()=>{if(revision!==this.revision||generation!==this.session.generation)throw Error('Review settings or engine changed. Preview again.');};
   const previous=this.staged;this.staged=null;if(previous)await this.command(1,2,{token:previous.token});current();
   if(this.beginSerial===0xffffffff)throw Error('Reload before creating another review.');
   let r=this.check(await this.command(1,0,{request:++this.beginSerial}),'BEGIN');this.staged={token:r.token,sequence:r.sequence,generation};current();
   const bytes=[context.part,context.pattern,context.voice,context.block,...values];
   for(let slot=0;slot<8;slot++){
    const at=slot*4,word=(bytes[at]|bytes[at+1]<<8|bytes[at+2]<<16|bytes[at+3]<<24)>>>0;
    r=this.check(await this.command(1,1,{token:this.staged.token,sequence:this.staged.sequence,slot,word}),'draft WRITE');current();
    if(r.token!==this.staged.token||r.sequence!==this.staged.sequence+1)throw Error('Native draft sequence changed.');this.staged.sequence=r.sequence;
   }
   r=this.check(await this.command(2,0,this.staged),'Preview');current();
   if(r.token!==this.staged.token||r.sequence!==this.staged.sequence||r.state!==1)throw Error('Native Preview is not ready.');
   this.review={...this.staged,revision,total:r.total,diagnostics:r.diagnostics,summary:r.summary};return r;
  }finally{this.busy=false;}
 }
 reviewed(){const r=this.review;if(!r||r.revision!==this.revision||r.generation!==this.session.generation)throw Error('Preview again before continuing.');return r;}
 async page(kind,offset=0){
  if(![3,4].includes(kind)||!uint(offset))throw Error('Invalid review page.');
  const review=this.reviewed(),r=this.check(await this.command(kind,2,{...review,offset}),'readback');
  if(this.review!==review||r.token!==review.token||r.sequence!==review.sequence||r.returned!==r.rows?.length||r.returned>6||r.next!==offset+r.returned||r.next>r.total||(r.next<r.total&&!r.returned))throw Error('Native review page changed. Preview again.');return r;
 }
 async apply(){if(this.busy)throw Error('Wait for the current review request.');const review=this.reviewed();this.busy=true;this.review=null;try{return this.check(await this.command(2,1,review),'Apply');}finally{this.busy=false;}}
}
