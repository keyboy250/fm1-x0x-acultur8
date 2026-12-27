// SPDX-License-Identifier: GPL-3.0-only
import {OP,bootCopy,request,reply} from './live-remote-wire.mjs';
// Raw correlated transport. Mutation IDs and durable recovery are caller-owned.
export function createLiveRemoteTransport(provider){
 const current=()=>typeof provider==='function'?provider():provider;
 function context(){const s=current(),i=s?.euclideanIdentity;if(!s||s.loading||s.loadWait||s.closed||!i||i.validated!==true||i.route!==s.generation)throw Error('Live engine unavailable');return {s,boot:bootCopy(i.boot),route:i.route,generation:s.generation};}
 return Object.freeze({identity(){const {s,...id}=context();return id;},async exchange(op,fields){
  const c=context(),payload=request(op,{...fields,boot:c.boot});
  const response=await c.s.request('live-remote-command',{abi:1,payload:Array.from(payload)});
  const now=context();if(now.s!==c.s||now.route!==c.route||JSON.stringify(now.boot)!==JSON.stringify(c.boot))throw Error('Live engine retired');
  if(response.result!==0||!Array.isArray(response.payload))throw Error('Live transport refused: '+response.result);
  return reply(Uint8Array.from(response.payload),{op,id:fields.id,boot:c.boot});
 }});
}
export {OP};
