/* SPDX-License-Identifier: GPL-3.0-only */
/* RESOURCE TRIAL ONLY:explicit boot init/storage binding notimplemented. */
#include <stdint.h>
uint8_t le_bank_ram_trial[16160] __attribute__((section(".le_pattern_bank")));
/* Active-config cache800 +prepared gates384 +three NRPN source states24. */
uint8_t le_active_ram_trial[1208];
