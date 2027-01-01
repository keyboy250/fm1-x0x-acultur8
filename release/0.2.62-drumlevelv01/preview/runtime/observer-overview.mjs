// SPDX-License-Identifier: GPL-3.0-only
import {VOICES} from './observer-model.mjs';
const parameters=['Hits','Length','Rotation','Rate'];
const shapes=['Square','Saw','Stepped','Sine','Triangle','Rounded square'];
const rates=['1/16','1/16T','1/32','1/8T','1/4','1/8','1/4T','1/32T','1/1','1/2','1/64','1/1 dotted','1/2 dotted','1/4 dotted','1/8 dotted','1/16 dotted','1/32 dotted','1/64 dotted','1/1T','1/2T','1/64T','2 bars','3 bars','4 bars','6 bars','8 bars','12 bars','16 bars','32 bars'];
const period=n=>n<=64?n+' bar'+(n===1?'':'s'):['Half bar','Quarter bar','Eighth bar','Sixteenth bar'][n-65]??'Unavailable';
const e=(tag,text,cls)=>{const n=document.createElement(tag);if(text!==undefined)n.textContent=text;if(cls)n.className=cls;return n;};
const setText=(node,value)=>{value=String(value);if(node.textContent!==value)node.textContent=value;};
export function createDeviceOverview(host,{pattern,singleVoice=null,onInspect,detached=false}){
 const container=e('div',undefined,'device-overview');host.append(container);container.dataset.pattern=String(pattern);
 const summary=e('p','Read-only · P'+(pattern+1)+(singleVoice===null?' · all 24 voices':' · '+VOICES[singleVoice]),'overview-intro');container.append(summary);
 const cards=new Map();
 const groups=singleVoice===null?[['909 drums',0,11],['808 drums',11,22],['Synths',22,24]]:[[VOICES[singleVoice],singleVoice,singleVoice+1]];
 for(const [name,start,end]of groups){
  const group=e('section',undefined,'overview-group');group.setAttribute('aria-label',name);if(singleVoice===null)group.append(e('h4',name));const grid=e('div',undefined,'overview-grid');group.append(grid);container.append(group);
  for(let voice=start;voice<end;voice++){
   const card=e('article',undefined,'overview-voice');card.dataset.voice=String(voice);card.setAttribute('aria-label',VOICES[voice]+' overview');
   const header=e('div',undefined,'overview-voice-head'),title=e('h5',VOICES[voice]),badge=e('span','Waiting','overview-mode');header.append(title,badge);
   if(onInspect){const pop=e('button',detached?'Inspect voice':'Pop out ↗');pop.type='button';pop.setAttribute('aria-label',(detached?'Inspect ':'Pop out ')+VOICES[voice]);pop.onclick=()=>onInspect({page:'voice',pattern,voice});header.append(pop);}
   const base=e('dl',undefined,'overview-euclidean'),baseFields={};for(const key of ['Hits','Length','Rotation','Rate']){const value=e('dd','—');base.append(e('dt',key),value);baseFields[key]=value;}
   const lfos=e('div',undefined,'overview-lfos'),rows=[];
   for(let q=0;q<4;q++){const row=e('div',undefined,'overview-lfo-row');row.dataset.lfo=String(q);const label=e('strong',parameters[q]),state=e('span','Waiting','overview-lfo-state'),meta=e('span','—','overview-lfo-meta');row.append(label,state,meta);lfos.append(row);rows.push({state,meta});}
   const details=e('details',undefined,'overview-details'),openLabel=e('summary','Waveforms & full settings');details.append(openLabel);details.open=singleVoice!==null;const expanded=e('div',undefined,'overview-wave-bank');details.append(expanded);
   const note=e('p','Waiting for readback.','overview-note');card.append(header,base,lfos,details,note);grid.append(card);
   const record={card,badge,baseFields,rows,details,expanded,note,last:null};cards.set(voice,record);
   details.addEventListener('toggle',()=>{if(details.open&&record.last)drawExpanded(record,record.last);});
  }
 }
 function drawExpanded(record,d){
  const s=d.settings,signature=JSON.stringify([s,d.playing,d.phases,d.wave_values]);if(record.expandedSignature===signature&&record.expanded.childElementCount===4)return;record.expandedSignature=signature;record.expanded.replaceChildren();
  for(let q=0;q<4;q++){
   const offset=5+q*7,enabled=!!s[offset],active=!!s[0]&&enabled,box=e('section',undefined,'overview-wave-box');box.append(e('h6',parameters[q]+' LFO'));
   const canvas=e('canvas',undefined,'observer-wave');canvas.width=480;canvas.height=130;canvas.setAttribute('aria-label',VOICES[d.voice]+' '+parameters[q]+' LFO waveform and phase');box.append(canvas);
   const ctx=canvas.getContext('2d'),points=d.curves?.[q];
   if(points?.length===33){ctx.strokeStyle=active?'#b7e36d':'#8b9c90';ctx.lineWidth=2;ctx.beginPath();points.forEach((value,i)=>{const x=10+i*460/32,y=116-value*102/65536;if(i){if([0,2].includes(s[offset+1]))ctx.lineTo(x,116-points[i-1]*102/65536);ctx.lineTo(x,y);}else ctx.moveTo(x,y);});ctx.stroke();if(active){const x=10+d.phases[q]*460/65536,y=116-d.wave_values[q]*102/65536;ctx.strokeStyle='#e5eee7';ctx.lineWidth=1;ctx.beginPath();ctx.moveTo(x,8);ctx.lineTo(x,122);ctx.stroke();ctx.fillStyle='#e5eee7';ctx.beginPath();ctx.arc(x,y,3.5,0,Math.PI*2);ctx.fill();}canvas.dataset.phase=String(d.phases[q]);canvas.dataset.active=String(active);}
   const range=value=>q===3?(rates[value]??'Unavailable'):value,fields=e('dl');
   const pairs=[['Enabled',enabled?'On':'Off'],['Playback',!enabled?'Off':!s[0]?'Bypassed · original pattern':d.playing?'Running':'Held'],['Shape',shapes[s[offset+1]]],['Period',period(s[offset+2])],['Phase offset',s[offset+3]],['Low',range(s[offset+4])],['High',range(s[offset+5])],[s[offset+1]===5?'Rounding':'Stepped levels',s[offset+6]]];
   for(const [key,value]of pairs)fields.append(e('dt',key),e('dd',String(value)));box.append(fields);record.expanded.append(box);
  }
 }
 function update(voices){
  for(const d of voices){const record=cards.get(d.voice),s=d.settings;if(!record||!s||s.length!==33)continue;record.last=d;record.card.dataset.ready='true';setText(record.badge,s[0]?'Euclidean':'Original pattern');record.badge.dataset.enabled=String(!!s[0]);
   for(const [key,value]of [['Hits',s[1]],['Length',s[2]],['Rotation',s[3]],['Rate',rates[s[4]]??'Unavailable']])setText(record.baseFields[key],value);
   for(let q=0;q<4;q++){const at=5+q*7,{state,meta}=record.rows[q],enabled=!!s[at],endpoint=n=>q===3?(rates[n]??'Unavailable'):n;setText(state,enabled?(s[0]?d.playing?'Running':'Held':'On · bypassed'):'Off');state.dataset.enabled=String(enabled);setText(meta,(shapes[s[at+1]]??'Unavailable')+' · '+period(s[at+2])+' · '+endpoint(s[at+4])+' → '+endpoint(s[at+5])+' · phase '+s[at+3]+' · '+(s[at+1]===5?'rounding ':'levels ')+s[at+6]);}
   setText(record.note,d.effective?'Last playback boundary: '+d.effective[8]+' hits / '+d.effective[9]+' steps':'Configured settings · no effective playback boundary');
   if(record.details.open)drawExpanded(record,d);
  }
 }
 function unavailable(){for(const record of cards.values()){record.last=null;delete record.card.dataset.ready;record.badge.textContent='Unavailable';delete record.badge.dataset.enabled;for(const value of Object.values(record.baseFields))value.textContent='—';for(const row of record.rows){row.state.textContent='Unavailable';delete row.state.dataset.enabled;row.meta.textContent='—';}record.expanded.replaceChildren();record.note.textContent='Waiting for fresh emulator readback.';}}
 return {container,update,unavailable};
}
