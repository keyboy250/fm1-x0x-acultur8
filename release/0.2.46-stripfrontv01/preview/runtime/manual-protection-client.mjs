// SPDX-License-Identifier: GPL-3.0-only
const uint=n=>Number.isInteger(n)&&n>=0&&n<=0xffffffff;
const tuple=(a,n)=>Array.isArray(a)&&a.length===n&&a.every(uint);
const equal=(a,b)=>a.every((v,i)=>v===b[i]);
export class ManualProtectionClient{
 constructor(session){this.session=session;}
 identity(){const s=this.session;if(s.closed||s.loading||!s.generation)throw Error('Wait for a current engine session.');return {generation:s.generation,port:s.port};}
 current(identity){const s=this.session;if(s.closed||s.loading||s.generation!==identity.generation||s.port!==identity.port)throw Error('Engine session changed. Read protections again.');}
 async command(fields,identity){
  this.current(identity);
  const reply=await this.session.request('manual-protection-command',{abi:1,...fields});
  this.current(identity);
  if(reply.generation!==identity.generation||reply.result!==0||!tuple(reply.context,4))throw Error(reply.result===-8?'Project changed. Read protections again.':'Protection request refused ('+reply.result+').');
  return reply;
 }
 async read(queries=[],locals=[]){
  if(!Array.isArray(queries)||!Array.isArray(locals)||queries.length+locals.length>8192||!queries.every(a=>tuple(a,6))||!locals.every(a=>tuple(a,5)&&a[0]<=1))throw Error('Invalid protection read.');
  // Copy before the first await: caller edits cannot change later pages.
  const q=queries.map(a=>a.slice()),l=locals.map(a=>a.slice()),identity=this.identity();
  let qi=0,li=0,context;const values=[],localValues=[];
  do{
   const pageQ=q.slice(qi,qi+64),pageL=l.slice(li,li+64-pageQ.length);
   const reply=await this.command({op:'read',queries:pageQ,locals:pageL,...(context?{context}: {})},identity);
   if(!Array.isArray(reply.values)||reply.values.length!==pageQ.length||!Array.isArray(reply.locals)||reply.locals.length!==pageL.length||[...reply.values,...reply.locals].some(v=>v!==0&&v!==1)||context&&!equal(context,reply.context))throw Error('Invalid or stale protection readback.');
   context=reply.context.slice();values.push(...reply.values);localValues.push(...reply.locals);qi+=pageQ.length;li+=pageL.length;
  }while(qi<q.length||li<l.length);
  return {generation:identity.generation,context,values,locals:localValues};
 }
 async set(snapshot,local,value){
  if(!snapshot||!tuple(snapshot.context,4)||!tuple(local,5)||local[0]>1||!uint(value)||value>1)throw Error('Invalid protection edit.');
  const identity=this.identity();if(snapshot.generation!==identity.generation)throw Error('Engine session changed. Read protections again.');
  const reply=await this.command({op:'set',context:snapshot.context.slice(),local:local.slice(),value},identity);
  return {generation:identity.generation,context:reply.context.slice()};
 }
}
