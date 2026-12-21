// SPDX-License-Identifier: GPL-3.0-only
// Old pending requests keep their original transport and independent cache.
import {createEuclideanGroupMainClient} from './euclidean-group-main.mjs';
import {NativeEuclideanGroupClient,NATIVE_GROUP_PENDING_KIND,canonicalNativeGroupPending} from './native-group-client.mjs';
import {EuclideanGroupSessionClient} from './euclidean-group-client.mjs';
export function canonicalMigratingGroupPending(input){const d=typeof input==='string'?JSON.parse(input):input;if(d?.kind===NATIVE_GROUP_PENDING_KIND)return JSON.stringify(canonicalNativeGroupPending(d),null,2);const c=new EuclideanGroupSessionClient({identity:()=>{throw Error('No validation transport');},exchange:()=>{throw Error('No validation transport');}});c.restoreRecovery(d);return c.exportRecovery();}
export function createMigratingGroupClient(session,options={}){
 const native=new NativeEuclideanGroupClient(session,options),legacy=createEuclideanGroupMainClient(session,options);let active=native;
 return {get pending(){return active.pending;},get lastResult(){return active.lastResult;},get connected(){return active.connected;},disconnect(){native.disconnect();legacy.disconnect();},connect(){if(!active.pending)active=native;return active.connect();},preview(input){if(active===legacy)throw Error('Resolve legacy recovery and reconnect before preview.');return active.preview(input);},apply(){return active.apply();},retryPending(){return active.retryPending();},recover(){return active.recover();},exportRecovery(){return active.exportRecovery();},restoreRecovery(input){if(active.pending)throw Error('Pending recovery already present');const text=canonicalMigratingGroupPending(input),d=JSON.parse(text);active=d.kind===NATIVE_GROUP_PENDING_KIND?native:legacy;return active.restoreRecovery(d);},retirePending(options){return active.retirePending(options);}};
}
