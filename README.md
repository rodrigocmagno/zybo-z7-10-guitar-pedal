# Zybo Z7-10 Guitar Pedal

Real-time bare-metal digital guitar multi-effects processor implemented on the **Digilent Zybo Z7-10** (Zynq-7000 SoC) using **Vivado / Vitis 2019.2**. Audio is streamed at **48 kHz / 24-bit PCM** over I2S using AXI DMA double buffering, with **ARM NEON SIMD** vectorization for sample-parallel DSP stages.

---

## Hardware Architecture

The Zynq-7000 Processing System (`processing_system7_0`) connects to the PL peripherals via AXI-Lite (`M_AXI_GP0`) for configuration and via High-Performance AXI (`S_AXI_HP0`) for DMA audio transfers between DDR memory and the Digilent I2S core (`d_axi_i2s_audio_0`):

![Vivado Block Design](docs/vivado_block_design.png)

* **Audio I/O (`d_axi_i2s_audio_0` + `axi_iic_0`):** Streams 24-bit I2S audio to/from the onboard SSM2603 codec, configured over I2C.
* **DMA (`axi_dma_0`):** Handles S2MM (RX) and MM2S (TX) transfers with interrupts routed to the PS via `xlconcat_0` (`IRQ_F2P`).
* **User I/O (`axi_gpio_0`):** Dual-channel AXI GPIO connected to the 4 pushbuttons (`btns_4bits`) and 4 slide switches (`sws_4bits`).

---

## Audio Signal Chain

Audio enters through the board's **LINE IN** jack, is captured in ping-pong DDR buffers (`1024` 32-bit words / `512` stereo frames per block, \~10.67 ms at 48 kHz), processed on the Cortex-A9 PS, and sent back via I2S TX:

```mermaid
flowchart LR
    subgraph Input
        IN["LINE IN"] --> I2SRX["I2S RX"] --> S2MM["AXI DMA (S2MM)"]
    end

    subgraph DSP["DSP Chain (Cortex-A9)"]
        S2MM --> DRV["[SW0] Drive (NEON)"]
        DRV --> TRM["[SW1] Tremolo (NEON)"]
        TRM --> DLY["[SW2] Delay"]
        DLY --> CHR["[SW3] Chorus"]
        CHR --> BST["[BTN3] Boost (NEON)"]
        BST --> VOL["Master Volume (Q8)"]
        VOL --> MONO["Stereo to Dual-Mono"]
    end

    subgraph Output
        MONO --> MM2S["AXI DMA (MM2S)"] --> I2STX["I2S TX"] --> OUT["HPH OUT"]
    end
```

* **Audio format:** Signed 24-bit PCM packed in the lower 24 bits of each `uint32_t` word (`[-8388608, 8388607]`).
* **Buffering & interrupts:** Two 64-byte-aligned DDR buffers swapped only after both S2MM (RX) and MM2S (TX) DMA interrupts complete. Cache coherency is handled explicitly (`Xil_DCacheFlushRange` / `Xil_DCacheInvalidateRange`).
* **Output stage:** Master volume in Q8 fixed-point (bit-exact passthrough at 100%) followed by stereo-to-dual-mono summing (`(L + R) / 2`) so both output channels carry the same signal.

---

## Effects & Parameters

All effects can be stacked simultaneously in the order shown above. Disabling **Delay** or **Chorus** automatically resets its internal circular buffer and oscillator state.

| Effect | Control | Parameter Changed | Range (Default) | DSP Details |
| :--- | :--- | :--- | :--- | :--- |
| **Drive** | `SW0` | Gain | `6x` – `8x` (`6x`, step `1x`) | Gain + hard clipping at `±786,432`; **ARM NEON** vectorized |
| **Tremolo** | `SW1` | LFO Rate | `1` – `10 Hz` (`5 Hz`, step `1 Hz`) | Triangular LFO, fixed 75% depth (`192/256` Q8); **ARM NEON** vectorized |
| **Delay** | `SW2` | Delay Time | `100` – `600 ms` (`300 ms`, step `50 ms`) | Stereo circular buffer, 37.5% feedback (`96/256`), 50% wet mix (`128/256`) |
| **Chorus** | `SW3` | Mod. Depth | `1` – `5 ms` (`3 ms`, step `1 ms`) | `15 ms` base delay, `1 Hz` triangular LFO, Q8 linear interpolation, 50/50 dry/wet, no feedback |
| **Boost** | `BTN3` | Toggle | `OFF` / `ON` (`OFF`) | Fixed `2x` gain with 24-bit saturation; **ARM NEON** vectorized |
| **Master Volume** | `BTN0`/`BTN1` | Output Level | `0%`, `12.5%`, `25%`, `50%`, `75%`, `100%` (`100%`) | Q8 fixed-point scaling (`0` – `256`) |

