/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "mute_control.h"
#define PG_BYTES 96u
enum {PG_OK=0,PG_MISSING=1,PG_INVALID=-1,PG_IO=-2,PG_UNSUPPORTED=-3,PG_FOREIGN=-4,PG_CONFLICT=-5,PG_EXHAUSTED=-6};
typedef struct {void *ctx;int (*read)(void *,unsigned,uint8_t *,uint32_t);int (*erase)(void *,unsigned);int (*write)(void *,unsigned,uint32_t,const uint8_t *,uint32_t);} pg_io;
/* Portable two-independent-slot model only. No flash address/object assigned.
 * base[4] must identify the verified saved base project, not current panel focus.
 * Failed operations leave caller output unchanged. IO after commit is ambiguous:
 * read state explicitly; do not blindly replay a save. */
int pg_load(const pg_io *,const uint32_t base[4],mc_config *,uint32_t *generation);
int pg_store(const pg_io *,const uint32_t base[4],const mc_config *,uint32_t *generation);
