`timescale 1ns / 1ps
module tb_control_register;
reg S_AXI_ACLK=0,S_AXI_ARESETN=0;
always #10 S_AXI_ACLK=~S_AXI_ACLK;
reg running=0;
reg [31:0] emitted=0;
wire [31:0] period_ticks,high_ticks,pulse_count;
wire [1:0] mode;
wire trigger_commit,trigger_start,trigger_stop;
integer commits=0,starts=0,stops=0;
always @(negedge S_AXI_ACLK) begin
    if(trigger_commit) commits=commits+1;
    if(trigger_start) starts=starts+1;
    if(trigger_stop) stops=stops+1;
end
reg [31:0] S_AXI_AWADDR=0,S_AXI_WDATA=0,S_AXI_ARADDR=0;
reg [2:0] S_AXI_AWPROT=0,S_AXI_ARPROT=0;
reg [3:0] S_AXI_WSTRB=0;
reg S_AXI_AWVALID=0,S_AXI_WVALID=0,S_AXI_BREADY=0,S_AXI_ARVALID=0,S_AXI_RREADY=0;
wire S_AXI_AWREADY,S_AXI_WREADY,S_AXI_BVALID,S_AXI_ARREADY,S_AXI_RVALID;
wire [1:0] S_AXI_BRESP,S_AXI_RRESP;
wire [31:0] S_AXI_RDATA;
control_register dut (.*);
task aw(input [31:0] address);
    begin
        @(negedge S_AXI_ACLK); S_AXI_AWADDR=address; S_AXI_AWVALID=1;
        do @(posedge S_AXI_ACLK); while(!S_AXI_AWREADY);
        @(negedge S_AXI_ACLK); S_AXI_AWVALID=0;
    end
endtask
task wd(input [31:0] value,input [3:0] strobe);
    begin
        @(negedge S_AXI_ACLK); S_AXI_WDATA=value; S_AXI_WSTRB=strobe; S_AXI_WVALID=1;
        do @(posedge S_AXI_ACLK); while(!S_AXI_WREADY);
        @(negedge S_AXI_ACLK); S_AXI_WVALID=0;
    end
endtask
task response;
    begin
        wait(S_AXI_BVALID);
        repeat(5) begin
            @(negedge S_AXI_ACLK);
            if(!S_AXI_BVALID || S_AXI_BRESP!==0) $fatal(1,"write response not held");
        end
        S_AXI_BREADY=1;
        @(negedge S_AXI_ACLK); S_AXI_BREADY=0;
    end
endtask
task rd(input [31:0] address,input [31:0] expected);
    begin
        @(negedge S_AXI_ACLK); S_AXI_ARADDR=address; S_AXI_ARVALID=1;
        do @(posedge S_AXI_ACLK); while(!S_AXI_ARREADY);
        @(negedge S_AXI_ACLK); S_AXI_ARVALID=0;
        repeat(5) begin
            @(negedge S_AXI_ACLK);
            if(!S_AXI_RVALID || S_AXI_RDATA!==expected || S_AXI_RRESP!==0) $fatal(1,"AXI read %h: %h expected %h",address,S_AXI_RDATA,expected);
        end
        S_AXI_RREADY=1;
        @(negedge S_AXI_ACLK); S_AXI_RREADY=0;
    end
endtask
initial begin
    repeat(4) @(negedge S_AXI_ACLK);
    S_AXI_ARESETN=1;
    rd(32'h40000000,32'h54524731);
    rd(32'h40000040,50000);
    fork aw(32'h40000040); begin repeat(3) @(negedge S_AXI_ACLK); wd(17,4'hf); end join
    response;
    rd(32'h40000040,17);
    fork wd(9,4'hf); begin repeat(3) @(negedge S_AXI_ACLK); aw(32'h40000044); end join
    response;
    rd(32'h40000044,9);
    fork aw(32'h40000050); wd(0,4'h1); join
    response;
    if(commits != 1) $fatal(1,"valid commit pulse missing");
    fork aw(32'h40000044); wd(0,4'hf); join
    response;
    fork aw(32'h40000050); wd(0,4'h1); join
    response;
    if(commits != 1) $fatal(1,"invalid commit accepted");
    fork aw(32'h40000054); wd(0,4'h1); join
    response;
    if(starts != 1) $fatal(1,"start pulse missing");
    fork aw(32'h40000048); wd(32'h12345678,4'h5); join
    response;
    rd(32'h40000048,32'h00340378);
    running=1;
    fork aw(32'h40000040); wd(99,4'hf); join
    response;
    rd(32'h40000040,17);
    fork aw(32'h40000054); wd(0,4'h1); join
    response;
    if(starts != 1) $fatal(1,"running start accepted");
    fork aw(32'h40000058); wd(0,4'h1); join
    response;
    if(stops != 1) $fatal(1,"stop pulse missing");
    emitted=7;
    rd(32'h40000084,7);
    fork aw(32'h40000000); wd(0,4'hf); join
    response;
    rd(32'h40000000,32'h54524731);
    rd(32'h400003fc,0);
    $display("PASS control_register");
    $finish;
end
initial begin
    #100000;
    $fatal(1,"register test timeout");
end
endmodule
