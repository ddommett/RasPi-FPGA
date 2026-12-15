// prog.cpp - Raspberry Pi 5 and Lattice ECP FPGA (PiGA3)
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

//********************************************************************************
// Definitions of the JTAG registers in the Lattice ECP5 FPGA: 
// LFE5U_25F_XXBG256.bsdl
// Downloaded from: 
// https://bsdl.info/download.htm?sid=40cb8f52ff2594e988ca59b002289d77
//********************************************************************************

#include <iostream>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <vector>
#include <sys/types.h>
#include <string>

#include "piolib.h"

using namespace std;

#include "J.pio.h"

#define J_SIDESET_PIN 21

//********************************************************************************
// DEFINES
//********************************************************************************
#define BUFFER_SIZE 4096

#define REG_STATUS_DONE				(1 << 8)	// Flash or SRAM Done Flag (ISC_EN=0 -> 1 Successful Flash to SRAM transfer, ISC_EN=1 -> 1 Programmed) 
#define REG_STATUS_ISC_EN			(1 << 9)	// Enable Configuration Interface (1=Enable, 0=Disable) 
#define REG_STATUS_FAIL				(1 << 13)	// Fail Flag (1 = Operation failed) 
#define REG_STATUS_CNF_CHK_MASK		(0x0F << 23)	// Configuration Status Check 

#define FLASH_RDSR_WIP  0x01
#define FLASH_RDSR_WEL  0x02

//********************************************************************************
// GLOBALS
//********************************************************************************
std::vector<unsigned char> bitData;

// Define the 4 'jtag' pins on the GPIO/PIO
unsigned char tckPin = 0x02; // 26
unsigned char tmsPin = 0x04; // 27
unsigned char tdiPin = 0x01; // 25
unsigned char tdoPin = 0x01; // 24
unsigned char rdCmdPin = 0x08; // Special bit to say clock in a bit for the pio
int bufferNum;
unsigned char *bufE; // A large buffer for sending
uint32_t *bufE32; // A large buffer for sending
unsigned char bufF[BUFFER_SIZE]; // A large buffer for receiving
                                 
PIO pio;                    // The PIO to use (RP1 only has PIO0)
int sm_J = -1;              // The SSM for 'A'

//********************************************************************************
// FUNCTIONS
//********************************************************************************
bool WaitNotBusy(void);
void SendBuffer(string tdi, string tms);
void SendAndGetBuffer(string tdi, string tms, string rd);
void SendAndGetBufferDebug(string tdi, string tms, string rd);
unsigned char ReverseByte(unsigned char src);
void WaitFlashStatus(unsigned char mask, unsigned char cond, uint32_t timeout);
uint64_t GetStatusReg(void);
void OpenBitFile(const string &filename);
void ProgramFlash(int eraseOnly);
void ProgramSRAM(void);
int SetBuffer(unsigned char *buf, string tdi, string tms, string rd);
int MSB_ByteTo16Bits(unsigned char tx, unsigned char *buf);
void SetTmsOnLastBit(unsigned char *buf, int num);
string ByteTo01(unsigned char b);
uint32_t DCBAToUint32(unsigned char d, unsigned char c, unsigned char b, unsigned char a);
void write_read_data(unsigned char *bufE, int num, unsigned char *bufF);
void write_read_data_sub(unsigned char *bufE, int num, unsigned char *bufF);
void CtrlCHandler(int sig);

//********************************************************************************
// JTAG specification defines the Test Access Port (TAP) State Diagram which
// defines how instructions or data are sent through jtag.
// Search online for 'TAP State Diagram' for more information.
//
// A site with an explanation is:
// https://medium.com/@aliaksandr.kavalchuk/diving-into-jtag-protocol-part-1-overview-fbdc428d3a16
//
//********************************************************************************

//--------------------------------------------------------------------------------
// Clean up PIO if CTRL-C pressed
//--------------------------------------------------------------------------------
void CtrlCHandler(int sig) 
{
    if (sig) {}

    printf("\nCtrl+C detected! Shutting down PIO hardware cleanly...\n");

    if (sm_J != -1) pio_sm_set_enabled(pio, sm_J, false);

    printf("Exiting.\n");
    exit(0);
}

