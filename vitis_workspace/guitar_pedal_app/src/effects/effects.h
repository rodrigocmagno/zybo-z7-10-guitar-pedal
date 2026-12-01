#ifndef PSN50_EFFECTS_H_
#define PSN50_EFFECTS_H_

#include "xil_types.h"

//Drive
#define DRIVE_GAIN_MIN     6U
#define DRIVE_GAIN_MAX     8U
#define DRIVE_GAIN_DEFAULT 6U


//Tremolo
#define TREMOLO_SAMPLE_RATE  48000U

#define TREMOLO_RATE_MIN     1U
#define TREMOLO_RATE_MAX     10U
#define TREMOLO_RATE_DEFAULT 5U

#define TREMOLO_DEPTH_Q8     192U

u32 effect_drive(u32 sample, u32 gain);

u32 tremolo_next_gain(u32 *phase, u32 rate_hz);

u32 effect_tremolo(u32 sample, u32 gain_q8);

#endif
