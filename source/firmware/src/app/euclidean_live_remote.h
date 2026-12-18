/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "euclidean_session.h"
enum {EUL_REMOTE_WIRE_VERSION=4};
void ui_euclidean_live_remote_poll(void);
int ui_euclidean_live_remote_begin(const uint32_t boot[4],int verified);
int ui_euclidean_live_remote_wire(const uint8_t *,unsigned,const performance_route_guard *,const egw_snapshot_io *);
