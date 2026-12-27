// senddatabb.sv - Raspberry Pi 5 and Lattice ECP FPGA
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
// Everytime it sees the 'go' signal pulse high, it sends out 128 bytes of
// data. It relies on a 'read enable' clock from the Pi 5 to clock out each
// byte. Therefore, it will only go as fast as the Pi 5 can go. If it is in
// the middle of sending data when the next go signal occurs, data will be
// lost.
//
// PACKET_SIZE can only be 64 or 128
//-----------------------------------------------------------------------------
module senddatabb #(
        parameter PACKET_SIZE = 128 // The number of bytes (or words) to write
    )
    (
        input clk,      // Clock
        input resetn,   // Active low reset

        input i_incPacketNumber,  // Signal to increment the packet number
        input i_go,               // The signal to start writing a packet
        input i_rd_en,            // The read clock from the Pi

        output o_frame,           // The frame signal saying data is available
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
    PULSE_GENDATA, 
    WAIT_CLK_HIGH,
    WAIT_CLK_LOW,
    FRAME_HIGH,
    DONE 
  } type_state;

type_state state; 

reg[23:0] packetNumber; 
reg wr_en;
reg dataClock;
reg[15:0] countBytes; 
reg[7:0] pulseTimer; 
reg frame;

logic[2:0] nextState;
logic[23:0] nextPacketNumber;
logic nextWr_en;
logic nextDataClock;
logic[15:0] nextCountBytes; 
logic[7:0] nextPulseTimer; 
logic nextFrame;

always_ff @(posedge clk) begin
    if (!resetn) begin
        state <= START;
        packetNumber <= 8'h00;
        wr_en <= 0;
        dataClock <= 0;
        countBytes <= 16'h0000;
        pulseTimer <= 8'h00;
        frame <= 0;
    end else begin
        state <= nextState;
        packetNumber <= nextPacketNumber;
        wr_en <= nextWr_en;
        dataClock <= nextDataClock;
        countBytes <= nextCountBytes;
        pulseTimer <= nextPulseTimer;
        frame <= nextFrame;
    end
end

always_comb begin
    o_packetNumberOut = packetNumber;
    o_dataClock = dataClock;
    o_wr_enOut = wr_en;
    o_frame = frame;

    // Default assignments
    nextState = state;
    nextPacketNumber = packetNumber;
    nextWr_en = wr_en;
    nextDataClock = dataClock;
    nextCountBytes = countBytes;
    nextPulseTimer = pulseTimer;
    nextFrame = frame;

    if (i_incPacketNumber) begin
        nextPacketNumber = nextPacketNumber + 1;
    end

    case (state)
        START: begin
            nextCountBytes = 0;
            nextPulseTimer = 0;
            nextWr_en = 0;
            if (i_go == 1) begin
                nextState = FRAME_HIGH;
            end
        end

        // Send the frame signal high to signal we have data ready to read
        FRAME_HIGH: begin
            nextFrame = 1;
            nextState = WAIT_CLK_HIGH;
        end

        // Wait for the Pi to signal it has read the byte
        WAIT_CLK_HIGH: begin
            nextWr_en = 0;
            if (i_rd_en) begin
                nextState = PULSE_GENDATA;
            end
        end

        // Change to the next byte
        PULSE_GENDATA: begin
            nextWr_en = 1;
            nextCountBytes = countBytes + 1;
            if (countBytes >= (PACKET_SIZE-1)) begin
                nextState = DONE;
            end else begin
                nextState = WAIT_CLK_LOW;
            end
        end

        // Wait until the clock from the Pi 5 has reset
        WAIT_CLK_LOW: begin
            nextWr_en = 0;
            if (!i_rd_en) begin
                nextState = WAIT_CLK_HIGH;
            end
        end

        DONE: begin
            nextWr_en = 0;
            nextDataClock = 0;
            nextFrame = 0;
            nextState = START;
        end

        default: begin
            nextState = START;
        end

    endcase
end

endmodule
