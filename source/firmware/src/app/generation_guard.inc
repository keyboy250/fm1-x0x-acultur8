#include "../seq/long_pattern.h"
/* SPDX-License-Identifier: GPL-3.0-only */
#include "../seq/tb3po.h"
#include "../seq/generation_guard.h"
#ifdef X0X_WIDER_RUNTIME_LOCKS
#include "wider_runtime_locks.h"
#ifdef X0X_HIERARCHY_GENERATION
#include "hierarchy_generation.h"
#endif
#endif
static volatile uint8_t generation_last_auto[4] X0X_POOL; /* result A/B, origin-pattern A/B */
POLY_COLD int engine_generation_status(unsigned bass){return bass<2?generation_last_auto[bass]:-1;}
POLY_COLD int engine_generation_origin(unsigned bass){return bass<2?generation_last_auto[2+bass]:-1;}
/* Bounded snapshot builder: no full project validation or project copy in the
 * audio-owned automatic-mutation path. Project load/setters validate tables. */
POLY_COLD int engine_generation_request(unsigned pattern,unsigned bass,unsigned block,unsigned mode,unsigned policy,uint32_t seed,sg_request *out,int *strict){
 if(!out||!strict||pattern>=32||bass>=2||(block>=192&&block!=255)||mode>4||policy>3)return SG_INVALID;
#ifdef X0X_WIDER_RUNTIME_LOCKS
 if(!wider_lock_ready)return SG_INVALID;
#endif
 if(proj.synth.magic!=0x314e5953u||proj.synth.version!=6||proj.synth.bytes!=sizeof proj.synth||proj.synth.reserved)return SG_INVALID;
 const bpart_t *b=&proj.pat[pattern].bass[bass];const arrangement_settings_t *a=&proj.variant.arrangement;const sl_table *locks=&proj.synth.locks;
 if(a->key>11||a->mode>9||b->gen.base_oct>4||b->gen.oct_range<1||b->gen.oct_range>3||b->gen.root>11||b->gen.scale>=TB3PO_NSCALES)return SG_INVALID;
 sg_request q={0};q.version=1;q.seed=seed;q.depth=6;q.length=(uint8_t)((a->flags&POLY_FLAG)?poly_length(proj.pat,(uint8_t *)&proj.sound,(int)pattern,22+(int)bass):b->len);
 if(!sl_runtime_path(locks,block,pattern,bass,q.path))return SG_INVALID;
#ifdef X0X_HIERARCHY_GENERATION
 if(!hgen_note_path(block,pattern,bass,q.path))return SG_INVALID;
#endif
 unsigned fields=gg_fields(&q),low=12u*(b->gen.base_oct+1u),high=low+12u*b->gen.oct_range-1u;
 unsigned fold=proj.synth.fold[bass],follow=(policy&GEN_PLAYBACK_FOLLOW)?0:arrangement_bass_mode(a->flags,bass);
 if(follow!=BASS_FOLLOW_SCALE&&!(a->flags&ARR_ENABLED))follow=0;
 if(fold&0x8000u){if((fold&127u)>low)low=fold&127u;if(((fold>>7)&127u)<high)high=(fold>>7)&127u;}
 if(follow){if(follow!=BASS_FOLLOW_SCALE&&(block>=proj.arr.song.len||proj.arr.song.bar[block].pat[PART_303A+bass]!=pattern))return SG_EMPTY;if(a->bass_low[bass]>low)low=a->bass_low[bass];if(a->bass_high[bass]<high)high=a->bass_high[bass];}
 if(low>high)return SG_EMPTY;
 uint16_t mask=mode==0||mode==3?tb3po_scale_mask(&b->gen):0xfffu;
 if(mode==1||(policy&GEN_FORCE_KEY)||locks->key_scale_lock||follow==BASS_FOLLOW_SCALE)mask&=harmony_scale_mask(a->key,a->mode);
 if(mode==2||mode==3||follow==BASS_FOLLOW_ROOT||follow==BASS_FOLLOW_CHORD){
  if(block>=proj.arr.song.len)return SG_EMPTY;harmony_spec_t spec={a->key,a->mode,ARR_DEGREE(a->degree[block]),a->parent};harmony_triad_t chord;
  if(!harmony_resolve(&spec,60,0,127,&chord))return SG_EMPTY;
  uint16_t cm=0;for(unsigned i=0;i<(follow==BASS_FOLLOW_ROOT?1u:3u);i++)cm|=(uint16_t)(1u<<chord.pitch_class[i]);mask&=cm;
 }
 if(!mask)return SG_EMPTY;q.pitch_classes=mask;q.low=(uint8_t)low;q.high=(uint8_t)high;
 if(fields&(SG_SEED|SG_SCOPE))q.seed=b->gen.seed;
 *strict=(policy&GEN_FORCE_KEY)||locks->key_scale_lock||fold||follow||fields||q.path[5].steps[0]||q.path[5].steps[1];
#ifdef X0X_WIDER_RUNTIME_LOCKS
 *strict|=wrt_any(pattern,bass);
#ifdef X0X_HIERARCHY_GENERATION
 int hierarchy=hgen_state(block,pattern,22+bass);if(hierarchy<0)return SG_INVALID;*strict|=(hierarchy&HGEN_MUTABLE)!=0;
#endif
#endif
 *out=q;return SG_OK;
}
/* op0 existing-seed line;1 new-seed line;2 mutation with independent running
 * RNG;3 mutation whose RNG is also the explicitly selected stored seed;
 * 4 automatic mutation: Follow is applied by playback, never stored here. */
