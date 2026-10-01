// © Copyright 2025 Claude Schwarz
// SPDX-License-Identifier: MIT

// Modified September 2026 David Dommett
// - For testing with a RPi 5
// - Removed 'Amiga' specific code
// - English comment translations
// - send fixed PAL test pattern with changed data type

#pragma GCC optimize("O3")

// =============================================================================
// --- Includes ---
// =============================================================================
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/pll.h"
#include "hardware/structs/qmi.h"
#include "hardware/sync.h"
#include "hardware/vreg.h"
#include "hardware/structs/ioqspi.h"
#include "hardware/structs/sio.h"
#include "hardware/structs/bus_ctrl.h"
#include "hardware/adc.h"
#include "pico/multicore.h"
#include "pico/time.h"
#include <stdlib.h>
#include <string.h>

#include "mipi.h"

// =============================================================================
// --- Definitionen & Globale Variablen ---
// =============================================================================
#define LINES_PER_FRAME 288
#define LINES_PER_FRAME_NTSC 240
#define ACTIVE_VIDEO 720
#define HBLANK 84
#define SAMPLES_PER_LINE 720
#define VBLANK_LINES 19

// Global Buffer and FIFO
__attribute__((aligned(4))) uint16_t blackline [ACTIVE_VIDEO];

extern volatile bool mipi_busy;

// =============================================================================
// --- Main Function (Core 0) ---
// =============================================================================
int __not_in_flash_func(main)(void) 
{
    // This unlocks the control of the voltage regulator
    hw_set_bits(&powman_hw->vreg_ctrl, POWMAN_PASSWORD_BITS | POWMAN_VREG_CTRL_UNLOCK_BITS);

    // Vcore switcher to High-Z
    // This completely shuts down the internal switcher/LDO, forcing the chip's 
    // internal core supply (DVDD) to rely entirely on an external power source.
    while (powman_hw->vreg & POWMAN_VREG_UPDATE_IN_PROGRESS_BITS)
        tight_loop_contents();
    hw_set_bits(&powman_hw->vreg, POWMAN_PASSWORD_BITS | POWMAN_VREG_HIZ_BITS);
    while (powman_hw->vreg & POWMAN_VREG_UPDATE_IN_PROGRESS_BITS)
        tight_loop_contents();

    // At 348MHz core clock, the HSTX will run at 696MHz (DDR) effectively.
    // Divide down the clock to the QMI flash so it still functions.
    uint clkdiv = 3;
    uint rxdelay = 3;
    hw_write_masked(
        &qmi_hw->m[0].timing,
        ((clkdiv << QMI_M0_TIMING_CLKDIV_LSB) & QMI_M0_TIMING_CLKDIV_BITS) |
        ((rxdelay << QMI_M0_TIMING_RXDELAY_LSB) & QMI_M0_TIMING_RXDELAY_BITS),
        QMI_M0_TIMING_CLKDIV_BITS | QMI_M0_TIMING_RXDELAY_BITS
    );
    // Full system data memory barrier - make sure all previous is complete
    // before we do the following
    __asm__ __volatile__("dmb sy");
    // Overclock the RP2350 to 348MHz
    set_sys_clock_khz(348000, true);

    // Initialize all GPIOs
    for (uint i = 0; i <= 47; i++) {
        gpio_init(i); // Standard digital IO
        gpio_set_dir(i, GPIO_IN);
        gpio_set_input_hysteresis_enabled(i, true);
        gpio_pull_up(i);
    }

    // Prioritize DMA read/writes on the bus
    bus_ctrl_hw->priority = BUSCTRL_BUS_PRIORITY_DMA_W_BITS | BUSCTRL_BUS_PRIORITY_DMA_R_BITS;

    mipi_init(); // Initialize the mipi module
    DMASetup(0); // and setup the mipi DMA

    uint16_t pixel = 0;
    uint16_t frame = 1;

    while (1) 
    {
        while(mipi_busy){}
        mipiCsiFrameStart();
        frame++;
        for (uint i = 0; i <= 575; i++) 
        {
/*            for (int u = 0; u < 50; u++) 
            {
                blackline[u] = pixel;
            }
            blackline[50] = frame;
            for (int u = 51; u < ACTIVE_VIDEO; u++) 
            {
                blackline[u] = pixel;
            }
*/
            for (int u = 0; u < ACTIVE_VIDEO; u++) 
            {
                blackline[u] = 0x00;
            }
            while(mipi_busy){} 
            mipiCsiSendLong(0x2A, (uint8_t*)blackline, ACTIVE_VIDEO*2);
            pixel = pixel + 1;
        }
        while(mipi_busy){} 
        mipiCsiFrameEnd();
        sleep_ms(20);     
    }

}
