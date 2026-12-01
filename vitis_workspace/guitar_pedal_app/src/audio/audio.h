/******************************************************************************
 * @file audio.h
 * Audio driver include file.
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
 * Modified: SSM2603 LINE IN / headphone audio driver.
 *****************************************************************************/

#ifndef AUDIO_H_
#define AUDIO_H_

#include "xil_types.h"
#include "xstatus.h"
#include "xparameters.h"

/* register map of the Digilent I2S AXI-Lite IP. */
#define AUDIO_CTL_ADDR XPAR_D_AXI_I2S_AUDIO_0_AXI_L_BASEADDR
#define IIC_SLAVE_ADDR 0x1AU

enum i2sRegisters {
    I2S_RESET_REG            = AUDIO_CTL_ADDR,
    I2S_TRANSFER_CONTROL_REG = AUDIO_CTL_ADDR + 0x04U,
    I2S_FIFO_CONTROL_REG     = AUDIO_CTL_ADDR + 0x08U,
    I2S_DATA_IN_REG          = AUDIO_CTL_ADDR + 0x0CU,
    I2S_DATA_OUT_REG         = AUDIO_CTL_ADDR + 0x10U,
    I2S_STATUS_REG           = AUDIO_CTL_ADDR + 0x14U,
    I2S_CLOCK_CONTROL_REG    = AUDIO_CTL_ADDR + 0x18U,
    I2S_PERIOD_COUNT_REG     = AUDIO_CTL_ADDR + 0x1CU,
    I2S_STREAM_CONTROL_REG   = AUDIO_CTL_ADDR + 0x20U
};

/* SSM2603 codec register addresses. */
enum ssm2603Registers {
    R0_LEFT_ADC_VOL   = 0x00,
    R1_RIGHT_ADC_VOL  = 0x01,
    R2_LEFT_DAC_VOL   = 0x02,
    R3_RIGHT_DAC_VOL  = 0x03,
    R4_ANALOG_PATH    = 0x04,
    R5_DIGITAL_PATH   = 0x05,
    R6_POWER_MGMT     = 0x06,
    R7_DIGITAL_IF     = 0x07,
    R8_SAMPLE_RATE    = 0x08,
    R9_ACTIVE         = 0x09,
    R15_SOFTWARE_RESET = 0x0F
};

/* Initialize AXI IIC before calling these functions.
 * All functions return XST_SUCCESS or XST_FAILURE.
 * DMA transfers and streaming are managed by the application, not this driver.
 */
XStatus fnAudioWriteToReg(u8 reg_addr, u16 data);
XStatus fnAudioStartupConfig(void);
XStatus fnInitAudio(void);
XStatus fnSetLineInput(void);

#endif /* AUDIO_H_ */
