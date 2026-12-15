// top.sv - Raspberry Pi 5 and Lattice ECP FPGA (PiGA3)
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

`timescale 10ns/10ns // 50MHz = 20ns perios for clk = 10ns per change

// An example of including a header that defines a macro 'OUTPUT_PINS'
// `include "defines.vh"

// This will generate an ERROR: Undefined wire (or similar) message for any variable
// that is used but not explicitly declared.
`default_nettype none

`include "heartbeat.sv"

    localparam MAIN_CLOCK = 100;  // Must be specified in MHz and be 100 or 166
    localparam LED_COUNT = 3;   // Number of LED flashes

    // Set the PLL for 166MHz or 100MHz
    localparam PLL_CLKOS_DIV = (MAIN_CLOCK == 166) ? 3 : 5;

module top (
	input  wire        clk,
	output logic [0:0] led,
	input logic [18:0] gpio,
	input logic [23:19] gpioIN
);
    // Elaboration-time - check for valid clock freq
    generate
        if ((MAIN_CLOCK != 100) && (MAIN_CLOCK != 166)) begin : main_clock_check
            $error("Configuration Error: top - MAIN_CLOCK must be 100 or 166.");
        end
    endgenerate

    wire clk_100_166;
    wire clk250;
    wire locked;
    wire ledA;              // Connect heartbeat to LED[0]

    //------------------------------------------------------------------------------------------
    // Assign inputs/outputs - gpio and LEDs
    //------------------------------------------------------------------------------------------
    always @(posedge clk_100_166) begin 
    end

    always_comb begin
        led = {ledA}; 
    end

    //------------------------------------------------------------------------------------------
    // Generate main 166MHz clock (clk_100_166)
    // Generate unused clock (clk250) (250MHz)
    //------------------------------------------------------------------------------------------
	(* FREQUENCY_PIN_CLKI="50" *)
	(* FREQUENCY_PIN_CLKOP="250" *)
	(* FREQUENCY_PIN_CLKOS="100" *)
	(* ICP_CURRENT="12" *) (* LPF_RESISTOR="8" *) (* MFG_ENABLE_FILTEROPAMP="1" *) (* MFG_GMCREF_SEL="2" *)
    // On ECP5, VCO must be between 400MHz and 800MHz
    //      f = CLKI / CLKI_DIV
    //      VCO = f * CLKFB_DIV * CLKOP_DIV
    //      CLKOP = VCO / CLKOP_DIV
    //      CLKOS = VCO / CLKOS_DIV
    // eg @ 50MHz,
    //      f = 50 / 12 = 4.1666666667MHz
    //      VCO = 4.1666666667 * 60 * 2 = 500MHz
    //      CLKOP = 500 / 2 = 250MHz
    //      CLKOS = 500 / 5 = 100MHz
    // eg @ 50MHz,
    //      f = 50 / 12 = 4.1666666667MHz
    //      VCO = 4.1666666667 * 60 * 2 = 500MHz
    //      CLKOP = 500 / 2 = 250MHz
    //      CLKOS = 500 / 3 = 166MHz
	EHXPLLL #(
		.PLLRST_ENA("DISABLED"),
		.INTFB_WAKE("DISABLED"),
		.STDBY_ENABLE("DISABLED"),
		.DPHASE_SOURCE("DISABLED"),
		.OUTDIVIDER_MUXA("DIVA"),
		.OUTDIVIDER_MUXB("DIVB"),
		.OUTDIVIDER_MUXC("DIVC"),
		.OUTDIVIDER_MUXD("DIVD"),
		.CLKI_DIV(12),
		.CLKOP_ENABLE("ENABLED"), // This overrides the ENCLKOP below
		.CLKOP_DIV(2),
		.CLKOP_CPHASE(0),
		.CLKOP_FPHASE(0),
		.CLKOS_ENABLE("ENABLED"),
		.CLKOS_DIV(PLL_CLKOS_DIV), // 100MHz or 166MHz
		.CLKOS_CPHASE(0),
		.CLKOS_FPHASE(0),
		.FEEDBK_PATH("CLKOP"),
		.CLKFB_DIV(60)
		) pll_i (
			.RST(1'b0),
			.STDBY(1'b0),
			.CLKI(clk),
			.CLKOP(clk250),
			.CLKOS(clk_100_166),
			.CLKFB(clk250),
			.CLKINTFB(),
			.PHASESEL0(1'b0),
			.PHASESEL1(1'b0),
			.PHASEDIR(1'b1),
			.PHASESTEP(1'b1),
			.PHASELOADREG(1'b1),
			.PLLWAKESYNC(1'b0),
			.ENCLKOP(1'b0),
			.LOCK(locked)
		);

    //------------------------------------------------------------------------------------------
    // Blink an LED 
    //------------------------------------------------------------------------------------------
    heartbeat #(LED_COUNT) heartbeat_inst (
        .clk(clk_100_166),
        .o_led(ledA));

endmodule
