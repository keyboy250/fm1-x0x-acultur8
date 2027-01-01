// SPDX-License-Identifier: GPL-3.0-only
// Synthetic offline render-quantum timeline. No wall-clock or device timing claim.
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
const protocol=0x10001,types=new Set(['offline-clock-schedule','offline-clock-status','offline-clock-cancel']);
export class OfflineClockTimeline {
 constructor({enabled=false,session,snapshot,deliver,post}){Object.assign(this,{enabled,session,snapshot,deliver,post});this.frame=0;this.queue=[];this.state=null;this.capture=false;}
 status(){return this.state?{...this.state,frame:this.frame,remaining:this.queue.length}:null;}
 message(m){
  if(!types.has(m?.type))return false;
  const reply={type:'offline-clock-reply',request:m.request,protocol,session:this.session(),result:-1,timeline:this.status()};
  if(this.enabled&&m.protocol===protocol&&uint(m.request)&&uint(m.session)&&m.session>0&&m.session===this.session()){
   if(m.type==='offline-clock-status')reply.result=0;
   else if(m.type==='offline-clock-cancel'){this.queue=[];this.capture=false;if(this.state)this.state={...this.state,state:'cancelled'};reply.result=0;}
   else {
    const s=this.snapshot(),events=m.events;
    const valid=s&&s.generation===m.generation&&uint(m.generation)&&m.generation!==0xffffffff&&s.role===3&&s.source===2&&!s.pending&&!(s.flags&1)&&
     !this.queue.length&&!this.capture&&Array.isArray(events)&&events.length>0&&events.length<=512&&events.every((e,i)=>e&&uint(e.offset)&&e.offset%128===0&&e.offset<=44100*120&&(i===0||e.offset>events[i-1].offset)&&
      uint(e.packet)&&(e.packet&15)===15&&[248,250,251,252].includes((e.packet>>>8)&255)&&(e.packet&0xffff0000)===0);
    if(valid){
     this.queue=events.map(e=>({frame:this.frame+e.offset,packet:e.packet}));
     this.state={state:'scheduled',session:m.session,generation:m.generation,startFrame:this.frame,total:events.length,delivered:0,result:0,lastFrame:null,lastStatus:null};reply.result=0;
    }
   }
  }
  reply.timeline=this.status();this.post(reply);return true;
 }
 beforeQuantum(){
  if(!this.state||!this.queue.length)return;
  if(this.session()!==this.state.session){this.queue=[];this.state={...this.state,state:'retired',result:-104};return;}
  while(this.queue.length&&this.queue[0].frame<=this.frame){
   const e=this.queue.shift();
   // Reuse the actual synthetic clock bridge's admission; no bypass of native freshness.
   const r=this.deliver({type:'clock-input',protocol,request:0,source:2,generation:this.state.generation,packets:[e.packet]});
   if(r?.result!==0||r.accepted!==1){this.queue=[];this.state={...this.state,state:'refused',result:r?.result??-1};return;}
   this.state.delivered++;this.state.lastFrame=this.frame;
  }
  if(!this.queue.length){this.state.state='finishing';this.capture=true;}
 }
 afterQuantum(n){
  if(!this.enabled)return;
  if(!uint(n)||!n||n!==128)throw Error('Offline clock timeline requires 128-frame render quanta.');
  this.frame+=n;
  if(this.capture){this.capture=false;this.state={...this.state,state:'done',lastStatus:this.snapshot()};}
 }
}
