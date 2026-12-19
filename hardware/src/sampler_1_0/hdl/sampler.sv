
`timescale 1 ns / 1 ps

module sampler #(
    parameter integer C_S_AXI_DATA_WIDTH = 32,
    parameter integer C_S_AXI_ADDR_WIDTH = 32,

    parameter integer C_M_AXI_BURST_LEN = 16,
    parameter integer C_M_AXI_ID_WIDTH = 1,
    parameter integer C_M_AXI_ADDR_WIDTH = 32,
    parameter integer C_M_AXI_DATA_WIDTH = 32,
    parameter integer C_M_AXI_AWUSER_WIDTH = 0,
    parameter integer C_M_AXI_ARUSER_WIDTH = 0,
    parameter integer C_M_AXI_WUSER_WIDTH = 0,
    parameter integer C_M_AXI_RUSER_WIDTH = 0,
    parameter integer C_M_AXI_BUSER_WIDTH = 0
) (
    input logic s_axi_aclk,
    input logic s_axi_aresetn,
    input logic [C_S_AXI_ADDR_WIDTH-1 : 0] s_axi_awaddr,
    input logic [2 : 0] s_axi_awprot,
    input logic s_axi_awvalid,
    output logic s_axi_awready,
    input logic [C_S_AXI_DATA_WIDTH-1 : 0] s_axi_wdata,
    input logic [(C_S_AXI_DATA_WIDTH/8)-1 : 0] s_axi_wstrb,
    input logic s_axi_wvalid,
    output logic s_axi_wready,
    output logic [1 : 0] s_axi_bresp,
    output logic s_axi_bvalid,
    input logic s_axi_bready,
    input logic [C_S_AXI_ADDR_WIDTH-1 : 0] s_axi_araddr,
    input logic [2 : 0] s_axi_arprot,
    input logic s_axi_arvalid,
    output logic s_axi_arready,
    output logic [C_S_AXI_DATA_WIDTH-1 : 0] s_axi_rdata,
    output logic [1 : 0] s_axi_rresp,
    output logic s_axi_rvalid,
    input logic s_axi_rready,

    input logic m_axi_aclk,
    input logic m_axi_aresetn,
    output logic [C_M_AXI_ID_WIDTH-1 : 0] m_axi_awid,
    output logic [C_M_AXI_ADDR_WIDTH-1 : 0] m_axi_awaddr,
    output logic [7 : 0] m_axi_awlen,
    output logic [2 : 0] m_axi_awsize,
    output logic [1 : 0] m_axi_awburst,
    output logic m_axi_awlock,
    output logic [3 : 0] m_axi_awcache,
    output logic [2 : 0] m_axi_awprot,
    output logic [3 : 0] m_axi_awqos,
    output logic [C_M_AXI_AWUSER_WIDTH-1 : 0] m_axi_awuser,
    output logic m_axi_awvalid,
    input logic m_axi_awready,
    output logic [C_M_AXI_DATA_WIDTH-1 : 0] m_axi_wdata,
    output logic [C_M_AXI_DATA_WIDTH/8-1 : 0] m_axi_wstrb,
    output logic m_axi_wlast,
    output logic [C_M_AXI_WUSER_WIDTH-1 : 0] m_axi_wuser,
    output logic m_axi_wvalid,
    input logic m_axi_wready,
    input logic [C_M_AXI_ID_WIDTH-1 : 0] m_axi_bid,
    input logic [1 : 0] m_axi_bresp,
    input logic [C_M_AXI_BUSER_WIDTH-1 : 0] m_axi_buser,
    input logic m_axi_bvalid,
    output logic m_axi_bready,
    output logic [C_M_AXI_ID_WIDTH-1 : 0] m_axi_arid,
    output logic [C_M_AXI_ADDR_WIDTH-1 : 0] m_axi_araddr,
    output logic [7 : 0] m_axi_arlen,
    output logic [2 : 0] m_axi_arsize,
    output logic [1 : 0] m_axi_arburst,
    output logic m_axi_arlock,
    output logic [3 : 0] m_axi_arcache,
    output logic [2 : 0] m_axi_arprot,
    output logic [3 : 0] m_axi_arqos,
    output logic [C_M_AXI_ARUSER_WIDTH-1 : 0] m_axi_aruser,
    output logic m_axi_arvalid,
    input logic m_axi_arready,
    input logic [C_M_AXI_ID_WIDTH-1 : 0] m_axi_rid,
    input logic [C_M_AXI_DATA_WIDTH-1 : 0] m_axi_rdata,
    input logic [1 : 0] m_axi_rresp,
    input logic m_axi_rlast,
    input logic [C_M_AXI_RUSER_WIDTH-1 : 0] m_axi_ruser,
    input logic m_axi_rvalid,
    output logic m_axi_rready,

    output logic interrupt
);
  typedef enum logic [1:0] {
    NO_TRIGGER,
    PRE_TRIGGER,
    TRIGGERED,
    POST_TRIGGER
  } trigger_state_t;
  trigger_state_t                            trigger_state;

  logic                                      sample_en;
  logic           [  C_S_AXI_DATA_WIDTH-1:0] cache_base;
  logic           [                    31:0] trigger_pos;
  logic           [                    31:0] sample_size;
  logic                                      irq_en;
  logic                                      irq_status;

  logic           [  C_M_AXI_DATA_WIDTH-1:0] sample_data;
  logic                                      data_valid;
  logic                                      trigger;

  logic           [C_S_AXI_ADDR_WIDTH-1 : 0] axi_awaddr;
  logic                                      aw_en;
  logic           [C_S_AXI_ADDR_WIDTH-1 : 0] axi_araddr;

  logic           [C_M_AXI_ADDR_WIDTH-1 : 0] write_index;
  logic           [                    31:0] cache_index;

  assign interrupt = irq_status && irq_en;

  writer #(
      .C_M_AXI_BURST_LEN(C_M_AXI_BURST_LEN),
      .C_M_AXI_ID_WIDTH(C_M_AXI_ID_WIDTH),
      .C_M_AXI_ADDR_WIDTH(C_M_AXI_ADDR_WIDTH),
      .C_M_AXI_DATA_WIDTH(C_M_AXI_DATA_WIDTH),
      .C_M_AXI_AWUSER_WIDTH(C_M_AXI_AWUSER_WIDTH),
      .C_M_AXI_ARUSER_WIDTH(C_M_AXI_ARUSER_WIDTH),
      .C_M_AXI_WUSER_WIDTH(C_M_AXI_WUSER_WIDTH),
      .C_M_AXI_RUSER_WIDTH(C_M_AXI_RUSER_WIDTH),
      .C_M_AXI_BUSER_WIDTH(C_M_AXI_BUSER_WIDTH)
  ) writer (
      .m_axi_aclk(m_axi_aclk),
      .m_axi_aresetn(m_axi_aresetn),
      .m_axi_awid(m_axi_awid),
      .m_axi_awaddr(m_axi_awaddr),
      .m_axi_awlen(m_axi_awlen),
      .m_axi_awsize(m_axi_awsize),
      .m_axi_awburst(m_axi_awburst),
      .m_axi_awlock(m_axi_awlock),
      .m_axi_awcache(m_axi_awcache),
      .m_axi_awprot(m_axi_awprot),
      .m_axi_awqos(m_axi_awqos),
      .m_axi_awuser(m_axi_awuser),
      .m_axi_awvalid(m_axi_awvalid),
      .m_axi_awready(m_axi_awready),
      .m_axi_wdata(m_axi_wdata),
      .m_axi_wstrb(m_axi_wstrb),
      .m_axi_wlast(m_axi_wlast),
      .m_axi_wuser(m_axi_wuser),
      .m_axi_wvalid(m_axi_wvalid),
      .m_axi_wready(m_axi_wready),
      .m_axi_bid(m_axi_bid),
      .m_axi_bresp(m_axi_bresp),
      .m_axi_buser(m_axi_buser),
      .m_axi_bvalid(m_axi_bvalid),
      .m_axi_bready(m_axi_bready),
      .m_axi_arid(m_axi_arid),
      .m_axi_araddr(m_axi_araddr),
      .m_axi_arlen(m_axi_arlen),
      .m_axi_arsize(m_axi_arsize),
      .m_axi_arburst(m_axi_arburst),
      .m_axi_arlock(m_axi_arlock),
      .m_axi_arcache(m_axi_arcache),
      .m_axi_arprot(m_axi_arprot),
      .m_axi_arqos(m_axi_arqos),
      .m_axi_aruser(m_axi_aruser),
      .m_axi_arvalid(m_axi_arvalid),
      .m_axi_arready(m_axi_arready),
      .m_axi_rid(m_axi_rid),
      .m_axi_rdata(m_axi_rdata),
      .m_axi_rresp(m_axi_rresp),
      .m_axi_rlast(m_axi_rlast),
      .m_axi_ruser(m_axi_ruser),
      .m_axi_rvalid(m_axi_rvalid),
      .m_axi_rready(m_axi_rready),

      .sample_en  (sample_en),
      .cache_base (cache_base),
      .sample_size(sample_size),
      .sample_data(sample_data),
      .data_valid (data_valid),
      .write_index(write_index),
      .cache_index(cache_index)
  );

  logic [31:0] counter;

  always @(posedge m_axi_aclk) begin
    if (m_axi_aresetn == 0) begin
      counter <= 0;
      sample_data <= 0;
      data_valid <= 0;
      trigger <= 0;
    end else if (sample_en == 0) begin
      counter <= 0;
      sample_data <= 0;
      data_valid <= 0;
    end else begin
      if (sample_data == 16384) trigger <= 1;
      else trigger <= 0;

      if (counter == 9) begin
        counter <= 0;
        sample_data <= (sample_data + 1) % 65536;
        data_valid <= 1;
      end else begin
        counter <= counter + 1;
        data_valid <= 0;
      end
    end
  end

  always @(posedge s_axi_aclk) begin
    if (s_axi_aresetn == 1'b0) begin
      s_axi_awready <= 1'b0;
      aw_en <= 1'b1;
    end else if (~s_axi_awready && s_axi_awvalid && s_axi_wvalid && aw_en) begin
      s_axi_awready <= 1'b1;
      aw_en <= 1'b0;
    end else if (s_axi_bready && s_axi_bvalid) begin
      aw_en <= 1'b1;
      s_axi_awready <= 1'b0;
    end else s_axi_awready <= 1'b0;
  end

  always @(posedge s_axi_aclk) begin
    if (s_axi_aresetn == 1'b0) begin
      axi_awaddr <= 0;
    end else if (~s_axi_awready && s_axi_awvalid && s_axi_wvalid && aw_en) begin
      axi_awaddr <= s_axi_awaddr;
    end
  end

  always @(posedge s_axi_aclk) begin
    if (s_axi_aresetn == 1'b0) begin
      s_axi_wready <= 1'b0;
    end else if (~s_axi_wready && s_axi_awvalid && s_axi_wvalid && aw_en) begin
      s_axi_wready <= 1'b1;
    end else begin
      s_axi_wready <= 1'b0;
    end
  end

  always @(posedge s_axi_aclk) begin
    if (s_axi_aresetn == 1'b0) begin
      sample_en <= 0;
      cache_base <= 0;
      trigger_pos <= {NO_TRIGGER, 30'd0};
      sample_size <= 0;
      irq_en <= 0;
      irq_status <= 0;
    end else if (s_axi_wready && s_axi_wvalid && s_axi_awready && s_axi_awvalid) begin
      case (axi_awaddr[7:0])
        8'd0: if (s_axi_wstrb[0] == 1) sample_en <= s_axi_wdata[0];
        8'd4: begin
          for (integer i = 0; i <= (C_S_AXI_DATA_WIDTH / 8) - 1; i = i + 1) begin
            if (s_axi_wstrb[i] == 1) cache_base[(i*8)+:8] <= s_axi_wdata[(i*8)+:8];
          end
        end
        8'd8: begin
          for (integer i = 0; i <= (C_S_AXI_DATA_WIDTH / 8) - 1; i = i + 1) begin
            if (s_axi_wstrb[i] == 1) trigger_pos[(i*8)+:8] <= s_axi_wdata[(i*8)+:8];
          end
        end
        8'd12: begin
          for (integer i = 0; i <= (C_S_AXI_DATA_WIDTH / 8) - 1; i = i + 1) begin
            if (s_axi_wstrb[i] == 1) sample_size[(i*8)+:8] <= s_axi_wdata[(i*8)+:8];
          end
        end
        8'd16: if (s_axi_wstrb[0] == 1) irq_en <= s_axi_wdata[0];
        8'd20: if (s_axi_wstrb[0] == 1) irq_status <= s_axi_wdata[0];
        default: ;
      endcase
    end else begin
      case (trigger_pos[31:30])
        NO_TRIGGER: trigger_pos <= {PRE_TRIGGER, cache_index[1:0], write_index[27:0]};
        PRE_TRIGGER: begin
          if (trigger && (trigger_pos[29:28] + 1) % 3 == cache_index)
            trigger_pos <= {TRIGGERED, cache_index[1:0], write_index[27:0]};
          else if (m_axi_wvalid && m_axi_wready && write_index == sample_size - 1)
            trigger_pos[29:28] <= cache_index[1:0];
        end
        TRIGGERED: begin
          if((trigger_pos[29:28] + 1) % 3 == cache_index
              && m_axi_wvalid && m_axi_wready && write_index == sample_size - 1)begin
            sample_en <= 0;
            irq_status <= 1;
            trigger_pos[31:30] <= POST_TRIGGER;
          end
        end
        POST_TRIGGER: if (sample_en) trigger_pos[31:30] <= NO_TRIGGER;
        default: ;
      endcase
    end
  end

  always @(posedge s_axi_aclk) begin
    if (s_axi_aresetn == 1'b0) begin
      s_axi_bvalid <= 0;
      s_axi_bresp  <= 2'b0;
    end else if (~s_axi_bvalid
                && s_axi_awready && s_axi_awvalid &&  s_axi_wready && s_axi_wvalid) begin
      s_axi_bvalid <= 1'b1;
      s_axi_bresp  <= 2'b0;
    end else if (s_axi_bready && s_axi_bvalid) s_axi_bvalid <= 1'b0;
  end

  always @(posedge s_axi_aclk) begin
    if (s_axi_aresetn == 1'b0) begin
      s_axi_arready <= 1'b0;
      axi_araddr <= 32'b0;
    end else if (~s_axi_arready && s_axi_arvalid) begin
      s_axi_arready <= 1'b1;
      axi_araddr <= s_axi_araddr;
    end else s_axi_arready <= 1'b0;
  end

  always @(posedge s_axi_aclk) begin
    if (s_axi_aresetn == 1'b0) begin
      s_axi_rvalid <= 0;
      s_axi_rresp  <= 0;
    end else if (s_axi_arready && s_axi_arvalid && ~s_axi_rvalid) begin
      s_axi_rvalid <= 1'b1;
      s_axi_rresp  <= 2'b0;
    end else if (s_axi_rvalid && s_axi_rready) s_axi_rvalid <= 1'b0;
  end

  always @(posedge s_axi_aclk) begin
    if (s_axi_aresetn == 1'b0) begin
      s_axi_rdata <= 0;
    end else if (s_axi_arready & s_axi_arvalid & ~s_axi_rvalid) begin
      case (axi_araddr[7:0])
        8'd0: s_axi_rdata <= sample_en;
        8'd4: s_axi_rdata <= cache_base;
        8'd8: s_axi_rdata <= trigger_pos;
        8'd12: s_axi_rdata <= sample_size;
        8'd16: s_axi_rdata <= irq_en;
        8'd20: s_axi_rdata <= irq_status;
        default: s_axi_rdata <= 0;
      endcase
    end
  end

endmodule
