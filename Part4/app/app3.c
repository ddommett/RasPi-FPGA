// app3.c - Raspberry Pi 5 and Lattice ECP FPGA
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
                                           
#include "piolib.h"
#include "pio/A3.pio.h"
#include "pio/B3.pio.h"
#include "pio/C2.pio.h"

#define BUFFER_SIZE 16384
#define BUFFER_SIZE_UINT32  (BUFFER_SIZE / 4) 
#define NUM_BLOCKS 20
#define TOTAL_BLOCKS (NUM_BLOCKS * 2) 

// Define this to enable the RIO register control directly - requires sudo
//#define SCOPE_DEBUG
#define SCOPE_TRIGGER 24 
#define SCOPE_TRIGGER_BIT  ((int)0x01 << SCOPE_TRIGGER)

//---------------------------------------------------------------------------------------
// Global variables
//---------------------------------------------------------------------------------------
PIO pio;                    // The PIO to use (RP1 only has PIO0)
int sm_A = -1;              // The SSM for 'A'
int sm_B = -1;              // The SSM for 'B'
int sm_C = -1;              // The SSM for 'C'
uint32_t *bufferPool = 0;   // Pointer to large buffer memory
int gInfinite = 0;          // Run forever (or not)

typedef struct
{
    char ch;
    int sm;
    int blockOffset;
} threadArgs_t;

struct timespec totalStart, totalEnd;
double elapsed_seconds;
void *map_base;

#define USING_B 1

#define A_SIDESET_PIN   25
#define A_JUMP_PIN      16
#define B_SIDESET_PIN   23

#define RESET_HI 0x04
#define RESET_HI16 0x01
#define FRAME_HI 0x02
#define STROBE_HI 0x01
#define RESET_LO 0x00
#define FRAME_LO 0x00
#define STROBE_LO 0x00
int txCount = 0;
unsigned char txBuffer[500]; // A global buffer used to send data to the FPGA

int lastBufferNumA = -1;    // The last buffer number read by thread A
int lastBufferNumB = -1;    // The last buffer number read by thread B
volatile int blockDoneA;         // Signals between threads to say a block is filled or empty
volatile int blockDoneB;         // Signals between threads to say a block is filled or empty
void *map_base;

//--------------------------------------------------------------------------------
// Actually DMA the buffer to the PIO
//--------------------------------------------------------------------------------
void SendDataOut(int count, unsigned char *p)
{
    pio_sm_config_xfer(pio, sm_C, PIO_DIR_TO_SM, count, 1);
    pio_sm_xfer_data(pio, sm_C, PIO_DIR_TO_SM, count, p);
}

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

    long goodPackets = VerifyGetGoodPackets();
    long totalPackets = VerifyGetTotalPackets();

    printf("Good packets=%ld total packets sent=%ld Loss=%8.6f %% in time %02d:%02d:%4.2f\n", goodPackets, totalPackets, (1.0f-((float)goodPackets/(float)totalPackets)) * 100, hours, minutes, f);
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

    if (sm_A != -1) pio_sm_set_enabled(pio, sm_A, false);
    if (sm_B != -1) pio_sm_set_enabled(pio, sm_B, false);
    if (sm_C != -1) pio_sm_set_enabled(pio, sm_C, false);
    if (sm_A != -1) pio_sm_unclaim(pio, sm_A);
    if (sm_B != -1) pio_sm_unclaim(pio, sm_B);
    if (sm_C != -1) pio_sm_unclaim(pio, sm_C);
    
    if (bufferPool != 0) free(bufferPool);

    printf("Exiting.\n");
    exit(0);
}