//--------------------------------------------------------------------------------
// Set up GPIO Pins as PIO
//
// 24 TDO
// 25 TDI
// 26 TCK
// 27 TMS
//--------------------------------------------------------------------------------
void SetupPIOPins(void)
{
    // Set the following pins to be function PIO 
    for (int i = 0; i <= 27; i++) 
    {
        pio_gpio_init(pio, i);
    }
}

//--------------------------------------------------------------------------------
// Configure PIO J State Machine
//--------------------------------------------------------------------------------
void SetupJ(void)
{
    sm_J = pio_claim_unused_sm(pio, true);
    
    uint32_t offset = pio_add_program(pio, &J_program);
    pio_sm_config c = J_program_get_default_config(offset);

    // Set sideset pins as outputs
    pio_sm_set_consecutive_pindirs(pio, sm_J, J_SIDESET_PIN, 1, true);
    sm_config_set_sideset_pins(&c, J_SIDESET_PIN);

    sm_config_set_in_pins(&c, 24);                // 'in' instructions are relative to 24
    sm_config_set_in_shift(&c, true, true, 8);  // Auto-push 8-bit words
                                                 
    sm_config_set_out_pins(&c, 25, 3);         // 'out' instructions are relative to 25
    //sm_config_set_set_pins(&c, 19, 1);          // 'set' instructions are relative to 19

    // Pins 24 are inputs
    pio_sm_set_consecutive_pindirs(pio, sm_J, 24, 1, false);
    // Pins 25-27 are outputs 
    pio_sm_set_consecutive_pindirs(pio, sm_J, 25, 3, true);

    //sm_config_set_out_shift(&c, true, true, 8);  // Auto-pull 8-bit words
    sm_config_set_out_shift(&c, true, true, 32);  // Auto-pull 32-bit words
                                                  //
    sm_config_set_clkdiv(&c, 1.0f);               // Max speed (200MHz)
    pio_sm_init(pio, sm_J, offset + J_offset_main, &c);
}

//********************************************************************************
// MAIN
//********************************************************************************
int main(int argc, char **argv)
{
    if (argc == 1)
    {
        cout << "main <bitstream file>" << endl;
        return 0;
    }

    // Set up CTRL-C to be handled
    signal(SIGINT, CtrlCHandler);

    printf("Configure (s)ram, (e)rase flash, program (f)lash:");
    unsigned char key = getchar();
    cout << endl;
    if ((key != 's') && (key != 'e') && (key != 'f'))
    {
        cout << "Invalid key pressed." << endl;
        return 0;
    }
    getchar(); // Get the ENTER key

    // Set up and configure the PIO state machines A and B
    pio = pio0; 
    
    SetupPIOPins();
    SetupJ();

    // Start state machine J
    printf("Enabling PIO Hardware State Machines.\n");
    pio_sm_clear_fifos(pio, sm_J);
    pio_set_sm_mask_enabled(pio, (1 << sm_J), true);
    printf("PIO started.\n");

    // Make sure buffer is aligned
    bufE = (unsigned char *)aligned_alloc(4096, BUFFER_SIZE);
    bufE32 = (uint32_t *)aligned_alloc(4096, BUFFER_SIZE * 4);

    bufferNum = 0;

    // clock 5 times with TMS high sets state machine to RESET, one more clock with TMS low goes to IDLE
    SendBuffer(string("") + "000000",
               string("") + "111110");

    OpenBitFile(argv[1]);

    if (key == 'f')    
        ProgramFlash(0);
    else if (key == 's')    
        ProgramSRAM();
    else if (key == 'e')    
        ProgramFlash(1);

    if (sm_J != -1) pio_sm_set_enabled(pio, sm_J, false);
    printf("Exiting.\n");
    exit(0);
}

//********************************************************************************
// Convert a byte into a string of ones and zeros
//********************************************************************************
string ByteTo01(unsigned char b)
{
    char s[10] = "00000000";
    unsigned char mask = 0x80;
    for (int i=0; i<8; i++)
    {
        if (b & mask) 
            s[i] = '1';
        mask >>= 1;
    } 
    return string(s);
}    

