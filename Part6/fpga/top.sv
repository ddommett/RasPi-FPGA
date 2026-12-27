// top5.sv - Raspberry Pi 5 and Lattice ECP FPGA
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

// to simulate:
//
// iverilog -g2012 -o sim.vvp aps1604m_2mb_fifo.sv aps1604m_qpi_burst128.sv aps1604m_staging_wrapper.sv aps1604m_model.v gendata8.sv fillfifo.sv go.sv synchronizer.sv heartbeat.sv top.sv sim_stubs.v sim_pio.v tb1.v
//
// vvp sim.vvp
//
// /usr/bin/gtkwave dump.vcd &
//
`timescale 10ns/10ns // 50MHz = 20ns perios for clk = 10ns per change

// An example of including a header that defines a macro 'OUTPUT_PINS'
// `include "defines.vh"

// This will generate an ERROR: Undefined wire (or similar) message for any variable
// that is used but not explicitly declared.
`default_nettype none

// Only include for yosys compilation, not for simulating with iverilog
`ifdef SYNTHESIS
    `include "my_fifo.sv"
    `include "gendata8.sv"
    `include "fillfifo.sv"
    `include "go.sv"
    `include "synchronizer.sv"
    `include "heartbeat.sv"
    `include "senddata.sv"
    `include "senddatabb.sv"
    `include "aps1604m_2mb_fifo.sv"
    `include "aps1604m_qpi_burst128.sv"
    `include "aps1604m_staging_wrapper.sv"
`endif

    localparam FIFO_DEPTH = 32768; 
    localparam FIFO_WIDTH = 8; 
    localparam PACKET_SIZE = 128; 
    localparam FIFO_ALMOST_FULL = (FIFO_DEPTH-PACKET_SIZE); 

    localparam MAIN_CLOCK = 100;  // Must be specified in MHz and be 100 or 166
    localparam GO_INTERVAL = 20;  // Must be specified in micro-seconds and be integer
    localparam LED_COUNT = 5;   // Number of LED flashes

    // When the go state machine should fire
    localparam EXPIRED = (MAIN_CLOCK == 166) ? GO_INTERVAL * MAIN_CLOCK : 
                        (MAIN_CLOCK == 100) ? GO_INTERVAL * MAIN_CLOCK : 2001; // Default fallback
    // Set the PLL for 166MHz or 100MHz
    localparam PLL_CLKOS_DIV = (MAIN_CLOCK == 166) ? 3 : 5;
    // Set the clock mhz for the psram modules
    localparam CLK_FREQ_HZ = MAIN_CLOCK * 1000000;

