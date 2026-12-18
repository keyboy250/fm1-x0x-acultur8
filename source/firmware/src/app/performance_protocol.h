/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "native_command_ids.h"
#include <stdint.h>
#include "performance_admission.h"
#define PW_VERSION 1u
#define PW_CACHE 8u
#define PW_MAX_REQUEST 52u
#define PW_MAX_REPLY 112u
enum {PW_CAPS,PW_SNAPSHOT,PW_SUBMIT,PW_RESULT,PW_AUTO_CAPS,PW_AUTO_STATE,PW_AUTO_SET,PW_AUTO_UNDO,PW_AUTO_REDO,PW_AUTO_ENABLE,PW_AUTO_RECEIPT};
enum {PW_OK,PW_BAD_FRAME,PW_BAD_SESSION,PW_NO_SESSION,PW_CONFLICT,PW_EXPIRED,PW_STALE_CONTEXT,PW_EXHAUSTED,PW_BAD_ID,PW_BAD_BUFFER,PW_BAD_ROUTE};
/* Experimental payload only. No editor command or MIDI address is assigned.
 * Single main producer, non-reentrant. Boot identity is not authentication.
 * Verification must be exactly1; errors/noncanonical flags refuse. The first
 * attempt, including failure, latches until boot. This API does not establish
 * hardware freshness on the caller's behalf. */
int pw_begin(const uint32_t boot[4],int verified_fresh_identity);
int pw_process(const uint8_t *input,uint32_t n,uint8_t *output,uint32_t capacity,uint32_t *written);

int pw_process_routed(const uint8_t *input,uint32_t n,uint8_t *output,uint32_t capacity,uint32_t *written,const performance_route_guard *guard);

#ifdef X0X_PERFORMANCE_USB_COMMAND
#define PW_MIDI_COMMAND X0X_CMD_PERFORMANCE
#endif

#ifdef X0X_PERFORMANCE_MOTION_WIRE
#if !defined(X0X_PERFORMANCE_MOTION_READBACK) || !defined(X0X_LEGACY_PROJECT_WRAPPER)
#error Motion paging requires the main motion/automatic profile
#endif
enum {PW_MOTION_CAPTURE=11,PW_MOTION_PAGE=12,PW_MOTION_CAPS=13};
#define PWM_PAGE_WORDS 12u
#define PWM_PAGES 5u
#endif
