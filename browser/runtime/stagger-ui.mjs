// SPDX-License-Identifier: GPL-3.0-only
const panel=document.createElement('section');panel.id='stagger-panel';panel.className='performance-panel';
panel.innerHTML=`<style>#stagger-panel{background:#17201b;color:#e8eee9;border:1px solid #3c5142;border-radius:12px;padding:20px;margin:24px 0}#stagger-panel h2{margin:0 0 12px;color:#c5ed90}#stagger-panel p{line-height:1.5;max-width:850px}#sm-fields{display:flex;gap:12px;flex-wrap:wrap;margin:16px 0}#stagger-panel select,#stagger-panel button{background:#26342b;color:#f0f5f1;border:1px solid #637763;border-radius:5px;padding:6px;margin:3px}#stagger-panel button:disabled,#stagger-panel select:disabled{opacity:.5}#sm-status{border-top:1px solid #3c5142;padding-top:12px}</style><h2>Alternating mutation</h2><p>Playback variation keeps the saved phrase intact. Rhythm and notes alternate after the selected number of bars. Each stage starts from the original phrase.</p><label>Pattern <select id="sm-pattern">${Array.from({length:32},(_,i)=>`<option value="${i}">P${i+1}</option>`).join('')}</select></label> <label>Synth <select id="sm-synth"><option value="0">Synth 1</option><option value="1">Synth 2</option></select></label> <button id="sm-read">Read settings</button><div id="sm-fields"></div><button id="sm-reset" disabled>Restart with original phrase</button><p id="sm-status" role="status">Read settings before editing.</p>`;
document.querySelector('#live-euclidean-panel')?.after(panel);
const $=id=>panel.querySelector('#sm-'+id),fields=$('fields');
const choices=[['Mode',['Off','On']],['Bars per stage',['1','2','4','8','16','32']],['Rhythm amount',['0%','5%','10%','15%','25%','40%','60%','100%']],['Notes amount',['0%','5%','10%','15%','25%','40%','60%','100%']],['Order',['Rhythm then notes','Notes then rhythm']]];
let serial=0,valid=false,busy=false;
function controls(){const writer=!!window.fm1Main?.projectWriter;fields.querySelectorAll('select').forEach(e=>e.disabled=!valid||busy||!writer);$('reset').disabled=!valid||busy||!writer;$('read').disabled=busy;$('pattern').disabled=$('synth').disabled=busy;}
async function command(op,field,value){
 const main=window.fm1Main?.session;if(!main)throw Error('Switch on the emulator first.');
 if(op==='set'&&!window.fm1Main?.projectWriter)throw Error('This page does not own the project writer.');
 const request=++serial,r=await main.request('stagger-command',{abi:1,op,pattern:Number($('pattern').value),synth:Number($('synth').value),field,value});
 if(request!==serial)return;if(r.result<0)throw Error('Mutation control refused ('+r.result+'). Read settings before retrying.');
 valid=true;for(let f=0;f<5;f++)fields.querySelector(`[data-field="${f}"]`).value=r.settings[f];
 $('status').textContent=`${r.settings[0]?'Enabled':'Off'} · ${['Original phrase','Rhythm stage','Notes stage'][r.stage]} · ${r.playing?'playing':'stopped'}. Saved notes are preserved.`;
}
async function act(op,field,value){busy=true;controls();try{await command(op,field,value);}catch(e){valid=false;$('status').textContent=e.message;}finally{busy=false;controls();}}
choices.forEach(([label,options],f)=>{const l=document.createElement('label');l.textContent=label+' ';const select=document.createElement('select');select.dataset.field=f;select.innerHTML=options.map((s,i)=>`<option value="${i}">${s}</option>`).join('');select.onchange=()=>act('set',f,Number(select.value));l.append(select);fields.append(l,document.createTextNode(' '));});
$('read').onclick=()=>act('read');$('reset').onclick=()=>act('set',5,1);
for(const id of ['pattern','synth'])$(id).onchange=()=>{++serial;valid=false;$('status').textContent='Selection changed. Read settings before editing.';controls();};
window.addEventListener('fm1-engine-session',()=>{++serial;valid=false;busy=false;controls();});controls();
setInterval(()=>{if(valid&&!busy&&document.visibilityState!=='hidden')act('read');},750);
