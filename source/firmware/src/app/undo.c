/* SPDX-License-Identifier: GPL-3.0-only */
/* Undo and redo by difference.
 *
 * The undoable state is one region of bytes (the project after its settings). A shadow copy holds
 * it as it was at the last commit; a commit (the end of a gesture: ui.c decides when) compares the
 * two and stores the runs of bytes that changed, as one entry, with their previous contents. Undo
 * swaps an entry's bytes with the region's, so the entry then holds what undo took away, and redo
 * swaps them back: one copy serves both directions. Every edit is undoable without any code at the
 * place that makes it.
 *
 * Entries live in a byte pool, oldest first; a new one drops the oldest until it fits, and drops
 * whatever was undone and not redone. An entry bigger than the whole pool cannot be kept: the
 * history is emptied (undo_commit says so).
 *
 * Entry: u16 run count, u16 first changed offset, u16 last, u16 pad, then per run u16 offset,
 * u16 length and its bytes, padded to 2. */
#include <stdint.h>

#ifndef UNDO_POOL
#define UNDO_POOL 18432u                 /* 18 KiB: retain the 8 KiB RAM reserve with backup/accessibility; oldest history expires first. */
#endif
#define UNDO_MAX 32
#define UNDO_GAP 8u                    /* unchanged bytes between changes cheaper to keep than a new run */

typedef struct {
    uint8_t *region, *shadow;
    uint32_t len;
#ifdef X0X_WIDER_LOCK_UNDO
    uint8_t *tail, *tail_shadow;
    uint32_t base_len;
#ifdef X0X_HIERARCHY_UNDO
    uint8_t *hierarchy,*hierarchy_shadow;
    uint32_t tail_end;
#endif
#endif
    uint8_t pool[UNDO_POOL];
    uint32_t used;
    uint32_t at[UNDO_MAX + 1];         /* entry k starts at pool[at[k]]; at[n] == used */
    int n, cur;                        /* entries kept; how many of them are applied */
} undo_t;

static uint16_t ud_get16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static void ud_put16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

/* shadow must have room for len bytes; the region as it is now is the starting point */
static void undo_init(undo_t *u, void *region, void *shadow, uint32_t len)
{
    uint32_t i;
    u->region = region;
    u->shadow = shadow;
    u->len = len;
#ifdef X0X_WIDER_LOCK_UNDO
    u->tail = u->tail_shadow = 0;
    u->base_len = len;
#ifdef X0X_HIERARCHY_UNDO
    u->hierarchy=u->hierarchy_shadow=0;u->tail_end=len;
#endif
#endif
    for (i = 0; i < len; i++)
        u->shadow[i] = u->region[i];
    u->used = 0;
    u->n = u->cur = 0;
    u->at[0] = 0;
}

/* forget the history and take the region as it is (a load, a factory reset kept as is) */
#ifdef X0X_WIDER_LOCK_UNDO
/* One appended logical region, with no extra history pool. Offsets remain16-bit;
 * existing project offsets are unchanged and storage metadata is never attached. */
