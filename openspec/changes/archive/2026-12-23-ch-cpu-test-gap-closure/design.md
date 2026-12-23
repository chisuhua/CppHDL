# Design: ch-cpu-test-gap-closure

> 权威引用 = `.rddf/improvements/ch-cpu-test-gap-closure.md`（§设计前置 / §精确用例清单 / A1–A17）+
> `docs/adr/ADR-096-ch-cpu-stream-native-packet-channel.md`（V3/V4）+ `ADR-097`（V2/V3）+ `ADR-098` D2/V2 +
> `include/ch-cpu/AGENTS.md`。本 change 为**纯补测 + 锚点/文档同步**；生产代码 `include/ch-cpu/**` 预期零 diff。

## 1. 可达性与逐拍契约（metis 第 1 轮裁定 · 落盘于此）

### 1.1 trap 可观测点与两场景折叠

- `ChCpuCoreT` 的 5 级装配：`ChMemStageT` 持 `v` 寄存器与 `phase`（0=token 停在 out / 1=请求待发 /
  2=等响应）；`ChWbStageT` **无 token 寄存器**，直接组合消费 MEM 输出流：
  `can_accept = !busy & !is_freeze`、`consume = can_accept & in.valid`、
  `trap_start = consume & is_trap`、`trap_redirect = trap_start`。
- `busy` 来自 `Rv32iExceptionUnit` 的 `in_trap_wr_mcause` 寄存器（纯寄存器，不组合依赖 `trap_start`）。
- ⇒ **可达 trap 点**：trap token 停在 `ChMemStageT` 输出（`phase==0`, `out.valid_eff = v`，刻意**不** `& !flush`
  以避开 `WB trap → MEM out.valid → trap_start` 组合环）；WB 在同拍组合消费并触发 `trap_redirect`。
- 单 MEM 槽 + 无 WB 寄存器 ⇒「trap 在 WB 且更年轻 token 同时在 MEM」**结构不可达**；younger token 只能位于
  EX/ID/IF。ADR-096 V3 的「trap 在 MEM（WB 空）与 trap 在 WB 两场景」在本实现折叠为**一个**可观测 trap 点。
- **测试映射**（不互相冒充）：
  1. **Core 级可达场景**：trap token 在 MEM 输出 + 年轻 taken branch 在 EX + 年轻 store/CSR 在 ID/IF；
     branch 杀年轻 store/CSR；trap 杀年轻 store/CSR + trap 指令不退休。
  2. **`ChMemStageT` 直测**（phase0/1/2 flush 表 + phase2 响应排空）——独立组件契约，不称为「trap 场景」。
  3. **`ChWbStageT` 直测**（consume 门控 normal/trap/freeze/busy）。
- **ADR 措辞收口**：ADR-096 V3 两场景措辞与实际实现的差异记入本 design；**不改 ADR 正文**（另案 architect）。
  若实施期实测与上述矛盾 ⇒ 停下 `design_drift` 路由 architect。

### 1.2 `Rv32iExceptionUnit` 逐拍表（手推）

| 拍 | 输入 | busy | trap_redirect | trap_target | tr_we | tr_waddr | tr_wdata |
|---|---|---|---|---|---|---|---|
| T | `trap_start=1`, `trap_pc=P`, `trap_cause=C`, `trap_vec=V` | 0 | 1 | V | 1 | `kCsrMepc` | P |
| T+1 | `trap_start=0`（单拍） | 1 | 0 | V | 1 | `kCsrMcause` | 捕获的 C（改 live `trap_cause` 不影响） |
| T+2 | — | 0 | 0 | V | 0 | （任意） | — |

- `trap_start` 协议 = **单拍脉冲**（trap token 同拍被消费离开）；不定义连续高行为。
- `trap_start` 拍 `busy==0`（纯寄存器）——组件级在未 `tick()` 的 `eval_combinational()` 下断言。
- 复位断言在 `tick()` 后（同步复位；`trap_target = trap_vec` 不随 `rst_n` 组合门控）。

### 1.3 `Rv32iSystemState` 映射

- `tr_we=1` 且 `tr_waddr == kCsrMepc` ⇒ `tr_mepc_we=1`（mask 低 2 位清 0）；`== kCsrMcause` ⇒ `tr_mcause_we=1`；
  其他地址两写口均 0；`trap_target == mtvec_value`（复位值 + 写后）。
- 同地址同拍：`tr_*` 优先级高于 `we`（`ChCpuCsr` 的 select 链）；不同地址各自生效；trap 不改写 `mtval`。

