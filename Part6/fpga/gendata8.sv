// gendata8.sv - Raspberry Pi 5 and Lattice ECP FPGA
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
// The data generator state machine
//
// It generates a sequence of 16-bit words:
//      0xA5, 
//      packetNumber[23:16],
//      packetNumber[15:8], 
//      packetNumber[7:0],
//      0x01, 
//      0x02,
//      ...
//      0x7A, 
//      0x7B
//
//-----------------------------------------------------------------------------
module gendata8 #(
    parameter FIFO_WIDTH       = 8              // Data width
    )

    (
        input                   clk         ,        // Clock
        input                   resetn      ,        // Active-low Synchronous Reset

        input [23:0]            i_packetNumber,        
        input                   i_wr_en       ,        // Write Enable

        output logic [FIFO_WIDTH-1:0]      o_genDataOut            // Generated data
    );

    // Elaboration-time discrete value check
    generate
        if (FIFO_WIDTH != 8) begin : packet_size_check
            $error("Configuration Error: gendata8 - FIFO_WIDTH must be 8.");
        end
    endgenerate

typedef enum logic [2:0] {
    START,    
    HEADER1,
    HEADER2,
    HEADER3,
    PACKET,
    DONE
  } type_state;

type_state state; 
reg[15:0] packetData; 
reg[FIFO_WIDTH-1:0] genData; 

//logic[2:0] nextState;
type_state nextState;
logic[15:0] nextPacketData;
logic[FIFO_WIDTH-1:0] nextGenData;

wire [7:0] packetMSB = i_packetNumber[23:16];
wire [7:0] packetMID = i_packetNumber[15:8];
wire [7:0] packetLSB = i_packetNumber[7:0];
wire [7:0] packetByte = packetData[7:0];

always_ff @(posedge clk) begin
    if (!resetn) begin
        state <= START;
        packetData <= 16'h0001;
        genData <= 0;
    end else begin
        state <= nextState;
        packetData <= nextPacketData;
        genData <= nextGenData;
    end
end

always_comb begin
    o_genDataOut = genData;

    // Default assignments
    nextState = state;
    nextPacketData = packetData;
    nextGenData = genData;

    case (state)
        START: begin
            nextPacketData = 16'h0001;
            if (i_wr_en) begin
                nextState = HEADER1;
            end
            nextGenData[FIFO_WIDTH-1:0] = 8'hA5;
        end

        HEADER1: begin
            if (i_wr_en) begin
                nextState = HEADER2;
            end
            //nextGenData[FIFO_WIDTH-1:0] = i_packetNumber[23:16];
            nextGenData[FIFO_WIDTH-1:0] = packetMSB;
        end

        HEADER2: begin
            if (i_wr_en) begin
                nextState = HEADER3;
            end
            nextGenData[FIFO_WIDTH-1:0] = packetMID;
        end

        HEADER3: begin
            if (i_wr_en) begin
                nextState = PACKET;
            end
            nextGenData[FIFO_WIDTH-1:0] = packetLSB;
        end

        PACKET: begin
            if (i_wr_en) begin
                nextPacketData = packetData + 1;
            end 
            nextGenData[FIFO_WIDTH-1:0] = packetByte;
        end

        DONE: begin
            nextState = START;
        end


        default: 
            nextState = START;
    endcase
end

endmodule
