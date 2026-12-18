// SPDX-License-Identifier: GPL-3.0-only
// Private page-session envelope, independent of native route/clock counters.
export function retireRouterSession(router){
 router.sessionManaged=true;router.sessionBinding=null;router.browserSession=0;
 router.send=()=>{throw Error('Router engine session is retired.');};
 router.engineReset();
}
export function bindRouterSession(router,{generation,identity,send}){
 if(!Number.isInteger(generation)||generation<1||generation>0xffffffff||!identity||typeof identity!=='object'||typeof send!=='function')throw Error('Invalid router session binding.');
 if(router.sessionBinding?.identity===identity&&router.browserSession===generation)return false;
 router.retireSession();const binding={generation,identity,send};router.sessionBinding=binding;router.browserSession=generation;
 router.send=message=>{
  if(router.sessionBinding!==binding)throw Error('Router engine session changed.');
  if(message.session!==undefined&&message.session!==generation)throw Error('Foreign router session.');
  if(send({...message,session:generation})===false)throw Error('Router engine session is unavailable.');
 };
 return true;
}
export function routerSessionAccepts(router,message){
 if(!router.sessionManaged)return true;if(!router.sessionBinding)return false;
 const generation=message?.session??(['frame','buttons'].includes(message?.type)?message.generation:undefined);
 return generation===router.browserSession;
}
export function routerFrameAccepts(router,generation){return !router.sessionManaged||!!router.sessionBinding&&generation===router.browserSession;}
