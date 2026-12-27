// heartbeat.sv - Raspberry Pi 5 and Lattice ECP FPGA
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
// Flash a LED a number of times
// Works well enough for a clock from 100MHz to 166MHz to be viewable
//-----------------------------------------------------------------------------
module heartbeat #(
        parameter LED_COUNT = 1     // The number of flashes
    )
    (
        input clk,      // Clock

        output logic o_led    // The flashing LED
    );

typedef enum logic [2:0] {
    START,    
    ON, 
    TURNOFF, 
    OFF, 
    TURNON,
    PAUSE 
  } type_state;

type_state state; 
reg [28:0] ledCounter;
reg[7:0] count;
reg ledA;

type_state nextState;
logic [28:0] nextLedCounter;
logic [7:0] nextCount;
logic nextLedA;
wire ledCounter25 = ledCounter[25];
wire ledCounter27 = ledCounter[27];

always_ff @(posedge clk) begin
    state <= nextState;
    ledCounter <= nextLedCounter;
    count <= nextCount;
    ledA <= nextLedA;
end

always_comb begin
    // Outputs
    o_led = ledA;

    // Default assignments
    nextState = state;
    nextLedCounter = ledCounter;
    nextLedA = ledA;
    nextCount = count;

    case (state)
        START: begin
            nextLedCounter = 0;
            nextCount = 0;
            nextState = ON;
        end

        ON: begin
            nextLedA = 1'b1;
            nextLedCounter = ledCounter + 1;
            if (ledCounter25) begin
                nextState = TURNOFF;
            end
        end

        TURNOFF: begin
            nextLedCounter = 0;
            nextCount = count + 1;
            nextLedA = 1'b0;
            if (count >= (LED_COUNT-1)) begin
                nextState = PAUSE;
            end else begin
                nextState = OFF;
            end
        end

        OFF: begin
            nextLedA = 1'b0;
            nextLedCounter = ledCounter + 1;
            if (ledCounter25) begin 
                nextState = TURNON;
            end
        end

        TURNON: begin
            nextLedCounter = 0;
            nextState = ON;
        end

        PAUSE: begin
            nextLedCounter = ledCounter + 1;
            if (ledCounter27) begin 
                nextState = START;
            end
        end

        default: begin
            nextState = START;
        end

    endcase
end

endmodule
