/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#include <stddef.h>
#define GN_GROUPS 4u
#define GN_WIDTH 8u
#define GN_BYTES 40u
#define GN_MAGIC UINT32_C(0x31504e47) /* GNP1, little endian */
/* Append-only format20 project suffix; earlier performance/synth/automatic
 * offsets and the68byte performance record remain unchanged. No CC address. */
typedef struct {uint32_t magic;uint16_t version,bytes;uint8_t name[GN_GROUPS][GN_WIDTH];} group_names;
typedef char group_names_size[(sizeof(group_names)==GN_BYTES)?1:-1];
void gn_defaults(group_names *out);
int gn_valid(const group_names *names);
int gn_is_default(const group_names *names);
/* Returns1changed,0same,-1invalid. Exactly8printableASCII bytes, no NUL.
 * Group index is0..3. Invalid input leaves destination byte-exact. */
/* Same validation/result as gn_set, without publishing any byte. */
static inline int gn_change(const group_names *names,unsigned group,const uint8_t value[GN_WIDTH]){
 if(!gn_valid(names)||group>=GN_GROUPS||!value)return -1;
 for(unsigned i=0;i<GN_WIDTH;i++)if(value[i]<32u||value[i]>126u)return -1;
 for(unsigned i=0;i<GN_WIDTH;i++)if(names->name[group][i]!=value[i])return 1;
 return 0;
}
int gn_set(group_names *names,unsigned group,const uint8_t value[GN_WIDTH]);
int gn_encode(const group_names *names,uint8_t *out,size_t capacity);
int gn_decode(const uint8_t *data,size_t bytes,group_names *out);

typedef struct {uint32_t epoch,clock;group_names names;} group_names_readback;
