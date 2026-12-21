// SPDX-License-Identifier: GPL-3.0-only
import {copySlot,SLOT_COUNT} from './user-slot-data.mjs';
import {ManualProtectionClient} from './manual-protection-client.mjs';
export class UserSlotClient{
 constructor(session){this.session=session;this.identity=new ManualProtectionClient(session);}
 async replace(k,value){
  if(!Number.isInteger(k)||k<0||k>=SLOT_COUNT)throw Error('Invalid sample slot.');const sample=copySlot(value),identity=this.identity.identity();
  const reply=await this.session.request('slot-command',{abi:1,op:'replace',k,sample});this.identity.current(identity);
  if(reply.result!==0)throw Error(reply.message??('Sample transfer refused ('+reply.result+'). Stop playback and release controls.'));
  const w=reply.words;if(!Array.isArray(w)||w.length!==56||!w.every(n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff)||w[0]!==1||w[1]!==k||w[2]!==sample?.zones.length&&!(sample===null&&w[2]===0))throw Error('Sample receipt is incomplete.');
  let name='';for(let i=0;i<8;i++){const c=(w[5+Math.floor(i/4)]>>>(i%4*8))&255;if(c)name+=String.fromCharCode(c);}
  if(name!==(sample?.name??'')||sample?.zones.some((z,i)=>w[8+i*3]!==z.pcm.length||w[9+i*3]!==z.rate))throw Error('Sample receipt does not match reviewed audio.');
  return {generation:identity.generation,words:w.slice(),sample};
 }
}
