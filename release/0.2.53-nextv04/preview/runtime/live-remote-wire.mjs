// SPDX-License-Identifier: GPL-3.0-only
export const OP=Object.freeze({CAPS:0,PREVIEW:1,ARM:2,CANCEL:3,STATUS:4,RESULT:5});
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
const need=(v,s)=>{if(!v)throw Error(s);};
const nonzero=n=>uint(n)&&n!==0;
export function bootCopy(v){need(Array.isArray(v)&&v.length===4&&Array.from(v).every(uint)&&v.some(Boolean),'Invalid boot identity');return v.slice();}
export function crc(bytes){let n=0xffffffff;for(const b of bytes){n^=b;for(let i=0;i<8;i++)n=(n>>>1)^((n&1)?0xedb88320:0);}return (n^0xffffffff)>>>0;}
const word=n=>Array.from({length:5},(_,i)=>(n>>>(7*i))&127);
export function readWord(bytes,at){need(at>=0&&at+5<=bytes.length,'Word extent');let v=0;for(let i=0;i<5;i++){need(bytes[at+i]<128&&(i!==4||bytes[at+i]<16),'Noncanonical word');v|=bytes[at+i]<<(7*i);}return v>>>0;}
export function request(op,{id,boot,ticket=0,unit=0,recipe}={}){
 need(Number.isInteger(op)&&op>=0&&op<=5&&nonzero(id),'Invalid operation or ID');
 let words=op===0?[id]:[...bootCopy(boot),id];
 if(op===OP.PREVIEW){
  need(recipe&&uint(recipe.pattern)&&recipe.pattern<32&&uint(recipe.block)&&(recipe.block<192||recipe.block===255)&&Array.isArray(recipe.lanes)&&recipe.lanes.length>0&&recipe.lanes.length<=24,'Invalid recipe');
  const b=new Uint8Array(104);b.set([1,recipe.pattern,recipe.block,recipe.lanes.length]);let previous=-1;
  for(let i=0;i<recipe.lanes.length;i++){const lane=recipe.lanes[i];need(lane&&uint(lane.lane)&&lane.lane>previous&&lane.lane<24&&uint(lane.steps)&&lane.steps>0&&lane.steps<=64&&uint(lane.hits)&&lane.hits<=lane.steps&&uint(lane.rotation)&&lane.rotation<lane.steps,'Invalid sorted lane recipe');b.set([lane.lane,lane.steps,lane.hits,lane.rotation],4+i*4);previous=lane.lane;}
  const view=new DataView(b.buffer);for(let i=0;i<26;i++)words.push(view.getUint32(i*4,true));
 }else if(op!==0){need(uint(ticket)&&(op===OP.STATUS||ticket!==0),'Invalid ticket or Result target ID');words.push(ticket);if(op===OP.ARM){need(unit===24||unit===96,'Invalid boundary');words.push(unit);}}
 const out=[4,op];for(const n of words)out.push(...word(n));out.push(...word(crc(out)));return Uint8Array.from(out);
}
export function reply(input,{op,id,boot}={}){
 need(input instanceof Uint8Array&&input.length>=37&&input.length<=172&&(input.length-37)%5===0,'Reply extent');const b=input.slice();
 need(Array.from(b).every(v=>v<128)&&b[0]===4&&b[1]===(64|op),'Reply version/operation');
 need(readWord(b,b.length-5)===crc(b.slice(0,-5)),'Reply CRC');
 const identity=Array.from({length:4},(_,i)=>readWord(b,2+5*i));need(JSON.stringify(identity)===JSON.stringify(bootCopy(boot))&&readWord(b,22)===id,'Reply identity/correlation');
 const code=readWord(b,27),data=Array.from({length:(b.length-37)/5},(_,i)=>readWord(b,32+5*i));need(code<=11,'Unknown native envelope status');
 if(code===0){
  if(op===OP.CAPS)need(data.length===14&&data[0]===4&&data[12]===162&&data[13]===172,'Capabilities extent/version');
  else if(op===OP.STATUS)need((data.length===27&&(data[0]===0||data[0]===1))||(data.length===1&&data[0]!==0&&data[0]!==1),'Status extent');
  else need(data.length===3,'Receipt extent');
 }else need(data.length===0,'Error payload must be empty');
 return Object.freeze({op,id,boot:Object.freeze(identity),code,data:Object.freeze(data)});
}
