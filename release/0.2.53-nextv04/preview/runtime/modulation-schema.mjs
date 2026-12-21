// SPDX-License-Identifier: GPL-3.0-only
// Private browser fields, separate from MIDI CC assignments.
const field=(label,min,max,choices=null,scale=1)=>({label,min,max,choices,scale});
export const fields=[field('Modulation',0,1,['Off','On'])];
for(let l=1;l<=2;l++)fields.push(
 field(`LFO ${l} wave`,0,2,['Sine','Triangle','Square']),
 field(`LFO ${l} free rate (Hz)`,20,20000,null,1000),
 field(`LFO ${l} clock`,0,8,['Free','⅛ beat','¼ beat','½ beat','1 beat','2 beats','4 beats','8 beats','16 beats']),
 field(`LFO ${l} note restart`,0,1,['Off','On']));
for(let r=1;r<=3;r++)fields.push(
 field(`Route ${r} source`,0,2,['LFO 1','LFO 2','Pattern envelope']),
 field(`Route ${r} destination`,0,6,['Pitch','Classic cutoff','Classic resonance','Classic envelope','PHASE shape','PHASE envelope','Level']),
 field(`Route ${r} depth`, -127,127));
fields.push(field('Pattern filter',0,1,['Off','On']),field('Filter mode',0,1,['Low-pass','Band-pass']),
 field('Pattern length',16,32,[16,32]),field('Cutoff (Hz)',30,10000),field('Resonance',0,127),
 field('Attack (ms)',1,2000),field('Decay (ms)',5,8000),field('Envelope depth (octaves)',0,6));
for(let n=1;n<=32;n++)fields.push(field(`Step ${n} strength`,0,127));
export function valid(index,value){const f=fields[index];return !!f&&Number.isInteger(value)&&value>=f.min&&value<=f.max&&(index!==20||value===16||value===32);}
export function decode(part,data){
 if(!data||!Array.isArray(data.blocks)||data.blocks.length!==5||!Array.isArray(data.status))return null;
 const status=data.status;if(status.length!==19||status.some(v=>!Number.isInteger(v)||v<0||v>0xffffffff)||status[5]!==1||status[6]!==0x31444f4d||status[7]!==part)return null;
 const values=[];
 for(let b=0;b<5;b++){
  const w=data.blocks[b];if(!Array.isArray(w)||w.length!==(b===4?21:23)||w.some(v=>!Number.isInteger(v)||v<0||v>0xffffffff)||w[5]!==1||w[6]!==0x31444f4d||w[7]!==part||w[8]!==b||w[9]!==status[8]||w[10]!==status[9])return null;
  values.push(...w.slice(11).map(v=>v|0));
 }
 if(values.length!==58||!values.every((v,i)=>valid(i,v))||status[10]>32||status[13]>32||status[14]>1||status[15]!==values[0]||status[16]>1||status[17]!==values[20]||status[18]>1)return null;
 return {values,accepted:status[8],initialized:status[9],cursor:status[10],playing:!!status[14],syncRunning:!!status[18]};
}