POLY_COLD int engine_legacy_roll(unsigned pattern,unsigned bass,unsigned block,unsigned op,uint32_t seed,uint32_t *rng,bpart_t *out){
 if(op>4||!out||(op>=2&&!rng))return SG_INVALID;sg_request q;int strict;
 int rc=engine_generation_request(pattern,bass,block,0,op==4?GEN_PLAYBACK_FOLLOW:0,seed,&q,&strict);if(rc!=SG_OK)return rc;
 const bpart_t *base=&proj.pat[pattern].bass[bass];bpart_t proposal=*base;unsigned fields=gg_fields(&q);uint32_t next=rng?*rng:0;
 if(out==base||rng==&base->gen.seed)return SG_INVALID;
#ifdef X0X_HIERARCHY_GENERATION
 int hierarchy=hgen_state(block,pattern,22+bass);if(hierarchy<0)return SG_INVALID;
 if(((unsigned)hierarchy&HGEN_MUTABLE)==HGEN_MUTABLE){*out=*base;return SG_OK;}
#endif
 if(op==1)proposal.gen.seed=q.seed;
 if(op>=2){tb3po_mutate(&proposal,&next);if(op==3&&!(fields&(SG_SEED|SG_SCOPE)))proposal.gen.seed=next;}
 else tb3po_generate(&proposal);
#ifdef X0X_WIDER_RUNTIME_LOCKS
 wrt_guard(pattern,bass,base,&proposal);
#ifdef X0X_HIERARCHY_GENERATION
 unsigned mask=((hierarchy&(1u<<MH_GATE))?BS_GATE_MASK:0)|((hierarchy&(1u<<MH_ACCENT))?BS_ACCENT:0)|((hierarchy&(1u<<MH_SLIDE))?BS_SLIDE:0);
 if(mask)for(unsigned i=0;i<64;i++)proposal.step[i].flags=(uint8_t)((proposal.step[i].flags&~mask)|(base->step[i].flags&mask));
#endif
#endif
#ifdef X0X_WIDER_RUNTIME_STACK
 if(strict){rc=gg_candidate_guard(base,&q,&proposal);if(rc!=SG_OK)return rc;}
 *out=proposal;
#else
 if(strict){rc=gg_guard(base,&q,&proposal,out);if(rc!=SG_OK)return rc;}else *out=proposal;
#endif
 if(rng&&op>=2&&!(fields&SG_SCOPE))*rng=next;return SG_OK;
}
POLY_COLD int engine_guard_generated(const bpart_t *base,const sg_request *q,const bpart_t *proposal,bpart_t *out){return gg_guard(base,q,proposal,out);}
static int s_locked_mutate(void *ctx,int bass,uint32_t *rng,bpart_t *out){
 (void)ctx;if(seq.pat!=proj.pat){*out=seq.pat[seq.ppat[PART_303A+bass]].bass[bass];tb3po_mutate(out,rng);return SG_OK;}
 unsigned block=(seq.arrangement.flags&ARR_ENABLED)&&seq.song&&seq.song_pos<seq.song->len&&seq.song_pos<192?seq.song_pos:255;
 int rc=engine_legacy_roll(seq.ppat[PART_303A+bass],(unsigned)bass,block,4,proj.pat[seq.ppat[PART_303A+bass]].bass[bass].gen.seed,rng,out);
 generation_last_auto[bass]=(uint8_t)(rc<0?-rc:0);generation_last_auto[2+bass]=seq.ppat[PART_303A+bass];return rc;
}
static int s_variation_domain(void *ctx,int bass,int step,uint16_t *mask,uint8_t *low,uint8_t *high){
 (void)ctx;if(seq.pat!=proj.pat){*mask=0xfffu;*low=0;*high=127;return 1;}
 unsigned block=(seq.arrangement.flags&ARR_ENABLED)&&seq.song&&seq.song_pos<seq.song->len&&seq.song_pos<192?seq.song_pos:255;
 sg_request q;int strict;int rc=engine_generation_request(seq.ppat[PART_303A+bass],(unsigned)bass,block,4,0,0,&q,&strict);if(rc!=SG_OK||step<0||step>=LONG_STEPS)return 0;
 unsigned fields=gg_fields(&q),locked=fields&(SG_NOTES|SG_SCOPE);if(step<NSTEPS)for(unsigned i=0;i<6;i++)locked|=(q.path[i].steps[(unsigned)step>>5]>>((unsigned)step&31))&1u;
 if(locked)return 0;*mask=strict?q.pitch_classes:0xfffu;*low=strict?q.low:0;*high=strict?q.high:127;return 1;
}

#ifdef X0X_HIERARCHY_VARIATION
/* Only the engine's canonical project owns these locks. Diagnostic perf
 * patterns remain independent. A noncanonical callback result never grants. */
static int s_variation_gate_allowed(void *ctx,unsigned lane,unsigned pattern,unsigned step){
 (void)ctx;if(seq.pat!=proj.pat)return 1;
 if(!wider_lock_ready||lane>=24||pattern>=32||step>=LONG_STEPS)return 0;
 unsigned block=(seq.arrangement.flags&ARR_ENABLED)&&seq.song&&seq.song_pos<seq.song->len&&seq.song_pos<192?seq.song_pos:255;
 int locked=mh_path(&hierarchy_live,MH_GATE,block,pattern,lane);if(locked!=0)return 0;
 /* The existing per-step lock plane covers the legacy prefix only. */
 if(step>=NSTEPS)return 1;
 unsigned byte=(pattern*24u+lane)*8u+step/8u;
 return ((wider_lock_plane[byte]>>(step&7u))&1u)==0;
}
#endif
