// SPDX-License-Identifier: GPL-3.0-only
import {request,decode,correlated,specification,firmware} from './protocol.mjs';
import {captureSettings,decodeVoice,validateDump} from './settings-readback.mjs';
const sleep=ms=>new Promise(resolve=>setTimeout(resolve,ms));
// One owner. Panels share a promise/cache instead of multiplying MIDI requests.
export class MidiObserver {
  constructor(transport,{timeoutMs=1500,minGapMs=50,now=Date.now,source='physical-midi',expectedFirmware=firmware}={}){
    if(!Number.isFinite(timeoutMs)||timeoutMs<10||timeoutMs>5000||!Number.isFinite(minGapMs)||minGapMs<0||minGapMs>5000)throw Error('Invalid scheduler bounds');
    if(!['physical-midi','fixture'].includes(source))throw Error('Invalid observer source');
    this.source=source;this.transport=transport;this.timeoutMs=timeoutMs;this.minGapMs=minGapMs;this.now=now;this.expectedFirmware=expectedFirmware;
    this.state='disconnected';this.session=0;this.cache=new Map();this.pending=new Map();this.tail=Promise.resolve();this.token=0;this.lastSent=0;this.tokenTimes=new Map();this.bulk=false;this.lastDump=null;
  }
  retire(reason='Disconnected'){
    this.session++;this.state='disconnected';this.reason=reason;this.cache.clear();this.pending.clear();this.lastDump=null;
    this.cancel?.(Error(reason));this.cancel=null;
    try{this.transport.close();}catch(e){this.closeError=e.message;}
  }
  async connect(){
    if(this.state!=='disconnected')throw Error('Already connected');
    this.state='identifying';const epoch=this.session;
    try{const identity=(await this.query({kind:'page',page:0},0,true)).value;if(epoch!==this.session)throw Error('Session retired');this.identity=identity;this.state='ready';return identity;}
    catch(e){if(epoch===this.session)this.retire(e.message);throw e;}
  }
  read(input,{maxAgeMs=250}={}){
    if(this.state!=='ready')return Promise.reject(Error('Fresh supported connection required'));
    if(this.bulk)return Promise.reject(Error('Complete snapshot in progress'));
    if(input?.kind==='page'&&input.page>=32)return Promise.reject(Error('Use stopped complete capture for settings pages'));
    return this.query(input,maxAgeMs);
  }
  query(input,maxAgeMs=0,identifying=false){
    let spec;try{spec=specification(input);if(!Number.isFinite(maxAgeMs)||maxAgeMs<0||maxAgeMs>3000)throw Error('Invalid cache age');}catch(e){return Promise.reject(e);}
    if(this.state!=='ready'&&!(identifying&&this.state==='identifying'))return Promise.reject(Error('No active session'));
    const key=JSON.stringify(spec),cached=this.cache.get(key),epoch=this.session;
    if(maxAgeMs&&cached&&this.now()-cached.observedAt<=maxAgeMs)return Promise.resolve(structuredClone(cached));
    if(this.pending.has(key))return this.pending.get(key).then(structuredClone);
    if(this.pending.size>=32)return Promise.reject(Error('Read queue is full'));
    const work=this.tail.then(async()=>{
      if(epoch!==this.session)throw Error('Session retired');
      const gap=this.lastSent+this.minGapMs-this.now();if(gap>0)await sleep(gap);
      const token=this.token%127+1;this.token=token;
      const reuse=(this.tokenTimes.get(token)??0)+2*this.timeoutMs-this.now();if(reuse>0)await sleep(reuse);
      if(epoch!==this.session)throw Error('Session retired');
      const value=await this.exchange(spec,token,epoch);
      if(epoch!==this.session)throw Error('Session retired before publication');
      const snapshot={value,observedAt:this.now(),session:epoch,state:'ready',source:this.source};
      this.cache.set(key,snapshot);return snapshot;
    });
    this.tail=work.catch(()=>{});
    const returned=work.finally(()=>{if(this.pending.get(key)===returned)this.pending.delete(key);});this.pending.set(key,returned);
    return returned.then(structuredClone);
  }
  exchange(spec,token,epoch){
    return new Promise((resolve,reject)=>{
      let off=()=>{},done=false,timer;
      const finish=(error,value)=>{if(done)return;done=true;clearTimeout(timer);off();this.cancel=null;
        if(error){if(epoch===this.session)this.retire(error.message);reject(error);}else resolve(value);};
      this.cancel=e=>finish(e);
      try{off=this.transport.subscribe(frame=>{
        try{if(epoch!==this.session)return finish(Error('Session retired'));if(!correlated(frame,spec,token))return;finish(null,decode(frame,spec,token,this.expectedFirmware));}catch(e){finish(e);}
      });}catch(e){finish(e);return;}
      timer=setTimeout(()=>finish(Error('Read timeout; no retry or fallback sent')),this.timeoutMs);
      this.lastSent=this.now();this.tokenTimes.set(token,this.lastSent);
      try{this.transport.send(request(spec,token));}catch(e){finish(e);}
    });
  }
  async capture(onProgress=()=>{}){
    if(this.bulk||this.state!=='ready'||this.pending.size)throw Error('Idle supported session required');
    this.bulk=true;const epoch=this.session;this.lastDump=null;
    try{
      const audio=(await this.query({kind:'page',page:25})).value;
      if(audio.playing||audio.transport_pending_mask||audio.queue_written!==audio.queue_read)throw Error('Stop playback and settle pending controls before bulk read');
      const dump=await captureSettings(async(page,index)=>{
        const w=(await this.query({kind:'page',page,index})).value;
        if(w[1]!==w[2])throw Error('Pending queue during bulk capture');return w;
      },onProgress);
      const after=(await this.query({kind:'page',page:25})).value;
      if(after.playing||after.transport_pending_mask||after.queue_written!==after.queue_read||after.transport_epoch!==audio.transport_epoch||epoch!==this.session)throw Error('Transport changed during capture; discard');
      this.lastDump={dump,session:epoch,observedAt:this.now(),source:this.source,state:'checkpoint'};return structuredClone(this.lastDump);
    }finally{this.bulk=false;}
  }
}
export class EmulatorObserver {
  // Existing worklet exports, no MIDI connection and no second audio engine.
  constructor(session){this.session=session;}
  async readVoice(pattern,voice){
    if(!Number.isInteger(pattern)||pattern<0||pattern>31||!Number.isInteger(voice)||voice<0||voice>23)throw Error('Invalid scope');
    const s=this.session,generation=s.generation;
    if(s.closed||s.loading)throw Error('Emulator unavailable');
    const v=await s.request('live-euclidean-command',{abi:1,op:'scope',pattern,voice,field:0,value:0});
    if(s.closed||s.loading||s.generation!==generation||v.generation!==generation||v.result||v.pattern!==pattern||v.voice!==voice)throw Error('Stale emulator reply');
    return {value:v,source:'emulator',session:generation,observedAt:Date.now(),state:'ready'};
  }
}
export function voiceFromCheckpoint(snapshot,pattern,voice){
  validateDump(snapshot.dump);
  if(!Number.isInteger(pattern)||pattern<0||pattern>31||!Number.isInteger(voice)||voice<0||voice>23)throw Error('Invalid scope');
  const offset=(pattern*24+voice)*21;
  return {settings:decodeVoice(snapshot.dump.sections[3].slice(offset,offset+21)),pattern,voice,observedAt:snapshot.observedAt,session:snapshot.session,source:snapshot.source,state:'checkpoint',livePhase:null};
}
