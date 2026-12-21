// SPDX-License-Identifier: GPL-3.0-only
// Read-only capture of the known Euclidean state/snapshot key, never a DB repair,
// engine command or complete backup of unknown future object stores.
import {journalDatabaseName} from './project-journal.mjs';
import {IMAGE_KEY} from './project-image.mjs';
export const SALVAGE_MAX_BYTES=16*1024*1024;
const allowed=new Set([IMAGE_KEY+':euclidean-apply-v1',IMAGE_KEY+':euclidean-group-apply-v1',IMAGE_KEY+':euclidean-live-control-v1']);
const fail=m=>{throw Error(m);};
const digest=async text=>Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',new TextEncoder().encode(text))),v=>v.toString(16).padStart(2,'0')).join('');
export async function encodeRecoverySnapshot(value){
 const nodes=[],seen=new Map();let bytes=0,entries=0;
 const budget=n=>{bytes+=n;if(bytes>SALVAGE_MAX_BYTES)fail('Recovery snapshot exceeds export bounds. Original storage was kept.');};
 const text=s=>{budget(s.length*2);return s;};
 const props=async (object,depth)=>{const out=[];for(const key of Object.keys(object)){if(++entries>100000)fail('Recovery snapshot has too many fields. Original storage was kept.');const d=Object.getOwnPropertyDescriptor(object,key);if(!d||!('value' in d))fail('Recovery snapshot contains an unsupported accessor.');out.push([text(key),await encode(d.value,depth+1)]);}return out;};
 const base64=buffer=>{const a=new Uint8Array(buffer);budget(a.byteLength);let out='';for(let i=0;i<a.length;i+=8192)out+=String.fromCharCode(...a.subarray(i,i+8192));return btoa(out);};
 async function encode(v,depth=0){
  if(depth>128)fail('Recovery snapshot nesting exceeds export bounds.');
  if(v===null)return ['null'];if(v===undefined)return ['undefined'];
  if(typeof v==='string')return ['string',text(v)];if(typeof v==='boolean')return ['boolean',v];
  if(typeof v==='number')return ['number',Object.is(v,-0)?'-0':String(v)];if(typeof v==='bigint')return ['bigint',text(String(v))];
  if(typeof v!=='object')fail('Recovery snapshot contains an unsupported value. Original storage was kept.');
  if(seen.has(v))return ['ref',seen.get(v)];if(nodes.length>=8192)fail('Recovery snapshot has too many objects. Original storage was kept.');
  const id=nodes.length;seen.set(v,id);nodes.push(null);let node;budget(32);
  if(Array.isArray(v))node={type:'array',length:v.length,entries:await props(v,depth)};
  else if(v instanceof ArrayBuffer)node={type:'array-buffer',bytes:base64(v)};
  else if(ArrayBuffer.isView(v))node={type:'buffer-view',name:Object.prototype.toString.call(v).slice(8,-1),buffer:await encode(v.buffer,depth+1),byteOffset:v.byteOffset,byteLength:v.byteLength};
  else if(v instanceof Date)node={type:'date',milliseconds:String(Date.prototype.getTime.call(v))};
  else if(v instanceof RegExp)node={type:'regexp',source:text(v.source),flags:v.flags,lastIndex:v.lastIndex};
  else if(v instanceof Map){const values=[];for(const [k,x] of v){if(++entries>100000)fail('Recovery snapshot has too many entries.');values.push([await encode(k,depth+1),await encode(x,depth+1)]);}node={type:'map',entries:values};}
  else if(v instanceof Set){const values=[];for(const x of v){if(++entries>100000)fail('Recovery snapshot has too many entries.');values.push(await encode(x,depth+1));}node={type:'set',values};}
  else if(typeof Blob!=='undefined'&&v instanceof Blob){if(v.size>SALVAGE_MAX_BYTES)fail('Recovery blob exceeds export bounds.');node={type:typeof File!=='undefined'&&v instanceof File?'file':'blob',mime:text(v.type),bytes:base64(await v.arrayBuffer())};if(node.type==='file'){node.name=text(v.name);node.lastModified=v.lastModified;}}
  else if(Object.getPrototypeOf(v)===Object.prototype||Object.getPrototypeOf(v)===null)node={type:'object',nullPrototype:Object.getPrototypeOf(v)===null,entries:await props(v,depth)};
  else fail('Recovery snapshot contains an unsupported object type. Original storage was kept.');
  nodes[id]=node;return ['ref',id];
 }
 const root=await encode(value),result={format:'ac8-structured-snapshot-v1',root,nodes};const json=JSON.stringify(result);if(new TextEncoder().encode(json).length>SALVAGE_MAX_BYTES)fail('Encoded recovery snapshot exceeds export bounds. Original storage was kept.');return result;
}
function deadline(promise,ms,message){return new Promise((resolve,reject)=>{const timer=setTimeout(()=>reject(Error(message)),ms);promise.then(v=>{clearTimeout(timer);resolve(v);},e=>{clearTimeout(timer);reject(e);});});}
export async function readRecoverySnapshot({namespace,indexedDB=globalThis.indexedDB,timeoutMs=5000}={}){
 if(!allowed.has(namespace)||!indexedDB||!Number.isFinite(timeoutMs)||timeoutMs<=0)fail('Unsupported recovery snapshot source.');
 const databaseName=journalDatabaseName(namespace),empty={namespace,databaseName,exists:false,databaseVersion:null,storeNames:[],snapshotPresent:false,raw:undefined};
 if(typeof indexedDB.databases==='function'){const list=await deadline(indexedDB.databases(),timeoutMs,'Listing recovery storage timed out.');if(!list.some(d=>d.name===databaseName))return empty;}
 const db=await new Promise((resolve,reject)=>{
  let settled=false,creationAborted=false;const timer=setTimeout(()=>finish(Error('Opening recovery snapshot timed out.')),timeoutMs);
  const finish=(error,value)=>{if(settled){value?.close();return;}settled=true;clearTimeout(timer);error?reject(error):resolve(value);};let request;
  try{request=indexedDB.open(databaseName);}catch(e){finish(e);return;}
  // Missing DB fallback: abort creation. Existing databases are opened without
  // specifying a version, so even a future schema is never upgraded/downgraded.
  request.onupgradeneeded=()=>{creationAborted=true;request.transaction.abort();};
  request.onsuccess=()=>finish(null,request.result);request.onerror=()=>creationAborted?finish(null,null):finish(request.error??Error('Recovery snapshot could not open.'));request.onblocked=()=>finish(Error('Recovery snapshot is blocked by another page.'));
 });
 if(!db)return empty;
 const info={namespace,databaseName,exists:true,databaseVersion:db.version,storeNames:Array.from(db.objectStoreNames),snapshotPresent:false,raw:undefined};let retired=false;db.onversionchange=()=>{retired=true;db.close();};
 try{
  if(!db.objectStoreNames.contains('state'))return info;
  return await new Promise((resolve,reject)=>{
   let tx,settled=false;const finish=(error)=>{if(settled)return;settled=true;clearTimeout(timer);error?reject(error):resolve(info);};
   const timer=setTimeout(()=>{finish(Error('Reading recovery snapshot timed out.'));try{tx?.abort();}catch{}},timeoutMs);
   try{tx=db.transaction('state','readonly');const store=tx.objectStore('state'),get=store.get('snapshot'),count=store.count('snapshot');get.onsuccess=()=>{info.raw=get.result;};count.onsuccess=()=>{info.snapshotPresent=count.result===1;};tx.oncomplete=()=>finish(retired?Error('Recovery storage changed version during capture. Retry export.'):null);tx.onabort=tx.onerror=()=>finish(tx.error??Error('Recovery snapshot read did not complete.'));}catch(e){finish(e);}
  });
 }finally{db.close();}
}
export async function captureRecoverySalvage({namespace,canonicalize,...options}){
 if(typeof canonicalize!=='function')fail('Recovery validator is required.');const capture=await readRecoverySnapshot({namespace,...options}),encodedSnapshot=capture.snapshotPresent?await encodeRecoverySnapshot(capture.raw):null;
 let compatiblePendingJSON=null,compatibilityError=null;const current=capture.raw&&typeof capture.raw==='object'?Object.getOwnPropertyDescriptor(capture.raw,'current'):null;
 if(current&&'value' in current&&typeof current.value==='string'){try{compatiblePendingJSON=canonicalize(current.value);}catch(e){compatibilityError=String(e.message);}}
 else compatibilityError='No compatible pending Apply at the captured snapshot key.';
 const {raw,...metadata}=capture,encoded=JSON.stringify(encodedSnapshot),compatibleHash=compatiblePendingJSON===null?null:await digest(compatiblePendingJSON);
 const result={version:1,kind:'ac8-euclidean-journal-salvage',capturedAt:new Date().toISOString(),captureScope:'Known state/snapshot key only; other keys and stores were not exported.',...metadata,encodedSnapshot,encodedSnapshotSha256:await digest(encoded),compatiblePendingJSON,compatiblePendingSha256:compatibleHash,compatibilityError,validationScope:'Compatible payload schema, CRC and recipe only. No engine exchange, repair, data deletion or Apply.'};
 const json=JSON.stringify(result,null,2);if(new TextEncoder().encode(json).length>SALVAGE_MAX_BYTES)fail('Recovery export exceeds bounds. Original storage was kept.');return result;
}
