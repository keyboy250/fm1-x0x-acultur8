// SPDX-License-Identifier: GPL-3.0-only
import {SingleImageStore,IMAGE_KEY} from './project-image.mjs';
// This interface deliberately does not inherit mutation methods. Only previously
// validated journal state is supplied by the adapter; a failed journal is never
// reopened, repaired, cleared or assumed empty here.
export class ReadOnlyProjectStore{
 #reader;
 constructor(physical,{key=IMAGE_KEY,reason,durable=null}={}){
  this.key=key;this.readOnly=true;this.reason='Recovery downloads only. Project storage could not be verified. '+(reason?.message??'Reload after storage is available.');
  this.pending=null;this.lastError=reason;this.backupError=null;
  const cached=new Map();let serial=0;
  const retain=value=>{if(typeof value==='string'&&![...cached.values()].includes(value))cached.set(key+':readonly:'+(++serial),value);};
  for(const row of durable?.state?.records??[])retain(row[1]);
  retain(durable?.state?.current);retain(durable?.conflictMeta?.local);retain(durable?.conflictMeta?.committed);
  const read=k=>{if(cached.has(k))return cached.get(k);try{const value=physical.getItem(k);if(value!==null)return value;}catch(error){this.backupError=error;}return k===key?durable?.state?.current??null:null;};
  const keys=()=>{const result=new Set(cached.keys());try{for(let i=0;i<physical.length;i++)result.add(physical.key(i));}catch(error){this.backupError=error;}return [...result];};
  const refuse=()=>this.assertWritable();
  this.storage=Object.freeze({getItem:read,key:i=>keys()[i]??null,get length(){return keys().length;},setItem:refuse,removeItem:refuse,clear:refuse});
  this.#reader=new SingleImageStore(this.storage,key);
  const original=this.#reader.recoveryKey.bind(this.#reader);
  this.#reader.recoveryKey=k=>cached.has(k)||original(k);
 }
 assertWritable(){throw Error(this.reason);}
 load(){return this.assertWritable();}
 exportImage(){return this.#reader.load();}
 rawCopy(key=this.key){return this.#reader.rawCopy(key);}
 readBackup(key){return this.#reader.readBackup(key);}
 backups(){return this.#reader.backups().map(copy=>({...copy,label:copy.key.includes(':readonly:')?'Available journal copy · recovery only':copy.label}));}
 pageRecoveryKey(){return false;}
 get pageRecoveryCount(){return 0;}
 get pageRecoveryBytes(){return 0;}
}
// Explicit refusals also protect callers that bypass disabled page controls.
for(const name of ['prepareSaveRecovery','holdSaveRecovery','discardSaveRecovery','commit','commitDurable','retry','retryDurable','retain','retainAny','prepareReset','finishReset','finishResetDurable','resetSaved','prepareRestore','prepareImport','finishRestore','finishRestoreDurable','holdRestore','discardPageRecovery'])
 Object.defineProperty(ReadOnlyProjectStore.prototype,name,{value:function(){return this.assertWritable();}});
