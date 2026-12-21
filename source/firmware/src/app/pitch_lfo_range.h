/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

enum { PITCH_LEGACY, PITCH_ABSOLUTE, PITCH_PROJECT_KEY };
enum { PITCH_F_MODE, PITCH_F_SOURCE, PITCH_F_QUANTIZE, PITCH_F_LOW,
       PITCH_F_HIGH, PITCH_F_OCTAVE, PITCH_FIELDS };

enum { PITCH_FIXED_NOTES, PITCH_FOLLOW_KEY };
enum { PITCH_SMOOTH, PITCH_SEMITONE, PITCH_SCALE };

typedef struct {
    unsigned mode, quantize;
    /* Fixed: MIDI notes. Follow: one-based scale degrees, continuing over octaves. */
    unsigned low, high;
    int octave; /* Scientific pitch notation with MIDI 60 = C4. */
} pitch_lfo_config;

typedef struct {
    unsigned low, high, quantize;
    uint16_t scale_mask;
} pitch_lfo_range;

/* An invalid or empty range leaves the caller's previous state untouched. */
int pitch_lfo_prepare(pitch_lfo_range *out, const pitch_lfo_config *config,
                      unsigned project_key, unsigned project_mode);

/* Map the existing bipolar LFO sample to MIDI pitch in unsigned Q16. */
uint32_t pitch_lfo_sample(const pitch_lfo_range *range, int wave);
