/* Isolated experimental integration. Not a release/storage/wire ABI. */
#pragma once
#include "sequencer.h"
#include "clock_stamp.h"
void seq_stamp_reset(seq_t *);
void seq_stamp_begin(seq_t *);
void seq_stamp_packet(seq_t *,uint32_t);
void seq_stamp_finish(seq_t *);
int seq_stamp_claim(seq_t *,unsigned,uint32_t frames[STAMP_BATCH_MAX],uint32_t *age);
