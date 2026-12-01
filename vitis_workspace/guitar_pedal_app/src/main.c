/*
 * Guitar pedal
 * Zybo Z7-10 / Vitis 2019.2 / AXI DMA Simple Mode.
 * Initial validation: audio passthrough, volume and GPIO polling.
 */
#include "main.h"
#include "audio/audio.h"
#include "dma/dma.h"
#include "iic/iic.h"
#include "intc/intc.h"
#include "userio/userio.h"
#include "sleep.h"
#include "xil_cache.h"
#include "xil_io.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xstatus.h"
#include <stdint.h>

#define BLOCK_WORDS 1024U
#define BLOCK_BYTES (BLOCK_WORDS * sizeof(u32))
#define I2S_S2MM_EN 0x01U
#define I2S_MM2S_EN 0x02U
#define SAMPLE24_MIN (-8388608)
#define SAMPLE24_MAX 8388607

/* DDR buffers: one for reception and the other for transmission. */
static u32 audio_buffers[2][BLOCK_WORDS] __attribute__((aligned(64)));

volatile sDemo_t Demo = {0};
static XIic sIic;
static XAxiDma sAxiDma;
static XGpio sUserIO;
static XScuGic sIntc;

/* Only the DMA uses interrupts; USERIO is polled. */
static const ivt_t ivt[] = {
    {XPAR_FABRIC_AXI_DMA_0_S2MM_INTROUT_INTR,
     (XInterruptHandler)fnS2MMInterruptHandler, &sAxiDma},
    {XPAR_FABRIC_AXI_DMA_0_MM2S_INTROUT_INTR,
     (XInterruptHandler)fnMM2SInterruptHandler, &sAxiDma}
};

/* Q8 gain: 256 = unity gain. Start at 100% for passthrough. */
static const u16 volume_levels[] = {0U, 32U, 64U, 128U, 192U, 256U};
#define NUM_VOLUMES (sizeof(volume_levels) / sizeof(volume_levels[0]))
static unsigned int vol_idx = NUM_VOLUMES - 1U;
static u32 previous_buttons;
static u32 previous_switches;

static const char * const effect_names[] = {
    "Drive",
    "Tremolo",
    "Delay",
    "Chorus"
};

static const char * const volume_labels[] = {
    "0%",
    "12.5%",
    "25%",
    "50%",
    "75%",
    "100%"
};

static UINTPTR buffer_addr(unsigned int index)
{
    return (UINTPTR)&audio_buffers[index][0];
}

static int start_rx(unsigned int index)
{
    UINTPTR addr = buffer_addr(index);
    Xil_DCacheFlushRange((INTPTR)addr, BLOCK_BYTES);
    Xil_DCacheInvalidateRange((INTPTR)addr, BLOCK_BYTES);
    return XAxiDma_SimpleTransfer(&sAxiDma, addr, BLOCK_BYTES,
                                  XAXIDMA_DEVICE_TO_DMA);
}

static int start_tx(unsigned int index)
{
    UINTPTR addr = buffer_addr(index);
    Xil_DCacheFlushRange((INTPTR)addr, BLOCK_BYTES);
    return XAxiDma_SimpleTransfer(&sAxiDma, addr, BLOCK_BYTES,
                                  XAXIDMA_DMA_TO_DEVICE);
}

/* The original format is signed 24-bit PCM in the low bits of a u32. */
static void apply_volume_to_block(u32 *buf, unsigned int num_words,
                                  u16 gain_q8)
{
    unsigned int i;
    if (gain_q8 == 256U) {
        return; /* Bit-exact passthrough at unity gain. */
    }
    for (i = 0U; i < num_words; ++i) {
        int32_t sample = (int32_t)(buf[i] & 0x00FFFFFFU);
        if (sample & 0x00800000) {
            sample -= 0x01000000;
        }
        /* With gain in [0,256], the signed product fits in int32_t. */
        sample = (sample * (int32_t)gain_q8) >> 8;
        if (sample > SAMPLE24_MAX) {
            sample = SAMPLE24_MAX;
        } else if (sample < SAMPLE24_MIN) {
            sample = SAMPLE24_MIN;
        }
        buf[i] = (u32)sample & 0x00FFFFFFU;
    }
}

