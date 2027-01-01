/* SPDX-License-Identifier: GPL-3.0-only */
/* The ordinary Undo runs own the base grid and rate. This suffix owns the
 * extended rows, length overrides and the Live Euclidean mode as one entry. */
enum {
    FREEZE_HISTORY_FLAG=32768u,
    FREEZE_HISTORY_HEADER=8,
    FREEZE_HISTORY_STATE=NKIT+NBASS+NKIT*NDRUM*NSW*sizeof(uint32_t)+NBASS*NSTEPS*sizeof(bstep_t),
    FREEZE_HISTORY_BYTES=FREEZE_HISTORY_HEADER+2*FREEZE_HISTORY_STATE
};
typedef char freeze_history_budget[(FREEZE_HISTORY_BYTES+1024u<UNDO_POOL)?1:-1];

static unsigned freeze_history_mask(const uint8_t *data)
{
    return data[0]|(unsigned)data[1]<<8|(unsigned)data[2]<<16;
}

static unsigned freeze_tail_bytes(unsigned lane)
{
    return lane<22 ? NSW*sizeof(uint32_t) : NSTEPS*sizeof(bstep_t);
}

static unsigned freeze_tail_offset(unsigned lane)
{
    return NKIT+NBASS+(lane<22 ? lane*NSW*sizeof(uint32_t) :
        22*NSW*sizeof(uint32_t)+(lane-22)*NSTEPS*sizeof(bstep_t));
}

static void *freeze_tail_row(long_tail_t *tail,unsigned lane)
{
    return lane<22 ? (void *)tail->drum[lane/NDRUM][lane%NDRUM] :
        (void *)tail->bass[lane-22];
}

static void freeze_history_snapshot(uint8_t *state,unsigned mask,const uint8_t *patterns)
{
    memset(state,0,FREEZE_HISTORY_STATE);
    for (unsigned lane=0;lane<24;++lane) {
        if (!(mask&(1u<<lane))) continue;
        unsigned part=poly_part(lane), pattern=patterns[part];
        state[part]=long_bank.length[pattern][part];
        const long_tail_t *tail=long_tail(pattern);
        if (tail) memcpy(state+freeze_tail_offset(lane),
                         freeze_tail_row((long_tail_t *)tail,lane),freeze_tail_bytes(lane));
    }
}

/* Only inspect an auxiliary entry once ordinary pending edits have been
 * resolved. A plain edit still has the usual precedence in Undo. */
static int freeze_history_target(int redo)
{
    int k=redo?undo.cur:undo.cur-1;
    if(!undo_ready || k<0 || k>=undo.n || undo.at[k]>undo.at[k+1] ||
       undo.at[k+1]>undo.used || undo.at[k+1]-undo.at[k]<8u ||
       ud_get16(undo.pool+undo.at[k]+6)!=FREEZE_HISTORY_FLAG ||
       UI_PENDING_BYTES(&undo)) return -1;
    return k;
}

static int freeze_history_has_tail(const uint8_t *state,unsigned lane)
{
    const uint8_t *p=state+freeze_tail_offset(lane);
    for(unsigned i=0;i<freeze_tail_bytes(lane);++i) if(p[i]) return 1;
    return 0;
}

static int freeze_history_preflight(int redo,int k)
{
    if(k<0) return VR_OK;
    if(seq.playing||seq.req_start||seq.req_stop||seq.req_cont||seq.transport_stage||
       ui.rec||ui.keys||external_edit||
       engine_queue_read()!=engine_queue_written()) return VR_BUSY;
    if(undo.at[k+1]-undo.at[k]<8u+FREEZE_HISTORY_BYTES) return VR_INVALID;
    const uint8_t *data=undo.pool+undo.at[k+1]-FREEZE_HISTORY_BYTES;
    unsigned mask=freeze_history_mask(data), count=0, free=0;
    const uint8_t *patterns=data+4, *restore=data+FREEZE_HISTORY_HEADER;
    if(!mask || data[3]) return VR_INVALID;
    for(unsigned part=0;part<NKIT+NBASS;++part) {
        if(patterns[part]>=NPAT || (restore[part] &&
           (restore[part]<=NSTEPS || restore[part]>LONG_STEPS))) return VR_INVALID;
    }
    uint32_t new_tails=0;
    for(unsigned lane=0;lane<24;++lane) {
        if(!(mask&(1u<<lane))) continue;
        unsigned pattern=patterns[poly_part(lane)];
        le_voice voice;
        if(!le_runtime_get(pattern,lane,&voice) || voice.enabled!=(unsigned)redo) return VR_INVALID;
        if(!long_tail(pattern) && freeze_history_has_tail(restore,lane)) new_tails|=1u<<pattern;
        ++count;
    }
    if(UINT32_MAX-le_runtime_revision()<count) return VR_INVALID;
    for(unsigned s=0;s<LONG_TAIL_SLOTS;++s) free+=!long_bank.owner[s];
    while(new_tails && free){new_tails&=new_tails-1;--free;}
    if(new_tails) return VR_FULL;
    uint8_t current[FREEZE_HISTORY_STATE];
    freeze_history_snapshot(current,mask,patterns);
    return memcmp(current,restore+FREEZE_HISTORY_STATE,sizeof current)?VR_INVALID:VR_OK;
}

static void freeze_history_swap(int redo)
{
    int k=redo?undo.cur-1:undo.cur;
    uint8_t *data=undo.pool+undo.at[k+1]-FREEZE_HISTORY_BYTES;
    unsigned mask=freeze_history_mask(data);
    const uint8_t *patterns=data+4;
    uint8_t *restore=data+FREEZE_HISTORY_HEADER;
    uint32_t irq=plat_control_enter();
    for(unsigned lane=0;lane<24;++lane) {
        if(!(mask&(1u<<lane))) continue;
        unsigned part=poly_part(lane), pattern=patterns[part];
        long_bank.length[pattern][part]=restore[part];
        if(long_tail(pattern)||freeze_history_has_tail(restore,lane)) {
            long_tail_t *tail=long_acquire(pattern);
            memcpy(freeze_tail_row(tail,lane),restore+freeze_tail_offset(lane),freeze_tail_bytes(lane));
        }
        le_runtime_field(pattern,lane,0,!redo);
        le_runtime_invalidate(pattern,lane);
    }
    for(unsigned part=0;part<NKIT+NBASS;++part) long_reclaim(patterns[part]);
    plat_control_leave(irq);
    for(unsigned i=0;i<FREEZE_HISTORY_STATE;++i) {
        uint8_t old=restore[i];
        restore[i]=restore[i+FREEZE_HISTORY_STATE];
        restore[i+FREEZE_HISTORY_STATE]=old;
    }
}
