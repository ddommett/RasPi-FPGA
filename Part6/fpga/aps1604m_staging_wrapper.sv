module aps1604m_staging_wrapper (
    input  wire        clk,
    input  wire        rst_n,

    // Upstream Write Port (Push bytes into staging buffer)
    input  wire        wr_en,
    input  wire [7:0]  wr_data,
    output wire        wr_full,      // High when both 128B write banks are full

    // Downstream Read Port (Pop bytes from staging buffer)
    input  wire        rd_en,
    output wire [7:0]  rd_data,
    output wire        rd_empty,     // High when neither 128B read bank has data

    // PSRAM Burst Controller Interface (connects to aps1604m_qpi_burst128)
    input  wire        psram_ready,
    output reg         psram_req_valid,
    output reg         psram_req_write,
    output reg  [20:0] psram_req_addr,
    input  wire        psram_req_done,

    output wire [7:0]  psram_wdata,
    input  wire        psram_wdata_next,

    input  wire [7:0]  psram_rdata,
    input  wire        psram_rdata_valid
);

    // ---------------------------------------------------------------------
    // 1. Dual-Bank Write Staging (2 x 128B = 256B Behavioral RAM)
    // ---------------------------------------------------------------------
    reg [7:0] wbuf_mem [0:255];
    reg       w_fill_bank;           // Bank user is currently writing into (0 or 1)
    reg       w_drain_bank;          // Bank PSRAM is currently bursting out (0 or 1)
    reg [6:0] w_fill_ptr;            // 0..127 byte offset in fill bank
    reg [6:0] w_drain_ptr;           // 0..127 byte offset in drain bank
    reg [1:0] w_bank_full;           // Bitmask: 1 = bank holds 128B ready for PSRAM

    assign wr_full = w_bank_full[w_fill_bank];

    // Look-ahead read address for FWFT behavior on wdata_next
    wire [6:0] w_next_ptr  = psram_wdata_next ? (w_drain_ptr + 7'd1) : w_drain_ptr;
    wire [7:0] w_drain_addr = {w_drain_bank, w_next_ptr};
    reg  [7:0] wdata_reg;

    assign psram_wdata = wdata_reg;

    always @(posedge clk) begin
        if (wr_en && !wr_full)
            wbuf_mem[{w_fill_bank, w_fill_ptr}] <= wr_data;
        wdata_reg <= wbuf_mem[w_drain_addr];
    end

    // ---------------------------------------------------------------------
    // 2. Dual-Bank Read Staging (2 x 128B = 256B Behavioral RAM)
    // ---------------------------------------------------------------------
    reg [7:0] rbuf_mem [0:255];
    reg       r_fill_bank;           // Bank PSRAM is currently filling (0 or 1)
    reg       r_drain_bank;          // Bank user is currently reading from (0 or 1)
    reg [6:0] r_fill_ptr;            // 0..127 byte offset in fill bank
    reg [6:0] r_drain_ptr;           // 0..127 byte offset in drain bank
    reg [1:0] r_bank_full;           // Bitmask: 1 = bank holds 128B ready for user

    assign rd_empty = !r_bank_full[r_drain_bank];

    // Look-ahead read address for FWFT behavior on rd_en
    wire [6:0] r_next_ptr   = (rd_en && !rd_empty) ? (r_drain_ptr + 7'd1) : r_drain_ptr;
    wire [7:0] r_drain_addr = {r_drain_bank, r_next_ptr};
    reg  [7:0] rdata_reg;

    assign rd_data = rdata_reg;

    always @(posedge clk) begin
        if (psram_rdata_valid)
            rbuf_mem[{r_fill_bank, r_fill_ptr}] <= psram_rdata;
        rdata_reg <= rbuf_mem[r_drain_addr];
    end

    // ---------------------------------------------------------------------
    // 3. PSRAM FIFO Address Pointers & Arbiter (2 MB Circular Buffer)
    // ---------------------------------------------------------------------
    reg [13:0] psram_wr_blk;         // 128B block index (14 bits * 128B = 2 MB)
    reg [13:0] psram_rd_blk;         // 128B block index
    reg [14:0] psram_used_blks;      // Number of 128B blocks stored in PSRAM (0..16384)
    reg        active_is_write;
    reg        busy;

    wire can_psram_write = w_bank_full[w_drain_bank] && (psram_used_blks < 15'd16384);
    wire can_psram_read  = !r_bank_full[r_fill_bank] && (psram_used_blks > 15'd0);

    always @(posedge clk) begin
        if (!rst_n) begin
            w_fill_bank     <= 1'b0;
            w_drain_bank    <= 1'b0;
            w_fill_ptr      <= 7'd0;
            w_drain_ptr     <= 7'd0;
            w_bank_full     <= 2'b00;

            r_fill_bank     <= 1'b0;
            r_drain_bank    <= 1'b0;
            r_fill_ptr      <= 7'd0;
            r_drain_ptr     <= 7'd0;
            r_bank_full     <= 2'b00;

            psram_wr_blk    <= 14'd0;
            psram_rd_blk    <= 14'd0;
            psram_used_blks <= 15'd0;
            psram_req_valid <= 1'b0;
            psram_req_write <= 1'b0;
            psram_req_addr  <= 21'd0;
            active_is_write <= 1'b0;
            busy            <= 1'b0;
        end else begin
            psram_req_valid <= 1'b0;

            // --- User pushes byte into Write Staging ---
            if (wr_en && !wr_full) begin
                if (w_fill_ptr == 7'd127) begin
                    w_fill_ptr               <= 7'd0;
                    w_bank_full[w_fill_bank] <= 1'b1;
                    w_fill_bank              <= ~w_fill_bank;
                end else begin
                    w_fill_ptr <= w_fill_ptr + 7'd1;
                end
            end

            // --- PSRAM consumes byte from Write Staging ---
            if (psram_wdata_next) begin
                w_drain_ptr <= w_drain_ptr + 7'd1;
            end

            // --- PSRAM pushes byte into Read Staging ---
            if (psram_rdata_valid) begin
                if (r_fill_ptr == 7'd127) begin
                    r_fill_ptr               <= 7'd0;
                    r_bank_full[r_fill_bank] <= 1'b1;
                    r_fill_bank              <= ~r_fill_bank;
                end else begin
                    r_fill_ptr <= r_fill_ptr + 7'd1;
                end
            end

            // --- User pops byte from Read Staging ---
            if (rd_en && !rd_empty) begin
                if (r_drain_ptr == 7'd127) begin
                    r_drain_ptr                <= 7'd0;
                    r_bank_full[r_drain_bank]  <= 1'b0;
                    r_drain_bank               <= ~r_drain_bank;
                end else begin
                    r_drain_ptr <= r_drain_ptr + 7'd1;
                end
            end

            // --- PSRAM Transaction Scheduler ---
            if (!busy) begin
                if (psram_ready && can_psram_write) begin
                    psram_req_valid <= 1'b1;
                    psram_req_write <= 1'b1;
                    psram_req_addr  <= {psram_wr_blk, 7'd0};
                    active_is_write <= 1'b1;
                    busy            <= 1'b1;
                end else if (psram_ready && can_psram_read) begin
                    psram_req_valid <= 1'b1;
                    psram_req_write <= 1'b0;
                    psram_req_addr  <= {psram_rd_blk, 7'd0};
                    active_is_write <= 1'b0;
                    busy            <= 1'b1;
                end
            end else if (psram_req_done) begin
                busy <= 1'b0;
                if (active_is_write) begin
                    w_bank_full[w_drain_bank] <= 1'b0;
                    w_drain_bank              <= ~w_drain_bank;
                    w_drain_ptr               <= 7'd0;
                    psram_wr_blk              <= psram_wr_blk + 14'd1;
                    psram_used_blks           <= psram_used_blks + 15'd1;
                end else begin
                    psram_rd_blk    <= psram_rd_blk + 14'd1;
                    psram_used_blks <= psram_used_blks - 15'd1;
                end
            end
        end
    end

endmodule
