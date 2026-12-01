/*
 * Application state shared with the DMA interrupt handlers.
 * Based on demo.h (Sam Lowe, Copyright 2015, Digilent Inc.).
 */
#ifndef PSN50_MAIN_H_
#define PSN50_MAIN_H_

#include "xil_types.h"

/* Keep the original DMA interface; flags are written by the ISRs. */
typedef struct {
    u8 u8Verbose;
    u8 fDmaError;
    u8 fDmaS2MMEvent;
    u8 fDmaMM2SEvent;
} sDemo_t;

extern volatile sDemo_t Demo;

#endif