//********************************************************************************
// Program the Flash on the board
//********************************************************************************
void ProgramFlash(int eraseOnly)
{
    uint64_t reg;
    unsigned char rx[4];
    const unsigned char *ptr = bitData.data();
    int size = 0;
    unsigned char buf[256+4+1];
    int num;
    int len = bitData.size();
    int end_addr = (len + 0xffff) & ~0xffff;
    int step = 0x10000;    // block size (64Kb) 
 
    // PRELOAD/SAMPLE = 0x1C = 00011100 --rev--> 00111000  + 26 bytes of 0xFF
    SendBuffer(string("") + "0000" + "00111000" + "00" + "000" + string(25*8, '1') + "11111111" + "00",
               string("") + "1100" + "00000001" + "10" + "100" + string(25*8, '0') + "00000001"+ "10");
    WaitNotBusy();
    if ((GetStatusReg() & REG_STATUS_FAIL) != 0) 
    {
        printf("Preload..ERROR!\n");
        return;
    }

    // ISC Enable = 0xC6 = 11000110 --rev--> 01100011
    SendBuffer(string("") + "0000" + "01100011" + "00" + "000" + "00000000" + "00",
               string("") + "1100" + "00000001" + "10" + "100" + "00000001" + "10");
    WaitNotBusy();
    if ((GetStatusReg() & REG_STATUS_ISC_EN) != REG_STATUS_ISC_EN) 
    {
        printf("Enable ISC ERROR!\n");
        return;
    }

    // ERASE_SRAM = 0x0E = 00001110 --rev--> 01110000  + Data Register = 1 
    SendBuffer(string("") + "0000" + "01110000" + "00" + "000" + "10000000" + "00",
               string("") + "1100" + "00000001" + "10" + "100" + "00000001" + "10");
    WaitNotBusy();
    if ((GetStatusReg() & REG_STATUS_FAIL) != 0) 
    {
        printf("Erase SRAM ERROR!\n");
        return;
    }

    // ISC Disable = 0x26 = 00100110 --rev--> 01100100   In-System Configuration Disable 
    SendBuffer(string("") + "0000" + "01100100" + "00",
               string("") + "1100" + "00000001" + "10");
    WaitNotBusy();
    if ((GetStatusReg() & REG_STATUS_ISC_EN) != 0) 
    {
        printf("Disable ISC ERROR!\n");
        return;
    }

    // Enter special mode to pass signals through to spi (Instruction Reg 0x3A, Data Reg 0x68)
    // After this, writing to the data register lets us communicate with the flash chip
    // 0x3A = 00111010 --rev--> 01011100   
    // 0x68 = 01101000 --rev--> 00010110   
    SendBuffer(string("") + "0000" + "01011100" + "00" + "000" + "00010110" + "00",
               string("") + "1100" + "00000001" + "10" + "100" + "00000001" + "10");

    // Flash Reset Enable = 0x66 = 01100110
    // (The jtag interface sees the full waveform (e.g TMS = 100 00000001 10) to write to the data register
    // but the flash chip will just see the data on spi_mosi (e.g. 01100110) and the clock on spi_clk)
    SendBuffer(string("") + "000" + "01100110" + "00",
               string("") + "100" + "00000001" + "10");

    // Flash Reset = 0x99 = 10011001
    SendBuffer(string("") + "000" + "10011001" + "00",
               string("") + "100" + "00000001" + "10");

    // JEDEC ID = 0x9F = 10011111 (+ 4 dummy bytes for clocks)
    SendAndGetBuffer(string("") + "000" + "10011111" + "00000000" + "00000000" + "00000000" + "00000000" + "00",
                     string("") + "100" + "00000000" + "00000000" + "00000000" + "00000000" + "00000001" + "10",
                     string("") + "000" + "00000000" + "11111111" + "11111111" + "11111111" + "11111111" + "00");

    rx[0] = ReverseByte(bufF[0]);
    rx[1] = ReverseByte(bufF[1]);
    rx[2] = ReverseByte(bufF[2]);

    if ((rx[0] == 0xef) && (rx[1] == 0x40) && (rx[2] == 0x18))
        std::cout << "JEDEC ID: 0xef4018 Winbond W25Q128 256 sectors size: 128Mb" << std::endl;
    else
        std::cout << "JEDEC ID error ****************************" << std::endl;

    // Erase the sectors in the Flash
    printf("Erasing...");
    printf("From: %08x, To: %08x", 0, (len + 0xffff) & ~0xffff);
    for (int addr = 0; addr < end_addr; addr += step)
    {
        printf(".");
        fflush(stdout);

        // Flash Write Enable = 0x06 = 00000110
        SendBuffer(string("") + "000" + "00000110" + "00",
                   string("") + "100" + "00000001" + "10");
        WaitFlashStatus(FLASH_RDSR_WEL, FLASH_RDSR_WEL, 1000);

        // Send Erase block command with address of block
        // Flash Block Erase 64k = 0xD8 = 11011000 
        num = SetBuffer(bufE, "000", "100", "000"); // Put go to SHIFT_DR into buffer
        num += SetBuffer(bufE + num, "11011000", "00000000", "00000000"); // Add block erase command
        num += SetBuffer(bufE + num, ByteTo01(addr >> 16), "00000000", "00000000"); // Address
        num += SetBuffer(bufE + num, ByteTo01(addr >> 8), "00000000", "00000000"); // Address
        num += SetBuffer(bufE + num, ByteTo01(addr), "00000001", "00000000"); // Address
        num += SetBuffer(bufE + num, "00", "10", "00"); // Put go to IDLE into buffer
        write_read_data(bufE, num, bufF);

        WaitFlashStatus(FLASH_RDSR_WIP, 0x00, 100000);
    }
    printf("Done\n");
    if (eraseOnly)
        return;

    // Write data to the Flash
    // Each buffer consists of:
    //  command (1 byte), address (3 or 4 bytes, data (256 bytes or less)
    printf("Writing...");
    for (int addr = 0; addr < len; addr += size, ptr+=size)
    {
        if (addr + 256 > len)
            size = len - addr;
        else
            size = 256;
        printf(".");
        fflush(stdout);

        num = 0;

        buf[num++] = 0x02;  // Program the flash
        buf[num++] = (addr >> 16);
        buf[num++] = (addr >>  8);
        buf[num++] = addr;
        memcpy(buf + num, ptr, size);

        // Flash Write Enable = 0x06 = 00000110
        SendBuffer(string("") + "000" + "00000110" + "00",
                   string("") + "100" + "00000001" + "10");

        WaitFlashStatus(FLASH_RDSR_WEL, FLASH_RDSR_WEL, 1000);

        // Actually send the buffer of data
        num += size;
        bufferNum = 0;
        SendBuffer(string("") + "000", // Go to SHIFT_DR
                   string("") + "100");

        for (int i = 0; i < num; i++)
        {
            bufferNum += MSB_ByteTo16Bits(buf[i], bufE + bufferNum);
            if (i == (num - 1))
                SetTmsOnLastBit(bufE, bufferNum);

            if ((bufferNum >= BUFFER_SIZE) || (i == (num-1)))
            {
                write_read_data(bufE, bufferNum, bufF);
                bufferNum = 0;
            }
        }

        SendBuffer(string("") + "00", // Go to IDLE
                   string("") + "10");

        WaitFlashStatus(FLASH_RDSR_WIP, 0x00, 1000);
    }

    // ISC Refresh 0x79 = 0x01111001 --rev-> 10011110
    SendBuffer(string("") + "0000" + "10011110" + "00",
               string("") + "1100" + "00000001" + "10");

    WaitNotBusy();
    reg = GetStatusReg();
    if (reg & REG_STATUS_DONE)
        printf("Success!\n");
    else
        printf("ERROR!\n");
}

