`timescale 1ns/1ps
// Seven complementary LVCMOS33 pairs (five trigger copies). These are not LVDS electrical drivers.
module signal_outputs (
    input wire clk,
    input wire trigger_level,
    input wire direction_level,
    output wire clock_p,
    output wire clock_n,
    output wire [4:0] trigger_p,
    output wire [4:0] trigger_n,
    output wire direction_p,
    output wire direction_n
);
    ODDR #(.DDR_CLK_EDGE("SAME_EDGE")) clock_positive (
        .Q(clock_p),
        .C(clk),
        .CE(1'b1),
        .D1(1'b1),
        .D2(1'b0),
        .R(1'b0),
        .S(1'b0)
    );
    ODDR #(.DDR_CLK_EDGE("SAME_EDGE")) clock_negative (
        .Q(clock_n),
        .C(clk),
        .CE(1'b1),
        .D1(1'b0),
        .D2(1'b1),
        .R(1'b0),
        .S(1'b0)
    );
    assign trigger_p = {5{trigger_level}};
    assign trigger_n = {5{~trigger_level}};
    assign direction_p = direction_level;
    assign direction_n = ~direction_level;
endmodule
