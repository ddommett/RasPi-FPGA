// fillfifo.sv - Raspberry Pi 5 and Lattice ECP FPGA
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
// The state machine to fill the FIFO
// Everytime it sees the 'go' signal pulse high, it writes 64 bytes into the
// FIFO (as long as the FIFO is not 'almost' full - if the 'almost full' flag
// is set, then it means the CPU is not keeping up with reading data out and
// therefore data will be lost!
//
// PACKET_SIZE can only be 64 or 128
//-----------------------------------------------------------------------------
module fillfifo #(
        parameter PACKET_SIZE = 128 // The number of bytes (or words) to write
    )
    (
        input clk,      // Clock
        input resetn,   // Active low reset

        input i_incPacketNumber,  // Signal to increment the packet number
        input i_almost_full,      // The FIFO is almost full - stop filling
        input i_go,               // The signal to start writing a packet

        output logic o_wr_enOut,        // Signal to latch data in fifo 
        output logic [23:0] o_packetNumberOut     // The packet number (used by the data generator)
    );

    // Elaboration-time discrete value check
    generate
        if ((PACKET_SIZE != 64) && (PACKET_SIZE != 128)) begin : packet_size_check
            $error("Configuration Error: fillfifo - PACKET_SIZE must be 64 or 128.");
        end
    endgenerate

typedef enum logic [2:0] {
    START,    
    WRITE, 
    WRITE2, 
    WRITE3, 
    WRITE4 
  } type_state;

type_state state; 

reg[23:0] packetNumber; 
reg wr_en;
reg[15:0] countBytes; 

type_state nextState;
logic[23:0] nextPacketNumber;
logic nextWr_en;
logic[15:0] nextCountBytes; 

always_ff @(posedge clk) begin
    if (!resetn) begin
        state <= START;
        packetNumber <= 8'hFA;
        wr_en <= 0;
        countBytes <= 16'h0000;
    end else begin
        state <= nextState;
        packetNumber <= nextPacketNumber;
        wr_en <= nextWr_en;
        countBytes <= nextCountBytes;
    end
end

always_comb begin
    o_packetNumberOut = packetNumber;
    o_wr_enOut = wr_en;

    // Default assignments
    nextState = state;
    nextPacketNumber = packetNumber;
    nextWr_en = wr_en;
    nextCountBytes = countBytes;

    if (i_incPacketNumber) begin
        nextPacketNumber = nextPacketNumber + 1;
    end

    case (state)
        START: begin
            nextCountBytes = 16'h0000;
            nextWr_en = 0;
            if ((!i_almost_full) && (i_go == 1)) begin
                nextState = WRITE;
            end else begin
                nextState = START;
            end
        end

        WRITE: begin
            nextWr_en = 1;
            nextState = WRITE2;
        end

        WRITE2: begin
            nextWr_en = 0;
            nextCountBytes = countBytes + 16'h0001;
            if (countBytes >= (PACKET_SIZE-1)) begin
                nextState = START;
            end else begin
                nextState = WRITE3;
            end
        end

        WRITE3: begin
            nextWr_en = 0;
            nextState = WRITE4;
        end

        WRITE4: begin
            nextWr_en = 0;
            nextState = WRITE;
        end

        default: begin
            nextWr_en = 0;
            nextState = START;
        end

    endcase
end

endmodule