//********************************************************************************
// Convert 4 bytes (order MSB..LSB) to a 32-bit unsigned int
//********************************************************************************
uint32_t DCBAToUint32(unsigned char d, unsigned char c, unsigned char b, unsigned char a)
{
    uint32_t t = d * 256 * 256 * 256 + c * 256 * 256 + b * 256 + a;
    return t;
}

//********************************************************************************
// It will send num bytes from bufE and will fill up bufF with as many reads as 
// are appropriate.
// The lower nibbles of two bytes are combined into a single byte as the PIO
// pulls out 4 bits at a time
//********************************************************************************
void write_read_data(unsigned char *bufE, int num, unsigned char *bufF)
{
    unsigned char ch;
    unsigned char ch2;
    int outP = 0;

    for (int i=0; i<num; i+=2)
    {
        ch = bufE[i];
        ch2 = bufE[i+1];
        ch2 <<= 4;
        ch += ch2;

        bufE[outP] = ch;
        outP++;
    }
    num /= 2;
    write_read_data_sub(bufE, num, bufF);
}

//********************************************************************************
// 
//********************************************************************************
void write_read_data_sub(unsigned char *bufE, int num, unsigned char *bufF)
{
    int countRd = 0;        // Track when to do a read
    int countRdSent = 0;    // Track when to do a read
    int bufFPtr = 0;

    // Pad buffer as necessary
    while ((num % 4) != 0)
    {
        bufE[num] = tckPin;
        bufE[num] <<= 4;
        bufE[num] |= tckPin;
        num++;
    }

    int c4 = 0;
    uint32_t t = 0;
    uint32_t t2 = 0;
    for (int i=0; i<num; i++)
    {
        if (c4 == 0)
        {
            t = bufE[i];
        }
        else
        {

            t2 = bufE[i];
            t2 <<= (8 * c4);
            t += t2;
        }

        c4++;

        // If the current byte also indicates read a bit
        if (bufE[i] & rdCmdPin)
        {
            countRd++;
        }

        if (c4 == 4)
        {
            pio_sm_put_blocking(pio, sm_J, t);
            countRdSent += countRd;
            countRd = 0;
        }

        c4 = c4 % 4;

        // After 8 bits, read from the RX FIFO
        if (countRdSent >= 8)
        {
            countRdSent -= 8;
            uint32_t t;
            if (!pio_sm_is_rx_fifo_empty(pio, sm_J)) 
            {
                t = pio_sm_get_blocking(pio, sm_J);
            }
            else
            {
                printf("empty pio rx fifo!\n");
                exit(1);
            }
            bufF[bufFPtr++] = (t & 0xFF000000) >> 24;
        }
    }
}

