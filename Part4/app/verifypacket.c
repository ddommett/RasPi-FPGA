// verifypacket.c - Raspberry Pi 5 and Lattice ECP FPGA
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
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <time.h>
                    
#include "globals.h"
#include "verifypacket.h"
#include "printfunctions.h"

// State Machine Variables for checking packets
#define START_LOOKING_FOR_A5  0
#define START_GET_B0          1
#define START_GET_B1          2
#define START_GET_B2          3
#define START_GET_NUM         4
#define START_HANDLE_BUFFERNUM 5
#define GOOD_LOOKING_FOR_A5  10
#define GOOD_GET_B0          11
#define GOOD_GET_B1          12
#define GOOD_GET_B2          13
#define GOOD_GET_NUM         14
#define GOOD_HANDLE_BUFFERNUM 15
#define BAD_LOOKING_FOR_A5  20
#define BAD_GET_B0          21
#define BAD_GET_B1          22
#define BAD_GET_B2          23
#define BAD_GET_NUM         24
#define BAD_HANDLE_BUFFERNUM 25
#define END_BLOCK       0x80
int state = START_LOOKING_FOR_A5;     // The state machine for processing buffers
unsigned char b0, b1, b2;       // Hold the 3 bytes for the buffer number
unsigned char nextNum;          // The next byte to expect in the buffer
int bufferNum = -1;             // The current buffer number
int lastBufferNum = -1;         // The previously read buffer number
int startGoodPackets = -1;      // The buffer number of the 1st good packet in a sequence
int startPackets = -1;      // The buffer number of the 1st packet in a sequence
int endGoodPackets = -1;        // The buffer number of the last good packet in a sequence
int needStartGoodPackets = 0;   // Whether we need to reset the next start of good packets
int lookingForFirstInBlock = 0; // Looking for the first buffer number in a buffer
int veryFirstBufferNum = -1;    // Holds the very first buffer number we read
int veryLastGoodBufferNum = -1; // Holds the very last good buffer number we have read
long goodPackets = 0;            // Count of the good packets we have read
long totalPackets;               // The total packets that have been sent by the FPGA
int totalPacketsShouldBe = 0;   // The total packets which we *should* have received (if none were lost)
long rolloverCount = 0;          // Track how many times we've passed 0xFFFFFF
long callNumber = 0;  

FILE *fp = 0;                   // The file to write results out to
                               
long VerifyGetGoodPackets(void)
{
    return goodPackets;
}
                    
long VerifyGetTotalPackets(void)
{
    return totalPackets;
}
                    
int VerifyGetTotalPacketsShouldBe(void)
{
    return totalPacketsShouldBe;
}
                    
//--------------------------------------------------------------------------------
// Initialize
//--------------------------------------------------------------------------------
int VerifyInit(void)
{
    fp = fopen("output.txt", "w");
    if (fp == NULL)
    {
        printf("ERROR: Cannot create output.txt. Does it exist with sudo owner?\n");
        return -1;
    }
    fprintf(fp, "\nRESET RESET RESET RESET RESET\n\n");
    return 0;
}

//--------------------------------------------------------------------------------
// Cleanup
//--------------------------------------------------------------------------------
void VerifyCleanup(int hours, int minutes, float seconds)
{
    if (fp) 
    {
        fprintf(fp,"\nShutting down PIO cleanly...\n");
        fprintf(fp,"Good packets=%ld total packets sent=%ld Loss=%8.6f %% in time %02d:%02d:%4.2f\n", goodPackets, totalPackets, (1.0f-((float)goodPackets/(float)totalPackets)) * 100, hours, minutes, seconds);
        fclose(fp);
    }
}

