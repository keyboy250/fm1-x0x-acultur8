// SPDX-License-Identifier: GPL-3.0-only
// Pure packet codec. Does not open MIDI ports, transmit, retry, Save or install.
import {EDITOR_HEADER,FOLLOW_COMMAND} from './native-command-ids.mjs';
export const FOLLOW_FIRMWARE=9000245;
const ns=[...EDITOR_HEADER,FOLLOW_COMMAND];
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
export function crc32(bytes){let c=0xffffffff;for(const b of bytes){c^=b;for(let i=0;i<8;i++)c=(c>>>1)^((c&1)?0xedb88320:0);}return (~c)>>>0;}
const word=n=>{if(!uint(n))throw Error('Invalid uint32');return Array.from({length:5},(_,i)=>(n>>>(7*i))&127);};
const read=(a,i)=>{if(a[i+4]>15)throw Error('Overflow word');let v=0;for(let k=0;k<5;k++)v|=a[i+k]<<(k*7);return v>>>0;};
const token=t=>{if(!Number.isInteger(t)||t<1||t>127)throw Error('Invalid token');return t;};
export function followQuery(t){return Uint8Array.from([240,...ns,1,token(t),0,247]);}
export function followApply(t,s,role){
 if(!s||s.status!==0||s.firmware!==FOLLOW_FIRMWARE||!uint(s.route)||!s.route||![0,3].includes(role))throw Error('Fresh supported USB readback required');
 if(s.master||s.playing||s.transportPending||s.queueWords||s.pending||(s.flags&1))throw Error('Stop playback, MASTER down, settle controls first');
 const a=[1,token(t),1,role,s.role|(s.source<<2),...word(s.generation),...word(s.epoch),...word(s.firmware),...word(s.route)];
 return Uint8Array.from([240,...ns,...a,...word(crc32([...ns,...a])),247]);
}
export function decodeFollow(frame,expectedToken,expectedOp){
 const b=Array.from(frame);if(b.length!==106||b[0]!==240||b.at(-1)!==247||ns.some((v,i)=>b[i+1]!==v)||b.slice(1,-1).some(v=>v>127||v<0))throw Error('Malformed Follow reply');
 const a=b.slice(5,-1);if(a[0]!==1||a[1]!==token(expectedToken)||a[2]!==expectedOp||a[3]>3||a[4]!==18||read(a,95)!==crc32(b.slice(1,-6)))throw Error('Uncorrelated or corrupt Follow reply');
 const w=Array.from({length:18},(_,i)=>read(a,5+i*5));
 if(w[0]!==0x10001||w[2]>3||w[3]>2||w[4]>4)throw Error('Invalid clock readback');
 const [protocol,generation,role,source,state,tickLo,tickHi,ageSamples,flags,pending,firmware,epoch,master,playing,transportPending,queueWords,route,acceptedGeneration]=w;
 return {status:a[3],protocol,generation,role,source,state,tickLo,tickHi,ageSamples,flags,pending,firmware,epoch,master,playing,transportPending,queueWords,route,acceptedGeneration};
}
