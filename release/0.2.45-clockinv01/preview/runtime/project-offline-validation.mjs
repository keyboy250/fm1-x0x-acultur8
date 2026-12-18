// SPDX-License-Identifier: GPL-3.0-only
// A disposable native instance admits cold recovery without opening an audio device.
import {decodeImage,restoreImage} from './project-image.mjs';
import {validateEngine} from './boot-input.mjs';
import {copySlots} from './user-slot-data.mjs';
import {preloadSlots} from './user-slot-worklet.mjs';
export async function validateSavedImage(wasm,value,samples,{signal}={}){
 signal?.throwIfAborted();
 const image=value.slice();decodeImage(image);const audio=copySlots(samples);let memory;
 const wasi={clock_time_get:(id,precision,out)=>{new DataView(memory.buffer).setBigUint64(out,0n,true);return 0;},fd_write:(fd,iov,n,out)=>{new DataView(memory.buffer).setUint32(out,0,true);return 0;},proc_exit:code=>{throw Error('Native validation exited ('+code+').');}};
 const stub=new Proxy(wasi,{get:(t,k)=>k in t?t[k]:()=>0}),env=new Proxy({},{get:()=>()=>0});
 const {instance}=await WebAssembly.instantiate(wasm,{wasi_snapshot_preview1:stub,env}),ex=instance.exports;memory=ex.memory;
 signal?.throwIfAborted();ex._initialize?.();validateEngine(ex);restoreImage(ex,image);preloadSlots(ex,audio);ex.web_master(0);ex.web_boot();
 if(ex.web_project_load_result()!==0)throw Error('Native loader refused this project. Original saved data was kept.');
 return {nativeValidated:true,bytes:image.length};
}
