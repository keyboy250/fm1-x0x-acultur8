// SPDX-License-Identifier: GPL-3.0-only
// Pure form of the preserved drum-preview loop; native descriptor availability
// and current audio-owner values remain inputs rather than invented parameters.
import {parameterRank,boundedKnobProposal} from './sound-send-preview.mjs';
export function previewDrums(rows,audio,{selected,field,seed,amount,locks}){
 const index=field==='tune'?0:1,limit=index?8:4,eligible=[],liveMismatch=[];let unavailable=0,protectedSounds=0;
 for(const lane of selected){
  const row=rows[lane],before=row[4+index];
  if(row[2+index]===255){unavailable++;continue;}
  if(!Number.isInteger(before)||before<0||before>127)throw Error('Invalid native drum readback.');
  if(locks[lane]){protectedSounds++;continue;}
  if(audio[lane*2+index]!==before){liveMismatch.push(lane);continue;}
  eligible.push({lane,before,after:boundedKnobProposal(before,seed,lane,limit),rank:parameterRank(seed,lane)});
 }
 eligible.sort((a,b)=>a.rank-b.rank||a.lane-b.lane);
 return {unavailable,protectedSounds,liveMismatch,changes:eligible.slice(0,amount).map(({lane,before,after})=>({lane,field,before,after}))};
}
