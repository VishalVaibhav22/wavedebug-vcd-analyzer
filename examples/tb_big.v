`timescale 1ns/1ns
module tb_big;
    reg clk = 0;
    reg rst = 1;
    wire [7:0] count;

    counter dut(.clk(clk), .rst(rst), .count(count));

    always #5 clk = ~clk;

    initial begin
        $dumpfile("big.vcd");
        $dumpvars(0, tb_big);
        #12 rst = 0;
        #6000000 $finish;
    end
endmodule
