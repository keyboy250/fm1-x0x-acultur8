import {captureSettings} from './settings-readback.mjs?v=standalone253-8619edea';
export function settingsReader(ex){return (page,index)=>{const ptr=ex.web_generation_snapshot(0,page,index);if(!ptr)throw Error('Read refused: stop playback and release controls/edit owners first.');const n=new Uint32Array(ex.memory.buffer,ptr,1)[0];if(n<5||n>24)throw Error('Invalid settings page');return Array.from(new Uint32Array(ex.memory.buffer,ptr+4,n));};}
export async function cacheSettingsCheckpoint(p){
 p.settingsCheckpoint=null;const ex=p.ex,generation=p.loadGeneration;
 try{const d=await captureSettings(settingsReader(ex));if(p.ex===ex&&p.loadGeneration===generation&&d.meta[13]===1&&d.meta[23]===0&&d.meta[12]===d.meta[14])p.settingsCheckpoint=d;}catch{}
}
export async function settingsReadbackMessage(p,m){
 const r={type:'settings-readback-reply',request:m.request,pageRequest:m.pageRequest,generation:p.loadGeneration,result:-1};
 if(m.abi!==1||!Number.isInteger(m.request)||m.request<1||!['read','checkpoint'].includes(m.op)){p.port.postMessage(r);return;}
 if(m.generation!==p.loadGeneration||m.session!==p.loadGeneration||p.loading||p.editOwner!==null||p.compositionManualReview){r.result=-3;p.port.postMessage(r);return;}
 const ex=p.ex,generation=p.loadGeneration;
 try{
  const dump=await captureSettings(settingsReader(ex));
  if(p.ex!==ex||p.loadGeneration!==generation||p.loading)throw Error('Engine session changed; discard capture');
  if(dump.meta[13]===1&&dump.meta[23]===0&&dump.meta[12]===dump.meta[14]&&(!p.settingsCheckpoint||p.settingsCheckpoint.meta[12]!==dump.meta[12]))p.settingsCheckpoint=dump;
  if(m.op==='checkpoint'){
   if(!p.settingsCheckpoint||p.settingsCheckpoint.meta[14]!==dump.meta[12])throw Error('No matching checkpoint cached. Import a checkpoint dump or open the saved project in a separate emulator session.');
   r.dump=p.settingsCheckpoint;
  }else r.dump=dump;
  r.result=0;
 }catch(e){r.message=String(e.message||e);}
 p.port.postMessage(r);
}
