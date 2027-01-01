// SPDX-License-Identifier: GPL-3.0-only
import {ProjectJournal,JOURNAL_VALUE_LIMIT} from './project-journal.mjs';
import {decodeStored,IMAGE_KEY} from './project-image.mjs';
export class DurableProjectStorage{
 constructor(storage,key=IMAGE_KEY){this.physical=storage;this.imageKey=key;this.journal=new ProjectJournal({namespace:key});this.state=null;this.conflict=false;this.conflictMeta=null;this.overrideCurrent=false;this.mirrorError=null;this.tail=Promise.resolve();}
 kind(value){try{decodeStored(value);return 'recovery';}catch{return 'salvage';}}
 owned(key){return key===this.imageKey||key===this.imageKey+':before-reset'||key===this.imageKey+':before-restore'||key.startsWith(this.imageKey+':recovery:')||key.startsWith(this.imageKey+':salvage:');}
 values(){const values=[];for(let i=0;i<this.physical.length;i++){const key=this.physical.key(i);if(this.owned(key)){const value=this.physical.getItem(key);if(value!==null)values.push(value);}}return values;}
 retained(values){return [...new Set(values.filter(v=>v!==null))].map(value=>({value,kind:this.kind(value)}));}
 async sealConflict(local,committed){
  for(const value of [local,committed])if(value!==null&&(typeof value!=='string'||value.length>JOURNAL_VALUE_LIMIT))throw Error('Conflict text exceeds supported bounds. Original bytes were kept.');
  if(local===null)throw Error('A conflict requires retained local text.');
  const record={format:'FM1-MIRROR-CONFLICT',version:1,namespace:this.imageKey,local,committed};
  const canonical=JSON.stringify([record.format,record.version,record.namespace,local,committed]);
  record.checksum=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',new TextEncoder().encode(canonical))),n=>n.toString(16).padStart(2,'0')).join('');return record;
 }
 async validateConflict(record){
  if(record===undefined||record===null)return null;
  if(Object.keys(record).sort().join(',')!=='checksum,committed,format,local,namespace,version'||record.format!=='FM1-MIRROR-CONFLICT'||record.version!==1||record.namespace!==this.imageKey)throw Error('Durable conflict record is unsupported or damaged. Original bytes were kept.');
  const expected=await this.sealConflict(record.local,record.committed);if(expected.checksum!==record.checksum)throw Error('Durable conflict checksum failed. Original bytes were kept.');return record;
 }
 async readConflict(){
  const db=await this.journal.open();let raw;
  try{raw=await new Promise((resolve,reject)=>{
   let value;const tx=db.transaction('state','readonly'),timer=setTimeout(()=>{try{tx.abort();}catch{}reject(Error('Durable conflict read timed out.'));},this.journal.timeoutMs);
   tx.oncomplete=()=>{clearTimeout(timer);resolve(value);};tx.onabort=tx.onerror=()=>{clearTimeout(timer);reject(tx.error??Error('Durable conflict record could not be read.'));};
   const request=tx.objectStore('state').get('mirror-conflict');request.onsuccess=()=>{value=request.result;};
  });}finally{db.close();}
  return this.validateConflict(raw);
 }
 async writeConflict(next,expected,allowed=()=>true){
  await this.validateConflict(next);const db=await this.journal.open();
  try{await new Promise((resolve,reject)=>{
   let tx;try{tx=db.transaction('state','readwrite',{durability:'strict'});}catch(error){reject(error);return;}
   let error;const timer=setTimeout(()=>{error=Error('Durable conflict commit timed out.');try{tx.abort();}catch{}reject(error);},this.journal.timeoutMs);
   tx.oncomplete=()=>{clearTimeout(timer);resolve();};tx.onabort=tx.onerror=()=>{clearTimeout(timer);reject(error??tx.error??Error('Durable conflict commit failed.'));};
   if(tx.durability!=='strict'){error=Error('Strict durable conflict storage is unavailable.');tx.abort();return;}
   const store=tx.objectStore('state'),request=store.get('mirror-conflict');request.onsuccess=()=>{
    if(!allowed()||JSON.stringify(request.result??null)!==JSON.stringify(expected)){error=Error('Conflict or writer changed before publication. Review again.');tx.abort();return;}
    try{store.put(next,'mirror-conflict');}catch(caught){error=caught;tx.abort();}
   };
  });}finally{db.close();}
  if(JSON.stringify(await this.readConflict())!==JSON.stringify(next))throw Error('Durable conflict readback changed. Review retained copies.');
 }
 async initialize(){
  const local=this.physical.getItem(this.imageKey),state=await this.journal.snapshot();this.state=state;this.conflictMeta=await this.readConflict();
  if(this.conflictMeta){this.conflict=true;this.state=await this.journal.write({expectedRevision:state.revision,expectedCurrent:state.current,retain:this.retained([this.conflictMeta.local,this.conflictMeta.committed,local])});return this;}
  if(state.revision===0){this.state=await this.journal.write({expectedRevision:0,expectedCurrent:null,current:local,retain:this.retained(this.values())});}
  else if(local!==state.current){
   if(local!==null&&!state.records.some(r=>r[1]===local)){
    const conflict=await this.sealConflict(local,state.current);await this.writeConflict(conflict,null);this.conflictMeta=conflict;this.conflict=true;
    this.state=await this.journal.write({expectedRevision:state.revision,expectedCurrent:state.current,retain:this.retained([local])});
   }else{
    this.overrideCurrent=true;
    try{if(state.current===null)this.physical.removeItem(this.imageKey);else this.physical.setItem(this.imageKey,state.current);if(this.physical.getItem(this.imageKey)!==state.current)throw Error('Project mirror readback failed.');this.overrideCurrent=false;}catch(error){this.mirrorError=error;}
   }
  }
  return this;
 }
 assertResolved(){if(this.conflict)throw Error('Saved browser copies disagree. Both were retained. Export or review a recovery copy before opening.');}
 getItem(key){if(key===this.imageKey&&this.overrideCurrent)return this.state.current;const local=this.physical.getItem(key);return local!==null?local:this.state.records.find(r=>r[0]===key)?.[1]??null;}
 setItem(key,value){this.physical.setItem(key,value);if(key===this.imageKey)this.overrideCurrent=false;}
 removeItem(key){this.physical.removeItem(key);if(key===this.imageKey)this.overrideCurrent=false;}
 keys(){const keys=new Set(this.state.records.map(r=>r[0]));for(let i=0;i<this.physical.length;i++)keys.add(this.physical.key(i));return [...keys];}
 get length(){return this.keys().length;}
 key(index){return this.keys()[index]??null;}
 run(task){const result=this.tail.then(task);this.tail=result.catch(()=>{});return result;}
 stage(values){return this.run(async()=>{
  const actual=await this.journal.snapshot();if(actual.current!==this.state.current)throw Error('Durable saved project changed. Review it again.');
  this.state=await this.journal.write({expectedRevision:actual.revision,expectedCurrent:actual.current,retain:this.retained([actual.current,...values])});return this.state;
 });}
 activate(value,allowed=()=>true){return this.run(async()=>{
  if(!allowed())throw Error('Project writer or engine session changed before durable commit.');
  const actual=await this.journal.snapshot();if(actual.current!==this.state.current)throw Error('Durable saved project changed. Review it again.');
  if(!allowed())throw Error('Project writer or engine session changed before durable commit.');
  const conflict=this.conflictMeta;this.state=await this.journal.write({expectedRevision:actual.revision,expectedCurrent:actual.current,current:value,retain:this.retained([actual.current,value,conflict?.local??null,conflict?.committed??null]),allowed});
  if(conflict){await this.writeConflict(null,conflict,allowed);this.conflictMeta=null;}this.conflict=false;return this.state;
 });}
}
