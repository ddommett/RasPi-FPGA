// to simulate:
//
// iverilog -g2012 -o sim.vvp aps1604m_2mb_fifo.sv aps1604m_qpi_burst128.sv aps1604m_staging_wrapper.sv aps1604m_model.v gendata8.sv fillfifo.sv go.sv synchronizer.sv heartbeat.sv top.sv sim_pio.v tb1.v
//
// vvp sim.vvp
//
// /usr/bin/gtkwave dump.vcd &
//
// or with larger fonts etc.
// /usr/bin/gtkwave --rcvar 'fontname_signals Monospace 14' --rcvar 'fontname_waves Monospace 14' dump.vcd&


`timescale 1ns / 1ps

module tb;

    // ---------------------------------------------------------------------
    // 1. Parameters & Signals
    // ---------------------------------------------------------------------
    localparam integer CLK_FREQ_HZ   = 100_000_000; // 100 MHz system clock (10 ns)
    localparam integer TARGET_BPS    = 6_400_000;   // 6.4 MB/s sustained write rate
    localparam integer TEST_BYTES    = 4096;        // 32 full 128-byte bursts

    reg         clk             = 1'b0;
    reg         rst_n           = 1'b0;

//    reg         wr_en           = 1'b0;
//    reg  [7:0]  wr_data         = 8'd0;
//    wire        wr_full;

//    reg         rd_en           = 1'b0;
//    wire [7:0]  rd_data;
//    wire        rd_empty;

    // ---------------------------------------------------------------------
    // Persistent Waveform Annotation Signal (32 ASCII characters)
    // ---------------------------------------------------------------------
    reg [255:0] tb_note = "RESET";

    wire        psram_init_done;
//    wire [14:0] psram_used_blks;

    wire led;
	wire [18:0] gpio;
	reg [23:19] gpioIN;

    wire        ce_n;
    wire        sck;
    wire [3:0]  sio;

    wire frame = gpio[16];
    wire [7:0] rd_data = gpio[7:0];

    // 100 MHz Clock Generator
    always #5 clk = ~clk;

    // ---------------------------------------------------------------------
    // 2. DUT & Behavioral PSRAM Model Instantiation
    // ---------------------------------------------------------------------
    top #(    ) dut (
        .clk             (clk),
        .led             (led),
        .gpio            (gpio),
        .gpioIN          (gpioIN),
        .psram_cen       (ce_n),
        .psram_sclk      (sck),
        .psram_sio       (sio)
    );

    aps1604m_model u_psram (
        .ce_n (ce_n),
        .sck  (sck),
        .sio  (sio)
    );

    wire       rd_en;
    wire [7:0] latched_data;

    //assign rd_en = gpioIN[19];
    assign gpioIN[19]  = rd_en;

    sim_pio u_sim_pio (
        .not_empty    (frame),
        .data         (rd_data),
        .rst_n        (rst_n),
        .rd_en        (rd_en),
        .latched_data (latched_data),
        .reset_n      (gpioIN[20])
    );

    // ---------------------------------------------------------------------
    // 4. Main Simulation Sequence (Normal -> 200 us Reader Stall -> Catch-Up)
    // ---------------------------------------------------------------------
    initial begin
        $dumpfile("dump.vcd");
        $dumpvars(0, tb);

        $display("==========================================================");
        $display(" Starting tb1");
        $display("==========================================================");

        #100 rst_n = 1'b1;
        tb_note = "WAITING 150us INIT2";

        wait (dut.psram_init_done == 1'b1);
        tb_note = "PSRAM QPI INIT DONE";
        $display("[INFO @ %0t] PSRAM QPI initialization complete.", $time);

        wait (dut.go == 1'b1);
        tb_note = "BUFFER 1";

        wait (dut.go == 1'b0);
        wait (dut.go == 1'b1);
        tb_note = "BUFFER 2";

        // Phase 1: Normal streaming for 100 us
        //@(posedge clk);
        #100_000;

        // 5. Final Verification Summary
        $display("==========================================================");
        $display(" Done");
        $display("==========================================================");
        $finish;
    end

    // Watchdog timer
    initial begin
        #3_000_000;
        $display("[TIMEOUT @ %0t] Simulation timed out!", $time);
        $finish;
    end

endmodule
