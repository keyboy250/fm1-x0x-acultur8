// SPDX-License-Identifier: GPL-3.0-only
import {crc32, followQuery, decodeFollow} from './follow-control.mjs';
import {runtimeFields} from './runtime-fields.mjs';
export const firmware = 9000180;
export const stampFields = ['revision','queue_written','queue_read','transport_epoch','remote_generation'];
export const pages = {
  0:['cc_map','query_abi','feature_bits','source_count','firmware_identity'],
  25:['audio_status_abi','audio_status_magic','master_target_q12','master_owner','master_adc_present','master_pickup_pending','master_adc_movement_anchor_q12','usb_full_saved','usb_full_applied','analog_master_target_zero','usb_master_target_zero','playing','transport_pending_mask'],
  31:['stack_status_abi','stack_status_magic','stack_flags','irq_used_bytes','irq_capacity_bytes','core1_used_bytes','core1_capacity_bytes']
};
const uint = (v,max) => Number.isInteger(v) && v>=0 && v<=max;
export function word(n) {if(!uint(n,0xffffffff))throw Error('Invalid uint32');return Array.from({length:5},(_,i)=>(n>>>(7*i))&127);}
export function number(a,i) {if(a[i+4]>15)throw Error('Overflow uint32');let n=0;for(let j=0;j<5;j++)n|=a[i+j]<<(7*j);return n>>>0;}
export function specification(input) {
  if(!input || typeof input!=='object')throw Error('Named read required');
  const {kind}=input;
  const allowed=kind==='runtime'?['kind','lane']:kind==='page'?['kind','page','index']:['kind'];
  if(Object.keys(input).some(k=>!allowed.includes(k)))throw Error('Unknown read field');
  if(kind==='follow'||kind==='first-reject')return {kind};
  if(kind==='runtime'&&uint(input.lane,23))return {kind,lane:input.lane};
  if(kind==='page'){
    const {page,index=0}=input;
    if(!uint(page,97)||!uint(index,127))throw Error('Invalid page/index');
    if(([0,25,31,32,97].includes(page)&&index===0))return {kind,page,index};
    // Only actual settings chunks, including the final short chunk, are admitted.
    if(page>=33&&page<=96){const section=Math.floor((page-33)/16),chunk=((page-33)%16)*128+index;
      if(chunk*64<[32472,12928,936,16128][section])return {kind,page,index};}
  }
  throw Error('Read is not on the observer allowlist');
}
export function request(input,token) {
  const s=specification(input);if(!uint(token,127)||!token)throw Error('Token 1..127 required');
  if(s.kind==='follow')return followQuery(token);
  if(s.kind==='first-reject')return Uint8Array.of(240,125,70,76,55,1,token,3,247);
  return Uint8Array.from([240,125,70,76,s.kind==='runtime'?50:51,1,token,...(s.kind==='runtime'?[s.lane]:[0,s.page,s.index]),247]);
}
export function assertReadOnlyFrame(frame) {
  const a=Array.from(frame);let s;
  if(a[4]===50&&a.length===9)s={kind:'runtime',lane:a[7]};
  if(a[4]===51&&a.length===11&&a[7]===0)s={kind:'page',page:a[8],index:a[9]};
  if(a[4]===55&&a.length===9&&a[7]===0)s={kind:'follow'};
  if(a[4]===55&&a.length===9&&a[7]===3)s={kind:'first-reject'};
  if(!s || !request(s,a[6]).every((b,i)=>b===a[i]))throw Error('Forbidden MIDI transmission');
  return s;
}
export function correlated(frame,input,token) {
  const a=Array.from(frame),q=Array.from(request(input,token));
  const n=input.kind==='page'?10:8;
  return a.length>=n && q.slice(0,n).every((v,i)=>a[i]===v);
}
function checked(frame) {
  const a=Array.from(frame);
  if(a.length>512||a[0]!==240||a.at(-1)!==247||a.slice(1,-1).some(v=>!uint(v,127)))throw Error('Malformed SysEx reply');
  const b=a.slice(1,-1);if(b.length<13||number(b,b.length-5)!==crc32(b.slice(0,-5)))throw Error('Reply CRC mismatch');
  return b;
}
export function decode(frame,input,token,expectedFirmware=firmware) {
  const s=specification(input);if(!correlated(frame,s,token))throw Error('Uncorrelated reply');
  if(s.kind==='follow'){
    const v=decodeFollow(frame,token,0);
    if(v.status!==0||v.firmware!==expectedFirmware||v.flags>15||v.master>4096||v.playing>1||v.transportPending>31)throw Error('Invalid or refused Follow read');
    return v;
  }
  const b=checked(frame),isRuntime=s.kind==='runtime',status=isRuntime?7:9,offset=status+2;
  if(s.kind==='first-reject'){
    if(b.length!==89||b[7]!==0||b[8]!==15)throw Error('Unsupported first-rejection layout');
    const words=Array.from({length:15},(_,i)=>number(b,9+i*5));
    const [abi,identity,parentTag]=words;
    const stageStatusIndex=words[6],deltaTicks=words[8],periodTicks=words[9],flags=words[14];
    if(abi!==0x10001||identity!==expectedFirmware||flags>127)throw Error('Invalid first-rejection ABI or identity');
    if(!(flags&1))return {valid:false};
    const stage=stageStatusIndex&255,kernelStatus=(stageStatusIndex>>>8)&255,edge=(stageStatusIndex>>>16)&255;
    if(parentTag>>>16||(parentTag&255)!==2||stageStatusIndex>>>24||stage<1||stage>14
       ||(stage===11?(kernelStatus<1||kernelStatus>7):kernelStatus!==0)
       ||(stage===11&&kernelStatus>=6&&edge>1))throw Error('Invalid first-rejection context');
    return {valid:true,stage,kernelStatus,edge:edge===255?null:edge,deltaTicks,periodTicks};
  }
  if(b[status]!==0)throw Error('Device refused read; session retired');
  const count=b[status+1];
  if(count>64||b.length!==offset+count*5+5)throw Error('Invalid reply word count');
  const words=Array.from({length:count},(_,i)=>number(b,offset+i*5));
  if(isRuntime){
    if(count!==runtimeFields.length)throw Error('Unsupported runtime layout');
    const v=Object.fromEntries(runtimeFields.map((k,i)=>[k,words[i]]));
    if(v.requested_lane!==s.lane||v.playing_pattern>=32||![...Array(24).keys(),255].includes(v.recipe_lane)||v.playing>1)throw Error('Invalid runtime context');
    for(const k of ['active_length','stored_part_length','variation_length','capture_count','capture_length'])if(v[k]>64)throw Error('Invalid runtime length');
    if(v.capture_prefix_valid&&(v.capture_count>v.capture_length||!v.capture_owner_matches))throw Error('Invalid capture ownership');
    return v;
  }
  if(!pages[s.page]){
    if(count<5||count>24)throw Error('Invalid settings page');
    if(s.page===32&&(count!==24||words[5]!==1||words[6]!==0x3153444c||words[7]!==firmware||words.slice(8,12).some((n,i)=>n!==[32472,12928,936,16128][i])||words[15]!==28))throw Error('Unsupported complete-settings layout');
    if(s.page===97&&count!==12)throw Error('Invalid runtime settings page');
    return words;
  }
  const names=[...stampFields,...pages[s.page]];
  if(count!==names.length)throw Error('Unsupported status layout');
  const v=Object.fromEntries(names.map((k,i)=>[k,words[i]]));
  if(s.page===0&&(v.firmware_identity!==expectedFirmware||v.query_abi!==1||v.source_count!==3))throw Error('Unsupported firmware/capability ABI');
  if(s.page===25){
    if(v.audio_status_abi!==1||v.audio_status_magic!==0x31535541||v.master_target_q12>4096||v.master_owner>5||v.transport_pending_mask>31)throw Error('Invalid audio status');
    for(const k of pages[25].slice(4).filter(k=>!['master_adc_movement_anchor_q12','transport_pending_mask'].includes(k)))if(v[k]>1)throw Error('Invalid audio boolean');
    const anchor=v.master_adc_movement_anchor_q12;
    if((anchor>4096&&anchor!==8191)||(!v.master_adc_present&&(anchor!==8191||v.master_pickup_pending))||(v.master_owner===0&&v.master_pickup_pending))throw Error('Invalid ADC anchor');
    if(v.analog_master_target_zero!==Number(v.master_target_q12===0)||v.usb_master_target_zero!==Number(v.master_target_q12===0&&!v.usb_full_applied))throw Error('Inconsistent MASTER status');
  }
  if(s.page===31){
    if(v.stack_status_abi!==1||v.stack_status_magic!==0x314b5453||v.stack_flags>3)throw Error('Invalid stack status');
    for(const [name,bit,capacity] of [['irq',1,7936],['core1',2,2816]]){
      const used=v[name+'_used_bytes'],size=v[name+'_capacity_bytes'],valid=Boolean(v.stack_flags&bit);
      if(used%4||used>size||![0,capacity].includes(size)||(valid&&size!==capacity)||(!valid&&used)||(name==='irq'&&!valid&&size))throw Error('Invalid stack observation');
      v[name+'_observed_used_bytes']=valid?used:null;
    }
  }
  return v;
}
