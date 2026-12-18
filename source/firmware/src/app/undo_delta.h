/* Include after the unchanged native undo.c. Caller exclusively owns project
 * and history throughout validation/publication. No planner or audio hook. */
#pragma once
/* ui.c also uses this spelling as a macro for its global shadow. Preserve the
 * caller's macro while referring to the already-defined undo_t member. */
#ifdef hierarchy_shadow
#pragma push_macro("hierarchy_shadow")
#undef hierarchy_shadow
#define UP_RESTORE_HIERARCHY_SHADOW 1
#endif
typedef struct {uint16_t offset;uint8_t before,after;} up_delta;
enum {UP_INVALID=-2,UP_STALE=-3,UP_FULL=-4,UP_ROUTE=-5};
static int up_overlap(const void *a,uint32_t an,const void *b,uint32_t bn){uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;return an&&bn&&(x<=y?y-x<an:x-y<bn);}
static unsigned up_segment(const undo_t *u,uint32_t at){
#ifdef X0X_WIDER_LOCK_UNDO
 if(at<u->base_len)return 0;
#ifdef X0X_HIERARCHY_UNDO
 return at<u->tail_end?1:2;
#else
 return 1;
#endif
#else
 (void)u;(void)at;return 0;
#endif
}
static int up_run(const undo_t *u,const up_delta *p,unsigned n,unsigned *index,uint32_t *lo,uint32_t *hi){
 while(*index<n&&p[*index].before==p[*index].after)(*index)++;
 if(*index==n)return 0;*lo=*hi=p[(*index)++].offset;unsigned segment=up_segment(u,*lo);
 while(*index<n){const up_delta *d=p+*index;if(d->before==d->after){(*index)++;continue;}if(up_segment(u,d->offset)!=segment||d->offset-*hi>UNDO_GAP)break;*hi=d->offset;(*index)++;}return 1;
}
#ifdef X0X_EUCLIDEAN_LIVE_REMOTE
#ifndef UP_BEFORE_ADMISSION
#define UP_BEFORE_ADMISSION() ((void)0)
#endif
#ifndef UP_AFTER_ADMISSION
#define UP_AFTER_ADMISSION() ((void)0)
#endif
static UD_SCAN_COLD int up_commit_guarded(undo_t *u,const up_delta *p,unsigned n,unsigned flags,int (*admit)(void *),void *ctx){
#else
static UD_SCAN_COLD int up_commit(undo_t *u,const up_delta *p,unsigned n,unsigned flags){
#endif
 if((flags&~4096u)||!u||!u->region||!u->shadow||!u->len||u->len>65535u||n>u->len||(n&&!p)||u->n<0||u->n>UNDO_MAX||u->cur<0||u->cur>u->n||u->used>UNDO_POOL||u->at[0]||u->at[u->n]!=u->used)return UP_INVALID;
 for(int k=0;k<u->n;k++)if(u->at[k+1]<u->at[k]+8u||u->at[k+1]>u->used)return UP_INVALID;
 unsigned bytes=n*sizeof *p;
 if(up_overlap(p,bytes,u,sizeof *u))return UP_INVALID;
#ifdef X0X_WIDER_LOCK_UNDO
 if(u->base_len>u->len)return UP_INVALID;
 if(up_overlap(p,bytes,u->region,u->base_len)||up_overlap(p,bytes,u->shadow,u->base_len))return UP_INVALID;
#ifdef X0X_HIERARCHY_UNDO
 if(u->tail_end<u->base_len||u->tail_end>u->len)return UP_INVALID;
 if((u->tail_end>u->base_len&&(!u->tail||!u->tail_shadow))||(u->len>u->tail_end&&(!u->hierarchy||!u->hierarchy_shadow)))return UP_INVALID;
 if(up_overlap(p,bytes,u->tail,u->tail_end-u->base_len)||up_overlap(p,bytes,u->tail_shadow,u->tail_end-u->base_len)||up_overlap(p,bytes,u->hierarchy,u->len-u->tail_end)||up_overlap(p,bytes,u->hierarchy_shadow,u->len-u->tail_end))return UP_INVALID;
#else
 if(u->len>u->base_len&&(!u->tail||!u->tail_shadow))return UP_INVALID;
 if(up_overlap(p,bytes,u->tail,u->len-u->base_len)||up_overlap(p,bytes,u->tail_shadow,u->len-u->base_len))return UP_INVALID;
#endif
#else
 if(up_overlap(p,bytes,u->region,u->len)||up_overlap(p,bytes,u->shadow,u->len))return UP_INVALID;
#endif
 /* A pending uncommitted gesture is refused, never silently merged. Main can
  * establish this before arming; the initial component checks it again here. */
#ifdef X0X_UNDO_SEGMENT_COMPARE
 /* Same complete logical equality check; skip empty optional segments. */
#ifdef X0X_WIDER_LOCK_UNDO
 if(u->base_len&&memcmp(u->region,u->shadow,u->base_len))return UP_STALE;
#ifdef X0X_HIERARCHY_UNDO
 if(u->tail_end>u->base_len&&memcmp(u->tail,u->tail_shadow,u->tail_end-u->base_len))return UP_STALE;
 if(u->len>u->tail_end&&memcmp(u->hierarchy,u->hierarchy_shadow,u->len-u->tail_end))return UP_STALE;
#else
 if(u->len>u->base_len&&memcmp(u->tail,u->tail_shadow,u->len-u->base_len))return UP_STALE;
#endif
#else
 if(memcmp(u->region,u->shadow,u->len))return UP_STALE;
#endif
#else
 for(uint32_t k=0;k<u->len;k++)if(UD_REGION(u,k)!=UD_SHADOW(u,k))return UP_STALE;
#endif /* X0X_UNDO_SEGMENT_COMPARE */
 for(unsigned k=0;k<n;k++)if(p[k].offset>=u->len||(k&&p[k].offset<=p[k-1].offset))return UP_INVALID;else if(UD_REGION(u,p[k].offset)!=p[k].before)return UP_STALE;
 unsigned at=0,runs=0;uint32_t size=8,lo=0,hi=0,first=0,last=0;
 while(up_run(u,p,n,&at,&lo,&hi)){if(!runs)first=lo;last=hi;runs++;size+=4+((hi-lo+2)&~1u);}
#ifdef X0X_EUCLIDEAN_LIVE_REMOTE
 if(size>UNDO_POOL)return UP_FULL;
 /* All validation precedes this decision; no project/history write does.
  * The caller retains exclusive ownership until publication completes.
  * Later IRQ arrivals are ordered after accepted publication, not allowed
  * to re-enter this owner or mutate its project/history. */
 if(admit){UP_BEFORE_ADMISSION();int admitted=admit(ctx);if(admitted)return admitted<0?admitted:UP_INVALID;UP_AFTER_ADMISSION();}
 if(!runs)return 0;
#else
 if(!runs)return 0;if(size>UNDO_POOL)return UP_FULL;
#endif
 /* Every refusal is above. Match the original journal and history policy. */
 u->n=u->cur;u->used=u->at[u->n];
#ifdef X0X_UNDO_BATCH_ROOM
 ud_make_room(u,size);
#else
 while(u->n>0&&(u->n>=UNDO_MAX||u->used+size>UNDO_POOL))ud_drop_oldest(u);
#endif
 uint8_t *entry=u->pool+u->used;ud_put16(entry,runs);ud_put16(entry+2,first);ud_put16(entry+4,last);ud_put16(entry+6,flags);entry+=8;
 unsigned pi=0;at=0;
 while(up_run(u,p,n,&at,&lo,&hi)){
  ud_put16(entry,lo);ud_put16(entry+2,hi-lo+1);entry+=4;
  for(uint32_t k=lo;k<=hi;k++){
   while(pi<n&&p[pi].offset<k)pi++;uint8_t old=UD_REGION(u,k),next=pi<n&&p[pi].offset==k?p[pi].after:old;
   *entry++=old;UD_REGION(u,k)=UD_SHADOW(u,k)=next;
  }
  if((hi-lo+1)&1u)*entry++=0;
 }
 u->used+=size;u->n++;u->cur=u->n;u->at[u->n]=u->used;return 1;
}
#ifdef X0X_EUCLIDEAN_LIVE_REMOTE
static UD_SCAN_COLD int up_commit(undo_t *u,const up_delta *p,unsigned n,unsigned flags){return up_commit_guarded(u,p,n,flags,0,0);}
#endif
#ifdef UP_RESTORE_HIERARCHY_SHADOW
#pragma pop_macro("hierarchy_shadow")
#undef UP_RESTORE_HIERARCHY_SHADOW
#endif
