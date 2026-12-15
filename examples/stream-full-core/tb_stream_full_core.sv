// examples/stream-full-core/tb_stream_full_core.sv
//
// EXPECT-SRC: .rddf/checks/examples-rtl-expectations.md#stream-full-core-rv32i-core
//
// **stream-bus 产品线 IP 级第二形态独立 Verilog TB**（ADR-090 ·
// change `stream-full-core-ip-form-2026-12` · `generated=no` 手写）
//
// ⚠️ 端口面 = **69**（框架 2 + 根自有 67）⇒ 逐根连接（unused 输出接 sink）。
// ⚠️ `prog_addr` = **字索引**（低 `kTcmAddrWidth` 位 · 不是 SoC 级的绝对字节地址）→
//    装载序列 `prog_addr = idx`（与 SoC 级 `0x8000_0000 + idx*4` 不同）。
// ⚠️ 判据与 C++ 侧（`tb_stream_full_core.cpp` 默认模式）各自独立手推（同值）：
//    「两后端一致」不是正确性证据（根 AGENTS §ANTI-PATTERNS）。
// ⚠️ 同时吃扁平与层次化产物（顶层 module 名同为 `top`、端口表同源）。
//
// 手推程序（15 字 + 64 字 NOP 填充 · 逐条不依赖仓内编码器独立核对）：
//   word  0: `lui  x2, 0x80010`   = 0x80010137  ⇒ x2 = 0x8001_0000（kDtcm.base）
//   word  1: `lui  x3, 0xDEADB`   = 0xDEADB1B7  ⇒ x3 = 0xDEAD_B000
//   word  2: `addi x3, x3, 0x5A5` = 0x5A518193  ⇒ x3 = 0xDEAD_B5A5（kSentinel）
//   word  3: `sw   x3, 0(x2)`     = 0x00312023  ⇒ store 事件 #1（kDtcm.base）
//   word 4..9: NOP ×6             = 0x00000013  ⇒ 延时下界（读回前留 6 拍）
//   word 10: `lw   x4, 0(x2)`     = 0x00012203  ⇒ x4 = kSentinel
//   word 11: `sw   x4, 4(x2)`     = 0x00412223  ⇒ store 事件 #2（kDtcm.base+4）
//   word 12: `addi x10, x0, 42`   = 0x02A00513  ⇒ 末次有效写回 rd=10 data=42
//   word 13: `jal  x0, 0`         = 0x0000006F  ⇒ 自环 pc = 0x8000_0034
//   ⇒ 稳定取指 pc 集合 = {0x8000_0034, 0x8000_0038} · 自环指令字 = 0x0000006F
//   ⇒ 退休指令数下界 = 字 0..13 = 14 条

