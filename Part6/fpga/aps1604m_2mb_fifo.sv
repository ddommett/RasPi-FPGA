module aps1604m_2mb_fifo #(
    parameter integer CLK_FREQ_HZ = 100_000_000
)(
    input  wire        clk,
    input  wire        rst_n,
    input  wire        fifo_flush,     // Pulse high when idle to reset FIFO pointers

    // FIFO Write Interface (6.4 MB/s input stream)
    input  wire        wr_en,
    input  wire [7:0]  wr_data,
    output wire        wr_full,        // High if both 128B write banks are full

    // FIFO Read Interface (6.4 MB/s output stream, FWFT)
    input  wire        rd_en,
    output wire [7:0]  rd_data,
    output wire        rd_empty,       // High until first 128B block is prefetched

    // Status
    output wire        psram_init_done,

    // Physical PSRAM Pins
    output wire        ce_n,
    output wire        sck,
    inout  wire [3:0]  sio
);

    wire        psram_ready;
    wire        psram_req_valid;
    wire        psram_req_write;
    wire [20:0] psram_req_addr;
    wire        psram_req_done;
    wire [7:0]  psram_wdata;
    wire        psram_wdata_next;
    wire [7:0]  psram_rdata;
    wire        psram_rdata_valid;

    wire [3:0]  sio_in;
    wire [3:0]  sio_out;
    wire [3:0]  sio_oe;

    assign psram_init_done = psram_ready;

    // Bidirectional QPI pin tristate control
    assign sio[0] = sio_oe[0] ? sio_out[0] : 1'bz;
    assign sio[1] = sio_oe[1] ? sio_out[1] : 1'bz;
    assign sio[2] = sio_oe[2] ? sio_out[2] : 1'bz;
    assign sio[3] = sio_oe[3] ? sio_out[3] : 1'bz;
    assign sio_in = sio;

    aps1604m_staging_wrapper u_staging (
        .clk               (clk),
        .rst_n             (rst_n),
//        .fifo_flush        (fifo_flush),
        .wr_en             (wr_en),
        .wr_data           (wr_data),
        .wr_full           (wr_full),
        .rd_en             (rd_en),
        .rd_data           (rd_data),
        .rd_empty          (rd_empty),
        .psram_ready       (psram_ready),
        .psram_req_valid   (psram_req_valid),
        .psram_req_write   (psram_req_write),
        .psram_req_addr    (psram_req_addr),
        .psram_req_done    (psram_req_done),
        .psram_wdata       (psram_wdata),
        .psram_wdata_next  (psram_wdata_next),
        .psram_rdata       (psram_rdata),
        .psram_rdata_valid (psram_rdata_valid)
    );

    aps1604m_qpi_burst128 #(
        .CLK_FREQ_HZ (CLK_FREQ_HZ),
        .BURST_BYTES (128)
    ) u_psram_ctrl (
        .clk         (clk),
        .rst_n       (rst_n),
        .req_valid   (psram_req_valid),
        .req_write   (psram_req_write),
        .req_addr    (psram_req_addr),
        .req_done    (psram_req_done),
        .ready       (psram_ready),
        .wdata       (psram_wdata),
        .wdata_next  (psram_wdata_next),
        .rdata       (psram_rdata),
        .rdata_valid (psram_rdata_valid),
        .ce_n        (ce_n),
        .sck         (sck),
        .sio_in      (sio_in),
        .sio_out     (sio_out),
        .sio_oe      (sio_oe)
    );

endmodule
