/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
/* Both observed FM-1 revisions use 1 MiB plain SPI NOR. Unknown IDs fail closed. */
static inline int fm1_flash_supported(uint32_t id)
{
    return id == 0x856014u || id == 0xB36014u;
}
