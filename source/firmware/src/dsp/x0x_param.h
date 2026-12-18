/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X parameter descriptors, shared by every sound engine.
 *
 * Every user-facing sound parameter is a "pot": an integer 0..max (max is 127 for a
 * continuous control, n-1 for an n-way switch), exactly like 9W9's panel. The UI
 * draws and edits them from these descriptors alone, and a project stores the
 * integers, so a saved sound is engine-version independent as long as a pot keeps
 * its meaning. */
#pragma once
#include <stdint.h>

/* X0X's pan: a balance law, pot 0..127, 64 = centre. Centre is 1 on both sides exactly (a centred
 * mix is the mono one, bit for bit); toward a side the other fades along a quarter cosine and the
 * near side stays at 1. cosine: a 5-term even polynomial, |error| < 2e-4 over the quarter turn. */
static inline void x0x_pan_gains(int pot, float *l, float *r)
{
    float q = pot >= 64 ? (float)(pot - 64) / 63.0f : (float)(pot - 64) / 64.0f, x, c;
    x = q * 1.5707963f;
    x *= x;
    c = 1.0f + x * (-0.5f + x * (0.041666667f + x * (-0.0013888889f + x * 0.0000248016f)));
    if (pot <= 0 || pot >= 127)
        c = 0.0f;                                 /* hard over: nothing on the far side, exactly */
    *l = q > 0.0f ? c : 1.0f;
    *r = q < 0.0f ? c : 1.0f;
}

/* a pan gain gliding toward its target over a block of n samples (one pole, ~10 ms): returns the
 * per-sample step for a linear ramp from *cur, and moves *cur to where the block ends. Settled, the
 * step is 0 and *cur is the target exactly */
static inline float x0x_glide_block(float *cur, float tgt, int n)
{
    float c = *cur, e;
    if (c == tgt)
        return 0.0f;
    e = (tgt - c) * (n >= 441 ? 1.0f : (float)n * (1.0f / 441.0f));   /* ~1 - exp(-n / 441) for small n */
    if (tgt - (c + e) < 1e-5f && (c + e) - tgt < 1e-5f)
        e = tgt - c;
    *cur = c + e;
    return e / (float)n;
}

