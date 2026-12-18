/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#include "performance_delivery.h"
/* Private adapter only. No editor/CC address assigned or registered.
 * begin requires an independently reviewed assignment, once per boot.
 * verified_assignment must be exactly1; a failed first attempt also latches.
 * Supplying1 is a caller contract, not proof that an address was allocated. */
int pu_begin(unsigned command,int verified_assignment);
int pu_service(const uint8_t *payload,uint32_t n,uint32_t source,uint32_t route);
int pu_pump(void);
/* Abandons retained reply/lease, never an admitted engine command. */
int pu_abandon(void);
