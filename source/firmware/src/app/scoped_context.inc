/* SPDX-License-Identifier: GPL-3.0-only */
/* Main-thread authoritative recipe adapter. No caller-provided pitch mask or
 * length reaches the engine. Locks remain transient pending storage design. */
typedef struct {
    uint32_t version,seed;
    uint8_t mode,block,key_scale_lock,amount;
    sg_lock path[SG_LEVELS];
} sc_recipe;
typedef struct {sg_witness notes;uint32_t recipe;
#ifdef X0X_SCOPED_LOCKS_PROTOTYPE
 uint32_t locks;
#endif
} sc_witness;
static void sc_defaults(sc_recipe *c){
    memset(c,0,sizeof *c);c->version=1;c->seed=1;c->mode=GEN_KEY;c->key_scale_lock=1;
}
static uint32_t sc_hash(const sc_recipe *c){
    uint32_t h=2166136261u;const uint8_t *p=(const uint8_t *)c;
    for(unsigned i=0;i<sizeof *c;i++)h=(h^p[i])*16777619u;return h;
}
#include "hierarchy_locks.h"
#include "../seq/scoped_locks.h"
static int sc_ranges_overlap(const void *a,unsigned an,const void *b,unsigned bn){uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;return an&&bn&&(x>=y?x-y<bn:y-x<an);}
static int sc_request_from(const project_t *source,const sl_table *legacy,const mh_table *hierarchy,int ready,int valid,int pattern,int bass,const sc_recipe *c,sg_request *out){
    if(!source||!c||!out||sc_ranges_overlap(out,sizeof *out,source,sizeof *source)||(legacy&&sc_ranges_overlap(out,sizeof *out,legacy,sizeof *legacy))||(hierarchy&&sc_ranges_overlap(out,sizeof *out,hierarchy,sizeof *hierarchy))||pattern<0||pattern>=NPAT||bass<0||bass>=NBASS||c->version!=1||c->mode>=GEN_MODES||c->key_scale_lock>1||c->amount>64||c->block>=NSONG)return VR_INVALID;
#ifdef X0X_SCOPED_LOCKS_PROTOTYPE
    if(!legacy)return VR_INVALID;
#endif
    sc_recipe recipe=*c;c=&recipe;
    if(!variant_valid(&(*source).variant)||!synth_project_valid(&(*source).synth))return VR_INVALID;
    const bpart_t *b=&(*source).pat[pattern].bass[bass];
    const arrangement_settings_t *a=&(*source).variant.arrangement;
    if(b->gen.base_oct>4||b->gen.oct_range<1||b->gen.oct_range>3||b->gen.root>11||b->gen.scale>=TB3PO_NSCALES)return VR_INVALID;
    unsigned low=12u*(b->gen.base_oct+1u),high=low+12u*b->gen.oct_range-1u;
    unsigned fold=(*source).synth.fold[bass];
    if(fold&0x8000u){unsigned lo=fold&127u,hi=(fold>>7)&127u;if(lo>low)low=lo;if(hi<high)high=hi;}
    unsigned follow=arrangement_bass_mode(a->flags,bass);
    if(follow!=BASS_FOLLOW_SCALE&&!(a->flags&ARR_ENABLED))follow=BASS_FOLLOW_OFF;
    if(follow){
        if(follow!=BASS_FOLLOW_SCALE&&(c->block>=(*source).arr.song.len||(*source).arr.song.bar[c->block].pat[PART_303A+bass]!=pattern))return VR_MISSING;
        if(a->bass_low[bass]>low)low=a->bass_low[bass];if(a->bass_high[bass]<high)high=a->bass_high[bass];
    }
    if(low>high)return VR_MISSING;
    uint16_t mask=c->mode==GEN_SCALE?tb3po_scale_mask(&b->gen):generation_mask(&(*source),c->mode,c->block);
    if(c->mode==GEN_BOTH)mask&=tb3po_scale_mask(&b->gen);
    uint16_t keymask=generation_mask(&(*source),GEN_KEY,0);
    if(c->key_scale_lock
#ifdef X0X_SCOPED_LOCKS_PROTOTYPE
       ||legacy->key_scale_lock
#endif
       ||follow==BASS_FOLLOW_SCALE)mask&=keymask;
    if(follow==BASS_FOLLOW_ROOT||follow==BASS_FOLLOW_CHORD){
        harmony_spec_t spec={a->key,a->mode,ARR_DEGREE(a->degree[c->block]),a->parent};harmony_triad_t chord;
        if(!harmony_resolve(&spec,60,0,127,&chord))return VR_MISSING;
        uint16_t chordmask=0;for(unsigned i=0;i<(follow==BASS_FOLLOW_ROOT?1u:3u);i++)chordmask|=(uint16_t)(1u<<chord.pitch_class[i]);
        mask&=chordmask;
    }
    if(!mask)return VR_MISSING;
    sg_request q={0};q.version=1;q.seed=c->seed;q.pitch_classes=mask;q.low=(uint8_t)low;q.high=(uint8_t)high;q.amount=c->amount;q.depth=SG_LEVELS;
    q.length=(uint8_t)((a->flags&POLY_FLAG)?poly_length((*source).pat,(uint8_t *)&(*source).sound,pattern,22+bass):b->len);
    memcpy(q.path,c->path,sizeof q.path);
#ifdef X0X_SCOPED_LOCKS_PROTOTYPE
    sg_lock inherited[6];if(!sl_path(legacy,c->block,(unsigned)pattern,(unsigned)bass,inherited))return VR_INVALID;
    for(unsigned i=0;i<6;i++){q.path[i].fields|=inherited[i].fields;q.path[i].steps[0]|=inherited[i].steps[0];q.path[i].steps[1]|=inherited[i].steps[1];}
#endif
#ifdef X0X_HIERARCHY_GENERATION
    if(!hgen_note_path_from(hierarchy,ready,valid,c->block,(unsigned)pattern,(unsigned)bass,q.path))return VR_INVALID;
    unsigned hierarchy_fields=0;for(unsigned i=0;i<6;i++)hierarchy_fields|=q.path[i].fields;
    if(hierarchy_fields&(SG_SEED|SG_SCOPE))q.seed=b->gen.seed;
#endif
    *out=q;return VR_OK;
}
static int sc_request(int pattern,int bass,const sc_recipe *c,sg_request *out){return sc_request_from(&proj,
#ifdef X0X_SCOPED_LOCKS_PROTOTYPE
 &scoped_locks,
#else
 0,
#endif
#ifdef X0X_HIERARCHY_GENERATION
 &hierarchy_live,wider_lock_ready,HIERARCHY_VALID(),
#else
 0,1,1,
#endif
 pattern,bass,c,out);}