//********************************************************************************
// Given a waveform representing the tdi, tms and rd signals in strings of ones and
// zeros (equal length) - send this buffer and read back a buffer 
//********************************************************************************
void SendAndGetBuffer(string tdi, string tms, string rd)
{
    int num = SetBuffer(bufE, tdi, tms, rd);
    write_read_data(bufE, num, bufF);
}

//********************************************************************************
// Given a waveform representing the tdi and tms signals in strings of ones and
// zeros (equal length) - send this buffer 
//********************************************************************************
void SendBuffer(string tdi, string tms)
{
    string rd = string(tms.length(), '0');
    int num = SetBuffer(bufE, tdi, tms, rd);
    write_read_data(bufE, num, bufF);
}

//********************************************************************************
// Get the 64-bit status register and return it 
//********************************************************************************
uint64_t GetStatusReg(void)
{
    uint64_t reg = 0;
    
    // 0x3C = 00111100 --rev--> 00111100 // LSC_READ_STATUS  + 8 bytes of 0x00
    SendAndGetBuffer(string("") + "0000" + "00111100" + "00" + "000" + string(8*7, '0') + "00000000" + "00",
                     string("") + "1100" + "00000001" + "10" + "100" + string(8*7, '0') + "00000001" + "10",
                     string("") + "0000" + "00000000" + "00" + "000" + string(8*7, '1') + "11111111" + "00");
   
    for (int i=7; i>=0; i--)
        reg = (reg << 8) + bufF[i];

    return reg;
}

