// synchronizer.sv - Raspberry Pi 5 and Lattice ECP FPGA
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
// Define the 2-stage synchronizer for external signals 
//-----------------------------------------------------------------------------
module synchronizer #(parameter WIDTH=3) (
    input clk, input rst_n, input [WIDTH:0] d_in, 
    output reg [WIDTH:0] d_out);

reg [WIDTH:0] q1;

always@(posedge clk) begin
    if(!rst_n) begin
        q1 <= 0;
        d_out <= 0;
    end else begin
        q1 <= d_in;
        d_out <= q1;
    end
end

endmodule
