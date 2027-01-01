/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "independent_lfo.h"
#define LE_BANK_PATTERNS 32u
#define LE_BANK_VOICES 24u
#define LE_LEGACY_RECORD_BYTES 21u
#define LE_RECORD_BYTES 21u
#define LE_BANK_HEADER 32u
#define LE_BANK_BYTES (LE_BANK_HEADER+LE_BANK_PATTERNS*LE_BANK_VOICES*LE_RECORD_BYTES)
#define LE_LEGACY_BANK_BYTES (LE_BANK_HEADER+LE_BANK_PATTERNS*LE_BANK_VOICES*LE_LEGACY_RECORD_BYTES)
typedef struct {const uint8_t *records;uint32_t generation;unsigned version;} le_bank_view;
/* Caller owns buffers and lifetime. No physical offsets,flash writes orproject
 * pointers. Open validates whole immutable bank before publishing a view. */
int le_record_encode(uint8_t out[LE_RECORD_BYTES],const le_voice *);
int le_record_decode(le_voice *,const uint8_t in[LE_RECORD_BYTES]);
int le_bank_seal(uint8_t *,size_t,uint32_t);
int le_bank_defaults(uint8_t *,size_t);
int le_bank_open(le_bank_view *,const uint8_t *,size_t);
int le_bank_get(const le_bank_view *,unsigned,unsigned,le_voice *);
int le_bank_patch(uint8_t *,size_t,const le_bank_view *,unsigned,unsigned,const le_voice *);

int le_field_bounds(unsigned,unsigned *,unsigned *);
int le_field_set(le_voice *,unsigned,unsigned);
