// SPDX-License-Identifier: GPL-3.0-only
// Storage copies precede engine replacement; only the existing native loader
// can admit a project. Browser X0XP1 framing alone is never native acceptance.
export class ProjectRecovery{
 constructor({store,getSession,getWasm,owned,idle,validateOffline=null,validationTimeoutMs=30000}){if(!Number.isFinite(validationTimeoutMs)||validationTimeoutMs<=0)throw Error('Invalid native validation deadline.');Object.assign(this,{store,getSession,getWasm,owned,idle,validateOffline,validationTimeoutMs});this.busy=false;}
 async validateCold(image){
  const controller=new AbortController();let timer;
  try{return await Promise.race([
   Promise.resolve().then(()=>this.validateOffline(image,{signal:controller.signal})),
   new Promise((resolve,reject)=>{timer=setTimeout(()=>{const error=Error('Native validation timed out. Original saved data was kept. Review the file and try again.');reject(error);controller.abort(error);},this.validationTimeoutMs);})
  ]);}finally{clearTimeout(timer);}
 }
 async reset(){
  if(this.busy)throw Error('Wait for the current recovery operation.');this.busy=true;let plan;
  try{
   this.owned();this.idle();const session=this.getSession(),generation=session?.generation,port=session?.port;
   plan=await this.store.prepareReset();this.owned();this.idle();
   if(session!==this.getSession()||session&&(session.port!==port||session.generation!==generation||session.loading||session.closed))throw Error('Engine session changed. Review reset again.');
   if(session){await session.replace(this.getWasm(),this.store.resetBytes(plan),0,{savedIdle:true});this.owned();if(session!==this.getSession()||session.closed||session.loading||session.generation!==generation+1)throw Error('Reset engine acknowledgement changed.');}
   return await (this.store.finishResetDurable?.(plan,()=>{try{this.owned();return session===this.getSession()&&(!session||!session.closed&&!session.loading&&session.generation===generation+1);}catch{return false;}})??this.store.finishReset(plan));
  }catch(error){if(plan)this.store.discardReset(plan);throw error;}
  finally{this.busy=false;}
 }
 restore(key){return this.replaceSaved(()=>this.store.prepareRestore(key));}
 importImage(image){return this.replaceSaved(()=>this.store.prepareImport(image));}
 async replaceSaved(prepare){
  if(this.busy)throw Error('Wait for the current recovery operation.');this.busy=true;
  let plan,engineRestored=false,nativeValidated=false;
  try{
   this.owned();this.idle();const session=this.getSession(),generation=session?.generation,port=session?.port;
   if(session&&(session.loading||session.closed||!generation)||!session&&!this.validateOffline)throw Error('Switch on a stopped emulator before restoring.');
   plan=await prepare();this.owned();this.idle();
   if(session!==this.getSession()||session&&(session.port!==port||session.generation!==generation||session.loading||session.closed))throw Error('Engine session changed. Choose the recovery copy again.');
   const image=this.store.restoreBytes(plan);
   if(!session){
    const validated=await this.validateCold(image.slice());if(validated?.nativeValidated!==true||validated.bytes!==image.length)throw Error('Native validation acknowledgement unavailable.');
    nativeValidated=true;
    this.owned();this.idle();if(this.getSession()!==null)throw Error('Engine started during file validation. Review again.');
    const saved=await (this.store.finishRestoreDurable?.(plan,()=>{try{this.owned();return this.getSession()===null;}catch{return false;}})??this.store.finishRestore(plan));return {engineRestored:false,nativeValidated:true,saved,bytes:image.length};
   }
   await session.replace(this.getWasm(),image,0,{savedIdle:true});engineRestored=true;nativeValidated=true;this.owned();
   if(session!==this.getSession()||session.closed||session.loading||session.generation!==generation+1)throw Error('Recovery engine acknowledgement changed.');
   const saved=await (this.store.finishRestoreDurable?.(plan,()=>{try{this.owned();return session===this.getSession()&&!session.closed&&!session.loading&&session.generation===generation+1;}catch{return false;}})??this.store.finishRestore(plan));return {engineRestored:true,saved,bytes:image.length};
  }catch(caught){
   const error=caught instanceof Error?caught:Error(String(caught));
   if(plan){if(nativeValidated){const held=this.store.holdRestore(plan,error);if(held){error.recoveryKey=held.key;error.pendingRecovery=held.pending;}}this.store.discardRestore(plan);}
   error.engineRestored=engineRestored;error.nativeValidated=nativeValidated;throw error;
  }
  finally{this.busy=false;}
 }
}
