// crc.c - Raspberry Pi 5 and Lattice ECP FPGA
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

#include "crc.h"
#include <arm_acle.h> // Required for ARMv8 Hardware CRC 
#include <stdint.h>

//---------------------------------------------------------------------------------------
// Calculates a hardware-accelerated CRC-32 (IEEE 802.3 Ethernet polynomial)
// using the Pi 5's dedicated ARM64 CPU instructions.
// length must be a multiple of 8
//---------------------------------------------------------------------------------------
uint32_t calculate_hardware_crc32(const void *data, size_t length) 
{
    uint32_t crc = 0xFFFFFFFF; // Initialize CRC register
    const uint64_t *ptr64 = (const uint64_t *)data;
    
    // Process 8 bytes (64 bits) at a time using the hardware pipeline
    size_t blocks = length / 8;
    for (size_t i = 0; i < blocks; i++) 
    {
        crc = __crc32d(crc, ptr64[i]); // Executes a single-cycle 'crc32x' CPU command
    }
    
    return crc ^ 0xFFFFFFFF; // Final post-inversion
}