module top (
	input  wire        clk,
	output logic [0:0] led,
	output logic [18:0] gpio,
	input logic [23:19] gpioIN,

    output wire        psram_cen,
    output wire        psram_sclk,
    inout  wire [3:0]  psram_sio,

    output logic [6:1]  kio
);


    // Elaboration-time - check for valid clock freq
    generate
        if ((MAIN_CLOCK != 100) && (MAIN_CLOCK != 166)) begin : main_clock_check
            $error("Configuration Error: top - MAIN_CLOCK must be 100 or 166.");
        end
    endgenerate

    wire wr_full;       // 
    wire psram_init_done;       // 
    logic ext_reset_n;       // The reset gpio pin
    wire debug;
    wire rd_empty;      // From fifo, to gpio 
    wire clk250;            // A very fast clock for metastability synchronization
    wire clk250_raw;            // A very fast clock for metastability synchronization
    wire clk_100_166;       // The main clock 100MHz or 166MHz
    wire locked;            // The PLL is locked
    logic [23:0] packetNumber;  // connects fillfifo to gendata16
    wire wr_en;                 // wr_en connects fillfifo to fifo
    wire[FIFO_WIDTH-1:0] data_out;    // Connect fifo output to gpio
    wire resetn;            // Synchronized reset from gpio
    wire go;                // Connect go state machine to fillfifo
    wire gopre;             // Connect go state machine to gendata (reset genData)
                            // and to fillfifo to increment packet number
    reg rd_en;              // Output read pulse from generator
    logic pi5Read;          // Pi 5 read pulse from gpio
    wire rd_enB;            // Connect Pi5Read synchronizer to read pulse/senddatabb
    reg rd_enC;             // Used by read pulse generator in pseudo-XOR
    wire[FIFO_WIDTH-1:0] genData; // Connect gendata to fifo
    wire ledA;              // Connect heartbeat to LED[0]
    wire dataClock;         // Connect senddata dataClock to gpio
    wire frame;             // Connect senddatabb frame to gpio

    //------------------------------------------------------------------------------------------
    // Assign inputs/outputs - gpio and LEDs
    //------------------------------------------------------------------------------------------
    always @(posedge clk_100_166) begin 
        gpio[FIFO_WIDTH-1:0] <= data_out[FIFO_WIDTH-1:0];
        gpio[16] <= !rd_empty;
        gpio[17] <= go;
        gpio[18] <= wr_full;
    end

    wire gpioIN20 = gpioIN[20];
    wire gpioIN19 = gpioIN[19];

    wire [3:0] nibble2 = gpio[7:4];
    wire [3:0] nibble1 = gpio[3:0];

    always_comb begin
        kio[1] = (nibble2 == 4'hA);
        kio[4] = wr_en;
        kio[6] = (nibble1 == 4'h3);

        ext_reset_n = gpioIN20;
        pi5Read = gpioIN19;

        led[0] = ledA; 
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
			.CLKOP(clk250_raw),
			.CLKOS(clk_100_166),
			.CLKFB(clk250_raw),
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
    // Make clk250 global
    //------------------------------------------------------------------------------------------
    DCCA u_dcca_clk250 (
        .CLKI (clk250_raw),
        .CE   (1'b1),
        .CLKO (clk250)
    );

    //------------------------------------------------------------------------------------------
    // Blink an LED 
    //------------------------------------------------------------------------------------------
    heartbeat #(LED_COUNT) heartbeat_inst (
        .clk(clk_100_166),
        .o_led(ledA));

    //-----------------------------------------------------------------------------
    // The 'GO' state machine to generate a pulse every 20us (or as defined
    // above)
    //-----------------------------------------------------------------------------
    go #(EXPIRED) go_inst (
        .clk(clk_100_166), .resetn(resetn), .psram_init_done(psram_init_done),
        .o_pre(gopre), .o_go(go));

    //------------------------------------------------------------------------------------------
    // The PSRAM FIFO (2MB)
    //------------------------------------------------------------------------------------------
    aps1604m_2mb_fifo #(.CLK_FREQ_HZ (CLK_FREQ_HZ)) psram (
        .clk             (clk_100_166),
        .rst_n           (resetn),
        .fifo_flush      (1'b0),
        .wr_en           (wr_en),
        .wr_data         (genData[FIFO_WIDTH-1:0]),
        .wr_full         (wr_full),
        .rd_en           (rd_en),
        .rd_data         (data_out[FIFO_WIDTH-1:0]),
        .rd_empty        (rd_empty),
        .psram_init_done (psram_init_done),
        .ce_n            (psram_cen),
        .sck             (psram_sclk),
        .sio             (psram_sio)
    );

    //-----------------------------------------------------------------------------
    // fillfifo is a state machine to clock a packet of bytes (or words) into the 
    // fifo everytime the go signal goes high, (unless the almost_full signal is 
    // high).
    //-----------------------------------------------------------------------------
    fillfifo #(PACKET_SIZE) fillfifo_inst (
        .clk(clk_100_166), .resetn(resetn),
        .i_incPacketNumber(gopre), .i_almost_full(wr_full), .i_go(go),
        .o_wr_enOut(wr_en), .o_packetNumberOut(packetNumber));

    //-----------------------------------------------------------------------------
    // Generate a pulse on rising edge of pi5Read
    // This is the rd_en pulse to clock out a byte on the FIFO
    // The external signals like the read strobe from the Pi 5 
    // are clocked at a higher MHz - 250MHz
    //-----------------------------------------------------------------------------
    synchronizer #(0) syncPi5Read (clk250, resetn, pi5Read, rd_enB);

    always @ (posedge clk_100_166) 
    begin
        if (!resetn) begin
            rd_enC <= 0;
            rd_en <= 0;
        end else begin
            rd_enC <= rd_enB;
            rd_en <= (!rd_enC & rd_enB);
        end
    end

    //-----------------------------------------------------------------------------
    // Generate 16-bit data to write to the FIFO - it is synchronized to the 
    // Write state machine. (It is reset during GO_PRE every cycle.)
    //-----------------------------------------------------------------------------
    gendata8 #(FIFO_WIDTH) gendata16_instance (
        .clk(clk_100_166), .resetn(resetn && (!gopre)), 
        .i_packetNumber(packetNumber), .i_wr_en(wr_en), 
        .o_genDataOut(genData[FIFO_WIDTH-1:0]));

    //------------------------------------------------------------------------------------------
    // Reset - go through metastability flip flops
    //------------------------------------------------------------------------------------------
    synchronizer #(0) syncReset (clk250, 1'b1, ext_reset_n, resetn);

endmodule
