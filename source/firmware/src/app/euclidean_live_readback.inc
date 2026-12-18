#include "euclidean_live_readback.h"
#if !defined(__BYTE_ORDER__) || !defined(__ORDER_LITTLE_ENDIAN__) || __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error Private live readback requires the qualified little-endian host/target layout
#endif
typedef char eul_readback_owner_tail[(__builtin_offsetof(eul_owner,captured)-__builtin_offsetof(eul_owner,block)==18)?1:-1];
typedef char eul_readback_owner_summary[(__builtin_offsetof(eul_owner,result)-__builtin_offsetof(eul_owner,ticket)==8)?1:-1];
typedef char eul_readback_schedule_prefix[(__builtin_offsetof(el_schedule,generation)==16&&__builtin_offsetof(el_schedule,stop)==24)?1:-1];
typedef char eul_readback_epochs[(__builtin_offsetof(seq_t,stop_epoch)-__builtin_offsetof(seq_t,transport_epoch)==4)?1:-1];
typedef char eul_readback_patterns[(sizeof seq.ppat==5)?1:-1];
POLY_COLD int ui_euclidean_live_readback(uint32_t version,uint32_t ticket,eul_readback *out,uint32_t capacity){
 if(version!=EUL_READBACK_VERSION)return VR_UNSUPPORTED;
 if(capacity<sizeof *out)return VR_FULL;
 if(!out||((uintptr_t)out&(__alignof__(eul_readback)-1u))||(uintptr_t)out>UINTPTR_MAX-sizeof *out||
    !egd_output(out,sizeof *out,&eul.request,0)||ud_overlap(out,sizeof *out,&eul,sizeof eul)||
    ud_overlap(out,sizeof *out,&seq,sizeof seq)||ud_overlap(out,sizeof *out,&ui,sizeof ui))return VR_INVALID;
 uint32_t irq=plat_control_enter();int rc=AC8_EUCLIDEAN_STALE;
 if(!ticket||ticket==eul.ticket){
  memset(out,0,sizeof *out);out->protocol=EUL_READBACK_PROTOCOL;
  memcpy(&out->ticket,&eul.ticket,12);
  memcpy(&out->tick_lo,(const void *)&seq.clock,20);
  memcpy(&out->epoch,(const void *)&seq.transport_epoch,8);
  if(eul.captured){memcpy(&out->due_lo,&eul.schedule,28);memcpy(&out->captured_block,&eul.block,19);}
  else{memcpy(&out->state,(const void *)&eul.state,8);out->captured_block=65535;out->captured_source=255;}
  out->external=(uint8_t)!!seq.ext;out->playing=(uint8_t)!!seq.playing;
  out->hold=seq.transport_hold;out->stage=seq.transport_stage;
  memcpy(out->patterns,(const void *)seq.ppat,5);out->block=seq.song_pos;rc=VR_OK;
 }
 plat_control_leave(irq);return rc;
}