//********************************************************************************
// Busy-Wait loop delay (not used)
//********************************************************************************
void delay_us(uint64_t us) 
{
    struct timespec start, now;
    clock_gettime(CLOCK_MONOTONIC, &start);

    // Calculate target time in nanoseconds to avoid overflow
    uint64_t target_ns = (uint64_t)start.tv_sec * 1000000000ULL + 
                         (uint64_t)start.tv_nsec + (us * 1000ULL);

    while (1) {
        clock_gettime(CLOCK_MONOTONIC, &now);
        uint64_t current_ns = (uint64_t)now.tv_sec * 1000000000ULL + 
                              (uint64_t)now.tv_nsec;
        if (current_ns >= target_ns) {
            break;
        }
    }
}

//********************************************************************************
// Program the FPGA SRAM
//********************************************************************************
void ProgramSRAM(void)
{
    // ID Code = 0xE0 = 11100000 --rev--> 00000111
    SendAndGetBuffer(string("") + "0000" + "00000111" + "00" + "000" + "00000000000000000000000000000000" + "00",
                     string("") + "1100" + "00000001" + "10" + "100" + "00000000000000000000000000000001" + "10",
                     string("") + "0000" + "00000000" + "00" + "000" + "11111111111111111111111111111111" + "00"
            );

    // bufF should have 4 bytes in it
    uint32_t idCode2B = DCBAToUint32(bufF[3], bufF[2], bufF[1], bufF[0]);

    if (idCode2B != 0x41111043)
    {
        printf("JEDEC ID..");
        printf("0x%08X\n", idCode2B);
        printf("JEDEC ERROR!");
        return; 
    }

    // PRELOAD/SAMPLE = 0x1C = 00011100 --rev--> 00111000  + 26 bytes of 0xFF
    SendBuffer(string("") + "0000" + "00111000" + "00" + "000" + string(25*8, '1') + "11111111" + "00",
               string("") + "1100" + "00000001" + "10" + "100" + string(25*8, '0') + "00000001"+ "10");
    WaitNotBusy();
    if ((GetStatusReg() & REG_STATUS_FAIL) != 0) 
    {
        printf("Preload..ERROR!\n");
        return;
    }

    // ISC Enable = 0xC6 = 11000110 --rev--> 01100011
    SendBuffer(string("") + "0000" + "01100011" + "00" + "000" + "00000000" + "00",
               string("") + "1100" + "00000001" + "10" + "100" + "00000001" + "10");
    WaitNotBusy();
    if ((GetStatusReg() & REG_STATUS_ISC_EN) != REG_STATUS_ISC_EN) 
    {
        printf("Enable ISC ERROR!\n");
        return;
    }

    // ERASE_SRAM = 0x0E = 00001110 --rev--> 01110000  + Data Register = 1 
    SendBuffer(string("") + "0000" + "01110000" + "00" + "000" + "10000000" + "00",
               string("") + "1100" + "00000001" + "10" + "100" + "00000001" + "10");
    WaitNotBusy();
    if ((GetStatusReg() & REG_STATUS_FAIL) != 0) 
    {
        printf("Erase SRAM ERROR!\n");
        return;
    }
    
    // Send the bitstream!
    // LSC Bitstream Burst = 0x7A = 01111010 --rev--> 01011110 
    SendBuffer(string("") + "0000" + "01011110" + "00",
               string("") + "1100" + "00000001" + "10");

    // Get data in chunks and send it to SRAM
    const unsigned char *data = bitData.data();
    int length = bitData.size();

    printf("Programming SRAM");

    // Move state machine to SHIFT_DR 
    SendBuffer(string("") + "000",
               string("") + "100");

    bufferNum = 0;
    int i;
    for (i = 0; i < (length-1); i++)
    {
        bufferNum += MSB_ByteTo16Bits(data[i], bufE + bufferNum);
        if (bufferNum >= BUFFER_SIZE)
        {
            printf(".");
            fflush(stdout);
            write_read_data(bufE, bufferNum, bufF);
            bufferNum = 0;
        }
    }
    bufferNum += MSB_ByteTo16Bits(data[i], bufE + bufferNum);
    SetTmsOnLastBit(bufE, bufferNum);
    printf(".");
    fflush(stdout);
    write_read_data(bufE, bufferNum, bufF);

    // Move state machine to IDLE 
    SendBuffer(string("") + "00",
               string("") + "10");

    // Check configuration of SRAM was successful
    unsigned long cnf = GetStatusReg();
    if (((cnf & REG_STATUS_CNF_CHK_MASK) != 0) || (cnf == 0xFFFFFFFFFFFFFFFF))
    {
        printf("Configuration ERROR!\n");
        return;
    }

    // ISC Disable = 0x26 = 00100110 --rev--> 01100100   In-System Configuration Disable 
    SendBuffer(string("") + "0000" + "01100100" + "00",
               string("") + "1100" + "00000001" + "10");
    WaitNotBusy();
    if ((GetStatusReg() & REG_STATUS_ISC_EN) != 0) 
    {
        printf("Disable ISC ERROR!\n");
        return;
    }

    printf("Success!\n");
}

