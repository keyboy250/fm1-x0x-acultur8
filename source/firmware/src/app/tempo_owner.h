#pragma once
#include <stdint.h>
typedef struct {float live;uint16_t saved,reserved;} tempo_owner;
typedef char tempo_owner_size[(sizeof(tempo_owner)==8&&sizeof(float)==4)?1:-1];
/* Recall preserves the broader existing sequencer range. New Dice values use
 * the UI's20..275 BPM domain, with a strict distance from the actual float. */
static int tempo_owner_valid(const tempo_owner *v){return v&&v->live>=20.0f&&v->live<=300.0f&&v->saved>=200&&v->saved<=3000&&!v->reserved;}
