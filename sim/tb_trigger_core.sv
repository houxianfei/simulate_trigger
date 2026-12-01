`timescale 1ns/1ps
module tb_trigger_core;
reg clk=0;
always #10 clk=~clk;
reg rst_n=0;
reg [63:0] rx_tdata=0;
reg [7:0] rx_tkeep=0;
reg rx_tvalid=0;
wire rx_tready;
wire [63:0] tx_tdata;
wire [7:0] tx_tkeep;
wire tx_tvalid,tx_tlast;
reg tx_tready=0;
reg running=0;
reg [31:0] emitted=0;
wire [31:0] period_ticks,high_ticks,pulse_count;
wire [1:0] mode;
wire trigger_commit,trigger_start,trigger_stop;
trigger_core dut(.*);
task send(input [63:0] data,input [7:0] keep);
    @(negedge clk);
    rx_tdata=data;
    rx_tkeep=keep;
    rx_tvalid=1;
    do @(posedge clk); while(!rx_tready);
    @(negedge clk);
    rx_tvalid=0;
endtask
task receive(input [31:0] expected);
    wait(tx_tvalid);
    repeat(5) begin
        @(negedge clk);
        if (!tx_tvalid || tx_tdata !== {expected,expected} || tx_tkeep!==8'hff || !tx_tlast)
            $fatal(1,"control reply/backpressure failed %h",tx_tdata);
    end
    tx_tready=1;
    @(negedge clk);
    tx_tready=0;
endtask
initial begin
    repeat(4) @(negedge clk);
    rst_n=1;
    // Golden read identity vector split at an arbitrary USB boundary.
    send(64'h00000000000002aa,8'h03);
    send(64'h0000750000000000,8'h3f);
    receive(32'h54524731);
    // Corrupt CRC: must have no response, following valid write must work.
    send(64'h74000000000002aa,8'hff);
    repeat(30) @(negedge clk);
    if(tx_tvalid) $fatal(1,"CRC error was accepted");
    send(64'h99000000111001aa,8'hff);
    send(64'hd7000000001002aa,8'hff);
    receive(17);
    $display("PASS trigger_core");
    $finish;
end
initial begin
    #100000;
    $fatal(1,"core test timeout");
end
endmodule
