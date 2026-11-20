// rio.c - Raspberry Pi 5 and Lattice ECP FPGA
// Copyright (C) 2026  David Dommett, email: david.dommett@gmail.com 

// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.

// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.

// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.

#include "riodefs.h"
#include "rio.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys/mman.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>

#include "gpiodefs.h"
#include "printfunctions.h"

uint8_t *rp1Base;                   // The base of all RP1 registers

uint8_t *rioBase;                   // The base of the RIO control registers 
uint8_t *gpioBase;                  // The base of the GPIO control registers
uint8_t *padBase;                   // The base of the PAD control registers

volatile uint32_t *rioOe;           // The RIO output enable register
volatile uint32_t *rioOeAtomicClr;  // The RIO register to atomic clear bits in the OE register
volatile uint32_t *rioOeAtomicSet;  // The RIO register to atomic set bits in the OE register
volatile uint32_t *rioInLive;       // The 'live' RIO pins
volatile uint32_t *rioInSync;       // The RIO pins after the 2-stage synchronization FFs
volatile uint32_t *rioOutAtomicClr; // The RIO register to atomic clear output GPIO bits 
volatile uint32_t *rioOutAtomicSet; // The RIO register to atomic set output GPIO bits
volatile uint32_t *rioOutAtomicXor; // The RIO register to atomic xor output GPIO bits

//---------------------------------------------------------------------------------------
// Setup all RIO pointers
//---------------------------------------------------------------------------------------
void SetupRIOPointers(uint8_t *map_base)
{
    // Setup Pointers
    rp1Base = (uint8_t *)map_base;

    rioBase = rp1Base + RP1_RIO_OFFSET;
    gpioBase = rp1Base + RP1_GPIO_OFFSET;
    padBase = rp1Base + RP1_PAD_OFFSET;

    rioOe           = (volatile uint32_t *)(rioBase + OE_OFFSET);
    rioOeAtomicClr  = (volatile uint32_t *)(rioBase + OE_ATOMIC_CLR); 
    rioOeAtomicSet  = (volatile uint32_t *)(rioBase + OE_ATOMIC_SET); 
    rioInLive       = (volatile uint32_t *)(rioBase + IN_OFFSET);
    rioInSync       = (volatile uint32_t *)(rioBase + INSYNC_OFFSET);
    rioOutAtomicClr = (volatile uint32_t *)(rioBase + OUT_ATOMIC_CLR); 
    rioOutAtomicSet = (volatile uint32_t *)(rioBase + OUT_ATOMIC_SET); 
    rioOutAtomicXor = (volatile uint32_t *)(rioBase + OUT_ATOMIC_XOR); 
}

//---------------------------------------------------------------------------------------
// Initialize the PAD (Pin Attenuation/Drive) registers to all inputs
//---------------------------------------------------------------------------------------
void InitializePADs(uint8_t *padBase)
{
    unsigned char padConfig = OUTPUT_DISABLE + INPUT_ENABLE + DRIVE_STR_0 + PULLDOWN_ENABLE + SCHMITT;
    volatile uint32_t *pad = (uint32_t *)padBase;

    for (int i=0; i < 28; i++)
    {
        pad[i] = padConfig;
    }
}

//---------------------------------------------------------------------------------------
// Set all gpio to function 5 (RIO)
//---------------------------------------------------------------------------------------
void ConfigurePinsToRIO(uint8_t *gpioBase)
{
    GPIOregs *gpio = (GPIOregs *)gpioBase;

    for (int pin = 0; pin <= 28; pin++) 
    {
        gpio[pin].ctrl = 5;
    }
}

//---------------------------------------------------------------------------------------
// Set one pin to function 5 (RIO)
//---------------------------------------------------------------------------------------
void ConfigureOnePinToRIO(uint8_t *gpioBase, int pin)
{
    GPIOregs *gpio = (GPIOregs *)gpioBase;
    gpio[pin].ctrl = 5;
}

//---------------------------------------------------------------------------------------
// Get pointer to memory mapped registers
//---------------------------------------------------------------------------------------
void *GetPointerToMemoryMap(void)
{
    // Map the registers into memory so this can access them directly
    int mem_fd = open("/dev/mem", O_RDWR | O_SYNC);
    
    if (mem_fd < 0) 
    {
        perror("Failed to open /dev/mem (Must run as root/sudo)");
        return NULL;
    }

    // Map the RP1 memory block as a raw byte pool
    void *map_base = mmap(NULL, BLOCK_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, mem_fd, RP1_PERI_BASE);

    close(mem_fd); // Close descriptor; the mapping remains persistent

    if (map_base == MAP_FAILED) 
    {
        printf("mmap failed: %s\n", strerror(errno));
        return NULL;
    }

    return map_base;
}

//---------------------------------------------------------------------------------------
// Set PADs to be outputs
//---------------------------------------------------------------------------------------
void SetPADAsOutput(int n)
{
    unsigned char padConfig = DRIVE_STR_0 + PULLDOWN_ENABLE + SCHMITT;
    volatile uint32_t *pad = (uint32_t *)padBase;
    pad[n] = padConfig;
}

//---------------------------------------------------------------------------------------
// Print all RIO info (debug)
//---------------------------------------------------------------------------------------
void PrintRIOInfo(void)
{
    //PrintBaseRegs(rp1Base, gpioBase, rioBase, padBase);
    //printf("rioOe           =0x%8p\n", (void *)rioOe);
    //printf("rioOeAtomicClr  =0x%8p\n", (void *)rioOeAtomicClr);
    //printf("rioOeAtomicSet  =0x%8p\n", (void *)rioOeAtomicSet);
    //printf("rioInLive       =0x%8p\n", (void *)rioInLive);
    //printf("rioInSync       =0x%8p\n", (void *)rioInSync);
    //printf("rioOutAtomicClr =0x%8p\n", (void *)rioOutAtomicClr);
    //printf("rioOutAtomicSet =0x%8p\n", (void *)rioOutAtomicSet);
    //printf("rioOutAtomicXor =0x%8p\n", (void *)rioOutAtomicXor);
    //printf("\n");
    //printf("*rioOe     =0x%08X\n", *rioOe);
    //printf("\n");
    //PrintPADTable(padBase);
    //PrintGpioControlRegs(gpioBase);
}


