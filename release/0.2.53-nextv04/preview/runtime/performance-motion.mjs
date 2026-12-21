// SPDX-License-Identifier: GPL-3.0-only
export function performanceMotionSnapshot(processor,base){
 const ex=processor.ex;if(typeof ex?.web_performance_motion_snapshot!=='function'||!Number.isInteger(processor.loadGeneration)||processor.loadGeneration<=0||processor.loadGeneration>0xffffffff||base?.abi!==1||base.generation!==processor.loadGeneration||!Array.isArray(base.readback)||base.readback.length!==16||base.readback[0]!==1)return null;
 const p=ex.web_performance_motion_snapshot(),buffer=ex.memory?.buffer;
 if(!(buffer instanceof ArrayBuffer)&&!(typeof SharedArrayBuffer!=='undefined'&&buffer instanceof SharedArrayBuffer))return null;
 if(!Number.isInteger(p)||p<=0||(p&3)||p+204>buffer.byteLength)return null;
 const w=new Uint32Array(buffer,p,51),f=new Float32Array(buffer,p,51);
 if(w[0]!==0||w[1]!==1||w[2]!==200||!base.readback.every((v,i)=>v===w[3+i]))return null;
 const gain=Array.from(f.subarray(23,47)),fraction=f[21];
 if(!gain.every(v=>Number.isFinite(v)&&v>=0&&v<=1)||!Number.isFinite(fraction)||fraction<0||fraction>=1||(w[22]&0xff000000))return null;
 return {version:1,bytes:200,generation:processor.loadGeneration,state:Array.from(w.subarray(3,19)),appliedClock:w[19],appliedRunEpoch:w[20],fraction,movingMask:w[22],gain,launchTick:Array.from(w.subarray(47,51))};
}
