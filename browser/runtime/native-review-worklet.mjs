// SPDX-License-Identifier: GPL-3.0-only
import {retireComposition} from './boot-input.mjs';
export function openNativeReview(processor){const ex=processor.ex;if(ex?.web_review_route&&ex.web_review_route(1,processor.loadGeneration,1)!==0)throw Error('Native review route could not open');}
export function nativeReviewMessage(processor,m){
 if(m.type!=='native-review-command'&&m.type!=='native-review-schema')return false;
 const reply={type:m.type==='native-review-schema'?'native-review-schema-reply':'native-review-reply',id:m.id,pageRequest:m.pageRequest,generation:processor.loadGeneration,result:-1};
 const u32=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
 if(!u32(m.id)||!m.id||m.abi!==1){processor.port.postMessage(reply);return true;}
 if(!u32(m.generation)||m.generation!==processor.loadGeneration||processor.loading||processor.editOwner!==null){reply.result=-3;processor.port.postMessage(reply);return true;}
 const ex=processor.ex;if(!ex?.web_review_request){reply.result=-2;processor.port.postMessage(reply);return true;}
 if(m.type==='native-review-schema'){
  const words=Array.from(new Uint32Array(ex.memory.buffer,ex.web_review_schema(),32));
  if(words[0]!==1||words[1]!==28||words[2]!==7||words[3]!==6)throw Error('Unknown native review schema');
  reply.result=0;reply.fields=words.slice(4).map((word,index)=>{const ptr=ex.web_review_label(index);if(!ptr)throw Error('Missing native review label');const data=new Uint8Array(ex.memory.buffer,ptr,64);let name='';for(const byte of data){if(!byte)break;name+=String.fromCharCode(byte);}return {name,max:word&65535,value:word>>>16};});
 }else{
  const fields=['kind','op','request','token','sequence','slot','word','offset'];
  if(fields.every(k=>u32(m[k]))){
   const ptr=ex.web_review_request(1,...fields.map(k=>m[k]),processor.loadGeneration),view=new DataView(ex.memory.buffer,ptr,68*4),w=Array.from(new Uint32Array(ex.memory.buffer,ptr,68));
   if(w[0]!==0x57435231||w[1]!==1||w[2]!==m.kind||(m.kind>=3&&w[10]>6))throw Error('Invalid native review reply');
   Object.assign(reply,{result:w[3]|0,kind:w[2],route:w[4],token:w[5],sequence:w[6],state:w[7],planning:w[8]|0,total:w[9],returned:w[10],next:w[11],stageWord:w[29],stageRequest:w[30],error:w[12]===0x43584501?{tag:w[12],status:w[13]|0,stage:w[14],detail:w[15]}:null,summary:{seed:w[16],decisions:w[17],fields:w[18],protected:w[19],skipped:w[20],conflicts:w[21],unavailable:w[22],rows:w[23],steps:w[24],protectedRows:w[25],skippedRows:w[26],localFields:w[27],sharedFields:w[28]},rows:[]});
   if(m.kind===2){reply.diagnostics=w[10];reply.returned=0;}
   reply.detailSuppressed=!!(w[31]&1);
   if(reply.result===0&&(m.kind===3||m.kind===4))for(let i=0;i<w[10];i++){
    const at=128+i*(m.kind===3?24:16);
    reply.rows.push(m.kind===3?{before:view.getUint32(at,true),after:view.getUint32(at+4,true),lanes:view.getUint32(at+8,true),record:view.getUint16(at+12,true),pattern:view.getUint16(at+14,true),block:view.getUint16(at+16,true),step:view.getUint16(at+18,true),kind:view.getUint8(at+20),field:view.getUint8(at+21),valueKind:view.getUint8(at+22)}:{control:view.getUint32(at,true),detail:view.getUint32(at+4,true),domain:view.getUint16(at+8,true),reason:view.getUint16(at+10,true),pattern:view.getUint16(at+12,true),block:view.getUint16(at+14,true)});
   }
  }
 }
 if(reply.result===0&&m.type==='native-review-command'&&((m.kind===1&&m.op<=3)||(m.kind===2&&m.op<=1)))retireComposition(processor);
 processor.port.postMessage(reply);return true;
}