#ifdef X0X_PARAM_DICTIONARY
typedef struct __attribute__((packed,aligned(1))){uint16_t name_off;uint8_t format;} x0x_param_t;
typedef struct {x0x_param_t base;uint8_t max,def;const char *const *names;} xp_dynamic_t;
#ifdef X0X_PARAM_FORMAT_PACK
/* Immutable dictionary only: full max byte, seven-bit default, nine-bit choice offset. */
typedef struct __attribute__((packed,aligned(1))){uint8_t max;uint16_t def:7,choices:9;} xp_format_t;
#define XP_FORMAT_INIT(m,d,c) {(m)+0u*sizeof(char[((m)>=0&&(m)<=255&&(d)>=0&&(d)<=127&&(c)>=0&&(c)<=511)?1:-1]),(d),(c)}
#else
typedef struct __attribute__((packed,aligned(2))){uint8_t max,def;uint16_t choices;} xp_format_t;
#define XP_FORMAT_INIT(m,d,c) {(m),(d),(c)}
#endif
typedef char xp_record_size[(sizeof(x0x_param_t)==3)?1:-1];
#ifdef X0X_PARAM_FORMAT_PACK
typedef char xp_format_size[(sizeof(xp_format_t)==3)?1:-1];
#else
typedef char xp_format_size[(sizeof(xp_format_t)==4)?1:-1];
#endif
#if UINTPTR_MAX==UINT32_MAX
typedef char xp_dynamic_size[(sizeof(xp_dynamic_t)==12)?1:-1];
#endif
#ifndef X0X_PARAM_INLINE_MASK
#define X0X_PARAM_INLINE_MASK 4
#endif
#ifdef X0X_PARAM_TEXT_BOOT_PACK
extern unsigned char xp_text[];
void xp_text_init(void);
#else
extern const unsigned char xp_text[];
#endif
extern const xp_format_t xp_formats[];
extern const uint16_t xp_choices[];
#if (X0X_PARAM_INLINE_MASK & 1)
static inline const char *xp_name(const x0x_param_t *p){return p->name_off?(const char *)(xp_text+p->name_off):0;}
#else
const char *xp_name(const x0x_param_t *p);
#endif
#if (X0X_PARAM_INLINE_MASK & 2)
static inline uint8_t xp_max(const x0x_param_t *p){return p->format==255?((const xp_dynamic_t *)p)->max:xp_formats[p->format].max;}
#else
uint8_t xp_max(const x0x_param_t *p);
#endif
#if (X0X_PARAM_INLINE_MASK & 4)
static inline uint8_t xp_default(const x0x_param_t *p){return p->format==255?((const xp_dynamic_t *)p)->def:xp_formats[p->format].def;}
#else
uint8_t xp_default(const x0x_param_t *p);
#endif
#if (X0X_PARAM_INLINE_MASK & 8)
static inline int xp_has_names(const x0x_param_t *p){return p->format==255?((const xp_dynamic_t *)p)->names!=0:xp_formats[p->format].choices!=0;}
#else
int xp_has_names(const x0x_param_t *p);
#endif
#if (X0X_PARAM_INLINE_MASK & 16)
static inline const char *xp_choice(const x0x_param_t *p,unsigned v){
 if(p->format==255)return ((const xp_dynamic_t *)p)->names[v];
 unsigned off=xp_choices[xp_formats[p->format].choices+v];return off?(const char *)(xp_text+off):0;
}
#else
const char *xp_choice(const x0x_param_t *p,unsigned v);
#endif
static inline x0x_param_t *xp_dynamic_base(xp_dynamic_t *p){return &p->base;}
static inline void xp_set_max(x0x_param_t *p,uint8_t v){((xp_dynamic_t *)p)->max=v;}
static inline void xp_set_names(x0x_param_t *p,const char *const *v){((xp_dynamic_t *)p)->names=v;}
static inline void xp_set_bar_block(x0x_param_t *p,int block){p->name_off=block?275:646;}
#else
#ifdef X0X_COMPACT_PARAM_METADATA
#define X0X_PARAM_LAYOUT __attribute__((packed,aligned(2)))
#else
#define X0X_PARAM_LAYOUT
#endif
typedef struct X0X_PARAM_LAYOUT {
    const char *name;                 /* <= 6 characters: drawn above a knob */
    uint8_t max;                      /* 127 = continuous; else switch with max+1 positions */
    uint8_t def;                      /* power-on value */
    const char *const *names;         /* switch: max+1 labels (<= 5 chars), else 0 */
} x0x_param_t;
#ifdef X0X_COMPACT_PARAM_METADATA
typedef char x0x_param_compact_size[(sizeof(x0x_param_t)==2*sizeof(void *)+2)?1:-1];
#endif
#undef X0X_PARAM_LAYOUT

/* Descriptor access boundary. Keep the original representation in this stage.
 * Named choice-vector access remains available only for legacy consumers;
 * dictionary integration must migrate those consumers explicitly. */
static inline const char *xp_name(const x0x_param_t *p) { return p->name; }
static inline uint8_t xp_max(const x0x_param_t *p) { return p->max; }
static inline uint8_t xp_default(const x0x_param_t *p) { return p->def; }
static inline int xp_has_names(const x0x_param_t *p) { return p->names != 0; }
static inline const char *xp_choice(const x0x_param_t *p,unsigned v) { return p->names[v]; }
static inline const char *const *xp_legacy_names(const x0x_param_t *p) { return p->names; }
static inline void xp_set_max(x0x_param_t *p,uint8_t v) { p->max=v; }
static inline void xp_set_name(x0x_param_t *p,const char *v) { p->name=v; }
static inline void xp_set_names(x0x_param_t *p,const char *const *v) { p->names=v; }

static inline x0x_param_t *xp_dynamic_base(x0x_param_t *p){return p;}
static inline void xp_set_bar_block(x0x_param_t *p,int block){p->name=block?"BLOCK":"BAR";}
#endif
