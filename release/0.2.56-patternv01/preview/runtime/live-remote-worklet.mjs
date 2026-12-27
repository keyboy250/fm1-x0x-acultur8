// SPDX-License-Identifier: GPL-3.0-only
const uint=v=>Number.isInteger(v)&&v>=0&&v<=0xffffffff;
const opened=new WeakMap();
export function openLiveRemote(ex,generation,identity){
 if(typeof ex.web_live_remote_open!=='function')return false;
 if(!identity||identity.validated!==true||identity.route!==generation)throw Error('Live control identity unavailable');
 const old=opened.get(ex);
 if(old===generation)return true;
 if(old!==undefined){if(generation<=old||ex.web_live_remote_close()!==0||ex.web_live_remote_rebind(generation)!==0)throw Error('Live control route cannot rebind');}
 else if(ex.web_live_remote_open(...identity.boot,generation)!==0)throw Error('Live control session cannot open');
 opened.set(ex,generation);return true;
}
export function liveRemoteMessage(p,m){
 if(m.type!=='live-remote-command')return false;
 const out={type:'live-remote-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 if(m.abi===1&&uint(m.request)&&m.request!==0&&m.pageRequest===m.request&&Array.isArray(m.payload)&&m.payload.length>=7&&m.payload.length<=162&&Array.from(m.payload).every(v=>uint(v)&&v<128)){
  if(m.generation!==p.loadGeneration||m.session!==p.loadGeneration||p.loading||p.editOwner!==null)out.result=-3;
  else if(!p.ex?.web_live_remote_input||!p.ex?.web_live_remote_exchange)out.result=-2;
  else{const ex=p.ex,at=ex.web_live_remote_input();if(!uint(at)||!at||at+162>ex.memory.buffer.byteLength)throw Error('Live input bounds');new Uint8Array(ex.memory.buffer,at,m.payload.length).set(m.payload);
   const ptr=ex.web_live_remote_exchange(m.payload.length,p.loadGeneration);if(!uint(ptr)||!ptr||ptr%4||ptr+16>ex.memory.buffer.byteLength)throw Error('Live reply pointer');const h=Array.from(new Uint32Array(ex.memory.buffer,ptr,4));
   if(h[0]!==1||h[1]>13||h[2]!==p.loadGeneration||h[3]>172||ptr+16+h[3]>ex.memory.buffer.byteLength)throw Error('Live reply bounds');out.result=h[1];if(out.result===0){if(h[3]<37)throw Error('Live reply extent');out.payload=Array.from(new Uint8Array(ex.memory.buffer,ptr+16,h[3]));}
  }
 }
 p.port.postMessage(out);return true;
}
