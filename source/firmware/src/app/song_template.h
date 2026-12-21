/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "../seq/sequencer.h"

/* Patterns P1–P18 in order. Long sections are stored as consecutive
 * rows with repeat values of at most eight, valid in both song formats. */
static const uint8_t intro_128_spans[] = {
    8, 15, 4, 4, 12, 4, 12, 3, 1, 12, 4, 12, 4, 12, 4, 12, 4, 1
};

static inline unsigned intro_128_pattern(unsigned bar)
{
    unsigned pattern = 0;
    while (bar >= intro_128_spans[pattern]) bar -= intro_128_spans[pattern++];
    return pattern;
}

static inline unsigned intro_128_write(song_t *song, uint8_t *degrees)
{
    unsigned row = 0;
    for (unsigned pattern = 0; pattern < sizeof intro_128_spans; ++pattern) {
        unsigned remaining = intro_128_spans[pattern];
        while (remaining) {
            unsigned repeat = remaining > 8 ? 8 : remaining;
            for (unsigned part = 0; part < NTRACKS; ++part)
                song->bar[row].pat[part] = (uint8_t)pattern;
            song->bar[row].mute = (uint8_t)((repeat - 1) << 5);
            if (degrees) degrees[row] = 0;
            remaining -= repeat;
            ++row;
        }
    }
    return row;
}