static u32 drive_mock(u32 sample)
{
    return sample;
}

static u32 tremolo_mock(u32 sample)
{
    return sample;
}

static u32 delay_mock(u32 sample)
{
    return sample;
}

static u32 chorus_mock(u32 sample)
{
    return sample;
}

static void process_effects(u32 *buffer, unsigned int size,
                            u32 switches)
{
    for (unsigned int i = 0U; i < size; i++) {

        u32 sample = buffer[i];

        if (switches & 0x01U)
            sample = drive_mock(sample);

        if (switches & 0x02U)
            sample = tremolo_mock(sample);

        if (switches & 0x04U)
            sample = delay_mock(sample);

        if (switches & 0x08U)
            sample = chorus_mock(sample);

        buffer[i] = sample;
    }
}

/* Poll once per received block. Log changes only; no blocking debounce.
 * BTN2/BTN3 and SW0-SW3 are observed, not assigned to effects yet.
 */
static void poll_controls(void)
{
    u32 buttons = fnReadButtons(&sUserIO);
    u32 switches = fnReadSwitches(&sUserIO);

    u32 pressed = buttons & ~previous_buttons;
    u32 changed = switches ^ previous_switches;

    unsigned int i;

    /* BTN0 - Volume Up */
    if (pressed & 0x01U) {

        if (vol_idx < NUM_VOLUMES - 1U) {
            ++vol_idx;

            xil_printf("[BTN0] Volume up: %s\r\n",
                       volume_labels[vol_idx]);
        }
        else {
            xil_printf("[BTN0] Maximum volume: 100%%\r\n");
        }
    }

    /* BTN1 - Volume Down */
    if (pressed & 0x02U) {

        if (vol_idx > 0U) {
            --vol_idx;

            xil_printf("[BTN1] Volume down: %s\r\n",
                       volume_labels[vol_idx]);
        }
        else {
            xil_printf("[BTN1] Minimum volume: 0%%\r\n");
        }
    }

    /* BTN2 - Parameter Selection */
    if (pressed & 0x04U) {
        xil_printf(
            "[BTN2] Parameter selection: not implemented\r\n");
    }

    /* BTN3 - Boost */
    if (pressed & 0x08U) {
        xil_printf("[BTN3] Boost: not implemented\r\n");
    }

    /* SW0-SW3 - Effect activation */
    for (i = 0U; i < 4U; ++i) {

        u32 mask = 1U << i;

        if (changed & mask) {

            xil_printf("[SW%d] %s: %s\r\n",
                       i,
                       effect_names[i],
                       (switches & mask) ? "ON" : "OFF");
        }
    }

    previous_buttons = buttons;
    previous_switches = switches;
}

static void process_received_block(unsigned int index)
{
    Xil_DCacheInvalidateRange(
        (INTPTR)buffer_addr(index), BLOCK_BYTES);

    poll_controls();

    apply_volume_to_block(
        audio_buffers[index],
        BLOCK_WORDS,
        volume_levels[vol_idx]);

    process_effects(
        audio_buffers[index],
        BLOCK_WORDS,
        previous_switches);
}

static void print_system_status(void)
{
    unsigned int i;

    xil_printf("       PSN50 - GUITAR PEDAL\r\n\n");

    xil_printf("\r\nSystem initialized successfully.\r\n");


    xil_printf("\r\nVolume: %s\r\n\r\n",
               volume_labels[vol_idx]);

    for (i = 0U; i < 4U; ++i) {

        xil_printf("%s (SW%d): %s\r\n\n",
                   effect_names[i],
                   i,
                   (previous_switches & (1U << i))
                   ? "ON" : "OFF");
    }

}

