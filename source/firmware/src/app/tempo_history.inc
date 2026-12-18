/* UI-owned auxiliary record. A zero-run16B entry owns only tempo. Composition
 * may append the same8B trailer to a normal core-generated musical entry. */
enum {UD_TEMPO_FLAG=8192u,UD_TEMPO_BYTES=16u,UD_TEMPO_MAGIC=0x544du};
static void tempo_history_pack(uint8_t *p,const tempo_owner *v){memcpy(p,&v->live,4);ud_put16(p+4,v->saved);}
static tempo_owner tempo_history_unpack(const uint8_t *p){tempo_owner value;memcpy(&value.live,p,4);value.saved=ud_get16(p+4);value.reserved=0;return value;}
#ifdef X0X_COMPOSITION_HISTORY
/* Validate the entire musical prefix before callbacks can publish any owner.
 * The unchanged core consumes only its runs and ignores this validated tail. */
static int aux_history_entry(undo_t *u,int k){
 if(u->n<0||u->n>UNDO_MAX||u->cur<0||u->cur>u->n||u->used>UNDO_POOL)return -1;
 if(k<0||k>=u->n)return 0;
 if(u->at[k]>u->at[k+1]||u->at[k+1]>u->used||u->at[k+1]-u->at[k]<8u)return -1;
 const uint8_t *start=u->pool+u->at[k],*end=u->pool+u->at[k+1],*e=start+8;
 unsigned flags=ud_get16(start+6);
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
 if(flags&LEH_FLAG)return flags==LEH_FLAG&&(unsigned)(end-start)==16u&&!ud_get16(start)&&!ud_get16(start+2)&&!ud_get16(start+4)&&le_history_payload_valid(e)?2:-1;
#endif
 if(!(flags&UD_TEMPO_FLAG))return 0;
 unsigned runs=ud_get16(start),first=0,last=0;
 if((unsigned)(end-start)<UD_TEMPO_BYTES||flags!=(UD_TEMPO_FLAG|(runs?4096u:0u)))return -1;
 const uint8_t *tail=end-8;
 for(unsigned i=0;i<runs;i++){
  if((unsigned)(tail-e)<4u)return -1;unsigned off=ud_get16(e),n=ud_get16(e+2),padded=(n+1u)&~1u;e+=4;
  if(!n||off>u->len||n>u->len-off||padded>(unsigned)(tail-e)||(i&&off<last))return -1;
  if((n&1u)&&e[n])return -1;if(!i)first=off;last=off+n;e+=padded;
 }
 if(e!=tail||ud_get16(start+2)!=(runs?first:0)||ud_get16(start+4)!=(runs?last-1:0)||ud_get16(tail+6)!=UD_TEMPO_MAGIC)return -1;
 tempo_owner value=tempo_history_unpack(tail);return tempo_owner_valid(&value)?1:-1;
}
#endif
/* Pending ordinary edits become the next undo entry; redo is then discarded
 * by the existing policy. Never reinterpret their target as a tempo entry. */
static int aux_history_target(int redo,int *index){
 if(!undo_ready||UI_PENDING_BYTES(&undo))return 0;int k=redo?undo.cur:undo.cur-1;if(k<0||k>=undo.n)return 0;
#ifdef X0X_COMPOSITION_HISTORY
 int kind=aux_history_entry(&undo,k);if(kind>0&&index)*index=k;return kind;
#else
 if(undo.at[k]>undo.at[k+1]||undo.at[k+1]>undo.used||undo.at[k+1]-undo.at[k]<8u)return -1;
 const uint8_t *e=undo.pool+undo.at[k];if(!(ud_get16(e+6)&UD_TEMPO_FLAG))return 0;
 if(undo.at[k+1]-undo.at[k]!=UD_TEMPO_BYTES||ud_get16(e)||ud_get16(e+2)||ud_get16(e+4)||ud_get16(e+6)!=UD_TEMPO_FLAG||ud_get16(e+14)!=UD_TEMPO_MAGIC)return -1;
 tempo_owner value=tempo_history_unpack(e+8);if(!tempo_owner_valid(&value))return -1;if(index)*index=k;return 1;
#endif
}
static int tempo_history_target(int redo,int *index){int kind=aux_history_target(redo,index);return kind==2?0:kind;}
static int tempo_history_preflight(int redo){
 int kind=aux_history_target(redo,0);if(kind<0)return VR_INVALID;if(!kind)return VR_OK;
#ifdef X0X_LIVE_EUCLIDEAN_RUNTIME
 if(kind==2)return seq.transport_stage||seq.transport_hold||seq.req_start||seq.req_stop||seq.req_cont?VR_BUSY:VR_OK;
#endif
 if(seq.transport_stage)return VR_BUSY;tempo_owner value;uint32_t clock[2];return engine_tempo_profile_read(&value,clock,0)?VR_OK:VR_BUSY;
}
/* Only called after capacity checks and ordinary pending-edit commit. */
static void tempo_history_make_room(unsigned bytes){
 undo.n=undo.cur;undo.used=undo.at[undo.n];
#ifdef X0X_UNDO_BATCH_ROOM
 ud_make_room(&undo,bytes);
#else
 while(undo.n>0&&(undo.n>=UNDO_MAX||undo.used+bytes>UNDO_POOL))ud_drop_oldest(&undo);
#endif
}
static void aux_history_append(unsigned flags,const uint8_t *payload){
 tempo_history_make_room(UD_TEMPO_BYTES);
 uint8_t *e=undo.pool+undo.used;memset(e,0,8);ud_put16(e+6,flags);memcpy(e+8,payload,8);
 undo.used+=UD_TEMPO_BYTES;undo.n++;undo.cur=undo.n;undo.at[undo.n]=undo.used;
}
static void tempo_history_append(const tempo_owner *before){uint8_t payload[8];tempo_history_pack(payload,before);ud_put16(payload+6,UD_TEMPO_MAGIC);aux_history_append(UD_TEMPO_FLAG,payload);}
/* Core cursor swap has completed. Save exactly what this explicit Undo took
 * away, including a later manual tempo; Redo restores that pair byte-exact. */
static void tempo_history_swap(int redo){
 int k=redo?undo.cur-1:undo.cur;uint8_t *payload=undo.pool+undo.at[k+1]-8;tempo_owner next=tempo_history_unpack(payload),current={seq.bpm,proj.set.bpm_x10,0};
 tempo_history_pack(payload,&current);engine_tempo_profile_commit(&next);
}
