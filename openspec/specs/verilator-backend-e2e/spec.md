# verilator-backend-e2e Specification

## Purpose

定义 **Verilator 后端与 CppHDL 解释器在端到端行为上的对齐契约** —— 同一份设计分别跑解释器与 Verilator 仿真时，两者在**可观测顶层端口**上 MUST 给出一致的结果。

- **覆盖**：① **符号解析**（后端 MUST 真实 `dlopen` 生成的共享库并解析出**全部 7 个**入口符号，缺一 MUST 优雅失败并报出缺失符号名）⇒ ⇒ ② **数据同步**（设计状态与仿真模型之间的双向读写 MUST 是真的读写，不是日志）⇒ ⇒ ③ **时钟模型**（1 cycle MUST 等于 3 次求值调用：组合求值 1 次 + 时钟沿相关求值 2 次）⇒ ⇒ ④ **缓存**（同一份设计的第二次初始化 MUST 命中缓存，MUST NOT 重跑编译子进程）⇒ ⇒ ⑤ **字面量宽度**（生成的 Verilog 字面量 MUST 落在目标 wire 宽度内 ⇒ ⇒ 否则 Verilator 报 `Too many digits` 硬错）⇒ ⇒ ⑥ **输出传播**（组合 `assign` 与 `always_ff` 两条路径的值 MUST 都回到可观测状态）。
- **为什么存在**：Verilator 后端是**第二条执行路径** ⇒ ⇒ 它与解释器不一致时，缺陷会在「只在 Verilator 跑」的交付面上暴露 ⇒ ⇒ 本 capability 是那条路径的一致性锚点。
- **边界**：本 capability **只管「两后端一致」**；**不**规定 Verilator 的**具体建模方式**（时钟序列 / 缓存键算法 / 生成命令属实现细节，会随 ADR-035 演进 ⇒ ⇒ 本规范只钉**可观测行为**）⇒ **不**覆盖「覆盖率的充分性」（⇒ 归 `verilator-e2e-coverage`）⇒ **不**覆盖「失败怎么被报告」（⇒ 归 `verilator-error-flow`）。

## Requirements

### Requirement: dlopen 真实 Vtop 与 extern "C" 符号解析
`VerilatorBackend::initialize()` 在两阶段编译（`verilator --cc` 生成 `obj_dir/`，再由 `g++ -shared -fPIC -std=c++17 -o libVtop.so` 链接对象与 `sim_main.cpp`）产出 `libVtop.so` 后，**MUST** 真实 `dlopen` 该共享库并 `dlsym` 解析 **7 个**符号 (`new_Vtop`, `eval_Vtop`, `final_Vtop`, `delete_Vtop`, `set_input_Vtop`, `get_output_Vtop`, `get_field_ptr_Vtop`)。任一符号缺失 **MUST** `dlclose` + 返回 false，且 `CHWARN` log 缺失符号名。

#### Scenario: 7 符号全部成功解析
- **WHEN** `dlopen libVtop.so` 成功且 7 个 dlsym 都返回非 nullptr
- **THEN** `factory()` 创建 Vtop 实例，top_instance_ 非 nullptr，eval_fn_/final_fn_ 非 nullptr
- **THEN** `build_port_access_table()` 调 `get_field_ptr_Vtop` 填充所有 port 的 field_ptr
- **THEN** 第二次 `initialize()` 复用 dl_handle_ 不重新 dlopen

#### Scenario: 符号缺失优雅失败
- **WHEN** dlsym 任意一个返回 nullptr
- **THEN** `dlclose(dl_handle_)` + `dl_handle_ = nullptr` + 返回 false
- **THEN** `CHWARN("dlsym missing symbol: factory=%p eval=%p ...", ...)` log 指针地址

### Requirement: data_map ↔ Vtop 双向同步 (Phase 3.3 核心契约)
`VerilatorBackend::sync_inputs_to_vtop()` 与 `sync_outputs_from_vtop()` **MUST** 真正遍历 `port_access_` 表，把 `data_map_->at(id)` 写入 Vtop 字段、从 Vtop 字段读回 `data_map_->at(id)`。**MUST NOT** 仅 `CHINFO` log 而不读写数据。

