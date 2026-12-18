/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
/* Fixed-lifetime live plane, published only under existing transport ownership.
 * Never bind a caller pointer or shadow. Readiness refuses pre-init/reset windows.
 * Note locks keep the existing canonical sl_table and ancestor semantics. */
extern uint8_t wider_lock_plane[12928];
extern volatile uint8_t wider_lock_ready;
static __attribute__((noinline)) int wrt_any(unsigned pattern,unsigned bass){
 unsigned slot=(pattern*24u+22u+bass)*8u,slide=(pattern*2u+bass)*8u;
 for(unsigned i=0;i<8;i++)if(wider_lock_plane[slot+i]|wider_lock_plane[6272u+slot+i]|wider_lock_plane[12416u+slide+i])return 1;
 return 0;
}
static __attribute__((noinline)) void wrt_guard(unsigned pattern,unsigned bass,const bpart_t *base,bpart_t *proposal){
 unsigned slot=(pattern*24u+22u+bass)*8u,slide=(pattern*2u+bass)*8u;
 for(unsigned byte=0;byte<8;byte++){
  unsigned gate=wider_lock_plane[slot+byte],accent=wider_lock_plane[6272u+slot+byte],tie=wider_lock_plane[12416u+slide+byte];
  if(!(gate|accent|tie))continue;
  for(unsigned bit=0;bit<8;bit++){
   unsigned mask=((gate>>bit)&1u)*BS_GATE_MASK|((accent>>bit)&1u)*BS_ACCENT|((tie>>bit)&1u)*BS_SLIDE;
   unsigned step=byte*8u+bit;proposal->step[step].flags=(uint8_t)((proposal->step[step].flags&~mask)|(base->step[step].flags&mask));
  }
 }
}
