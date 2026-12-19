
`timescale 1 ns / 1 ps

module writer #(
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

    input logic sample_en,
    input logic [C_M_AXI_DATA_WIDTH-1:0] cache_base,
    input logic [C_M_AXI_DATA_WIDTH-1:0] sample_size,
    input logic [C_M_AXI_DATA_WIDTH-1:0] sample_data,
    input logic data_valid,
    output logic [C_M_AXI_ADDR_WIDTH-1 : 0] write_index,
    output logic [31:0] cache_index
);

  function automatic integer clogb2(input integer bit_depth);
    for (clogb2 = 0; bit_depth > 0; clogb2 = clogb2 + 1) bit_depth = bit_depth >> 1;
  endfunction

  typedef enum {
    IDLE,
    RDATA,
    WAIT
  } state_t;
  state_t state;

  parameter integer C_TRANSACTIONS_NUM = clogb2(C_M_AXI_BURST_LEN - 1);

  logic need_aw;
  logic [C_M_AXI_ADDR_WIDTH-1 : 0] axi_awaddr;
  logic [C_TRANSACTIONS_NUM+2 : 0] burst_size_bytes;

  logic [14:0] addra;
  logic [14:0] addrb;
  logic enb;

  //只写不读
  assign m_axi_rvalid = 0;
  assign m_axi_rready = 0;

  assign m_axi_awid = 'b0;
  assign m_axi_awaddr = cache_base
                        + cache_index * sample_size * C_M_AXI_DATA_WIDTH / 8
                        + axi_awaddr;
  assign m_axi_awlen = C_M_AXI_BURST_LEN - 1;
  assign m_axi_awsize = clogb2((C_M_AXI_DATA_WIDTH / 8) - 1);
  assign m_axi_awburst = 2'b01;
  assign m_axi_awlock = 1'b0;
  assign m_axi_awcache = 4'b0010;
  assign m_axi_awprot = 3'h0;
  assign m_axi_awqos = 4'h0;
  assign m_axi_awuser = 'b1;
  assign m_axi_wstrb = {(C_M_AXI_DATA_WIDTH / 8) {1'b1}};
  assign m_axi_wuser = 'b0;
  assign m_axi_bready = 1;
  assign m_axi_wlast = m_axi_wvalid && write_index % C_M_AXI_BURST_LEN == C_M_AXI_BURST_LEN - 1;
  assign burst_size_bytes = C_M_AXI_BURST_LEN * C_M_AXI_DATA_WIDTH / 8;

  blk_mem_gen bram (
      .addra(addra),
      .clka (m_axi_aclk),
      .dina (sample_data),
      .ena  (data_valid),
      .wea  (1'b1),

      .addrb(addrb),
      .clkb (m_axi_aclk),
      .doutb(m_axi_wdata),
      .enb  (enb)
  );

  always @(posedge m_axi_aclk) begin
    if (m_axi_aresetn == 0) addra <= 0;
    else if (data_valid) addra <= addra + 1;
  end

  always @(posedge m_axi_aclk) begin
    if (m_axi_aresetn == 0) need_aw <= 1;
    else if (~need_aw && m_axi_wlast) need_aw <= 1;
    else if (~m_axi_awvalid && need_aw && sample_en) need_aw <= 0;
  end

  always @(posedge m_axi_aclk) begin
    if (m_axi_aresetn == 0) begin
      axi_awaddr <= 0;
      m_axi_awvalid <= 0;
    end else if (~m_axi_awvalid && need_aw && sample_en) begin
      m_axi_awvalid <= 1;  //比m_axi_wlast晚两拍
    end else if (m_axi_wvalid && m_axi_wready && write_index == sample_size - 1) axi_awaddr <= 0;
    else if (m_axi_awvalid && m_axi_awready) begin
      axi_awaddr <= axi_awaddr + burst_size_bytes;
      m_axi_awvalid <= 0;
    end
  end

  always @(posedge m_axi_aclk) begin
    if (m_axi_aresetn == 0) begin
      cache_index <= 0;
      write_index <= 0;
    end else if (m_axi_wvalid && m_axi_wready && write_index == sample_size - 1) begin
      write_index <= 0;
      cache_index <= (cache_index + 1) % 3;
    end else if (m_axi_wvalid && m_axi_wready) write_index <= write_index + 1;
  end

  always @(posedge m_axi_aclk) begin
    if (m_axi_aresetn == 0) begin
      enb <= 0;
      addrb <= 0;
      state <= IDLE;
      m_axi_wvalid <= 0;
    end else begin
      case (state)
        IDLE: begin
          if (addrb != addra && sample_en) begin
            enb   <= 1;
            state <= RDATA;
          end
        end
        RDATA: begin
          enb <= 0;
          m_axi_wvalid <= 1;
          state <= WAIT;
        end
        WAIT: begin
          if (m_axi_wvalid && m_axi_wready) begin
            m_axi_wvalid <= 0;
            state <= IDLE;
            addrb <= addrb + 1;
          end
        end
        default: ;
      endcase
    end
  end

endmodule
