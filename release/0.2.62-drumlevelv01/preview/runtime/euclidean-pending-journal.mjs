// SPDX-License-Identifier: GPL-3.0-only
import {ProjectJournal} from './project-journal.mjs';
import {IMAGE_KEY} from './project-image.mjs';
import {EuclideanSessionClient} from './euclidean-session-client.mjs';
import {createEuclideanMainClient} from './euclidean-session-main.mjs';
export const EUCLIDEAN_JOURNAL_NAMESPACE=IMAGE_KEY+':euclidean-apply-v1';
// Reuse canonical request/recipe/witness validation; status is a page observation,
// not part of the durable mutation identity. No engine exchange occurs here.
export function canonicalPending(input){const c=new EuclideanSessionClient({identity:()=>{throw Error('Validation has no transport');},exchange:()=>{throw Error('Validation has no transport');}});c.restoreRecovery(input);return c.exportRecovery();}
export class EuclideanPendingJournal{
 constructor({journal=new ProjectJournal({namespace:EUCLIDEAN_JOURNAL_NAMESPACE}),canonicalize=canonicalPending}={}){this.journal=journal;this.canonicalize=canonicalize;}
 async load(){const s=await this.journal.snapshot();return s.current===null?null:this.canonicalize(s.current);}
 async prepare(record,allowed){
  if(!allowed())throw Error('Euclidean recovery writer is unavailable.');
  const text=this.canonicalize(record),s=await this.journal.snapshot();
  if(s.current!==null&&this.canonicalize(s.current)!==text)throw Error('Another unresolved Euclidean Apply is already saved. Existing recovery was kept.');
  if(s.current===null)await this.journal.write({expectedRevision:s.revision,expectedCurrent:s.current,current:text,allowed});
  if(!allowed())throw Error('Euclidean session changed before dispatch. Recovery was kept.');
  return text;
 }
 async clear(record,allowed){
  if(!allowed())throw Error('Euclidean recovery writer is unavailable.');
  const text=this.canonicalize(record),s=await this.journal.snapshot();
  if(s.current===null)return;
  if(this.canonicalize(s.current)!==text)throw Error('Recovery changed. Existing Euclidean record was kept.');
  await this.journal.write({expectedRevision:s.revision,expectedCurrent:s.current,current:null,allowed});
 }
}
export class DurableEuclideanClient{
 constructor({session,allowed,journal=new EuclideanPendingJournal(),now=()=>Date.now(),createClient=createEuclideanMainClient,canonicalize=canonicalPending}={}){
  if(typeof session!=='function'||typeof allowed!=='function')throw Error('Session and writer providers are required.');
  Object.assign(this,{session,allowed,journal,now,canonicalize,initialized:false,initialization:null,exchangeSerial:0,staged:null,storageError:null});
  this.client=createClient(session,{beforeApply:async(payload,context)=>{
   const serial=++this.exchangeSerial,deadline=this.now()+4000,record=this.client.exportRecovery();
   const current=()=>{const s=this.session(),i=s?.euclideanIdentity;return !this.storageError&&this.allowed()&&serial===this.exchangeSerial&&this.now()<deadline&&!s?.closed&&!s?.loading&&!s?.loadWait&&s?.generation===context.generation&&i?.route===context.route&&JSON.stringify(i?.boot)===JSON.stringify(context.boot);};
   this.staged=record;await this.journal.prepare(record,current);
   // A completed strict IDB commit plus verified readback precedes C dispatch.
   // Timeout, writer retirement or replacement leaves the record, never a send.
   if(!current())throw Error('Euclidean dispatch retired after recovery preparation.');
  }});
 }
 get pending(){return this.client.pending;}
 get lastResult(){return this.client.lastResult;}
 async initialize(){
  if(this.initialized)return;
  if(this.initialization)return this.initialization;
  this.initialization=(async()=>{try{const text=await this.journal.load();if(text!==null){if(this.pending&&this.canonicalize(this.client.exportRecovery())!==text)throw Error('Saved and page recovery differ. Export the page record first.');if(!this.pending)this.client.restoreRecovery(text);}this.initialized=true;this.storageError=null;}catch(error){this.storageError=String(error?.message||error||'Recovery storage could not be read.');throw error;}})().finally(()=>{this.initialization=null;});return this.initialization;
 }
 async retryStorage(){
  try{if(!this.initialized)return await this.initialize();
   const text=await this.journal.load(),page=this.pending?this.client.exportRecovery():null;
   if(page!==null){if(text!==null&&text!==this.canonicalize(page))throw Error('Saved and page recovery differ. Export the page record first.');await this.journal.prepare(page,this.allowed);}
   else if(text!==null)this.client.restoreRecovery(text);
   this.storageError=null;
  }catch(error){this.storageError=String(error?.message||error||'Recovery storage could not be read.');throw error;}
 }
 check(){if(!this.initialized||this.storageError)throw Error(this.storageError||'Wait for Euclidean recovery storage or retry it.');}
 disconnect(){this.exchangeSerial++;this.client.disconnect();}
 connect(){this.check();return this.client.connect();}
 preview(recipe){this.check();return this.client.preview(recipe);}
 async finish(operation){
  this.check();let record=this.pending?this.client.exportRecovery():null;
  const result=await operation();if(result.pending)return result;
  record??=this.staged;
  try{await this.journal.clear(record,this.allowed);this.staged=null;}
  catch(error){this.client.restoreRecovery(record);throw Error('Apply was acknowledged, but clearing its saved recovery failed. '+error.message);}
  return result;
 }
 apply(){return this.finish(()=>this.client.apply());}
 retryPending(){return this.finish(()=>this.client.retryPending());}
 recover(){return this.finish(()=>this.client.recover());}
 exportRecovery(){return this.client.exportRecovery();}
 async restoreRecovery(input){
  this.check();if(this.pending)throw Error('Pending recovery already present.');
  const text=this.canonicalize(input);await this.journal.prepare(text,this.allowed);this.client.restoreRecovery(text);
 }
 async retirePending(options){
  this.check();const p=this.pending;
  if(!p||options?.id!==p.id||options?.acknowledgeUnresolved!==true||!['expired','conflict','retired-session'].includes(p.status))throw Error('Explicit reconciliation acknowledgement required.');
  await this.journal.clear(this.client.exportRecovery(),this.allowed);return this.client.retirePending(options);
 }
}
