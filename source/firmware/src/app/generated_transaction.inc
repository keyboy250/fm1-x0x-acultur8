/* SPDX-License-Identifier: GPL-3.0-only */
/* Exact shared admission and history sequence for staged project edits.
 * Callers retain validation, engine refresh, dirty state and lease ownership. */
#ifdef X0X_EUCLIDEAN_PROJECT
static POLY_COLD int ui_generated_full(const project_t *candidate)
{return UI_PENDING_BYTES(&undo)>UNDO_POOL||ca_undo_bytes((const uint8_t *)candidate+UNDO_OFF,(const uint8_t *)&proj+UNDO_OFF,sizeof undo_shadow)>UNDO_POOL;}
static POLY_COLD void ui_generated_mark(void)
{if(undo_commit(&undo)>0)ud_put16(undo.pool+undo.at[undo.cur-1]+6,4096u);}
static POLY_COLD void ui_generated_touch(void)
{UI_OUTLINE_INVALIDATE();mark_dirty();ui.act_t=plat_ms();}
static POLY_COLD void ui_generated_commit(const project_t *candidate)
{undo_commit(&undo);proj=*candidate;ui_generated_mark();}
#define UI_GENERATED_MARK() ui_generated_mark()
#define UI_GENERATED_TOUCH() ui_generated_touch()
#define UI_GENERATED_FULL(candidate) ui_generated_full(candidate)
#define UI_GENERATED_COMMIT(candidate) ui_generated_commit(candidate)
#else
#define UI_GENERATED_MARK() do {if(undo_commit(&undo)>0)ud_put16(undo.pool+undo.at[undo.cur-1]+6,4096u);} while(0)
#define UI_GENERATED_TOUCH() do {UI_OUTLINE_INVALIDATE();mark_dirty();ui.act_t=plat_ms();} while(0)
#define UI_GENERATED_FULL(candidate) (UI_PENDING_BYTES(&undo)>UNDO_POOL||ca_undo_bytes((const uint8_t *)candidate+UNDO_OFF,(const uint8_t *)&proj+UNDO_OFF,sizeof undo_shadow)>UNDO_POOL)
#define UI_GENERATED_COMMIT(candidate) do {undo_commit(&undo);proj=*candidate;if(undo_commit(&undo)>0)ud_put16(undo.pool+undo.at[undo.cur-1]+6,4096u);} while(0)
#endif

/* In the sampler-separated main the outline invalidator is exactly a no-op.
 * Share the same dirty/activity sequence; retain the original expression in
 * other profiles and with the Euclidean feature off. */
#if defined(X0X_EUCLIDEAN_PROJECT) && defined(X0X_MAIN_SAMPLER_SEPARATION)
#define UI_GENERATED_ACTIVITY() ui_generated_touch()
#else
#define UI_GENERATED_ACTIVITY() do {mark_dirty();ui.act_t=plat_ms();} while(0)
#endif

/* Preserve the exact short-circuit transport admission suffix at each caller. */
#ifdef X0X_EUCLIDEAN_PROJECT
static POLY_COLD int ui_generated_transport_busy(void)
{return seq.playing||seq.req_start||seq.req_stop||seq.req_cont||seq.transport_stage||seq.transport_hold||engine_queue_read()!=engine_queue_written();}
#define UI_GENERATED_TRANSPORT_BUSY() ui_generated_transport_busy()
#else
#define UI_GENERATED_TRANSPORT_BUSY() (seq.playing||seq.req_start||seq.req_stop||seq.req_cont||seq.transport_stage||seq.transport_hold||engine_queue_read()!=engine_queue_written())
#endif

/* Exact cold-owner subexpressions; preserve each caller's prefix/suffix order. */
#ifdef X0X_EUCLIDEAN_PROJECT
static POLY_COLD int ui_generated_legacy_busy(void){return external_edit || ui.rec || ui.keys || perf_testing() || save_wait || ui_saves_held();}
static POLY_COLD int ui_generated_owner_busy(void){return external_edit||ui.rec||ui.btn||ui.keys||ui.overlay==O_ASK||perf_testing()||save_wait||ui_saves_held()||UI_GENERATED_TRANSPORT_BUSY();}
#define UI_GENERATED_LEGACY_BUSY() ui_generated_legacy_busy()
#define UI_GENERATED_OWNER_BUSY() ui_generated_owner_busy()
#else
#define UI_GENERATED_LEGACY_BUSY() (external_edit || ui.rec || ui.keys || perf_testing() || save_wait || ui_saves_held())
#define UI_GENERATED_OWNER_BUSY() (external_edit||ui.rec||ui.btn||ui.keys||ui.overlay==O_ASK||perf_testing()||save_wait||ui_saves_held()||UI_GENERATED_TRANSPORT_BUSY())
#endif
