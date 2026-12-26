#include "effects.h"
#include <stdint.h>
#include <arm_neon.h>

// Drive control variables
#define DRIVE_THRESHOLD 786432

// Tremolo control variables
#define TREMOLO_HALF_PERIOD (TREMOLO_SAMPLE_RATE / 2U)

// Delay control variables
#define DELAY_FEEDBACK_Q8 96U
#define DELAY_MIX_Q8      128U

#define DELAY_MAX_FRAMES \
    (DELAY_SAMPLE_RATE * DELAY_TIME_MAX_MS / 1000U)

static int32_t delay_buffer[DELAY_MAX_FRAMES][2];

static u32 delay_write_index = 0U;
static u32 delay_valid_frames = 0U;

// Chorus control variables
#define CHORUS_BUFFER_FRAMES \
    (((CHORUS_BASE_DELAY_MS + CHORUS_DEPTH_MAX_MS) \
    * CHORUS_SAMPLE_RATE / 1000U) + 1U)

static int32_t chorus_buffer[CHORUS_BUFFER_FRAMES][2];

static u32 chorus_write_index = 0U;
static u32 chorus_valid_frames = 0U;
static u32 chorus_phase = 0U;

static inline uint32x4_t gain_clip_neon(uint32x4_t raw,
										int32x4_t gains,
										int32x4_t lower,
										int32x4_t upper)
{
	// PCM24 to signed 32-bit
    const uint32x4_t shifted = vshlq_n_u32(raw, 8);

    const int32x4_t x = vshrq_n_s32(
        vreinterpretq_s32_u32(shifted), 8
    );

    // Apply gain
    int32x4_t y = vmulq_s32(x, gains);

    /* Hard clipping */
    y = vmaxq_s32(y, lower);
    y = vminq_s32(y, upper);

    /* Convert back to PCM24 */
    return vandq_u32(
        vreinterpretq_u32_s32(y),
        vdupq_n_u32(0x00FFFFFFU)
    );
}

static inline void apply_gain_clip(u32 *buffer,
								   u32 size,
								   int32_t gain,
								   int32_t low,
								   int32_t high)
{
    const int32x4_t gains = vdupq_n_s32(gain);
    const int32x4_t lower = vdupq_n_s32(low);
    const int32x4_t upper = vdupq_n_s32(high);

    const u32 end = size & ~3U;

    for (u32 i = 0U; i < end; i += 4U) {
        // Load four samples
        const uint32x4_t raw =
            vld1q_u32(&buffer[i]);

        // Process and store four samples
        vst1q_u32(
            &buffer[i],
            gain_clip_neon(raw, gains, lower, upper)
        );
    }

    if (end != size) {

        uint32_t tail[4] = {0U, 0U, 0U, 0U};
        const u32 count = size - end;

        for (u32 j = 0U; j < count; ++j)
            tail[j] = buffer[end + j];

        vst1q_u32(
            tail,
            gain_clip_neon(
                vld1q_u32(tail), gains, lower, upper
            )
        );

        for (u32 j = 0U; j < count; ++j)
            buffer[end + j] = tail[j];
    }
}


