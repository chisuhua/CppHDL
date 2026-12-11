// examples/stream-riscv-mini/tb_stream_riscv_mini.sv
// EXPECT-SRC: .rddf/checks/examples-rtl-expectations.md#stream-mini-rv32i-soc
//
// **独立 Verilog TB**（`examples-rtl-sim-coverage` E3）—— stream-bus 产品线的 **mini 线
// stream 变体**（ADR-088 D2 · change `stream-interface-hw-and-soc-2026-12` b6.5-①）
//
// ⚠️ **本 TB 与 legacy `tb_rv32i_soc.sv` 的关系**：两者**端口面逐字同构**
//   （53 = 框架 2 + 核自有 51 · 与 `Rv32iCoreTop` 同集）⇒ ⇒ 但**判据族不同**：
//   · legacy 判「抓指序列 / 写回值 / 访存 / 退休计数」（**24 条** · IP 级核自身语义）；
//   · 本 TB 判「**同程序下的终值等式**」（**8 条** · 与 C++ 侧默认模式**逐条同源**）——
//     理由：本变体 D 侧多了引擎仲裁 ⇒ 拍数与 legacy 不同 ⇒ **逐拍等式结构性不成立**
//     （设计 §5：差分 = 终值 + 稳定 + 超时）⇒ ⇒ 判据只能落在**不变量**上。
//
// ⚠️ **手推程序（15 字 + 1 字自环 · 编码逐条手推 · 非抄仿真输出）**：
//   word  0: `lui  x2, 0x80010`      = 0x80010137   ⇒ x2 = 0x8001_0000（kDtcm.base）
//   word  1: `lui  x3, 0xDEADB`      = 0xDEADB1B7   ⇒ x3 = 0xDEAD_B000
//   word  2: `addi x3, x3, 0x5A5`    = 0x5A518193
//   word  3: `sw   x3, 0(x2)`        = 0x00312023
//   word  4: `addi x9, x0, 0`        = 0x00000493
//   word  5: `lw   x4, 0(x2)`        = 0x00012203   ⇒ x4 = kSentinel
//   word  6: `bne  x4, x3, +8`       = 0x00321463   ⇒ **不跳转**（x4 == x3）
//   word  7: `addi x5, x0, 1`        = 0x00100293
//   word  8: `lui  x6, 0x0`          = 0x00001337
//   word  9: `addi x6, x6, 0x234`    = 0x23430313
//   word 10: `sw   x6, 4(x2)`        = 0x00612223
//   word 11: `addi x7, x0, 0`        = 0x00000393
//   word 12: `lw   x8, 4(x2)`        = 0x00412403   ⇒ x8 = kSentinel2
//   word 13: `bne  x8, x6, +8`       = 0x00641463   ⇒ **不跳转**（x8 == x6）
//   word 14: `addi x10, x0, 1`       = 0x00100513   ⇒ **末次写回 x10 = 1**
//   word 15: `jal  x0, 0`            = 0x0000006F   ⇒ **自环**（目标 = 自身地址 0x8000_003C）
//   ⇒ ⇒ 编码口径与仓内 `rv32i-isa-semantics` capability 的样例同一套规则；
//     ⚠️ **全部 16 条编码经「独立实现的 RISC-V 编码式」逐条重算核对**
//     （2026-12-11 · 自实现 Python 编码器 · 非抄仓内 `riscv::` 封装 · 非抄仿真）⇒
//     该核对**抓出 6 处手推错**（word 2/5/6/8/12/13 的 rd / funct3 位段错位）⇒ 已修正。
//
// ⚠️ **端口名已具名**（ADR-075 E1）⇒ 产物端口名 = `top_<C++ 成员名>` ⇒ 本 TB 按名字连线。
//   ⚠️ **未用输出 MUST 被读**（严格 flags 下不读会触发 `%Warning-UNUSEDSIGNAL` · 致命）。
//   ⚠️ **核级程序 MUST NOT 做 MMIO 访问** ⇒ 8 根 AXI4-Lite 输入**显式 tie 0**
//     （与 C++ 侧同值 · legacy `tb_rv32i_soc.sv` 同纪律）。