---

## Board Controls & UART Feedback

User I/O is mapped through a dual-channel **AXI GPIO** controller (Channel 1: buttons, Channel 2: switches) polled once per received audio block without blocking debounce.

* **Switches (`SW0`–`SW3`):** Toggle **Drive**, **Tremolo**, **Delay**, and **Chorus** independently.
* **`BTN2`:** Cycle the active parameter mode (`Master Volume` → `Drive` → `Tremolo` → `Delay` → `Chorus`).
* **`BTN0` / `BTN1`:** Increase / decrease the currently selected parameter.
* **`BTN3`:** Toggle **Boost** (`ON` / `OFF`).
* **Serial console (USB-UART):** Prints the initial status banner, active effects, mode selection, and real-time parameter updates.

---

## ARM NEON Optimizations

Block-level effects without cross-sample feedback dependencies are implemented using `<arm_neon.h>` intrinsics on the Zynq-7000 Cortex-A9 NEON engine:

* **Drive & Boost (`apply_gain_clip` / `gain_clip_neon`):** Sign-extends 4 packed 24-bit PCM samples at once via vector shifts, applies 32-bit lane multiplication, saturates with `vmaxq_s32`/`vminq_s32`, and repacks to 24-bit PCM.
* **Tremolo (`effect_tremolo` / `tremolo_neon`):** Processes 2 stereo frames (4 samples) per iteration with paired Q8 LFO gains, signed rounding bias, and branchless unity-gain passthrough via `vbslq_u32`.
* **Delay & Chorus:** Kept scalar per stereo frame due to circular-buffer indexing and feedback/interpolation dependencies.

---

## Repository Structure

```text
.
├── board_files/                    # Zybo Z7-10 (Rev A.0) Vivado board definition files
├── ip_repo/
│   └── d_axi_i2s_audio_v2_0/       # Digilent AXI-to-I2S custom IP core (VHDL)
├── zybo-z7-10-guitar-pedal-hw/     # Vivado 2019.2 hardware project (.xpr, block design, XDC, .xsa/.bit)
└── vitis_workspace/
    ├── guitar_pedal_platform/      # Vitis hardware platform definition
    ├── guitar_pedal_app_system/    # Vitis system project
    └── guitar_pedal_app/
        └── src/
            ├── main.c / main.h     # DMA ping-pong loop, control polling, signal chain
            ├── effects/            # DSP effects (Drive, Tremolo, Delay, Chorus, Boost)
            ├── audio/              # SSM2603 audio codec configuration
            ├── dma/                # AXI DMA initialization and ISRs
            ├── iic/                # AXI IIC driver wrapper
            ├── intc/               # SCU GIC interrupt setup
            └── userio/             # Dual-channel AXI GPIO polling driver
```

---

## Getting Started

### Prerequisites

* **Hardware:** Digilent Zybo Z7-10, USB cable (JTAG/UART), 3.5 mm audio source on **LINE IN** (blue), headphones or speakers on **HPH OUT** (black).
* **Software:** Xilinx **Vivado 2019.2** and **Vitis 2019.2**.

### Building & Running

1. **Hardware (optional — `.xsa` is included):**
   * Open `zybo-z7-10-guitar-pedal-hw/zybo-z7-10-guitar-pedal-hw.xpr` in Vivado 2019.2.
   * Ensure `board_files/` and `ip_repo/` are configured in the project settings if moving directories.
   * Run Synthesis, Implementation, Generate Bitstream, and **File → Export → Export Hardware** (include bitstream).
2. **Firmware (Vitis 2019.2):**
   * Open Vitis 2019.2 pointing to `vitis_workspace/` (or create a new Standalone platform from `zybo-z7-10-guitar-pedal-hw/guitar_pedal_hw.xsa` and import `vitis_workspace/guitar_pedal_app/src/`).
   * Ensure ARM NEON is enabled in the compiler flags (`-mfpu=neon`) for `guitar_pedal_app`.
   * Build the platform and `guitar_pedal_app`.
3. **Run on Board:**
   * Connect the Zybo Z7-10 and open a serial terminal on its USB-UART port.
   * Launch `guitar_pedal_app` via JTAG (**Run → Launch on Hardware**).
   * Confirm the `PSN50 - GUITAR PEDAL` banner appears on UART and test the effects with `SW0`–`SW3` and `BTN0`–`BTN3`.

---

## Acknowledgments

Hardware I2S IP (`d_axi_i2s_audio_v2_0`) and base peripheral drivers (`audio`, `dma`, `iic`, `intc`, `userio`) are adapted from the [**Digilent Zybo Z7-10 DMA Audio Demo**](https://github.com/Digilent/Zybo-Z7-10-DMA/tree/v2018.2-1). 