//--------------------------------------------------------------------------------
// Process the data
//--------------------------------------------------------------------------------
void VerifyPacket(unsigned char *ptr, int totalCount, int sz)
{
    unsigned char *pp = (unsigned char *)ptr;
    unsigned char *endpp = pp + sz;
    int printing = (totalCount <= 100);
    int errorInThisBlock = 0;

    callNumber += 1;

    // It does seem like the first time this function is called - it upsets the DMA'ing and packets are lost
    // So just try to ignore errors in the first few packets! Maybe something to do with fprintf causes a
    // DMA/Cache thing the first time on the file
    if (callNumber == 3)
    {
        // Reset all state and statistics
        fprintf(fp, "\nRESET RESET RESET RESET RESET\n\n");
        state = START_LOOKING_FOR_A5;
        bufferNum = -1;             
        lastBufferNum = -1;         
        startGoodPackets = -1;     
        startPackets = -1;      
        endGoodPackets = -1;    
        needStartGoodPackets = 0;
        lookingForFirstInBlock = 0;
        veryFirstBufferNum = -1;
        veryLastGoodBufferNum = -1;
        goodPackets = 0;         
        rolloverCount = 0;      
    }

    if (printing)
    {
        fprintf(fp, "\n==================================================\n");
        fprintf(fp, "Processing block: %d\n", totalCount);
        if ((state == GOOD_GET_B0) || (state == GOOD_GET_B1) ||
            (state == GOOD_GET_B2))
        {
            fprintf(fp, "GOOD: Partway through %d(%06X)\n", lastBufferNum, lastBufferNum);
        }
        if (state == GOOD_GET_NUM)
        {
            fprintf(fp, "GOOD: Partway through %d(%06X)\n", bufferNum, bufferNum);
        }
        if ((state == BAD_GET_B0) || (state == BAD_GET_B1) ||
            (state == BAD_GET_B2))
        {
            fprintf(fp, "BAD: Partway through bad\n");
        }
        if (state == BAD_GET_NUM)
        {
            fprintf(fp, "BAD: Partway through %d(%06X) \n", bufferNum, bufferNum);
        }
    }

    if (totalCount == 101)
        fprintf(fp, "\n . . .\n");


    lookingForFirstInBlock = 1;
    while (state < END_BLOCK)
    {
        switch (state)
        {
            case START_LOOKING_FOR_A5:
                while (1)
                {
                    if (pp >= endpp)
                    {
                        state += END_BLOCK;
                        break;
                    }
                    else if (*pp == 0xA5)
                    {
                        if (pp != ptr)
                        {
                            fprintf(fp, "A5 Offset = %ld\n", (pp - ptr));
                        }
                        pp++;
                        state = START_GET_B0;
                        break;
                    }
                    pp++;
                }
                break;

            case START_GET_B0:
                b0 = *pp;
                pp++;
                state = START_GET_B1;
                break;

            case START_GET_B1:
                b1 = *pp;
                pp++;
                state = START_GET_B2;
                break;

            case START_GET_B2:
                b2 = *pp;
                pp++;
                bufferNum = b0 * 256 * 256 + b1 * 256 + b2;
                state = START_HANDLE_BUFFERNUM;
                break;

            case START_HANDLE_BUFFERNUM:
                veryFirstBufferNum = bufferNum;
                lastBufferNum = bufferNum;
                if (printing)
                {
                    fprintf(fp, "First packet in block = %d(%06X)\n", bufferNum, bufferNum);
                }
                lookingForFirstInBlock = 0;
                nextNum = 0x01;
                state = START_GET_NUM;
                break;

            case START_GET_NUM:
                if (*pp == nextNum)
                {
                    if (nextNum == 0x7C)
                    {
                        // We have correctly reached the end of a packet
                        //fprintf(fp, "Good packet %d\n", bufferNum);
                        goodPackets += 1;
                        lastBufferNum = bufferNum;
                        startGoodPackets = bufferNum;
                        endGoodPackets = bufferNum;
                        veryLastGoodBufferNum = bufferNum;
                        pp++;
                        state = GOOD_LOOKING_FOR_A5;
                    }
                    else
                    {
                        // We have correctly read the next number
                        pp++;
                        nextNum++;
                    }
                }
                else
                {
                    // This is an error, we did not get the next expected number
                    if (printing)
                    {
                        fprintf(fp, "Bad packet %d(%06X)\n", bufferNum, bufferNum);
                    }
                    errorInThisBlock = 1;
                    state = START_LOOKING_FOR_A5;
                }
                break;

            case GOOD_LOOKING_FOR_A5:
                // If we just got a good packet, we expect the next byte to be A5
                    if (*pp == 0xA5)
                    {
                        pp++;
                        state = GOOD_GET_B0;
                    }
                    else
                    {
                        if (printing)
                        {
                            fprintf(fp, "----------\n");
                            fprintf(fp, "Good packets %d(%06X) -> %d(%06X)\n", startGoodPackets, startGoodPackets, endGoodPackets, endGoodPackets);
                            fprintf(fp, "Packets good=%ld total=%ld\n", goodPackets, totalPackets);
                            fprintf(fp, "ERROR: Bad A5\n");
                            fprintf(fp, "----------\n");
                        }
                        pp++;
                        errorInThisBlock = 1;
                        state = BAD_LOOKING_FOR_A5;
                    }
                break;

            case GOOD_GET_B0:
                b0 = *pp;
                pp++;
                state = GOOD_GET_B1;
                break;

            case GOOD_GET_B1:
                b1 = *pp;
                pp++;
                state = GOOD_GET_B2;
                break;

            case GOOD_GET_B2:
                b2 = *pp;
                pp++;
                bufferNum = b0 * 256 * 256 + b1 * 256 + b2;
                state = GOOD_HANDLE_BUFFERNUM;
                break;

            case GOOD_HANDLE_BUFFERNUM:
                if (lookingForFirstInBlock)
                {
                    if (printing)
                        fprintf(fp, "First packet in block = %d(%06X)\n", bufferNum, bufferNum);
                    lookingForFirstInBlock = 0;
                }

                int rollover = 0;
                if ((lastBufferNum == 0xFFFFFF) && (bufferNum == 0))
                {
                    rollover = 1;
                    rolloverCount += 0x1000000;
                }
                // Try and catch the case where we are in an error right around 0xFFFFFF
                else if ((lastBufferNum != -1) && (bufferNum < (lastBufferNum+1)))
                {
                    // We must have wrapped around?
                    // But we cannot be sure - maybe bufferNum is erroneous
                    // Ignore for now
                }

                if ((lastBufferNum != -1) && (bufferNum != (lastBufferNum+1)) && (!rollover))
                {
                    totalPackets = rolloverCount + veryLastGoodBufferNum - veryFirstBufferNum + 1;
                    if (printing)
                    {
                            fprintf(fp, "----------\n");
                        fprintf(fp, "Good packets %d(%06X) -> %d(%06X)\n", startGoodPackets, startGoodPackets, endGoodPackets, endGoodPackets);
                        fprintf(fp, "Lost buffer numbers, last=%d(%06X), current=%d(%06X)\n", lastBufferNum, lastBufferNum, bufferNum, bufferNum);
                        fprintf(fp, "Packets good=%ld total=%ld\n", goodPackets, totalPackets);
                        fprintf(fp, "ERROR: Skipped Buffers\n");
                            fprintf(fp, "----------\n");
                    }
                    startPackets = bufferNum;
                    lastBufferNum = bufferNum;
                    nextNum = 0x01;
                    errorInThisBlock = 1;
                    state = BAD_GET_NUM;
                }
                else
                {
                    nextNum = 0x01;
                    state = GOOD_GET_NUM;
                }
                break;

            case GOOD_GET_NUM:
                if (*pp == nextNum)
                {
                    if (nextNum == 0x7C)
                    {
                        // We have correctly reached the end of a packet
                        //fprintf(fp, "Good packet %d\n", bufferNum);
                        goodPackets += 1;
                        endGoodPackets = bufferNum;
                        lastBufferNum = bufferNum;
                        veryLastGoodBufferNum = bufferNum;
                        pp++;
                        state = GOOD_LOOKING_FOR_A5;
                    }
                    else
                    {
                        // We have correctly read the next number
                        pp++;
                        nextNum++;
                    }
                }
                else
                {
                    // This is an error, we did not get the next expected number
                    if (printing)
                    {
                            fprintf(fp, "----------\n");
                        fprintf(fp, "Good packets %d(%06X) -> %d(%06X)\n", startGoodPackets, startGoodPackets, endGoodPackets, endGoodPackets);
                        fprintf(fp, "Lost buffer numbers, last known good=%d(%06X), current bad=%d(%06X)\n", lastBufferNum, lastBufferNum, bufferNum, bufferNum);
                        fprintf(fp, "Packets good=%ld\n", goodPackets);
                        fprintf(fp, "ERROR: Bad packet data %d(%06X)\n", bufferNum, bufferNum);
                            fprintf(fp, "----------\n");
                    }
                    errorInThisBlock = 1;
                    state = BAD_LOOKING_FOR_A5;
                }
                break;

            case BAD_LOOKING_FOR_A5:
                while (1)
                {
                    if (pp >= endpp)
                    {
                        state += END_BLOCK;
                        break;
                    }
                    else if (*pp == 0xA5)
                    {
                        pp++;
                        state = BAD_GET_B0;
                        break;
                    }
                    pp++;
                }
                break;

            case BAD_GET_B0:
                b0 = *pp;
                pp++;
                state = BAD_GET_B1;
                break;

            case BAD_GET_B1:
                b1 = *pp;
                pp++;
                state = BAD_GET_B2;
                break;

            case BAD_GET_B2:
                b2 = *pp;
                pp++;
                bufferNum = b0 * 256 * 256 + b1 * 256 + b2;
                state = BAD_HANDLE_BUFFERNUM;
                break;

            case BAD_HANDLE_BUFFERNUM:
                if (lookingForFirstInBlock)
                {
                    if (printing)
                        fprintf(fp, "First packet in block = %d(%06X)\n", bufferNum, bufferNum);
                    lookingForFirstInBlock = 0;
                }
                nextNum = 0x01;
                state = BAD_GET_NUM;
                break;

            case BAD_GET_NUM:
                if (*pp == nextNum)
                {
                    if (nextNum == 0x7C)
                    {
                        // We have correctly reached the end of a packet
                        //fprintf(fp, "Good packet %d\n", bufferNum);
                        goodPackets += 1;
                        startGoodPackets = bufferNum;
                        endGoodPackets = bufferNum;
                        veryLastGoodBufferNum = bufferNum;
                        lastBufferNum = -1;
                        pp++;
                        state = GOOD_LOOKING_FOR_A5;
                    }
                    else
                    {
                        // We have correctly read the next number
                        pp++;
                        nextNum++;
                    }
                }
                else
                {
                    // This is an error, we did not get the next expected number
                    if (printing)
                    {
                        fprintf(fp, "Bad packet %d(%06X)\n", bufferNum, bufferNum);
                    }
                    errorInThisBlock = 1;
                    state = BAD_LOOKING_FOR_A5;
                }
                break;


        } // end switch
        if (pp >= endpp)
        {
            state += END_BLOCK;
        }
    } // end while
    state -= END_BLOCK;

    if (printing)
        fprintf(fp, "Good packets %d(%06X) -> %d(%06X)\n", startGoodPackets, startGoodPackets, endGoodPackets, endGoodPackets);
    totalPackets = rolloverCount + veryLastGoodBufferNum - veryFirstBufferNum + 1;
    totalPacketsShouldBe += (sz / PACKET_SIZE);
    if (printing)
        fprintf(fp, "Good packets=%ld total packets sent=%ld Loss=%8.6f %% \n", goodPackets, totalPackets, (1.0f-((float)goodPackets/(float)totalPackets)) * 100);

    if ((totalCount <= 5) && errorInThisBlock) {}
//        fPrintBuffer(fp, ptr, sz);
//    if (totalCount < 5)
    if (callNumber == 1) 
    {
        fPrintBuffer(fp, ptr, sz);
    }
}

