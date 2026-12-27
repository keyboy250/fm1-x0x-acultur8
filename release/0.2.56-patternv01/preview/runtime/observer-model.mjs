import {EmulatorObserver} from './observer-adapter/adapter.mjs';
// SPDX-License-Identifier: GPL-3.0-only
// Observer requests are constructed here; arbitrary child commands are never forwarded.
export const OBSERVER_PAGES=['screen','euclidean','lfo-hits','lfo-length','lfo-rotation','lfo-rate','clock','voice','overview','memory'];
export const VOICES=['909 kick','909 snare','909 low tom','909 mid tom','909 high tom','909 rim','909 clap','909 closed hat','909 open hat','909 crash','909 ride','808 kick','808 snare','808 low tom','808 mid tom','808 high tom','808 rim / clave','808 clap / maracas','808 cowbell','808 cymbal','808 open hat','808 closed hat','Synth 1','Synth 2'];
export const PAGE_NAMES=['Device screen','Euclidean','Hits LFO','Length LFO','Rotation LFO','Rate LFO','Clock & transport','Full voice','Device-wide overview','Memory use'];
export function selection(s){
 if(!s||!OBSERVER_PAGES.includes(s.page)||!Number.isInteger(s.pattern)||s.pattern<0||s.pattern>31||!Number.isInteger(s.voice)||s.voice<0||s.voice>23)throw Error('Invalid observer selection');
 return {page:s.page,pattern:s.pattern,voice:s.voice};
}
export function readRequest(s){s=selection(s);return s.page==='memory'?{type:'observer-memory-command',fields:{abi:1,op:'read'}}:['screen','clock','overview'].includes(s.page)?null:{type:'live-euclidean-command',fields:{abi:1,op:'scope',pattern:s.pattern,voice:s.voice,field:0,value:0}};}
export async function readAllVoices(readVoice,pattern){
 const voices=[];
 // Four bounded reads at a time leave room for audio and interactive panels.
 for(let start=0;start<24;start+=4){
  const batch=await Promise.all(Array.from({length:4},(_,i)=>readVoice(pattern,start+i)));
  for(const value of batch){if(!Array.isArray(value.settings)||value.settings.length!==33)throw Error('Incomplete voice readback');voices.push(value);}
 }
 return voices;
}
export class ObserverBroker{
 constructor(getSession,deliver){this.getSession=getSession;this.deliver=deliver;this.panels=new Map();this.epoch=0;this.frame=null;this.busy=false;this.frameTime=0;}
 add(id,s){if(this.panels.has(id)||this.panels.size>=8)throw Error('Observer limit or duplicate');this.panels.set(id,{...selection(s),revision:0});}
 select(id,s){const old=this.panels.get(id);if(!old)throw Error('Unknown panel');this.panels.set(id,{...selection(s),revision:old.revision+1});this.deliver(id,{state:'waiting',selection:selection(s)});}
 invalidate(){this.epoch++;this.frame=null;this.frameTime=0;for(const [id,s]of this.panels)this.deliver(id,{state:'unavailable',message:'Emulator session changed. Waiting for fresh readback.',selection:selection(s)});}
 acceptFrame(frame,now=Date.now()){
  const session=this.getSession();if(!session||session.closed||session.loading||session.loadWait||frame?.type!=='frame'||frame.generation!==session.generation)return false;
  this.frame={sync:frame.sync,master:frame.master,audioStatus:frame.audioStatus,load:frame.load??this.frame?.load,fb:frame.fb??this.frame?.fb,generation:session.generation};this.frameTime=now;return true;
 }
 async poll(now=Date.now()){
  if(this.busy)return;const session=this.getSession(),epoch=this.epoch;
  if(!session||session.closed||session.loading||session.loadWait||!this.frame||now-this.frameTime>3000){for(const [id,s]of this.panels)this.deliver(id,{state:'unavailable',message:'Waiting for the main emulator. Switch it on; stale values are hidden.',selection:selection(s)});return;}
  this.busy=true;
  try{
   const cache=new Map(),overviewCache=new Map(),frame=this.frame;
   const readVoice=(pattern,voice)=>{
    if(this.epoch!==epoch||this.getSession()!==session||session.closed||session.loading||session.generation!==frame.generation)return Promise.reject(Error('Observer session retired'));
    const key=pattern+':'+voice;
    if(!cache.has(key)){
     cache.set(key,new EmulatorObserver(session).readVoice(pattern,voice).then(snapshot=>snapshot.value));
    }
    return cache.get(key);
   };
   await Promise.all(Array.from(this.panels,async([id,s])=>{
    const current=()=>this.epoch===epoch&&this.getSession()===session&&!session.closed&&!session.loading&&!session.loadWait&&Date.now()-this.frameTime<=3000&&session.generation===frame.generation&&this.panels.get(id)?.revision===s.revision;
    try{
     const req=readRequest(s);let detail=null;
     if(s.page==='overview'){
      if(!overviewCache.has(s.pattern))overviewCache.set(s.pattern,readAllVoices(readVoice,s.pattern));
      detail={pattern:s.pattern,voices:await overviewCache.get(s.pattern)};
     }else if(s.page==='memory'){
      if(!cache.has('memory'))cache.set('memory',session.request(req.type,req.fields));
      detail=await cache.get('memory');if(detail.result!==0||detail.generation!==session.generation)throw Error('Memory readback refused or changed');
     }else if(req)detail=await readVoice(s.pattern,s.voice);
     if(current())this.deliver(id,{state:'ready',generation:session.generation,selection:selection(s),frame:s.page==='screen'?frame:{...frame,fb:undefined},detail,observedAt:Date.now()});
    }catch(error){if(current())this.deliver(id,{state:'unavailable',selection:selection(s),message:error.message});}
   }));
  }finally{this.busy=false;}
 }
}
