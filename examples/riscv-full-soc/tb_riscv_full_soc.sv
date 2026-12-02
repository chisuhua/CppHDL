// examples/riscv-full-soc/tb_riscv_full_soc.sv
//
// EXPECT-SRC: .rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc
//
// **full 产品线 SoC 级独立 Verilog TB**（ADR-077 D1 两级顶层 · ADR-078 ·
// change `rv32i-full-soc-assembly-2026-12` · C5 批 · `generated=no` 手写）
//
// ⚠️ **只读根端口**（ADR-072 D1：核的 `dbg_*` / `obs_*` **不是**顶层端口）:
//   根自有 **7** = `top_ext_rst` / `top_prog_we` / `top_prog_addr` / `top_prog_data`
//             / `top_store_count` / `top_writeback_count` / `top_line_id`
//!   ⇒ ⇒ 产品端口 = 框架 2 + 根自有 7 = **9**（= `kFullSocTopPorts`）
//
// ⚠️ **判据 MUST 与 C++ 侧（`tb_riscv_full_soc.cpp` 默认模式）逐条同值**
//   （两侧各 **8** 条 ⇒ ⇒ `interp_checks == min_checks == 8`）
//   ⇒ ⇒ 两侧**各自独立手推**同一组字面量 ⇒ ⇒ 「两后端一致」**不是**正确性证据
//   （仓内 `AGENTS.md` §ANTI-PATTERNS：同构缺陷两后端一致地错）。
//
// ⚠️ **本 TB 同时吃两种产物**（扁平 + 层次化）⇒ ⇒ 顶层 module 名同为 `top`、
//   顶层端口表同源（同一个 `make_flat_module_view`）⇒ ⇒ **连线逐字相同**。