#### Scenario: input field 写入生效
- **WHEN** `data_map_->at(id) = new_value`，然后 `eval_combinational()` 被调用
- **THEN** Vtop 内部对应 field_ptr 指向的位在 eval 后反映 new_value（通过 `get_output_Vtop` 读回能验）

#### Scenario: output field 读回正确
- **WHEN** Vtop 内部某个 output field 在 eval 后产生新值
- **THEN** `sync_outputs_from_vtop()` 把该新值写回 `data_map_->at(id)`

#### Scenario: 多 port 顺序与 SpinalHDL 一致
- **WHEN** port_access_ 有 N 个 entry（按 port id 升序）
- **THEN** sync_inputs 顺序写入 id=0, 1, ..., N-1（与 SpinalHDL VerilatorBackend `ISignalAccess*[]` 模式一致）

### Requirement: 3-eval/tick 时钟模型 (Phase 3.4 契约)
1 cycle **MUST** 等于 3 次 eval 调用，对应 ADR-009 仿真求值顺序：`eval_combinational → eval → eval_combinational`。

#### Scenario: 1 cycle 后 sequential 信号翻转
- **WHEN** 一个 4-bit counter 设计跑 Verilator sim 1 cycle (3 evals)
- **THEN** counter_value 增 1（与解释器 cycle-1 后 counter_value == 1 一致）

#### Scenario: default_clock 字段在 eval 前翻转
- **WHEN** `eval_sequential()` 被调用
- **THEN** 第一次 sync_inputs 前 Vtop.default_clock 字段被置 1 (posedge 模拟)
- **THEN** `eval_fn_()` 调用后 Vtop.default_clock 字段被置 0（falling edge）

#### Scenario: clock_node_id_ 未命中时跳过
- **WHEN** context 没有 type_clock 节点
- **THEN** clock_node_id_ == UINT32_MAX，eval_sequential 仅 sync + eval 不翻转 default_clock

### Requirement: SHA-1 cache hit 不触发 verilator 子进程 (Phase 3.5 契约)
第二次 `initialize()` 对同一 verilog source **MUST** 检测 `~/.cache/cpphdl/verilator/` 下该 SHA-1 key 子目录中的 `libVtop.so` 存在并跳过两阶段编译调用（`verilator --cc` + `g++ -shared`）。

#### Scenario: cache miss 触发编译
- **WHEN** cache_path_for_key() 返回路径不存在
- **THEN** invoke_verilator() 被调用，两阶段编译子进程 spawn
- **THEN** 编译成功后 `libVtop.so` 拷贝到 cache 路径

#### Scenario: cache hit 跳过编译 (< 100ms)
- **WHEN** 同一 verilog source 第二次 initialize()，cache 路径存在
- **THEN** invoke_verilator() **NOT** 被调用
- **THEN** dlopen_top() 直接 load cached `libVtop.so`
- **THEN** 整个 initialize() 路径耗时 < 100ms

### Requirement: VCD trace dump 写出有效文件 (Phase 3.6 契约)
`enable_vcd(true)` 仅置位 VCD 开关；VCD 写出 **MUST** 由显式 `dump_vcd(sim_time)` 调用驱动（生产路径不按拍自动调用 —— 每拍自动 dump 为实现缺口，另行立项登记）。`dump_vcd` 每次调用 **MUST** 递增 `vcd_call_count()`；开关开启且 `data_map_` 可用时懒打开工作目录下的 `sim.vcd`，写出 VCD 头（`$timescale` / `$scope module top` / `$var` 声明 / `$enddefinitions`）与单拍时间戳行及二进制信号值行。

#### Scenario: VCD header 写入
- **WHEN** `enable_vcd(true)` 后调用 `dump_vcd(0)`
- **THEN** `sim.vcd` 文件存在，包含 `$timescale`, `$scope module top`, `$var` declarations

