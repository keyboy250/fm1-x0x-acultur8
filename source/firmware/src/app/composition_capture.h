/* Private main-thread capture ABI; no wire or persistent fields. */
#pragma once
#include "tempo_owner.h"
#if defined(X0X_COMPOSITION_APPLY_ERRORS) && !defined(X0X_COMPOSITION_ERROR_CLIENTS)
#error Apply errors require capture and private error clients
#endif
#if defined(X0X_COMPOSITION_ERROR_CLIENTS) && (!defined(X0X_COMPOSITION_OUTER_DIAGNOSTICS) || !defined(X0X_COMPOSITION_STAGING) || !defined(X0X_COMPOSITION_SESSION))
#error Error clients require qualified capture diagnostics, staging and sessions
#endif
enum {CX_EPOCH,CX_CLOCK_GENERATION,CX_CLOCK_CONFIGURATION,CX_EXTERNAL,CX_QUEUE_READ,CX_QUEUE_WRITE,CX_MOD_A,CX_MOD_B,CX_PERFORMANCE,CX_PERFORMANCE_APPLIED,CX_TIMING_HZ,CX_TIMING_GENERATION,CX_TIMING_UNIT,CX_TIMING_RECORD,CX_STAMP_WORDS};
typedef struct {uint32_t word[CX_STAMP_WORDS];tempo_owner tempo;} cx_engine_stamp;
int engine_composition_stamp(cx_engine_stamp *out,unsigned synth,unsigned kick);
int engine_composition_tempo_ready(unsigned synth);

#ifdef X0X_COMPOSITION_OUTER_DIAGNOSTICS
/* Caller-owned failure metadata. Contains no project/engine witness or Apply token. */
typedef struct {uint32_t version;int32_t status;uint16_t stage,detail;} cx_error_info;
enum {CX_ERROR_VERSION=0x43584501u}; /* distinct from both Apply witness versions */
enum {CX_ERROR_NONE,CX_ERROR_ADMISSION,CX_ERROR_STAGE,CX_ERROR_START,CX_ERROR_TEMPO,CX_ERROR_BASELINE,CX_ERROR_CAPTURE,CX_ERROR_EXPECTED,CX_ERROR_LIVE,CX_ERROR_FINAL,CX_ERROR_ARGUMENT};
enum {CXA_WIDER=1,CXA_HIERARCHY,CXA_SYNTH,CXA_MUSICAL,CXA_SONG,CXA_PROTECTED,CXA_UNDO,CXA_REVISION,CXA_EXTERNAL,CXA_REC,CXA_BUTTONS,CXA_KEYS,CXA_CONFIRM,CXA_PERFORMANCE,CXA_SAVE_WAIT,CXA_SAVE_HOLD,CXA_PLAYING,CXA_START,CXA_STOP,CXA_CONTINUE,CXA_STAGE,CXA_HOLD,CXA_QUEUE};
#ifdef X0X_COMPOSITION_ERROR_CLIENTS
enum {CX_ERROR_RESULT=11,CX_ERROR_OWNER,CX_ERROR_PLAN};
#ifdef X0X_COMPOSITION_APPLY_ERRORS
enum {CX_ERROR_PUBLICATION=14,CX_ERROR_ACCEPT,CX_ERROR_HISTORY};
/* Private callers may read caches, but may never publish output into them. */
static int review_client_output_disjoint(const void *out,unsigned bytes);
#endif
#endif
typedef char cx_error_info_size[(sizeof(cx_error_info)==12)?1:-1];
#endif
