// examples/riscv-full/tb_rv32i_full_core.sv
//
// EXPECT-SRC: .rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-core
//
// **独立 Verilog TB**（`examples-rtl-sim-coverage`）—— `riscv-full` 产品线 **IP 级**
// （`Rv32iFullCoreTop` · 117 端口 · 零 TCM）· 扁平 / 层次化两形态共用同一份 TB。
//
// 期望值**手推**（禁抄仿真输出）：
//   · PC 复位值 = `0x8000_0000`（`FullIfStage` 的 `pc_reg` 复位值）
//   · I-L1 line = 16 B（4 beat × 4 B · `ar_len=3` · `ar_size=2`）
//   · 程序（6 字 · 手推编码）：
//       w0 = `addi x1, x0, 42`   = 0x02A0_0093
//       w1 = `nop`               = 0x0000_0013
//       w2 = `addi x2, x0, 11`   = 0x00B0_0113
//       w3 = `nop`               = 0x0000_0013
//       w4 = `add  x3, x1, x2`   = 0x0020_81B3  ⇒ x3 = 42 + 11 = 53
//       w5 = `jal  x0, 0`        = 0x0000_006F  ⇒ 自环
//     其余取指字 = NOP（尾部填充 · 防未知 opcode 冻结）
//   · 外部 I 侧 AXI4-full 从设备 = **本 TB 的简化存储模型**：收到 AR 后按 4 beat 返回
//     该 line 的字（`r_last` 只在第 4 拍）· 其余输入（AXI4-Lite / DMA / D 侧）显式 tie 0
//     （本程序不做 MMIO / 访存 / DMA ⇒ 不依赖它们）
//
// ⚠️ 未用输出接 sink（严格 flags 下不读会触发 `%Warning-UNUSEDSIGNAL` ⇒ 致命）。