#### Scenario: cycle 信号 dump
- **WHEN** 开关开启后连续调用 `dump_vcd(t)` 3 次
- **THEN** `sim.vcd` 文件包含 3 个 `#<time>` 时间戳行 + 信号值行
- **AND** `vcd_call_count()` == 3

### Requirement: e2e 端到端与解释器结果一致 (Phase 7.5 契约)
Verilator sim 后端跑 `samples/counter.cpp` 与 `tests/test_verilator_complex_e2e.cpp::ComplexE2E - Rv32iShortInstructionTraceParity` **MUST** 产生与 CppHDL 解释器**逻辑等价**的结果（counter_value 相等、`perf_instructions` 相等）。

#### Scenario: counter sim 50 cycle 一致
- **WHEN** `samples/counter.cpp` 跑 Verilator sim 50 cycle
- **THEN** counter_value == 50（与 CppHDL 解释器跑 50 cycle 的 counter_value 一致）

#### Scenario: ChipForge 5-stage CPU vendored ELF tohost=1
- **WHEN** `Rv32iPipelineFixture`（RV32I 5-stage 流水线 + 3 条无语义冒险指令 + NOP padding）在 interpreter 与 verilator 两后端各跑 20 cycle
  （原跨仓 ChipForge vendored ELF fixture 不在本仓；本仓对等形态 = `tests/test_verilator_complex_e2e.cpp::ComplexE2E - Rv32iShortInstructionTraceParity`）
- **THEN** 两后端 `perf_instructions` 相等（当前金标 == 16）
- **AND** 两后端都观测到 x3 写回（`wb_write_en && wb_rd_addr == 3 && wb_write_data == 3`）

### Requirement: codegen 字面量值 MUST mask 到目标 wire 宽度内

The Verilog code generator **MUST** emit literal RHS values whose numeric value fits within the target wire's declared width. Specifically: for any `ch_uint<N>` expression involving a literal operand (e.g., `ch_uint<N>(int_value)` or `acc ^ ch_uint<N>(i)`), the generated Verilog literal's hex digit count **MUST** fit in `N` bits when written as `N'h<value>`. The implementation **MUST** mask `value` to `width` bits inside `verilogwriter::get_literal_str` before formatting the literal: `value_masked = value & ((1ULL << width) - 1)` (with width=0 returning 0, width>=64 returning the original value). This applies to all binary operations (XOR, ADD, SUB, MUL, AND, OR, SHL, SHR, etc.) RHS slots where the operand is a literal, and to the LHS/RHS slots of `print_concat` where at least one side is a literal.

The legacy 1-argument `verilogwriter::get_literal_str(const sdata_type &val)` signature is preserved unchanged — the fix is purely internal mask arithmetic. Empirical evidence (`include/ast/ast_nodes.h:litimpl` constructs with `value.bitwidth()`) shows `lit_node->size() == val.bv_.size()`, so the existing single-argument API already receives the correct target width via `val.bv_.size()`.

#### Scenario: ch_uint<8>(256) produces 8'h0 literal (not 8'h100)

- **WHEN** user executes `ch_uint<8> a(256_d);` or equivalent `auto a = ch_uint<8>(256);` in an active context
- **AND** the codegen emits the assign statement for `a`
- **THEN** the literal **MUST** be `8'h0` (i.e., `256 & 0xFF == 0`)
- **AND** **MUST NOT** be `8'h100` (which has 3 hex digits, exceeding 8-bit capacity and triggers Verilator `%Error: Too many digits for 8 bit number`)
- **NOTE**: `8'h100` is NOT a "valid SystemVerilog 2017 truncation" — Verilator treats it as a hard syntax error, not a width-truncation warning. `-Wno-fatal` does not rescue this error.

#### Scenario: ch_uint<8>(999) produces 8'he7 literal (TC-07 depth=1000 critical case)

