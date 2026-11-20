// app1.c - Raspberry Pi 5 and Lattice ECP FPGA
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

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys/mman.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h> // Required for signal handling
#include <time.h>
                    
#include "globals.h"
#include "gpiodefs.h"
#include "riodefs.h"  // RP1 registers to memory map the RIO registers/functions
#include "rio.h"        // RP1 RIO functions
#include "printfunctions.h"
#include "verifypacket.h"
#include "crc.h"

//---------------------------------------------------------------------------------------
// Global extern variables
//---------------------------------------------------------------------------------------
extern uint8_t *gpioBase;                  // The base of the GPIO control registers
extern uint8_t *padBase;                   // The base of the PAD control registers
extern volatile uint32_t *rioOeAtomicClr;  // The RIO register to atomic clear bits in the OE register
extern volatile uint32_t *rioOeAtomicSet;  // The RIO register to atomic set bits in the OE register
extern volatile uint32_t *rioInSync;       // The RIO pins after the 2-stage synchronization FFs
extern volatile uint32_t *rioOutAtomicClr; // The RIO register to atomic clear output GPIO bits 
extern volatile uint32_t *rioOutAtomicSet; // The RIO register to atomic set output GPIO bits
                                           
//---------------------------------------------------------------------------------------
// Global variables
//---------------------------------------------------------------------------------------
typedef struct
{
    char ch;
    int sm;
    int blockOffset;
} threadArgs_t;

struct timespec totalStart, totalEnd;
double elapsed_seconds;

unsigned char buf[PACKET_SIZE];
volatile int blockDone;         // Signals between threads to say a block is filled or empty
void *map_base;

//---------------------------------------------------------------------------------------
// Global defines
//---------------------------------------------------------------------------------------
// FRAME really means the FIFO in the FPGA is NOT empty, there is data to be read
// It is an input to this software
#define FRAME    16
#define FRAME_BIT  ((int)0x01 << FRAME)

// R_EN is toggled after each byte the software reads, it is an output from this software
#define R_EN        19 
#define R_EN_BIT  ((int)0x01 << R_EN)

// EXT_RESET_N is an output from this software that can be pulsed low to reset all the 
// FPGA state machines, FIFO etc. 
#define EXT_RESET_N 20 
#define EXT_RESET_N_BIT  ((int)0x01 << EXT_RESET_N)

// The number of counts to hold the R_EN signal high/low
#define READ_HOLD 1 

//--------------------------------------------------------------------------------
// Get the current elapsed tims in hours, minutes, and seconds
//--------------------------------------------------------------------------------
void GetEndTime(int *hours, int *minutes, float *f) 
{
    clock_gettime(CLOCK_MONOTONIC, &totalEnd);
    elapsed_seconds = (totalEnd.tv_sec - totalStart.tv_sec) + ((totalEnd.tv_nsec - totalStart.tv_nsec) / 1000000000.0);
    int total_seconds = (int)elapsed_seconds; 
    *hours = total_seconds / 3600;
    *minutes = (total_seconds % 3600) / 60;
    int seconds = total_seconds % 60;
    elapsed_seconds -= total_seconds;
    *f = seconds + elapsed_seconds;
}

//--------------------------------------------------------------------------------
// Dispay a line of statistics
//--------------------------------------------------------------------------------
void DisplayEndStats(void) 
{
    int hours;
    int minutes;
    float f;
    GetEndTime(&hours, &minutes, &f); 

    int goodPackets = VerifyGetGoodPackets();
    int totalPackets = VerifyGetTotalPackets();

    printf("Good packets=%d total packets sent=%d Loss=%8.6f %% in time %02d:%02d:%4.2f\n", goodPackets, totalPackets, (1.0f-((float)goodPackets/(float)totalPackets)) * 100, hours, minutes, f);
}

//--------------------------------------------------------------------------------
// Because the threads run forever, we must press CTRL-C to stop.
//--------------------------------------------------------------------------------
void CtrlCHandler(int sig) 
{
    if (sig) {}

    printf("\nCtrl+C detected! Shutting down PIO hardware cleanly...\n");
    DisplayEndStats(); 
    
    int hours;
    int minutes;
    float f;
    GetEndTime(&hours, &minutes, &f); 
    VerifyCleanup(hours, minutes, f);

    printf("Exiting.\n");
    exit(0);
}

