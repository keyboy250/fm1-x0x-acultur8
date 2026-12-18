/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
typedef struct {uint32_t seed;uint8_t enabled,low,high,cap,policy,locks,reserved[2];} note_constraint_config;
typedef struct {uint8_t note[3],count,skipped,duplicates,root_missing,reserved;} note_constraint_result;
enum {NC_OK,NC_INVALID,NC_LOCK_RANGE,NC_LOCK_CAP,NC_ROOT_CONFLICT};
enum {NC_ORDER,NC_CLOSEST,NC_SEEDED};
enum {NC_LOCK_ENABLE=1,NC_LOCK_LOW=2,NC_LOCK_HIGH=4,NC_LOCK_CAPACITY=8,NC_LOCK_POLICY=16,NC_LOCK_SEED=32};
typedef char note_constraint_config_size[(sizeof(note_constraint_config)==12)?1:-1];
