// printfunctions.c - Raspberry Pi 5 and Lattice ECP FPGA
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
#include <string.h>
#include <errno.h>
#include <fcntl.h>

#include "gpiodefs.h"

//---------------------------------------------------------------------------------------
// Print a table of the PAD registers (Debug)
//---------------------------------------------------------------------------------------
void PrintPADTable(uint8_t *padBase)
{
    volatile uint32_t *pad = (uint32_t *)padBase;

    printf("+------------------------------------------------------+\n");
    printf("| PAD (Pin Attenuation/Drive Registers, Offset 0xF0004)|\n");
    printf("+-----+------+----+----+-----+-----+-----+------+------+\n");
    printf("| PAD | HEX  | OD | IE | DRV | PUE | PDE | SCHM | SLEW |\n");
    printf("+-----+------+----+----+-----+-----+-----+------+------+\n");
    for (int i=0; i < 28; i++)
    {
        printf("| %02d  | 0x%02X | %d  | %d  | %d%d  |  %d  |  %d  |   %d  |   %d  |\n", i, pad[i], 
                (pad[i] >> 7) & 0x01, (pad[i] >> 6) & 0x01,
                (pad[i] >> 5) & 0x01, (pad[i] >> 4) & 0x01,
                (pad[i] >> 3) & 0x01, (pad[i] >> 2) & 0x01,
                (pad[i] >> 1) & 0x01, (pad[i] >> 0) & 0x01);
    }
    printf("+-----+------+----+----+-----+-----+-----+------+------+\n");
    printf("OD=Output Disable, IE=Input Enable, DRV=Drive Strength (2,4,8,12mA)\n");
    printf("PUE=Pullup Enable, PDE=Pulldown Enable, SCHM=SCHMITT, SLEW=SLEW RATE\n");
    printf("\n");
}

//---------------------------------------------------------------------------------------
// Print a table of the base registers (Debug after mmapping)
//---------------------------------------------------------------------------------------
void PrintBaseRegs(uint8_t *rp1Base, uint8_t *gpioBase, uint8_t *rioBase, uint8_t *padBase)
{
    printf("+-----------------------------------+\n");
    printf("| Base Registers (mmapped)          |\n");     
    printf("+-----------------------------------+\n");
    printf("| rp1Base  =0x%8p              |\n", (void *)rp1Base);
    printf("| gpioBase =0x%8p (+0xD0000)   |\n", (void *)gpioBase);
    printf("| rioBase  =0x%8p (+0xE0000)   |\n", (void *)rioBase);
    printf("| padBase  =0x%8p (+0xF0004)   |\n", (void *)padBase);
    printf("+-----------------------------------+\n");
}

//---------------------------------------------------------------------------------------
// Print a table of the GPIO Control Registers (Debug)
//---------------------------------------------------------------------------------------
void PrintGpioControlRegs(uint8_t *gpioBase)
{
    GPIOregs *gpio = (GPIOregs *)gpioBase;

    printf("+----------------------------------+\n");
    printf("| GPIO Control Registers           |\n");     
    printf("+----------------------------------+\n");
    printf("|           111111111122222222     |\n");     
    printf("| 0123456789012345678901234567     |\n");     
    printf("| ");     

    for (int pin = 0; pin < 28; pin++) 
    {
        printf("%d", gpio[pin].ctrl);
    }
    printf("     |\n");
    printf("+----------------------------------+\n");
}

//--------------------------------------------------------------------------------
// Debug Print a full/partial buffer without worrying about endianness
//--------------------------------------------------------------------------------
void PrintBuffer(unsigned char *p, int sz)
{
    int count8 = 0;
    int count4 = 0;
    for (int l=0; l<sz; l++)
    {
        
        printf("%02X", *p++);
        count4++;
        if (count4 >= 4)
        {
            count4 = 0;
            printf(",");
            count8++;
            if (count8 >= 8)
            {
                count8 = 0;
                printf("\n");
            }
        }
    }
}

void fPrintBuffer(FILE *fp, unsigned char *p, int sz)
{
    int count8 = 0;     // Count 8 32-bit words
    int count4 = 0;     // Count 4 bytes (per word)
    for (int l=0; l<sz; l++)
    {
        
        fprintf(fp, "%02X", *p++);
        count4++;
        if (count4 >= 4)
        {
            count4 = 0;
            fprintf(fp, ",");
            count8++;
            if (count8 >= 8)
            {
                count8 = 0;
                fprintf(fp, "\n");
            }
        }
    }
}