`timescale 1ns/1ps

module tb_stream_full_core;

    logic clk = 1'b0;
    logic rst = 1'b1;

    // ── 根端口输入（23 根）────────────────────────────────────────
    logic        ext_rst = 1'b1;
    logic        prog_we = 1'b0;
    logic [31:0] prog_addr = 32'h0;
    logic [31:0] prog_data = 32'h0;

    // AXI4-Lite 主口 8 输入：IP 级无 MMIO 从设备 ⇒ 显式 tie 0（程序无 MMIO 访问）
    logic        axil_awready = 1'b0;
    logic        axil_wready  = 1'b0;
    logic [1:0]  axil_bresp   = 2'b00;
    logic        axil_bvalid  = 1'b0;
    logic        axil_arready = 1'b0;
    logic [31:0] axil_rdata   = 32'h0;
    logic [1:0]  axil_rresp   = 2'b00;
    logic        axil_rvalid  = 1'b0;

    // DMA 11 输入：无 DMA 事务 ⇒ 显式 tie 0
    logic [31:0] dma_aw_addr  = 32'h0;
    logic [3:0]  dma_aw_id    = 4'h0;
    logic [3:0]  dma_aw_len   = 4'h0;
    logic [2:0]  dma_aw_size  = 3'h0;
    logic [1:0]  dma_aw_burst = 2'h0;
    logic        dma_aw_valid = 1'b0;
    logic [31:0] dma_w_data   = 32'h0;
    logic [3:0]  dma_w_strb   = 4'h0;
    logic        dma_w_last   = 1'b0;
    logic        dma_w_valid  = 1'b0;
    logic        dma_b_ready  = 1'b0;

    // ── 根端口输出（44 根）────────────────────────────────────────
    logic [31:0] obs_instr_addr;            // sink
    logic [31:0] obs_data_addr;
    logic [31:0] obs_data_write_data;
    logic        obs_data_write_en;
    logic [47:0] obs_perf_cycles;
    logic [47:0] obs_perf_instructions;
    logic [31:0] obs_perf_branch_count;     // sink
    logic [31:0] obs_perf_branch_mispredict;// sink
    logic [31:0] obs_perf_load_use_stalls;  // sink
    logic [31:0] obs_perf_control_stalls;   // sink
    logic [31:0] obs_data_rdata;            // sink

    logic [31:0] dbg_id_instr;
    logic [31:0] dbg_id_pc;
    logic        dbg_id_valid;
    logic        dbg_id_is_branch;          // sink
    logic        dbg_id_is_load;            // sink
    logic        dbg_id_is_store;           // sink
    logic        dbg_branch_taken;          // sink
    logic        dbg_wb_write_en;
    logic [31:0] dbg_wb_write_data;
    logic [4:0]  dbg_wb_rd_addr;
    logic [31:0] dbg_exmem_alu_result;      // sink
    logic [31:0] dbg_exmem_imm;             // sink
    logic [31:0] dbg_exmem_rs2_data;        // sink
    logic        dbg_exmem_valid;           // sink
    logic        dbg_mem_valid_out;         // sink
    logic        dbg_load_use_detected;     // sink
    logic [1:0]  dbg_illegal_reason;

    logic [31:0] axil_awaddr;               // sink
    logic [1:0]  axil_awprot;               // sink
    logic        axil_awvalid;
    logic [31:0] axil_wdata;                // sink
    logic [3:0]  axil_wstrb;                // sink
    logic        axil_wvalid;
    logic        axil_bready;               // sink
    logic [31:0] axil_araddr;               // sink
    logic [1:0]  axil_arprot;               // sink
    logic        axil_arvalid;
    logic        axil_rready;               // sink

    logic        dma_aw_ready;              // sink
    logic        dma_w_ready;               // sink
    logic [3:0]  dma_b_id;                  // sink
    logic [1:0]  dma_b_resp;                // sink
    logic        dma_b_valid;               // sink

    // 未用输出（sink 仅作读取面 · 防 UNUSEDSIGNAL · 见 mini TB 先例）
    wire  _unused_ok = &{1'b0,
        obs_instr_addr, obs_perf_branch_count, obs_perf_branch_mispredict,
        obs_perf_load_use_stalls, obs_perf_control_stalls, obs_data_rdata,
        dbg_id_is_branch, dbg_id_is_load, dbg_id_is_store, dbg_branch_taken,
        dbg_exmem_alu_result, dbg_exmem_imm, dbg_exmem_rs2_data,
        dbg_exmem_valid, dbg_mem_valid_out, dbg_load_use_detected,
        axil_awaddr, axil_awprot, axil_wdata, axil_wstrb, axil_bready,
        axil_araddr, axil_arprot, axil_rready,
        dma_aw_ready, dma_w_ready, dma_b_id, dma_b_resp, dma_b_valid};

    integer checks = 0;
    integer fails  = 0;

    localparam [31:0] EXP_SENTINEL = 32'hDEADB5A5;
    localparam [31:0] EXP_PC_BASE  = 32'h80000000;
    localparam [31:0] EXP_PC_LIMIT = 32'h80001000;
    localparam [31:0] EXP_SELF_PC  = 32'h80000034;
    localparam [31:0] EXP_SELF_NEXT= 32'h80000038;
    localparam [31:0] EXP_SELF_INS = 32'h0000006F;
    localparam integer EXP_MIN_RETIRED = 14;
    localparam integer TAIL_START  = 300;   // 300 拍之后为稳定尾窗口（共 400 拍）
    localparam integer CYCLES      = 400;

    // ── 观测收集（装载期 ext_rst=1 不计）──────────────────────────
    integer      cycle = 0;
    integer      wb_events = 0;
    integer      store_events = 0;
    logic        store_ok = 1'b1;
    logic        saw_wb_x4_ok = 1'b0;
    integer      last_wb_cycle = -1;
    logic [31:0] last_wb_data = 32'h0;
    logic [4:0]  last_wb_rd = 5'h0;
    logic        first_pc_seen = 1'b0;
    logic [31:0] first_pc = 32'hFFFFFFFF;
    logic        fetch_in_window = 1'b1;
    logic        illegal_seen = 1'b0;
    logic        axil_active_seen = 1'b0;
    logic [31:0] selfloop_ins = 32'h0;
    logic        selfloop_ins_seen = 1'b0;
    logic        tail_seen_self = 1'b0;
    logic        tail_seen_next = 1'b0;
    logic        tail_other_pc = 1'b0;

    always @(posedge clk) begin
        if (!rst && !ext_rst) begin
            cycle <= cycle + 1;
            if (dbg_id_valid === 1'b1) begin
                if (dbg_id_pc < EXP_PC_BASE || dbg_id_pc >= EXP_PC_LIMIT)
                    fetch_in_window <= 1'b0;
                if (!first_pc_seen) begin
                    first_pc_seen <= 1'b1;
                    first_pc <= dbg_id_pc;
                end
                if (dbg_id_pc == EXP_SELF_PC) begin
                    selfloop_ins <= dbg_id_instr;
                    selfloop_ins_seen <= 1'b1;
                end
                if (cycle >= TAIL_START) begin
                    if (dbg_id_pc == EXP_SELF_PC)      tail_seen_self <= 1'b1;
                    else if (dbg_id_pc == EXP_SELF_NEXT) tail_seen_next <= 1'b1;
                    else                               tail_other_pc <= 1'b1;
                end
            end
            if (dbg_illegal_reason !== 2'b00) illegal_seen <= 1'b1;
            if (axil_awvalid === 1'b1 || axil_wvalid === 1'b1 || axil_arvalid === 1'b1)
                axil_active_seen <= 1'b1;
            if (obs_data_write_en === 1'b1) begin
                store_events <= store_events + 1;
                if ((obs_data_addr !== 32'h80010000 &&
                     obs_data_addr !== 32'h80010004) ||
                    obs_data_write_data !== EXP_SENTINEL)
                    store_ok <= 1'b0;
            end
            if (dbg_wb_write_en === 1'b1) begin
                wb_events <= wb_events + 1;
                last_wb_cycle <= cycle;
                last_wb_rd <= dbg_wb_rd_addr;
                last_wb_data <= dbg_wb_write_data;
                if (dbg_wb_rd_addr == 5'd4 && dbg_wb_write_data == EXP_SENTINEL)
                    saw_wb_x4_ok <= 1'b1;
            end
        end
    end

    task automatic expect_eq32(input logic [31:0] got, input logic [31:0] want,
                                input string name);
        begin
            checks = checks + 1;
            if (got !== want) begin
                fails = fails + 1;
                $display("CHECK %s FAIL: got=%0h want=%0h", name, got, want);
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

    task automatic expect_ge(input integer got, input integer want, input string name);
        begin
            checks = checks + 1;
            if (got < want) begin
                fails = fails + 1;
                $display("CHECK %s FAIL: got=%0d want>=%0d", name, got, want);
            end
        end
    endtask

    // ── 程序字（手推 · 见文件头逐条注）───────────────────────────
    function automatic logic [31:0] prog_word(input integer idx);
        begin
            case (idx)
                0:  prog_word = 32'h80010137;   // lui  x2, 0x80010
                1:  prog_word = 32'hDEADB1B7;   // lui  x3, 0xDEADB
                2:  prog_word = 32'h5A518193;   // addi x3, x3, 0x5A5
                3:  prog_word = 32'h00312023;   // sw   x3, 0(x2)
                4:  prog_word = 32'h00000013;   // nop
                5:  prog_word = 32'h00000013;   // nop
                6:  prog_word = 32'h00000013;   // nop
                7:  prog_word = 32'h00000013;   // nop
                8:  prog_word = 32'h00000013;   // nop
                9:  prog_word = 32'h00000013;   // nop
                10: prog_word = 32'h00012203;   // lw   x4, 0(x2)
                11: prog_word = 32'h00412223;   // sw   x4, 4(x2)
                12: prog_word = 32'h02A00513;   // addi x10, x0, 42
                13: prog_word = 32'h0000006F;   // jal  x0, 0
                default: prog_word = 32'h00000013;  // nop
            endcase
        end
    endfunction

    top dut (
        .default_clock(clk),
        .default_reset(rst),
        .top_ext_rst(ext_rst),
        .top_prog_we(prog_we),
        .top_prog_addr(prog_addr),
        .top_prog_data(prog_data),
        .top_axil_awready(axil_awready),
        .top_axil_wready(axil_wready),
        .top_axil_bresp(axil_bresp),
        .top_axil_bvalid(axil_bvalid),
        .top_axil_arready(axil_arready),
        .top_axil_rdata(axil_rdata),
        .top_axil_rresp(axil_rresp),
        .top_axil_rvalid(axil_rvalid),
        .top_dma_aw_addr(dma_aw_addr),
        .top_dma_aw_id(dma_aw_id),
        .top_dma_aw_len(dma_aw_len),
        .top_dma_aw_size(dma_aw_size),
        .top_dma_aw_burst(dma_aw_burst),
        .top_dma_aw_valid(dma_aw_valid),
        .top_dma_w_data(dma_w_data),
        .top_dma_w_strb(dma_w_strb),
        .top_dma_w_last(dma_w_last),
        .top_dma_w_valid(dma_w_valid),
        .top_dma_b_ready(dma_b_ready),
        .top_obs_instr_addr(obs_instr_addr),
        .top_obs_data_addr(obs_data_addr),
        .top_obs_data_write_data(obs_data_write_data),
        .top_obs_data_write_en(obs_data_write_en),
        .top_obs_perf_cycles(obs_perf_cycles),
        .top_obs_perf_instructions(obs_perf_instructions),
        .top_obs_perf_branch_count(obs_perf_branch_count),
        .top_obs_perf_branch_mispredict(obs_perf_branch_mispredict),
        .top_obs_perf_load_use_stalls(obs_perf_load_use_stalls),
        .top_obs_perf_control_stalls(obs_perf_control_stalls),
        .top_obs_data_rdata(obs_data_rdata),
        .top_dbg_id_instr(dbg_id_instr),
        .top_dbg_id_pc(dbg_id_pc),
        .top_dbg_id_valid(dbg_id_valid),
        .top_dbg_id_is_branch(dbg_id_is_branch),
        .top_dbg_id_is_load(dbg_id_is_load),
        .top_dbg_id_is_store(dbg_id_is_store),
        .top_dbg_branch_taken(dbg_branch_taken),
        .top_dbg_wb_write_en(dbg_wb_write_en),
        .top_dbg_wb_write_data(dbg_wb_write_data),
        .top_dbg_wb_rd_addr(dbg_wb_rd_addr),
        .top_dbg_exmem_alu_result(dbg_exmem_alu_result),
        .top_dbg_exmem_imm(dbg_exmem_imm),
        .top_dbg_exmem_rs2_data(dbg_exmem_rs2_data),
        .top_dbg_exmem_valid(dbg_exmem_valid),
        .top_dbg_mem_valid_out(dbg_mem_valid_out),
        .top_dbg_load_use_detected(dbg_load_use_detected),
        .top_dbg_illegal_reason(dbg_illegal_reason),
        .top_axil_awaddr(axil_awaddr),
        .top_axil_awprot(axil_awprot),
        .top_axil_awvalid(axil_awvalid),
        .top_axil_wdata(axil_wdata),
        .top_axil_wstrb(axil_wstrb),
        .top_axil_wvalid(axil_wvalid),
        .top_axil_bready(axil_bready),
        .top_axil_araddr(axil_araddr),
        .top_axil_arprot(axil_arprot),
        .top_axil_arvalid(axil_arvalid),
        .top_axil_rready(axil_rready),
        .top_dma_aw_ready(dma_aw_ready),
        .top_dma_w_ready(dma_w_ready),
        .top_dma_b_id(dma_b_id),
        .top_dma_b_resp(dma_b_resp),
        .top_dma_b_valid(dma_b_valid)
    );

    always #5 clk = ~clk;

    integer i;
    logic   load_clean;
    logic   clean_now;

    // 装载一个字到 I-TCM（**字索引**语义 · 装载期保持 ext_rst=1）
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
            clean = (obs_perf_instructions[31:0] == 32'h0) && (dbg_wb_write_en === 1'b0);
        end
    endtask

    initial begin
        rst     = 1'b1;
        ext_rst = 1'b1;
        repeat (4) @(posedge clk);
        @(negedge clk);
        rst = 1'b0;

        load_clean = 1'b1;
        for (i = 0; i < 64; i = i + 1) begin
            load_word(i, prog_word(i), clean_now);
            if (!clean_now) load_clean = 1'b0;
        end

        @(negedge clk);
        ext_rst = 1'b0;

        repeat (CYCLES) @(posedge clk);
        #1;

        // ── 判据（14 条 · 与 C++ 侧各自独立手推）───────────────────
        // V1 装载期核在复位 ⇒ 退休计数 / 写回事件保持 0
        expect_bit(load_clean, 1'b1, "V1 load-time perf_instructions==0 && wb_write_en==0");
        // V2 首次 ID 有效 pc == 0x8000_0000（PC 复位值 = kItcm.base）
        expect_eq32(first_pc, EXP_PC_BASE, "V2 first dbg_id_pc==0x80000000");
        // V3 store 事件恰 2 次且落点/数据 == 手推（kDtcm.base / +4）
        expect_eq32(store_events[31:0], 32'd2, "V3 store_events==2");
        expect_bit(store_ok, 1'b1, "V3b store addrs==kDtcm.base/base+4 && data==kSentinel");
        // V3c 读回判据：写回 rd=4 data=kSentinel（store 落盘 + load 读回整链）
        expect_bit(saw_wb_x4_ok, 1'b1, "V3c write-back rd=4 data=kSentinel");
        // V4 写回事件确实发生
        expect_ge(wb_events, 1, "V4 wb_events>=1");
        // V5 末次有效写回 rd==10（手推 word11）
        expect_eq32({27'h0, last_wb_rd}, 32'd10, "V5 last wb rd==10");
        // V6 末次有效写回 data==42（手推）
        expect_eq32(last_wb_data, 32'd42, "V6 last wb data==42");
        // V7 尾窗无新写回（自环已建立）
        expect_bit((last_wb_cycle >= 0) && (last_wb_cycle < TAIL_START),
                   1'b1, "V7 no write-back in tail window (self-loop settled)");
        // V8 尾窗取指 pc 集合 == {0x30, 0x34}（两成员均见，无其它）
        expect_bit(tail_seen_self && tail_seen_next && !tail_other_pc, 1'b1,
                   "V8 tail fetch-pc set=={0x80000034,0x80000038}");
        // V9 自环 pc 处指令字 == jal x0,0 = 0x0000006F
        expect_bit(selfloop_ins_seen, 1'b1, "V9 self-loop pc fetched");
        expect_eq32(selfloop_ins, EXP_SELF_INS, "V9b instruction at self-loop==0x0000006F");
        // V10 全程 dbg_illegal_reason == 0
        expect_bit(illegal_seen, 1'b0, "V10 dbg_illegal_reason==0 throughout");
        // V11 取指 pc 全在 I-TCM 窗口
        expect_bit(fetch_in_window, 1'b1, "V11 fetch pc inside I-TCM window");
        // V12 axil 3 个请求输出恒不活跃（程序无 MMIO 访问）
        expect_bit(axil_active_seen, 1'b0, "V12 axil awvalid/wvalid/arvalid never active");
        // V13 性能计数器直通（cycles>0 · instructions>=13）
        expect_ge(obs_perf_cycles[31:0], 1, "V13 obs_perf_cycles>0");
        expect_ge(obs_perf_instructions[31:0], EXP_MIN_RETIRED,
                  "V13b obs_perf_instructions>=14");

        $display("RESULT: checks=%0d fails=%0d", checks, fails);
        if (fails != 0) $fatal(1, "tb_stream_full_core failed");
        $finish;
    end

endmodule
