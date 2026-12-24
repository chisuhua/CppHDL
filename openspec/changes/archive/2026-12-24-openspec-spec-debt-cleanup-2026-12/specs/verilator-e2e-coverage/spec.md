# Capability: verilator-e2e-coverage

## MODIFIED Requirements

### Requirement: codegen 模板测试 MUST 升级为 verilator --lint-only 真 lint

至少 8 个 `tests/test_verilog_{arith,compare,shift,gen}.cpp` 的 `TEST_CASE` **MUST** 在原有 regex 字符串断言基础上，**追加**调用共享 helper `ch_test::lint_verilog(verilog)`（`tests/external_tool_helpers.h`，内部 `verilator --lint-only -Wno-fatal -Wno-WIDTH -Wno-UNOPTFLAT`），要求 exit code == 0。被升级的 8+ 个 TEST_CASE **SHALL** 从 `test_verilog_{arith,compare,shift,gen}` 各自至少 1 个，覆盖 add / mul / eq / shl / shr / always_ff / reduce / extend 8 类操作。

#### Scenario: VerilogGen - ArithAdd lint 升级

- **WHEN** `tests/test_verilog_arith.cpp::VerilogGen - ArithAdd` 跑通原有 regex 断言后
- **AND** 追加 `ch_test::lint_verilog(verilog)` 真 lint
- **THEN** `verilator --lint-only` 退出码 == 0

#### Scenario: VerilogGen - RegisterWithComplexLogic lint 升级

- **WHEN** `tests/test_verilog_gen.cpp::VerilogGen - RegisterWithComplexLogic` 跑通原有 regex 断言后
- **AND** 追加真 lint
- **THEN** `verilator --lint-only` 退出码 == 0（确认 `always_ff @(posedge clk)` 模板可解析）

#### Scenario: 8 个升级 TEST_CASE 全部 lint 通过

- **WHEN** `ctest -R "test_verilog_(arith|compare|shift|gen)" --output-on-failure`
- **THEN** 至少 8 个 TEST_CASE 包含 lint 断言，全部通过
- **NOTE**: 保留原 regex 断言作为 fast path；lint 断言在 verilator 不可用时 SKIP（同 `test_verilog_external.cpp` 模式）

### Requirement: 代表性 Memory 设计在 Verilator 仿真下行为契约

`tests/test_verilator_memory_e2e.cpp` **MUST** 覆盖至少 2 个 memory/burst 类场景：sync FIFO（`ch_mem` + rd/wr pointer + full/empty）和 AXI4-Full Slave（5-channel handshake + burst=4 笔 write/read）。每个场景 **MUST** 同时跑 `InterpreterBackend` 与 `VerilatorBackend`，对比 `data_map_` 终值；burst 写读场景验证 `rdata` 序列与写入顺序一致。

#### Scenario: Sync FIFO trace parity 16 cycle

- **WHEN** fixture 为 `SyncFifoFixture`（`ch_mem<N>` + rd/wr pointer + `full`/`empty` 标志绑独立 `ch_out`），写入 1 笔、读出 1 笔
- **AND** interpreter + verilator 各跑 16 cycle
- **THEN** 16 cycle 内 `data_map_` 中 `full`/`empty` 状态序列在两后端必须一致
- **AND** 读出 data 终值在两后端必须等于写入 data

> ⚠️ **归因订正（2026-10-22，`chlib-stream-semantics-2026-10`）**：原文本称该 fixture
> 「简化自 `examples/spinalhdl-ported/fifo/stream_fifo_example.cpp::FiFo`」——
> **该归因不准确**：fixture **已实现**空/满门控
> （`will_write = wr_en & !full_reg` / `will_read = rd_en & !empty_reg`，双指针受门），
> 而它所「简化自」的 example **没有**该门控 ⇒ example 的指针在满/空时照常前进 ⇒
> cycle 5 起进入**假满**并永久卡死。
> ⇒ fixture 与 example **不是**同一语义；example 只能作为「0-cycle 数据通路」的参照，
> **MUST NOT** 被当作「正确实现」的参照。

#### Scenario: AXI4-Full burst write+read 4 笔

- **WHEN** fixture 为 `AxiFullFixture`（简化自 `tests/test_axi4_full_burst.cpp` 的 AXI4-Full slave 形态，5-channel handshake + burst=4 笔），先后发 1 次 burst write 4 笔（`0x11, 0x22, 0x33, 0x44`）+ 1 次 burst read 4 笔
- **AND** interpreter + verilator 各跑到 burst read 完成
- **THEN** `rdata` 序列（4 笔）在两后端必须 == `[0x11, 0x22, 0x33, 0x44]`（按写入顺序）

#### Scenario: chlib stream FIFO 的 FWFT 逐拍 parity

- **WHEN** fixture 为 `chlib::stream_fifo`（`include/chlib/stream.h`），序列覆盖
  push / pop / 空 FIFO / 满 FIFO
- **AND** 用 `DUAL_BACKEND_TEST_PAIR` 跑 interpreter + verilator
- **THEN** 两后端的 `payload` 与 `valid` **逐拍**序列必须完全一致

> ⚠️ FWFT 的 0-cycle 语义是历史上漂移过的地方
> （`sim-mem-read-timing-align-2026-10` 才发现 interpreter 与 Verilog 差 1 拍）
> ⇒ 只跑 interpreter 的断言 MUST NOT 被当作该契约已被守住的证据。
> 详见 capability `chlib-stream-semantics` 的「`chlib::stream_fifo` 的行为 MUST 有
> 双后端 parity 覆盖」。

## REMOVED Requirements

### Requirement: 误导命名的 verilator 测试 MUST 改名

### Requirement: 8 阶段 tasks.md MUST 包含全部覆盖补足（6 实施阶段 + 2 verify gate）
