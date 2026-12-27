// config_fpga.h - Raspberry Pi 5 and Lattice ECP FPGA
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
#ifndef CONFIG_FPGA_H
#define CONFIG_FPGA_H

#include <iostream>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <vector>
#include <string>
#include <cstdint>
#include <sys/types.h>

#include "piolib.h"

using namespace std;

#define BUFFER_SIZE_CONFIG 4096

#define REG_STATUS_DONE				(1 << 8)	// Flash or SRAM Done Flag (ISC_EN=0 -> 1 Successful Flash to SRAM transfer, ISC_EN=1 -> 1 Programmed) 
#define REG_STATUS_ISC_EN			(1 << 9)	// Enable Configuration Interface (1=Enable, 0=Disable) 
#define REG_STATUS_FAIL				(1 << 13)	// Fail Flag (1 = Operation failed) 
#define REG_STATUS_CNF_CHK_MASK		(0x0F << 23)	// Configuration Status Check 

#define FLASH_RDSR_WIP  0x01
#define FLASH_RDSR_WEL  0x02

class ConfigFPGA
{
private:
    unsigned char *bufE; // A large buffer for sending
    unsigned char bufF[BUFFER_SIZE_CONFIG]; // A large buffer for receiving
                                 
    // Define the 4 'jtag' pins on the GPIO/PIO
    unsigned char tckPin = 0x02; // 26
    unsigned char tmsPin = 0x04; // 27
    unsigned char tdiPin = 0x01; // 25
    unsigned char tdoPin = 0x01; // 24
    unsigned char rdCmdPin = 0x08; // Special bit to say clock in a bit for the pio

    int bufferNum = 0;
    std::vector<unsigned char> bitData;

    PIO pio;                    // The PIO to use (RP1 only has PIO0)
    int sm_J;              // The SSM 

public:
    ConfigFPGA(void);
    ~ConfigFPGA(void);

    void InitializePIO(void);
    void InitializeJTAG(void);
    void OpenBitFile(const string &filename);
    void ProgramFlash(int eraseOnly);
    void ProgramSRAM(void);
    void CleanUp(void);

private:
    void SetupPIOPins(void);
    void SetupJ(void);
    bool WaitNotBusy(void);
    void WaitFlashStatus(unsigned char mask, unsigned char cond, uint32_t timeout);
    uint64_t GetStatusReg(void);
    string ByteTo01(unsigned char b);
    void SetTmsOnLastBit(unsigned char *buf, int num);
    int MSB_ByteTo16Bits(unsigned char tx, unsigned char *buf);
    unsigned char ReverseByte(unsigned char src);
    void SendBuffer(string tdi, string tms);
    void SendAndGetBuffer(string tdi, string tms, string rd);
    int SetBuffer(unsigned char *buf, string tdi, string tms, string rd);
    uint32_t DCBAToUint32(unsigned char d, unsigned char c, unsigned char b, unsigned char a);
    void write_read_data(unsigned char *bufE, int num, unsigned char *bufF);
    void write_read_data_sub(unsigned char *bufE, int num, unsigned char *bufF);
};


#endif