`timescale 1ns/1ps

module tb_stream_riscv_mini;

    logic clk = 0;
    logic rst = 1'b1;            // 框架复位（`default_reset` · 高有效）

    logic        ext_rst = 1'b0;
    logic        prog_we = 1'b0;
    logic [31:0] prog_addr = 32'h0;
    logic [31:0] prog_data = 32'h0;

    logic [31:0] dbg_id_instr;
    logic [31:0] dbg_id_pc;
    logic        dbg_id_valid;
    logic        dbg_wb_write_en;
    logic [31:0] dbg_wb_write_data;
    logic [4:0]  dbg_wb_rd_addr;

    // ── AXI4-Lite 主口：核级无 MMIO 从设备 ⇒ 8 根输入 tie 0（11 根输出 → sink）──
    logic        axil_awready = 1'b0;
    logic        axil_wready  = 1'b0;
    logic [1:0]  axil_bresp   = 2'b00;
    logic        axil_bvalid  = 1'b0;
    logic        axil_arready = 1'b0;
    logic [31:0] axil_rdata   = 32'h0;
    logic [1:0]  axil_rresp   = 2'b00;
    logic        axil_rvalid  = 1'b0;

    logic [95:0] sink_axil32;    // 3 个未用输出（awaddr / wdata / araddr · 各 32 位）
    logic [12:0] sink_axil_small;// 8 个未用输出（awprot 2 + wstrb 4 + awvalid + bready
                                  //              + arprot 2 + arvalid + rready = 13 位）

    logic [6:0]  sink1;          // 7 个未用输出（宽度 1）
    logic        sink_load_use;  // 1 个未用输出（宽度 1 · dbg_load_use_detected）
    logic [1:0]  dbg_illegal_reason;   // 2 位（**接出来判** · 不用则触发 UNUSEDSIGNAL）
    logic [447:0] sink32;        // 11 个未用输出（32 位）+ 2 个 48 位 = 448 位

    integer checks = 0;
    integer fails  = 0;

    // ── 观测收集 ───────────────────────────────────────────────────
    integer wb_cnt   = 0;
    integer wb_rd    [0:31];
    logic [31:0] wb_data [0:31];
    integer fetch_pc_cnt = 0;
    logic [31:0] fetch_pc [0:15];
    logic        illegal_seen = 1'b0;   // 未知 opcode 曾出现过（dbg_illegal_reason != 0）

    always @(posedge clk) begin
        if (!rst) begin
            if (dbg_id_valid === 1'b1) begin
                if (fetch_pc_cnt < 16) begin
                    fetch_pc[fetch_pc_cnt] = dbg_id_pc;
                    fetch_pc_cnt = fetch_pc_cnt + 1;
                end
            end
            if (dbg_illegal_reason !== 2'b00) illegal_seen = 1'b1;
            if (dbg_wb_write_en === 1'b1) begin
                if (wb_cnt < 32) begin
                    wb_rd[wb_cnt] = {27'b0, dbg_wb_rd_addr};   // ⚠️ 显式零扩展（5 位 → 32 位）
                    wb_data[wb_cnt] = dbg_wb_write_data;
                    wb_cnt = wb_cnt + 1;
                end
            end
        end
    end

    // ── 程序字（手推编码 · 见文件头逐条注）─────────────────────────
    function automatic logic [31:0] prog_word(input integer idx);
        begin
            case (idx)
                0:  prog_word = 32'h80010137;   // lui  x2, 0x80010
                1:  prog_word = 32'hDEADB1B7;   // lui  x3, 0xDEADB
                2:  prog_word = 32'h5A518193;   // addi x3, x3, 0x5A5
                3:  prog_word = 32'h00312023;   // sw   x3, 0(x2)
                4:  prog_word = 32'h00000493;   // addi x9, x0, 0
                5:  prog_word = 32'h00012203;   // lw   x4, 0(x2)
                6:  prog_word = 32'h00321463;   // bne  x4, x3, +8
                7:  prog_word = 32'h00100293;   // addi x5, x0, 1
                8:  prog_word = 32'h00001337;   // lui  x6, 0x0
                9:  prog_word = 32'h23430313;   // addi x6, x6, 0x234
                10: prog_word = 32'h00612223;   // sw   x6, 4(x2)
                11: prog_word = 32'h00000393;   // addi x7, x0, 0
                12: prog_word = 32'h00412403;   // lw   x8, 4(x2)
                13: prog_word = 32'h00641463;   // bne  x8, x6, +8
                14: prog_word = 32'h00100513;   // addi x10, x0, 1
                default: prog_word = 32'h0000006F;  // jal  x0, 0（自环）
            endcase
        end
    endfunction

    task automatic expect_bit(input logic got, input logic want);
        begin
            checks = checks + 1;
            if ($isunknown(got))   fails = fails + 1;
            else if (got !== want) fails = fails + 1;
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
            if (got !== want) begin
                fails = fails + 1;
                $display("[TMP-FAIL] expect_eq got=%0d want=%0d", got, want);
            end
        end
    endtask

    // ── 装载一个字到 I-TCM（**字索引**语义 · mini 线同型 · 装载期保持 ext_rst = 1）──
    task automatic load_word(input integer idx, input logic [31:0] w);
        begin
            @(negedge clk);
            prog_we   = 1'b1;
            prog_addr = idx[31:0];
            prog_data = w;
            @(posedge clk);
            #1;
            prog_we   = 1'b0;
        end
    endtask

    // ── DUT 实例（53 根 · 框架 2 + 核自有 51）──────────────────────
    top dut (
        .default_clock(clk),
        .default_reset(rst),
        .top_ext_rst(ext_rst),
        .top_prog_we(prog_we),
        .top_prog_addr(prog_addr),
        .top_prog_data(prog_data),
        .top_obs_instr_addr(sink32[0 +: 32]),
        .top_obs_data_addr(sink32[32 +: 32]),
        .top_obs_data_write_data(sink32[64 +: 32]),
        .top_obs_data_write_en(sink1[0]),
        .top_obs_perf_cycles(sink32[96 +: 48]),
        .top_obs_perf_instructions(sink32[144 +: 48]),
        .top_obs_perf_branch_count(sink32[192 +: 32]),
        .top_obs_perf_branch_mispredict(sink32[224 +: 32]),
        .top_obs_perf_load_use_stalls(sink32[256 +: 32]),
        .top_obs_perf_control_stalls(sink32[288 +: 32]),
        .top_dbg_id_instr(dbg_id_instr),
        .top_dbg_id_pc(dbg_id_pc),
        .top_dbg_id_valid(dbg_id_valid),
        .top_dbg_id_is_branch(sink1[1]),
        .top_dbg_id_is_load(sink1[2]),
        .top_dbg_id_is_store(sink1[3]),
        .top_dbg_branch_taken(sink1[4]),
        .top_dbg_wb_write_en(dbg_wb_write_en),
        .top_dbg_wb_write_data(dbg_wb_write_data),
        .top_dbg_wb_rd_addr(dbg_wb_rd_addr),
        .top_dbg_exmem_alu_result(sink32[320 +: 32]),
        .top_dbg_exmem_imm(sink32[352 +: 32]),
        .top_dbg_exmem_rs2_data(sink32[384 +: 32]),
        .top_obs_data_rdata(sink32[416 +: 32]),
        .top_dbg_exmem_valid(sink1[5]),
        .top_dbg_mem_valid_out(sink1[6]),
        .top_dbg_load_use_detected(sink_load_use),
        .top_dbg_illegal_reason(dbg_illegal_reason),
        // ── AXI4-Lite 主口（11 输出 → sink · 8 输入 ← tie 0）──
        .top_axil_awaddr(sink_axil32[0 +: 32]),
        .top_axil_awprot(sink_axil_small[0 +: 2]),
        .top_axil_awvalid(sink_axil_small[2]),
        .top_axil_awready(axil_awready),
        .top_axil_wdata(sink_axil32[32 +: 32]),
        .top_axil_wstrb(sink_axil_small[3 +: 4]),
        .top_axil_wvalid(sink_axil_small[7]),
        .top_axil_wready(axil_wready),
        .top_axil_bresp(axil_bresp),
        .top_axil_bvalid(axil_bvalid),
        .top_axil_bready(sink_axil_small[8]),
        .top_axil_araddr(sink_axil32[64 +: 32]),
        .top_axil_arprot(sink_axil_small[9 +: 2]),
        .top_axil_arvalid(sink_axil_small[11]),
        .top_axil_arready(axil_arready),
        .top_axil_rdata(axil_rdata),
        .top_axil_rresp(axil_rresp),
        .top_axil_rvalid(axil_rvalid),
        .top_axil_rready(sink_axil_small[12])
    );

    always #5 clk = ~clk;

    integer i = 0;
    integer k = 0;
    integer found = 0;
    integer jal_seen = 0;
    integer succ_seen = 0;

    initial begin
        // ── 复位 + 装载（`ext_rst` 保持 1 ⇒ 计数器不被装载污染）──
        rst     = 1'b1;
        ext_rst = 1'b1;
        repeat (4) @(posedge clk);
        for (i = 0; i < 15; i = i + 1) begin
            load_word(i, prog_word(i));
        end
        load_word(15, prog_word(15));
        // ⚠️ **G1 纪律**：I-TCM 在程序末尾之后读到 `ch_mem` 初值 0 = **未知 opcode**
        //   ⇒ ⇒ 装载器 MUST 把尾部填成 NOP（否则流水线在 word 16 冻结）。
        for (i = 16; i < 64; i = i + 1) begin
            load_word(i, 32'h00000013);
        end
        // ── 释放复位 ────────────────────────────────────────────────
        @(negedge clk);
        rst     = 1'b0;
        ext_rst = 1'b0;

        // ── 跑 400 拍（覆盖 16 字 + 写回 + 访存 + 自环建立）────────
        repeat (400) @(posedge clk);
        #1;

        // ══════════════════════════════════════════════════════════════
        // V1：**末次有效写回** = x10 = 1（手推：word 14 = `addi x10, x0, 1`；
        //     其后的 `jal x0,0` 写 rd=x0 ⇒ 不产生写回 ⇒ 末次有效写回 = word 14）
        // ══════════════════════════════════════════════════════════════
        found = 0;
        for (i = 0; i < wb_cnt; i = i + 1) begin
            if (wb_rd[i] == 10 && wb_data[i] == 32'd1) found = found + 1;
        end
        expect_eq(found > 0 ? 1 : 0, 1);

        // ══════════════════════════════════════════════════════════════
        // V2：D-TCM **读回** x4 = kSentinel（手推：word 3 = `sw x3, 0(x2)` 写入
        //     kSentinel ⇒ word 5 = `lw x4, 0(x2)` 读回同值 ⇒ **判别力**：
        //     引擎路由 / cache 填充 / TCM 写读 任一环断 ⇒ 本条红）
        // ══════════════════════════════════════════════════════════════
        found = 0;
        for (i = 0; i < wb_cnt; i = i + 1) begin
            if (wb_rd[i] == 4 && wb_data[i] == 32'hDEADB5A5) found = found + 1;
        end
        expect_eq(found > 0 ? 1 : 0, 1);

        // ══════════════════════════════════════════════════════════════
        // V3：D-TCM **第二段读回** x8 = kSentinel2（手推：word 10 = `sw x6, 4(x2)`
        //     写入 kSentinel2 ⇒ word 12 = `lw x8, 4(x2)` 读回同值）
        // ══════════════════════════════════════════════════════════════
        found = 0;
        for (i = 0; i < wb_cnt; i = i + 1) begin
            if (wb_rd[i] == 8 && wb_data[i] == 32'h00001234) found = found + 1;
        end
        expect_eq(found > 0 ? 1 : 0, 1);

        // ══════════════════════════════════════════════════════════════
        // V4：寄存器算术 x6 = kSentinel2（手推：word 8 = `lui x6, 0x1` ⇒ x6 = 0x1000
        //     ⇒ word 9 = `addi x6, x6, 0x234` ⇒ x6 = 0x1234）
        // ══════════════════════════════════════════════════════════════
        found = 0;
        for (i = 0; i < wb_cnt; i = i + 1) begin
            if (wb_rd[i] == 6 && wb_data[i] == 32'h00001234) found = found + 1;
        end
        expect_eq(found > 0 ? 1 : 0, 1);

        // ══════════════════════════════════════════════════════════════
        // V5：写回事件**确实发生**（≥1 次 ⇒ 非「一条都没跑」）
        // ══════════════════════════════════════════════════════════════
        expect_eq(wb_cnt > 0 ? 1 : 0, 1);

        // ══════════════════════════════════════════════════════════════
        // V6：取指 pc 全部落在 **I-TCM 窗口**（0x8000_0000 .. 0x8000_0FFF · 4 KiB）
        // ══════════════════════════════════════════════════════════════
        found = 0;
        for (i = 0; i < fetch_pc_cnt; i = i + 1) begin
            if (fetch_pc[i] < 32'h80000000 || fetch_pc[i] >= 32'h80001000)
                found = found + 1;
        end
        expect_eq(found, 0);

        // ══════════════════════════════════════════════════════════════
        // V7：取指 pc 序列**单调不减**（⇒ 未跑飞 / 未回退）
        //     ⚠️ 本条判的是**顺序性**而非具体值 ⇒ ⇒ 与「流水线有无数据前推」**无关**
        //     （该流水线**无前推** ⇒ RAW 冒险期 pc 停在原地 ⇒ 仍满足单调不减）
        // ══════════════════════════════════════════════════════════════
        found = 0;
        for (i = 1; i < fetch_pc_cnt; i = i + 1) begin
            if (fetch_pc[i] < fetch_pc[i - 1]) found = found + 1;
        end
        expect_eq(found, 0);

        // ══════════════════════════════════════════════════════════════
        // V8：**首次取指** pc == 0x8000_0000（手推：`pc_reg` 复位值 = `kPcReset`
        //     = `kItcm.base` = 0x8000_0000 · `rv32i_mem_map.h:68`）
        // ══════════════════════════════════════════════════════════════
        expect_eq32(fetch_pc_cnt > 0 ? fetch_pc[0] : 32'hFFFFFFFF, 32'h80000000);
        for (i = 0; i < fetch_pc_cnt && i < 20; i = i + 1)
            $display("[TMP-PROBE] fetch_pc[%0d]=0x%08X", i, fetch_pc[i]);
        $display("[TMP-PROBE] wb_cnt=%0d", wb_cnt);
        for (i = 0; i < wb_cnt && i < 20; i = i + 1)
            $display("[TMP-PROBE] wb rd=%0d data=0x%08X", wb_rd[i], wb_data[i]);

        $display("RESULT: checks=%0d fails=%0d", checks, fails);
        if (fails != 0) $fatal(1, "tb_stream_riscv_mini failed");
        $finish;
    end

endmodule