//--------------------------------------------------------------------------------
// THREAD 
//--------------------------------------------------------------------------------
void* ThreadAB(void* arg) 
{
    threadArgs_t *args = (threadArgs_t *)arg;

    long totalCount = 0;    // Counts each loop (the total number of buffers requested)
    int blockCount = 0;     // Which block we are using in the memory pool

    pio_sm_config_xfer(pio, args->sm, PIO_DIR_FROM_SM, BUFFER_SIZE, 1);
    while (1)
    {
        uint32_t *ptr = bufferPool;
        ptr += ((blockCount * 2 + args->blockOffset) * BUFFER_SIZE_UINT32);

#ifdef SCOPE_DEBUG
        *rioOutAtomicSet = SCOPE_TRIGGER_BIT;
#endif

        pio_sm_xfer_data(pio, args->sm, PIO_DIR_FROM_SM, BUFFER_SIZE, ptr);

#ifdef SCOPE_DEBUG
        *rioOutAtomicClr = SCOPE_TRIGGER_BIT;
        *rioOutAtomicSet = SCOPE_TRIGGER_BIT;
        *rioOutAtomicClr = SCOPE_TRIGGER_BIT;
#endif
        totalCount++;

        if (args->ch == 'A')
            blockDoneA = blockCount; // Signal main thread to process the block
        else
            blockDoneB = blockCount; // Signal main thread to process the block

        blockCount = (blockCount + 1) % NUM_BLOCKS;
    }
    return NULL;
}

//--------------------------------------------------------------------------------
// Set up GPIO Pins as PIO
//
// 0..15 Input - Data 0..15             Used by A,B
// 16    Input - Not Empty or DataClock Used by A,B
// 17    Input - go                     (debug)
// 18    Input - almost full            (debug)
// 19    Output- Read Enable            Used by A (FIFO)
// 20    Output- Reset FPGA             Used by C
// 21    Output- PIO A sideset          (debug)
// 22    Output- PIO B sideset          (debug)
//--------------------------------------------------------------------------------
void SetupPIOPins(void)
{
    // Set the following pins to be function PIO 
    for (int i = 0; i <= 25; i++) 
    {
        pio_gpio_init(pio, i);
    }
}

//--------------------------------------------------------------------------------
// Configure PIO A State Machine
//--------------------------------------------------------------------------------
void SetupA(void)
{
    sm_A = pio_claim_unused_sm(pio, true);
    
    uint32_t offset = pio_add_program(pio, &A_program);
    pio_sm_config c = A_program_get_default_config(offset);

    // Set sideset pins as outputs
    pio_sm_set_consecutive_pindirs(pio, sm_A, A_SIDESET_PIN, 1, true);
    sm_config_set_sideset_pins(&c, A_SIDESET_PIN);

    sm_config_set_in_pins(&c, 0);                // 'in' instructions are relative to 0
    sm_config_set_jmp_pin(&c, A_JUMP_PIN);       // Set JMP pin (unique to A)
    sm_config_set_in_shift(&c, true, true, 32);  // Auto-push 32-bit words
                                                 
    // Configure status to return all 1s if RX FIFO depth < 8 slots full
    sm_config_set_mov_status(&c, STATUS_RX_LESSTHAN, 8); 

    //sm_config_set_out_pins(&c, 9, 1);         // 'out' instructions are relative to 9
    sm_config_set_set_pins(&c, 19, 1);          // 'set' instructions are relative to 19

    // Pins 0..18 are inputs
    pio_sm_set_consecutive_pindirs(pio, sm_A, 0, 19, false);
    // Pin 19 is an output 
    pio_sm_set_consecutive_pindirs(pio, sm_A, 19, 1, true);

    sm_config_set_clkdiv(&c, 1.0f);               // Max speed (200MHz)
    pio_sm_init(pio, sm_A, offset + A_offset_main, &c);

    pio_sm_put_blocking(pio, sm_A, BUFFER_SIZE-1);// Load loop counters 
    pio_sm_exec(pio, sm_A, pio_encode_pull(false, false));

    // Generate the raw 16-bit opcodes to clear absolute IRQ 4 
    uint32_t clear_irq_4 = pio_encode_irq_clear(false, 4); // false = absolute IRQ index

    // Force State Machine A to execute the clear commands.
    // This wipes any stale interrupt tokens trapped from previous crashes.
    pio_sm_exec(pio, sm_A, clear_irq_4);
}

