`timescale 1ns / 1ps

module EHXPLLL #(
    // Add all missing ECP5 PLL parameters reported by Icarus Verilog
    parameter CLKI_DIV         = 1,
    parameter CLKFB_DIV        = 1,
    parameter CLKOP_DIV        = 8,
    parameter CLKOS_DIV        = 8,
    parameter CLKOP_ENABLE     = "ENABLED",
    parameter CLKOS_ENABLE     = "DISABLED",
    parameter CLKOP_CPHASE     = 0,
    parameter CLKOS_CPHASE     = 0,
    parameter CLKOP_FPHASE     = 0,
    parameter CLKOS_FPHASE     = 0,
    parameter FEEDBK_PATH      = "CLKOP",
    parameter OUTDIVIDER_MUXA  = "DIVA",
    parameter OUTDIVIDER_MUXB  = "DIVB",
    parameter OUTDIVIDER_MUXC  = "DIVC",
    parameter OUTDIVIDER_MUXD  = "DIVD",
    parameter STDBY_ENABLE     = "DISABLED",
    parameter DPHASE_SOURCE    = "DISABLED",
    parameter PLLRST_ENA       = "DISABLED",
    parameter INTFB_WAKE       = "DISABLED"
)(
    input  wire CLKI,
    input  wire CLKFB,
    input  wire RST,
    output reg  LOCK,
    output wire CLKOP,
    output wire CLKOS,
    output wire REFCLK,
    input wire STDBY,
    input wire CLKINTFB,
    input wire PHASESEL0,
    input wire PHASESEL1,
    input wire 	PHASEDIR,
    input wire PHASESTEP,
    input wire PHASELOADREG,
    input wire PLLWAKESYNC,
    input wire ENCLKOP
);

    reg sim_clk = 1'b0;
    always #5 sim_clk = ~sim_clk;

    assign CLKOP = sim_clk;
    assign CLKOS = sim_clk;
    assign REFCLK = CLKI;

    initial begin
        LOCK = 1'b0;
        #100 LOCK = 1'b1;
    end

endmodule

module DCCA (
    input  wire CLKI,
    input  wire CE,
    output wire CLKO
);
    reg ce_latched;

    always @(CLKI or CE) begin
        if (!CLKI) begin
            ce_latched <= CE;
        end
    end

    assign CLKO = CLKI & ce_latched;
endmodule
