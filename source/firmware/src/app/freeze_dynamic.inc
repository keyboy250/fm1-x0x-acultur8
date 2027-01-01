/* SPDX-License-Identifier: GPL-3.0-only */
/* Stopped-transport capture. The plan is checked in full before either the
 * sequencer or the generator bank is changed. */
static int freeze_dynamic_ready(void)
{
    return undo_ready && !seq.playing && !seq.req_start && !seq.req_stop && !seq.req_cont &&
           !seq.transport_hold && !seq.transport_stage && !ui.rec && !ui.keys &&
           !external_edit && !ui_saves_held() && !save_wait && !perf_testing() &&
           !project_write_protected() && engine_queue_read() == engine_queue_written();
}

static unsigned freeze_dynamic_hit(const le_voice_result *cycle,unsigned step)
{
    return (cycle->words[step >> 5] >> (step & 31)) & 1u;
}

static POLY_COLD void freeze_dynamic(int all)
{
    le_voice_result cycles[24];
    uint8_t patterns[NKIT+NBASS], need_tail[NPAT] = {0}, lengths[NKIT] = {0};
    uint32_t selected = 0;
    unsigned count = 0, needed = 0, free = 0;
    uint8_t *sound = (uint8_t *)&proj.sound;
    if (!freeze_dynamic_ready()) { say("STOP / FINISH EDIT",0); return; }
    for (unsigned part=0;part<NKIT+NBASS;++part) patterns[part]=seq.ppat[part];
    for (unsigned lane=0;lane<24;++lane) {
        if (!all && lane != le_ui_voice()) continue;
        unsigned part=poly_part(lane), pattern=patterns[part];
        le_voice settings;
        if (!le_runtime_get(pattern,lane,&settings) || !settings.enabled) continue;
        unsigned family=poly_sync_family(proj.pat,sound,lane);
        const le_voice_result *effective=le_runtime_effective(pattern,lane);
        if (effective) cycles[lane]=*effective;
        else if (!le_runtime_preview(pattern,lane,family,&cycles[lane])) {
            say("CHECK EUCLIDEAN SETUP",0); return;
        }
        const le_voice_result *cycle=&cycles[lane];
        if (!poly_expanded(sound) || (lane<22 && !seq.lane_enabled) ||
            (lane>=22 && proj.pat[pattern].bass[part-NKIT].dir!=DIR_FWD) ||
            !rf_allowed(family,cycle->rate)) {
            say("CHECK SEQ RATE / DIR",0); return;
        }
        selected |= 1u<<lane;
        ++count;
        if (cycle->length > NSTEPS && (cycle->words[2] || cycle->words[3]) &&
            !long_tail(pattern)) need_tail[pattern]=1;
    }
    if (!selected) { say("NO EUCLIDEAN VOICES",0); return; }
    if (UINT32_MAX-le_runtime_revision()<count) { say("RELOAD PROJECT FIRST",0); return; }

    for (unsigned kit=0;kit<NKIT;++kit) {
        unsigned pattern=patterns[kit], first=kit*NDRUM;
        if (!(selected & (((1u<<NDRUM)-1u)<<first))) continue;
        const dpart_t *head=&proj.pat[pattern].drum[kit];
        const long_tail_t *tail=long_tail(pattern);
        unsigned current=long_bank.length[pattern][kit];
        for (unsigned voice=0;voice<NDRUM;++voice)
            if ((selected&(1u<<(first+voice))) && cycles[first+voice].length>NSTEPS)
                lengths[kit]=cycles[first+voice].length;
        for (unsigned voice=0;voice<=NDRUM;++voice) {
            if (voice<NDRUM && (selected&(1u<<(first+voice)))) {
                if (lengths[kit] && cycles[first+voice].length!=lengths[kit])
                    { say("KIT LENGTHS CONFLICT",0); return; }
            } else if (current!=lengths[kit]) {
                const uint32_t *row=voice==NDRUM?head->accent:head->hit[voice];
                if (row[0] || row[1] ||
                    (tail && (tail->drum[kit][voice][0] || tail->drum[kit][voice][1])))
                    { say("KIT LENGTHS CONFLICT",0); return; }
            }
        }
    }
    for (unsigned p=0;p<NPAT;++p) needed += need_tail[p];
    for (unsigned s=0;s<LONG_TAIL_SLOTS;++s) free += !long_bank.owner[s];
    if (needed>free) { say("LONG PATTERN BANK FULL",0); return; }
    uint32_t irq=plat_control_enter();
    if (!freeze_dynamic_ready() || !engine_transport_reserve()) {
        plat_control_leave(irq);
        say("STOP / FINISH EDIT",0);
        return;
    }
    plat_control_leave(irq);
    undo_commit(&undo);  /* End the preceding edit before opening the Freeze entry. */
    uint8_t history[FREEZE_HISTORY_BYTES];
    history[0]=(uint8_t)selected;history[1]=(uint8_t)(selected>>8);
    history[2]=(uint8_t)(selected>>16);history[3]=0;
    memcpy(history+4,patterns,sizeof patterns);
    freeze_history_snapshot(history+FREEZE_HISTORY_HEADER,selected,patterns);
    irq=plat_control_enter();
    for (unsigned p=0;p<NPAT;++p)
        if (need_tail[p]) long_acquire(p);
    for (unsigned lane=0;lane<24;++lane) {
        if (!(selected&(1u<<lane))) continue;
        unsigned part=poly_part(lane), pattern=patterns[part];
        const le_voice_result *cycle=&cycles[lane];
        long_tail_t *tail=long_tail(pattern)?long_acquire(pattern):0;
        unsigned base_length=cycle->length>NSTEPS?NSTEPS:cycle->length;
        poly_set(proj.pat,sound,pattern,lane,base_length,cycle->rate);
        if (lane<22) {
            unsigned voice=lane%NDRUM;
            memcpy(proj.pat[pattern].drum[part].hit[voice],cycle->words,2*sizeof(uint32_t));
            if (tail) memcpy(tail->drum[part][voice],cycle->words+2,2*sizeof(uint32_t));
            long_bank.length[pattern][part]=lengths[part];
        } else {
            unsigned bass=part-NKIT;
            bstep_t *head=proj.pat[pattern].bass[bass].step;
            long_bank.length[pattern][part]=cycle->length>NSTEPS?cycle->length:0;
            for (unsigned step=0;step<LONG_STEPS;++step) {
                if (step>=NSTEPS && !tail) break;
                bstep_t *cell=step<NSTEPS?&head[step]:&tail->bass[bass][step-NSTEPS];
                if (freeze_dynamic_hit(cycle,step))
                    cell->flags=(uint8_t)((cell->flags&~BS_GATE_MASK)|G_NOTE);
                else if (step<NSTEPS)
                    cell->flags&=(uint8_t)~BS_GATE_MASK;
                else
                    *cell=(bstep_t){0,G_REST};
            }
        }
        le_runtime_field(pattern,lane,0,0);
        le_runtime_boundary(pattern,lane,poly_sync_family(proj.pat,sound,lane));
    }
    for (unsigned part=0;part<NKIT+NBASS;++part) long_reclaim(patterns[part]);
    plat_control_leave(irq);
    freeze_history_snapshot(history+FREEZE_HISTORY_HEADER+FREEZE_HISTORY_STATE,selected,patterns);
    undo_commit_extra(&undo,FREEZE_HISTORY_FLAG,history,sizeof history);
    engine_transport_release();
    mark_dirty();
    say("EUCLIDEAN STEPS FROZEN",0);
}
