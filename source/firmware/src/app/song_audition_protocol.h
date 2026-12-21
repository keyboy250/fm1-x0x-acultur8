/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

enum {
    AUDITION_QUERY = 56, AUDITION_WORDS = 15,
    AUDITION_CC_ARM = 117, AUDITION_CC_START = 118, AUDITION_CC_STOP = 119
};
int ui_song_audition_cc(unsigned control);
void ui_audition_snapshot(uint32_t words[AUDITION_WORDS]);