static int ud_overlap(const void *a,uint32_t an,const void *b,uint32_t bn){
    uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;
    return an&&bn&&(x<=y?y-x<an:x-y<bn);
}
static int undo_attach_tail(undo_t *u,uint8_t *tail,uint8_t *shadow,uint32_t len){
    if(!tail||!shadow||tail==shadow||!len||u->tail||u->n||u->cur||u->used||u->len>65535u||len>65535u-u->len)return 0;
    if(ud_overlap(tail,len,shadow,len)||ud_overlap(tail,len,u->region,u->len)||ud_overlap(tail,len,u->shadow,u->len)||
       ud_overlap(shadow,len,u->region,u->len)||ud_overlap(shadow,len,u->shadow,u->len))return 0;
    u->tail=tail;u->tail_shadow=shadow;u->base_len=u->len;u->len+=len;
#ifdef X0X_HIERARCHY_UNDO
    u->tail_end=u->len;
#endif
    for(uint32_t i=0;i<len;i++)shadow[i]=tail[i];
    return 1;
}
#ifdef X0X_HIERARCHY_UNDO
static int undo_attach_hierarchy(undo_t *u,uint8_t *live,uint8_t *shadow,uint32_t len){
 if(!u->tail||!live||!shadow||!len||u->hierarchy||u->n||u->cur||u->used||u->len>65535u||len>65535u-u->len)return 0;
 uint32_t tail_len=u->tail_end-u->base_len;
 if(ud_overlap(live,len,shadow,len)||ud_overlap(live,len,u->region,u->base_len)||ud_overlap(live,len,u->shadow,u->base_len)||
    ud_overlap(shadow,len,u->region,u->base_len)||ud_overlap(shadow,len,u->shadow,u->base_len)||
    ud_overlap(live,len,u->tail,tail_len)||ud_overlap(live,len,u->tail_shadow,tail_len)||
    ud_overlap(shadow,len,u->tail,tail_len)||ud_overlap(shadow,len,u->tail_shadow,tail_len))return 0;
 u->hierarchy=live;u->hierarchy_shadow=shadow;u->tail_end=u->len;u->len+=len;
 for(uint32_t i=0;i<len;i++)shadow[i]=live[i];
 return 1;
}
static uint8_t *ud_region_at(undo_t *u,uint32_t at){return at<u->base_len?u->region+at:at<u->tail_end?u->tail+at-u->base_len:u->hierarchy+at-u->tail_end;}
static uint8_t *ud_shadow_at(undo_t *u,uint32_t at){return at<u->base_len?u->shadow+at:at<u->tail_end?u->tail_shadow+at-u->base_len:u->hierarchy_shadow+at-u->tail_end;}
#else
static uint8_t *ud_region_at(undo_t *u,uint32_t at){return at<u->base_len?u->region+at:u->tail+at-u->base_len;}
static uint8_t *ud_shadow_at(undo_t *u,uint32_t at){return at<u->base_len?u->shadow+at:u->tail_shadow+at-u->base_len;}
#endif
#define UD_REGION(u,at) (*ud_region_at((u),(at)))
#define UD_SHADOW(u,at) (*ud_shadow_at((u),(at)))
static void undo_reset(undo_t *u){
#ifdef X0X_HIERARCHY_UNDO
    uint8_t *hierarchy=u->hierarchy,*hierarchy_shadow=u->hierarchy_shadow;
    uint32_t hierarchy_len=u->len-u->tail_end,tail_len=u->tail_end-u->base_len;
    uint8_t *tail=u->tail,*shadow=u->tail_shadow;uint32_t base=u->base_len;
    undo_init(u,u->region,u->shadow,base);
    if(tail_len)(void)undo_attach_tail(u,tail,shadow,tail_len);
    if(hierarchy_len)(void)undo_attach_hierarchy(u,hierarchy,hierarchy_shadow,hierarchy_len);
#else
    uint8_t *tail=u->tail,*shadow=u->tail_shadow;uint32_t n=u->len-u->base_len,base=u->base_len;
    undo_init(u,u->region,u->shadow,base);
    if(n)(void)undo_attach_tail(u,tail,shadow,n);
#endif
}
#else
#define UD_REGION(u,at) ((u)->region[(at)])
#define UD_SHADOW(u,at) ((u)->shadow[(at)])
static void undo_reset(undo_t *u) { undo_init(u, u->region, u->shadow, u->len); }
#endif

#ifdef X0X_UNDO_BATCH_ROOM
/* Batch the original oldest-first eviction without changing stale pool or
 * inactive index bytes. Each affected pool byte is assigned at most once. */
