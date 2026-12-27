`timescale 1ns / 1ps

module aps1604m_model (
    input  wire       ce_n,
    input  wire       sck,
    inout  wire [3:0] sio
);

    // 2 MB (16 Mbit) internal memory array
    reg [7:0] mem [0:2097151];

    // Internal protocol & state tracking
    reg        qpi_mode   = 1'b0;
    reg        rst_enable = 1'b0;
    reg [7:0]  cmd        = 8'h00;
    reg [23:0] addr       = 24'h000000;
    reg [7:0]  data_sr    = 8'h00;
    integer    cycle_cnt  = 0;

    // Bidirectional SIO output control (active only during QPI read data phase)
    reg [3:0]  sio_out    = 4'h0;
    reg        sio_oe     = 1'b0;

    assign sio = sio_oe ? sio_out : 4'bzzzz;

    // Timing verification variables (APS1604M-3SQR datasheet limits)
    time last_ce_rise = 0;
    time last_ce_fall = 0;

    // Initialize memory to known pattern for debug
    integer i;
    initial begin
        for (i = 0; i < 2097152; i = i + 1)
            mem[i] = 8'hFF;
    end

    // Monitor CE# edges for transaction framing and tCPH / tCEM timing checks
    always @(negedge ce_n) begin
        if (last_ce_rise != 0 && ($time - last_ce_rise) < 18) begin
            $display("[APS1604M WARNING @ %0t] tCPH violation: CE# high time was %0t ns (min 18 ns)",
                     $time, $time - last_ce_rise);
        end
        last_ce_fall = $time;
        cycle_cnt    = 0;
        cmd          = 8'h00;
        addr         = 24'h000000;
        sio_oe       = 1'b0;
    end

    always @(posedge ce_n) begin
        if (last_ce_fall != 0 && ($time - last_ce_fall) > 8000) begin
            $display("[APS1604M WARNING @ %0t] tCEM violation: CE# low time was %0t ns (max 8000 ns)",
                     $time, $time - last_ce_fall);
        end
        last_ce_rise = $time;
        sio_oe       = 1'b0;
        cycle_cnt    = 0;
    end

    // Helper task: increment 21-bit address with 512-byte page wrap (linear burst behavior)
    task increment_addr;
        begin
            addr[8:0] <= addr[8:0] + 9'd1;
        end
    endtask

    // Rising edge of SCK: sample command, address, and write data
    always @(posedge sck) begin
        if (!ce_n) begin
            if (!qpi_mode) begin
                // ---------------------------------------------------------
                // 1-Bit SPI Mode (Initialization Commands: 0x66, 0x99, 0x35)
                // ---------------------------------------------------------
                if (cycle_cnt < 8) begin
                    cmd = {cmd[6:0], sio[0]};
                    if (cycle_cnt == 7) begin
                        case (cmd)
                            8'h66: begin
                                rst_enable <= 1'b1;
                                $display("[APS1604M @ %0t] Reset Enable (0x66)", $time);
                            end
                            8'h99: begin
                                if (rst_enable) begin
                                    rst_enable <= 1'b0;
                                    qpi_mode   <= 1'b0;
                                    $display("[APS1604M @ %0t] Software Reset Executed (0x99)", $time);
                                end
                            end
                            8'h35: begin
                                qpi_mode <= 1'b1;
                                $display("[APS1604M @ %0t] Entered 4-Bit QPI Mode (0x35)", $time);
                            end
                            default: begin
                                $display("[APS1604M WARNING @ %0t] Unsupported 1-bit SPI cmd: 0x%02h", $time, cmd);
                            end
                        endcase
                    end
                end
            end else begin
                // ---------------------------------------------------------
                // 4-Bit QPI Mode
                // ---------------------------------------------------------
                if (cycle_cnt < 2) begin
                    // Cycles 0..1: 8-bit Command
                    cmd = {cmd[3:0], sio};
                end else if (cycle_cnt < 8) begin
                    // Cycles 2..7: 24-bit Address
                    addr = {addr[19:0], sio};
                end else begin
                    // Cycle 8+: Payload / Wait Cycles
                    case (cmd)
                        8'h02, 8'h38: begin
                            // QPI Write / Quad Write (immediate data starting cycle 8)
                            if (cycle_cnt[0] == 1'b0) begin
                                data_sr[7:4] <= sio;
                            end else begin
                                mem[addr[20:0]] <= {data_sr[7:4], sio};
                                increment_addr();
                            end
                        end

                        8'hEB: begin
                            // QPI Fast Read: Cycles 8..13 are 6 dummy wait cycles; data starts cycle 14
                            // (Outputs are driven on negedge sck below)
                        end

                        8'hF5: begin
                            if (cycle_cnt == 8) begin
                                qpi_mode <= 1'b0;
                                $display("[APS1604M @ %0t] Exited QPI Mode (0xF5)", $time);
                            end
                        end

                        default: begin
                            if (cycle_cnt == 8)
                                $display("[APS1604M WARNING @ %0t] Unsupported QPI cmd: 0x%02h", $time, cmd);
                        end
                    endcase
                end
            end
            cycle_cnt = cycle_cnt + 1;
        end
    end

    // Falling edge of SCK: drive QPI Fast Read (0xEB) nibbles onto SIO[3:0]
    always @(negedge sck) begin
        if (!ce_n && qpi_mode && (cmd == 8'hEB)) begin
            if (cycle_cnt >= 14) begin
                // After 2 cmd + 6 addr + 6 wait = 14 posedges, drive first upper nibble
                sio_oe <= 1'b1;
                if (cycle_cnt[0] == 1'b0) begin
                    sio_out <= mem[addr[20:0]][7:4];
                end else begin
                    sio_out <= mem[addr[20:0]][3:0];
                    increment_addr();
                end
            end else begin
                sio_oe <= 1'b0;
            end
        end else begin
            sio_oe <= 1'b0;
        end
    end

endmodule
