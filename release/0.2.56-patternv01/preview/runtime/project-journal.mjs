// SPDX-License-Identifier: GPL-3.0-only
// Durable opaque project/recovery text component; application admission and
// migration remain separate. No localStorage writes and no native/device IO.
import {IMAGE_KEY,MAX_IMAGE} from './project-image.mjs';
export const JOURNAL_RECORD_LIMIT=64,JOURNAL_BYTE_LIMIT=8*1024*1024;
export const JOURNAL_VALUE_LIMIT=6+4*Math.ceil(MAX_IMAGE/3);
const FORMAT='FM1-PROJECT-JOURNAL',VERSION=1;
const fail=message=>{throw Error(message);};
const digest=async value=>Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',new TextEncoder().encode(value))),n=>n.toString(16).padStart(2,'0')).join('');
const canonical=s=>JSON.stringify([FORMAT,VERSION,s.namespace,s.revision,s.current,s.records]);
const text=value=>{if(value!==null&&(typeof value!=='string'||value.length>JOURNAL_VALUE_LIMIT))fail('Journal value exceeds supported text bounds. Original records were kept.');};
const ordered=rows=>rows.slice().sort((a,b)=>a[0]<b[0]?-1:a[0]>b[0]?1:0);
export function journalDatabaseName(namespace=IMAGE_KEY){return namespace+':strict-journal-v1';}
async function recordKey(namespace,value,kind){
 if(typeof value!=='string')fail('A recovery record must contain text.');text(value);
 if(!['recovery','salvage'].includes(kind))fail('Unsupported journal record kind.');
 return namespace+':'+kind+':'+await digest(kind==='salvage'?JSON.stringify(value):value);
}
async function seal(namespace,revision,current,records){
 text(current);if(!Number.isSafeInteger(revision)||revision<0||records.length>JOURNAL_RECORD_LIMIT)fail('Journal capacity or revision limit reached. Export existing records first.');
 const state={format:FORMAT,version:VERSION,namespace,revision,current,records:ordered(records)};
 if(canonical(state).length*2>JOURNAL_BYTE_LIMIT)fail('Journal byte capacity reached. Original records were kept.');
 state.checksum=await digest(canonical(state));return state;
}
async function validate(state,namespace){
 if(!state||Object.keys(state).sort().join(',')!=='checksum,current,format,namespace,records,revision,version'||state.format!==FORMAT||state.version!==VERSION||state.namespace!==namespace||!Array.isArray(state.records))fail('Journal format is unsupported or damaged. Original records were kept.');
 if(state.records.length>JOURNAL_RECORD_LIMIT)fail('Journal record count is unsupported.');
 const keys=new Set();
 for(const row of state.records){
  if(!Array.isArray(row)||row.length!==3||typeof row[0]!=='string'||typeof row[1]!=='string'||!['recovery','salvage'].includes(row[2]))fail('Invalid journal recovery record.');
  if(keys.has(row[0])||row[0]!==await recordKey(namespace,row[1],row[2]))fail('Journal recovery identity mismatch. Original records were kept.');keys.add(row[0]);
 }
 const expected=await seal(namespace,state.revision,state.current,state.records);
 if(expected.checksum!==state.checksum||JSON.stringify(expected.records)!==JSON.stringify(state.records))fail('Journal checksum or record order mismatch. Original records were kept.');
 return state;
}
export class ProjectJournal{
 constructor({namespace=IMAGE_KEY,indexedDB=globalThis.indexedDB,timeoutMs=5000}={}){
  if(typeof namespace!=='string'||!namespace.length||namespace.length>256||!Number.isFinite(timeoutMs)||timeoutMs<=0)fail('Invalid journal configuration.');
  if(!indexedDB)fail('Durable project storage is unavailable.');Object.assign(this,{namespace,indexedDB,timeoutMs,databaseName:journalDatabaseName(namespace)});
 }
 async open(){
  return new Promise((resolve,reject)=>{
   let settled=false;const timer=setTimeout(()=>finish(Error('Opening durable project storage timed out.')),this.timeoutMs);
   const finish=(error,db)=>{if(settled){db?.close();return;}settled=true;clearTimeout(timer);error?reject(error):resolve(db);};
   let request;try{request=this.indexedDB.open(this.databaseName,1);}catch(error){finish(error);return;}
   request.onupgradeneeded=()=>{if(!request.result.objectStoreNames.contains('state'))request.result.createObjectStore('state');};
   request.onsuccess=()=>finish(null,request.result);request.onerror=()=>finish(request.error??Error('Durable project storage could not open.'));
   request.onblocked=()=>finish(Error('Durable project storage is blocked by another page.'));
  });
 }
 async readRecord(){
  const db=await this.open();
  try{return await new Promise((resolve,reject)=>{
   const record={present:false,value:undefined},tx=db.transaction('state','readonly'),timer=setTimeout(()=>{try{tx.abort();}catch{}},this.timeoutMs);
   tx.oncomplete=()=>{clearTimeout(timer);resolve(record);};tx.onabort=tx.onerror=()=>{clearTimeout(timer);reject(tx.error??Error('Journal read did not complete.'));};
   const store=tx.objectStore('state'),request=store.get('snapshot'),count=store.count('snapshot');request.onsuccess=()=>{record.value=request.result;};count.onsuccess=()=>{record.present=count.result===1;};
  });}finally{db.close();}
 }
 async raw(){return (await this.readRecord()).value;}
 async snapshot(){const record=await this.readRecord();return !record.present?seal(this.namespace,0,null,[]):validate(record.value,this.namespace);}
 async write({expectedRevision,expectedCurrent,current=undefined,retain=[],allowed=()=>true}){
  if(typeof allowed!=='function'||!allowed())fail('Journal writer was retired before commit.');
  if(!Number.isSafeInteger(expectedRevision)||expectedRevision<0||expectedCurrent===undefined||!Array.isArray(retain))fail('An explicit journal revision and current-value witness are required.');
  text(expectedCurrent);const record=await this.readRecord(),raw=record.value,base=!record.present?await seal(this.namespace,0,null,[]):await validate(raw,this.namespace);
  if(base.revision!==expectedRevision||base.current!==expectedCurrent)fail('Journal changed. Review the saved project again.');
  const records=base.records.map(v=>v.slice());
  for(const item of retain){
   if(!item||Object.keys(item).sort().join(',')!=='kind,value')fail('Invalid journal retention request.');
   const key=await recordKey(this.namespace,item.value,item.kind),prior=records.find(v=>v[0]===key);
   if(prior&&prior[1]!==item.value)fail('Journal identity conflict. Existing records were kept.');
   if(!prior)records.push([key,item.value,item.kind]);
  }
  const next=await seal(this.namespace,base.revision+1,current===undefined?base.current:current,records),before=JSON.stringify([record.present,raw??null]),db=await this.open();
  try{await new Promise((resolve,reject)=>{
   let tx;try{tx=db.transaction('state','readwrite',{durability:'strict'});}catch(error){reject(error);return;}
   let error;const timer=setTimeout(()=>{error=Error('Durable project commit timed out.');try{tx.abort();}catch{}},this.timeoutMs);
   tx.oncomplete=()=>{clearTimeout(timer);resolve();};tx.onabort=tx.onerror=()=>{clearTimeout(timer);reject(error??tx.error??Error('Durable project commit did not complete.'));};
   if(tx.durability!=='strict'){error=Error('Strict durable project commits are unavailable.');tx.abort();return;}
   const store=tx.objectStore('state'),request=store.get('snapshot'),count=store.count('snapshot');let got=false,counted=false,published=false;
   const publish=()=>{
    if(!got||!counted||published)return;published=true;
    if(!allowed()){error=Error('Journal writer was retired before publication.');tx.abort();return;}
    if(JSON.stringify([count.result===1,request.result??null])!==before){error=Error('Journal changed before commit. Saved records were kept.');tx.abort();return;}
    try{store.put(next,'snapshot');}catch(caught){error=caught;tx.abort();}
   };
   request.onsuccess=()=>{got=true;publish();};count.onsuccess=()=>{counted=true;publish();};
  });}finally{db.close();}
  const checked=await this.snapshot();if(JSON.stringify(checked)!==JSON.stringify(next))fail('Journal changed before verification. Saved records were kept.');
  return {...checked,durability:'strict',verified:true};
 }
}
