/* SPDX-License-Identifier: GPL-3.0-only */
#include "pitch_lfo_range.h"
#include "../seq/harmony.h"

static int scale_degree(unsigned degree, int octave, unsigned key, uint16_t mask)
{
    unsigned offsets[12], count = 0;
    for (unsigned step = 0; step < 12; ++step) {
        if (mask & (1u << ((key + step) % 12)))
            offsets[count++] = step;
    }
    if (!count || !degree || degree > 128)
        return -1;
    unsigned index = degree - 1;
    return (octave + 1) * 12 + (int)(key + 12 * (index / count) + offsets[index % count]);
}

int pitch_lfo_prepare(pitch_lfo_range *out, const pitch_lfo_config *config,
                      unsigned project_key, unsigned project_mode)
{
    if (!out || !config || config->mode > PITCH_FOLLOW_KEY ||
        config->quantize > PITCH_SCALE || config->low > config->high)
        return 0;

    uint16_t mask = harmony_scale_mask(project_key, project_mode);
    if (!mask)
        return 0;

    int low, high;
    if (config->mode == PITCH_FOLLOW_KEY) {
        if (config->octave < -1 || config->octave > 9)
            return 0;
        low = scale_degree(config->low, config->octave, project_key, mask);
        high = scale_degree(config->high, config->octave, project_key, mask);
        if (low < 0 || high > 127)
            return 0;
    } else {
        if (config->high > 127)
            return 0;
        low = (int)config->low;
        high = (int)config->high;
    }

    if (config->quantize == PITCH_SCALE) {
        int note = low;
        while (note <= high && !(mask & (1u << (note % 12))))
            ++note;
        if (note > high)
            return 0;
    }
    *out = (pitch_lfo_range){(unsigned)low, (unsigned)high, config->quantize, mask};
    return 1;
}

uint32_t pitch_lfo_sample(const pitch_lfo_range *range, int wave)
{
    if (wave < -32767) wave = -32767;
    if (wave > 32767) wave = 32767;
    /* Bias the bipolar sample, then use an exact Q16 fraction. */
    unsigned fraction = ((unsigned)(wave + 32767) << 16) / 65534u;
    uint32_t pitch = (range->low << 16) + fraction * (range->high - range->low);
    if (range->quantize == PITCH_SMOOTH)
        return pitch;
    if (range->quantize == PITCH_SEMITONE)
        return ((pitch + 32768u) >> 16) << 16;

    int below = (int)(pitch >> 16);
    int above = (int)((pitch + 65535u) >> 16);
    while (below >= (int)range->low && !(range->scale_mask & (1u << (below % 12))))
        --below;
    while (above <= (int)range->high && !(range->scale_mask & (1u << (above % 12))))
        ++above;
    if (below < (int)range->low)
        return (unsigned)above << 16;
    if (above > (int)range->high || pitch - ((unsigned)below << 16) <= ((unsigned)above << 16) - pitch)
        return (unsigned)below << 16;
    return (unsigned)above << 16;
}
