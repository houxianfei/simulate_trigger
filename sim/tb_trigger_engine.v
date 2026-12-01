`timescale 1ns/1ps
module tb_trigger_engine;
    reg clk = 0;
    always #10 clk = ~clk;
    reg rst_n = 0;
    reg commit = 0;
    reg start = 0;
    reg stop = 0;
    reg [31:0] requested_period = 17;
    reg [31:0] requested_high = 3;
    reg [31:0] requested_count = 2;
    reg requested_continuous = 0;
    reg requested_reverse = 1;
    wire trigger;
    wire direction;
    wire running;
    wire [31:0] emitted, period, high_ticks, target_count;
    wire continuous;
    integer rises = 0;
    trigger_engine dut(
        .clk(clk), .rst_n(rst_n), .commit(commit), .start(start), .stop(stop),
        .requested_period(requested_period), .requested_high(requested_high),
        .requested_count(requested_count),
        .requested_continuous(requested_continuous),
        .requested_reverse(requested_reverse), .trigger(trigger),
        .direction(direction), .running(running), .emitted(emitted),
        .period(period), .high_ticks(high_ticks), .target_count(target_count),
        .continuous(continuous));
    always @(posedge trigger) rises = rises + 1;
    initial begin
        #25 rst_n = 1;
        @(negedge clk) commit = 1;
        @(negedge clk) commit = 0;
        @(negedge clk) start = 1;
        @(negedge clk) start = 0;
        repeat (40) @(negedge clk);
        if (running || emitted != 2 || rises != 2 || trigger || !direction)
            $fatal(1, "finite pulse test failed");
        requested_continuous = 1;
        @(negedge clk) commit = 1;
        @(negedge clk) commit = 0;
        @(negedge clk) start = 1;
        @(negedge clk) start = 0;
        repeat (5) @(negedge clk);
        stop = 1;
        @(negedge clk) stop = 0;
        repeat (4) @(negedge clk);
        if (running || trigger)
            $fatal(1, "stop test failed");
        requested_continuous = 0;
        requested_count = 1;
        requested_high = 1;
        @(negedge clk) commit = 1;
        @(negedge clk) commit = 0;
        @(negedge clk) start = 1;
        @(negedge clk) start = 0;
        repeat (3) @(negedge clk);
        if (running || trigger || emitted != 1)
            $fatal(1, "single minimum-width pulse failed");
        rst_n = 0;
        #1;
        if (running || trigger || emitted != 0 || direction)
            $fatal(1, "reset failed");
        $display("PASS trigger_engine");
        $finish;
    end
endmodule