void effect_drive(u32 *buffer, u32 size, u32 gain)
{
    // Bound the gain
    if (gain < DRIVE_GAIN_MIN)
        gain = DRIVE_GAIN_MIN;

    else if (gain > DRIVE_GAIN_MAX)
        gain = DRIVE_GAIN_MAX;

    // Apply drive
    apply_gain_clip(
        buffer,
        size,
        (int32_t)gain,
        -DRIVE_THRESHOLD,
        DRIVE_THRESHOLD
    );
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

static int32_t delay_clip24(int32_t sample)
{
    if (sample > 8388607)
        return 8388607;

    if (sample < -8388608)
        return -8388608;

    return sample;
}

static int32_t delay_decode24(u32 sample)
{
    int32_t x = (int32_t)(sample & 0x00FFFFFFU);

    if (x & 0x00800000)
        x -= 0x01000000;

    return x;
}

void effect_delay_frame(u32 *left, u32 *right,
                        u32 delay_ms)
{
    u32 delay_frames;
    u32 read_index;
    u32 channel;

    int32_t input[2];
    int32_t delayed;
    int32_t output[2];

    /* Limit delay time */
    if (delay_ms < DELAY_TIME_MIN_MS)
        delay_ms = DELAY_TIME_MIN_MS;

    else if (delay_ms > DELAY_TIME_MAX_MS)
        delay_ms = DELAY_TIME_MAX_MS;

    /* Convert milliseconds to stereo frames */
    delay_frames = (DELAY_SAMPLE_RATE * delay_ms)
                   / 1000U;

    /* Calculate delayed sample position */
    read_index = (delay_write_index
                  + DELAY_MAX_FRAMES
                  - delay_frames)
                  % DELAY_MAX_FRAMES;

    input[0] = delay_decode24(*left);
    input[1] = delay_decode24(*right);

    for (channel = 0U; channel < 2U; ++channel) {

        /* Read the delayed sample */
        if (delay_valid_frames >= delay_frames)
            delayed = delay_buffer[read_index][channel];
        else
            delayed = 0;

        /* Store input + feedback */
        delay_buffer[delay_write_index][channel] =
            delay_clip24(
                input[channel] +
                (delayed * (int32_t)DELAY_FEEDBACK_Q8)
                / 256
            );

        /* Output = dry signal + delayed signal */
        output[channel] = delay_clip24(
            input[channel] +
            (delayed * (int32_t)DELAY_MIX_Q8)
            / 256
        );
    }

    /* Advance circular buffer */
    ++delay_write_index;

    if (delay_write_index >= DELAY_MAX_FRAMES)
        delay_write_index = 0U;

    if (delay_valid_frames < DELAY_MAX_FRAMES)
        ++delay_valid_frames;

    /* Convert back to PCM24 */
    *left  = (u32)output[0] & 0x00FFFFFFU;
    *right = (u32)output[1] & 0x00FFFFFFU;
}

void delay_reset(void)
{
    delay_write_index = 0U;
    delay_valid_frames = 0U;
}

void effect_boost(u32 *buffer, u32 size)
{
    apply_gain_clip(
        buffer,
        size,
        (int32_t)BOOST_GAIN,
        -8388608,
        8388607
    );
}

static u32 chorus_next_delay_q8(u32 depth_ms)
{
    u32 triangle;
    u32 base_q8;
    u32 depth_q8;
    u32 delay_q8;

    /* Limit modulation depth */
    if (depth_ms < CHORUS_DEPTH_MIN_MS)
        depth_ms = CHORUS_DEPTH_MIN_MS;

    else if (depth_ms > CHORUS_DEPTH_MAX_MS)
        depth_ms = CHORUS_DEPTH_MAX_MS;

    /* Generate triangular LFO */
    triangle = (chorus_phase < CHORUS_SAMPLE_RATE / 2U)
             ? chorus_phase
             : CHORUS_SAMPLE_RATE - chorus_phase;

    /* Convert milliseconds to Q8 frames */
    base_q8 = CHORUS_BASE_DELAY_MS
              * CHORUS_SAMPLE_RATE / 1000U * 256U;

    depth_q8 = depth_ms
               * CHORUS_SAMPLE_RATE / 1000U * 256U;

    /* Calculate instantaneous delay */
    delay_q8 = base_q8 - depth_q8
             + (2U * depth_q8 * triangle)
             / (CHORUS_SAMPLE_RATE / 2U);

    /* Update oscillator phase */
    chorus_phase += CHORUS_RATE_HZ;

    if (chorus_phase >= CHORUS_SAMPLE_RATE)
        chorus_phase -= CHORUS_SAMPLE_RATE;

    return delay_q8;
}

void effect_chorus_frame(u32 *left, u32 *right, u32 depth_ms)
{
    u32 delay_q8 = chorus_next_delay_q8(depth_ms);

    /* Separate integer and fractional parts */
    u32 whole = delay_q8 >> 8;
    u32 frac  = delay_q8 & 0xFFU;

    /* Calculate read positions */
    u32 read0 = (chorus_write_index
                 + CHORUS_BUFFER_FRAMES
                 - whole)
                 % CHORUS_BUFFER_FRAMES;

    u32 read1 = (read0 == 0U)
              ? CHORUS_BUFFER_FRAMES - 1U
              : read0 - 1U;

    int32_t input[2] = {
        delay_decode24(*left),
        delay_decode24(*right)
    };

    int32_t output[2];

    for (u32 ch = 0U; ch < 2U; ++ch) {

        if (chorus_valid_frames >= whole + 1U) {

            int32_t a = chorus_buffer[read0][ch];
            int32_t b = chorus_buffer[read1][ch];

            /* Linear interpolation */
            int32_t delayed =
                (a * (int32_t)(256U - frac)
               + b * (int32_t)frac) / 256;

            /* Dry/Wet mix: 50% / 50% */
            output[ch] = (input[ch] + delayed) / 2;

        } else {

            /* Passthrough until history is available */
            output[ch] = input[ch];
        }

        /* Store original input, without feedback */
        chorus_buffer[chorus_write_index][ch] =
            input[ch];
    }

    /* Advance circular buffer */
    ++chorus_write_index;

    if (chorus_write_index >= CHORUS_BUFFER_FRAMES)
        chorus_write_index = 0U;

    if (chorus_valid_frames < CHORUS_BUFFER_FRAMES)
        ++chorus_valid_frames;

    /* Convert back to PCM24 */
    *left  = (u32)output[0] & 0x00FFFFFFU;
    *right = (u32)output[1] & 0x00FFFFFFU;
}

void chorus_reset(void)
{
    chorus_write_index = 0U;
    chorus_valid_frames = 0U;
    chorus_phase = 0U;
}
