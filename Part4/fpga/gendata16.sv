// gendata16.sv - Raspberry Pi 5 and Lattice ECP FPGA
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
//      0xA5, packetNumber[23:16]
//      packetNumber[15:8], packetNumber[7:0]
//      0x01, 0x02
//      0x03, 0x04
//      ...
//      0x7A, 0x7B
//
//-----------------------------------------------------------------------------
module gendata16 #(
    parameter FIFO_WIDTH       = 16      ,        // Data width
    )

    (
        input                   clk         ,        // Clock
        input                   resetn      ,        // Active-low Synchronous Reset

        input [23:0]            i_packetNumber,        
        input                   i_wr_en       ,        // Write Enable

        output logic [15:0]     o_genDataOut            // Generated data
    );

    // Elaboration-time discrete value check
    generate
        if (FIFO_WIDTH != 16) begin : packet_size_check
            $error("Configuration Error: gendata16 - FIFO_WIDTH must be 16.");
        end
    endgenerate

typedef enum logic [1:0] {
    START,    
    HEADER,
    PACKET,
    DONE
  } type_state;

type_state state; 
reg[15:0] packetData; 
reg[15:0] genData; 

logic[1:0] nextState;
logic[15:0] nextPacketData;
logic[15:0] nextGenData;

always_ff @(posedge clk) begin
    if (!resetn) begin
        state <= START;
        //packetData <= 16'h0001;
        packetData <= 16'h0102;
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
            //nextPacketData = 16'h0001;
            nextPacketData = 16'h0102;
            if (i_wr_en) begin
                nextState = HEADER;
            end
            nextGenData[15:0] = {i_packetNumber[23:16], 8'hA5};
        end

        HEADER: begin
            if (i_wr_en) begin
                nextState = PACKET;
            end 
            nextGenData[15:0] = {i_packetNumber[7:0], i_packetNumber[15:8]};
        end

        PACKET: begin
            if (i_wr_en) begin
                nextPacketData = packetData + 16'h0202;
            end 
            nextGenData[15:0] = {packetData[7:0], packetData[15:8]};
        end

        DONE: begin
            nextState = START;
            nextGenData[15:0] = 16'h0404;
        end


        default: 
            nextState = START;
    endcase
end

endmodule
