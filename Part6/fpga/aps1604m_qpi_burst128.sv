module aps1604m_qpi_burst128 #(
    parameter integer CLK_FREQ_HZ = 100_000_000, // System clock (SCK = CLK/2)
    parameter integer BURST_BYTES = 128          // Bytes per burst (must stay within page/tCEM)
)(
    input  wire        clk,
    input  wire        rst_n,

    // Command interface
    input  wire        req_valid,   // Pulse high for 1 clk when ready == 1
    input  wire        req_write,   // 1 = Burst Write (0x38), 0 = Burst Fast Read (0xEB)
    input  wire [20:0] req_addr,    // Starting 21-bit byte address (align to 128B boundary)
    output reg         req_done,    // Pulses high for 1 clk when 128B burst finishes
    output wire        ready,       // High when initialized and idle

    // Streaming Write Data interface (connect to FIFO/BRAM)
    input  wire [7:0]  wdata,       // Current byte to write (must be valid when wdata_next pulses)
    output reg         wdata_next,  // Pulses high for 1 clk as each byte is consumed

    // Streaming Read Data interface (connect to FIFO/BRAM)
    output reg  [7:0]  rdata,       // Received byte
    output reg         rdata_valid, // Pulses high for 1 clk per received byte

    // PSRAM physical pins
    output reg         ce_n,
    output reg         sck,
    input  wire [3:0]  sio_in,
    output reg  [3:0]  sio_out,
    output reg  [3:0]  sio_oe
);

    localparam integer PU_CYCLES  = (CLK_FREQ_HZ / 1_000_000) * 160; // >150 us power-up
    localparam integer RST_CYCLES = (CLK_FREQ_HZ / 10_000_000) + 4;  // >50 ns post-reset
    localparam integer CPH_CYCLES = 4;                               // >18 ns CE# high

    localparam [3:0] ST_PU_WAIT      = 4'd0,
                     ST_INIT_LOAD    = 4'd1,
                     ST_SPI_ASSERT   = 4'd2,
                     ST_SPI_SHIFT    = 4'd3,
                     ST_SPI_DEASSERT = 4'd4,
                     ST_IDLE         = 4'd5,
                     ST_QPI_ASSERT   = 4'd6,
                     ST_QPI_CMD_ADDR = 4'd7,
                     ST_QPI_WDATA    = 4'd8,
                     ST_QPI_WAIT     = 4'd9,
                     ST_QPI_RDATA    = 4'd10,
                     ST_QPI_DEASSERT = 4'd11;

    reg [3:0]  state;
    reg [1:0]  init_step;
    reg [15:0] timer;
    reg [31:0] cmd_addr_sr; // 8-bit cmd + 24-bit addr = 32 bits (8 nibbles)
    reg [7:0]  data_sr;
    reg [3:0]  cnt;         // Small counter for init/cmd/wait cycles
    reg [7:0]  byte_cnt;    // Counts 0 to BURST_BYTES-1
    reg        nibble_sel;  // 0 = upper nibble [7:4], 1 = lower nibble [3:0]
    reg        is_write;

    assign ready = (state == ST_IDLE) && (timer == 16'd0);

    always @(posedge clk) begin
        if (!rst_n) begin
            state       <= ST_PU_WAIT;
            init_step   <= 2'd0;
            timer       <= PU_CYCLES[15:0];
            ce_n        <= 1'b1;
            sck         <= 1'b0;
            sio_out     <= 4'b0000;
            sio_oe      <= 4'b0000;
            cmd_addr_sr <= 32'd0;
            data_sr     <= 8'd0;
            cnt         <= 4'd0;
            byte_cnt    <= 8'd0;
            nibble_sel  <= 1'b0;
            is_write    <= 1'b0;
            wdata_next  <= 1'b0;
            rdata       <= 8'd0;
            rdata_valid <= 1'b0;
            req_done    <= 1'b0;
        end else begin
            wdata_next  <= 1'b0;
            rdata_valid <= 1'b0;
            req_done    <= 1'b0;

            case (state)
                // ---------------------------------------------------------
                // 1. Power-Up & 1-Bit SPI Init (0x66 -> 0x99 -> 0x35)
                // ---------------------------------------------------------
                ST_PU_WAIT: begin
                    ce_n    <= 1'b1;
                    sck     <= 1'b0;
                    sio_out <= 4'b0000;
                    sio_oe  <= 4'b1111;
                    if (timer != 16'd0)
                        timer <= timer - 16'd1;
                    else begin
                        init_step <= 2'd0;
                        state     <= ST_INIT_LOAD;
                    end
                end

                ST_INIT_LOAD: begin
                    if (timer != 16'd0)
                        timer <= timer - 16'd1;
                    else begin
                        case (init_step)
                            2'd0: cmd_addr_sr[31:24] <= 8'h66; // Reset Enable
                            2'd1: cmd_addr_sr[31:24] <= 8'h99; // Reset
                            2'd2: cmd_addr_sr[31:24] <= 8'h35; // Enter Quad Mode
                            default: cmd_addr_sr[31:24] <= 8'h00;
                        endcase
                        cnt     <= 4'd8;
                        ce_n    <= 1'b0;
                        sio_oe  <= 4'b0001;
                        sio_out <= {3'b000, (init_step == 2'd1) ? 1'b1 : 1'b0};
                        state   <= ST_SPI_ASSERT;
                    end
                end

                ST_SPI_ASSERT: begin
                    sck   <= 1'b0;
                    state <= ST_SPI_SHIFT;
                end

                ST_SPI_SHIFT: begin
                    if (!sck) begin
                        sck <= 1'b1;
                    end else begin
                        sck <= 1'b0;
                        if (cnt == 4'd1)
                            state <= ST_SPI_DEASSERT;
                        else begin
                            cmd_addr_sr[31:24] <= {cmd_addr_sr[30:24], 1'b0};
                            sio_out[0]         <= cmd_addr_sr[30];
                            cnt                <= cnt - 4'd1;
                        end
                    end
                end

                ST_SPI_DEASSERT: begin
                    ce_n   <= 1'b1;
                    sck    <= 1'b0;
                    sio_oe <= 4'b0000;
                    if (init_step == 2'd2) begin
                        timer <= CPH_CYCLES[15:0];
                        state <= ST_IDLE;
                    end else begin
                        timer     <= (init_step == 2'd1) ? RST_CYCLES[15:0] : CPH_CYCLES[15:0];
                        init_step <= init_step + 2'd1;
                        state     <= ST_INIT_LOAD;
                    end
                end

                // ---------------------------------------------------------
                // 2. QPI Idle & Command/Address Phase (8 Nibbles)
                // ---------------------------------------------------------
                ST_IDLE: begin
                    ce_n   <= 1'b1;
                    sck    <= 1'b0;
                    sio_oe <= 4'b0000;
                    if (timer != 16'd0) begin
                        timer <= timer - 16'd1;
                    end else if (req_valid) begin
                        is_write <= req_write;
                        ce_n     <= 1'b0;
                        sio_oe   <= 4'b1111;
                        cnt      <= 4'd8; // 2 cmd nibbles + 6 addr nibbles
                        if (req_write) begin
                            cmd_addr_sr <= {8'h38, 3'b000, req_addr};
                            sio_out     <= 4'h3;
                        end else begin
                            cmd_addr_sr <= {8'hEB, 3'b000, req_addr};
                            sio_out     <= 4'hE;
                        end
                        state <= ST_QPI_ASSERT;
                    end
                end

                ST_QPI_ASSERT: begin
                    sck   <= 1'b0;
                    state <= ST_QPI_CMD_ADDR;
                end

                ST_QPI_CMD_ADDR: begin
                    if (!sck) begin
                        sck <= 1'b1;
                    end else begin
                        sck <= 1'b0;
                        if (cnt == 4'd1) begin
                            byte_cnt   <= 8'd0;
                            nibble_sel <= 1'b0;
                            if (is_write) begin
                                // Latch first write byte and ask upstream for next byte
                                data_sr    <= wdata;
                                sio_out    <= wdata[7:4];
                                wdata_next <= 1'b1;
                                state      <= ST_QPI_WDATA;
                            end else begin
                                // Release bus for 6 read wait cycles
                                sio_oe <= 4'b0000;
                                cnt    <= 4'd6;
                                state  <= ST_QPI_WAIT;
                            end
                        end else begin
                            cmd_addr_sr <= {cmd_addr_sr[27:0], 4'b0000};
                            sio_out     <= cmd_addr_sr[27:24];
                            cnt         <= cnt - 4'd1;
                        end
                    end
                end

                // ---------------------------------------------------------
                // 3. 128-Byte QPI Burst Write Phase (256 Nibbles)
                // ---------------------------------------------------------
                ST_QPI_WDATA: begin
                if (!sck) begin
                    sck <= 1'b1; // Rising edge: PSRAM latches nibble
                end else begin
                    sck <= 1'b0; // Falling edge: advance to next nibble or byte
                    if (!nibble_sel) begin
                        // Finished upper nibble -> drive lower nibble
                        sio_out    <= data_sr[3:0];
                        nibble_sel <= 1'b1;
                    end else begin
                        // Finished lower nibble (full byte sent)
                        nibble_sel <= 1'b0;
                        if (byte_cnt == BURST_BYTES - 1) begin
                            state <= ST_QPI_DEASSERT;
                        end else begin
                            byte_cnt   <= byte_cnt + 8'd1;
                            data_sr    <= wdata;
                            sio_out    <= wdata[7:4];
                            wdata_next <= 1'b1;
                        end
                    end
                end
            end
            // ---------------------------------------------------------
            // 4. 6 Read Wait Cycles + 128-Byte QPI Burst Read Phase
            // ---------------------------------------------------------
            ST_QPI_WAIT: begin
            if (!sck) begin
                sck <= 1'b1;
            end else begin
                sck <= 1'b0;
                if (cnt == 4'd1) begin
                    byte_cnt   <= 8'd0;
                    nibble_sel <= 1'b0;
                    state      <= ST_QPI_RDATA;
                end else begin
                    cnt <= cnt - 4'd1;
                end
            end
        end
        ST_QPI_RDATA: begin
            if (!sck) begin
                sck <= 1'b1; // Rising edge: sample SIO[3:0]
                if (!nibble_sel) begin
                    data_sr[7:4] <= sio_in;
                end else begin
                    data_sr[3:0] <= sio_in;
                    rdata        <= {data_sr[7:4], sio_in};
                    rdata_valid  <= 1'b1;
                end
            end else begin
                sck <= 1'b0;
                if (!nibble_sel) begin
                    nibble_sel <= 1'b1;
                end else begin
                    nibble_sel <= 1'b0;
                    if (byte_cnt == BURST_BYTES - 1) begin
                        state <= ST_QPI_DEASSERT;
                    end else begin
                        byte_cnt <= byte_cnt + 8'd1;
                    end
                end
            end
        end
        ST_QPI_DEASSERT: begin
            ce_n     <= 1'b1;
            sck      <= 1'b0;
            sio_oe   <= 4'b0000;
            req_done <= 1'b1;
            timer    <= CPH_CYCLES[15:0]; // Enforce tCPH (>18 ns)
            state    <= ST_IDLE;
        end
    endcase
end
end
// ---------------------------------------------------------------------
    // Simulation-Only ASCII State Decoder for GTKWave
    // ---------------------------------------------------------------------
    // synthesis translate_off
    reg [127:0] state_ascii; // 16 ASCII characters (16 * 8 bits = 128 bits)

    always @(*) begin
        case (state)
            ST_PU_WAIT:      state_ascii = "PU_WAIT";
            ST_INIT_LOAD:    state_ascii = "INIT_LOAD";
            ST_SPI_ASSERT:   state_ascii = "SPI_ASSERT";
            ST_SPI_SHIFT:    state_ascii = "SPI_SHIFT";
            ST_SPI_DEASSERT: state_ascii = "SPI_DEASSERT";
            ST_IDLE:         state_ascii = "IDLE";
            ST_QPI_ASSERT:   state_ascii = "QPI_ASSERT";
            ST_QPI_CMD_ADDR: state_ascii = "QPI_CMD_ADDR";
            ST_QPI_WDATA:    state_ascii = "QPI_WDATA";
            ST_QPI_WAIT:     state_ascii = "QPI_WAIT";
            ST_QPI_RDATA:    state_ascii = "QPI_RDATA";
            ST_QPI_DEASSERT: state_ascii = "QPI_DEASSERT";
            default:         state_ascii = "UNKNOWN";
        endcase
    end
    // synthesis translate_on
endmodule