//********************************************************************************
// tdi and tms are equal length strings containing ones and zeros
// Convert these two strings into actual bytes for the tdi and tms pins and put 
// into buffer. Every even numbered byte gets tck.
//********************************************************************************
int SetBuffer(unsigned char *buf, string tdi, string tms, string rd)
{
    int len = tdi.length();

    for (int i=0; i<len; i++)
    {
        *buf = 0;
        if (tdi[i] == '1')
            *buf |= tdiPin;
        if (tms[i] == '1')
            *buf |= tmsPin;
        if (rd[i] == '1')
            *buf |= rdCmdPin;

        *(buf+1) = *buf;
        *(buf+1) |= tckPin;
        if (rd[i] == '1')
            *(buf+1) |= rdCmdPin;
        buf += 2;
    }
    return len * 2;
}

//********************************************************************************
// Open the bitstream file and read it and parse the header
//********************************************************************************
void OpenBitFile(const string &filename)
{
    int fileSize;
    std::string rawData;
    int currPos = 0;

    // Open the bit file and read into a string
    FILE *f = fopen(filename.c_str(), "rb");
    if (!f)
        throw std::runtime_error("Error: fail to open " + filename);

    fseek(f, 0, SEEK_END);
    fileSize = ftell(f);
    fseek(f, 0, SEEK_SET);

    rawData.resize(fileSize);

    fread((char *)&rawData[0], sizeof(char), fileSize, f);
    fclose(f);

    bitData.reserve(fileSize);

    // Parse header until 0xFFFFBDB3 0xFFFF

    // Comment area  
    if ((rawData[0] != 0xFF) || (rawData[1] != 0x00)) 
        throw std::runtime_error("Error: No 0xFF00 in bit file");
    currPos+=2;

    // Find preamble
    size_t endHeader = rawData.find(0xFF, currPos);
    size_t pos = rawData.find(0xB3, endHeader);
    endHeader = pos - 4; 

    // check preamble 
    uint32_t preamble = (*(uint32_t *)&rawData[endHeader + 1]);
    printf("Preamble: %08X\n", preamble);

    // Extract idcode from configuration data (area starting with 0xE2)
    unsigned char *ptr;
    pos = endHeader + 5;  // drop 16 Dummy bits and preamble
    bool found = false;
    uint32_t idCode = 0;
    while (!found && (pos < rawData.size())) 
    {
        unsigned char cmd = (unsigned char) rawData[pos++];
        switch (cmd)
        {
            case 0xFF: // bypass
                break;
            case 0x3B: // LSC_RESET_CRC
                pos += 3;
                break;
            case 0xE2: // ID
                ptr = (unsigned char*)&rawData[pos];
                idCode = (((uint32_t)ptr[3]) << 24) | (((uint32_t)ptr[4]) << 16) | (((uint32_t)ptr[5]) <<  8) | ((uint32_t)ptr[6]);
                found = true;
                break;
        }
    }

    // Remove header from raw data
    bitData.resize(rawData.size() - endHeader);
    std::move(rawData.begin() + endHeader, rawData.end(), bitData.begin());

    //printf("About to read device id\n");
    //getchar();
    // Read Device ID
    // ID Code = 0xE0 = 11100000 --rev--> 00000111
    SendAndGetBuffer(string("") + "0000" + "00000111" + "00" + "000" + "00000000000000000000000000000000" + "00",
                string("") + "1100" + "00000001" + "10" + "100" + "00000000000000000000000000000001" + "10",
                string("") + "0000" + "00000000" + "00" + "000" + "11111111111111111111111111111111" + "00");
    uint32_t t = DCBAToUint32(bufF[3], bufF[2], bufF[1], bufF[0]);

    if (t != 0x41111043)
    {
        printf("JEDEC ID..");
        printf("0x%08X (expecting 0x41111043)\n", t);
        printf("JEDEC ERROR!\n");
        return; 
    }

    int ver = idCode >> 28;
    int part = (idCode & 0x0FFFF000) >> 12;
    int manu = (idCode & 0x00000FFE) >> 1;
    printf("ID Code: 0x%08X, Manufacturer: 0x%04X, Part: 0x%04X, Ver: 0x%02X\n", idCode, manu, part, ver);
    printf("Open file: bitstream.bit\n");
    printf("JEDEC file ID code: %08X\n", idCode);
    printf("JTAG read ID code: %08X\n", t);
}