int main(void)
{
    int status;
    const char *stage = "INTC";
    u32 stream_mask = 0U;
    unsigned int rx_index = 0U;
    unsigned int tx_index = 0U;
    unsigned int rx_done = 0U;
    unsigned int tx_done = 0U;
    unsigned int first_block = 1U;
    unsigned int streaming_configured = 0U;

    xil_printf("\r\n audio passthrough\r\n");
    status = fnInitInterruptController(&sIntc);
    if (status != XST_SUCCESS) goto fail;

    stage = "IIC";
    status = fnInitIic(&sIic);
    if (status != XST_SUCCESS) goto fail;

    stage = "USERIO (dual channel)";
    status = fnInitUserIO(&sUserIO);
    if (status != XST_SUCCESS) goto fail;

    stage = "DMA";
    status = fnConfigDma(&sAxiDma);
    if (status != XST_SUCCESS) goto fail;

    /* Preserve the original startup sequence until tested on the board. */
    stage = "Audio initialization";
    status = fnInitAudio();
    if (status != XST_SUCCESS) goto fail;
    sleep(2);
    status = fnInitAudio();
    if (status != XST_SUCCESS) goto fail;

    stage = "LINE IN";
    status = fnSetLineInput();
    if (status != XST_SUCCESS) goto fail;

    previous_buttons = fnReadButtons(&sUserIO);
    previous_switches = fnReadSwitches(&sUserIO);


    fnEnableInterrupts(&sIntc, ivt, sizeof(ivt) / sizeof(ivt[0]));

    Xil_Out32(I2S_STREAM_CONTROL_REG, 0U);
    Xil_Out32(I2S_TRANSFER_CONTROL_REG, 0U);
    Xil_Out32(I2S_PERIOD_COUNT_REG, BLOCK_WORDS);
    Xil_Out32(I2S_TRANSFER_CONTROL_REG, 3U);
    streaming_configured = 1U;

    /* Receive A before starting playback. */
    stage = "Initial RX";
    status = start_rx(0U);
    if (status != XST_SUCCESS) goto fail;
    stream_mask = I2S_S2MM_EN;
    Xil_Out32(I2S_STREAM_CONTROL_REG, stream_mask);

    print_system_status();


    while (1) {
        if (Demo.fDmaError) {
            stage = "DMA interrupt";
            status = XST_FAILURE;
            goto fail;
        }

        /* First received block: play A and receive B. */
        if (first_block) {
            if (!Demo.fDmaS2MMEvent) continue;
            Demo.fDmaS2MMEvent = 0U;
            stream_mask &= ~I2S_S2MM_EN;
            Xil_Out32(I2S_STREAM_CONTROL_REG, stream_mask);
            process_received_block(0U);

            stage = "First TX";
            status = start_tx(0U);
            if (status != XST_SUCCESS) goto fail;
            stage = "Second RX";
            status = start_rx(1U);
            if (status != XST_SUCCESS) goto fail;

            tx_index = 0U;
            rx_index = 1U;
            first_block = 0U;
            stream_mask = I2S_S2MM_EN | I2S_MM2S_EN;
            Xil_Out32(I2S_STREAM_CONTROL_REG, stream_mask);
            continue;
        }

        if (Demo.fDmaS2MMEvent && !rx_done) {
            Demo.fDmaS2MMEvent = 0U;
            stream_mask &= ~I2S_S2MM_EN;
            Xil_Out32(I2S_STREAM_CONTROL_REG, stream_mask);
            process_received_block(rx_index);
            rx_done = 1U;
        }

        if (Demo.fDmaMM2SEvent && !tx_done) {
            Demo.fDmaMM2SEvent = 0U;
            stream_mask &= ~I2S_MM2S_EN;
            Xil_Out32(I2S_STREAM_CONTROL_REG, stream_mask);
            tx_done = 1U;
        }

        /* Swap only when both DMA channels have completed. */
        if (rx_done && tx_done) {
            unsigned int old_rx = rx_index;
            rx_index = tx_index;
            tx_index = old_rx;

            stage = "RX transfer";
            status = start_rx(rx_index);
            if (status != XST_SUCCESS) goto fail;
            stage = "TX transfer";
            status = start_tx(tx_index);
            if (status != XST_SUCCESS) goto fail;

            rx_done = 0U;
            tx_done = 0U;
            stream_mask = I2S_S2MM_EN | I2S_MM2S_EN;
            Xil_Out32(I2S_STREAM_CONTROL_REG, stream_mask);
        }
    }

fail:
    if (streaming_configured) {
        Xil_Out32(I2S_STREAM_CONTROL_REG, 0U);
        Xil_Out32(I2S_TRANSFER_CONTROL_REG, 0U);
    }
    xil_printf("\r\n error: %s (status=%d)\r\n", stage, status);
    return XST_FAILURE;
}
