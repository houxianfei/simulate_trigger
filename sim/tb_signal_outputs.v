`timescale 1ns/1ps
module tb_signal_outputs;
    reg clk = 0;
    always #10 clk = ~clk;
    reg trigger_level = 0;
    reg direction_level = 0;
    wire clock_p;
    wire clock_n;
    wire [4:0] trigger_p;
    wire [4:0] trigger_n;
    wire direction_p;
    wire direction_n;
    signal_outputs dut (
        .clk(clk),
        .trigger_level(trigger_level),
        .direction_level(direction_level),
        .clock_p(clock_p),
        .clock_n(clock_n),
        .trigger_p(trigger_p),
        .trigger_n(trigger_n),
        .direction_p(direction_p),
        .direction_n(direction_n)
    );
    task check_trigger;
        begin
            if (trigger_p !== {5{trigger_level}} || trigger_n !== {5{~trigger_level}})
                $fatal(1,"all five trigger pairs must match input and complement");
        end
    endtask
    integer index;
    initial begin
        #1;
        check_trigger;
        // No clock edge is needed for a trigger copy to follow its source.
        #2; trigger_level = 1;
        #1; check_trigger;
        #2; trigger_level = 0;
        #1; check_trigger;
        #193;
        for (index = 0; index < 12; index = index + 1) begin
            @(posedge clk);
            #1;
            check_trigger;
            if (clock_p !== 1 || clock_n !== 0)
                $fatal(1,"clock rising-edge polarity");
            @(negedge clk);
            trigger_level = index % 2;
            direction_level = (index / 2) % 2;
            #1;
            if (clock_p !== 0 || clock_n !== 1)
                $fatal(1,"clock falling-edge polarity");
            if (trigger_p !== {5{trigger_level}} || trigger_n !== {5{~trigger_level}})
                $fatal(1,"trigger complementary output");
            if (direction_p !== direction_level || direction_n !== !direction_level)
                $fatal(1,"direction complementary output");
        end
        // Idle/Stop/reset source level must leave every P low and every N high.
        trigger_level = 0;
        #1; check_trigger;
        repeat (4) begin
            @(posedge clk); #1; check_trigger;
            @(negedge clk); #1; check_trigger;
        end
        $display("PASS signal_outputs");
        $finish;
    end
    initial begin
        #10000;
        $fatal(1,"output test timeout");
    end
endmodule