//--------------------------------------------------------------------------------
// THREAD A - continually read a buffer and signal the main thread 
//--------------------------------------------------------------------------------
void* ThreadAB(void* arg) 
{
    if (arg) {}

    long totalCount = 0;    // Counts each loop (the total number of buffers requested)

    while (1)
    {
        // If FRAME is high - there is data to read, if not, return
        //
        // *rioInSync contains the inputs on the data pins that have been stabilized through
        // 2 clock cycles to eliminate metastability problems (an improvement over the Pi 4
        // architecture).
        if (!(*rioInSync & FRAME_BIT))
            continue;

        for (int i=0; i<PACKET_SIZE; i++)
        {
            // Read in a byte
            buf[i] = *rioInSync & 0xFF;

            // Send a R_EN clock cycle
            for (int i=0; i<READ_HOLD; i++)
                *rioOutAtomicSet = R_EN_BIT;

            for (int i=0; i<READ_HOLD; i++)
                *rioOutAtomicClr = R_EN_BIT;
        }

        totalCount++;
        blockDone = 0; // Signal main thread that there is something to process
    }

    return NULL;
}

//---------------------------------------------------------------------------------------
// If successful, this will run forever - exit with Ctrl-C
//---------------------------------------------------------------------------------------
int main(int argc, const char **argv) 
{
    int gInfinite = 0;      // Run forever (or not)

    if (argc > 1)
    {
        if (strcmp(argv[1], "INF") == 0)
        {
            gInfinite = 1;
        }
    }

    // Set up CTRL-C to be handled
    signal(SIGINT, CtrlCHandler);

    map_base = GetPointerToMemoryMap();
    if (map_base == NULL) 
    {
        perror("Failed to open /dev/mem (Must run as root/sudo)");
        return 1;
    }

    SetupRIOPointers((unsigned char *)map_base);

    InitializePADs(padBase);      // Set all PAD registers to inputs
    *rioOeAtomicClr = 0x0FFFFFFF; // Set all gpio as inputs by clearing their output enable
    ConfigurePinsToRIO(gpioBase); // Set all GPIO to be RIO function
                     
    // Setup 2 outputs for ext_reset and read enable    
    // Set pads 19,20 to be output pads
    SetPADAsOutput(19);
    SetPADAsOutput(20);

    *rioOeAtomicSet = R_EN_BIT | EXT_RESET_N_BIT;   // Enable the outputs on gpio 19,20
    *rioOutAtomicSet = EXT_RESET_N_BIT;             // Set Resetn high
    *rioOutAtomicClr = R_EN_BIT;                    // Set R_EN low

    // Pulse the reset signal low to reset all FIFOs/state machines in FPGA
    *rioOutAtomicClr = EXT_RESET_N_BIT; 
    usleep(1000);
    *rioOutAtomicSet = EXT_RESET_N_BIT; 
    usleep(1000);

    pthread_t threadA;//, threadB;//, threadC;
    threadArgs_t argsA = {'A', 0, 0};
    if (gInfinite)
    {
        pthread_create(&threadA, NULL, ThreadAB, &argsA);
    }

    if (gInfinite)
    {
        VerifyInit();
        int totalCount = 0;

        clock_gettime(CLOCK_MONOTONIC, &totalStart);

        while (1)
        {
            // Wait for the thread to say a block of memory has been read
            while (blockDone == -1);

            totalCount += 1;
            if ((totalCount == 1000) ||
                ((totalCount >= 10000) && ((totalCount % 10000) == 0)))
            {
                printf("Block: %d   ", totalCount);
                DisplayEndStats(); 
            }

            if (totalCount > 3)
            {
                // Go through that block of memory
                VerifyPacket((unsigned char *)buf, totalCount, PACKET_SIZE);
            }
            blockDone = -1; // Signal the thread we have processed the block (it really does not care)
        }
    }

    return 0;
}