//--------------------------------------------------------------------------------
// Configure PIO B State Machine
//--------------------------------------------------------------------------------
void SetupB(void)
{
    sm_B = pio_claim_unused_sm(pio, true);
    
    uint32_t offset = pio_add_program(pio, &B_program);
    pio_sm_config c = A_program_get_default_config(offset);

    // Set sideset pins as outputs
    pio_sm_set_consecutive_pindirs(pio, sm_B, B_SIDESET_PIN, 1, true);
    sm_config_set_sideset_pins(&c, B_SIDESET_PIN);

    sm_config_set_in_pins(&c, 0);                // 'in' instructions are relative to 0
    sm_config_set_in_shift(&c, true, true, 32);  // Auto-push 32-bit words
                                                 
    // Configure status to return all 1s if RX FIFO depth < 8 slots full
    sm_config_set_mov_status(&c, STATUS_RX_LESSTHAN, 8); 

    // Pins 0..18 are inputs
    pio_sm_set_consecutive_pindirs(pio, sm_B, 0, 19, false);

    sm_config_set_clkdiv(&c, 1.0f);               // Max speed (200MHz)
    pio_sm_init(pio, sm_B, offset + B_offset_main, &c);

    pio_sm_put_blocking(pio, sm_B, BUFFER_SIZE-1);// Load loop counters 
    pio_sm_exec(pio, sm_B, pio_encode_pull(false, false));
}

//--------------------------------------------------------------------------------
// Configure PIO C State Machine
//--------------------------------------------------------------------------------
void SetupC(void)
{
    sm_C = pio_claim_unused_sm(pio, true);
    
    uint32_t offset = pio_add_program(pio, &C_program);
    pio_sm_config c = C_program_get_default_config(offset);

    sm_config_set_out_pins(&c, 20, 3);         // 'out' instructions are relative to 20
    // Pin 20,21,22  output
    pio_sm_set_consecutive_pindirs(pio, sm_C, 20, 3, true);

    sm_config_set_out_shift(&c, true, true, 32);  // Auto-pull 32-bit words
    sm_config_set_clkdiv(&c, 1.0f);               // Max speed (200MHz)
    pio_sm_init(pio, sm_C, offset + C_offset_main, &c);
}

//--------------------------------------------------------------------------------
// Set a data buffer to hold the reset line low
//--------------------------------------------------------------------------------
void SetDataResetLow3(void)
{
    txCount = 0;
    for (int i=0; i<10; i++)
    {
        txBuffer[txCount++] = 0x00; // Command
        txBuffer[txCount++] = 0x00; // Not used
    }
}

//--------------------------------------------------------------------------------
// Set a data buffer to hold the reset line high
//--------------------------------------------------------------------------------
void SetDataResetHigh3(void)
{
    txCount = 0;
    for (int i=0; i<4; i++)
    {
        txBuffer[txCount++] = RESET_HI16;
        txBuffer[txCount++] = 0x00;
    }
}

//--------------------------------------------------------------------------------
// Determine if we should display some statistics on the screen as update
//--------------------------------------------------------------------------------
int TimeForUpdate(int n)
{
    if (n >= 10000) 
    {
        if ((n % 10000) == 0) 
            return 1;
    }
    else if (n == 1000)
    {
        return 1;
    }
    return 0;
}

//--------------------------------------------------------------------------------
// If successful, this will run forever - exit with Ctrl-C
//--------------------------------------------------------------------------------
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
    pthread_t threadA, threadB;//, threadC;

    // Set up CTRL-C to be handled
    signal(SIGINT, CtrlCHandler);

#ifdef SCOPE_DEBUG
    // Set up stuff for scope trigger
    map_base = GetPointerToMemoryMap();
    if (map_base == NULL) 
    {
        perror("Failed to open /dev/mem (Must run as root/sudo)");
        return 1;
    }
#endif

    // Set up and configure the PIO state machines A and B
    pio = pio0; 
    
    SetupPIOPins();
    SetupA();
    if (USING_B)
    {
        SetupB();
    }
    SetupC();

