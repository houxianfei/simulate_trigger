`timescale 1ns / 1ps

// System-clock domain integration; FTDI transport remains a separate clock domain.
module trigger_core (
    input                   clk,
    input                   rst_n,
    input                   running,
    input [31:0]            emitted,
    output [31:0]           period_ticks,
    output [31:0]           high_ticks,
    output [31:0]           pulse_count,
    output [1:0]            mode,
    output                  trigger_commit,
    output                  trigger_start,
    output                  trigger_stop,
    input [63:0]            rx_tdata,
    input [7:0]             rx_tkeep,
    input                   rx_tvalid,
    output                  rx_tready,
    output [63:0]           tx_tdata,
    output [7:0]            tx_tkeep,
    output                  tx_tvalid,
    output                  tx_tlast,
    input                   tx_tready
);
wire [63:0] command_data;
wire command_valid;
wire command_ready;
usb_command_assembler i_command_assembler (
    .clk(clk),
    .rst_n(rst_n),
    .s_tdata(rx_tdata),
    .s_tkeep(rx_tkeep),
    .s_tvalid(rx_tvalid),
    .s_tready(rx_tready),
    .m_tdata(command_data),
    .m_tvalid(command_valid),
    .m_tready(command_ready)
);
wire [63:0] ctrl_data;
wire ctrl_valid;
wire ctrl_last;
wire ctrl_ready;
wire [31:0]  axi_AWADDR;
wire [2:0]  axi_AWPROT;
wire  axi_AWVALID;
wire  axi_AWREADY;
wire [31:0]  axi_WDATA;
wire [3:0]  axi_WSTRB;
wire  axi_WVALID;
wire  axi_WREADY;
wire [1:0]  axi_BRESP;
wire  axi_BVALID;
wire  axi_BREADY;
wire [31:0]  axi_ARADDR;
wire [2:0]  axi_ARPROT;
wire  axi_ARVALID;
wire  axi_ARREADY;
wire [31:0]  axi_RDATA;
wire [1:0]  axi_RRESP;
wire  axi_RVALID;
wire  axi_RREADY;
USB_axi4lite i_USB_axi4lite (
    .clk(clk),
    .rst_n(rst_n),
    .s_tdata(command_data),
    .s_tkeep(8'hFF),
    .s_tvalid(command_valid),
    .s_tready(command_ready),
    .s_tlast(1'b1),
    .m_tdata(ctrl_data),
    .m_tvalid(ctrl_valid),
    .m_tlast(ctrl_last),
    .m_tready(ctrl_ready),
    .m_tkeep(),
    .ERROR(),
    .TXN_DONE(),
    .M_AXI_ACLK(clk),
    .M_AXI_ARESETN(rst_n),
    .M_AXI_AWADDR(axi_AWADDR),
    .M_AXI_AWPROT(axi_AWPROT),
    .M_AXI_AWVALID(axi_AWVALID),
    .M_AXI_AWREADY(axi_AWREADY),
    .M_AXI_WDATA(axi_WDATA),
    .M_AXI_WSTRB(axi_WSTRB),
    .M_AXI_WVALID(axi_WVALID),
    .M_AXI_WREADY(axi_WREADY),
    .M_AXI_BRESP(axi_BRESP),
    .M_AXI_BVALID(axi_BVALID),
    .M_AXI_BREADY(axi_BREADY),
    .M_AXI_ARADDR(axi_ARADDR),
    .M_AXI_ARPROT(axi_ARPROT),
    .M_AXI_ARVALID(axi_ARVALID),
    .M_AXI_ARREADY(axi_ARREADY),
    .M_AXI_RDATA(axi_RDATA),
    .M_AXI_RRESP(axi_RRESP),
    .M_AXI_RVALID(axi_RVALID),
    .M_AXI_RREADY(axi_RREADY)
);
control_register i_control_register (
    .S_AXI_ACLK(clk),
    .S_AXI_ARESETN(rst_n),
    .running(running),
    .emitted(emitted),
    .period_ticks(period_ticks),
    .high_ticks(high_ticks),
    .pulse_count(pulse_count),
    .mode(mode),
    .trigger_commit(trigger_commit),
    .trigger_start(trigger_start),
    .trigger_stop(trigger_stop),
    .S_AXI_AWADDR(axi_AWADDR),
    .S_AXI_AWPROT(axi_AWPROT),
    .S_AXI_AWVALID(axi_AWVALID),
    .S_AXI_AWREADY(axi_AWREADY),
    .S_AXI_WDATA(axi_WDATA),
    .S_AXI_WSTRB(axi_WSTRB),
    .S_AXI_WVALID(axi_WVALID),
    .S_AXI_WREADY(axi_WREADY),
    .S_AXI_BRESP(axi_BRESP),
    .S_AXI_BVALID(axi_BVALID),
    .S_AXI_BREADY(axi_BREADY),
    .S_AXI_ARADDR(axi_ARADDR),
    .S_AXI_ARPROT(axi_ARPROT),
    .S_AXI_ARVALID(axi_ARVALID),
    .S_AXI_ARREADY(axi_ARREADY),
    .S_AXI_RDATA(axi_RDATA),
    .S_AXI_RRESP(axi_RRESP),
    .S_AXI_RVALID(axi_RVALID),
    .S_AXI_RREADY(axi_RREADY)
);
assign tx_tdata = ctrl_data;
assign tx_tvalid = ctrl_valid;
assign tx_tlast = ctrl_last;
assign ctrl_ready = tx_tready;
assign tx_tkeep = 8'hff;
endmodule
