// SPDX-License-Identifier: GPL-3.0-only
import {selection} from './observer-model.mjs';
import {createObserverView} from './observer-view.mjs';
const CHANNEL='fm1-observer-v1',params=new URLSearchParams(location.hash.slice(1)),id=params.get('id'),token=params.get('token'),owner=window.opener,origin=location.origin;
const status=document.getElementById('observer-connection'),host=document.getElementById('observer-detached-host');let view=null,last=0,retired=false;
function send(kind,extra={}){if(owner&&!owner.closed&&!retired)owner.postMessage({channel:CHANNEL,id,token,kind,...extra},origin);}
function unavailable(message){status.textContent=message;view?.render({state:'unavailable',message});}
window.addEventListener('message',event=>{
 const m=event.data;if(retired||event.source!==owner||event.origin!==origin||m?.channel!==CHANNEL||m.id!==id||m.token!==token)return;
 if(m.kind==='init'){
  if(view)return;let initial;try{initial=selection(m.selection);}catch{return;}
  view=createObserverView(host,{id,initial,detached:true,onSelect:s=>{view.render({state:'waiting',selection:s});send('select',{selection:s});},onDock:()=>send('dock'),onInspect:s=>{view.render({state:'waiting',selection:s});send('select',{selection:s});}});last=Date.now();status.textContent='Connected to the main emulator · waiting for readback';
 }else if(m.kind==='snapshot'&&view){last=Date.now();view.render(m.packet);status.textContent=m.packet.state==='ready'?'Shared emulator session '+m.packet.generation+' · no device connection':'Waiting for current emulator readback';}
 else if(m.kind==='owner-closed'){retired=true;unavailable('Main emulator closed. Reopen this panel from the main workspace.');}
 else if(m.kind==='error')unavailable(m.message);
});
if(!owner||!id||!token)unavailable('Open this observer using Pop out in the emulator workspace.');else send('ready');
setInterval(()=>{if(retired)return;if(!owner||owner.closed){retired=true;unavailable('Main emulator closed. This observer cannot control or restart it.');}else if(last&&Date.now()-last>3000)unavailable('Main emulator is not updating. Stale values are hidden.');},750);