static void ud_make_room(undo_t *u,uint32_t need)
{
 unsigned drop=0,n=(unsigned)u->n;uint32_t used=u->used;
 while(drop<n&&(n-drop>=UNDO_MAX||used-u->at[drop]+need>UNDO_POOL))drop++;
 if(!drop)return;
 uint32_t prior[UNDO_MAX+1];for(unsigned k=0;k<=n;k++)prior[k]=u->at[k];
 uint32_t lo=0;
 for(unsigned j=drop;j;j--){uint32_t hi=used-prior[j];for(uint32_t i=lo;i<hi;i++)u->pool[i]=u->pool[i+prior[j]];lo=hi;}
 for(unsigned k=0;k<n;k++){unsigned j=drop<n-k?drop:n-k;u->at[k]=prior[k+j]-prior[j];}
 u->used=used-prior[drop];u->n-=(int)drop;u->cur-=(int)drop;
}

#else
static void ud_drop_oldest(undo_t *u)
{
    uint32_t sz = u->at[1], i;
    int k;
    for (i = sz; i < u->used; i++)
        u->pool[i - sz] = u->pool[i];
    u->used -= sz;
    for (k = 0; k < u->n; k++)
        u->at[k] = u->at[k + 1] - sz;
    u->n--;
    u->cur--;
}

#endif

/* Pure main-only run scan. *at receives the first changed byte, and the
 * result is the span through the last change before a gap of UNDO_GAP equal
 * bytes. No region, shadow, journal or history mutation. Zero means exhausted. */
#ifdef __clang__
#define UD_SCAN_COLD __attribute__((noinline,minsize))
#else
#define UD_SCAN_COLD __attribute__((noinline))
#endif
static UD_SCAN_COLD uint32_t ud_run(const uint8_t *a,const uint8_t *b,uint32_t len,uint32_t *at)
{
    uint32_t first=*at,end,q;
    while(first<len && a[first]==b[first])first++;
    *at=first;
    if(first==len)return 0;
    end=first;
    for(q=first+1;q<len && q-end<=UNDO_GAP;q++)if(a[q]!=b[q])end=q;
    return end-first+1;
}

#ifdef X0X_WIDER_LOCK_UNDO
/* Runs never straddle the region boundary. One entry may contain both kinds. */
static UD_SCAN_COLD uint32_t ud_next_run(undo_t *u,uint32_t limit,uint32_t *at){
    if(*at<u->base_len){
        uint32_t n=ud_run(u->region,u->shadow,limit<u->base_len?limit:u->base_len,at);
        if(n)return n;
    }
    if(*at>=limit)return 0;
#ifdef X0X_HIERARCHY_UNDO
    if(*at<u->tail_end){
        uint32_t local=*at-u->base_len,n=ud_run(u->tail,u->tail_shadow,(limit<u->tail_end?limit:u->tail_end)-u->base_len,&local);
        *at=local+u->base_len;if(n)return n;
    }
    if(*at>=limit)return 0;
    uint32_t local=*at-u->tail_end,n=ud_run(u->hierarchy,u->hierarchy_shadow,limit-u->tail_end,&local);
    *at=local+u->tail_end;return n;
#else
    uint32_t local=*at-u->base_len,n=ud_run(u->tail,u->tail_shadow,limit-u->base_len,&local);
    *at=local+u->base_len;return n;
#endif
}
#define UD_RUN(u,limit,at) ud_next_run((u),(limit),(at))
static UD_SCAN_COLD uint32_t ud_pending_bytes(undo_t *u){
    uint32_t at=0,size=8,runs=0;
    while(at<u->len){uint32_t n=UD_RUN(u,u->len,&at);if(!n)break;size+=4u+((n+1u)&~1u);runs++;at+=n;}
    return runs?size:0;
}
#define UI_PENDING_BYTES(u) ud_pending_bytes(u)
#else
#define UD_RUN(u,limit,at) ud_run((u)->region,(u)->shadow,(limit),(at))
#define UI_PENDING_BYTES(u) ca_undo_bytes((u)->region,(u)->shadow,(u)->len)
#endif

/* the changes since the last commit, as one entry. 1 = an entry was made, 0 = nothing changed,
 * -1 = too big to keep (the history is emptied; the region is the new starting point) */
