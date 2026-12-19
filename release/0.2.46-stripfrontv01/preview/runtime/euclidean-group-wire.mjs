// SPDX-License-Identifier: GPL-3.0-only
import {crc32,uint,equal,bootWords,OP,STATUS} from './euclidean-wire.mjs';
export {uint,equal,bootWords,OP,STATUS};
export const GROUP_MAX_REQUEST=8072,GROUP_MAX_REPLY=77;
const need=(v,m)=>{if(!v)throw Error(m);};
const put=(out,v)=>{need(uint(v),'Invalid group word');for(let i=0;i<5;i++)out.push(Math.floor(v/2**(7*i))&127);};
const frame=(tag,words)=>{const out=[2,tag];words.forEach(v=>put(out,v));put(out,crc32(out));return Uint8Array.from(out);};
function parse(bytes,max,min){need(bytes instanceof Uint8Array&&bytes.length>=min&&bytes.length<=max&&(bytes.length-7)%5===0&&bytes[0]===2&&Array.from(bytes).every(v=>v<128),'Invalid group frame');const words=[];for(let at=2;at<bytes.length;at+=5){need(bytes[at+4]<=15,'Noncanonical group word');let v=0;for(let i=0;i<5;i++)v+=bytes[at+i]*2**(7*i);words.push(v);}need(words.pop()===crc32(bytes.subarray(0,-5)),'Group CRC mismatch');return {tag:bytes[1],words};}
export function recipeCopy(q){
 need(q&&uint(q.pattern)&&q.pattern<32&&uint(q.block)&&(q.block<192||q.block===255)&&uint(q.lanes)&&q.lanes>0&&q.lanes<0x2000000,'Invalid group scope');
 need(Array.isArray(q.witness)&&q.witness.length===4&&Array.from(q.witness).every(uint)&&Array.isArray(q.edits)&&q.edits.length<=1600,'Invalid group witness or edit count');
 let last=-1;for(const v of q.edits){need(uint(v)&&v<3200&&(q.lanes&(1<<(v>>>7)))&&(v>>>1)>last,'Group edits must be canonical, unique and within scope');last=v>>>1;}
 return Object.freeze({pattern:q.pattern,block:q.block,lanes:q.lanes,witness:Object.freeze(q.witness.slice()),edits:Object.freeze(q.edits.slice())});
}
export function encodeRequest(op,{id,boot,recipe,target}={}){
 need(uint(id)&&id!==0,'Invalid group ID');let words;
 if(op===OP.CAPS)words=[id];else if(op===OP.RESULT){need(uint(target)&&target!==0,'Invalid group result target');words=[...bootWords(boot),id,target];}
 else{need(op===OP.APPLY,'Unsupported group operation');const q=recipeCopy(recipe);words=[...bootWords(boot),id,q.pattern,q.block,q.lanes,...q.witness,q.edits.length,...q.edits];}
 return frame(op,words);
}
export function decodeRequest(bytes){const r=parse(bytes,GROUP_MAX_REQUEST,12),n=r.words.length;need(r.tag===0?n===1:r.tag===3?n===6:r.tag===2&&n>=13&&r.words[12]===n-13,'Invalid group request shape');return {op:r.tag,words:r.words};}
export function decodeReply(bytes){
 const r=parse(bytes,GROUP_MAX_REPLY,37),op=r.tag-64;need([0,2,3].includes(op)&&r.words.length>=6,'Invalid group reply tag');const [a,b,c,d,id,code,...data]=r.words;need(id!==0&&code<=11,'Invalid group reply header');
 need(code?data.length===(op===3&&(code===5||code===9)?1:0):data.length===(op===0?8:op===2?2:3),'Invalid group reply shape');
 return {op,boot:bootWords([a,b,c,d]),id,code,data};
}
export function nativeState(body,input){const q=recipeCopy(input);need(Array.isArray(body)&&body.length===2&&Array.from(body).every(uint),'Invalid group native body');const rc=body[0]|0;need(rc===0?body[1]===q.edits.length:rc>=-8&&rc<=-1&&body[1]===0,'Group result differs from reviewed transaction');return {rc,changed:body[1]};}
