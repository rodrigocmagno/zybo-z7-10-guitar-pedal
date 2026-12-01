/******************************************************************************
 * @file audio.c
 * Audio driver.
 *
 * @authors RoHegbeC
 *
 * @date 2014-Oct-30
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
 * Modified : SSM2603 LINE IN / headphone audio driver.
 *****************************************************************************/

#include "audio.h"
#include "xiic.h"
#include "xil_io.h"
#include "xil_printf.h"
#include "sleep.h"

/* Use the AXI IIC base address from the newly generated BSP. */
#if defined(XPAR_AXI_IIC_0_BASEADDR)
#define AUDIO_IIC_BASEADDR XPAR_AXI_IIC_0_BASEADDR
#elif defined(XPAR_IIC_0_BASEADDR)
#define AUDIO_IIC_BASEADDR XPAR_IIC_0_BASEADDR
#else
#error "AXI IIC base address not found in xparameters.h"
#endif

/* Preserve the original I2S clock configuration: bits [2:0] = 101
 * (48 kHz setting in the Digilent IP). Leave all other bits unchanged.
 */
#define I2S_RATE_MASK   0x07U
#define I2S_RATE_48KHZ  0x05U

/* SSM2603 control word: 7-bit register address followed by 9-bit data. */
XStatus fnAudioWriteToReg(u8 reg_addr, u16 data)
{
    u8 tx[2];
    unsigned int sent;

    if (reg_addr > 0x7FU || data > 0x1FFU) {
        return XST_FAILURE;
    }

    tx[0] = (u8)((reg_addr << 1) | ((data >> 8) & 0x01U));
    tx[1] = (u8)(data & 0xFFU);

    sent = XIic_Send(AUDIO_IIC_BASEADDR, IIC_SLAVE_ADDR,
                    tx, sizeof(tx), XIIC_STOP);

    if (sent != sizeof(tx)) {
        xil_printf("Audio I2C error: reg=0x%x, sent=%u/2\r\n",
                   (unsigned int)reg_addr, sent);
        return XST_FAILURE;
    }

    return XST_SUCCESS;
}

/* Configure the I2S IP and codec using the original register values,
 * write order and delays. Stop at the first failed I2C write.
 */
XStatus fnAudioStartupConfig(void)
{
    u32 clock_config;
    unsigned int i;
    static const struct {
        u8 reg;
        u16 data;
    } config[] = {
        { R6_POWER_MGMT,    0x030U },
        { R0_LEFT_ADC_VOL,  0x017U },
        { R1_RIGHT_ADC_VOL, 0x017U },
        { R2_LEFT_DAC_VOL,  0x179U },
        { R3_RIGHT_DAC_VOL, 0x179U },
        { R4_ANALOG_PATH,   0x000U },
        { R5_DIGITAL_PATH,  0x000U },
        { R7_DIGITAL_IF,    0x00AU },
        { R8_SAMPLE_RATE,   0x000U }
    };

    clock_config = Xil_In32(I2S_CLOCK_CONTROL_REG);
    clock_config = (clock_config & ~I2S_RATE_MASK) | I2S_RATE_48KHZ;
    Xil_Out32(I2S_CLOCK_CONTROL_REG, clock_config);

    /* Preserve the original RX transfer-control sequence. */
    Xil_Out32(I2S_TRANSFER_CONTROL_REG, 0x02U);
    Xil_Out32(I2S_TRANSFER_CONTROL_REG, 0x00U);

    if (fnAudioWriteToReg(R15_SOFTWARE_RESET, 0x000U) != XST_SUCCESS) {
        return XST_FAILURE;
    }
    usleep(1000U);

    for (i = 0U; i < sizeof(config) / sizeof(config[0]); ++i) {
        if (fnAudioWriteToReg(config[i].reg, config[i].data) != XST_SUCCESS) {
            return XST_FAILURE;
        }
    }
    usleep(1000U);

    if (fnAudioWriteToReg(R9_ACTIVE, 0x001U) != XST_SUCCESS) {
        return XST_FAILURE;
    }

    return fnAudioWriteToReg(R6_POWER_MGMT, 0x020U);
}

XStatus fnInitAudio(void)
{
    return fnAudioStartupConfig();
}

/* Select LINE IN and the DAC path to headphone output, as in the
 * original working passthrough. Do not start the DMA here.
 */
XStatus fnSetLineInput(void)
{
    if (fnAudioWriteToReg(R4_ANALOG_PATH, 0x012U) != XST_SUCCESS) {
        return XST_FAILURE;
    }

    return fnAudioWriteToReg(R5_DIGITAL_PATH, 0x000U);
}
