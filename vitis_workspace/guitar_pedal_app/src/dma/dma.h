/*
 * dma.h
 *
 *  Created on: Jan 20, 2015
 *      Author: ROHegbeC
 */

#ifndef DMA_H_
#define DMA_H_

#include "xaxidma.h"
#include "xil_printf.h"
#include "xparameters.h"

/************************** Variable Definitions *****************************/

/************************** Function Definitions *****************************/

void fnS2MMInterruptHandler(void *Callback);
void fnMM2SInterruptHandler(void *Callback);
XStatus fnConfigDma(XAxiDma *AxiDma);

#endif /* DMA_H_ */
