/* Private main-loop project transaction. Platform supplies NPB_IO() and
 * NPB_LEASE(on); physical range admission must finish before these hooks run.
 * Reference pinning follows verified storage operations, never Undo/live refs. */
static wt_meta npb_saved,npb_next;
static uint8_t npb_old_reference[WR_BYTES];
static uint8_t npb_known,npb_present,npb_pending,npb_write;
static void npb_begin(void){NPB_LEASE(1);}
static int npb_load(const void *ref,uint8_t *payload){
 wt_meta checked;return wt_load_project(NPB_IO(),(const wt_meta *)ref,payload,WR_STAGE_BYTES,&checked);
}
static void npb_observe(int rc){
 if(rc){npb_known=0;return;}
 wt_meta m;int decoded=wr_decode((const wide_project_reference *)proj.wider_reference,&m);
 npb_known=(uint8_t)(decoded==WL_OK||decoded==WL_EMPTY);npb_present=(uint8_t)(decoded==WL_OK);
 if(npb_present)npb_saved=m;
#ifdef NPB_RECOVERED
 if(npb_known)NPB_RECOVERED();
#endif
}
static void npb_loaded(int rc){npb_observe(rc);NPB_LEASE(0);}
static int npb_same_payload(const wt_meta *m,const uint8_t *payload,unsigned bytes){
 if(m->bytes!=bytes)return 0;
 const wt_io *io=NPB_IO();
 for(unsigned done=0;done<bytes;){
  unsigned n=bytes-done;if(n>256)n=256;unsigned left=WL_BODY-done%WL_BODY;if(n>left)n=left;
  if(io->read(io->ctx,m->bank,(done/WL_BODY)*WL_SECTOR+256+done%WL_BODY,io->scratch,n))return -1;
  if(memcmp(io->scratch,payload+done,n))return 0;done+=n;
 }return 1;
}
#ifdef X0X_OWNED_BANK_RETRY
#ifndef NPB_OWNED_READY
#error Owned retry requires platform ownership admission
#endif
/* Only a verified committed project with no extension can discard an invalid
 * unreferenced preparation in a range whose ownership is already established.
 * Generic stream callers retain their original foreign-data refusal. */
static int npb_plan_owned(const uint8_t *payload,unsigned bytes,wt_meta *out){
 int rc=wt_plan_project(NPB_IO(),payload,bytes,npb_present?&npb_saved:0,out);
 if(rc==WT_FOREIGN&&npb_known&&!npb_present&&NPB_OWNED_READY()){
  *out=(wt_meta){0,bytes,1,wl_crc(payload,bytes)};return WL_OK;
 }
 return rc;
}
#define NPB_PLAN(p,b,m) npb_plan_owned(p,b,m)
#else
#define NPB_PLAN(p,b,m) wt_plan_project(NPB_IO(),p,b,npb_present?&npb_saved:0,m)
#endif
static int npb_prepare(unsigned format,uint8_t *payload){
 if(!payload||npb_pending)return -9;
 if(!npb_known||!wt_ready(NPB_IO()))return -8;
 unsigned bytes=WIDER_PAYLOAD_BYTES(format);if(!wr_version(bytes))return -8;
 memcpy(payload,wider_lock_plane,WR_PAYLOAD_BYTES);
 if(bytes==WR_SPECIALISED_PAYLOAD_BYTES){if(!sx_pack(payload+WR_PAYLOAD_BYTES,SX_WIRE_BYTES,&specialised_hierarchy_live))return -8;}
 else if(bytes==WR_EXTENDED_PAYLOAD_BYTES){if(!mx_pack(payload+WR_PAYLOAD_BYTES,MX_WIRE_BYTES,&extended_hierarchy_live))return -8;}
 else if(bytes==WR_HIERARCHY_PAYLOAD_BYTES){if(!mh_pack(payload+WR_PAYLOAD_BYTES,MH_WIRE_BYTES,&hierarchy_live))return -8;}
 const wt_meta *committed=npb_present?&npb_saved:0;
 if(committed){wt_meta checked;int rc=wt_validate(NPB_IO(),committed->bank,&checked);if(rc||!wt_same(committed,&checked))return -8;}
 int same=npb_present?npb_same_payload(&npb_saved,payload,bytes):0;if(same<0)return -8;
 npb_write=(uint8_t)!same;if(same)npb_next=npb_saved;
 else {int rc=NPB_PLAN(payload,bytes,&npb_next);if(rc)return -8;}
 memcpy(npb_old_reference,proj.wider_reference,WR_BYTES);
 if(wr_encode((wide_project_reference *)proj.wider_reference,&npb_next))return -8;
 npb_pending=1;return 0;
}
static int npb_planned(void){return npb_pending!=0;}
/* Called only after the entire packed project fits. Recheck the exact proposal
 * before any bank mutation, then verify its committed root before project I/O. */
static int npb_commit(uint8_t *payload){
 if(!npb_pending)return -8;
 wt_meta live;if(wr_decode((const wide_project_reference *)proj.wider_reference,&live)||!wt_same(&live,&npb_next)||
    wl_crc(payload,npb_next.bytes)!=npb_next.crc||!wider_project_matches(payload,npb_next.bytes))return -8;
 if(!npb_write)return 0;
 wt_meta plan,stored;int rc=NPB_PLAN(payload,npb_next.bytes,&plan);
 if(rc||!wt_same(&plan,&npb_next))return -8;
 rc=wt_store_bank(NPB_IO(),payload,plan.bytes,plan.bank,plan.generation,&stored);
 return rc||!wt_same(&stored,&npb_next)?-8:0;
}
static void npb_finish(int rc){
 if(rc&&npb_pending)memcpy(proj.wider_reference,npb_old_reference,WR_BYTES);
 if(!rc)npb_observe(0);
 npb_pending=npb_write=0;NPB_LEASE(0);
}
