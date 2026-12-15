`timescale 1ns/1ns
module tb;
    reg clk = 0;
    reg rst = 1;
    wire [7:0] count;

    counter dut(.clk(clk), .rst(rst), .count(count));

    always #5 clk = ~clk;

    initial begin
        $dumpfile("sample.vcd");
        $dumpvars(0, tb);
        #12 rst = 0;
        #188 $finish;
    end
endmodule