#ifdef SCOPE_DEBUG
    SetupRIOPointers((unsigned char *)map_base);
    ConfigureOnePinToRIO(gpioBase, 24); 
    SetPADAsOutput(24);

    *rioOeAtomicSet = SCOPE_TRIGGER_BIT;   // Enable the outputs on gpio 
    *rioOutAtomicSet = SCOPE_TRIGGER_BIT;
#endif

    // Start PIO C so we can send a reset signal to the FPGA
    pio_set_sm_mask_enabled(pio, (1 << sm_C), true);

    // Non-DMA method to send a word to the PIO
    //pio_sm_put_blocking(pio, sm_C, 0x00000000);

    // Pulse the Reset line low
    SetDataResetLow3();
    SendDataOut(txCount, txBuffer);
    SetDataResetHigh3();
    SendDataOut(txCount, txBuffer);

    // Setup the buffer memory 
    bufferPool = (uint32_t*)aligned_alloc(4096, BUFFER_SIZE * TOTAL_BLOCKS);
    
    // Setup the threads
    threadArgs_t argsA = {'A', sm_A, 0};
    threadArgs_t argsB = {'B', sm_B, 1};
    if (gInfinite)
    {
        pthread_create(&threadA, NULL, ThreadAB, &argsA);
        if (USING_B)
        {
            pthread_create(&threadB, NULL, ThreadAB, &argsB);
        }
    }
    
    // Give OS threads a moment to initialize and enter their blocking pio_sm_xfer_data calls
    usleep(50000);
    
    // Start state machines A and B and C simultaneously
    printf("Enabling PIO Hardware State Machines.\n");
    pio_sm_clear_fifos(pio, sm_A);
    if (USING_B)
    {
        pio_set_sm_mask_enabled(pio, (1 << sm_A) | (1 << sm_B) | (1 << sm_C), true);
    }
    else
    {
        pio_set_sm_mask_enabled(pio, (1 << sm_A) | (1 << sm_C), true);
    }
    printf("PIO started.\n");


    if (gInfinite)
    {
        int v = VerifyInit();
        if (v != 0)
            CtrlCHandler(0); 

        int totalCount = 0;

        clock_gettime(CLOCK_MONOTONIC, &totalStart);

        while (1)
        {
            // Wait for the thread to say a block of memory has been read
            while (blockDoneA == -1);

            totalCount += 1;

            // Go through that block of memory
            uint32_t *ptr = bufferPool;
            ptr += ((blockDoneA * 2 + 0) * BUFFER_SIZE_UINT32);

            // Ignore the first few packets
            if (totalCount > 3)
            {
                VerifyPacket((unsigned char *)ptr, totalCount, BUFFER_SIZE);
            }
            blockDoneA = -1; // Signal the thread we have processed the block (it really does not care)

            // Wait for the thread to say a block of memory has been read
            while (blockDoneB == -1);

            totalCount += 1;
            if (TimeForUpdate(totalCount))
            {
                printf("Block: %d   ", totalCount);
                DisplayEndStats(); 
            }

            // Go through that block of memory
            ptr = bufferPool;
            ptr += ((blockDoneB * 2 + 1) * BUFFER_SIZE_UINT32);

            // Ignore the first few packets
            if (totalCount > 3)
            {
                VerifyPacket((unsigned char *)ptr, totalCount, BUFFER_SIZE);
            }
            blockDoneB = -1; // Signal the thread we have processed the block (it really does not care)

        }

        pthread_join(threadA, NULL);
        if (USING_B)
        {
            pthread_join(threadB, NULL);
        }
    }

    // Get 32 bytes at a time
    uint32_t t;
    int count = 0;
    while (1)
    {
        printf("%d: ", count);
        for (int j=0; j<8; j++)
        {
            t = pio_sm_get_blocking(pio, sm_A);
            printf("%02X%02X%02X%02X ", t & 0xFF, (t & 0xFF00) >> 8, (t & 0xFF0000) >> 16, (t & 0xFF000000) >> 24);
            count += 4;
        }
        getchar();
    }

    // Cleanup - never gets to here!
    CtrlCHandler(0); 
    return 0;
}
