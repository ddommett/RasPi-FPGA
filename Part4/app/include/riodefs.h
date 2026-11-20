// riodefs.h - Raspberry Pi 5 and Lattice ECP FPGA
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

#ifndef RIODEFS_H
#define RIODEFS_H

//--------------------------------------------------------------------------------
// Define all the registers we will have to map into memory to bit-bang the GPIO
//--------------------------------------------------------------------------------
#define RP1_PERI_BASE     0x1f00000000ULL // Physical 40-bit base address for Pi 5
#define BLOCK_SIZE        (1024 * 1024)   // Allocate a safe 1MB window to cover offsets

#define RP1_GPIO_OFFSET   0xD0000         // GPIO Control block
#define RP1_RIO_OFFSET    0xE0000         // RIO Block
#define RP1_PAD_OFFSET    0xF0004         // *** NOTE: Voltage control  is at 0xF0000, pads are + 4

#define OUT_OFFSET      0x0000
#define OE_OFFSET       0x0004
#define IN_OFFSET       0x0008
#define INSYNC_OFFSET   0x000C

#define OUT_ATOMIC_XOR  0x1000
#define OUT_ATOMIC_SET  0x2000
#define OUT_ATOMIC_CLR  0x3000
#define OE_ATOMIC_XOR   0x1004
#define OE_ATOMIC_SET   0x2004
#define OE_ATOMIC_CLR   0x3004

// Bit 7 (OD): Output Disable
// Bit 6 (IE): Input Enable
// Bits 5:4 (DRIVE): Drive Strength (00: 2mA, 01: 4mA, 10: 8mA, 11: 12mA)
// Bit 3 (PUE): Pull-Up Enable
// Bit 2 (PDE): Pull-Down Enable
// Bit 1 (SCHMITT): Schmitt Trigger Input Enable
// Bit 0 (SLEWFAST): Slew Rate Control
#define OUTPUT_DISABLE  0x80
#define INPUT_ENABLE    0x40
#define DRIVE_STR_1     0x20
#define DRIVE_STR_0     0x10
#define PULLUP_ENABLE   0x08
#define PULLDOWN_ENABLE 0x04
#define SCHMITT         0x02
#define SLEWRATE        0x01
                   

#endif