`timescale 1ns/1ps

module tb_riscv_full_soc;

    // ── 时钟 / 复位 ──
    logic clk = 1'b0;
    logic rst = 1'b1;          // 框架复位（default_reset · 高有效电平）

    // ── 根自有输入 ──
    logic        ext_rst = 1'b1;
    logic        prog_we = 1'b0;
    logic [31:0] prog_addr = 32'h0;
    logic [31:0] prog_data = 32'h0;

    // ── 根自有输出 ──
    logic [15:0] store_count;
    logic [15:0] writeback_count;
    logic [31:0] line_id;

    integer checks = 0;
    integer fails  = 0;

    // 手推期望值（ISA 语义 · 与 C++ 侧同一组字面量）
    // ⚠️ `writeback_count` **只计 rd != x0 的写回** ⇒ ⇒ `jal x0, 0` **不写寄存器**
    localparam [31:0] EXP_STORE = 32'd1;   // 只有那条 `sw x1, 0(x2)`（x2 = D-TCM 基址）
    localparam [31:0] EXP_WB    = 32'd2;   // x2（lui）+ x1（addi）· `jal x0` 的 rd = x0 ⇒ 不计
    localparam [31:0] EXP_LINE  = 32'd2;   // full 产品线的序号（mini = 1）

    // 观测窗口（拍）—— 与 C++ 侧同窗口（两侧窗口一致 ⇒ 终值可直接对照）
    localparam integer CYCLES    = 200;
    localparam integer TAIL_IDX  = 160;

    // 程序字（**手推**编码 · 推导见期望源 §「小程序」）
    function automatic logic [31:0] prog_word(input integer idx);
        case (idx)
            // ⚠️ **地址 MUST 是 D-TCM 的全局地址**（C-B5a a2 批）：改路径后 D 侧经
            //    SoC 级 full 互连路由 ⇒ ⇒ 相对地址不再命中 D-TCM（见 change 的
            //    tasks.md F-a1-2）⇒ ⇒ 与 C++ 侧**同一条**固件（编码逐字相同）。
            0:  prog_word = 32'h80010137;  // lui  x2, 0x80010  ⇒ x2 = 0x8001_0000
            1:  prog_word = 32'h02A00093;  // addi x1, x0, 42
            2:  prog_word = 32'h00112023;  // sw   x1, 0(x2)
            3:  prog_word = 32'h0000006F;  // jal  x0, 0（自环）
            default: prog_word = 32'h00000013;  // nop（尾部填充 · G1 纪律）
        endcase
    endfunction

    task automatic expect_eq32(input logic [31:0] got, input logic [31:0] want,
                                input string name);
        begin
            checks = checks + 1;
            if (got !== want) begin
                fails = fails + 1;
                $display("CHECK %s FAIL: got=%0d want=%0d", name, got, want);
            end
        end
    endtask

    task automatic expect_bit(input logic got, input logic want, input string name);
        begin
            checks = checks + 1;
            if (got !== want) begin
                fails = fails + 1;
                $display("CHECK %s FAIL: got=%0b want=%0b", name, got, want);
            end
        end
    endtask

    // ── 16 位计数的 32 位零扩展别名（显式拼接 ⇒ 无 WIDTHEXPAND 警告）──
    wire [31:0] store_count_w = {16'h0, store_count};
    wire [31:0] wb_count_w    = {16'h0, writeback_count};

    // ── DUT 实例（顶层 module 名 = `top` · 扁平与层次化产物**同名**）──
    top dut (
        .default_clock(clk),
        .default_reset(rst),
        .top_ext_rst(ext_rst),
        .top_prog_we(prog_we),
        .top_prog_addr(prog_addr),
        .top_prog_data(prog_data),
        .top_store_count(store_count),
        .top_writeback_count(writeback_count),
        .top_line_id(line_id)
    );

    always #5 clk = ~clk;

    // ── 装载一个字到 I-TCM（装载期 MUST 保持 `ext_rst = 1`）──
    //    返回值：该拍两计数是否仍为 0（聚合给 C3 用）
    task automatic load_word(input integer idx, input logic [31:0] w,
                             output logic clean);
        begin
            @(negedge clk);
            prog_we   = 1'b1;
            prog_addr = idx[31:0];
            prog_data = w;
            @(posedge clk);
            #1;
            prog_we = 1'b0;
            clean = (store_count == 16'h0) && (writeback_count == 16'h0);
        end
    endtask

    integer i;
    integer k;
    logic   clean;
    logic   load_clean;
    logic   monotonic_ok;
    integer store_now;
    integer wb_now;
    integer store_prev;
    integer wb_prev;
    integer tail_store;
    integer tail_wb;

    initial begin
        // ── 框架复位脉冲（`default_reset` 高有效 ⇒ 清所有 `ch_reg` 计数）──
        rst     = 1'b1;
        ext_rst = 1'b1;
        repeat (4) @(posedge clk);
        @(negedge clk);
        rst = 1'b0;

        // ══ C1 / C2：复位后两计数为 0（2 条）══
        expect_eq32(store_count_w, 32'd0, "C1 reset store_count==0");
        expect_eq32(wb_count_w,    32'd0, "C2 reset writeback_count==0");

        // ── 装载：`ext_rst` 保持 1（核被复位 ⇒ 装载动作不产生写回/store）──
        load_clean = 1'b1;
        for (i = 0; i < 3; i = i + 1) begin
            load_word(i, prog_word(i), clean);
            if (!clean) load_clean = 1'b0;
        end
        // 尾部填 NOP（`ch_mem` 初值 0 = 未知 opcode ⇒ 流水线会冻结）
        for (i = 3; i < 64; i = i + 1) begin
            load_word(i, prog_word(i), clean);
            if (!clean) load_clean = 1'b0;
        end

        // ══ C3：装载期两计数全程保持 0（1 条 · `ext_rst` 接反 ⇒ 装载被当指令执行 ⇒ 红）══
        expect_bit(load_clean, 1'b1, "C3 load-time counters stay 0");

        // ── 释放核复位 ──
        @(negedge clk);
        ext_rst = 1'b0;

        // ── 逐拍观测 ──
        store_prev   = 0;
        wb_prev      = 0;
        monotonic_ok = 1'b1;
        tail_store   = 0;
        tail_wb      = 0;
        for (k = 0; k < CYCLES; k = k + 1) begin
            @(posedge clk);
            #1;
            store_now = store_count_w;
            wb_now    = wb_count_w;
            if (k == TAIL_IDX) begin
                tail_store = store_now;
                tail_wb    = wb_now;
            end
            if (store_now < store_prev || wb_now < wb_prev) monotonic_ok = 1'b0;
            store_prev = store_now;
            wb_prev    = wb_now;
        end

        // ══ C4 / C5：手推终值（2 条）══
        expect_eq32(store_count_w, EXP_STORE, "C4 store_count==1");
        expect_eq32(wb_count_w,    EXP_WB,    "C5 writeback_count==1");

        // ══ C6：两计数单调不减（1 条）══
        expect_bit(monotonic_ok, 1'b1, "C6 counters monotonic");

        // ══ C7：尾段不再增长（自环 `jal x0,0` ⇒ 无后续事件）（1 条）══
        expect_bit((store_count_w == tail_store) && (wb_count_w == tail_wb),
                   1'b1, "C7 tail stable");

        // ══ C8：产品线身份（1 条）══
        expect_eq32(line_id, EXP_LINE, "C8 line_id==2");

        $display("RESULT: checks=%0d fails=%0d", checks, fails);
        // ⚠️ **fail-closed**：失败 MUST 以**非零退出码**收尾（`$fatal`）⇒ ⇒ 任何
        //   外部 runner（护栏 ⑤ / CI）都不会把「有断言失败」误读成「跑通了」。
        if (fails != 0) $fatal(1, "tb_riscv_full_soc failed");
        $finish;
    end

endmodule
