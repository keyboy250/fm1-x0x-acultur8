// SPDX-License-Identifier: GPL-3.0-only
import {VOICES,OBSERVER_PAGES,PAGE_NAMES,selection} from './observer-model.mjs';
import {createDeviceOverview} from './observer-overview.mjs';
import {createMemoryOverview} from './observer-memory-view.mjs';
import {createEuclideanRing} from './euclidean-ring.mjs';
const rates=['1/16','1/16T','1/32','1/8T','1/4','1/8','1/4T','1/32T','1/1','1/2','1/64','1/1 dotted','1/2 dotted','1/4 dotted','1/8 dotted','1/16 dotted','1/32 dotted','1/64 dotted','1/1T','1/2T','1/64T','2 bars','3 bars','4 bars','6 bars','8 bars','12 bars','16 bars','32 bars'];
const shapes=['Square','Saw','Stepped','Sine','Triangle','Rounded square'];
const period=n=>n<=64?n+' bar'+(n===1?'':'s'):['Half bar','Quarter bar','Eighth bar','Sixteenth bar'][n-65]??'Unavailable';
export function createObserverView(host,{id,initial,onSelect,onDetach,onDock,onInspect,detached=false}){
 const card=document.createElement('article');card.className='observer-card';card.dataset.panel=id;
 card.innerHTML='<header><h3>Observer</h3><button type="button" class="observer-window"></button></header><div class="observer-pickers"></div><p class="observer-status" role="status">Waiting for emulator</p><div class="observer-content"></div>';
 host.append(card);let config=selection(initial),seq=0,overview=null,overviewKey='',memoryView=null;
 const pickers=card.querySelector('.observer-pickers'),status=card.querySelector('.observer-status'),body=card.querySelector('.observer-content');
 const inputs={};
 for(const [key,label,options]of [['page','Page',OBSERVER_PAGES.map((v,i)=>[v,PAGE_NAMES[i]])],['pattern','Pattern',Array.from({length:32},(_,i)=>[i,'P'+(i+1)])],['voice','Voice',VOICES.map((n,i)=>[i,n])]]){
  const l=document.createElement('label');l.append(label+' ');const select=document.createElement('select');select.dataset.field=key;select.setAttribute('aria-label',label+' for '+id);for(const [value,text]of options)select.add(new Option(text,value));l.append(select);pickers.append(l);inputs[key]=select;
  select.addEventListener('change',()=>{config=selection({page:inputs.page.value,pattern:Number(inputs.pattern.value),voice:Number(inputs.voice.value)});sync();onSelect(config);});
 }
 const action=card.querySelector('.observer-window');action.textContent=detached?'Dock ↙':'Pop out ↗';action.onclick=()=>detached?onDock():onDetach();
 function sync(){for(const key of Object.keys(inputs))inputs[key].value=String(config[key]);const contextual=!['screen','clock','memory'].includes(config.page);inputs.pattern.disabled=!contextual;inputs.voice.disabled=!contextual||config.page==='overview';inputs.voice.parentElement.hidden=['overview','memory'].includes(config.page);inputs.pattern.parentElement.hidden=config.page==='memory';card.dataset.page=config.page;card.querySelector('h3').textContent=PAGE_NAMES[OBSERVER_PAGES.indexOf(config.page)];}
 function text(tag,content,cls){const e=document.createElement(tag);e.textContent=content;if(cls)e.className=cls;return e;}
 function pairs(rows){const dl=document.createElement('dl');for(const [k,v]of rows){dl.append(text('dt',k),text('dd',String(v)));}body.append(dl);}
 function drawScreen(canvas,fb){const ctx=canvas.getContext('2d');if(!fb||fb.length!==57600)return;const image=ctx.createImageData(240,240);for(let i=0;i<fb.length;i++){const v=fb[i],p=((v>>8)|(v<<8))&65535;image.data.set([((p>>11)&31)*255/31,((p>>5)&63)*255/63,(p&31)*255/31,255],i*4);}ctx.putImageData(image,0,0);}
 function render(packet){
  if(packet.selection){config=selection(packet.selection);sync();}
  card.dataset.state=packet.state;
  if(config.page==='memory'){
   if(!memoryView||!memoryView.container.isConnected){body.replaceChildren();memoryView=createMemoryOverview(body);}
   status.textContent=packet.state==='ready'?'Live emulator allocation · session '+packet.generation:packet.message??'Reference build budget · emulator not running';memoryView.update(packet.state==='ready'?packet.detail?.memory:null);card.dataset.sequence=String(++seq);return;
  }
  const isOverview=['overview','voice'].includes(config.page);
  if(isOverview){const key=config.page+':'+config.pattern+':'+(config.page==='voice'?config.voice:'all');if(!overview||overviewKey!==key||!overview.container.isConnected){body.replaceChildren();overview=createDeviceOverview(body,{pattern:config.pattern,singleVoice:config.page==='voice'?config.voice:null,onInspect:config.page==='overview'?onInspect:null,detached});overviewKey=key;}}
  if(packet.state!=='ready'){status.textContent=packet.message??'Reading selected page…';if(isOverview)overview.unavailable();else body.replaceChildren(text('p','No current readback.','observer-muted'));return;}
  const f=packet.frame,d=packet.detail,s=d?.settings;
  status.textContent='Live emulator · '+(f.sync?.playing?'Playing':'Stopped')+' · session '+packet.generation;
  if(isOverview){overview.update(config.page==='overview'?d?.voices??[]:d?[d]:[]);card.dataset.sequence=String(++seq);return;}
  body.replaceChildren();
  if(config.page==='screen'){
   if(f.fb){const canvas=document.createElement('canvas');canvas.width=canvas.height=240;canvas.className='observer-screen';canvas.setAttribute('aria-label','Actual current emulator framebuffer');body.append(canvas);drawScreen(canvas,f.fb);body.append(text('p','Actual emulator screen. Voice and page navigation stay on the main instrument.','observer-muted'));}
   else body.append(text('p','Waiting for the first screen frame.'));
  }else if(config.page==='clock'){
   const audio=f.audioStatus?.words;
   pairs([['Transport',f.sync?.playing?'Playing':'Stopped'],['Tempo',f.sync?.bpm===undefined?'Unavailable':f.sync.bpm+' BPM'],['Sync',({0:'Internal / sync off',1:'Waiting for external clock',2:'External clock',[-1]:'Sync error'})[f.sync?.state]??'Unavailable'],['MASTER target',audio?.[7]===undefined?'Unavailable':audio[7]+' / 4096'],['USB audio',audio?.[13]===undefined?'Unavailable':audio[13]?'Full · bypasses MASTER':'Follows MASTER'],['Host render load',f.load===undefined?'Unavailable':f.load+'%']]);body.append(text('p','Host render load is not the FM-1 hardware CPU meter.','observer-muted'));
  }else if(!s||s.length!==33)body.append(text('p','This engine does not expose the selected settings.'));
  else if(config.page==='euclidean'){
   body.append(text('p','P'+(config.pattern+1)+' · '+VOICES[config.voice],'observer-context'));
   createEuclideanRing(body,{rateName:n=>rates[n]??'Unavailable'}).update(d);
   pairs([['Playback mode',s[0]?'Euclidean overlay':'Original pattern'],['Hits',s[1]],['Length',s[2]],['Rotation',s[3]],['Rate',rates[s[4]]??'Unavailable']]);
   body.append(text('p',d.effective?'Last playback boundary: '+d.effective[8]+' hits / '+d.effective[9]+' steps':'No effective playback boundary for this pattern and voice.','observer-muted'));
  }else{
   const q=OBSERVER_PAGES.indexOf(config.page)-2,offset=5+q*7,active=!!s[0]&&!!s[offset],canvas=document.createElement('canvas');canvas.width=640;canvas.height=200;canvas.className='observer-wave';canvas.setAttribute('aria-label',PAGE_NAMES[q+2]+' normalized waveform and phase cursor');body.append(text('p','P'+(config.pattern+1)+' · '+VOICES[config.voice],'observer-context'),canvas);
   const ctx=canvas.getContext('2d'),points=d.curves?.[q];if(points?.length===33){ctx.clearRect(0,0,640,200);ctx.strokeStyle=active?'#b7e36d':'#8b9c90';ctx.lineWidth=3;ctx.beginPath();points.forEach((y,i)=>{const x=12+i*616/32,py=180-y*160/65536;if(i){if(s[offset+1]===0||s[offset+1]===2)ctx.lineTo(x,180-points[i-1]*160/65536);ctx.lineTo(x,py);}else ctx.moveTo(x,py);});ctx.stroke();if(active){const x=12+d.phases[q]*616/65536,y=180-d.wave_values[q]*160/65536;ctx.strokeStyle='#e5eee7';ctx.lineWidth=1;ctx.beginPath();ctx.moveTo(x,15);ctx.lineTo(x,185);ctx.stroke();ctx.fillStyle='#e5eee7';ctx.beginPath();ctx.arc(x,y,5,0,Math.PI*2);ctx.fill();}canvas.dataset.phase=String(d.phases[q]);canvas.dataset.active=String(active);}
   const endpoint=n=>q===3?(rates[n]??'Unavailable'):n;
   pairs([['LFO',!active?'Off':d.playing?'Running':'Held'],['Shape',shapes[s[offset+1]]??'Unavailable'],['Period',period(s[offset+2])],['Phase offset',s[offset+3]],['Low',endpoint(s[offset+4])],['High',endpoint(s[offset+5])],[s[offset+1]===5?'Rounding':'Stepped levels',s[offset+6]]]);
   body.append(text('p','Normalized shape and current phase from the shared engine. Settings are observed, not edited.','observer-muted'));
  }
  card.dataset.sequence=String(++seq);
 }
 render({state:'waiting',selection:config});return {card,render,setDetached(value){action.disabled=value;action.textContent=value?'Open on another monitor':'Pop out ↗';},placeholder(){status.textContent='Detached window · selection retained';body.replaceChildren(text('p','This panel is open in its own window.','observer-muted'));const dock=text('button','Dock here');dock.type='button';dock.onclick=onDock;body.append(dock);},destroy(){card.remove();}};
}
