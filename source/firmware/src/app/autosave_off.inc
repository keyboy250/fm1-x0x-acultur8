/* SPDX-License-Identifier: GPL-3.0-only */
#include "autosave_off_protocol.h"

/* Never consume an explicit Save. Suppress the GLO final-autosave latch
 * as part of the same RAM-only change. Keep the project's dirty flag. */
POLY_COLD unsigned ui_autosave_off_no_save(void)
{
    uint32_t saved = plat_control_enter();
    unsigned status = AUTOSAVE_OFF_OK;
    if (save_wait)
        status = AUTOSAVE_OFF_SAVE_PENDING;
    else if (ui.view != V_HOME || ui.overlay != O_NONE || ui_pattern_query_busy())
        status = AUTOSAVE_OFF_BUSY;
    else {
        proj.set.autosave_off = 1;
        ui.last_autosave = 0;
    }
    plat_control_leave(saved);
    return status;
}
