/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "scoped_notes.h"
/* Dense storage for the IMPLEMENTED 303 note/seed domain only. Every pattern,
 * both basses, all192 block ancestors and all64 note steps have addressable
 * bits. No sparse-record capacity can discard a lock. Other musical domains
 * need their own versioned extension and resource qualification. */
enum { SL_NODES=481, SL_NODE_BYTES=181, SL_SLOTS=64, SL_BYTES=712 };
typedef struct {
    uint32_t magic;
    uint16_t version,bytes;
    uint8_t key_scale_lock,reserved[7];
    uint8_t node[SL_NODE_BYTES],step[SL_SLOTS][8],tail[3];
} sl_table;
typedef char sl_size_712[(sizeof(sl_table)==SL_BYTES)?1:-1];
static void sl_defaults(sl_table *t){for(unsigned i=0;i<sizeof *t;i++)((uint8_t *)t)[i]=0;t->magic=0x314b4c53u;t->version=1;t->bytes=SL_BYTES;t->key_scale_lock=1;}
static unsigned sl_get_node(const sl_table *t,unsigned node){
    if(!t||node>=SL_NODES)return 8;
    unsigned value=0,bit=node*3;for(unsigned i=0;i<3;i++)value|=((t->node[(bit+i)>>3]>>((bit+i)&7))&1u)<<i;return value;
}
static int sl_node_domain(unsigned node,unsigned value){
    if(node>=SL_NODES||value>7)return 0;
    /* Parameter scope locks only its parameter, even when marked whole-scope. */
    if(node<353)return 1;
    return ((node-353)&1u)?!(value&SG_NOTES):!(value&SG_SEED);
}
static int sl_valid(const sl_table *t){
    if(!t||t->magic!=0x314b4c53u||t->version!=1||t->bytes!=SL_BYTES||t->key_scale_lock>1||(t->node[180]&0xf8u))return 0;
    for(unsigned i=0;i<7;i++)if(t->reserved[i])return 0;
    for(unsigned i=0;i<3;i++)if(t->tail[i])return 0;
    for(unsigned n=353;n<SL_NODES;n++)if(!sl_node_domain(n,sl_get_node(t,n)))return 0;
    return 1;
}
static int sl_put_node(sl_table *t,unsigned node,unsigned value){
    if(!sl_valid(t)||!sl_node_domain(node,value))return 0;
    unsigned bit=node*3;for(unsigned i=0;i<3;i++){
        unsigned b=(bit+i)>>3,shift=(bit+i)&7;t->node[b]=(uint8_t)((t->node[b]&~(1u<<shift))|(((value>>i)&1u)<<shift));
    }return 1;
}
static int sl_put_step(sl_table *t,unsigned pattern,unsigned bass,unsigned step,unsigned locked){
    if(!sl_valid(t)||pattern>=32||bass>=2||step>=64||locked>1)return 0;
    uint8_t *b=&t->step[pattern*2+bass][step>>3];*b=(uint8_t)((*b&~(1u<<(step&7)))|(locked<<(step&7)));return 1;
}
static int sl_runtime_path(const sl_table *t,unsigned block,unsigned pattern,unsigned bass,sg_lock out[6]){
    if((!t||t->magic!=0x314b4c53u||t->version!=1||t->bytes!=SL_BYTES||t->key_scale_lock>1)||!out||(block>=192&&block!=255)||pattern>=32||bass>=2)return 0;
    unsigned slot=pattern*2+bass,indices[5]={0,block<192?1+block:0,193+pattern,225+slot,289+slot};
    sg_lock path[6]={{0}};for(unsigned i=0;i<5;i++)if(i!=1||block!=255)path[i].fields=sl_get_node(t,indices[i]);
    unsigned note=sl_get_node(t,353+slot*2),seed=sl_get_node(t,354+slot*2);
    if(!sl_node_domain(353+slot*2,note)||!sl_node_domain(354+slot*2,seed))return 0;
    path[5].fields=(note&(SG_NOTES|SG_SCOPE)?SG_NOTES:0)|(seed&(SG_SEED|SG_SCOPE)?SG_SEED:0);
    for(unsigned i=0;i<8;i++)path[5].steps[i>>2]|=(uint32_t)t->step[slot][i]<<((i&3)*8);
    for(unsigned i=0;i<6;i++)out[i]=path[i];return 1;
}

static int sl_path(const sl_table *t,unsigned block,unsigned pattern,unsigned bass,sg_lock out[6]){return sl_valid(t)&&sl_runtime_path(t,block,pattern,bass,out);}

static int sl_is_default(const sl_table *t){if(!sl_valid(t)||t->key_scale_lock!=1)return 0;for(unsigned i=0;i<SL_NODE_BYTES;i++)if(t->node[i])return 0;for(unsigned i=0;i<SL_SLOTS;i++)for(unsigned j=0;j<8;j++)if(t->step[i][j])return 0;return 1;}