`timescale 1ns/1ps

module tb_rv32i_full_core;
    // unused outputs sink: 702 bits
    logic [701:0] sink;
    logic clk = 1'b0;
    logic rst = 1'b1;
    logic top_ext_rst = 1'b1;
    logic top_axil_awready = 1'b0;
    logic top_axil_wready = 1'b0;
    logic [1:0] top_axil_bresp = 0;
    logic top_axil_bvalid = 1'b0;
    logic top_axil_arready = 1'b0;
    logic [31:0] top_axil_rdata = 0;
    logic [1:0] top_axil_rresp = 0;
    logic top_axil_rvalid = 1'b0;
    logic [31:0] top_dma_aw_addr = 0;
    logic [3:0] top_dma_aw_id = 0;
    logic [3:0] top_dma_aw_len = 0;
    logic [2:0] top_dma_aw_size = 0;
    logic [1:0] top_dma_aw_burst = 0;
    logic top_dma_aw_valid = 1'b0;
    logic [31:0] top_dma_w_data = 0;
    logic [3:0] top_dma_w_strb = 0;
    logic top_dma_w_last = 1'b0;
    logic top_dma_w_valid = 1'b0;
    logic top_dma_b_ready = 1'b0;
    logic top_d_arready = 1'b0;
    logic top_d_awready = 1'b0;
    logic top_d_wready = 1'b0;
    logic [31:0] top_d_rdata = 0;
    logic [1:0] top_d_rresp = 0;
    logic top_d_rlast = 1'b0;
    logic top_d_rvalid = 1'b0;
    logic top_i_awready = 1'b0;
    logic top_i_wready = 1'b0;
    logic [3:0] top_i_bid = 0;
    logic [1:0] top_i_bresp = 0;
    logic top_i_bvalid = 1'b0;
    logic top_i_arready = 1'b0;
    logic [31:0] top_i_rdata = 0;
    logic [3:0] top_i_rid = 0;
    logic [1:0] top_i_rresp = 0;
    logic top_i_rlast = 1'b0;
    logic top_i_rvalid = 1'b0;
    logic [31:0] obs_instr_addr;
    logic [47:0] obs_perf_instructions;
    logic [31:0] dbg_id_instr;
    logic [31:0] dbg_id_pc;
    logic dbg_id_valid;
    logic dbg_wb_write_en;
    logic [31:0] dbg_wb_write_data;
    logic [4:0] dbg_wb_rd_addr;
    logic [1:0] dbg_illegal_reason;
    logic [31:0] i_araddr;
    logic [3:0] i_arid;
    logic [3:0] i_arlen;
    logic [2:0] i_arsize;
    logic [1:0] i_arburst;
    logic i_arvalid;
    logic i_rready;

    // ── 外部 I 侧 AXI4-full 从设备的简化存储模型 ──
    integer ar_count = 0;
    logic [31:0] first_ar_addr = 32'h0;
    logic [3:0]  first_ar_len = 4'h0;
    logic [2:0]  first_ar_size = 3'h0;
    logic [31:0] second_ar_addr = 32'h0;
    integer r_beats = 0;
    logic [31:0] m_base = 32'h0;
    logic [3:0]  m_id = 4'h0;
    integer m_beat = 0;

    function automatic logic [31:0] prog_word(input integer idx);
        begin
            case (idx)
                0: prog_word = 32'h02A00093;   // addi x1, x0, 42
                1: prog_word = 32'h00000013;   // nop
                2: prog_word = 32'h00B00113;   // addi x2, x0, 11
                3: prog_word = 32'h00000013;   // nop
                4: prog_word = 32'h002081B3;   // add x3, x1, x2
                5: prog_word = 32'h0000006F;   // jal x0, 0
                default: prog_word = 32'h00000013;  // tail NOP
            endcase
        end
    endfunction

    function automatic logic [31:0] mem_at(input logic [31:0] byte_addr);
        logic [31:0] idx;
        begin
            idx = (byte_addr - 32'h80000000) >> 2;
            if (byte_addr >= 32'h80000000 && byte_addr < 32'h80000000 + 32'd64 * 32'd4)
                mem_at = prog_word(idx);
            else
                mem_at = 32'h00000013;
        end
    endfunction

    // 观测收集
    integer id_valid_cnt = 0;
    logic [31:0] first_id_pc = 32'h0;
    logic [31:0] first_id_instr = 32'h0;
    integer w0_cnt = 0, w1_cnt = 0, w2_cnt = 0, w3_cnt = 0, w4_cnt = 0, w5_cnt = 0;
    integer wb_cnt = 0;
    logic [31:0] wb_rd [0:63];
    logic [31:0] wb_data [0:63];
    logic [47:0] last_perf = 48'h0;
    logic perf_decreased = 1'b0;

    integer checks = 0;
    integer fails  = 0;

    task automatic expect_bit(input logic got, input logic want);
        begin
            checks = checks + 1;
            if (got !== want) fails = fails + 1;
        end
    endtask

    task automatic expect_eq32(input logic [31:0] got, input logic [31:0] want);
        begin
            checks = checks + 1;
            if (got !== want) fails = fails + 1;
        end
    endtask

    task automatic expect_eq(input integer got, input integer want);
        begin
            checks = checks + 1;
            if (got !== want) fails = fails + 1;
        end
    endtask

    // DUT 实例
    top dut (
        .default_clock(clk),
        .default_reset(rst),
        .top_ext_rst(top_ext_rst),
        .top_axil_awready(top_axil_awready),
        .top_axil_wready(top_axil_wready),
        .top_axil_bresp(top_axil_bresp),
        .top_axil_bvalid(top_axil_bvalid),
        .top_axil_arready(top_axil_arready),
        .top_axil_rdata(top_axil_rdata),
        .top_axil_rresp(top_axil_rresp),
        .top_axil_rvalid(top_axil_rvalid),
        .top_dma_aw_addr(top_dma_aw_addr),
        .top_dma_aw_id(top_dma_aw_id),
        .top_dma_aw_len(top_dma_aw_len),
        .top_dma_aw_size(top_dma_aw_size),
        .top_dma_aw_burst(top_dma_aw_burst),
        .top_dma_aw_valid(top_dma_aw_valid),
        .top_dma_w_data(top_dma_w_data),
        .top_dma_w_strb(top_dma_w_strb),
        .top_dma_w_last(top_dma_w_last),
        .top_dma_w_valid(top_dma_w_valid),
        .top_dma_b_ready(top_dma_b_ready),
        .top_d_arready(top_d_arready),
        .top_d_awready(top_d_awready),
        .top_d_wready(top_d_wready),
        .top_d_rdata(top_d_rdata),
        .top_d_rresp(top_d_rresp),
        .top_d_rlast(top_d_rlast),
        .top_d_rvalid(top_d_rvalid),
        .top_i_awready(top_i_awready),
        .top_i_wready(top_i_wready),
        .top_i_bid(top_i_bid),
        .top_i_bresp(top_i_bresp),
        .top_i_bvalid(top_i_bvalid),
        .top_i_arready(top_i_arready),
        .top_i_rdata(top_i_rdata),
        .top_i_rid(top_i_rid),
        .top_i_rresp(top_i_rresp),
        .top_i_rlast(top_i_rlast),
        .top_i_rvalid(top_i_rvalid),
        .top_obs_instr_addr(obs_instr_addr),
        .top_obs_data_addr(sink[0 +: 32]),
        .top_obs_data_write_data(sink[32 +: 32]),
        .top_obs_data_write_en(sink[64 +: 1]),
        .top_obs_perf_cycles(sink[65 +: 48]),
        .top_obs_perf_instructions(obs_perf_instructions),
        .top_obs_perf_branch_count(sink[113 +: 32]),
        .top_obs_perf_branch_mispredict(sink[145 +: 32]),
        .top_obs_perf_load_use_stalls(sink[177 +: 32]),
        .top_obs_perf_control_stalls(sink[209 +: 32]),
        .top_dbg_id_instr(dbg_id_instr),
        .top_dbg_id_pc(dbg_id_pc),
        .top_dbg_id_valid(dbg_id_valid),
        .top_dbg_id_is_branch(sink[241 +: 1]),
        .top_dbg_id_is_load(sink[242 +: 1]),
        .top_dbg_id_is_store(sink[243 +: 1]),
        .top_dbg_branch_taken(sink[244 +: 1]),
        .top_dbg_wb_write_en(dbg_wb_write_en),
        .top_dbg_wb_write_data(dbg_wb_write_data),
        .top_dbg_wb_rd_addr(dbg_wb_rd_addr),
        .top_dbg_exmem_alu_result(sink[245 +: 32]),
        .top_dbg_exmem_imm(sink[277 +: 32]),
        .top_dbg_exmem_rs2_data(sink[309 +: 32]),
        .top_obs_data_rdata(sink[341 +: 32]),
        .top_dbg_exmem_valid(sink[373 +: 1]),
        .top_dbg_mem_valid_out(sink[374 +: 1]),
        .top_dbg_load_use_detected(sink[375 +: 1]),
        .top_dbg_illegal_reason(dbg_illegal_reason),
        .top_axil_awaddr(sink[376 +: 32]),
        .top_axil_awprot(sink[408 +: 2]),
        .top_axil_awvalid(sink[410 +: 1]),
        .top_axil_wdata(sink[411 +: 32]),
        .top_axil_wstrb(sink[443 +: 4]),
        .top_axil_wvalid(sink[447 +: 1]),
        .top_axil_bready(sink[448 +: 1]),
        .top_axil_araddr(sink[449 +: 32]),
        .top_axil_arprot(sink[481 +: 2]),
        .top_axil_arvalid(sink[483 +: 1]),
        .top_axil_rready(sink[484 +: 1]),
        .top_dma_aw_ready(sink[485 +: 1]),
        .top_dma_w_ready(sink[486 +: 1]),
        .top_dma_b_id(sink[487 +: 4]),
        .top_dma_b_resp(sink[491 +: 2]),
        .top_dma_b_valid(sink[493 +: 1]),
        .top_d_araddr(sink[494 +: 32]),
        .top_d_arlen(sink[526 +: 4]),
        .top_d_arsize(sink[530 +: 3]),
        .top_d_arburst(sink[533 +: 2]),
        .top_d_arvalid(sink[535 +: 1]),
        .top_d_awaddr(sink[536 +: 32]),
        .top_d_awlen(sink[568 +: 4]),
        .top_d_awsize(sink[572 +: 3]),
        .top_d_awburst(sink[575 +: 2]),
        .top_d_awvalid(sink[577 +: 1]),
        .top_d_wdata(sink[578 +: 32]),
        .top_d_wstrb(sink[610 +: 4]),
        .top_d_wlast(sink[614 +: 1]),
        .top_d_wvalid(sink[615 +: 1]),
        .top_d_rready(sink[616 +: 1]),
        .top_i_awaddr(sink[617 +: 32]),
        .top_i_awid(sink[649 +: 4]),
        .top_i_awlen(sink[653 +: 4]),
        .top_i_awsize(sink[657 +: 3]),
        .top_i_awburst(sink[660 +: 2]),
        .top_i_awvalid(sink[662 +: 1]),
        .top_i_wdata(sink[663 +: 32]),
        .top_i_wstrb(sink[695 +: 4]),
        .top_i_wlast(sink[699 +: 1]),
        .top_i_wvalid(sink[700 +: 1]),
        .top_i_bready(sink[701 +: 1]),
        .top_i_araddr(i_araddr),
        .top_i_arid(i_arid),
        .top_i_arlen(i_arlen),
        .top_i_arsize(i_arsize),
        .top_i_arburst(i_arburst),
        .top_i_arvalid(i_arvalid),
        .top_i_rready(i_rready)
    );

    always #5 clk = ~clk;

    // ── I 侧 AXI4-full 从设备：AR 握手 → 4 beat R（r_last 只在第 4 拍）──
    always @(posedge clk) begin
        if (rst || top_ext_rst) begin
            top_i_arready <= 1'b1;
            top_i_rvalid  <= 1'b0;
            top_i_rlast   <= 1'b0;
            top_i_rresp   <= 2'b00;
            m_beat        <= 0;
            m_base        <= 32'h0;
            m_id          <= 4'h0;
        end else begin
            // R 拍被接收
            if (top_i_rvalid && i_rready) begin
                r_beats <= r_beats + 1;
                if (m_beat == 3) begin
                    top_i_rvalid <= 1'b0;
                    top_i_rlast  <= 1'b0;
                    top_i_arready <= 1'b1;
                end else begin
                    m_beat <= m_beat + 1;
                    top_i_rdata <= mem_at(m_base + 32'd4 * (m_beat + 1));
                    top_i_rid   <= m_id;
                    top_i_rlast <= (m_beat + 1 == 3) ? 1'b1 : 1'b0;
                end
            end
            // AR 握手
            if (i_arvalid && top_i_arready) begin
                ar_count <= ar_count + 1;
                if (ar_count == 0) begin
                    first_ar_addr <= i_araddr;
                    first_ar_len  <= i_arlen;
                    first_ar_size <= i_arsize;
                end else if (ar_count == 1) begin
                    second_ar_addr <= i_araddr;
                end
                top_i_arready <= 1'b0;
                m_base <= i_araddr;
                m_id   <= i_arid;
                m_beat <= 0;
                top_i_rvalid <= 1'b1;
                top_i_rdata  <= mem_at(i_araddr);
                top_i_rid    <= i_arid;
                top_i_rresp  <= 2'b00;
                top_i_rlast  <= 1'b0;
            end
        end
    end

    // 观测（沿前采样：与 DUT 同沿的组合输出在沿前是稳定的）
    always @(posedge clk) begin
        if (!rst && !top_ext_rst) begin
            if (dbg_id_valid === 1'b1) begin
                if (id_valid_cnt == 0) begin
                    first_id_pc = dbg_id_pc;
                    first_id_instr = dbg_id_instr;
                end
                id_valid_cnt = id_valid_cnt + 1;
                if (dbg_id_instr == prog_word(0)) w0_cnt = w0_cnt + 1;
                if (dbg_id_instr == prog_word(1)) w1_cnt = w1_cnt + 1;
                if (dbg_id_instr == prog_word(2)) w2_cnt = w2_cnt + 1;
                if (dbg_id_instr == prog_word(3)) w3_cnt = w3_cnt + 1;
                if (dbg_id_instr == prog_word(4)) w4_cnt = w4_cnt + 1;
                if (dbg_id_instr == prog_word(5)) w5_cnt = w5_cnt + 1;
            end
            if (dbg_wb_write_en === 1'b1) begin
                if (wb_cnt < 64) begin
                    wb_rd[wb_cnt] = {27'b0, dbg_wb_rd_addr};
                    wb_data[wb_cnt] = dbg_wb_write_data;
                    wb_cnt = wb_cnt + 1;
                end
            end
            if (obs_perf_instructions < last_perf) perf_decreased = 1'b1;
            last_perf = obs_perf_instructions;
        end
    end

    integer i = 0;
    integer found = 0;

    initial begin
        rst = 1'b1;
        top_ext_rst = 1'b1;
        repeat (4) @(posedge clk);
        @(negedge clk);
        rst = 1'b0;
        top_ext_rst = 1'b0;
        repeat (160) @(posedge clk);
        #1;

        // C1：首个 AR 地址 = 0x8000_0000（PC 复位值 · spec）
        expect_eq32(first_ar_addr, 32'h80000000);
        // C2：首个 AR 是 4-beat / 4B 拍（16 B line · spec）
        expect_eq({28'b0, first_ar_len}, 3);
        expect_eq({29'b0, first_ar_size}, 2);
        // C3：R 拍至少收到 4 拍（line 填满）
        expect_eq(r_beats >= 4 ? 1 : 0, 1);
        // C4：首个 ID 有效拍的 pc / 指令
        expect_eq32(first_id_pc, 32'h80000000);
        expect_eq32(first_id_instr, prog_word(0));
        // C5：程序 6 个字都被取到（spec）
        expect_eq(w0_cnt > 0 ? 1 : 0, 1);
        expect_eq(w1_cnt > 0 ? 1 : 0, 1);
        expect_eq(w2_cnt > 0 ? 1 : 0, 1);
        expect_eq(w3_cnt > 0 ? 1 : 0, 1);
        expect_eq(w4_cnt > 0 ? 1 : 0, 1);
        expect_eq(w5_cnt > 0 ? 1 : 0, 1);
        // C6：写回 x1 = 42（ISA 手推）
        found = 0;
        for (i = 0; i < wb_cnt; i = i + 1)
            if (wb_rd[i] == 32'd1 && wb_data[i] == 32'd42) found = found + 1;
        expect_eq(found > 0 ? 1 : 0, 1);
        // C7：写回 x2 = 11
        found = 0;
        for (i = 0; i < wb_cnt; i = i + 1)
            if (wb_rd[i] == 32'd2 && wb_data[i] == 32'd11) found = found + 1;
        expect_eq(found > 0 ? 1 : 0, 1);
        // C8：写回 x3 = 53（add x1+x2）
        found = 0;
        for (i = 0; i < wb_cnt; i = i + 1)
            if (wb_rd[i] == 32'd3 && wb_data[i] == 32'd53) found = found + 1;
        expect_eq(found > 0 ? 1 : 0, 1);
        // C9：跨 line 取指（第二个 AR 地址 = 0x8000_0010 · spec）
        expect_eq32(second_ar_addr, 32'h80000010);
        // C10：退休计数单调不减且 > 0（impl-contract）
        expect_eq(perf_decreased === 1'b1 ? 1 : 0, 0);
        expect_eq(last_perf > 48'd0 ? 1 : 0, 1);
        // C11：无非法指令
        expect_eq({30'b0, dbg_illegal_reason}, 0);

        $display("RESULT: checks=%0d fails=%0d", checks, fails);
        if (fails != 0) $fatal(1, "tb_rv32i_full_core failed");
        $finish;
    end

endmodule