- **WHEN** user executes `auto lit = ch_uint<8>(999);` or the XOR chain accumulation `acc = acc ^ ch_uint<8>(i);` where `i == 999`
- **AND** codegen prepares the RHS literal for `acc`
- **THEN** the literal **MUST** be `8'he7` (i.e., `999 & 0xFF == 231 == 0xE7`)
- **AND** **MUST NOT** be `8'h3e7` (the bug state — Verilator rejects with `%Error: Too many digits for 8 bit number`)
- **AND** the resulting TC-07 depth=1000 verilog file **MUST** parse under `verilator --lint-only -Wno-fatal` without any `%Error: Too many digits` message

#### Scenario: ch_uint<8>(0) and ch_uint<8>(1) remain unchanged (no mask regression)

- **WHEN** user executes `ch_uint<8> a(0);` or `ch_uint<8> a(1);`
- **THEN** the literal **MUST** remain `8'h0` and `8'h1` respectively
- **AND** the mask implementation **MUST NOT** alter values already within `[0, 2^width)`

#### Scenario: mask behavior at width boundary

- **WHEN** codegen processes a literal of `width=0` (defensive, should not occur in practice)
- **THEN** the implementation returns `8'h0` (or appropriate zero-valued literal) without undefined behavior from `(1ULL << 0) - 1`
- **WHEN** codegen processes a literal of `width >= 64` (ADR-035 64-bit cap)
- **THEN** the implementation preserves the original value without mask truncation (since `uint64_t` cannot represent the full `1ULL << 64` mask)

#### Scenario: TC-07 depth=1000 XOR chain verilog passes verilator --lint-only

- **WHEN** `tests/benchmark/perf_main.cpp` `Tc07XorChain` compiles with `depth=1000` and generates Verilog
- **AND** Verilator parses the output file via `verilator --lint-only -Wno-fatal`
- **THEN** parsing succeeds with exit code 0
- **AND** the output contains no `%Error: Too many digits for N bit number` message
- **NOTE**: This was the primary symptom of the bug pre-fix (verified: `%Error: top.v:3542:49: Too many digits for 8 bit number: '8'h109'`). After the mask fix, all 1000 XOR nodes generate literals with hex digit counts fitting in 8 bits.

### Requirement: VerilatorBackend MUST 正确传播 Vtop 输出到 Simulator 的 data_map

The Verilator backend (`src/core/verilator_backend.cpp`) SHALL propagate Vtop output field values — both combinational wires (`assign ...` expressions) and sequential register updates (`always_ff @(posedge clk)` blocks) — back to the Simulator's `data_map_` after each `eval()` cycle. The dispatch sequence MUST allow Verilator's edge-detection infrastructure (`VlClockSig` / `VlClockReceiver`) to function correctly by NOT round-tripping the clock field through `data_map_` during `eval_sequential()`.

#### Scenario: Combinational wire reflected in data_map after single tick

- **WHEN** a port is driven by a combinational output expression in the generated Verilog
  （`assign ...` 表达式，其输入 MAY 含寄存器）
- **AND** the upstream inputs are set via `sim.set_input_value(...)`
- **AND** `sim.tick()` is called once
- **THEN** the corresponding entry in `sim.data_map()` SHALL match the assigned value
- **AND** the existing `tests/test_axi_lite_verilator_e2e.cpp::WriteReadReg0ThroughBackend` test case **MUST** see `bvalid_v == 1` after the **W-beat tick**（`WVALID` 被拉高且 `WREADY` 拉高的那一拍之后）
- **AND** that test case MUST see `awready_v == 0` after the W-beat tick
  （`AxiLiteSlave` 收敛到规范形态后，AW 握手即置 `busy`，`awready` MUST 为 0；
  与 `awready == 1` 的旧期望互斥，故本 Scenario 的期望以
  `axi-slave-conformance` capability 为准）
- **AND** that test case MUST assert the AW→W phase separation
  （AW 一拍、W 另一拍），MUST NOT 依赖「AW 与 W 同拍」

#### Scenario: Sequential register reflected in data_map after N ticks

