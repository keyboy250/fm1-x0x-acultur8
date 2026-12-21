// SPDX-License-Identifier: GPL-3.0-only
export const fields=[
 {label:'Pad limits',min:0,max:1,choices:['Off','On'],default:0},
 {label:'Lowest MIDI note',min:0,max:127,default:0},
 {label:'Highest MIDI note',min:0,max:127,default:127},
 {label:'Maximum notes',min:1,max:3,default:3},
 {label:'Voice policy',min:0,max:2,choices:['Root first','Root, then closest','Root, then seeded'],default:0},
 {label:'Generated-setting locks',min:0,max:63,default:0},
 {label:'Seed',min:0,max:0xffffffff,default:1}
];
export const lockNames=['Enable','Lowest note','Highest note','Maximum notes','Policy','Seed'];
export function valid(index,value){const f=fields[index];return !!f&&Number.isInteger(value)&&value>=f.min&&value<=f.max;}
export function noteName(n){return `${['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'][n%12]}${Math.floor(n/12)-1}`;}
export function decode(data){
 const w=data?.words;
 if(!Number.isInteger(data?.generation)||data.generation<0||data.generation>0xffffffff||!Array.isArray(w)||w.length!==21||w.some(v=>!Number.isInteger(v)||v<0||v>0xffffffff)||w[5]!==1||w[6]!==0x3143504e)return null;
 const values=w.slice(7,14),notes=w.slice(14,17),channel=w[17],status=w[18],playing=w[19],count=w[20];
 if(!values.every((v,i)=>valid(i,v))||values[1]>values[2]||notes.some(n=>n>127&&n!==255)||(channel>15&&channel!==255)||status>255||(status&63)>6||playing>1)return null;
 if(channel===255&&notes.some(n=>n!==255))return null;
 if(count!==(channel<16?notes.filter(n=>n<128).length:0))return null;
 return {generation:data.generation,values,notes,channel,status,playing:!!playing,count,cleanupPending:!!(status&64),armed:!!(status&128),reason:status&63};
}
