// examples/stream-full-soc/tb_stream_full_soc.sv
//
// EXPECT-SRC: .rddf/checks/examples-rtl-expectations.md#stream-full-rv32i-soc
//
// **stream-bus 产品线 SoC 级独立 Verilog TB**（ADR-088 · change
// `stream-interface-hw-and-soc-2026-12` · b4 批 · `generated=no` 手写）
//
// ⚠️ 根端口面与 legacy `tb_riscv_full_soc.sv` **逐字同集**（框架 2 + 根自有 7 = 9）
//   —— 差分 harness 可共享；唯一**故意**差异 = `line_id == 3`（产品线身份 ·
//   legacy==2 不动 · golden manifest 已登记）。
//
// ⚠️ 判据与 C++ 侧（`tb_stream_full_soc.cpp` 默认模式的 A 组）逐条同值（各 8 条）；
//   两侧字面量**各自独立手推**（「两后端一致」不是正确性证据 · 根 AGENTS §ANTI-PATTERNS）。
// ⚠️ 同时吃扁平与层次化产物（顶层 module 名同为 `top`、端口表同源）。

`timescale 1ns/1ps

module tb_stream_full_soc;

    logic clk = 1'b0;
    logic rst = 1'b1;

    logic        ext_rst = 1'b1;
    logic        prog_we = 1'b0;
    logic [31:0] prog_addr = 32'h0;
    logic [31:0] prog_data = 32'h0;

    logic [15:0] store_count;
    logic [15:0] writeback_count;
    logic [31:0] line_id;

    integer checks = 0;
    integer fails  = 0;

    // 手推期望（P0 · 与 C++ 侧同一组数字、独立推导）：
    //   写回 = 字 0/1/2/4/5/7/8/9/10 ⇒ 9；store = 字 3+11 ⇒ 2
    localparam [31:0] EXP_STORE = 32'd2;
    localparam [31:0] EXP_WB    = 32'd9;
    localparam [31:0] EXP_LINE  = 32'd3;   // ⚠ stream 线身份（legacy=2）

    localparam integer CYCLES    = 300;
    localparam integer TAIL_IDX  = 240;

    function automatic logic [31:0] prog_word(input integer idx);
        case (idx)
            0:  prog_word = 32'h80010137;  // lui  x2, 0x80010
            1:  prog_word = 32'hDEADB1B7;  // lui  x3, 0xDEADB
            2:  prog_word = 32'h5A518193;  // addi x3, x3, 0x5A5
            3:  prog_word = 32'h00312023;  // sw   x3, 0(x2)
            4:  prog_word = 32'h00000493;  // addi x9, x0, 0
            5:  prog_word = 32'h00012203;  // lw   x4, 0(x2)
            6:  prog_word = 32'h00321463;  // bne  x4, x3, +8
            7:  prog_word = 32'h00100293;  // addi x5, x0, 1
            8:  prog_word = 32'h90000337;  // lui  x6, 0x90000
            9:  prog_word = 32'h00032383;  // lw   x7, 0(x6)
            10: prog_word = 32'h00700413;  // addi x8, x0, 7
            11: prog_word = 32'h00812023;  // sw   x8, 0(x2)
            12: prog_word = 32'h0000006F;  // jal  x0, 0
            default: prog_word = 32'h00000013;  // nop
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

    wire [31:0] store_count_w = {16'h0, store_count};
    wire [31:0] wb_count_w    = {16'h0, writeback_count};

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

    task automatic load_word(input integer idx, input logic [31:0] w,
                             output logic clean);
        begin
            @(negedge clk);
            prog_we   = 1'b1;
            prog_addr = 32'h8000_0000 + idx[31:0] * 4;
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
        rst     = 1'b1;
        ext_rst = 1'b1;
        repeat (4) @(posedge clk);
        @(negedge clk);
        rst = 1'b0;

        expect_eq32(store_count_w, 32'd0, "C1 reset store_count==0");
        expect_eq32(wb_count_w,    32'd0, "C2 reset writeback_count==0");

        load_clean = 1'b1;
        for (i = 0; i < 64; i = i + 1) begin
            load_word(i, prog_word(i), clean);
            if (!clean) load_clean = 1'b0;
        end

        expect_bit(load_clean, 1'b1, "C3 load-time counters stay 0");

        @(negedge clk);
        ext_rst = 1'b0;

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

        expect_eq32(store_count_w, EXP_STORE, "C4 store_count==2 (liveness past DECERR)");
        expect_eq32(wb_count_w,    EXP_WB,    "C5 writeback_count==9 (hit loop: bne not taken)");
        expect_bit(monotonic_ok, 1'b1, "C6 counters monotonic");
        expect_bit((store_count_w == tail_store) && (wb_count_w == tail_wb),
                   1'b1, "C7 tail stable");
        expect_eq32(line_id, EXP_LINE, "C8 line_id==3 (stream line identity)");

        $display("RESULT: checks=%0d fails=%0d", checks, fails);
        if (fails != 0) $fatal(1, "tb_stream_full_soc failed");
        $finish;
    end

endmodule