- **WHEN** a port is driven by an `always_ff @(posedge clk)` block in the generated Verilog
- **AND** the upstream inputs are set via `sim.set_input_value(...)`
- **AND** `sim.tick(N)` is called for `N >= 1`
- **THEN** after the `N`-th tick the corresponding entry in `sim.data_map()` SHALL reflect the register's value after `N` clock edges

#### Scenario: ch_uint<32> counter increments to 50 under VerilatorBackend

- **WHEN** the design is `ch::ch_reg<ch_uint<32>> reg(0_d); reg->next = reg + 1_d; io().out = reg;` (CounterFixture<32> per `tests/test_verilator_e2e_harness.cpp:60-77`)
- **AND** `sim.tick(50)` is called via the Verilator backend
- **THEN** `sim.data_map()[io().out.id()]` SHALL equal `50`
- **AND** the existing `tests/test_verilator_e2e_harness.cpp:128-167` test case **MUST** pass with `REQUIRE(actual == 50)` (downgrade from current `CHECK(actual == 50)`)

#### Scenario: ch_uint<4> counter wraps to 50 % 16 under VerilatorBackend

- **WHEN** the design is `ch::ch_reg<ch_uint<4>> reg(0_d); reg->next = reg + 1_d;` (CounterFixture<4>)
- **AND** `sim.tick(50)` is called
- **THEN** `sim.data_map()[io().out.id()]` SHALL equal `50 % 16 == 2`
- **AND** the existing `tests/test_verilator_e2e_harness.cpp:170-208` test case **MUST** pass with `REQUIRE(actual == 50 % 16)`

#### Scenario: AXI4-Lite write-then-read data integrity under VerilatorBackend

- **WHEN** the design **is** the library component `ch::AxiLiteSlave<32, 32, 4>`（`tests/test_axi_lite_verilator_e2e.cpp` 的 DUT；它此前经 example 专用的透传封装 `AxiLiteTop` ⇒ 归位后直接用库组件）
- **AND** a write transaction writes `0xDEADBEEF` to `addr=0x00` (reg0)
  （AW 一拍、W 另一拍 —— `AxiLiteSlave` 的 AW→W 相位分离）
- **AND** a subsequent read transaction reads `addr=0x00`
- **THEN** `sim.data_map()[io().rdata.id()]` SHALL equal `0xDEADBEEF`
- **AND** the existing `tests/test_axi_lite_verilator_e2e.cpp::WriteReadReg0ThroughBackend` test case **MUST** pass with `REQUIRE(rdata_val == 0xDEADBEEF)` (currently an `INFO` log only)

### Requirement: VerilatorBackend MUST 实施 2 步时钟序列在 eval_sequential
The Verilator backend's `eval_sequential()` SHALL execute a 2-step clock toggle per cycle to correctly trigger `always_ff @(posedge clk)` blocks: (1) `clk=1` + `eval()`, (2) `clk=0` + `eval()`. The clock and reset Vtop pointers SHALL be saved during `build_port_access_table()` and accessed directly (NOT round-tripped through `data_map_`) to preserve Verilator's `__Vclklast__` edge-detection state. 守卫测试 = `tests/test_verilator_backend.cpp::VerilatorBackend - TwoStepClockToggleIncrementOnePerTick`（每 tick 恰 +1 ⇒ 0 次或 2 次翻转都会失败）。

#### Scenario: eval_sequential performs 2-step clock toggle
- **WHEN** `VerilatorBackend::eval_sequential()` is invoked
- **THEN** it SHALL execute exactly 2 calls to `eval_fn_()` interleaved with `clk=1` / `clk=0` Vtop field writes
- **AND** `sync_inputs_to_vtop()` SHALL skip the clock and reset fields during this sequence (`exclude_clock=true` parameter)

#### Scenario: sync_outputs_from_vtop runs after eval_sequential
- **WHEN** `VerilatorBackend::eval_sequential()` returns
- **THEN** `sync_outputs_from_vtop()` SHALL have been called to refresh all user-output fields from Vtop into `data_map_`
- **AND** the clock and reset fields SHALL be excluded from this sync (to avoid round-trip)
