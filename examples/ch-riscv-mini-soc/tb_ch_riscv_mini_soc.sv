// examples/ch-riscv-mini-soc/tb_ch_riscv_mini_soc.sv
//
// EXPECT-SRC: .rddf/checks/soc-rtl-expectations.md#ch-riscv-mini-soc
//
// mini 档 ch-riscv SoC 独立 Verilog TB（`generated=no` 终态 · 手写）。
// 判据（4 条 · 与 C++ 侧同一微程序/手推期望）：
//   ① 复位后（运行前）obs_retire_count == 0
//   ② 运行后 obs_retire_count > 0（核真的取指/退休）
//   ③ 出现 tohost 单拍脉冲：obs_tohost_addr == 0x8001_0000 且 obs_tohost_data == 1
//   ④ obs_fetch_err == obs_data_err == obs_opcode_err == 0
`timescale 1ns/1ps

module tb_ch_riscv_mini_soc;

    logic clk = 1'b0;
    logic rst = 1'b1;  // framework default_reset（高有效）

    logic        rst_n = 1'b0;
    logic        prog_we = 1'b0;
    logic [31:0] prog_addr = 32'h0;
    logic [31:0] prog_data = 32'h0;

    // AXI4-Lite 外部从端输入（本微程序不访问 s2 ⇒ 全空闲）
    logic        axi_awready = 1'b1;
    logic        axi_wready = 1'b1;
    logic [1:0]  axi_bresp = 2'b00;
    logic        axi_bvalid = 1'b0;
    logic        axi_arready = 1'b1;
    logic [31:0] axi_rdata = 32'h0;
    logic [1:0]  axi_rresp = 2'b00;
    logic        axi_rvalid = 1'b0;

    // 根自有输出
    logic [31:0] obs_retire_count;
    logic        obs_fetch_err, obs_data_err, obs_opcode_err;
    logic        obs_tohost_valid;
    logic [31:0] obs_tohost_addr, obs_tohost_data;
    // AXI 输出（本 TB 不观测）
    logic [31:0] axi_awaddr, axi_wdata, axi_araddr;
    logic [2:0]  axi_awsize, axi_awprot, axi_arsize, axi_arprot;
    logic [3:0]  axi_wstrb;
    logic        axi_awvalid, axi_wvalid, axi_bready, axi_arvalid, axi_rready;

    integer checks = 0;
    integer fails = 0;
    task automatic check(input integer ok, input integer id);
        begin
            checks = checks + 1;
            if (ok != 0) begin
                $display("CHECK ch_riscv_mini_soc#%0d PASS", id);
            end else begin
                fails = fails + 1;
                $display("CHECK ch_riscv_mini_soc#%0d FAIL", id);
            end
        end
    endtask

    top dut (
        .default_clock(clk),
        .default_reset(rst),
        .top_rst_n(rst_n),
        .top_prog_we(prog_we),
        .top_prog_addr(prog_addr),
        .top_prog_data(prog_data),
        .top_axi_awready(axi_awready),
        .top_axi_wready(axi_wready),
        .top_axi_bresp(axi_bresp),
        .top_axi_bvalid(axi_bvalid),
        .top_axi_arready(axi_arready),
        .top_axi_rdata(axi_rdata),
        .top_axi_rresp(axi_rresp),
        .top_axi_rvalid(axi_rvalid),
        .top_obs_retire_count(obs_retire_count),
        .top_obs_fetch_err(obs_fetch_err),
        .top_obs_data_err(obs_data_err),
        .top_obs_opcode_err(obs_opcode_err),
        .top_obs_tohost_valid(obs_tohost_valid),
        .top_obs_tohost_addr(obs_tohost_addr),
        .top_obs_tohost_data(obs_tohost_data),
        .top_axi_awaddr(axi_awaddr),
        .top_axi_awsize(axi_awsize),
        .top_axi_awprot(axi_awprot),
        .top_axi_awvalid(axi_awvalid),
        .top_axi_wdata(axi_wdata),
        .top_axi_wstrb(axi_wstrb),
        .top_axi_wvalid(axi_wvalid),
        .top_axi_bready(axi_bready),
        .top_axi_araddr(axi_araddr),
        .top_axi_arsize(axi_arsize),
        .top_axi_arprot(axi_arprot),
        .top_axi_arvalid(axi_arvalid),
        .top_axi_rready(axi_rready)
    );

    always #5 clk = ~clk;

    // 4 字微程序（手推 · 同 C++ 侧 make_stimulus）：
    //   0: lui  x8, 0x80010   → x8 = 0x8001_0000 (tohost 槽)
    //   1: addi x5, x0, 1
    //   2: sw   x5, 0(x8)     → tohost = 1
    //   3: jal  x0, 0
    function automatic logic [31:0] prog_word(input integer idx);
        case (idx)
            0: prog_word = 32'h80010437;
            1: prog_word = 32'h00100293;
            2: prog_word = 32'h00542023;
            default: prog_word = 32'h0000006F;
        endcase
    endfunction

    logic saw_tohost = 1'b0;
    logic [31:0] last_tohost_addr = 32'h0;
    logic [31:0] last_tohost_data = 32'h0;

    integer i;
    initial begin
        // 框架复位脉冲（寄存器初值）
        rst = 1'b1;
        rst_n = 1'b0;
        prog_we = 1'b0;
        repeat (4) @(posedge clk);
        @(negedge clk);
        rst = 1'b0;

        // 装载 4 字（功能复位 rst_n = 0 期间）
        for (i = 0; i < 4; i = i + 1) begin
            prog_addr = 32'h8000_0000 + i * 4;
            prog_data = prog_word(i);
            prog_we = 1'b1;
            @(posedge clk);
            @(negedge clk);
        end
        prog_we = 1'b0;

        // 判据 ①：复位期/运行前退休计数 == 0
        @(posedge clk);
        #1;
        check((obs_retire_count == 32'h0) ? 1 : 0, 1);

        // 释放复位并运行
        @(negedge clk);
        rst_n = 1'b1;
        for (i = 0; i < 300; i = i + 1) begin
            @(posedge clk);
            #1;
            if (obs_tohost_valid) begin
                saw_tohost = 1'b1;
                last_tohost_addr = obs_tohost_addr;
                last_tohost_data = obs_tohost_data;
            end
        end

        // 判据 ②：核真的退休了指令
        check((obs_retire_count > 32'h0) ? 1 : 0, 2);
        // 判据 ③：tohost 单拍事件（addr=0x8001_0000 · data=1）
        check((saw_tohost && (last_tohost_addr == 32'h8001_0000) &&
                  (last_tohost_data == 32'h0000_0001)) ? 1 : 0, 3);
        // 判据 ④：无错误观测
        check(((obs_fetch_err == 1'b0) && (obs_data_err == 1'b0) &&
                  (obs_opcode_err == 1'b0)) ? 1 : 0, 4);

        $display("RESULT: checks=%0d fails=%0d", checks, fails);
        $finish;
    end

    // 抑制未用 AXI 输出的 UNUSED 告警
    wire _unused_ok = &{1'b0, axi_awaddr, axi_awsize, axi_awprot, axi_awvalid,
                        axi_wdata, axi_wstrb, axi_wvalid, axi_bready, axi_araddr,
                        axi_arsize, axi_arprot, axi_arvalid, axi_rready};

endmodule
