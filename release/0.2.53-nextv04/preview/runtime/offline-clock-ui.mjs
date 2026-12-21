// SPDX-License-Identifier: GPL-3.0-only
export function mountOfflineClock({anchor,getSession}){
 const section=document.createElement('section');section.id='offline-clock-tools';section.className='offline-clock-tools';
 section.innerHTML=`<h2>Offline clock rehearsal</h2><p id="offline-clock-help">Try a silent external-clock run in virtual time. This stops current playback. No MIDI ports or speakers are used.</p>
 <form id="offline-clock-form" aria-describedby="offline-clock-help"><fieldset><legend>Clock run</legend><div class="offline-clock-fields">
 <label for="offline-clock-tempo">Tempo (BPM)<input id="offline-clock-tempo" type="number" min="20" max="300" step="1" value="120" required></label>
 <div><label for="offline-clock-bars">Length</label><select id="offline-clock-bars"><option value="1">1 bar · 96 clocks</option><option value="2">2 bars · 192 clocks</option><option value="4">4 bars · 384 clocks</option></select></div></div>
 <div class="offline-clock-buttons"><button id="offline-clock-run" type="submit" disabled>Run silent clock rehearsal</button><button id="offline-clock-stop" type="button" disabled>Cancel and restore internal clock</button></div></fieldset></form>
 <p id="offline-clock-result" role="status" aria-live="polite" aria-atomic="true">Switch on the offline emulator to begin.</p>
 <details><summary>How this check works</summary><p>Choose a tempo and length, then run. Virtual time advances automatically. Completion verifies the native tick count, stops playback and restores the internal clock. Cancel also stops playback and restores the internal clock.</p><p>Replacing the engine retires this run. A refusal before replacement starts leaves the current engine in place. This rehearsal does not measure wall-clock accuracy, hardware MIDI timing or audio quality. Reload if the offline graph is full.</p></details>`;
 const style=document.createElement('style');style.textContent='.offline-clock-tools{border:1px solid #48504a;border-radius:12px;padding:1rem;margin:1rem 0;max-width:100%;box-sizing:border-box}.offline-clock-tools fieldset{min-width:0;border:1px solid #48504a;border-radius:8px}.offline-clock-fields,.offline-clock-buttons{display:flex;flex-wrap:wrap;gap:1rem;margin:.75rem 0}.offline-clock-fields label{display:flex;flex-direction:column;gap:.4rem}.offline-clock-fields input,.offline-clock-fields select{font:inherit;padding:.5rem;max-width:100%;box-sizing:border-box}.offline-clock-buttons button{white-space:normal}.offline-clock-tools p{overflow-wrap:anywhere}.offline-clock-tools h2{margin-top:0}';
 style.textContent+='.offline-clock-tools,.offline-clock-tools fieldset{border-color:var(--rule)}.offline-clock-fields>div{display:flex;flex-direction:column;gap:.4rem}.offline-clock-fields input,.offline-clock-fields select{min-height:44px;background:var(--card);color:var(--ink);border:1px solid var(--rule);border-radius:6px}.offline-clock-buttons button{font:inherit;min-height:44px;padding:.6rem .8rem;border:1px solid var(--rule);border-radius:6px;background:var(--card);color:var(--ink);cursor:pointer}.offline-clock-buttons button:first-child{background:var(--accent);color:var(--card)}.offline-clock-buttons button:disabled{opacity:.6;cursor:default}.offline-clock-tools summary{min-height:44px;box-sizing:border-box;padding:.5rem 0;cursor:pointer}';
 section.prepend(style);anchor.after(section);
 const el=id=>section.querySelector('#offline-clock-'+id),form=el('form'),tempo=el('tempo'),bars=el('bars'),run=el('run'),stop=el('stop'),result=el('result');
 let busy=false,stopping=false,token=0,serial=0x7a000000;const pending=new Map();
 const ready=()=>{const s=getSession();return !!s&&!s.loading&&!s.closed&&!s.loadWait&&s.generation>0;};
 function controls(){run.disabled=!ready()||busy;stop.disabled=!ready()||!busy||stopping;tempo.disabled=bars.disabled=busy;}
 async function exchange(type,fields={}){
  const owner=getSession(),generation=owner?.generation;
  // A preflight refusal does not retire the current owner. Wait for its
  // acknowledgement; a started replacement still retires through the event above.
  for(let i=0;owner?.loadWait&&!owner.loading&&i<200;i++)await new Promise(resolve=>setTimeout(resolve,10));
  const s=getSession();if(!ready()||s!==owner||s.generation!==generation)throw Error('Wait for a current engine.');
  if(serial>=0xffffffff)throw Error('Reload before another clock rehearsal.');
  const request=++serial,session=s.generation;
  return new Promise((resolve,reject)=>{
   const timer=setTimeout(()=>{pending.delete(request);reject(Error('Clock acknowledgement unavailable. Read the engine state before retrying.'));},5000);
   pending.set(request,{session,resolve,reject,timer});
   try{s.port.postMessage({type,protocol:65537,request,...fields,session});}catch(error){clearTimeout(timer);pending.delete(request);reject(error);}
  });
 }
 window.addEventListener('fm1-marked',event=>{
  const m=event.detail;if(!['offline-clock-reply','clock-reply'].includes(m?.type))return;
  const wait=pending.get(m.request);if(!wait||m.session!==wait.session)return;
  clearTimeout(wait.timer);pending.delete(m.request);wait.resolve(m);
 });
 window.addEventListener('fm1-engine-session',event=>{
  if(event.detail.loading||event.detail.closed){
   token++;busy=false;stopping=false;
   for(const wait of pending.values()){clearTimeout(wait.timer);wait.reject(Error('Engine session changed.'));}pending.clear();
   result.textContent='Engine session changed. The old rehearsal is retired; start a fresh run when ready.';
  }else if(!busy&&result.textContent==='Switch on the offline emulator to begin.')result.textContent='Ready for a silent clock rehearsal.';
  controls();
 });
 async function internal(){
  const cancel=await exchange('offline-clock-cancel');if(cancel.result!==0)throw Error('Clock cancellation was refused.');
  // Native role transition requests Stop and retires old ingress atomically.
  // Avoid a source-Stop based on a snapshot that can age into clock loss.
  const command=await exchange('clock-command',{role:0,source:0,policy:0});if(command.result!==0)throw Error('Internal-clock recovery was refused.');
  for(let i=0;i<12;i++){const r=await exchange('clock-status');if(r.status?.role===0&&!r.status.pending&&r.status.state===0)return;}
  throw Error('Internal-clock recovery is not confirmed.');
 }
 form.addEventListener('submit',async event=>{
  event.preventDefault();if(busy||!ready()||!form.reportValidity())return;
  const bpm=Number(tempo.value),length=Number(bars.value);if(!Number.isInteger(bpm)||bpm<20||bpm>300||![1,2,4].includes(length))return;
  const mine=++token,ticks=length*96;busy=true;controls();result.textContent='Preparing silent clock run…';
  try{
   const command=await exchange('clock-command',{role:3,source:2,policy:0});if(mine!==token)return;if(command.result!==0)throw Error('External Follow was refused.');
   let status;for(let i=0;i<12;i++){status=(await exchange('clock-status')).status;if(mine!==token)return;if(status?.role===3&&status.source===2&&!status.pending)break;}
   if(status?.role!==3||status.source!==2||status.pending)throw Error('External Follow is not ready.');
   const events=[{offset:0,packet:15|(250<<8)},...Array.from({length:ticks},(_,i)=>({offset:Math.round((i+1)*44100*60/(24*bpm)/128)*128,packet:15|(248<<8)}))];
   events.push({offset:events.at(-1).offset+2048,packet:15|(252<<8)});
   const scheduled=await exchange('offline-clock-schedule',{generation:status.generation,events});if(mine!==token)return;if(scheduled.result!==0)throw Error('Clock timeline was refused.');
   let timeline,last=-1;
   for(let i=0;i<800;i++){
    timeline=(await exchange('offline-clock-status')).timeline;if(mine!==token)return;
    if(timeline?.state==='done')break;
    if(!timeline||!['scheduled','finishing'].includes(timeline.state))throw Error('Clock run ended with '+(timeline?.state??'no readback')+'.');
    const delivered=Math.max(0,Math.min(ticks,timeline.delivered-1));if(Math.floor(delivered/24)!==last){last=Math.floor(delivered/24);result.textContent=`Running at ${bpm} BPM: ${delivered} of ${ticks} clock events delivered.`;}
   }
   if(timeline?.state!=='done'||timeline.delivered!==ticks+2)throw Error('The clock run did not finish.');
   const applied=(await exchange('clock-status')).status;if(mine!==token)return;
   const sum=status.tickLo+ticks,expectedLo=sum>>>0,expectedHi=(status.tickHi+(sum>0xffffffff?1:0))>>>0;
   if(applied?.tickLo!==expectedLo||applied.tickHi!==expectedHi||applied.generation!==status.generation||applied.state!==0)throw Error('Native tick count or stopped state did not match the planned run.');
   await internal();if(mine!==token)return;
   result.textContent=`Complete: ${ticks} native clock ticks verified at ${bpm} BPM. Playback stopped; internal clock restored.`;
  }catch(error){
   if(mine!==token)return;const text=error.message;
   try{await internal();if(mine===token)result.textContent='Run stopped: '+text+' Internal clock restored.';}
   catch(recovery){if(mine===token)result.textContent='Run needs attention: '+text+' '+recovery.message+' Reload the offline emulator before another run.';}
  }finally{if(mine===token){busy=false;controls();}}
 });
 stop.addEventListener('click',async()=>{
  if(!busy||stopping||!ready())return;const mine=++token;stopping=true;controls();result.textContent='Cancelling clock run…';
  try{await internal();if(mine===token)result.textContent='Cancelled. Playback stopped; internal clock restored.';}
  catch(error){if(mine===token)result.textContent='Cancellation needs attention: '+error.message+' Reload the offline emulator before another run.';}
  finally{if(mine===token){busy=false;stopping=false;controls();}}
 });
 controls();return section;
}
