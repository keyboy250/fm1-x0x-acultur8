// Isolated browser preview. Rows contain native gate values (REST/NOTE/TIE
// on the two synths) and lane lengths. Shared kit accents have one owner.
const laneCount = 25;
const isSynth = lane => lane === 22 || lane === 23;
const capacity = (lane, pattern) => lane === 24 && !pattern.independentLanes ? 32 : 64;
const integer = (value, low, high) => Number.isInteger(value) && value >= low && value <= high;

function validatePattern(pattern) {
  if (pattern?.nativeWhole !== undefined && (!Array.isArray(pattern.nativeWhole) ||
      pattern.nativeWhole.length !== 2 || !Array.from(pattern.nativeWhole).every(v => typeof v === 'boolean')))
    throw Error('Invalid inherited synth lock state.');
  if (!Array.isArray(pattern?.rows) || pattern.rows.length !== laneCount)
    throw Error('Expected 25 sound lanes.');
  pattern.rows.forEach((row, lane) => {
    if (!integer(row.length, 1, capacity(lane, pattern)) || !Array.isArray(row.gates) ||
        row.gates.length !== capacity(lane, pattern) ||
        !Array.from(row.gates).every(v => integer(v, 0, isSynth(lane) ? 2 : 1)))
      throw Error('Invalid gate row for lane ' + lane);
  });
  if (!Array.isArray(pattern.accents) || pattern.accents.length !== 4 ||
      !Array.from(pattern.accents).every(row => Array.isArray(row) && row.length === 64 &&
        Array.from(row).every(v => integer(v, 0, 1)))) throw Error('Invalid accent rows.');
}

// Reproducible across JS engines. The source step identity breaks rank ties.
function rank(seed, identity) {
  let x = (seed ^ Math.imul(identity + 1, 0x9e3779b9)) >>> 0;
  x = Math.imul(x ^ (x >>> 16), 0x7feb352d);
  x = Math.imul(x ^ (x >>> 15), 0x846ca68b);
  return (x ^ (x >>> 16)) >>> 0;
}

export function previewRhythm(pattern, {seed, amount, lanes, field, locked}) {
  validatePattern(pattern);
  if(field==='slide' && (!Array.isArray(pattern.slides)||pattern.slides.length!==2||
      !Array.from(pattern.slides).every(row=>Array.isArray(row)&&row.length===64&&Array.from(row).every(v=>integer(v,0,1)))))
    throw Error('Invalid synth slide rows.');
  if (!integer(seed, 0, 0xffffffff) || !integer(amount, 0, 1600) ||
      !Array.isArray(lanes) || !lanes.length || !Array.from(lanes).every(n => integer(n, 0, 24)) ||
      new Set(lanes).size !== lanes.length || !['gate','accent','slide','length','rate'].includes(field) ||
      typeof locked !== 'function') throw Error('Invalid preview recipe.');
  const selected = new Set(lanes);
  const candidates = [];
  let protectedCells = 0, outsideScope = 0, tiesPreserved = 0;
  const timing=field==='length'||field==='rate';
  if(timing && !pattern.laneTimingActive)throw Error('Enable independent lane timing before previewing timing changes.');
  function consider(owner, step, affected) {
    if (affected.some(lane => !selected.has(lane) || step >= pattern.rows[lane].length)) {
      outsideScope++; return;
    }
    for (const lane of affected) {
      if (isSynth(lane) && pattern.nativeWhole?.[lane-22]) { protectedCells++; return; }
      const state = locked(field, lane, step);
      if (typeof state !== 'boolean') throw Error('Lock readback unavailable.');
      if (state) { protectedCells++; return; }
    }
    if (field !== 'accent' && isSynth(owner) && pattern.rows[owner].gates[step] === 2) {
      tiesPreserved++; return;
    }
    if(field==='slide' && pattern.rows[owner].gates[step]!==1)return;
    const identity = owner * 64 + step;
    candidates.push({owner, step, identity, rank: rank(seed, identity)});
  }
  if(timing){
    for(const lane of selected){
      const row=pattern.rows[lane],lock=locked(field,lane,0);
      if(typeof lock!=='boolean')throw Error('Timing lock readback unavailable.');
      if(lock || (isSynth(lane)&&pattern.nativeWhole?.[lane-22])){protectedCells++;continue;}
      if(!integer(row.rate,0,28)||!integer(row.allowedRates,1,0x1fffffff))throw Error('Invalid timing readback.');
      const before=row[field];
      // Keep length variation within four steps. Rate candidates come from the firmware policy.
      const alternatives=field==='length'?
        Array.from({length:9},(_,i)=>before+i-4).filter(n=>n!==before&&integer(n,1,64)):
        Array.from({length:29},(_,i)=>i).filter(n=>n!==before&&(row.allowedRates&(1<<n)));
      if(!alternatives.length)continue;
      const identity=lane;
      candidates.push({owner:lane,identity,rank:rank(seed,identity),before,
        after:alternatives[rank(seed^0xa511e9b3,identity)%alternatives.length]});
    }
  }else if (field !== 'accent') {
    for (const lane of selected) {
      if(field==='slide'&&!isSynth(lane))continue;
      for (let step = 0; step < pattern.rows[lane].length; step++) consider(lane, step, [lane]);
    }
  } else {
    const owners = [Array.from({length:11}, (_,i)=>i),Array.from({length:11}, (_,i)=>i+11),[22],[23]];
    owners.forEach((affected, owner) => {
      if (!affected.some(lane => selected.has(lane))) return;
      for (let step=0;step<64;step++) consider(owner, step, affected);
    });
  }
  candidates.sort((a,b)=>a.rank-b.rank || a.identity-b.identity);
  const output = {...pattern,
    rows:pattern.rows.map(row=>({...row,gates:[...row.gates]})),
    accents:pattern.accents.map(row=>[...row])};
  if(pattern.nativeWhole)output.nativeWhole=[...pattern.nativeWhole];
  if(pattern.witness)output.witness=[...pattern.witness];
  if(pattern.slides)output.slides=pattern.slides.map(row=>[...row]);
  const changes = candidates.slice(0,amount).map(({owner,step,before:prior,after}) => {
    if(timing){output.rows[owner][field]=after;return {field,owner,before:prior,after};}
    const row = field==='slide'?output.slides[owner-22]:field === 'gate' ? output.rows[owner].gates : output.accents[owner];
    const before = row[step]; row[step] = 1-before;
    return {field,owner,step,before,after:row[step]};
  });
  return {version:1,seed,eligible:candidates.length,protectedCells,outsideScope,tiesPreserved,changes,output};
}
