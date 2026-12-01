#include "effects.h"
#include <stdint.h>

// Drive control variables
#define DRIVE_THRESHOLD 786432

// Tremolo control variables
#define TREMOLO_HALF_PERIOD (TREMOLO_SAMPLE_RATE / 2U)

u32 effect_drive(u32 sample, u32 gain)
{
    int32_t x = (int32_t)(sample & 0x00FFFFFFU);
    int32_t y;

    /* PCM24 to signed 32-bit. */
    if (x & 0x00800000) {
        x -= 0x01000000;
    }

    /* Bound the gain even if called outside the UI. */
    if (gain < DRIVE_GAIN_MIN) {
        gain = DRIVE_GAIN_MIN;
    } else if (gain > DRIVE_GAIN_MAX) {
        gain = DRIVE_GAIN_MAX;
    }

    /* Variable gain; the product fits in int32_t for gain 1..8. */
    y = x * (int32_t)gain;

    /* Symmetric hard clipping, fixed threshold. */
    if (y > DRIVE_THRESHOLD) {
        y = DRIVE_THRESHOLD;
    } else if (y < -DRIVE_THRESHOLD) {
        y = -DRIVE_THRESHOLD;
    }

    return (u32)y & 0x00FFFFFFU;
}

u32 tremolo_next_gain(u32 *phase, u32 rate_hz)
{
    u32 p = *phase;
    u32 triangle;
    u32 gain_q8;

    if (rate_hz < TREMOLO_RATE_MIN)
        rate_hz = TREMOLO_RATE_MIN;
    else if (rate_hz > TREMOLO_RATE_MAX)
        rate_hz = TREMOLO_RATE_MAX;

    /* Generate triangular waveform */
    triangle = (p < TREMOLO_HALF_PERIOD)
             ? p : TREMOLO_SAMPLE_RATE - p;

    /* Calculate instantaneous gain */
    gain_q8 = 256U - (TREMOLO_DEPTH_Q8 * triangle)
                    / TREMOLO_HALF_PERIOD;

    /* Update oscillator phase */
    p += rate_hz;

    if (p >= TREMOLO_SAMPLE_RATE)
        p -= TREMOLO_SAMPLE_RATE;

    *phase = p;

    return gain_q8;
}

u32 effect_tremolo(u32 sample, u32 gain_q8)
{
    int32_t x = (int32_t)(sample & 0x00FFFFFFU);
    int32_t y;

    if (gain_q8 >= 256U)
        return sample;

    /* PCM24 to signed 32-bit */
    if (x & 0x00800000)
        x -= 0x01000000;

    /* Amplitude modulation */
    y = (x * (int32_t)gain_q8) / 256;

    /* Convert back to PCM24 */
    return (u32)y & 0x00FFFFFFU;
}

