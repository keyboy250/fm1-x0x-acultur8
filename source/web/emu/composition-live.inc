/* Private browser state. Build the project delta and its journal entry before
 * playback. The audio owner either publishes both or touches neither. */
#include "boundary_schedule.h"
extern void engine_web_boundary_param(int,int,int,int);
extern void engine_web_boundary_strip(unsigned,const sound_strip_config_t *);
extern int engine_web_boundary_pot(int,int,int);
typedef struct { unsigned target,voice,index,old,value; int selector,bank; } live_pot;
static struct {
    project_t before,after;
    undo_t old_history,new_history;
    uint8_t work_shadow[sizeof undo_shadow];
    live_pot pots[32];
    unsigned pot_count,strip_count,strips[16],refresh,changed_parts,external,role;
    uint32_t revision,lockrev,epoch,clock,stop_epoch,spacing,serial;
    int waiting,started;
    bs_schedule bar;
} live_comp;
enum { LIVE_WAIT_START=11 };
static void live_cancel(enum bs_result reason){
    if(live_comp.waiting){live_comp.waiting=0;live_comp.bar.result=reason;}
    bs_cancel(&live_comp.bar,reason);
}
__attribute__((used,visibility("default"))) void web_composition_lock_cancel(void){live_cancel(BS_LOCKS);}
__attribute__((used,visibility("default"))) void web_composition_session_retire(void){live_cancel(BS_SOURCE);}
static void live_check(void){
    if(!live_comp.waiting && live_comp.bar.result!=BS_PENDING)return;
    if(seq.req_stop || seq.stop_epoch!=live_comp.stop_epoch)live_cancel(BS_STOP);
    else if(seq.clock.pending || (seq.clock.flags&CLOCK_RETIRED) || seq.clock.generation!=live_comp.clock ||
            seq.ext!=live_comp.external || seq.clock.role_source!=live_comp.role)live_cancel(BS_SOURCE);
    else if(seq.song && seq.arrangement.queued<seq.song->len)live_cancel(BS_POSITION);
    else if(live_comp.waiting && !live_comp.started && !seq.playing && !seq.req_start)live_cancel(BS_BUSY);
}
__attribute__((used,visibility("default"))) uint32_t *web_composition_status(void){
    static uint32_t status[4];
    live_check();
    bs_check(&live_comp.bar,seq.transport_epoch,seq.clock.generation);
    status[0]=live_comp.serial;status[1]=live_comp.waiting?LIVE_WAIT_START:live_comp.bar.result;
    status[2]=live_comp.bar.due;status[3]=live_comp.bar.applied_tick;return status;
}
static void collect_pots(composition_group *g,const uint32_t *snapshot,unsigned stride){
    for(unsigned i=0;i<g->count;i++){
        unsigned word=g->edit[i],lane=word>>14;
        const uint32_t *row=snapshot+5+lane*stride;
        live_pot *p=&live_comp.pots[live_comp.pot_count++];
        *p=(live_pot){row[0],row[1],row[2+g->field],(word>>7)&127,word&127,-1,0};
        if(stride==8 && lane>=11){p->selector=drum808_sound_selector(lane-11);p->bank=(int)row[6];}
    }
}
static int prepare_live(project_t *candidate,unsigned spacing,unsigned refresh,unsigned changed_parts){
    if(live_comp.waiting || live_comp.bar.result==BS_PENDING || live_comp.serial==UINT32_MAX ||
       seq.transport_epoch>=UINT32_MAX-1 || seq.clock.generation==UINT32_MAX || seq_arrangement_empty(&seq) ||
       seq.clock.pending || (seq.clock.flags&CLOCK_RETIRED) || !undo_ready ||
       UI_PENDING_BYTES(&undo))return VR_BUSY;
    if(seq.playing && (!live_comp.bar.anchored || !live_comp.bar.seen ||
       live_comp.bar.epoch!=seq.transport_epoch || live_comp.bar.clock!=seq.clock.generation ||
       live_comp.bar.ticket==UINT32_MAX))return VR_BUSY;
    live_comp.before=proj;live_comp.after=*candidate;
    live_comp.old_history=live_comp.new_history=undo;
    undo_t *history=&live_comp.new_history;
    memcpy(live_comp.work_shadow,undo.shadow,sizeof undo_shadow);
    history->region=(uint8_t *)&live_comp.after+UNDO_OFF;history->shadow=live_comp.work_shadow;
    if(undo_commit(history)!=1)return VR_INVALID;
    if(changed_parts)ud_put16(history->pool+history->at[history->cur-1]+6,4096u);
    history->region=undo.region;history->shadow=undo.shadow;
    live_comp.pot_count=0;
    collect_pots(composition_input+1,drum_preview_words,8);
    collect_pots(composition_input+3,send_words,6);
    live_comp.strip_count=composition_input[2].count;
    for(unsigned i=0;i<live_comp.strip_count;i++)live_comp.strips[i]=composition_input[2].edit[i]>>16;
    live_comp.refresh=refresh;live_comp.changed_parts=changed_parts;
    live_comp.revision=variant_current_revision();live_comp.lockrev=scoped_lock_revision;
    live_comp.epoch=seq.transport_epoch;live_comp.clock=seq.clock.generation;live_comp.stop_epoch=seq.stop_epoch;
    live_comp.external=seq.ext;live_comp.role=seq.clock.role_source;
    live_comp.spacing=spacing;live_comp.serial++;live_comp.started=0;live_comp.waiting=1;
    live_comp.bar.applied_tick=UINT32_MAX;live_comp.bar.due=spacing%96;
    if(seq.playing){
        if(!bs_arm(&live_comp.bar,spacing,seq.transport_epoch,seq.clock.generation)){
            live_cancel(BS_BUSY);return VR_BUSY;
        }
        live_comp.waiting=0;live_comp.started=1;
    }
    return VR_OK;
}
static enum bs_result publish_live(void){
    if(scoped_lock_revision!=live_comp.lockrev)return BS_LOCKS;
    if(variant_current_revision()!=live_comp.revision || memcmp(&proj,&live_comp.before,sizeof proj))return BS_PROJECT;
    if(seq.req_stop||seq.req_start||seq.req_cont||seq.clock.pending||seq.transport_hold||
       seq.transport_stage||external_edit||ui.rec||ui.keys||ui.btn||ui.overlay==O_ASK||
       project_write_protected()||ui_saves_held()||save_wait||perf_testing()||
       engine_queue_read()!=engine_queue_written()||mi_r!=mi_w||
       memcmp(&undo,&live_comp.old_history,sizeof undo)||UI_PENDING_BYTES(&undo))return BS_BUSY;
    for(unsigned i=0;i<live_comp.pot_count;i++){
        const live_pot *p=live_comp.pots+i;
        if(engine_web_boundary_pot(p->target,p->voice,p->index)!=(int)p->old ||
           (p->selector>=0 && engine_web_boundary_pot(p->target,p->voice,p->selector)!=p->bank))return BS_PROJECT;
    }
    for(unsigned i=0;i<live_comp.strip_count;i++){
        unsigned lane=live_comp.strips[i];
        if(memcmp(engine_strip_config(lane),&proj.variant.strip[lane],sizeof(sound_strip_config_t)))return BS_PROJECT;
    }
    const undo_t *next=&live_comp.new_history;
    if(!next->cur || next->at[next->cur]>next->used)return BS_BUSY;
    const uint8_t *end=next->pool+next->at[next->cur];
    const uint8_t *scan=next->pool+next->at[next->cur-1];
    if(scan+8>end)return BS_BUSY;
    unsigned bounded_runs=ud_get16(scan);scan+=8;
    for(unsigned i=0;i<bounded_runs;i++){
        if(scan+4>end)return BS_BUSY;
        unsigned off=ud_get16(scan),len=ud_get16(scan+2);
        if(!len || off>undo.base_len || len>undo.base_len-off || 4+((len+1)&~1u)>(unsigned)(end-scan))return BS_BUSY;
        scan+=4+((len+1)&~1u);
    }
    if(scan!=end)return BS_BUSY;
    const uint8_t *entry=next->pool+next->at[next->cur-1];
    unsigned runs=ud_get16(entry);entry+=8;
    for(unsigned i=0;i<runs;i++){
        unsigned off=ud_get16(entry),len=ud_get16(entry+2);entry+=4+((len+1)&~1u);
        const uint8_t *data=(uint8_t *)&live_comp.after+UNDO_OFF+off;
        memcpy(undo.region+off,data,len);memcpy(undo.shadow+off,data,len);
    }
    undo=*next;
    for(unsigned i=0;i<live_comp.pot_count;i++){
        const live_pot *p=live_comp.pots+i;
        engine_web_boundary_param(p->target,p->voice,p->index,p->value);
    }
    for(unsigned i=0;i<live_comp.strip_count;i++){
        unsigned lane=live_comp.strips[i];
        engine_web_boundary_strip(lane,&proj.variant.strip[lane]);
    }
    if(live_comp.refresh)seq_arrangement_apply(&seq,&proj.variant.arrangement);
    if(live_comp.changed_parts){
        engine_motion_reset();
        for(unsigned b=0;b<NBASS;b++)if(live_comp.changed_parts&(1u<<b))ui.gen_stale[b]=0;
    }
    mark_dirty();UI_OUTLINE_INVALIDATE();ui.act_t=plat_ms();return BS_APPLIED;
}
static void live_transport(int playing,int from_top){
    bs_transport(&live_comp.bar,playing,from_top);
    if(!live_comp.waiting)return;
    if(!playing)live_cancel(BS_STOP);
    else if(!from_top)live_cancel(BS_CONTINUE);
    else if(live_comp.started || seq.transport_epoch!=live_comp.epoch+1)live_cancel(BS_RESTART);
    else live_comp.started=1;
}
void web_composition_pulse(void){
    live_check();
    bs_pulse(&live_comp.bar,seq.transport_epoch,seq.clock.generation,publish_live);
    if(!live_comp.waiting||!live_comp.started)return;
    if(seq.clock.generation!=live_comp.clock||seq.stop_epoch!=live_comp.stop_epoch ||
       !bs_arm(&live_comp.bar,live_comp.spacing,seq.transport_epoch,seq.clock.generation)){
        live_cancel(BS_SOURCE);return;
    }
    live_comp.waiting=0;
}
