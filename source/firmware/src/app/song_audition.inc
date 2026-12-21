/* SPDX-License-Identifier: GPL-3.0-only */
/* Included by ui.c. Audition owns only runtime state and a private song. */
#define AUDITION_ARM_MS 5000u
int ui_pattern_query_busy(void);
static struct {
    arrangement_runtime_t arrangement;
    uint32_t mute, armed_at;
    uint16_t row, start;
    uint8_t pattern[NTRACKS], cue[NTRACKS];
    uint8_t song_on, repeat, send_clock, send_notes, armed;
} audition;

static int audition_armed(void)
{
    return audition.armed && plat_ms() - audition.armed_at < AUDITION_ARM_MS;
}

static int audition_ready(void)
{
    uint32_t master[4];
    plat_master_observe(master);
    return ui.view == V_HOME && ui.overlay == O_NONE && !ui.dirty &&
        !ui_pattern_query_busy() && !seq.song_audition &&
        !master[0] && plat_midi_connected() && !seq.ext && !seq.ext_pending &&
        (seq.clock.role_source & 3u) <= CLOCK_STANDALONE && !seq.clock.pending;
}

POLY_COLD int ui_song_audition_cc(unsigned control)
{
    if (control == AUDITION_CC_STOP) {
        audition.armed = 0;
        if (seq.song_audition) seq_stop(&seq);
        return 1;
    }
    if (control == AUDITION_CC_ARM) {
        audition.armed = (uint8_t)audition_ready();
        audition.armed_at = plat_ms();
        return audition.armed;
    }
    int armed = audition_armed();
    audition.armed = 0; /* An attempted start always consumes the arm. */
    if (!armed || !audition_ready() || !engine_transport_reserve()) return 0;

    uint32_t saved = plat_control_enter();
    if (seq.ext || seq.ext_pending || seq.req_start || seq.req_stop || seq.req_cont || seq.clock.pending) {
        engine_transport_release();
        plat_control_leave(saved);
        return 0;
    }
    audition.arrangement = seq.arrangement;
    audition.mute = seq.mute;
    audition.row = seq.song_pos;
    audition.start = seq.song_start;
    audition.repeat = seq.song_rep;
    audition.song_on = seq.song_on;
    audition.send_clock = seq.send_clock;
    audition.send_notes = seq.send_notes;
    for (unsigned i = 0; i < NTRACKS; ++i) {
        audition.pattern[i] = seq.ppat[i];
        audition.cue[i] = seq.pcue[i];
        seq.pcue[i] = 255;
    }
    seq.song_on = 1;
    seq.song_start = 0;
    seq.song_rec = 0;
    seq.send_clock = seq.send_notes = 0;
    seq.audition_loops = 0;
    seq.song_audition = 1;
    engine_transport_release();
    seq_start(&seq);
    plat_control_leave(saved);
    return 1;
}

static void audition_finish_if_stopped(void)
{
    uint32_t saved = plat_control_enter();
    if (seq.song_audition && !seq.playing && !seq.req_start && !seq.req_stop && !seq.req_cont) {
        seq.arrangement = audition.arrangement;
        seq.mute = audition.mute;
        seq.song_pos = audition.row;
        seq.song_start = audition.start;
        seq.song_rep = audition.repeat;
        seq.song_on = audition.song_on;
        seq.send_clock = audition.send_clock;
        seq.send_notes = audition.send_notes;
        for (unsigned i = 0; i < NTRACKS; ++i) {
            seq.ppat[i] = audition.pattern[i];
            seq.pcue[i] = audition.cue[i];
        }
        seq.song_audition = 0;
    }
    plat_control_leave(saved);
}

POLY_COLD void ui_audition_snapshot(uint32_t *words)
{
    uint32_t saved = plat_control_enter();
    unsigned active = seq.song_audition, playing = seq.playing;
    words[0] = X0X_FIRMWARE_ID;
    words[1] = ui.view;
    words[2] = ui.overlay;
    words[3] = !proj.set.autosave_off;
    words[4] = ui.dirty;
    words[5] = playing;
    words[6] = ui.rec;
    words[7] = audition_armed();
    words[8] = active;
    words[9] = active && playing ? seq.song_pos + 1u : 0;
    words[10] = words[9];
    words[11] = seq.audition_loops;
    words[12] = seq.ppat[PART_909] + 1u;
    words[13] = proj.arr.song.len;
    words[14] = seq.transport_epoch;
    plat_control_leave(saved);
}

