`timescale 1ns / 1ns

import axi_vip_pkg::*;
import test_design_axi_vip_0_0_pkg::*;

module tb_display_controller;
  reg clk;
  reg reset;

  assign #5 clk = ~clk;

  test_design_wrapper dut (
      .clk_100MHz (clk),
      .reset_rtl_0(reset)
  );

  test_design_axi_vip_0_0_slv_mem_t agent;

  initial begin
    agent = new("axi_slave_agent", dut.test_design_i.axi_vip_0.inst.IF);
    agent.start_slave();

    clk   = 1;
    reset = 0;
    #10 reset = 1;
    #10 reset = 0;
  end

endmodule
