// my_fifo.sv - Raspberry Pi 5 and Lattice ECP FPGA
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

module my_fifo #(
    parameter DATA_W = 4,        // Data width
    parameter DEPTH  = 8,        // Depth of FIFO                   
    parameter UPP_TH = 4,        // Upper threshold to generate Almost-full
    parameter LOW_TH = 2               // Lower threshold to generate Almost-empty
    )

    (
        input                   clk,        // Clock
        input                   rstn,        // Active-low Synchronous Reset

        input                   i_wren,        // Write Enable
        input  [DATA_W - 1 : 0] i_wrdata,        // Write-data
        input                   i_rden,        // Read Enable

        output                  o_alm_full,        // Almost-full signal
        output                  o_full,        // Full signal
        output [DATA_W - 1 : 0] o_rddata,        // Read-data
        output                  o_alm_empty,        // Almost-empty signal
        output                  o_empty,              // Empty signal
        output                  o_debug              
    );


//-----------------------------------------------------------------------------
// Internal Registers/Signals
//-----------------------------------------------------------------------------
logic [DATA_W - 1        : 0] data_rg [DEPTH];        // Data array
logic [$clog2(DEPTH) - 1 : 0] wrptr_rg;        // Write pointer
logic [$clog2(DEPTH) - 1 : 0] rdptr_rg;        // Read pointer
logic [$clog2(DEPTH)     : 0] dcount_rg;        // Data counter
      
logic wren_s;        // Write Enable signal generated iff FIFO is not full
logic rden_s;        // Read Enable signal generated iff FIFO is not empty
logic full_s;        // Full signal
logic empty_s;        // Empty signal

//-----------------------------------------------------------------------------
// Synchronous logic to write to and read from FIFO
//-----------------------------------------------------------------------------
always @ (posedge clk) begin

   if (!rstn) begin     
      wrptr_rg  <= 0;
      rdptr_rg  <= 0;      
      dcount_rg <= 0;
   end else begin
      
      // FIFO write logic 
      if (wren_s) begin                          
         data_rg [wrptr_rg] <= i_wrdata;        // Data written to FIFO
         if (wrptr_rg == DEPTH - 1) begin
            wrptr_rg <= 0;        // Reset write pointer  
         end else begin
            wrptr_rg <= wrptr_rg + 1;        // Increment write pointer            
         end
      end

      // FIFO read logic 
      if (rden_s) begin         
         if (rdptr_rg == DEPTH - 1) begin
            rdptr_rg <= 0;        // Reset read pointer
         end else begin
            rdptr_rg <= rdptr_rg + 1;        // Increment read pointer            
         end
      end

      // FIFO data counter update logic
      if (wren_s && !rden_s) begin               // Write operation
         dcount_rg <= dcount_rg + 1;
      end else if (!wren_s && rden_s) begin          // Read operation
         dcount_rg <= dcount_rg - 1;         
      end

   end

end


//-----------------------------------------------------------------------------
// Continuous Assignments
//-----------------------------------------------------------------------------

// Full and Empty internal
assign full_s      = (dcount_rg == DEPTH) ? 1'b1 : 0;
assign empty_s     = (dcount_rg == 0    ) ? 1'b1 : 0;

// Write and Read Enables internal
assign wren_s      = i_wren & !full_s;  
assign rden_s      = i_rden & !empty_s;

// Full and Empty to output
assign o_full      = full_s;
assign o_empty     = empty_s;

// Almost-full and Almost Empty to output
assign o_alm_full  = (dcount_rg > UPP_TH) ? 1'b1 : 0;
assign o_alm_empty = (dcount_rg < LOW_TH) ? 1'b1 : 0;

// Read-data to output
assign o_rddata    = data_rg [rdptr_rg];   

assign o_debug = (data_rg[0] == 8'b00100000) ? 1'b1 : 0;

endmodule
