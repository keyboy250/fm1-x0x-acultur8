// Version 1. Only selected, active arrangement blocks may change.
const uint=(n,max)=>Number.isInteger(n)&&n>=0&&n<=max;
function mix(seed,block){
  let n=seed^Math.imul(block+1,0x9e3779b9);
  n=Math.imul(n^(n>>>16),0x85ebca6b);
  return (n^(n>>>13))>>>0;
}
export function progressionPreview(source,recipe){
  const {blocks,degreeMask}=source;
  const {field,selected,seed,amount,locked,includeEmpty=false}=recipe;
  if(!Array.isArray(blocks)||blocks.length>192||!uint(degreeMask,255)||!(degreeMask&1)||
      !Array.isArray(selected)||!selected.length||new Set(selected).size!==selected.length||
      !Array.from(selected).every(b=>uint(b,blocks.length-1))||!uint(seed,0xffffffff)||
      !uint(amount,192)||!['degree','duration'].includes(field)||typeof locked!=='function'||
      typeof includeEmpty!=='boolean')throw Error('Invalid progression selection.');
  const output=Array.from(blocks,b=>{
    if(!b||!uint(b.degree,7)||!(degreeMask&(1<<b.degree))||!uint(b.duration-1,31))
      throw Error('Invalid progression block.');
    return {...b};
  });
  const eligible=[];let protectedBlocks=0,skipped=0;
  for(const block of selected){
    const lock=locked(field,block);
    if(typeof lock!=='boolean')throw Error('Lock state unavailable.');
    if(lock){protectedBlocks++;continue;}
    const before=blocks[block][field];
    const alternatives=field==='duration'?
      [before-2,before-1,before+1,before+2].filter(n=>n>=1&&n<=32):
      Array.from({length:7},(_,i)=>i+1).filter(n=>(before!==0||includeEmpty)&&n!==before&&(degreeMask&(1<<n)));
    if(!alternatives.length){skipped++;continue;}
    eligible.push({block,before,after:alternatives[mix(seed^0x51a7,block)%alternatives.length],rank:mix(seed,block)});
  }
  eligible.sort((a,b)=>a.rank-b.rank||a.block-b.block);
  const changes=eligible.slice(0,amount).map(({block,before,after})=>{
    output[block][field]=after;return {block,field,before,after};
  });
  return {version:1,seed,output,changes,protectedBlocks,skipped};
}
