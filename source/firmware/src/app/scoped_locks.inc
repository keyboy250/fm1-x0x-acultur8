/* SPDX-License-Identifier: GPL-3.0-only */
#include "../seq/scoped_locks.h"
/* Canonical project binding when saved locks are enabled. Otherwise the
 * layout-only profile resets a transient table at ui_init/load. */
#ifdef X0X_SCOPED_LOCKS_PROJECT
#define scoped_locks (proj.synth.locks)
#else
static sl_table scoped_locks X0X_POOL;
#endif
static uint32_t scoped_lock_revision;
static void scoped_locks_changed(void){if(scoped_lock_revision<UINT32_MAX)scoped_lock_revision++;}
static void scoped_locks_reset(void){
#ifndef X0X_SCOPED_LOCKS_PROJECT
 sl_defaults(&scoped_locks);
#endif
 scoped_locks_changed();
}
static POLY_COLD int ui_scoped_lock_set_checked(unsigned kind,unsigned index,unsigned a,unsigned b,unsigned value,int reset_panel){
    if(kind>2||!sl_valid(&scoped_locks)||
       (kind==0&&(a||b||!sl_node_domain(index,value)))||
       (kind==1&&(index>=32||a>=2||b>=64||value>1))||
       (kind==2&&(index||a||b||value>1)))return VR_INVALID;
    if(project_write_protected())return VR_PROTECTED;
#ifdef X0X_SCOPED_LOCKS_PROJECT
    if(!synth_project_valid(&proj.synth))return VR_INVALID;
#endif
    unsigned buttons=ui.btn;
#ifdef X0X_SCOPED_LOCKS_PROJECT
    if(reset_panel&&ui.view==V_RLOCK)buttons&=~(1u<<B_ENV);
#else
    (void)reset_panel;
#endif
    if(scoped_lock_revision==UINT32_MAX||external_edit||ui.rec||buttons||ui.keys||ui.overlay==O_ASK||perf_testing()||save_wait||ui_saves_held()||
       UI_GENERATED_TRANSPORT_BUSY())return VR_BUSY;
    unsigned prior=kind==0?sl_get_node(&scoped_locks,index):kind==1?((scoped_locks.step[index*2+a][b>>3]>>(b&7))&1u):scoped_locks.key_scale_lock;
    if(prior==value)return VR_OK;
    #ifdef X0X_SCOPED_LOCKS_PROJECT
    if(UI_PENDING_BYTES(&undo)>UNDO_POOL)return VR_FULL;
#endif
    if(!engine_transport_reserve())return VR_BUSY;
    if(engine_queue_read()!=engine_queue_written()){engine_transport_release();return VR_BUSY;}
    #ifdef X0X_SCOPED_LOCKS_PROJECT
    undo_commit(&undo);
#endif
    if(kind==0)sl_put_node(&scoped_locks,index,value);
    else if(kind==1)sl_put_step(&scoped_locks,index,a,b,value);
    else scoped_locks.key_scale_lock=(uint8_t)value;
    scoped_locks_changed();
#ifdef X0X_SCOPED_LOCKS_PROJECT
    undo_commit(&undo);UI_GENERATED_ACTIVITY();
#endif
    engine_transport_release();return VR_OK;
}

POLY_COLD int ui_scoped_lock_set(unsigned kind,unsigned index,unsigned a,unsigned b,unsigned value){return ui_scoped_lock_set_checked(kind,index,a,b,value,0);}
