// SPDX-License-Identifier: GPL-3.0-only
import {euclideanMask} from './euclidean-preview.mjs';
const names=['Hits','Length','Rotation','Rate'];
const valid=(n,min,max)=>Number.isInteger(n)&&n>=min&&n<=max;
export function ringSnapshot(detail){
 const s=detail?.settings;if(!Array.isArray(s)||s.length!==33||!valid(s[1],0,64)||!valid(s[2],1,64)||!valid(s[3],0,63))return null;
 const e=detail.effective,hasEffective=!!s[0]&&Array.isArray(e)&&e.length===16&&e.every(n=>valid(n,0,255))&&e[12]===1&&valid(e[8],0,64)&&valid(e[9],1,64)&&valid(e[10],0,63);
 const hits=hasEffective?e[8]:Math.min(s[1],s[2]),length=hasEffective?e[9]:s[2],rotation=(hasEffective?e[10]:s[3])%length;
 // Effective bitset is the engine's actual mask, including native rotation and clamping.
 const mask=hasEffective?Array.from({length},(_,i)=>(e[i>>3]>>(i&7))&1):euclideanMask(length,hits,rotation);
 const p=detail.position,step=hasEffective&&p?.abi===1&&p.valid&&p.activePattern===detail.pattern&&p.length===length&&valid(p.step,0,length-1)?p.step:null;
 return {hits,length,rotation,rate:hasEffective?e[11]:s[4],mask,step,base:{hits:s[1],length:s[2],rotation:s[3],rate:s[4]},overlay:!!s[0],effective:hasEffective,playing:!!detail.playing,
  lfos:names.map((name,q)=>({name,enabled:!!s[5+q*7],phase:valid(detail.phases?.[q],0,65535)?detail.phases[q]:null}))};
}
export function createEuclideanRing(host,{rateName=n=>String(n)}={}){
 if(!document.querySelector('link[data-euclidean-ring]')){const css=document.createElement('link');css.rel='stylesheet';css.href=new URL('./euclidean-ring.css',import.meta.url);css.dataset.euclideanRing='';document.head.append(css)}
 const box=document.createElement('figure');box.className='euclidean-ring';host.append(box);
 const NS='http://www.w3.org/2000/svg';
 const svgEl=(tag,attrs)=>{const el=document.createElementNS(NS,tag);for(const [k,v]of Object.entries(attrs))el.setAttribute(k,String(v));return el};
 function unavailable(message='Waiting for current Euclidean readback.'){box.replaceChildren();box.dataset.state='unavailable';for(const key of ['hits','length','rotation','mask','step'])delete box.dataset[key];const p=document.createElement('p');p.textContent=message;box.append(p)}
 function update(detail){const v=ringSnapshot(detail);if(!v){unavailable();return}box.replaceChildren();box.dataset.state=v.effective?'effective':'configured';box.dataset.hits=String(v.hits);box.dataset.length=String(v.length);box.dataset.rotation=String(v.rotation);box.dataset.mask=v.mask.join('');if(v.step===null)delete box.dataset.step;else box.dataset.step=String(v.step);
  const svg=svgEl('svg',{viewBox:'0 0 300 300',role:'img','aria-label':`${v.effective?'Last playback boundary':'Configured Euclidean preview'}: ${v.hits} hits, ${v.length} steps, rotation ${v.rotation}.`+(v.step===null?'':` Current step ${v.step+1}.`)});box.append(svg);
  svg.append(svgEl('circle',{cx:150,cy:150,r:108,fill:'none',stroke:'#344b3d','stroke-width':1}));
  for(let i=0;i<v.length;i++){const angle=i/v.length*Math.PI*2-Math.PI/2,x=150+Math.cos(angle)*108,y=150+Math.sin(angle)*108;
   svg.append(svgEl('circle',{cx:x,cy:y,r:v.length>40?3.5:5.5,fill:v.mask[i]?(v.overlay?'#cefa85':'#92a59a'):'#1e3026',stroke:v.mask[i]?'none':'#52675b','data-step':i,'data-hit':v.mask[i]}));
   if(v.length<=16){const text=svgEl('text',{x:150+Math.cos(angle)*130,y:154+Math.sin(angle)*130,'text-anchor':'middle',fill:'#90a396','font-size':10});text.textContent=String(i+1);svg.append(text)}
  }
  // Fixed reference plus the core's actual local-step cursor. No host extrapolation.
  svg.append(svgEl('path',{d:'M146 20 L154 20 L150 27 Z',fill:'#edf5df'}));
  if(v.step!==null){const a=v.step/v.length*Math.PI*2-Math.PI/2,dx=Math.cos(a),dy=Math.sin(a);svg.append(svgEl('line',{x1:150+dx*85,y1:150+dy*85,x2:150+dx*118,y2:150+dy*118,stroke:'#f5fff0','stroke-width':2,'data-playhead':''}));svg.append(svgEl('circle',{cx:150+dx*108,cy:150+dy*108,r:8,fill:v.mask[v.step]?'#f5fff0':'#0b1510',stroke:'#f5fff0','stroke-width':2,'data-cursor':''}))}
  for(const [value,y,size,color]of [[`${v.hits} / ${v.length}`,143,32,'#edf5df'],[`ROTATE ${v.rotation}`,168,12,'#c3d2bb'],[rateName(v.rate),189,12,'#92b49b']]){const text=svgEl('text',{x:150,y,'font-size':size,'text-anchor':'middle',fill:color});text.textContent=value;svg.append(text)}
  const caption=document.createElement('figcaption');caption.textContent=!v.overlay?'Overlay off · configured preview; original pattern plays.':v.effective?(v.playing?'Live · last voice-step boundary':'Held · last voice-step boundary'):'Configured preview · waiting for a voice-step boundary.';if(v.step!==null)caption.textContent+=' · step '+(v.step+1)+' / '+v.length;box.append(caption);
  const base=document.createElement('p');base.className='euclidean-ring-base';base.textContent=`Base controls: ${v.base.hits} hits · ${v.base.length} steps · rotate ${v.base.rotation} · ${rateName(v.base.rate)}`;box.append(base);
  const bank=document.createElement('div');bank.className='euclidean-ring-lfos';box.append(bank);
  v.lfos.forEach((lfo,q)=>{const badge=document.createElement('span');badge.className='euclidean-ring-lfo';badge.dataset.parameter=lfo.name.toLowerCase();badge.dataset.phase=lfo.phase===null?'':String(lfo.phase);badge.dataset.enabled=String(lfo.enabled);const state=!lfo.enabled?'Off':!v.overlay?'Bypassed':v.playing?'Running':'Held';badge.textContent=lfo.name+' LFO · '+state;badge.style.setProperty('--phase',(lfo.phase??0)/65536*100+'%');if(lfo.enabled&&v.overlay&&lfo.phase!==null)badge.classList.add('has-phase');bank.append(badge)});
  const note=document.createElement('small');note.textContent='Bright dots are hits. Top marker is step 1. '+(v.step!==null?'White cursor is the actual local voice step; it holds when stopped.':'No valid current step for this selection; cursor hidden.');box.append(note);
 }
 unavailable();return {box,update,unavailable};
}
