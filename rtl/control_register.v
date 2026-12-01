`timescale 1ns / 1ps

// Reduced afs_v1 AXI4-Lite register bank. All logic uses S_AXI_ACLK.
module control_register (
    input                   S_AXI_ACLK,
    input                   S_AXI_ARESETN,
    input                   running,
    input [31:0]            emitted,
    output reg [31:0]       period_ticks,
    output reg [31:0]       high_ticks,
    output reg [31:0]       pulse_count,
    output reg [1:0]        mode,
    output reg              trigger_commit,
    output reg              trigger_start,
    output reg              trigger_stop,
    input [31:0]            S_AXI_AWADDR,
    input [2:0]             S_AXI_AWPROT,
    input                   S_AXI_AWVALID,
    output                  S_AXI_AWREADY,
    input [31:0]            S_AXI_WDATA,
    input [3:0]             S_AXI_WSTRB,
    input                   S_AXI_WVALID,
    output                  S_AXI_WREADY,
    output [1:0]            S_AXI_BRESP,
    output reg              S_AXI_BVALID,
    input                   S_AXI_BREADY,
    input [31:0]            S_AXI_ARADDR,
    input [2:0]             S_AXI_ARPROT,
    input                   S_AXI_ARVALID,
    output                  S_AXI_ARREADY,
    output reg [31:0]       S_AXI_RDATA,
    output [1:0]            S_AXI_RRESP,
    output reg              S_AXI_RVALID,
    input                   S_AXI_RREADY
);
// Preserve PD's AXI-Lite transaction handling; adapt only the business registers.
reg aw_pending;
reg w_pending;
reg [31:0] awaddr;
reg [31:0] wdata;
reg [3:0] wstrb;
wire address_valid = awaddr[31:10] == (32'h40000000 >> 10) && awaddr[1:0] == 0;
wire read_address_valid = S_AXI_ARADDR[31:10] == (32'h40000000 >> 10) && S_AXI_ARADDR[1:0] == 0;
wire [7:0] wr_addr = awaddr[9:2];
wire [7:0] rd_addr = S_AXI_ARADDR[9:2];
wire commit = aw_pending && w_pending && !S_AXI_BVALID;
assign S_AXI_AWREADY = !aw_pending && !S_AXI_BVALID;
assign S_AXI_WREADY = !w_pending && !S_AXI_BVALID;
assign S_AXI_ARREADY = !S_AXI_RVALID;
assign S_AXI_BRESP = 0;
assign S_AXI_RRESP = 0;
integer byte_index;

always @(posedge S_AXI_ACLK or negedge S_AXI_ARESETN)
    if (!S_AXI_ARESETN) begin
        period_ticks <= 50000;
        high_ticks <= 25000;
        pulse_count <= 1000;
        mode <= 0;
        trigger_commit <= 0;
        trigger_start <= 0;
        trigger_stop <= 0;
        aw_pending <= 0;
        w_pending <= 0;
        awaddr <= 0;
        wdata <= 0;
        wstrb <= 0;
        S_AXI_BVALID <= 0;
        S_AXI_RVALID <= 0;
        S_AXI_RDATA <= 0;
    end else begin
        trigger_commit <= 0;
        trigger_start <= 0;
        trigger_stop <= 0;
        if (S_AXI_AWVALID && S_AXI_AWREADY) begin
            aw_pending <= 1;
            awaddr <= S_AXI_AWADDR;
        end
        if (S_AXI_WVALID && S_AXI_WREADY) begin
            w_pending <= 1;
            wdata <= S_AXI_WDATA;
            wstrb <= S_AXI_WSTRB;
        end
        if (S_AXI_BVALID && S_AXI_BREADY)
            S_AXI_BVALID <= 0;
        if (commit) begin
            aw_pending <= 0;
            w_pending <= 0;
            S_AXI_BVALID <= 1;
            if (address_valid) begin
                if (!running)
                    for (byte_index=0; byte_index<4; byte_index=byte_index+1)
                        if (wstrb[byte_index])
                            case (wr_addr)
                                8'h10: period_ticks[byte_index*8 +: 8] <= wdata[byte_index*8 +: 8];
                                8'h11: high_ticks[byte_index*8 +: 8] <= wdata[byte_index*8 +: 8];
                                8'h12: pulse_count[byte_index*8 +: 8] <= wdata[byte_index*8 +: 8];
                                8'h13: if (byte_index == 0) mode <= wdata[1:0];
                                default: ;
                            endcase
                if (wstrb[0]) begin
                    if (!running && wr_addr == 8'h14)
                        trigger_commit <= period_ticks >= 17 && high_ticks >= 1 &&
                            high_ticks < period_ticks && (mode[0] || pulse_count != 0);
                    if (!running && wr_addr == 8'h15)
                        trigger_start <= 1;
                    if (wr_addr == 8'h16)
                        trigger_stop <= 1;
                end
            end
        end
        if (S_AXI_RVALID && S_AXI_RREADY)
            S_AXI_RVALID <= 0;
        if (S_AXI_ARVALID && S_AXI_ARREADY) begin
            S_AXI_RVALID <= 1;
            S_AXI_RDATA <= 0;
            if (read_address_valid)
                case (rd_addr)
                    8'h00: S_AXI_RDATA <= 32'h54524731;
                    8'h01: S_AXI_RDATA <= 32'h00010000;
                    8'h10: S_AXI_RDATA <= period_ticks;
                    8'h11: S_AXI_RDATA <= high_ticks;
                    8'h12: S_AXI_RDATA <= pulse_count;
                    8'h13: S_AXI_RDATA <= {30'b0,mode};
                    8'h20: S_AXI_RDATA <= {31'b0,running};
                    8'h21: S_AXI_RDATA <= emitted;
                    default: ;
                endcase
        end
    end
endmodule
