// SPDX-License-Identifier: GPL-3.0-only
import {ProjectFileReview} from './project-file-review.mjs';
const file=document.getElementById('project-inspect-file'),apply=document.getElementById('project-import-apply'),cancel=document.getElementById('project-import-cancel'),status=document.getElementById('project-file-status');
const reviews=new ProjectFileReview();let store=null,review=null,armed=null,busy=false,reading=false,readSerial=0;
const session=()=>window.fm1Main?.session;
function render(){const s=session();file.disabled=!store||busy;cancel.disabled=busy||!review&&!reading;apply.disabled=!!store?.readOnly||busy||reading||!review||(!s&&!window.fm1CanValidateOffline)||!!s&&(s.loading||s.closed)||!!store?.pending;apply.textContent=armed?'Confirm replacement with reviewed file':'Replace browser saved project with reviewed backup';}
file.onchange=async()=>{
 if(busy)return;const selected=file.files?.[0],serial=++readSerial;review=null;armed=null;reading=true;status.textContent='Reading browser project file…';render();
 try{const result=await reviews.read(selected);if(serial!==readSerial)return;review=result;if(result)status.textContent=result.name+' · '+result.bytes+' bytes · '+result.currentObjects+' current and '+result.previousObjects+' previous objects'+(result.banks?' · project banks included':'')+'. Checksums verified; native compatibility will be checked on replacement. USER1 audio is separate.';}
 catch(error){if(serial===readSerial)status.textContent='File refused; saved project kept. '+error.message;}
 finally{if(serial===readSerial){reading=false;file.value='';render();}}
};
cancel.onclick=()=>{if(busy)return;++readSerial;reviews.clear();review=null;armed=null;reading=false;file.value='';status.textContent='File review cancelled. Current project kept.';render();};
apply.onclick=async()=>{
 if(apply.disabled||busy||!review)return;const s=session();
 if(!armed){armed={review,session:s,generation:s?.generation,port:s?.port};status.textContent='Replace with this reviewed file? Stop playback and save edits first. Current saved bytes will be retained for recovery. Volume starts at zero; USER1 audio is separate.';render();return;}
 if(armed.review!==review||armed.session!==s||armed.generation!==s?.generation||armed.port!==s?.port){armed=null;status.textContent='Engine changed. Review and confirm replacement again.';render();return;}
 busy=true;render();
 try{const result=await window.fm1ImportProjectImage(reviews.bytes(review));status.textContent=result.saved?(result.engineRestored?'Reviewed project opened and browser save verified. Volume is zero; USER1 audio is separate.':'Native validation passed and browser save verified. Switch on to open the imported project; USER1 audio is separate.'):'Native validation passed, but saving is pending. Keep this page open and retry storage or export the pending image.';reviews.clear();review=null;}
 catch(error){status.textContent=(error.engineRestored?'Imported project opened; storage needs attention. Keep this page open. ':error.nativeValidated?'Native validation passed; recovery storage needs attention. Keep this page open. ':'Import refused; current saved project retained. ')+error.message+(error.recoveryKey?' Recovery copy '+error.recoveryKey.slice(-8)+' is retained for export.':'')+(error.pendingRecovery===false?' Another pending save was kept; export this admitted project from the recovery-copy list.':'');}
 finally{busy=false;armed=null;render();}
};
window.addEventListener('fm1-engine-session',()=>{armed=null;render();});window.addEventListener('fm1-project-storage',render);
async function setup(){try{store=await window.fm1Main.storage;render();}catch(error){status.textContent=error.message;}}
if(window.fm1Main)setup();else window.addEventListener('fm1-page-initialized',setup,{once:true});
