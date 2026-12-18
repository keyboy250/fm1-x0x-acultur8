/* SPDX-License-Identifier: GPL-3.0-only */
static int ui_locked_generation_ready(int panel){
 unsigned buttons=panel?ui.btn&~((1u<<B_OCTUP)|(1u<<B_OCTDN)):ui.btn;
 return !project_write_protected()&&!external_edit&&!ui.rec&&!ui.keys&&!buttons&&ui.overlay!=O_ASK&&!perf_testing()&&!save_wait&&!ui_saves_held()&&!seq.playing&&!seq.req_start&&!seq.req_stop&&!seq.req_cont&&!seq.transport_stage&&!seq.transport_hold&&engine_queue_read()==engine_queue_written();
}
/* Return0 only for the explicit fully-unlocked legacy path; old behavior is
 * then run verbatim. Constrained roll/refusal is terminal and never falls back. */
static int ui_legacy_locked_action(int up){
 if(!synth_project_valid(&proj.synth)||!variant_valid(&proj.variant)){say("INVALID LOCK CONTEXT",0);return 1;}
 unsigned bass=(unsigned)bidx(),pattern=seq.ppat[PART_303A+bass],block=ui.song_sel;sg_request q;int strict=0;
 int rc=engine_generation_request(pattern,bass,block,0,0,proj.pat[pattern].bass[bass].gen.seed,&q,&strict);
 if(rc!=SG_OK){say(rc==SG_INVALID?"INVALID LOCK CONTEXT":"NO SHARED LEGAL NOTES",0);return 1;}
 if(!strict)return 0;
 if(!ui_locked_generation_ready(1)||!engine_transport_reserve()){say("STOP / RELEASE TO ROLL",0);return 1;}
 bpart_t candidate;uint32_t seed=up?tb3po_new_seed(plat_ms()^(ui.frame<<7)):proj.pat[pattern].bass[bass].gen.seed;
 uint32_t rng=proj.pat[pattern].bass[bass].gen.seed^plat_ms();
 rc=engine_legacy_roll(pattern,bass,block,up?1:2,seed,&rng,&candidate);
 if(rc==SG_OK&&memcmp(&candidate,&proj.pat[pattern].bass[bass],sizeof candidate)){
  if(UI_PENDING_BYTES(&undo)>UNDO_POOL)rc=SG_INVALID;
  else {undo_commit(&undo);proj.pat[pattern].bass[bass]=candidate;undo_commit(&undo);ui.gen_stale[bass]=0;UI_GENERATED_ACTIVITY();say(up?"LOCKED LINE: UNDO":"LOCKED MUTATE: UNDO",0);}
 }else if(rc==SG_OK)say("LOCKED: NO CHANGE",0);
 if(rc!=SG_OK)say(rc==SG_LOCK_CONFLICT?"LOCKED NOTE CONFLICT":"NO LEGAL ROLL: UNCHANGED",0);
 engine_transport_release();return 1;
}