### 1.4 kill / commit / stage 相位语义

- `commit` 只是 WB 写使能门控（`commit = normal & act.commit`），**不是** flush/kill 事件；被 kill token 的
  `rf_we/sys_we/commit` 必须为 0。
- `ChMemStageT`：
  - `phase==0`：`out.valid_eff = v`（**不** `& !flush`）；flush 时 `v->next=0`，但输出在本拍仍可能为 1（防组合环）
    ⇒ 不写「flush 拍 out.valid==0」的泛化断言；
  - `phase==1`：`mem_req_valid = (phase==1) & !flush`，`req_fire` 需 `!flush`；
  - `phase==2`：等响应；`out.valid_eff = v & phase==0` ⇒ 0；`slot_free = ((!v)&phase==0) | transfer`；
    flush 且 `phase==2` ⇒ `phase` 保持 2 直到 `rsp_now` 排空，期间 `in.ready==0`、不接受新 token。
- 已发出的 store（`phase==2`）不可回滚 ⇒ kill 断言仅覆盖「未发起新 A/DW 事务 / 未写盘」。
- `ChIdStageT`/`ChExStageT` 的 `tok_*` 寄存器 flush 时不清零（仅由 valid 语义门控）⇒ 测试不得假设 flush 后为 0。

### 1.5 CSR 仲裁口径

- Core 级：更老 CSR 指令写先提交、后续 trap 不丢（handler 读回）；相邻 CSR RAW 保持。
- 组件级：同地址同拍 `we` 与 trap 写 ⇒ trap 优先；不同地址各有独立寄存器，各自生效；不要求「同拍双写合并」。

## 2. `tests/ch_cpu_tb.h` 测试侧扩展（默认行为不变）

- `SlaveState::rsp_delay`（默认 2）：`on_a_accept`（读响应）与 `commit_write`（写响应）设 `r.delay = rsp_delay`；
  既有测试不设置时行为逐字不变。
- `SlaveState::stall_dw[2]`（默认 `false`）：`compute_ready()` 在 `pending[leg].active` 分支用
  `ready_dw[leg] = !slave.stall_dw[leg]`；`stall_a` 既有语义保持。
- `ChCpuTb::begin_reset(bool clear_slave=true)` / `end_reset()`：运行中复位辅助——设置 `in_reset` /
  `rst_n=0`、清 `req`/ready/driven_r_leg（可选清 slave 状态）；`step()` 可直接用于逐拍断言复位期间输出；
  `reset()` 既有行为不变。
- 顶层标量端口经 `io().i_m/.d_m` 已可采样（`a_valid/a_addr/a_opcode/...`），无需新端口；仅测试侧 helper。

## 3. 用例矩阵与期望来源

全部新增/扩展用例见 plan 的 Task 列表与 improvement §精确用例清单（P1→P2）。原则：

- 期望值全部显式手推字面量（含 trap 不退休时 handler 读 `minstret` 的精确值、CSR 计数值按 `tick` 手推）；
- 禁调用实现 helper（如 `rv32i_decode` / `rv32i_alu_comb` / `ch_cpu_pack`）生成 oracle；测试内指令编码用
  `tests/ch_cpu_tb.h` 既有自实现编码器；
- 新增 Catch2 用例并入既有 `tests/test_ch_cpu.cpp`（单后端 `add_catch_test`）与
  `tests/test_ch_cpu_mem_bridge.cpp`（+3 `DUAL_BACKEND_TEST_PAIR`）；
- 既有 TEST_CASE 名不改（`.rddf/checks/interconnect-adapter-field-contracts.md` 引用其子串）；
- 直接组件用例显式驱动全部输入（含 `rst_n`）；新增 TEST_CASE 均驱动 `rst_n`。

## 4. 锚点（重新 configure 后 `ctest -N` 实测核对）

| 锚点 | 旧 | 新 | 原因 |
|---|---|---|---|
| `CTEST_TOTAL` lib | 370 | **373** | +3 compile-fail target |
| non-perf 快照 | 375 | **378** | +3 compile-fail target |
| `^test_ch_cpu` ctest | 19 | **22** | +3 compile-fail target |
| `DUAL_BACKEND_PARITY_PAIRS` | 395 | **398** | +3 个 `DUAL_BACKEND_TEST_PAIR`（各展开 2 Catch2 case） |
| `DUAL_BACKEND_PARITY_TOTAL` | 80 | 80 | 文件已计数 |
| `VERILATOR_E2E_TOTAL` | 93 | 93 | target 已带标 |
| `tests/test_*.cpp` | 198 | 198 | 不新建 `tests/test_*.cpp` |
| `tests/chlib/test_*.cpp` / `tests/jit/test_*.cpp` | 52 / 3 | 52 / 3 | 未动 |
| `EXAMPLES_TEST_SOURCES` / samples / examples main | 27+13 / 45 / 54 | 不变 | 未动 |

