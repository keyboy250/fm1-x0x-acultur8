// SPDX-License-Identifier: GPL-3.0-only
import {EuclideanGroupSessionClient} from './euclidean-group-client.mjs';
import {RhythmClient} from './rhythm-client.mjs';
export function createEuclideanGroupMainClient(provider,{beforeApply=async()=>{}}={}){
 const current=()=>typeof provider==='function'?provider():provider;
 const client=new EuclideanGroupSessionClient({identity:()=>{const s=current(),i=s?.euclideanIdentity;if(!s||s.closed||s.loading||s.loadWait||!i)throw Error('Wait for the current engine session.');return {boot:i.boot,generation:s.generation,route:i.route,verifiedFreshIdentity:i.validated===true};},exchange:async(payload,context)=>{if(payload[1]===2)await beforeApply(payload,context);const s=current();if(!s)throw Error('Engine session unavailable.');const r=await s.request('euclidean-group-command',{abi:1,payload:Array.from(payload)});if(r.result!==0||!Array.isArray(r.payload))throw Error('Group transport unavailable ('+r.result+').');return Uint8Array.from(r.payload);}});
 let previewEpoch=0;const preview=client.preview.bind(client),disconnect=client.disconnect.bind(client),connect=client.connect.bind(client);
 client.disconnect=()=>{previewEpoch++;return disconnect();};client.connect=()=>{previewEpoch++;return connect();};
 client.preview=async input=>{const epoch=++previewEpoch,s=current(),generation=s?.generation;client.invalidateReview();if(client.pending)throw Error('Resolve pending Apply first');const rhythm=new RhythmClient(s),result=await rhythm.previewEuclidean(input),r=rhythm.review;if(epoch!==previewEpoch||current()!==s||s.generation!==generation||s.loading||s.closed)throw Error('Group preview superseded or engine retired.');if(!r)throw Error('Group preview unavailable.');await preview({pattern:r.pattern,block:r.block,lanes:r.mask,witness:r.witness,edits:r.edits.slice().sort((a,b)=>a-b)});return result;};return client;
}
