// SPDX-License-Identifier: GPL-3.0-only
// Isolated feasibility only. Integer mechanical word: Euclidean up to rotation.
import {previewRhythm} from './rhythm-preview.mjs';
const integer=(v,min,max)=>Number.isInteger(v)&&v>=min&&v<=max;
export function euclideanMask(steps,hits,rotation=0){
 if(!integer(steps,1,64)||!integer(hits,0,steps)||!integer(rotation,0,steps-1))throw Error('Invalid Euclidean cycle.');
 const mask=Array(steps).fill(0);
 for(let step=0;step<steps;step++)mask[(step+rotation)%steps]=(step*hits)%steps<hits?1:0;
 return mask;
}
export function previewEuclidean(pattern,{recipes,locked}){
 if(!Array.isArray(recipes)||!recipes.length||recipes.length>25||typeof locked!=='function')throw Error('Choose sound lanes and readable protection.');
 const lanes=recipes.map(r=>r?.lane);
 if(!lanes.every(v=>integer(v,0,24))||new Set(lanes).size!==lanes.length)throw Error('Invalid or duplicate sound lane.');
 // Reuse the existing snapshot admission and non-mutating clone, with zero
 // random edits. No new browser/native packet or persistent recipe is implied.
 const output=previewRhythm(pattern,{seed:1,amount:0,lanes,field:'gate',locked}).output;
 const changes=[],summaries=[];
 for(const {lane,steps,hits,rotation=0} of recipes){
  const row=output.rows[lane],mask=euclideanMask(steps,hits,rotation);
  if(steps!==row.length)throw Error('Set and validate lane length before Euclidean gate preview.');
  let protectedChanges=0,tiesPreserved=0;
  for(let step=0;step<steps;step++){
   const before=row.gates[step],after=mask[step];if(before===after)continue;
   const protection=locked('gate',lane,step);if(typeof protection!=='boolean')throw Error('Protection readback unavailable.');
   if(protection||(lane>=22&&lane<24&&pattern.nativeWhole?.[lane-22])){protectedChanges++;continue;}
   if(lane>=22&&lane<24&&before===2){tiesPreserved++;continue;}
   row.gates[step]=after;changes.push({field:'gate',owner:lane,step,before,after});
  }
  const resultingHits=row.gates.slice(0,steps).filter(v=>v===1).length;
  summaries.push({lane,steps,requestedHits:hits,resultingHits,rotation,protectedChanges,tiesPreserved,exact:row.gates.slice(0,steps).every((v,i)=>v===mask[i])});
 }
 return {version:1,kind:'euclidean-gates',changes,summaries,output};
}