## 5. 判别力自证（临时变异，记录后还原）

对关键 P1 判据至少各 1 条临时变异 ⇒ 对应新增用例必红 ⇒ 还原复绿，记录于本文件 §8 与验收报告：

- 反压保持：临时在 `ChDataUnit`/`ChFetchUnit` 的 `a_out.valid` 或 adapter/stream 处破坏保持/ready 门控；
- kill 写使能：临时去掉 `ChWbStageT` 的 `trap`/`freeze` consume 门控或 `ChExStageT` 的 flush 抑制 `taken`；
- ExceptionUnit：临时反转写序（mepc/mcause）或把 `busy` 改为组合依赖 `trap_start`；
- CSR 仲裁：临时去掉 `ChCpuCsr` trap 写优先 select；
- MemBridge：临时在 `r_out.valid` 上删保持或在 fabric valid 上删保持；
- 记录实际失败输出/恢复后复绿命令；不新增常驻 guard 脚本。

## 6. 缺陷处置门槛

- 生产代码 `include/ch-cpu/**` 预期零 diff；若新增测试暴露缺陷：引用具体 spec/ADR 条文 + 最小 diff + 本 design
  记录手推期望/修复点 + 独立回归用例；不得顺手改语义/扩公开 API/端口；需改契约语义或 ADR 口径 ⇒ 停下
  `design_drift` 路由 architect。

## 7. 遗留 / 跨角色收口

- ADR-096 V3「trap 在 MEM（WB 空）与 trap 在 WB 两场景」措辞收口 → 另立 architect 项（本 change 不改 ADR 正文）。
- ADR-096 D5 L5：core 单后端维持；Verilator lint/emit smoke 不在本 change。
- `ChCpuAdapter::master_reverse_out` 在 ch-cpu 测试/示例无调用点 → 补直接测试并记录为兼容 API，不删。

## 8. 变异/实施记录

### 8.1 暴露的缺陷（已按 §6 门槛最小修复）

- **D1 · `rv32i_decoder.h::csr_zimm` 取错位段**：原实现 `d.csr_zimm = bits<4, 0>(ins);`（取 opcode 低 5 位，
  SYSTEM 下恒 0x13）⇒ `csrrwi/csrrsi/csrrci` 的 zimm 被写成 0x13 而非 `instr[19:15]`。
  - 暴露用例：新增 `ch-cpu V2 decoder: ...`（`csr_zimm == 0x15` 失败：19 == 21）与
    `ch-cpu V4 CSR 6 指令 + 相邻 CSR RAW（手推）`（`csrrwi x10, mscratch, 0x15` 后读回 0x13 而非 0x15）。
  - 依据：ADR-096 D3 / D7 R8「`OP_SYSTEM` funct3 ∈ {001,010,011,101,110,111}（CSR 6 指令）按 CSR 语义」+
    RV32I Zicsr zimm = `instr[19:15]`。
  - 最小修复：`include/ch-cpu/riscv/rv32i_decoder.h` 1 行 `d.csr_zimm = bits<19, 15>(ins);`。
  - 独立回归：decoder 表用例（字段断言）+ Core CSR 微程序（`csrrwi/csrrsi/csrrci` 行为断言 + 旧值/最终值）。

### 8.2 变异自证（临时变异 → 目标新增用例必红 → 还原；最终重建后全绿见 §8.3）

