// SPDX-License-Identifier: GPL-3.0-only
const el=id=>document.getElementById('project-recovery-'+id);
let store=null,busy=false,armed=null,forgetArmed=null;
function render(){
 if(!store)return;const selected=el('copy').value;
 try{
  const copies=store.backups();el('copy').replaceChildren(...copies.map(copy=>new Option(copy.label+(copy.valid?' · '+copy.bytes+' bytes':' · '+copy.error),copy.key)));
  if(copies.some(c=>c.key===selected))el('copy').value=selected;
  else el('copy').value=copies.find(c=>c.valid)?.key??copies[0]?.key??'';
  const chosen=copies.find(c=>c.key===el('copy').value),available=!!chosen?.valid,session=window.fm1Main?.session;
  el('copy').disabled=busy||!copies.length;el('export').disabled=busy||!available;
  el('raw').disabled=busy||!el('copy').value||!!chosen?.pageOnly;el('active-raw').disabled=busy;
  el('forget').disabled=!!store.readOnly||busy||!chosen?.pageOnly;el('forget').textContent=forgetArmed===el('copy').value?'Confirm removal of page copy':'Remove selected page recovery copy';
  el('restore').disabled=!!store.readOnly||busy||!available||!!store.pending||!!store.backupError||(!session&&!window.fm1CanValidateOffline)||!!session&&(session.loading||session.closed);
  el('restore').textContent=armed===el('copy').value?'Confirm restore of selected copy':'Restore selected saved copy';
  if(!copies.length)el('status').textContent='No recovery copies have been created yet.';
  else if(!available)el('status').textContent='Selected copy is unreadable. Its exact stored text can be exported for recovery; it cannot be restored.';
  else if(el('status').textContent.startsWith('Checking'))el('status').textContent='Choose a saved copy to export. Switch on a stopped emulator to restore; USER1 audio is separate.';
  el('storage-warning').textContent=store.readOnly?store.reason:store.backupError?'Saved storage cannot be read; page recovery copies remain available for export. '+store.backupError.message:'';
 }catch(error){el('status').textContent='Recovery list unavailable: '+error.message;el('storage-warning').textContent='Saved bytes were kept. Storage could not be read.';el('copy').replaceChildren();el('copy').value='';el('copy').disabled=true;el('export').disabled=el('restore').disabled=true;el('raw').disabled=el('forget').disabled=true;el('active-raw').disabled=false;}
}
function rawExport(key){
 try{const text=store.rawCopy(key),url=URL.createObjectURL(new Blob([text],{type:'application/json'})),link=document.createElement('a');link.href=url;link.download='fm1-browser-raw-recovery.json';document.body.append(link);link.click();link.remove();setTimeout(()=>URL.revokeObjectURL(url),60000);el('status').textContent='Raw recovery download requested. This preserves stored text for diagnosis; it is not an importable project or a USER1 audio backup.';}
 catch(error){el('status').textContent='Raw recovery export refused: '+error.message;}
}
el('raw').onclick=()=>rawExport(el('copy').value);el('active-raw').onclick=()=>rawExport();
el('copy').onchange=()=>{armed=forgetArmed=null;el('status').textContent=store.pageRecoveryKey(el('copy').value)?'Selected page recovery. Export before closing this page; USER1 audio is separate.':'Selected saved copy. USER1 sample audio is separate.';render();};
el('forget').onclick=()=>{
 const key=el('copy').value;if(store.readOnly||busy||!store.pageRecoveryKey(key))return;
 if(forgetArmed!==key){forgetArmed=key;el('status').textContent='Remove this page recovery copy? Export and verify your file first. Download delivery is not verified. Removing this copy cannot be undone.';render();return;}
 try{store.discardPageRecovery(key);forgetArmed=armed=null;el('status').textContent='Selected page copy removed. Other pending and saved copies were kept.';window.dispatchEvent(new Event('fm1-project-storage'));render();}
 catch(error){el('status').textContent=error.message;}
};
el('export').onclick=()=>{
 try{const image=store.readBackup(el('copy').value),url=URL.createObjectURL(new Blob([image],{type:'application/octet-stream'})),link=document.createElement('a');link.href=url;link.download='fm1-browser-recovery.x0xp';document.body.append(link);link.click();link.remove();setTimeout(()=>URL.revokeObjectURL(url),60000);el('status').textContent='Download requested for '+image.length+' saved bytes. USER1 audio is separate.';}
 catch(error){el('status').textContent=error.message;}
};
el('restore').onclick=async()=>{
 if(store.readOnly||busy||!el('copy').value)return;
 if(armed!==el('copy').value){armed=el('copy').value;el('status').textContent='Restore the selected saved copy? Stop playback and save edits first. The current saved project will be retained for recovery. Restored volume starts at zero.';render();return;}
 const key=armed;busy=true;render();
 try{const result=await window.fm1RestoreProjectBackup(key);el('status').textContent=result.saved?(result.engineRestored?'Backup restored and browser save verified. Volume is zero; USER1 audio is separate.':'Backup passed native validation and browser save verified. Switch on to open it; USER1 audio is separate.'):'Backup passed native validation, but browser save failed. Keep this page open and retry storage or export the pending image.';}
 catch(error){el('status').textContent=(error.engineRestored?'Backup opened; browser storage needs attention. Keep this page open. ':error.nativeValidated?'Native validation passed; recovery storage needs attention. Keep this page open. ':'Restore refused; saved copies retained. ')+error.message+(error.recoveryKey?' Recovery copy '+error.recoveryKey.slice(-8)+' is retained for export.':'')+(error.pendingRecovery===false?' Another pending save was kept; export this admitted project from the recovery-copy list.':'');}
 finally{const outcome=el('status').textContent;busy=false;armed=null;render();el('status').textContent=outcome;}
};
async function setup(){try{store=await window.fm1Main.storage;render();}catch(error){el('status').textContent=error.message;}}
window.addEventListener('fm1-project-storage',render);window.addEventListener('fm1-engine-session',render);
if(window.fm1Main)setup();else window.addEventListener('fm1-page-initialized',setup,{once:true});
