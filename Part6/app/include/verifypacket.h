// verifypacket.h - Raspberry Pi 5 and Lattice ECP FPGA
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

#ifndef VERIFYPACKET_H
#define VERIFYPACKET_H

class Verify
{
    private:
        enum State 
        {
            START_LOOKING_FOR_A5,
            START_GET_B0,         
            START_GET_B1,        
            START_GET_B2,       
            START_GET_NUM,     
            START_HANDLE_BUFFERNUM,
            GOOD_LOOKING_FOR_A5,  
            GOOD_GET_B0,         
            GOOD_GET_B1,        
            GOOD_GET_B2,       
            GOOD_GET_NUM,     
            GOOD_HANDLE_BUFFERNUM,
            BAD_LOOKING_FOR_A5,  
            BAD_GET_B0,         
            BAD_GET_B1,        
            BAD_GET_B2,       
            BAD_GET_NUM,     
            BAD_HANDLE_BUFFERNUM
        };

    private:
        int state;                  // The state machine for processing buffers
        unsigned char b0, b1, b2;   // Hold the 3 bytes for the buffer number
        unsigned char nextNum;      // The next byte to expect in the buffer
        int bufferNum;              // The current buffer number
        int lastBufferNum;          // The previously read buffer number
        int startGoodPackets;       // The buffer number of the 1st good packet in a sequence
        int startPackets;           // The buffer number of the 1st packet in a sequence
        int endGoodPackets;         // The buffer number of the last good packet in a sequence
        int needStartGoodPackets;   // Whether we need to reset the next start of good packets
        int lookingForFirstInBlock; // Looking for the first buffer number in a buffer
        int veryFirstBufferNum;     // Holds the very first buffer number we read
        int veryLastGoodBufferNum;  // Holds the very last good buffer number we have read
        long goodPackets;           // Count of the good packets we have read
        long totalPackets;          // The total packets that have been sent by the FPGA
        int totalPacketsShouldBe;   // The total packets which we *should* have received (if none were lost)
        long rolloverCount;         // Track how many times we've passed 0xFFFFFF
        long callNumber;  

        FILE *fp;                   // The file to write results out to
                                
    public:
        Verify(void);
        ~Verify(void);
        int VerifyInit(void);
        void VerifyCleanup(int hours, int minutes, float seconds);
        void VerifyPacket(unsigned char *ptr, int totalCount, int sz);
        long VerifyGetGoodPackets(void);
        long VerifyGetTotalPackets(void);
        int VerifyGetTotalPacketsShouldBe(void);
};

#endif
