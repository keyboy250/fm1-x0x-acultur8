// Per-sound wet sends use the native 0..127 scale. Preserve dry sounds unless
// the recipe explicitly includes them. One roll moves a send by at most 8.
const within=(v,lo,hi)=>Number.isInteger(v)&&v>=lo&&v<=hi;
export function parameterRank(seed,lane){
  let v=seed^Math.imul(lane+1,0x9e3779b9);
  v=Math.imul(v^(v>>>16),0x85ebca6b);
  return (v^(v>>>13))>>>0;
}
export function boundedKnobProposal(before,seed,lane,limit){
  const low=Math.max(0,before-limit),high=Math.min(127,before+limit);
  const candidate=low+parameterRank(seed^0xc74a,lane)%(high-low);
  return candidate>=before?candidate+1:candidate;
}
export function previewSends(rows,{selected,field,seed,amount,locks,includeDry=false}){
  if(!Array.isArray(rows)||rows.length!==25||!Array.from(rows).every(r=>Array.isArray(r)&&
      r.length===6&&within(r[4],0,127)&&within(r[5],0,127)))throw Error('Invalid send readback.');
  if(!Array.isArray(selected)||!selected.length||new Set(selected).size!==selected.length||
      !Array.from(selected).every(l=>within(l,0,24))||!['reverb','delay'].includes(field)||
      !within(seed,0,0xffffffff)||!within(amount,0,25)||typeof includeDry!=='boolean'||
      !(locks instanceof Uint8Array)||locks.length!==25||locks.some(v=>v>1))throw Error('Invalid send recipe.');
  const col=field==='reverb'?4:5,candidates=[];let protectedSounds=0,dry=0;
  for(const lane of selected){
    if(locks[lane]){protectedSounds++;continue;}
    const before=rows[lane][col];
    if(before===0&&!includeDry){dry++;continue;}
    const after=boundedKnobProposal(before,seed,lane,8);
    candidates.push({lane,before,after,rank:parameterRank(seed,lane)});
  }
  candidates.sort((a,b)=>a.rank-b.rank||a.lane-b.lane);
  const changes=candidates.slice(0,amount).map(({lane,before,after})=>({lane,field,before,after}));
  return {version:1,seed,changes,protectedSounds,dry};
}
