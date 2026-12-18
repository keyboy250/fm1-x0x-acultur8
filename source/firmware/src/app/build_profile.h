/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
/* Synth/drum product branch. Existing sampler IDs/data stay reserved.
 * Transitional implementation uses the qualified no-BREAK DSP/control guards. */
#ifdef X0X_SYNTH_DRUM_FIRMWARE
#ifndef X0X_MEASURE_NO_BREAK_DSP
#define X0X_MEASURE_NO_BREAK_DSP 1
#endif
#endif
#ifdef X0X_MEASURE_NO_BREAK_DSP
#define AC8_PROFILE_MAGIC 0x41433850u
#define AC8_PROFILE_ABI 1u
#define AC8_PROFILE_ID 1u
/* bits: BREAK playback=1, shared sample service=2, saved BREAK data=4,
 * unavailable audio-control refusal=8. This profile advertises 2|4|8. */
#define AC8_PROFILE_FLAGS 14u
#define AC8_PROFILE_STRIPS 0x00ffffffu
#define AC8_PROFILE_UNAVAILABLE_LANES 0x01000000u
#define AC8_PROFILE_BLOCK_SOUND(t,v) ((t)==T_BRK || ((t)==T_MIX && (v)==PART_BRK))
#endif
