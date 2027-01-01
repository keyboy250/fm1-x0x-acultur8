/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

#define NO_SAVE_AUTOSAVE_OFF 57u

enum {
    AUTOSAVE_OFF_OK = 0,
    AUTOSAVE_OFF_BAD_REQUEST = 1,
    AUTOSAVE_OFF_BUSY = 2,
    AUTOSAVE_OFF_BAD_VERSION = 3,
    AUTOSAVE_OFF_SAVE_PENDING = 4
};

unsigned ui_autosave_off_no_save(void);
