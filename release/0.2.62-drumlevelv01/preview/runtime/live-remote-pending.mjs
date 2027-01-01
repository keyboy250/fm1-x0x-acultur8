// SPDX-License-Identifier: GPL-3.0-only
import {ProjectJournal} from './project-journal.mjs';
import {IMAGE_KEY} from './project-image.mjs';
import {OP,request,bootCopy} from './live-remote-wire.mjs';
import {createLiveRemoteTransport} from './live-remote-main.mjs';
export const LIVE_PENDING_NAMESPACE=IMAGE_KEY+':euclidean-live-control-v1';
const same=(a,b)=>JSON.stringify(a)===JSON.stringify(b);
const need=(v,s)=>{if(!v)throw Error(s);};
const uint=n=>Number.isInteger(n)&&n>0&&n<=0xffffffff;
export function canonicalLivePending(input){
 need(typeof input==='string'&&input.length<=16384,'Invalid live recovery text');const v=JSON.parse(input);
 need(v&&v.version===1&&v.kind==='ac8-live-control-intent'&&[1,2,3].includes(v.op)&&v.context&&uint(v.context.route)&&v.context.route===v.context.generation&&v.args,'Invalid live recovery record');
 const context={boot:bootCopy(v.context.boot),route:v.context.route,generation:v.context.generation};
 const args={id:v.args.id};
 if(v.op===OP.PREVIEW)args.recipe=JSON.parse(JSON.stringify(v.args.recipe));
 else {args.ticket=v.args.ticket;if(v.op===OP.ARM)args.unit=v.args.unit;}
 request(v.op,{...args,boot:context.boot});
 return JSON.stringify({version:1,kind:'ac8-live-control-intent',context,op:v.op,args});
}
export class LivePendingJournal{
 constructor(journal=new ProjectJournal({namespace:LIVE_PENDING_NAMESPACE})){this.journal=journal;}
 async load(){const s=await this.journal.snapshot();return s.current===null?null:canonicalLivePending(s.current);}
 async prepare(text,allowed){text=canonicalLivePending(text);need(allowed(),'Live writer retired');const s=await this.journal.snapshot();need(s.current===null||canonicalLivePending(s.current)===text,'Another live operation is unresolved');if(s.current===null)await this.journal.write({expectedRevision:s.revision,expectedCurrent:s.current,current:text,allowed});need(allowed(),'Live writer retired after storage; recovery kept');need(await this.load()===text,'Live intent readback mismatch');return text;}
 async replace(oldText,newText,allowed){oldText=canonicalLivePending(oldText);newText=canonicalLivePending(newText);need(allowed(),'Live writer retired');const s=await this.journal.snapshot();need(s.current!==null&&canonicalLivePending(s.current)===oldText,'Live recovery changed');await this.journal.write({expectedRevision:s.revision,expectedCurrent:s.current,current:newText,retain:[{kind:'recovery',value:oldText}],allowed});need(allowed()&&await this.load()===newText,'Cancel intent not verified; recovery kept');return newText;}
 async clear(text,allowed){text=canonicalLivePending(text);need(allowed(),'Live writer retired');const s=await this.journal.snapshot();if(s.current===null)return;need(canonicalLivePending(s.current)===text,'Live recovery changed');await this.journal.write({expectedRevision:s.revision,expectedCurrent:s.current,current:null,allowed});}
}
// Controls are explicit: no automatic replay on load, reconnect or missing Result.
export class DurableLiveRemoteClient{
 constructor({provider,allowed,journal=new LivePendingJournal(),transport=createLiveRemoteTransport(provider),now=()=>Date.now()}={}){need(typeof allowed==='function','Writer admission required');Object.assign(this,{transport,allowed,journal,now,busy:false,serial:0});}
 identity(){return this.transport.identity();}
 async load(){return this.journal.load();}
 async exportRecovery(){const text=await this.load();need(text!==null,'No unresolved live intent');return text;}
 async exclusive(fn){need(!this.busy,'Live recovery exchange already active');this.busy=true;try{return await fn();}finally{this.busy=false;}}
 guard(context,serial,deadline){return ()=>{try{return this.allowed()&&this.serial===serial&&this.now()<deadline&&same(this.identity(),context);}catch{return false;}};}
 async send(op,args){return this.exclusive(async()=>{
  const context=this.identity(),serial=++this.serial,deadline=this.now()+4000,allowed=this.guard(context,serial,deadline);
  const text=canonicalLivePending(JSON.stringify({version:1,kind:'ac8-live-control-intent',context,op,args}));await this.journal.prepare(text,allowed);need(allowed(),'Live session retired before dispatch; recovery kept');
  const record=JSON.parse(text);return this.transport.exchange(record.op,record.args);
 });}
 async retry(){return this.exclusive(async()=>{const text=await this.exportRecovery(),v=JSON.parse(text);need(this.allowed()&&same(this.identity(),v.context),'Live intent belongs to another route or boot');return this.transport.exchange(v.op,v.args);});}
 async recover(queryId){return this.exclusive(async()=>{
  const text=await this.exportRecovery(),v=JSON.parse(text);need(same(this.identity(),v.context),'Live intent belongs to another route or boot');
  const r=await this.transport.exchange(OP.RESULT,{id:queryId,ticket:v.args.id});return {record:v,receipt:r};
 });}
 async cancelPending(id,queryId){return this.exclusive(async()=>{
  const text=await this.exportRecovery(),v=JSON.parse(text),context=this.identity();need(same(context,v.context)&&uint(id)&&id>v.args.id,'Cancel identity must follow the unresolved intent');
  const serial=++this.serial,allowed=this.guard(context,serial,this.now()+4000),r=await this.transport.exchange(OP.RESULT,{id:queryId,ticket:v.args.id});
  need(r.code===0&&r.data[0]===v.args.id&&(r.data[2]|0)===0&&r.data[1]!==0,'Original ticket unavailable; recovery kept');
  const next=canonicalLivePending(JSON.stringify({version:1,kind:'ac8-live-control-intent',context,op:OP.CANCEL,args:{id,ticket:r.data[1]}}));
  await this.journal.replace(text,next,allowed);need(allowed(),'Cancel session retired before dispatch');return this.transport.exchange(OP.CANCEL,JSON.parse(next).args);
 });}
 async resolve(queryId,statusId){return this.exclusive(async()=>{
  const text=await this.exportRecovery(),v=JSON.parse(text),context=this.identity();need(same(context,v.context),'Live intent belongs to another route or boot');
  const serial=++this.serial,allowed=this.guard(context,serial,this.now()+4000),r=await this.transport.exchange(OP.RESULT,{id:queryId,ticket:v.args.id});
  if(r.code!==0)return {resolved:false,receipt:r};need(r.data[0]===v.args.id,'Wrong live receipt target');
  let status=null;
  if((r.data[2]|0)===0&&v.op!==OP.PREVIEW){status=await this.transport.exchange(OP.STATUS,{id:statusId,ticket:r.data[1]});if(status.code!==0||status.data.length!==27||(status.data[21]>>>24)!==5)return {resolved:false,receipt:r,status};}
  // PREVIEW acknowledgement does not edit the project. ARM/CANCEL require DONE.
  await this.journal.clear(text,allowed);return {resolved:true,receipt:r,status};
 });}
 retire(){this.serial++;}
}