static int undo_commit_extra(undo_t *u,unsigned flag,const uint8_t *extra,unsigned bytes)
{
    uint32_t i = 0, sz = 8+bytes, runs = 0, lo = 0, hi = 0;
    uint8_t *e;
    /* first pass: the runs and the entry's size */
    while (i < u->len) {
        uint32_t n=UD_RUN(u,u->len,&i);
        if(!n)break;
        if(!runs)lo=i;
        hi=i+n-1;runs++;
        sz+=4u+((n+1u)&~1u);i+=n;
    }
    if (!runs && !bytes)
        return 0;
    u->n = u->cur;                                        /* what was undone is gone */
    u->used = u->at[u->n];
    if (sz > UNDO_POOL) {
        undo_reset(u);
        return -1;
    }
#ifdef X0X_UNDO_BATCH_ROOM
    ud_make_room(u,sz);
#else
    while (u->n > 0 && (u->n >= UNDO_MAX || u->used + sz > UNDO_POOL))
        ud_drop_oldest(u);
#endif
    e = u->pool + u->used;
    ud_put16(e, runs);
    ud_put16(e + 2, lo);
    ud_put16(e + 4, hi);
    ud_put16(e + 6, flag);
    e += 8;
    /* second pass, the same runs: the previous bytes into the entry, the shadow brought up to date */
    i = lo;
    while (runs && i <= hi) {
        uint32_t s,end,k,n=UD_RUN(u,hi+1u,&i);
        if(!n)break;
        s=i;end=i+n-1;
        ud_put16(e, s);
        ud_put16(e + 2, end - s + 1u);
        e += 4;
        for (k = s; k <= end; k++) {
            *e++ = UD_SHADOW(u,k);
            UD_SHADOW(u,k) = UD_REGION(u,k);
        }
        if ((end - s + 1u) & 1u)
            *e++ = 0;
        i = end + 1u;
    }
    if(bytes) memcpy(e,extra,bytes);
    u->used += sz;
    u->n++;
    u->cur = u->n;
    u->at[u->n] = u->used;
    return 1;
}

static int undo_commit(undo_t *u) { return undo_commit_extra(u,0,0,0); }

/* swap entry k with the region; changed(off, len) for every run, after the swap */
static void ud_swap(undo_t *u, int k, void (*changed)(uint32_t off, uint32_t len))
{
    uint8_t *e = u->pool + u->at[k];
    uint32_t runs = ud_get16(e), r;
    e += 8;
    for (r = 0; r < runs; r++) {
        uint32_t off = ud_get16(e), n = ud_get16(e + 2), j;
        e += 4;
        for (j = 0; j < n; j++) {
            uint8_t t = UD_REGION(u,off + j);
            UD_REGION(u,off + j) = e[j];
            UD_SHADOW(u,off + j) = e[j];
            e[j] = t;
        }
        e += (n + 1u) & ~1u;
        if (changed)
            changed(off, n);
    }
}

/* the span an entry touches (for naming it) */
static void undo_span(const undo_t *u, int k, uint32_t *lo, uint32_t *hi)
{
    *lo = ud_get16(u->pool + u->at[k] + 2);
    *hi = ud_get16(u->pool + u->at[k] + 4);
}

/* 1 = done (lo / hi: what it touched), 0 = nothing to undo / redo. Commit first: an edit that has
 * not been committed yet is not in the history. */
static int undo_undo(undo_t *u, void (*changed)(uint32_t, uint32_t), uint32_t *lo, uint32_t *hi)
{
    if (u->cur == 0)
        return 0;
    u->cur--;
    undo_span(u, u->cur, lo, hi);
    ud_swap(u, u->cur, changed);
    return 1;
}

static int undo_redo(undo_t *u, void (*changed)(uint32_t, uint32_t), uint32_t *lo, uint32_t *hi)
{
    if (u->cur >= u->n)
        return 0;
    undo_span(u, u->cur, lo, hi);
    ud_swap(u, u->cur, changed);
    u->cur++;
    return 1;
}


