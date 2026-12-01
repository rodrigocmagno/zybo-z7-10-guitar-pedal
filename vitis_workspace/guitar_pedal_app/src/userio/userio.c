/******************************************************************************
 * @file userio.c
 *
 * @authors Elod Gyorgy
 *
 * @date 2015-Jan-15
 *
 * @copyright
 * (c) 2015 Copyright Digilent Incorporated
 * All Rights Reserved
 *
 * This program is free software; distributed under the terms of BSD 3-clause
 * license ("Revised BSD License", "New BSD License", or "Modified BSD License")
 *
 * Redistribution and use in source and binary forms, with or without modification,
 * are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this
 *    list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 *    this list of conditions and the following disclaimer in the documentation
 *    and/or other materials provided with the distribution.
 * 3. Neither the name(s) of the above-listed copyright holder(s) nor the names
 *    of its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
 * CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
 * OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 * Adapted : four buttons and four switches, polling.
 *****************************************************************************/

#include "xparameters.h"
#include "userio.h"
#include <stddef.h>

#define USERIO_DEVICE_ID XPAR_AXI_GPIO_0_DEVICE_ID

XStatus fnInitUserIO(XGpio *psGpio)
{
    if (psGpio == NULL) {
        return XST_INVALID_PARAM;
    }

    if (XGpio_Initialize(psGpio, USERIO_DEVICE_ID) != XST_SUCCESS) {
        return XST_FAILURE;
    }

    /* Reject an inconsistent BSP instead of forcing IsDual. */
    if (psGpio->IsDual != TRUE) {
        return XST_FAILURE;
    }

    if (XGpio_SelfTest(psGpio) != XST_SUCCESS) {
        return XST_FAILURE;
    }

    /* Both GPIO channels are inputs */
    XGpio_SetDataDirection(psGpio, BTN_CHANNEL, BTN_MASK);
    XGpio_SetDataDirection(psGpio, SW_CHANNEL, SW_MASK);

    /* Polling only. Disable GPIO IRQs if the IP supports them. */
    if (psGpio->InterruptPresent == TRUE) {
        XGpio_InterruptGlobalDisable(psGpio);
        XGpio_InterruptDisable(psGpio, XGPIO_IR_MASK);
        XGpio_InterruptClear(psGpio, XGPIO_IR_MASK);
    }

    return XST_SUCCESS;
}

u32 fnReadButtons(XGpio *psGpio)
{
    return XGpio_DiscreteRead(psGpio, BTN_CHANNEL) & BTN_MASK;
}

u32 fnReadSwitches(XGpio *psGpio)
{
    return XGpio_DiscreteRead(psGpio, SW_CHANNEL) & SW_MASK;
}
