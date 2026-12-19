// SPDX-License-Identifier: GPL-3.0-only
// An OfflineAudioContext renders into memory, never an OS audio destination.
// This graph advances in short blocks for DOM/worklet acceptance, not real-time
// clock, deadline, listening or physical output qualification.
export class OfflinePump {
 constructor(context,changed=()=>{}){this.context=context;this.changed=changed;this.started=false;this.closed=false;this.pending=false;this.running=null;this.failure=null;this.blocks=0;}
 kick(){
  if(this.closed)return Promise.resolve();if(this.failure)return Promise.reject(this.failure);
  this.pending=true;if(this.running)return this.running;
  this.running=this.run().catch(error=>{this.failure=error;this.changed({error:error.message});throw error;}).finally(()=>{this.running=null;});return this.running;
 }
 async run(){
  while(this.pending&&!this.closed){
   this.pending=false;const c=this.context,next=Math.round(c.currentTime*c.sampleRate)+8192;
   if(next>=c.length)throw Error('Offline test graph is full. Reload before continuing.');
   const paused=c.suspend(next/c.sampleRate);
   if(!this.started){this.started=true;this.result=c.startRendering();this.result.catch(error=>{this.failure=error;});}
   else await c.resume();
   await paused;this.blocks++;this.changed({blocks:this.blocks,frames:Math.round(c.currentTime*c.sampleRate),sampleRate:c.sampleRate,offline:true});
  }
 }
 stop(){this.closed=true;this.pending=false;}
 async finish(){
  if(this.failure)throw this.failure;if(!this.started)await this.kick();if(this.running)await this.running;
  this.closed=true;this.pending=false;await this.context.resume();const buffer=await this.result;
  let peak=0,finite=true;for(let channel=0;channel<buffer.numberOfChannels;channel++)for(const sample of buffer.getChannelData(channel)){if(!Number.isFinite(sample))finite=false;else peak=Math.max(peak,Math.abs(sample));}
  return {channels:buffer.numberOfChannels,frames:buffer.length,finite,peak};
 }
}
