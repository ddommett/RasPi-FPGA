// printfunctions.h - Raspberry Pi 5 and Lattice ECP FPGA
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

#ifndef PRINTFUNCTIONS_H
#define PRINTFUNCTIONS_H

void PrintPADTable(uint8_t *padBase);
void PrintBaseRegs(uint8_t *rp1Base, uint8_t *gpioBase, uint8_t *rioBase, uint8_t *padBase);
void PrintGpioControlRegs(uint8_t *gpioBase);
void PrintBuffer(unsigned char *p, int sz);
void fPrintBuffer(FILE *fp, unsigned char *p, int sz);

#endif