POLY_COLD int ui_scoped_context_preview(int pattern,int bass,const sc_recipe *recipe,bpart_t *candidate,sg_report *report,sc_witness *w){
    if(!w)return VR_INVALID;sg_request request;int rc=sc_request(pattern,bass,recipe,&request);if(rc!=VR_OK)return rc;
    rc=ui_scoped_notes_preview(pattern,bass,&request,candidate,report,&w->notes);
    if(rc==VR_OK){w->recipe=sc_hash(recipe);
#ifdef X0X_SCOPED_LOCKS_PROTOTYPE
        w->locks=scoped_lock_revision;
#endif
    }return rc;
}
POLY_COLD int ui_scoped_context_apply(int pattern,int bass,const sc_recipe *recipe,const sc_witness *w,sg_report *report){
    if(!w||!recipe)return VR_INVALID;
#ifdef X0X_SCOPED_LOCKS_PROTOTYPE
    if(w->locks!=scoped_lock_revision)return SG_APPLY_STALE;
#endif
    if(w->recipe!=sc_hash(recipe))return SG_APPLY_STALE;
    sg_request request;int rc=sc_request(pattern,bass,recipe,&request);if(rc!=VR_OK)return rc;
    return ui_scoped_notes_apply(pattern,bass,&request,&w->notes,report);
}
