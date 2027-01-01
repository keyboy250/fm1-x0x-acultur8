// SPDX-License-Identifier: GPL-3.0-only
const $=id=>document.getElementById(id);
const owners=['Physical knob','Panel controls','USB MIDI','TRS MIDI','Browser MIDI source','Disconnected source'];
function unavailable(text){for(const id of ['master','owner','usb','pickup'])$('audio-status-'+id).textContent='Unavailable';$('audio-status-state').textContent=text;}
window.addEventListener('fm1-engine-session',()=>unavailable('Reading shared firmware status…'));
window.addEventListener('fm1-marked',event=>{
 const message=event.detail;if(message.type!=='frame')return;
 const w=message.audioStatus?.words;
 if(!Array.isArray(w)||w.length!==18||w[5]!==1||w[6]!==0x31535541||w[7]>4096||w[8]>5){unavailable('This build does not expose the read-only MASTER/USB status page.');return;}
 $('audio-status-master').textContent=(100*w[7]/4096).toFixed(1)+'%';
 $('audio-status-owner').textContent=owners[w[8]];
 const route=value=>value?'Full · bypasses MASTER':'Follows MASTER';
 $('audio-status-usb').textContent=w[12]===w[13]?route(w[13]):`Active: ${route(w[13])}; saved: ${route(w[12])}`;
 $('audio-status-pickup').textContent=!w[9]?'No physical knob sensor':w[10]?'Waiting for knob pickup':w[11]===8191?'Waiting for first knob sample':w[8]===0?'Knob has control':'No pickup pending';
 $('audio-status-pickup').title=w[9]?`ADC movement anchor: ${w[11]===8191?'not sampled':w[11]}. This is not a fresh sensor reading.`:'';
 const zero=w[14]?(w[15]?'MASTER targets zero on analog and USB paths.':'MASTER targets zero on analog outputs; USB Full bypasses it.'):'MASTER target is above zero.';
 $('audio-status-state').textContent=`${w[16]?'Playing':'Stopped'}${w[17]?' · transport change pending':''}. ${zero}`;
});
