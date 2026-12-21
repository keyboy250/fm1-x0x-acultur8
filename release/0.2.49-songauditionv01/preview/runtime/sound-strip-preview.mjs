// Cutoff-only preview. Three equal-tempered semitone offsets in Q16.
const ratios=[69433,73562,77936];
const fields={highpass:{index:0,flag:2},lowpass:{index:1,flag:4}};
const within=(n,low,high)=>Number.isInteger(n)&&n>=low&&n<=high;
function rank(seed,lane){
  let n=seed^Math.imul(lane+1,0x9e3779b9);
  n=Math.imul(n^(n>>>16),0x85ebca6b);
  return (n^(n>>>13))>>>0;
}
function alternatives(hz){
  return [...new Set(ratios.flatMap(r=>[Math.round(hz*65536/r),Math.round(hz*r/65536)])
    .map(n=>Math.min(20000,Math.max(20,n))).filter(n=>n!==hz))];
}
export function previewStrips(rows,{selected,field,seed,amount,locks,includeBypassed=false}){
  if(!Object.hasOwn(fields,field)||!within(seed,0,0xffffffff)||!within(amount,0,25)||
     !Array.isArray(selected)||!selected.length||new Set(selected).size!==selected.length||
     !Array.from(selected).every(lane=>within(lane,0,24))||typeof includeBypassed!=='boolean'||
     !(locks instanceof Uint8Array)||locks.length!==25||locks.some(v=>v>1))throw Error('Invalid strip selection.');
  if(!Array.isArray(rows)||rows.length!==25||!Array.from(rows).every(row=>
    Array.isArray(row)&&row.length===6&&within(row[0],20,20000)&&within(row[1],20,20000)&&
    within(row[2],0,24)&&within(row[3],0,48)&&within(row[4],10,250)&&within(row[5],0,15)))
    throw Error('Invalid native strip state.');
  const {index,flag}=fields[field],eligible=[];let protectedStrips=0,bypassed=0;
  for(const lane of selected){
    if(locks[lane]){protectedStrips++;continue;}
    if(!includeBypassed&&(rows[lane][5]&(flag|1))!==(flag|1)){bypassed++;continue;}
    const before=rows[lane][index],choices=alternatives(before);
    eligible.push({lane,before,after:choices[rank(seed^0x45d9f3b,lane)%choices.length],rank:rank(seed,lane)});
  }
  eligible.sort((a,b)=>a.rank-b.rank||a.lane-b.lane);
  const output=rows.map(row=>[...row]);
  const changes=eligible.slice(0,amount).map(({lane,before,after})=>{
    output[lane][index]=after;return {lane,field,before,after};
  });
  return {version:1,seed,protectedStrips,bypassed,changes,output};
}
