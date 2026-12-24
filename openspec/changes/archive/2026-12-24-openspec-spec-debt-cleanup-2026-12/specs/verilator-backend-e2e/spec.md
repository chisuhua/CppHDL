# Capability: verilator-backend-e2e

## ADDED Requirements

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

## MODIFIED Requirements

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

## REMOVED Requirements

### Requirement: VerilatorBackend MUST 实施 3 步时钟序列在 eval_sequential
