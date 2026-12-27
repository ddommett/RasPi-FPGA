`timescale 1ns / 1ps

module sim_pio (
    input  wire       not_empty,
    input  wire [7:0] data,
    input  wire       rst_n,
    output reg        rd_en        = 1'b0,
    output reg  [7:0] latched_data = 8'd0,
    output reg reset_n
);

    // Internal 200 MHz clock (5.0 ns period -> toggle every 2.5 ns)
    reg clk = 1'b0;
    always #2.5 clk = ~clk;

    localparam [1:0] ST_WAIT = 2'd0,
                     ST_HIGH = 2'd1,
                     ST_LOW  = 2'd2;

    reg [1:0] state = ST_WAIT;
    reg [2:0] cnt   = 3'd0;

    reg [7:0] rd_acc = 7'd0;
    // Reader process
//    always @(posedge clk) begin
//            if (rd_acc >= 120) begin
//                reset_n       <= 1'b1; // Reset
//            end else begin
//                rd_acc <= rd_acc + 1;
//            end
//    end
    always @(posedge clk) begin
        if (!rst_n) begin
            reset_n       <= 1'b0;
        end else begin
            if (rd_acc >= 120) begin
                reset_n       <= 1'b1; // Reset
            end else begin
                rd_acc <= rd_acc + 1;
            end

        end
    end

    always @(posedge clk) begin
        case (state)
            ST_WAIT: begin
                rd_en <= 1'b0;
                cnt   <= 3'd0;
                if (not_empty) begin
                    rd_en        <= 1'b1;
                    latched_data <= data; // Latch 8-bit data as rd_en goes high
                    cnt          <= 3'd0;
                    state        <= ST_HIGH;
                end
            end

            ST_HIGH: begin
                // Holds rd_en = 1 for 8 clock cycles total (cnt = 0..7)
                if (cnt == 3'd7) begin
                    rd_en <= 1'b0;
                    cnt   <= 3'd0;
                    state <= ST_LOW;
                end else begin
                    rd_en <= 1'b1;
                    cnt   <= cnt + 3'd1;
                end
            end

            ST_LOW: begin
                // Holds rd_en = 0 for 7 clock cycles total (cnt = 0..6)
                rd_en <= 1'b0;
                if (cnt == 3'd6) begin
                    cnt   <= 3'd0;
                    state <= ST_WAIT;
                end else begin
                    cnt <= cnt + 3'd1;
                end
            end

            default: begin
                rd_en <= 1'b0;
                cnt   <= 3'd0;
                state <= ST_WAIT;
            end
        endcase
    end

endmodule
