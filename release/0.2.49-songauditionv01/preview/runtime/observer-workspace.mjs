// SPDX-License-Identifier: GPL-3.0-only
import {ObserverBroker,selection} from './observer-model.mjs';
import {createObserverView} from './observer-view.mjs';
const STORAGE='fm1-observer-layout-v1',CHANNEL='fm1-observer-v1',origin=location.origin;
const section=document.createElement('section');section.id='observer-workspace';section.setAttribute('aria-labelledby','observer-title');
section.innerHTML='<div class="observer-heading"><div><p class="observer-eyebrow">ACULTUR8 · EMULATOR OBSERVATION</p><h2 id="observer-title">Live workspace</h2><p>One emulator engine. Independent panels. Pop a panel out and move its window to another monitor.</p></div><div class="observer-actions"><button type="button" id="observer-overview">Device-wide overview</button><button type="button" id="observer-add">Add panel</button><button type="button" id="observer-wide" aria-pressed="false">Wide workspace</button></div></div><p id="observer-owner-status" role="status">Switch on the emulator below. These panels never connect to an FM-1.</p><div id="observer-panels"></div><p class="observer-muted">Device screen mirrors the current framebuffer. Other pages are independent, read-only inspectors; selecting them does not navigate or edit the emulator. Keep this main emulator window open.</p>';
document.querySelector('main > header').after(section);
const attention=document.createElement('p');attention.id='observer-attention';attention.setAttribute('role','alert');attention.hidden=true;section.querySelector('#observer-owner-status').after(attention);
const startButton=document.createElement('button');startButton.type='button';startButton.id='observer-start';startButton.textContent='Switch on emulator';startButton.onclick=()=>{const go=document.getElementById('go');if(go&&!go.disabled)go.click();};section.querySelector('.observer-actions').prepend(startButton);
const memoryButton=document.createElement('button');memoryButton.type='button';memoryButton.id='observer-memory';memoryButton.textContent='Memory use';section.querySelector('.observer-actions').append(memoryButton);
const grid=section.querySelector('#observer-panels'),notice=section.querySelector('#observer-owner-status'),cards=new Map(),children=new Map();let serial=0,stopped=false,lastFrame=null,lastDraw=0;
const broker=new ObserverBroker(()=>window.fm1Main?.session,(id,packet)=>{
 const child=children.get(id);if(child&&!child.win.closed){if(child.ready)child.win.postMessage({channel:CHANNEL,id,token:child.token,kind:'snapshot',packet},origin);return;}
 cards.get(id)?.render(packet);
});
function saveLayout(){try{localStorage.setItem(STORAGE,JSON.stringify({version:3,wide:document.body.classList.contains('observer-wide'),panels:Array.from(broker.panels.values(),selection)}));}catch{notice.textContent='Workspace layout could not be stored. Emulator project data is unaffected.';}}
function update(id,s){broker.select(id,s);saveLayout();void broker.poll();}
function dock(id){const child=children.get(id);if(child){children.delete(id);try{child.win.close();}catch{}}const card=cards.get(id);if(card){card.setDetached(false);card.render({state:'waiting',selection:selection(broker.panels.get(id))});}void broker.poll();}
function detach(id){
 const existing=children.get(id);if(existing&&!existing.win.closed){existing.win.focus();return;}
 const token=crypto.randomUUID(),url=new URL('observer-panel.html',location.href);url.hash=new URLSearchParams({id,token}).toString();
 const win=window.open(url.href,'_blank','popup=yes,width=880,height=720,resizable=yes,scrollbars=yes');
 if(!win){attention.textContent='Pop-up blocked. Allow pop-ups for this local emulator and try again. The panel remains docked.';attention.hidden=false;return;}
 attention.hidden=true;
 children.set(id,{win,token,ready:false});cards.get(id).setDetached(true);cards.get(id).placeholder();notice.textContent='Detached panel opened. Move its window to another monitor; the emulator stays in this main window.';
}
function remove(id){dock(id);broker.panels.delete(id);cards.get(id)?.destroy();cards.delete(id);saveLayout();}
function add(s){if(cards.size>=8){attention.textContent='Up to eight separate inspectors are supported. Close one to open another; the overview still shows all 24 voices.';attention.hidden=false;return null;}const id='view-'+(++serial);s=selection(s);broker.add(id,s);const view=createObserverView(grid,{id,initial:s,onSelect:s=>update(id,s),onDetach:()=>detach(id),onDock:()=>dock(id),onInspect:inspect});cards.set(id,view);if(s.page==='overview')grid.prepend(view.card);const close=document.createElement('button');close.type='button';close.textContent='×';close.setAttribute('aria-label','Close '+id);close.onclick=()=>remove(id);view.card.querySelector('header').append(close);return id;}
function inspect(s){s=selection(s);if(s.page!=='voice')return;let id=Array.from(broker.panels).find(([,c])=>c.page==='voice'&&c.pattern===s.pattern&&c.voice===s.voice)?.[0];if(!id)id=add(s);if(id){detach(id);saveLayout();}}
let layout;try{layout=JSON.parse(localStorage.getItem(STORAGE));}catch{}
try{if([1,2,3].includes(layout?.version)&&Array.isArray(layout.panels)&&layout.panels.length<=8){const valid=layout.panels.map(selection);valid.forEach(add);document.body.classList.toggle('observer-wide',layout.wide===true);}}catch{for(const id of Array.from(cards.keys()))remove(id);}
if(!cards.size)for(const page of ['screen','euclidean','lfo-hits','clock'])add({page,pattern:0,voice:0});
if(![2,3].includes(layout?.version)&&!Array.from(broker.panels.values()).some(c=>c.page==='overview')&&cards.size<8)add({page:'overview',pattern:0,voice:0});
if(layout?.version!==3&&!Array.from(broker.panels.values()).some(c=>c.page==='memory')&&cards.size<8)add({page:'memory',pattern:0,voice:0});
const wide=section.querySelector('#observer-wide');wide.setAttribute('aria-pressed',String(document.body.classList.contains('observer-wide')));wide.onclick=()=>{document.body.classList.toggle('observer-wide');wide.setAttribute('aria-pressed',String(document.body.classList.contains('observer-wide')));saveLayout();};
section.querySelector('#observer-add').onclick=()=>{add({page:'lfo-length',pattern:0,voice:23});saveLayout();};
section.querySelector('#observer-overview').onclick=()=>{let id=Array.from(broker.panels).find(([,c])=>c.page==='overview')?.[0];if(!id)id=add({page:'overview',pattern:0,voice:0});if(id){const child=children.get(id);if(child&&!child.win.closed)child.win.focus();else cards.get(id).card.scrollIntoView({block:'start'});saveLayout();}};
memoryButton.onclick=()=>{let id=Array.from(broker.panels).find(([,c])=>c.page==='memory')?.[0];if(!id)id=add({page:'memory',pattern:0,voice:0});if(id){const child=children.get(id);if(child&&!child.win.closed)child.win.focus();else cards.get(id).card.scrollIntoView({block:'start'});saveLayout();}};
window.addEventListener('message',event=>{
 const m=event.data,child=children.get(m?.id);
 if(event.origin!==origin||!child||event.source!==child.win||m?.channel!==CHANNEL||m.token!==child.token)return;
 if(m.kind==='ready'){child.ready=true;child.win.postMessage({channel:CHANNEL,id:m.id,token:child.token,kind:'init',selection:selection(broker.panels.get(m.id))},origin);void broker.poll();}
 else if(m.kind==='select'){try{update(m.id,selection(m.selection));}catch{child.win.postMessage({channel:CHANNEL,id:m.id,token:child.token,kind:'error',message:'Invalid panel selection refused.'},origin);}}
 else if(m.kind==='dock')dock(m.id);
 else if(m.kind==='inspect'){try{inspect(selection(m.selection));}catch{}}
});
window.addEventListener('fm1-marked',({detail})=>{if(detail?.type==='frame'){if(broker.acceptFrame(detail)){lastFrame=Date.now();if(lastFrame-lastDraw>450){lastDraw=lastFrame;void broker.poll();}}}});
window.addEventListener('fm1-engine-session',()=>{lastFrame=null;broker.invalidate();notice.textContent='Engine changed. Waiting for fresh readback; previous values are hidden.';});
const timer=setInterval(()=>{
 for(const [id,child]of children)if(child.win.closed)dock(id);
 void broker.poll();
 const session=window.fm1Main?.session;
 startButton.hidden=!!session&&!session.loading&&!session.closed;startButton.disabled=!!document.getElementById('go')?.disabled||!!session?.loading;startButton.textContent=startButton.disabled?'Starting emulator…':'Switch on emulator';
 notice.textContent=!session||session.loading||session.closed?'Switch on the emulator below. Observer windows do not start another engine.':!lastFrame||Date.now()-lastFrame>3000?'Emulator updates paused. Stale values are hidden.':'Live emulator readback · session '+session.generation+' · '+cards.size+' panels · '+children.size+' detached · no device connection';
},600);
addEventListener('pagehide',()=>{if(stopped)return;stopped=true;clearInterval(timer);for(const [id,child]of children)if(!child.win.closed)child.win.postMessage({channel:CHANNEL,id,token:child.token,kind:'owner-closed'},origin);});
