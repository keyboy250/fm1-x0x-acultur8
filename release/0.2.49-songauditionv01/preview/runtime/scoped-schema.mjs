// SPDX-License-Identifier: GPL-3.0-only
const uint=x=>Number.isInteger(x)&&x>=0&&x<=0xffffffff;
const words=(w,n)=>Array.isArray(w)&&w.length===n&&w.every(uint);
const same=(a,b)=>[0,3,4,8].every(i=>a[i]===b[i]);
export function decode(data){
 if(!uint(data?.generation)||!Array.isArray(data.chunks)||data.chunks.length!==15)return null;
 const raw=new Uint8Array(712),view=new DataView(raw.buffer);let offset=0,first;
 for(let i=0;i<15;i++){
  const w=data.chunks[i],n=Math.min(12,178-i*12);
  if(!words(w,11+n)||w[5]!==1||w[6]!==0x314b4c53||w[7]!==i||!w[8]||w[9]!==712||w[10]!==n)return null;
  if(first&&!same(first,w))return null;first??=w;
  for(const v of w.slice(11)){view.setUint32(offset,v,true);offset+=4;}
 }
 const s=data.status;
 if(!words(s,18)||!same(first,s)||s[5]!==1||s[6]!==0x31524b4c||s[7]>=64||s[10]>=32||(s[11]>191&&s[11]!==255)||s[13]!==Number((s[7]>>1)===s[10])||(!s[13]&&s[12])||s[14]>3||(s[15]>31&&s[15]!==255)||(s[15]===255&&s[14])||s[16]>1||s[17]>31)return null;
 if(view.getUint32(0,true)!==0x314b4c53||view.getUint16(4,true)!==1||view.getUint16(6,true)!==712||raw[8]>1||raw.slice(9,16).some(Boolean)||(raw[196]&248)||raw.slice(709).some(Boolean))return null;
 const nodes=Array.from({length:481},(_,n)=>{let v=0;for(let i=0;i<3;i++)v|=((raw[16+((n*3+i)>>3)]>>((n*3+i)&7))&1)<<i;return v;});
 if(nodes.some((v,n)=>n>=353&&!!(v&((n-353)%2?1:2))))return null;
 const steps=Array.from({length:64},(_,slot)=>Array.from({length:64},(_,i)=>!!(raw[197+slot*8+(i>>3)]&(1<<(i&7)))));
 return {generation:data.generation,revision:first[0],lockRevision:first[8],keyScale:raw[8],raw,nodes,steps,status:{slot:s[7],seed:s[9],activePattern:s[10],activeBlock:s[11],rng:s[12],rngMatches:!!s[13],result:s[14],origin:s[15],playing:!!s[16],pending:s[17]}};
}
export function nodeIndex(scope,pattern,bass,block){
 if(![scope,pattern,bass,block].every(Number.isInteger)||scope<0||scope>6||pattern<0||pattern>31||bass<0||bass>1||block<0||block>191)return null;
 const slot=pattern*2+bass;return [0,1+block,193+pattern,225+slot,289+slot,353+slot*2,354+slot*2][scope];
}
export function effective(table,pattern,bass,block){
 const slot=pattern*2+bass;let fields=0;
 for(const i of [0,1+block,193+pattern,225+slot,289+slot])fields|=table.nodes[i];
 fields|=(table.nodes[353+slot*2]&5?1:0)|(table.nodes[354+slot*2]&6?2:0);
 return {fields,seed:!!(fields&6),whole:!!(fields&4),notes:table.steps[slot].map(x=>!!(fields&5)||x)};
}
