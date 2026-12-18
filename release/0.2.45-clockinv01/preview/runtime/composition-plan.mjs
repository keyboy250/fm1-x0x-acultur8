// SPDX-License-Identifier: GPL-3.0-only
import {previewRhythm} from './rhythm-preview.mjs';
import {previewStrips} from './sound-strip-preview.mjs';
import {previewSends} from './sound-send-preview.mjs';
import {previewDrums} from './sound-drum-preview.mjs';
import {progressionPreview} from './progression-preview.mjs';
export const compositionDomains={rhythm:['gate','accent','slide','length','rate'],drum:['tune','decay'],strip:['highpass','lowpass'],send:['reverb','delay'],progression:['degree','duration']};
export const noteModes=['scale','key','chord','both','free'];
const lanes=Array.from({length:24},(_,i)=>i),key=a=>a.join(',');
export function protectionQueries(view,q){
 const queries=[];
 for(const [domain,field] of Object.entries(q.fields)){
  if(domain==='notes')continue;const index=compositionDomains[domain].indexOf(field);
  if(domain==='rhythm')for(const lane of lanes){if(index===2&&lane<22)continue;for(let step=0;step<(index>=3?1:64);step++)queries.push([0,index,q.pattern,q.block,lane,index>=3?255:step]);}
  else if(domain==='progression'){
   if(q.block===255||q.block>=view.rows[4][5])throw Error('Select an active arrangement block for progression.');
   queries.push([2,index,0,q.block,0,255]);
  }else for(const lane of lanes){
   if(domain==='drum'&&(lane>=22||index===1&&view.rows[1][5+lane*8+3]===255))continue;
   queries.push([1,index+(domain==='drum'?4:domain==='send'?2:0),0,255,lane,255]);
  }
 }
 return queries;
}
export function planComposition(view,q,queries,values){
 const locked=new Map(queries.map((a,i)=>[key(a),values[i]===1]));
 const get=a=>{const value=locked.get(key(a));if(typeof value!=='boolean')throw Error('Native protection readback unavailable.');return value;};
 const [rh,dr,st,se,pg]=view.rows,sections=[],groups=Array.from({length:5},()=>({field:0,edits:[]}));
 for(const [domain,fields] of Object.entries(compositionDomains)){
  const field=q.fields[domain];if(!field)continue;const index=fields.indexOf(field),which=Object.keys(compositionDomains).indexOf(domain);let result;
  if(domain==='rhythm'){
   const source={independentLanes:!!rh[2],laneTimingActive:!!rh[2019],nativeWhole:rh.slice(1889,1891).map(Boolean),rows:Array.from({length:25},(_,lane)=>({length:rh[8+lane*65],gates:rh.slice(9+lane*65,9+lane*65+(lane===24&&!rh[2]?32:64)),rate:rh[2020+lane*2],allowedRates:rh[2021+lane*2]})),accents:Array.from({length:4},(_,i)=>rh.slice(1633+i*64,1633+(i+1)*64)),slides:[rh.slice(1891,1955),rh.slice(1955,2019)]};
   result=previewRhythm(source,{seed:q.seed,amount:q.amount,lanes,field,locked:(_,lane,step)=>get([0,index,q.pattern,q.block,lane,index>=3?255:step])});
  }else if(domain==='progression'){
   result=progressionPreview({blocks:Array.from({length:pg[5]},(_,i)=>({degree:pg[10+i*2],duration:pg[11+i*2]})),degreeMask:pg[9]},{field,seed:q.seed,amount:q.amount,selected:[q.block],includeEmpty:q.includeInactive,locked:(_,block)=>get([2,index,0,block,0,255])});
  }else{
   const selected=domain==='drum'?lanes.slice(0,22):lanes,locks=new Uint8Array(25);
   for(const lane of selected){if(domain==='drum'&&index===1&&dr[5+lane*8+3]===255)continue;locks[lane]=Number(get([1,index+(domain==='drum'?4:domain==='send'?2:0),0,255,lane,255]));}
   if(domain==='drum')result=previewDrums(Array.from({length:22},(_,lane)=>dr.slice(5+lane*8,13+lane*8)),view.drumAudio,{selected,field,seed:q.seed,amount:q.amount,locks});
   else if(domain==='send')result=previewSends(Array.from({length:25},(_,lane)=>se.slice(5+lane*6,11+lane*6)),{selected,field,seed:q.seed,amount:q.amount,locks,includeDry:q.includeInactive});
   else{
    const rows=Array.from({length:25},(_,lane)=>st.slice(5+lane*6,11+lane*6));
    result=previewStrips(rows,{selected,field,seed:q.seed,amount:q.amount,locks,includeBypassed:q.includeInactive});
    if(result.changes.some(c=>rows[c.lane].some((v,i)=>v!==view.stripAudio[c.lane*6+i])))throw Error('Saved and active filter settings differ. Preview again.');
   }
  }
  const changes=result.changes.map(c=>({...c}));
  groups[which]={field:index,edits:changes.map(c=>domain==='rhythm'?(c.owner<<7)|(index>=3?c.after:(c.step<<1)|c.after):domain==='progression'?(c.block<<12)|(c.before<<6)|c.after:domain==='strip'?(c.lane<<16)|c.after:(c.lane<<14)|(c.before<<7)|c.after)};
  sections.push({domain,field,changes,protected:result.protectedCells??result.protectedBlocks??result.protectedSounds??result.protectedStrips??0,skipped:(result.unavailable??0)+(result.bypassed??0)+(result.dry??0)+(result.skipped??0)+(result.liveMismatch?.length??0),ties:result.tiesPreserved??0});
 }
 return {groups,sections};
}