| 变异 | 临时改动 | 目标 filter | 结果 |
|---|---|---|---|
| M1 反压保持 | `core/fetch_unit.h`：`a_out.valid <<= st_send_a & !redirect & ready` | `[backpressure]` | **红** `i_m.a_valid == 1` 失败（2 cases: 1 failed / 24 assertions: 1 failed） |
| M2 无效变异（如实登记） | `core/pipeline_core.h`：`ex_stage.io().flush <<= false` | `[control]` | **恒绿**（无效变异：trap 杀年轻 token 的可观测效果仍被 `id_stage/if_stage` flush 兜住；单改 ex flush 不改变该用例可观测行为，不计为判别力缺口；改用 M2b） |
| M2b kill 写使能 | `core/pipeline_core.h`：`if/id/ex` 三处 `flush` 全部临时置 `false`（禁用年轻级 kill 域） | `[control]` | **红** `tb.read_data(0x40) == 0` 失败（被杀 store 真实写盘；2 cases: 1 failed / 11 assertions: 1 failed）。注：单改 ex flush 或单改 id flush 均恒绿（该排队布局下被 kill token 位于 IF/ID 链上，逐级 flush 判据由 `[unit]` 的 stage 直测承担）；组合禁用三处 flush 证明 Core 微程序的 kill 域有效 |
| M3 ExceptionUnit 写序 | `riscv/rv32i_exception.h`：`tr_waddr` select 的 `kCsrMepc`/`kCsrMcause` 互换 | `[exception]` | **红** `io.tr_waddr == kCsrMepc` 失败（1/1 failed） |
| M4 CSR trap 优先 | `riscv/rv32i_csr.h`：`mepc->next` 把 `we` 提到 `tr_mepc_we` 之前 | `*mcycle/minstret*` | **红** `read(kCsrMepc) == 0x22222220` 失败（1/1 failed） |
| M5 trap/branch 优先级（flush 抑制 taken） | `core/stages.h`：`ExStage.taken <<= taken_r & v`（去掉 `& !flush`） | `[unit]` | **红** `io.taken == 0` 失败（5 cases: 1 failed） |
| M6 MemBridge `r_valid` 保持 | `core/mem_bridge.h`：`r_valid = (rd_rsp_valid \| wr_rsp_valid) & r_out.ready` | `*response backpressure*` | **红** `io.r_valid == 1` 失败（2 cases: 2 failed；interpreter+verilator 均红） |

### 8.3 验证结果（全部变异还原并重建后）

- `./build/tests/test_ch_cpu`：**All tests passed (3948 assertions in 49 test cases)**（real 5m18.9s）。
- `./build/tests/test_ch_cpu_mem_bridge`：**All tests passed (607 assertions in 32 test cases)**（real 2m07.6s；
  interpreter + verilator 两半均执行）。
- `ctest -R 'ch_cpu_isa_missing|ch_cpu_positive_control'`：4/4 PASS（含 3 负例 + 正例）；
  `ctest --test-dir build -R '^test_ch_cpu_official_g'`：**8/8 PASS**（Total 796.94s）；
  非官方 14 项（`test_ch_cpu` / `test_ch_cpu_mem_bridge` / 编译负例与正例）亦全过 ⇒ `^test_ch_cpu` 22/22 全绿。
  `ctest -N -R '^test_ch_cpu'` = 22；`ctest -N -LE perf` = 378；`ctest -N` 总 = 389（= lib 373 + mini 3 + full 13）。
- 锚点同步：`CTEST_TOTAL` lib 370→373 · non-perf 375→378 · `DUAL_BACKEND_PARITY_PAIRS` 395→398 ·
  `DUAL_BACKEND_PARITY_TOTAL` 80 / `VERILATOR_E2E_TOTAL` 93 / `tests/test_*.cpp` 198 / `EXAMPLES_TEST_SOURCES` 不变；
  `.rddf/checks/product-lines.md` 生成物已随 AGENTS 锚点同步（`gen_product_lines.py`）。
- 护栏：`verify_test_counts.sh` / `verify_dual_backend_parity.sh` / `verify_ch_cpu_no_cpu_dep.sh`（主+self-test）/
  `verify_rst_n_wiring.sh` / `verify_interconnect_field_contracts.sh`（主+self-test）/
  `verify_interconnect_protocol_isolation.sh` / `verify_header_self_contained.sh` /
  `verify_input_port_required_registry.sh`（主+self-test）/ `verify_port_naming.sh` /
  `verify_component_naming.sh` / `verify_docs_links.sh` / `verify_guard_reachability.sh` /
  `verify_improvement_index.sh` / `verify_improvement_status_truth.sh` / `verify_openspec_delta.sh` /
  `verify_openspec_purpose.sh` / `verify_arch_ledger_residuals.sh` / `verify_product_lines.sh` /
  `verify_roadmap_fragments.sh` 全绿。
- 生产代码 diff：仅 `riscv/rv32i_decoder.h::csr_zimm` 1 行缺陷修复（D1）+ `include/ch-cpu/AGENTS.md`
  覆盖指针；保护面零 diff；无公开端口/API 变更。
