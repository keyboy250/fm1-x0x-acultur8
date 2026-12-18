/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#define LE_NRPN_FIRST 4096u
#define LE_NRPN_STRIDE 64u
#ifdef X0X_STAGGERED_MUTATION
#define LE_NRPN_FIELDS 39u
#else
#define LE_NRPN_FIELDS 33u
#endif
#define LE_NRPN_VOICES 24u
#define LE_NRPN_CHANNEL 15u /* user-facing MIDI channel16 */
typedef struct {uint16_t parameter,data;uint8_t stage,data_valid,pattern,target_pattern;} le_nrpn_state;
typedef struct {uint16_t value14;uint8_t voice,field,pattern,reserved;} le_nrpn_value;
/* One state per independent input source/route epoch. Explicit reset on retire.
 * Require CC99 then98 for each selection;CC6 supplies MSB,38 optionalfine.
 * Return0legacy/unhandled,1selection/noapply,2complete voice data,3pattern selection,-1invalid input.
 * This parses intent only;it never mutates project,voice,audio orstorage. */
/* NRPN4095 selects pattern0..31;voice addresses remain4096+voice*64+field. */
void le_nrpn_reset(le_nrpn_state *);
int le_nrpn_receive(le_nrpn_state *,unsigned,unsigned,unsigned,le_nrpn_value *);
