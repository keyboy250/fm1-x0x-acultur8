/* SPDX-License-Identifier: GPL-3.0-only */
/* Private stopped preview/apply adapter. Requests/locks are transient caller
 * snapshots; no public CC assignment, UI dice or saved-lock layout yet. */
#include "../seq/scoped_notes.h"
typedef struct {uint32_t project,revision,epoch,recipe;} sg_witness;
enum { SG_APPLY_STALE=-8 };
static uint32_t sg_recipe(int pattern,int bass,const sg_request *q){
    uint32_t h=2166136261u;const uint8_t *p=(const uint8_t *)q;
    for(unsigned i=0;i<sizeof *q;i++)h=(h^p[i])*16777619u;
    return (h^(unsigned)pattern)*16777619u^(unsigned)bass;
}
static int sg_admit(int pattern,int bass,const sg_request *q){
    if(!q||pattern<0||pattern>=NPAT||bass<0||bass>=NBASS)return VR_INVALID;
    if(project_write_protected())return VR_PROTECTED;
    if(UI_GENERATED_OWNER_BUSY()||engine_synth_busy((unsigned)bass))return VR_BUSY;
    if(proj.pat[pattern].bass[bass].gen.mutate_bars)return VR_UNSUPPORTED;
    int length=(proj.variant.arrangement.flags&POLY_FLAG)?poly_length(proj.pat,(uint8_t *)&proj.sound,pattern,22+bass):proj.pat[pattern].bass[bass].len;
    if(q->length!=length)return VR_INVALID;
    return VR_OK;
}
static int sg_native_result(int result){return result==SG_OK?VR_OK:result==SG_EMPTY?VR_MISSING:result==SG_LOCK_CONFLICT?VR_UNSUPPORTED:VR_INVALID;}
POLY_COLD int ui_scoped_notes_preview(int pattern,int bass,const sg_request *q,bpart_t *out,sg_report *report,sg_witness *w){
    if(!out||!report||!w)return VR_INVALID;
    int rc=sg_admit(pattern,bass,q);if(rc!=VR_OK)return rc;
    if(!engine_transport_reserve())return VR_BUSY;
    if(engine_queue_read()!=engine_queue_written()||engine_synth_busy((unsigned)bass)){engine_transport_release();return VR_BUSY;}
    rc=sg_native_result(sg_preview(&proj.pat[pattern].bass[bass],q,out,report));
    if(rc==VR_OK)*w=(sg_witness){project_fingerprint(),variant_current_revision(),seq.transport_epoch,sg_recipe(pattern,bass,q)};
    engine_transport_release();return rc;
}
POLY_COLD int ui_scoped_notes_apply(int pattern,int bass,const sg_request *q,const sg_witness *w,sg_report *report){
    if(!w||!report)return VR_INVALID;
    int rc=sg_admit(pattern,bass,q);if(rc!=VR_OK)return rc;
    if(w->project!=project_fingerprint()||w->revision!=variant_current_revision()||w->epoch!=seq.transport_epoch||w->recipe!=sg_recipe(pattern,bass,q))return SG_APPLY_STALE;
    project_t *candidate=(project_t *)ui_project_stage(sizeof(project_t));if(!candidate)return VR_BUSY;
    if(engine_queue_read()!=engine_queue_written()||engine_synth_busy((unsigned)bass)){ui_project_stage_finish(0);return VR_BUSY;}
    if(w->project!=project_fingerprint()||w->revision!=variant_current_revision()||w->epoch!=seq.transport_epoch||w->recipe!=sg_recipe(pattern,bass,q)){ui_project_stage_finish(0);return SG_APPLY_STALE;}
    *candidate=proj;
    rc=sg_native_result(sg_preview(&proj.pat[pattern].bass[bass],q,&candidate->pat[pattern].bass[bass],report));
    if(rc==VR_OK&&!report->changed){ui_project_stage_finish(0);return VR_OK;}
    if(rc==VR_OK&&(UI_GENERATED_FULL(candidate)))rc=VR_FULL;
    if(rc!=VR_OK){ui_project_stage_finish(0);return rc;}
    UI_GENERATED_COMMIT(candidate);
    engine_motion_reset();UI_GENERATED_TOUCH();ui.gen_stale[bass]=0;
    ui_project_stage_finish(0);return VR_OK;
}
