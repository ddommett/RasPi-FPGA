// senddata.sv - Raspberry Pi 5 and Lattice ECP FPGA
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

//-----------------------------------------------------------------------------
// The state machine to send out packets of data. 
// Everytime it sees the 'go' signal pulse high, it blindly sends out 64 bytes
// gpio[8] (dataClock) is pulsed high when the 8-bit data is stable. The data
// is held long enough for the Pi 5 (RP1/PIO) to see the clock high, then read 
// in a byte. If the Pi 5 does not keep up, or is not ready, data WILL be lost!
//
// PACKET_SIZE can only be 64 or 128
//-----------------------------------------------------------------------------
module senddata #(
        parameter PACKET_SIZE = 128 // The number of bytes (or words) to write
    )
    (
        input clk,      // Clock
        input resetn,   // Active low reset

        input i_incPacketNumber,  // Signal to increment the packet number
        input i_go,               // The signal to start writing a packet

        output o_dataClock,        // Signal to latch data in PIO 
        output o_wr_enOut,        // Signal to latch data in fifo 
        output [23:0] o_packetNumberOut     // The packet number (used by the data generator)
    );

    // Elaboration-time discrete value check
    generate
        if ((PACKET_SIZE != 64) && (PACKET_SIZE != 128)) begin : packet_size_check
            $error("Configuration Error: fillfifo - PACKET_SIZE must be 64 or 128.");
        end
    endgenerate

typedef enum logic [2:0] {
    START,    
    CLK_HIGH, 
    PULSE_GENDATA, 
    CLK_LOW, 
    DONE 
  } type_state;

type_state state; 

reg[23:0] packetNumber; 
reg wr_en;
reg dataClock;
reg[15:0] countBytes; 
reg[7:0] pulseTimer; 

logic[2:0] nextState;
logic[23:0] nextPacketNumber;
logic nextWr_en;
logic nextDataClock;
logic[15:0] nextCountBytes; 
logic[7:0] nextPulseTimer; 

always_ff @(posedge clk) begin
    if (!resetn) begin
        state <= START;
        packetNumber <= 8'hFA;
        wr_en <= 0;
        dataClock <= 0;
        countBytes <= 16'h0000;
        pulseTimer <= 8'h00;
    end else begin
        state <= nextState;
        packetNumber <= nextPacketNumber;
        wr_en <= nextWr_en;
        dataClock <= nextDataClock;
        countBytes <= nextCountBytes;
        pulseTimer <= nextPulseTimer;
    end
end

always_comb begin
    o_packetNumberOut = packetNumber;
    o_dataClock = dataClock;
    o_wr_enOut = wr_en;

    // Default assignments
    nextState = state;
    nextPacketNumber = packetNumber;
    nextWr_en = wr_en;
    nextDataClock = dataClock;
    nextCountBytes = countBytes;
    nextPulseTimer = pulseTimer;

    if (i_incPacketNumber) begin
        nextPacketNumber = nextPacketNumber + 1;
    end

    case (state)
        START: begin
            nextCountBytes = 0;
            nextPulseTimer = 0;
            nextWr_en = 0;
            if (i_go == 1) begin
                nextState = CLK_HIGH;
            end
        end

        CLK_HIGH: begin
            nextDataClock = 1;
            if (pulseTimer > 1) begin
                nextPulseTimer = 0;
                nextState = PULSE_GENDATA;
            end else begin
                nextPulseTimer = pulseTimer + 1;
                nextState = CLK_HIGH;
            end
        end

        PULSE_GENDATA: begin
            nextWr_en = 1;
            if (countBytes >= (PACKET_SIZE-1)) begin
                nextState = DONE;
            end else begin
                nextState = CLK_LOW;
            end
        end

        CLK_LOW: begin
            nextWr_en = 0;
            nextDataClock = 0;
            if (pulseTimer > 1) begin
                nextPulseTimer = 0;
                nextCountBytes = countBytes + 1;
                nextState = CLK_HIGH;
            end else begin
                nextPulseTimer = pulseTimer + 1;
                nextState = CLK_LOW;
            end
        end

        DONE: begin
            nextWr_en = 0;
            nextDataClock = 0;
            nextState = START;
        end

        default: begin
            nextState = START;
        end

    endcase
end

endmodule
