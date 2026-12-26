
#ifndef PSN50_EFFECTS_H_
#define PSN50_EFFECTS_H_

#include "xil_types.h"

// Boost
#define BOOST_GAIN              2U

// Drive
#define DRIVE_GAIN_MIN          6U
#define DRIVE_GAIN_MAX          8U
#define DRIVE_GAIN_DEFAULT      6U

// Tremolo
#define TREMOLO_SAMPLE_RATE     48000U
#define TREMOLO_RATE_MIN        1U
#define TREMOLO_RATE_MAX        10U
#define TREMOLO_RATE_DEFAULT    5U
#define TREMOLO_DEPTH_Q8        192U

// Delay
#define DELAY_SAMPLE_RATE       48000U
#define DELAY_TIME_MIN_MS       100U
#define DELAY_TIME_MAX_MS       600U
#define DELAY_TIME_DEFAULT_MS   300U
#define DELAY_TIME_STEP_MS      50U

// Chorus
#define CHORUS_SAMPLE_RATE      48000U
#define CHORUS_BASE_DELAY_MS    15U
#define CHORUS_RATE_HZ          1U
#define CHORUS_DEPTH_MIN_MS     1U
#define CHORUS_DEPTH_MAX_MS     5U
#define CHORUS_DEPTH_DEFAULT_MS 3U

// Drive
void effect_drive(u32 *buffer, u32 size, u32 gain);

// Tremolo
u32 tremolo_next_gain(u32 *phase, u32 rate_hz);
u32 effect_tremolo(u32 sample, u32 gain_q8);

// Delay
void effect_delay_frame(u32 *left, u32 *right, u32 delay_ms);
void delay_reset(void);

// Chorus
void effect_chorus_frame(u32 *left, u32 *right, u32 depth_ms);
void chorus_reset(void);

// Boost
void effect_boost(u32 *buffer, u32 size);

#endif
