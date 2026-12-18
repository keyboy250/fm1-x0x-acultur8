// SPDX-License-Identifier: GPL-3.0-only
import {euclideanMask} from './euclidean-preview.mjs';
export const OP=Object.freeze({CAPS:0,PREVIEW:1,APPLY:2,RESULT:3});
export const STATUS=Object.freeze({OK:0,FRAME:1,SESSION:2,NO_SESSION:3,CONFLICT:4,EXPIRED:5,ID:6,ROUTE:7,BUFFER:8,MISSING:9,WAIT:10,DELIVERY:11});
const arity=[1,7,12,6];
export const uint=v=>Number.isInteger(v)&&v>=0&&v<=0xffffffff;
const int=(v,lo,hi)=>Number.isInteger(v)&&v>=lo&&v<=hi;
const need=(ok,message)=>{if(!ok)throw Error(message);};
export const equal=(a,b)=>JSON.stringify(a)===JSON.stringify(b);
export function crc32(bytes){let c=0xffffffff;for(const b of bytes){c^=b;for(let i=0;i<8;i++)c=(c>>>1)^(0xedb88320&-(c&1));}return (~c)>>>0;}
function put(out,v){need(uint(v),'Noncanonical word');for(let i=0;i<5;i++)out.push(Math.floor(v/2**(7*i))&127);}
function frame(op,words){const out=[1,op];words.forEach(v=>put(out,v));put(out,crc32(out));return Uint8Array.from(out);}
function parse(input,max,min){
 need(input instanceof Uint8Array,'Expected payload bytes');const bytes=Uint8Array.from(input);need(bytes.length>=min&&bytes.length<=max&&(bytes.length-2)%5===0,'Invalid payload length');need(bytes[0]===1&&Array.from(bytes).every(v=>v<128),'Invalid payload version or high bit');
 const words=[];for(let at=2;at<bytes.length;at+=5){need(bytes[at+4]<=15,'Noncanonical high word nibble');let value=0;for(let b=0;b<5;b++)value+=bytes[at+b]*2**(7*b);words.push(value);}
 need(words.pop()===crc32(bytes.subarray(0,-5)),'Payload CRC mismatch');return {tag:bytes[1],words};
}
export function bootWords(boot){need(Array.isArray(boot)&&boot.length===4&&Array.from(boot).every(uint)&&boot.some(v=>v!==0),'Expected nonzero four-word boot identity');return boot.slice();}
export function recipeCopy(q){
 need(q&&typeof q==='object','Expected recipe');const r={pattern:q.pattern,block:q.block??255,lane:q.lane,steps:q.steps,hits:q.hits,rotation:q.rotation??0};
 need(int(r.pattern,0,31)&&(int(r.block,0,191)||r.block===255)&&int(r.lane,0,24)&&int(r.steps,1,64)&&int(r.hits,0,r.steps)&&int(r.rotation,0,r.steps-1),'Invalid Euclidean recipe');return Object.freeze(r);
}
export function packRecipe(input){const q=recipeCopy(input);return q.pattern+q.lane*2**5+q.hits*2**10+q.rotation*2**17+q.block*2**23;}
export function unpackRecipe(packed,steps){need(uint(packed)&&packed<0x80000000,'Reserved recipe bit');return recipeCopy({pattern:packed&31,lane:(packed>>>5)&31,hits:(packed>>>10)&127,rotation:(packed>>>17)&63,block:(packed>>>23)&255,steps});}
export function encodeRequest(op,{id,boot,recipe,witness,target}={}){
 need(int(op,0,3)&&uint(id)&&id!==0,'Invalid operation or ID');let words;
 if(op===OP.CAPS)words=[id];else{words=[...bootWords(boot),id];if(op===OP.RESULT){need(uint(target)&&target!==0,'Invalid result target');words.push(target);}else{const q=recipeCopy(recipe);words.push(packRecipe(q),q.steps);if(op===OP.APPLY){need(Array.isArray(witness)&&witness.length===5&&Array.from(witness).every(uint),'Invalid witness');words.push(...witness);}}}
 return frame(op,words);
}
export function decodeRequest(bytes){const r=parse(bytes,67,12);need(int(r.tag,0,3)&&r.words.length===arity[r.tag],'Invalid request shape');return {op:r.tag,words:r.words};}
// Test tools may use this to corrupt semantic fields while retaining valid framing.
export function encodeReply(op,{boot,id,code=0,data=[]}){need(int(op,0,3)&&uint(id)&&int(code,0,11)&&Array.isArray(data)&&Array.from(data).every(uint)&&data.length<=13,'Invalid reply fields');return frame(64|op,[...bootWords(boot),id,code,...data]);}
export function decodeReply(bytes){
 const r=parse(bytes,102,37),op=r.tag-64;need(int(op,0,3)&&r.words.length>=6,'Invalid reply tag');const [b0,b1,b2,b3,id,code,...data]=r.words;need(uint(id)&&id!==0&&int(code,0,11),'Invalid reply header');
 if(code!==0)need(data.length===((op===OP.RESULT&&(code===STATUS.EXPIRED||code===STATUS.MISSING))?1:0),'Invalid error reply shape');
 else if(op===OP.CAPS)need(data.length===8,'Invalid capabilities reply');
 else if(op===OP.RESULT)need(data.length>=2&&uint(data[0])&&data[0]!==0,'Invalid result reply');
 else need(data.length===1||data.length===12,'Invalid native reply shape');
 return {op,boot:[b0,b1,b2,b3],id,code,data};
}
const wordsOf=bits=>{const out=[0,0];bits.forEach((v,i)=>{if(v)out[i>>>5]=(out[i>>>5]|(1<<(i&31)))>>>0;});return out;};
const pop=v=>{let n=0;for(v>>>=0;v;v=(v&(v-1))>>>0)n++;return n;};
export function nativeState(body,input){
 const recipe=recipeCopy(input);need(Array.isArray(body)&&Array.from(body).every(uint),'Invalid native body');const rc=body[0]|0;
 if(rc!==0){need(int(rc,-8,-1)&&body.length===1,'Invalid native refusal');return {rc};}
 need(body.length===12,'Incomplete native state');const a=body[1],b=body[2],version=a&255,length=(a>>>8)&255,hits=(a>>>16)&255,changed=a>>>24,locked=b&255,ties=(b>>>8)&255,exact=(b>>>16)&255;
 need(version===1&&length===recipe.steps&&(b>>>24)===0&&int(hits,0,length)&&int(changed,0,length)&&int(locked,0,length)&&int(ties,0,length)&&exact<=1&&changed+locked+ties<=length,'Noncanonical native state');
 need((recipe.lane>=22&&recipe.lane<24)||ties===0,'Tie count on a nonsynth lane');
 const requested=body.slice(3,5),effective=body.slice(5,7),witness=body.slice(7,12);need(witness[4]===packRecipe(recipe),'Reply recipe witness mismatch');
 need(equal(requested,wordsOf(euclideanMask(recipe.steps,recipe.hits,recipe.rotation))),'Wrong requested rhythm');
 for(let i=length;i<64;i++)need(((effective[i>>>5]>>>(i&31))&1)===0,'Effective bits outside cycle');
 need(pop(effective[0])+pop(effective[1])===hits,'Effective hit-count mismatch');if(exact)need(equal(requested,effective),'Exact result has differing masks');
 return {rc,version,length,hits,changed,locked,ties,exact:!!exact,requested,effective,witness};
}
