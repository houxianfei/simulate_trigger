`timescale 1ns/1ps
module trigger_engine(
    input wire clk,
    input wire rst_n,
    input wire commit,
    input wire start,
    input wire stop,
    input wire [31:0] requested_period,
    input wire [31:0] requested_high,
    input wire [31:0] requested_count,
    input wire requested_continuous,
    input wire requested_reverse,
    output reg trigger,
    output reg direction,
    output reg running,
    output reg [31:0] emitted,
    output reg [31:0] period,
    output reg [31:0] high_ticks,
    output reg [31:0] target_count,
    output reg continuous
);
    reg [31:0] phase;
    reg stopping;
    always @(posedge clk or negedge rst_n) begin
        if (!rst_n) begin
            trigger <= 0;
            direction <= 0;
            running <= 0;
            emitted <= 0;
            period <= 50000;
            high_ticks <= 25000;
            target_count <= 1000;
            continuous <= 0;
            phase <= 0;
            stopping <= 0;
        end else if (commit && !running) begin
            if (requested_period >= 17 && requested_high >= 1 &&
                requested_high < requested_period &&
                (requested_continuous || requested_count != 0)) begin
                period <= requested_period;
                high_ticks <= requested_high;
                target_count <= requested_count;
                continuous <= requested_continuous;
                direction <= requested_reverse;
            end
        end else if (start && !running) begin
            emitted <= 0;
            phase <= 0;
            trigger <= 1;
            running <= 1;
            stopping <= 0;
        end else if (running) begin
            if (stop)
                stopping <= 1;
            if (stop && !trigger) begin
                running <= 0;
                stopping <= 0;
            end
            if (phase == high_ticks - 1) begin
                trigger <= 0;
                emitted <= emitted + 1'b1;
                if (stopping || stop || (!continuous && emitted + 1'b1 == target_count)) begin
                    running <= 0;
                    stopping <= 0;
                end
            end
            if (phase == period - 1) begin
                phase <= 0;
                if (running && !stopping && !stop &&
                    (continuous || emitted < target_count))
                    trigger <= 1;
            end else begin
                phase <= phase + 1'b1;
            end
        end
    end
endmodule
