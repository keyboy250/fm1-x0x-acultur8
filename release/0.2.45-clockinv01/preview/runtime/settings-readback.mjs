// Read-only command51 pages. Shared by browser UI, worklet tests and PC tooling.
export const SETTINGS_MAGIC=0x3153444c;
export const sectionNames=['project','widerLocks','hierarchy','euclidean','runtimeSettings'];
const sectionSizes=[32472,12928,936,16128,28];
function fnv(sections){let h=2166136261;for(const a of sections)for(const b of a)h=Math.imul(h^b,16777619)>>>0;return h;}
export const fingerprint=sections=>fnv(sections.slice(0,4));
export const normalizedFingerprint=d=>fnv([d.sections[4],d.sections[0].slice(d.meta[15]),...d.sections.slice(1,4)]);
const equal=(a,b)=>a.length===b.length&&a.every((v,i)=>v===b[i]);
export function validateDump(d){
 if(d?.format!=='FM1-LIVE-SETTINGS-1'||!Array.isArray(d.meta)||d.meta.length!==24||d.meta[5]!==1||d.meta[6]!==SETTINGS_MAGIC||d.meta[7]!==9000245)throw Error('Unsupported settings dump/schema');
 if(!d.meta.every(n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff)||!Array.isArray(d.sections)||d.sections.length!==5)throw Error('Malformed dump');
 for(let i=0;i<5;i++){const a=d.sections[i],n=d.meta[i===4?15:8+i];if(n!==sectionSizes[i]||!Array.isArray(a)||a.length!==n||!a.every(n=>Number.isInteger(n)&&n>=0&&n<256))throw Error('Incomplete or invalid section '+i);}
 if(fingerprint(d.sections)!==d.meta[14])throw Error('Dump fingerprint does not match metadata');
 if(normalizedFingerprint(d)!==d.meta[22])throw Error('Runtime settings fingerprint does not match metadata');
 return d;
}
export async function captureSettings(read,onProgress=()=>{}){
 const before=Array.from(await read(32,0));
 if(before.length!==24||before[5]!==1||before[6]!==SETTINGS_MAGIC||before[7]!==9000245)throw Error('Core does not provide the settings readout');
 const sections=[],stamp=before.slice(0,5),runtimeBefore=Array.from(await read(97,0));let done=0,total=before.slice(8,12).reduce((a,n)=>a+Math.ceil(n/64),0);
 if(!equal(runtimeBefore.slice(0,5),stamp)||runtimeBefore.length!==12||before[15]!==28)throw Error('Invalid runtime settings page');
 for(let s=0;s<4;s++){
  const size=before[8+s];if(!Number.isInteger(size)||size<0||size>131072)throw Error('Invalid section size');
  const bytes=[];
  for(let off=0;off<size;off+=64){
   const chunk=off/64,w=Array.from(await read(33+s*16+(chunk>>7),chunk&127)),n=Math.min(64,size-off);
   if(!equal(w.slice(0,5),stamp)||w[5]!==n||w.length!==6+Math.ceil(n/4))throw Error('Settings changed or incomplete page; discard capture');
   for(let j=0;j<n;j++)bytes.push((w[6+(j>>2)]>>>((j&3)*8))&255);
   if(++done%64===0)onProgress(done,total);
  }sections.push(bytes);
 }
 const runtimeAfter=Array.from(await read(97,0)),after=Array.from(await read(32,0));if(!equal(before,after)||!equal(runtimeBefore,runtimeAfter))throw Error('Settings changed during read; discard capture');
 const runtime=[];for(let j=0;j<28;j++)runtime.push((runtimeBefore[5+(j>>2)]>>>((j&3)*8))&255);sections.push(runtime);
 const result={format:'FM1-LIVE-SETTINGS-1',meta:before,sections};validateDump(result);onProgress(total,total);return result;
}
const bits=[1,7,6,6,5,1,2,7,8,7,7,4,1,2,7,8,6,6,4,1,2,7,8,6,6,4,1,2,7,8,5,5,4];
const lows=[0,0,1,0,0,0,0,1,0,0,0,2,0,0,1,0,1,1,2,0,0,1,0,0,0,2,0,0,1,0,0,0,2];
export function decodeVoice(a){
 if(a.length!==21||(a[20]&224))throw Error('Invalid packed voice');let at=0;
 const v=bits.map((n,i)=>{let x=0;for(let j=0;j<n;j++,at++)x|=((a[at>>3]>>(at&7))&1)<<j;return x+lows[i];});
 for(let q=0;q<4;q++)v[6+q*7]|=((a[20]>>(q+1))&1)<<2;return v;
}
const baseFields=['playMode','hits','length','rotate','rate'],lfoNames=['hits','length','rotate','rate'],lfoFields=['enabled','shape','period','phase','low','high','levelsOrRounding'];
const voiceNames=['909.kick','909.snare','909.lowTom','909.midTom','909.highTom','909.rim','909.clap','909.closedHat','909.openHat','909.crash','909.ride','808.kick','808.snare','808.lowTom','808.midTom','808.highTom','808.rim','808.clap','808.cowbell','808.cymbal','808.openHat','808.closedHat','synth1','synth2'];
function value(bytes,offset,size,type=''){const a=bytes.slice(offset,offset+size);if(size>4)return a;const b=Uint8Array.from(a),dv=new DataView(b.buffer);if(type==='float'&&size===4)return dv.getFloat32(0,true);if(type.startsWith('int')||type==='signed char')return size===1?dv.getInt8(0):size===2?dv.getInt16(0,true):dv.getInt32(0,true);return size===1?b[0]:size===2?dv.getUint16(0,true):size===4?dv.getUint32(0,true):a;}
export function compareSettings(live,baseline,schema){
 validateDump(live);validateDump(baseline);
 if(schema?.firmware!==live.meta[7]||schema?.types?.project_t?.size!==live.meta[8]||schema?.types?.sx_table?.size!==live.meta[10])throw Error('Field schema/layout mismatch');
 if(live.meta[13]!==1)throw Error('Device has no verified saved checkpoint');
 if(!equal(live.meta.slice(7,12),baseline.meta.slice(7,12)))throw Error('Firmware/layout mismatch');
 if(baseline.meta[13]!==1||baseline.meta[23]!==0||baseline.meta[12]!==baseline.meta[14]||baseline.meta[14]!==live.meta[12])throw Error('Baseline is not the device’s saved checkpoint; comparison refused');
 const changes=[];
 function region(s,type){
  const a=baseline.sections[s],b=live.sections[s],covered=new Uint8Array(a.length);
  const differs=(off,n)=>{for(let i=off;i<off+n;i++)if(a[i]!==b[i])return true;return false;};
  function walk(t,off,path){const obj=schema?.types?.[t];if(!obj)return;
   for(const f of obj.fields){const dims=f.dims||[],count=dims.reduce((x,n)=>x*n,1),stride=f.size/count;
    for(let i=0;i<count;i++){const at=off+f.offset+i*stride;let name=path+'.'+f.name;if(dims.length){let v=i;const indexes=[];for(let j=dims.length-1;j>=0;j--){indexes.unshift(v%dims[j]);v=Math.floor(v/dims[j]);}name+=indexes.map(n=>'['+n+']').join('');}
     if(f.record&&schema.types[f.record]){if(differs(at,stride))walk(f.record,at,name);else covered.fill(1,at,at+stride);}
     else {covered.fill(1,at,at+stride);if(differs(at,stride))changes.push({path:name,section:s,offset:at,before:value(a,at,stride,f.base),after:value(b,at,stride,f.base),beforeBytes:a.slice(at,at+stride),afterBytes:b.slice(at,at+stride)});}
    }
   }
  }
  if(type&&schema?.types?.[type]?.size===a.length)walk(type,0,sectionNames[s]);
  for(let i=0;i<a.length;i++)if(!covered[i]&&a[i]!==b[i])changes.push({path:sectionNames[s]+'.rawByte['+i+']',section:s,offset:i,before:a[i],after:b[i],raw:true});
 }
 region(0,'project_t');region(2,'sx_table');region(4,'settings_t');
 // Widened gate/accent/slide bitplanes share the native ml_location layout.
 for(let byte=0;byte<12928;byte++){const a=baseline.sections[1][byte],b=live.sections[1][byte],delta=a^b;if(!delta)continue;
  for(let bit=0;bit<8;bit++)if(delta&(1<<bit)){
   let n=byte*8+bit,pattern,voice,step,field;
   if(byte<6144){field='gateLock';pattern=Math.floor(n/(24*64));voice=Math.floor(n/64)%24;step=n%64;}
   else if(byte<6272){n-=6144*8;field='gateLock';pattern=Math.floor(n/32);voice=24;step=n%32;}
   else if(byte<12416){n-=6272*8;field='accentLock';pattern=Math.floor(n/(24*64));voice=Math.floor(n/64)%24;step=n%64;}
   else {n-=12416*8;field='slideLock';pattern=Math.floor(n/(2*64));voice=22+Math.floor(n/64)%2;step=n%64;}
   changes.push({path:'patterns['+(pattern+1)+'].'+(voice===24?'legacyReservedPart':voiceNames[voice])+'.steps['+(step+1)+'].'+field,section:1,offset:byte,bit,before:(a>>bit)&1,after:(b>>bit)&1});
  }
 }
 const a=baseline.sections[3],b=live.sections[3];if(a.length!==768*21)throw Error('Unsupported Euclidean bank');
 for(let i=0;i<768;i++){const before=decodeVoice(a.slice(i*21,i*21+21)),after=decodeVoice(b.slice(i*21,i*21+21));for(let f=0;f<33;f++)if(before[f]!==after[f]){const q=Math.floor((f-5)/7),field=f<5?baseFields[f]:'lfo.'+lfoNames[q]+'.'+lfoFields[(f-5)%7];changes.push({path:'patterns['+(Math.floor(i/24)+1)+'].'+voiceNames[i%24]+'.euclidean.'+field,before:before[f],after:after[f]});}}
 return {format:'FM1-CHECKPOINT-COMPARISON-1',complete:true,checkpointFingerprint:live.meta[12],liveFingerprint:live.meta[14],checkpointNormalizedFingerprint:baseline.meta[22],liveNormalizedFingerprint:live.meta[22],rawProjectMatchesCheckpoint:live.meta[12]===live.meta[14],matches:changes.length===0,changeCount:changes.length,changes,unmappedChanges:changes.filter(c=>c.raw).length};
}
