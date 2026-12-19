// SPDX-License-Identifier: GPL-3.0-only
// Read-only composition data. Playback read scope never authorizes mutation.
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
export function compositionViewsMessage(p,m){
 if(m.type!=='composition-view-command')return false;
 const reply={type:'composition-view-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1,readOnly:true};
 if(m.audio!==undefined&&m.audio!==0&&m.audio!==1){p.port.postMessage(reply);return true;}
 if(m.abi!==1||!uint(m.request)||!m.request||!uint(m.mask)||m.mask<1||m.mask>31||!uint(m.pattern)||m.pattern>=32||!uint(m.block)||(m.block!==255&&m.block>=192)){p.port.postMessage(reply);return true;}
 if(m.generation!==p.loadGeneration||p.loading||p.editOwner!==null)reply.result=-3;
 else if(!p.ex?.web_composition_snapshot_batch)reply.result=-2;
 else{
  const ex=p.ex,ptr=ex.web_composition_snapshot_batch(m.mask,m.pattern,m.block);
  if(!ptr)reply.result=-3;
  else{
   const pointers=Array.from(new Uint32Array(ex.memory.buffer,ptr,5)),rows=Array(5).fill(null);let context=null,valid=true;
   for(let domain=0;domain<5;domain++){
    if(!(m.mask&(1<<domain)))continue;
    const row=pointers[domain];if(!row){valid=false;break;}
    let length=[2070,181,155,155,10][domain];
    if(domain===4){const header=new Uint32Array(ex.memory.buffer,row,10);if(header[5]>192){valid=false;break;}length+=2*header[5];}
    const words=Array.from(new Uint32Array(ex.memory.buffer,row,length));if(words[0]!==1){valid=false;break;}
    const meta=domain===0?words.slice(3,7):words.slice(1,5);
    if(context&&meta.some((v,i)=>v!==context[i])){valid=false;break;}
    context=meta;rows[domain]=words;
   }
   if(valid){
    reply.result=0;reply.rows=rows;reply.context=context;reply.mask=m.mask;reply.pattern=m.pattern;reply.block=m.block;
    if(m.audio===1){
     if(typeof ex.web_drum_audio_value!=='function'||typeof ex.web_strip_audio_value!=='function'){reply.result=-2;delete reply.rows;}
     else{
      if(rows[1])reply.drumAudio=Array.from({length:44},(_,i)=>{const lane=Math.floor(i/2),index=rows[1][5+lane*8+2+i%2];return index===255?255:ex.web_drum_audio_value(lane,index);});
      if(rows[2])reply.stripAudio=Array.from({length:150},(_,i)=>ex.web_strip_audio_value(Math.floor(i/6),i%6));
     }
    }
   }
   else reply.result=-3;
  }
 }
 p.port.postMessage(reply);return true;
}
