// go.sv - Raspberry Pi 5 and Lattice ECP FPGA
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
// Generate a 'go' pulse 
// Generates a pulse 'o_pre' when in the PRE state to be used to prepare the
// rest of the system for handling a packet.
// For example, to pulse every 20us with a 100MHz clock, 
//      pass in EXPIRED = 2000
//-----------------------------------------------------------------------------
module go #(
    parameter EXPIRED = 2000 // The number of clock cycles between go pulses
    )
    (
        input clk,      // Clock
        input resetn,   // Active low reset
        input psram_init_done,   // High after the 150us PSRAM init

        output logic o_pre,   // Go state machine is in PRE state
        output logic o_go     // Go signal
    );

typedef enum logic [2:0] {
    START,
    COUNTING,
    PULSE,
    DONE,
    PRE,
    PREWAIT
  } type_state;

type_state state; 

//reg[2:0] state;
reg[16:0] counter50k; 
reg go;

type_state nextStateGo;
logic [16:0] nextCounter50k; 
logic nextGo;

always_ff @ (posedge clk) 
begin
    if (!resetn) begin
        counter50k <= 0;
        go <= 1'b0;
        state <= START;
    end else begin
        counter50k <= nextCounter50k;
        go <= nextGo;
        state <= nextStateGo;
    end
end

always_comb begin
    // Outputs
    o_go = go;
    o_pre = (state == PRE);

    // Default assignments
    nextCounter50k = counter50k;
    nextGo = go;
    nextStateGo = state;

    case (state)
        START: begin
            nextGo = 1'b0;
            nextCounter50k = 0;
            if (psram_init_done) begin
                nextStateGo = COUNTING;
            end 
        end

        COUNTING: begin
            nextCounter50k = counter50k + 1;
            if (counter50k >= EXPIRED) begin // Time for go pulse 
                nextStateGo = PRE; 
            end else begin
                nextStateGo = COUNTING;
            end
        end

        PRE: begin                  // Signal other state machines time to init
            nextStateGo = PREWAIT; 
        end 

        PREWAIT: begin              // Give other state machines time to init
            nextCounter50k = counter50k + 1;
            if (counter50k >= (EXPIRED + 10)) begin 
                nextStateGo = PULSE; 
            end
        end 

        PULSE: begin
            nextGo = 1'b1;
            nextStateGo = DONE; 
        end 

        DONE: begin  
            nextGo = 1'b0;
            nextStateGo = START; 
        end 

        default: begin
            nextStateGo = START; 
        end

    endcase
end

    // ---------------------------------------------------------------------
    // Simulation-Only ASCII State Decoder for GTKWave
    // ---------------------------------------------------------------------
    // synthesis translate_off
    reg [127:0] state_ascii; // 16 ASCII characters (16 * 8 bits = 128 bits)

    always @(*) begin
        case (state)
            START:      state_ascii = "START";
            COUNTING:    state_ascii = "COUNTING";
            PRE:   state_ascii = "PRE";
            PREWAIT:    state_ascii = "PREWAIT";
            PULSE: state_ascii = "PULSE";
            DONE:         state_ascii = "DONE";
            default:         state_ascii = "UNKNOWN";
        endcase
    end
    // synthesis translate_on
endmodule
