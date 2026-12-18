#include "composition_apply.h"
/* Pure packet constructor. All bounds/values/ownership are admitted by the
 * complete project planner before a prepared packet enters the queue. */
POLY_COLD uint32_t engine_composition_packet(unsigned kind,unsigned target,unsigned voice,unsigned index,unsigned value){
 unsigned type=target,a=voice,b=index,v=value;
 if(kind==CA_STRIP){type=C_STRIP;a=target;b=(index<<4)|(value>>12);}
 else if(kind==CA_PHASE){type=C_PHASE;a=value&255u;b=value>>8;v=target?0:1;}
 else if(kind==CA_KICK_PACKET){type=C_PHASE;a=0;b=127;}
 else if(kind==CA_ARR_PACKET){type=C_ARR;a=b=v=0;}
 else if(kind==CA_TIMING_PACKET){type=C_LANE;a=b=255;v=0;}
 return (type<<28)|((a&255u)<<20)|((b&255u)<<12)|(v&4095u);
}
/* Caller owns the outer control guard, accepted stopped reservations, the
 * complete command count and all value/owner validation. No failure remains.
 * CQ is drained completely before MIDI and sequencer work in the next block. */
POLY_COLD void engine_composition_publish(const void *data,const ca_publication *p,const tempo_owner *tempo){
 const project_t *candidate=(const project_t *)data;
 if(p->flags&CA_MUSIC){unsigned off=__builtin_offsetof(project_t,sound),bytes=__builtin_offsetof(project_t,performance)-off;memcpy((uint8_t *)&proj+off,(const uint8_t *)candidate+off,bytes);}
 for(unsigned part=0;part<2;part++)if(p->modulation&(1u<<part)){modulation_config[part][modulation_bank[part]^1u]=candidate->synth.modulation[part];modulation_bank[part]^=1u;modulation_generation[part]++;}
 if(p->flags&CA_CONSTRAINTS)pad_constraints=candidate->synth.constraints;
 engine_voice_profile_reset(p->fold,p->arp);
 uint32_t w=cq_w;for(unsigned i=0;i<p->count;i++)cq[(w+i)%CQ]=p->packet[i];__asm__ volatile("" ::: "memory");cq_w=w+p->count;
 if(tempo){seq.bpm=tempo->live;proj.set.bpm_x10=tempo->saved;}
 if(p->flags&CA_MUSIC)engine_motion_reset();
}