//********************************************************************************
// Wait until not busy
//********************************************************************************
bool WaitNotBusy(void)
{
    unsigned char rx;
    int timeout = 0;
    
    // Send 10 clocks    
    SendBuffer("0000000000", 
               "0000000000");
    do
    {
        // READ_BUSY_FLAG =	0xF0 = 11110000 --rev--> 00001111 
        SendAndGetBuffer(string("") + "0000" + "00001111" + "00" + "000" + "00000000" + "00",
                         string("") + "1100" + "00000001" + "10" + "100" + "00000001" + "10",
                         string("") + "0000" + "00000000" + "00" + "000" + "11111111" + "00");

        rx = bufF[0];
        if (timeout++ == 100000000)
        {
            std::cerr << "timeout" << std::endl;
            return false;
        }
    } while (rx != 0);

    return true;
}

//********************************************************************************
// Reverse the bits in a byte (i.e. 0x01010111 -> 0x11101010)
//********************************************************************************
unsigned char ReverseByte(unsigned char src)
{
    unsigned char dst = 0;
    for (int i=0; i < 8; i++) 
    {
        dst = (dst << 1) | (src & 0x01);
        src >>= 1;
    }
    return dst;
}

//******************************************************************************** 
// When writing data, the bytes must be converted to bits. Each byte is turned
// into 16 bytes where each pair of bytes is a single bit with clock low then high
// It will add this to the 'buffer'
//******************************************************************************** 
int MSB_ByteTo16Bits(unsigned char tx, unsigned char *buf)
{
    for (int j=0; j<8; j++)
    {
        *buf = 0x00;
        if (tx & 0x80)
            *buf = tdiPin;
        buf++;
        *buf = *(buf-1) | tckPin;
        buf++;
        tx <<= 1;
    }
    return 16;
}

//********************************************************************************
// Set the TMS pin on the last bit in the buffer
//********************************************************************************
void SetTmsOnLastBit(unsigned char *buf, int num)
{
    buf[num-1] |= tmsPin;
    buf[num-2] |= tmsPin;
}

//********************************************************************************
// Wait for flash to be done 
// Continually read a register, mask it and check if it equals the 'cond' (flag
// set or cleared)
// Timeout after 'timeout' reads.
//********************************************************************************
void WaitFlashStatus(unsigned char mask, unsigned char cond, uint32_t timeout)
{
    unsigned char rx;

    // Flash Read Status Register = 0x05 = 00000101
    SendBuffer(string("") + "000" + "00000101",
               string("") + "100" + "00000000");

    do
    {
        // Repeat read
        SendAndGetBuffer(string("") + "00000000",
                         string("") + "00000000",
                         string("") + "11111111");
        rx = bufF[0];

        if ((ReverseByte(rx) & mask) == cond)
            break;
    } while (timeout-- >= 2);

    // clock another byte with TMS high to get to EXIT state, then go to IDLE
    SendBuffer(string("") + "000" + "00000000" + "00",
               string("") + "100" + "00000001" + "10");
}

