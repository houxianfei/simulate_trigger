`timescale 1ns/1ps
module trigger_top(
    input wire sys_clk,
    input wire sys_rst_n,
    input wire usb_clk_60m,
    input wire usb_rxf_n,
    input wire usb_txe_n,
    inout wire [7:0] usb_data,
    output wire usb_oe_n,
    output wire usb_rd_n,
    output wire usb_wr_n,
    output wire usb_siwu_n,
    output wire camera_clk,
    output wire camera_clk_n,
    output wire camera_trigger,
    output wire camera_trigger_n,
    output wire [3:0] camera_trigger_copy,
    output wire [3:0] camera_trigger_copy_n,
    output wire camera_direction,
    output wire camera_direction_n
);
    wire clk50;
    wire rst_n;
    wire usb_feedback;
    wire usb_feedback_buf;
    wire usb_clock_raw;
    wire usb_clock;
    wire usb_locked;
    // Compensate input/global-clock insertion delay for FT232H source-synchronous IO.
    MMCME2_BASE #(
        .CLKIN1_PERIOD(16.667),
        .CLKFBOUT_MULT_F(12.0),
        .DIVCLK_DIVIDE(1),
        .CLKOUT0_DIVIDE_F(12.0)
    ) usb_clock_manager (
        .CLKIN1(usb_clk_60m),
        .CLKFBIN(usb_feedback_buf),
        .CLKFBOUT(usb_feedback),
        .CLKOUT0(usb_clock_raw),
        .LOCKED(usb_locked),
        .PWRDWN(1'b0),
        .RST(~sys_rst_n)
    );
    BUFG usb_feedback_buffer(.I(usb_feedback), .O(usb_feedback_buf));
    BUFG usb_clock_buffer(.I(usb_clock_raw), .O(usb_clock));
    BUFG sys_buf(.I(sys_clk), .O(clk50));
    resetn_sync reset_sys(.rstn_async(sys_rst_n), .clk(clk50), .rstn(rst_n));
    wire trigger_level;
    wire direction_level;
    signal_outputs outputs (
        .clk(clk50),
        .trigger_level(trigger_level),
        .direction_level(direction_level),
        .clock_p(camera_clk),
        .clock_n(camera_clk_n),
        .trigger_p({camera_trigger_copy, camera_trigger}),
        .trigger_n({camera_trigger_copy_n, camera_trigger_n}),
        .direction_p(camera_direction),
        .direction_n(camera_direction_n)
    );
    assign usb_siwu_n = 1'b1;

    wire [63:0] rx_tdata;
    wire [7:0] rx_tkeep;
    wire rx_tvalid;
    wire rx_tready;
    wire [63:0] tx_tdata;
    wire [7:0] tx_tkeep;
    wire tx_tvalid;
    wire tx_tready;
    wire tx_tlast;
    ftdi_245fifo_top #(
        .TX_EW(3), .TX_EA(8), .RX_EW(3), .RX_EA(8),
        .CHIP_TYPE("FTx232H"), .SIMULATION(0)
    ) usb_core(
        .rstn_async(sys_rst_n & usb_locked),
        .tx_clk(clk50), .tx_tready(tx_tready), .tx_tvalid(tx_tvalid),
        .tx_tdata(tx_tdata), .tx_tkeep(tx_tkeep), .tx_tlast(tx_tlast),
        .rx_clk(clk50), .rx_tready(rx_tready), .rx_tvalid(rx_tvalid),
        .rx_tdata(rx_tdata), .rx_tkeep(rx_tkeep), .rx_tlast(),
        .ftdi_clk(usb_clock), .ftdi_rxf_n(usb_rxf_n),
        .ftdi_txe_n(usb_txe_n), .ftdi_oe_n(usb_oe_n),
        .ftdi_rd_n(usb_rd_n), .ftdi_wr_n(usb_wr_n),
        .ftdi_data(usb_data), .ftdi_be(),
        .debug_rstn_ftdi(), .debug_fsm_state(), .debug_rx_tvalid(),
        .debug_rx_tdata(), .debug_rx_tkeep(), .debug_rx_tlast(),
        .debug_rx_almost_full(), .debug_tx_tready(), .debug_tx_tvalid(),
        .debug_tx_tdata(), .debug_tx_tkeep(), .debug_master_oe(),
        .debug_data_sample(), .debug_be_sample()
    );

    wire [31:0] staged_period;
    wire [31:0] staged_high;
    wire [31:0] staged_count;
    wire [1:0] staged_mode;
    wire commit_pulse;
    wire start_pulse;
    wire stop_pulse;
    wire running;
    wire [31:0] emitted;
    wire [31:0] period;
    wire [31:0] high_ticks;
    wire [31:0] target_count;
    wire continuous;
    // Engine updates on the falling edge, opposite to the forwarded clock's
    // sampling edge. Configuration is held stable through the following edge.
    trigger_engine engine(
        .clk(~clk50), .rst_n(rst_n), .commit(commit_pulse),
        .start(start_pulse), .stop(stop_pulse),
        .requested_period(staged_period), .requested_high(staged_high),
        .requested_count(staged_count),
        .requested_continuous(staged_mode[0]),
        .requested_reverse(staged_mode[1]),
        .trigger(trigger_level), .direction(direction_level),
        .running(running), .emitted(emitted), .period(period),
        .high_ticks(high_ticks), .target_count(target_count),
        .continuous(continuous)
    );

    trigger_core i_core(
        .clk(clk50),
        .rst_n(rst_n),
        .rx_tdata(rx_tdata),
        .rx_tkeep(rx_tkeep),
        .rx_tvalid(rx_tvalid),
        .rx_tready(rx_tready),
        .tx_tdata(tx_tdata),
        .tx_tkeep(tx_tkeep),
        .tx_tvalid(tx_tvalid),
        .tx_tlast(tx_tlast),
        .tx_tready(tx_tready),
        .running(running),
        .emitted(emitted),
        .period_ticks(staged_period),
        .high_ticks(staged_high),
        .pulse_count(staged_count),
        .mode(staged_mode),
        .trigger_commit(commit_pulse),
        .trigger_start(start_pulse),
        .trigger_stop(stop_pulse)
    );
endmodule
