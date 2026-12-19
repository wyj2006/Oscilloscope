`timescale 1ns / 1ns

import axi_vip_pkg::*;
import test_design_axi_vip_0_0_pkg::*;
import test_design_axi_vip_1_0_pkg::*;

module tb_sampler;
  logic clk;
  logic reset;

  xil_axi_prot_t prot = 0;
  xil_axi_resp_t resp;

  assign #5 clk = ~clk;

  test_design_wrapper dut (
      .clk_100MHz (clk),
      .reset_rtl_0(reset)
  );

  test_design_axi_vip_1_0_mst_t mst_agent;
  test_design_axi_vip_0_0_slv_mem_t slv_agent;

  initial begin
    mst_agent = new("axi_master_agent", dut.test_design_i.axi_vip_1.inst.IF);
    mst_agent.start_master();

    slv_agent = new("axi_slave_agent", dut.test_design_i.axi_vip_0.inst.IF);
    slv_agent.start_slave();

    clk   = 1;
    reset = 0;
    #10 reset = 1;
    #10 reset = 0;

    #2000;

    mst_agent.AXI4LITE_WRITE_BURST(32'h44A1_000C, prot, 32'd1024, resp);  // sample_size
    mst_agent.AXI4LITE_WRITE_BURST(32'h44A1_0000, prot, 32'h1, resp);  // sample_en
    mst_agent.AXI4LITE_WRITE_BURST(32'h44A1_0010, prot, 32'h1, resp);  // irq_en

    forever begin
      @(posedge dut.test_design_i.sampler_0.inst.irq_status);
      $stop;
      #10000;
      mst_agent.AXI4LITE_WRITE_BURST(32'h44A1_0000, prot, 32'h1, resp);  // sample_en
      mst_agent.AXI4LITE_WRITE_BURST(32'h44A1_0014, prot, 32'h0, resp);  // irq_status
    end
  end

endmodule
