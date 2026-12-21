/* SPDX-License-Identifier: GPL-3.0-only */
/* Optional per-synth settings in four formerly zero bytes of mod_config.
 * Zero mode is exactly the legacy representation. Follow degrees are stored
 * zero-based. The octave is stored with -1 represented by zero. */
#include "pitch_lfo_range.c"


static unsigned pitch_project_mode(const mod_config *config)
{
    return config->reserved & 3u;
}

static int pitch_project_valid(const mod_config *config)
{
    if (!pitch_project_mode(config))
        return !(config->reserved || config->lfo[0].reserved ||
                 config->lfo[1].reserved || config->pattern.reserved);
    return config->reserved < 32 && pitch_project_mode(config) <= PITCH_PROJECT_KEY &&
           (config->reserved >> 3) <= PITCH_SCALE &&
           config->lfo[0].reserved <= config->lfo[1].reserved &&
           config->lfo[1].reserved <= 127 &&
           (pitch_project_mode(config) == PITCH_ABSOLUTE ?
            config->pattern.reserved == 0 : config->pattern.reserved <= 10);
}

static int pitch_project_field(const mod_config *config, unsigned field)
{
    switch (field) {
    case PITCH_F_MODE: return pitch_project_mode(config);
    case PITCH_F_SOURCE: return (config->reserved >> 2) & 1u;
    case PITCH_F_QUANTIZE: return config->reserved >> 3;
    case PITCH_F_LOW: return config->lfo[0].reserved;
    case PITCH_F_HIGH: return config->lfo[1].reserved;
    case PITCH_F_OCTAVE: return config->pattern.reserved;
    default: return 0;
    }
}

static int pitch_project_put(mod_config *config, unsigned field, int value)
{
    static const uint8_t max[PITCH_FIELDS] = {2, 1, 2, 127, 127, 10};
    if (field >= PITCH_FIELDS || value < 0 || value > max[field])
        return 0;
    unsigned mode = pitch_project_mode(config);
    if (field == PITCH_F_MODE) {
        if ((unsigned)value == mode)
            return 1;
        config->reserved = (uint8_t)value;
        config->lfo[0].reserved = value == PITCH_ABSOLUTE ? 58 : 0;
        config->lfo[1].reserved = value == PITCH_ABSOLUTE ? 82 : value == PITCH_PROJECT_KEY ? 14 : 0;
        config->pattern.reserved = value == PITCH_PROJECT_KEY ? 4 : 0;
        if (value)
            config->reserved |= (value == PITCH_PROJECT_KEY ? PITCH_SCALE : PITCH_SEMITONE) << 3;
        return 1;
    }
    if (!mode || (field == PITCH_F_OCTAVE && mode != PITCH_PROJECT_KEY))
        return 0;
    switch (field) {
    case PITCH_F_SOURCE:
        config->reserved = (uint8_t)((config->reserved & ~4u) | ((unsigned)value << 2));
        break;
    case PITCH_F_QUANTIZE:
        config->reserved = (uint8_t)((config->reserved & 7u) | ((unsigned)value << 3));
        break;
    case PITCH_F_LOW:
        if (value > config->lfo[1].reserved) return 0;
        config->lfo[0].reserved = (uint8_t)value;
        break;
    case PITCH_F_HIGH:
        if (value < config->lfo[0].reserved) return 0;
        config->lfo[1].reserved = (uint8_t)value;
        break;
    case PITCH_F_OCTAVE:
        config->pattern.reserved = (uint8_t)value;
        break;
    }
    return 1;
}

static int pitch_project_prepare(const mod_config *config, pitch_lfo_range *range,
                                 unsigned key, unsigned scale)
{
    unsigned follow = pitch_project_mode(config) == PITCH_PROJECT_KEY;
    pitch_lfo_config selected = {
        follow ? PITCH_FOLLOW_KEY : PITCH_FIXED_NOTES,
        (unsigned)pitch_project_field(config, PITCH_F_QUANTIZE),
        config->lfo[0].reserved + follow,
        config->lfo[1].reserved + follow,
        (int)config->pattern.reserved - 1,
    };
    return pitch_lfo_prepare(range, &selected, key, scale);
}
