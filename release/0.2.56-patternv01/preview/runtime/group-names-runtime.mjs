// SPDX-License-Identifier: GPL-3.0-only
export function groupNamesSnapshot(processor,performance){
 const ex=processor.ex;if(!ex?.web_group_names_snapshot)return null;
 const p=ex.web_group_names_snapshot();if(!p)return null;
 const words=new Uint32Array(ex.memory.buffer,p,14),bytes=new Uint8Array(ex.memory.buffer,p+16,40);
 if(words[0]!==1||words[1]!==0||!performance||words[2]!==performance.readback[7]||words[3]!==performance.readback[8])return null;
 if(![71,78,80,49,1,0,40,0].every((v,i)=>bytes[i]===v)||!bytes.subarray(8).every(v=>v>=32&&v<=126))return null;
 return {abi:1,generation:processor.loadGeneration,epoch:words[2],clock:words[3],names:Array.from({length:4},(_,g)=>String.fromCharCode(...bytes.subarray(8+g*8,16+g*8)))};
}
export function groupNameMessage(processor,m){
 if(m.type!=='group-name-command')return false;
 const u32=v=>Number.isInteger(v)&&v>=0&&v<=0xffffffff;
 const valid=m.abi===1&&['request','generation','epoch','clock'].every(k=>u32(m[k]))&&Number.isInteger(m.group)&&m.group>=0&&m.group<4&&typeof m.name==='string'&&m.name.length===8&&Array.from(m.name).every(c=>c.charCodeAt(0)>=32&&c.charCodeAt(0)<=126);
 let result=valid?-101:-100;
 if(valid){
  if(m.generation!==processor.loadGeneration)result=-104;
  else if(processor.loading||processor.editOwner!==null)result=-102;
  else if(processor.ex?.web_group_name_set){
   const word=start=>{let out=0;for(let i=0;i<4;i++)out|=m.name.charCodeAt(start+i)<<(8*i);return out>>>0;};
   const p=processor.ex.web_group_name_set(1,m.group,word(0),word(4),m.epoch,m.clock);
   result=new DataView(processor.ex.memory.buffer,p,16).getInt32(4,true);
  }
 }
 processor.port.postMessage({type:'group-name-reply',request:m.request,pageRequest:m.pageRequest,generation:processor.loadGeneration,result});return true;
}
