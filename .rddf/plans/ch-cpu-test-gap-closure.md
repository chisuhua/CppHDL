# ch-cpu-test-gap-closure Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below.
> Steps use checkbox (`- [x]`) syntax for tracking.
>
> 权威引用：`.rddf/improvements/ch-cpu-test-gap-closure.md`（§设计前置 / §精确用例清单 / A1–A17）·
> `openspec/changes/ch-cpu-test-gap-closure/design.md`（§1 可达性与逐拍契约 / §4 锚点 / §5 变异自证 / §6 缺陷门槛）·
> `docs/adr/ADR-096-ch-cpu-stream-native-packet-channel.md`（V3/V4）· `ADR-097`（V2/V3）· `ADR-098` D2/V2。
> **不改生产行为 / 不改 ADR 正文 / 无 spec delta（`skip_specs: true`）/ core 测试维持单后端（ADR-096 D5 L5）。**

**Goal:** 收口 ch-cpu 单元测试 P1 六项契约判据 + P2 八项边界/组件/编译负例缺口，修正既有虚假覆盖，并同步锚点/文档。

**Architecture:** 测试侧（`tests/ch_cpu_tb.h`）仅增可配置响应延迟 / DW 反压 / 运行中复位辅助；新增 Catch2 用例并入既有
`tests/test_ch_cpu.cpp`（单后端 interpreter）与 `tests/test_ch_cpu_mem_bridge.cpp`（+3 dual pair）；新增 3 个
`tests/compile_fail/ch_cpu_isa_missing_*.cpp` + 扩展既有正例；生产代码 `include/ch-cpu/**` 预期零 diff。

**Tech Stack:** C++23, CMake, Catch2 v3.7.0, interpreter/verilator 双后端（mem_bridge）, bash 护栏。

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| （无预期改动）`include/ch-cpu/**` | 仅在测试暴露缺陷时按 design §6 最小修复 + design 记录 + 独立回归 |

### Tests

| File | Responsibility |
|---|---|
| `tests/ch_cpu_tb.h` | TB 测试侧能力：`rsp_delay`、`stall_dw[2]`、`begin_reset/end_reset`（默认行为不变） |
| `tests/test_ch_cpu.cpp` | P1/P2 新增/扩展 TEST_CASE（单后端） |
| `tests/test_ch_cpu_mem_bridge.cpp` | +3 `DUAL_BACKEND_TEST_PAIR`（响应反压 / fabric 请求反压 / reset+stray） |
| `tests/compile_fail/ch_cpu_isa_missing_trait.cpp` | 缺 trait `kXlen` 编译负例（token `kXlen`） |
| `tests/compile_fail/ch_cpu_isa_missing_hook.cpp` | 缺 hook `wb_decode` 编译负例（token `wb_decode`） |
| `tests/compile_fail/ch_cpu_isa_missing_system_state.cpp` | 缺 `SystemState` 编译负例（token `SystemState`） |
| `tests/compile_fail/ch_cpu_positive_control.cpp` | 扩展：强制 `ChCpuCoreT<Rv32iIsa>` `describe()` 实例化 |
| `tests/CMakeLists.txt` | 注册 3 个编译负例 target |
| `AGENTS.md` | 锚点：`CTEST_TOTAL` lib 370→373、non-perf 375→378、`DUAL_BACKEND_PARITY_PAIRS` 395→398 + Test counts 快照 |
| `include/ch-cpu/AGENTS.md` | 覆盖/缺口指针（不改契约语义） |
| `openspec/changes/ch-cpu-test-gap-closure/design.md` | 回填 §8 变异/缺陷记录 |
| `openspec/changes/ch-cpu-test-gap-closure/tasks.md` | 任务勾选 |

---

### Task 1 (A1 基础设施): `tests/ch_cpu_tb.h` 测试侧能力扩展

**Files:**
- Modify: `tests/ch_cpu_tb.h`
- Test: `tests/test_ch_cpu.cpp`

- [x] **Step 1**: 在 `SlaveState` 加 `int rsp_delay = 2;`（`commit_write` 与读响应 `on_a_accept` 的 `Response` 设 `r.delay = rsp_delay`）与 `bool stall_dw[2] = {false,false};`（`compute_ready` 的 `pending.active` 分支 `ready_dw[leg] = !slave.stall_dw[leg]`）；既有默认值必须保持（delay 2 / stall false）。
- [x] **Step 2**: 在 `ChCpuTb` 加 `begin_reset(bool clear_slave=true)` / `end_reset()`（设置 `in_reset` + `rst_n`，可选 `slave.reset_state()`，清 `req`/ready/`driven_r_leg`）；`reset()` 既有行为不变。
- [x] **Step 3**: 构建并跑既有 `./build/tests/test_ch_cpu`：30 用例 / 1594 断言保持全绿（证明 TB 扩展零行为变化）。
- [x] **Step 4**: 用新增用例（Task 2）验证 `rsp_delay` / `stall_dw` / 运行中 reset 真被驱动（非空转）。
- [x] **Step 5**: 记录改动仅限 `tests/ch_cpu_tb.h`（无生产端口/语义变化）。

### Task 2 (P1-1 / A1): Core 侧反压与握手保持用例

**Files:**
- Modify: `tests/test_ch_cpu.cpp`
- Modify: `tests/ch_cpu_tb.h`
- Test: `tests/test_ch_cpu.cpp`

- [x] **Step 1 (Red)**: 新增 `ch-cpu V3 反压: I/D A 通道 valid/payload 保持 + 恢复后单次握手`：程序下用 `stall_a[0]`/`stall_a[1]` 保持 ≥2 拍，逐拍断言顶层 `i_m/d_m` 的 `a_valid==1` 且 `a_addr/a_size/a_len/a_mask/a_tag/a_opcode/a_dst` 稳定、`slave.accepts` 零新增；解除后恰好 1 次 accept，程序继续；期望手推。
- [x] **Step 2 (Red)**: 新增 `ch-cpu V3 反压: D 写 DW 通道 valid/payload 保持 + 单次提交`：`stall_dw[1]=true` 保持 ≥2 拍，断言 `d_m.dw_valid==1` 且 `dw_data/dw_mask/dw_tag` 稳定、内存未变、无重复提交；解除后恰好一次提交且内存值手推正确。
- [x] **Step 3 (Red)**: 同用例内（或附加断言）用 `slave.rsp_delay`（0 与 8）跑读/写小响应程序：无重复/丢响应、无虚假 `fetch_err/data_err`、内存/结果手推一致。
- [x] **Step 4 (Green)**: 跑 `./build/tests/test_ch_cpu "[ch-cpu]"`（或全量）绿；既有 30 用例保持绿。
- [x] **Step 5**: 记录运行时间与断言数；确认 `test_ch_cpu` 无超时风险。

### Task 3 (P1-2 / A2): 控制面 kill 域 + trap 不退休 + trap/branch 优先级

**Files:**
- Modify: `tests/test_ch_cpu.cpp`
- Test: `tests/test_ch_cpu.cpp`

- [x] **Step 1 (Red)**: 新增 `ch-cpu V3 控制面: branch 杀年轻 store/CSR 写`：taken branch 后紧跟 store（可观察 D 腿地址）与 csrrw mscratch（随后读回）⇒ 内存未写、无对应 D 腿 A accept、CSR 仍旧值；`obs_instret`/手推计数不含 killed 指令。
- [x] **Step 2 (Red)**: 新增 `ch-cpu V3 控制面: trap 杀年轻 store/CSR 写 + 不退休`：ecall 后跟 store 与 csrrw；handler 首个 `csrrs rd, minstret, x0` 读值 = trap 前已退休指令数的**手推精确值**（trap 自身不计，killed 不计）；handler 写回内存并断言；同程序断言被 kill store 无写盘、mscratch 未改、`obs_instret` 与 minstret 语义一致。
- [x] **Step 3 (Red)**: 新增 `ch-cpu V4 trap 同拍年轻 taken branch：trap 胜出`：用慢响应 load（`slave.rsp_delay` 调大 + 1–2 条 load 排队）把 trap 停在 EX、branch 排到 ID/IF，响应释放后形成 trap token 在 MEM 输出（WB 消费）与年轻 taken branch 在 EX 同拍；断言 handler 执行、branch target 不执行、`mepc == ecall PC`、被 kill 的年轻写不生效；若实测排队窗口不成立 ⇒ 停下报告，不伪造同拍断言（改用组件级 `ChExStageT` flush 拍 `taken==0` +既有 PC trap>branch 证据并记录）。
- [x] **Step 4 (Green)**: 跑新用例绿；既有 branch/trap 用例保持绿；按 design §1.4 不写泛化「flush→out.valid==0」/不假设 `tok_*` 清零。
- [x] **Step 5**: 记录同拍构造的实际拍点/参数（手推说明）与结果。

### Task 4 (P1-3 / P1-4 / A3–A5): ExceptionUnit / SystemState / CSR 直测与微程序

**Files:**
- Modify: `tests/test_ch_cpu.cpp`
- Test: `tests/test_ch_cpu.cpp`

- [x] **Step 1 (Red)**: 新增 `ch-cpu V2 Rv32iExceptionUnit: busy 纯寄存器 + 2 拍写序列（逐拍）`：按设计 §1.2 表断言 T/T+1/T+2 的 `busy/trap_redirect/trap_target/tr_we/tr_waddr/tr_wdata`；`trap_start` 未 tick 前 `busy==0`；T+1 改 live `trap_cause` 不影响已捕获值；复位清 `busy/trap_cause_r`（tick 后断言）。
- [x] **Step 2 (Red)**: 新增 `ch-cpu V2 Rv32iSystemState: tr 写口路由 + trap_target + 优先级`：`tr_waddr=mepc/mcause` 分别写、其他地址不写；`trap_target==mtvec_value`（复位+写后）；同地址 `we` 与 `tr_*` trap 优先、不同地址独立；trap 不改写 `mtval`。
- [x] **Step 3 (Red)**: 新增 `ch-cpu V2 CSR: mcycle/minstret 递增与只读 + 全部可写寄存器`：9 复位值；`mstatus/mcause/mtval/mscratch` 可写读回；`mhartid/mcycle/minstret` 写忽略；`mcycle` 每 tick 递增（手推）；`minstret` 仅 `commit==1` 递增；`mtvec/mepc` WARL 保持。
- [x] **Step 4 (Red)**: 新增 `ch-cpu V4 CSR: csrrc + csrrwi/csrrsi/csrrci + zimm/rd 边界`：csrrc 清位；立即数形式 `zimm` 零扩展、`zimm=0` set/clear 不写、`rd=x0`、`rs1=x0`、返回旧值、相邻 CSR RAW、未实现地址、mtvec/mepc WARL；更老 CSR 写跨 trap 不丢（handler 读回）。
- [x] **Step 5 (Green)**: 跑 `test_ch_cpu` 全绿；记录新增断言与手推依据。

### Task 5 (P1-5 / P1-6 / A6–A7): JALR 实做 + MemBridge 三个 dual pair

**Files:**
- Modify: `tests/test_ch_cpu.cpp`
- Modify: `tests/test_ch_cpu_mem_bridge.cpp`
- Test: `tests/test_ch_cpu_mem_bridge.cpp`

- [x] **Step 1 (Red)**: 扩展既有 `ch-cpu V4 分支 taken / not-taken + JAL/JALR link（手推）`：程序真执行 `jalr`（奇地址清最低位 → `(rs1+imm)&~1`、`rd=pc+4`、0/正/负 imm、顺序路径被 flush）；删除常量自洽断言 `REQUIRE(jalr_target == base + 0x1cu)`；修正标题/注释与实际一致。
- [x] **Step 2 (Red)**: `test_ch_cpu_mem_bridge.cpp` 新增 `DUAL_BACKEND_TEST_PAIR`：`ch-cpu mem bridge: response backpressure holds r_valid and payload`（`r_ready=0` 保持 `r_valid/r_data/r_mask/r_status/r_tag/r_bad`、待响应期间 `a_ready==0`、`rd_beat` 优先 + `wr_resp` 1 深保持、解除后恰一次交付）。
- [x] **Step 3 (Red)**: 新增 `ch-cpu mem bridge: fabric request backpressure holds valid and payload`（`rd_req_ready=0`/`wr_addr_ready=0`/`wr_beat_ready=0` 保持 valid+payload、请求在途 `a_ready==0`、解除后恰一次握手）。
- [x] **Step 4 (Red)**: 新增 `ch-cpu mem bridge: reset across read/write phases clears state and drains stray`（读/写各阶段 + 响应待交付时 `rst_n=0` tick 后 `r_valid==0`、`fabric.*_valid==0`、early-DW 清空；释放后正常；stray 排空不上送；`opcode_err` 单拍 `& rst_n`）。
- [x] **Step 5 (Green)**: 重建后跑 `test_ch_cpu` 与 `test_ch_cpu_mem_bridge`（含 verilator 实际执行，不只看 WARN）；确认既有 5 dual pair/11 plain 不变；`DUAL_BACKEND_PARITY_PAIRS` 实测 398。

### Task 6 (P2-7 / P2-8 / P2-9 / A8–A9): Decoder / ALU / 访存字节道 / 事务字段表

**Files:**
- Modify: `tests/test_ch_cpu.cpp`
- Test: `tests/test_ch_cpu.cpp`

- [x] **Step 1 (Red)**: 新增 `ch-cpu V2 decoder: 立即数 I/S/B/U/J + 非法保留组合表 + freeze/rd_we`：I/S/B/U/J 立即数正/负/符号位逐位手推；`illegal_reason=3` 表（OP-IMM shift f7、STORE f3 非法、BRANCH f3=2/3、JALR f3≠0、FENCE f3≠0、SYSTEM f3=4/未定义 imm）；未知 opcode=2；MRET reason=1+freeze；`sys_trap_kind` 1/2/0；store/branch/MRET `rd_we=0`（不断言未定义非法 LOAD `rd_we`）。
- [x] **Step 2 (Red)**: 新增 `ch-cpu V2 ALU: shamt 掩码与比较/移位边界表`：`b=32/33/0x1f` 掩码、shift 0/31、SRA 符号填充、SLT/SLTU 极值/相等边界，覆盖 12 操作。
- [x] **Step 3 (Red)**: 新增 `ch-cpu V4 访存字节道: SB 四偏移 + LB/LBU 跨偏移 + SH@3 + SH@1 怪癖`：SB @0/1/2/3、LB/LBU @1/2/3、LH/LHU @0..3（`addr[1]` 选择）、SH @3、SH @1 怪癖保留、SW 忽略低位；内存/读回手推。
- [x] **Step 4 (Red)**: 新增 `ch-cpu V3 数据腿: 事务字段与 PutFull/PutPartial opcode 分流`：DataUnit/顶层 accept 断言 `Get`/`PutFull`(全 mask)/`PutPartial`(部分 mask) 的 opcode/mask/wdata/tag/len/last/size（不再只查 `ev.opcode != 0`）。
- [x] **Step 5 (Green)**: 全绿；确认这些表用循环/参数化组织而非矩阵爆炸。

### Task 7 (P2-10 / P2-11 / P2-12 / A10–A12): Fetch / Data / Stage / Adapter 直测

**Files:**
- Modify: `tests/test_ch_cpu.cpp`
- Test: `tests/test_ch_cpu.cpp`

- [x] **Step 1 (Red)**: 新增 `ch-cpu V3 取指单元: served_valid 去重 / stale tag / redirect / addr=0 / 输出反压`：`pc_in=0` 发起取指；out_fire 后同 pc 不重发；错 tag R 丢弃；`redirect` 取消在途并取新 pc；`a_out.ready=0` valid+payload 保持；响应延迟变化；`opcode_err==0`。
- [x] **Step 2 (Red)**: 新增 `ch-cpu V3 数据单元: 单 outstanding / stale tag / 输出反压 / 响应脉冲`：`req_ready` 仅 idle；写 full/partial opcode + 字段；错 tag R 忽略；`a_out.ready=0`/`dw_out.ready=0` 保持；`rsp_valid`/`rsp_err`/`data_err` 单拍 `& rst_n`；复位。
- [x] **Step 3 (Red)**: 新增 3 个 stage 用例：`ch-cpu V3 stage 级: IF/ID/EX 握手/反压/flush/stall/token`、`ch-cpu V3 stage 级: MEM phase0/1/2 + flush phase2 排空`、`ch-cpu V3 stage 级: WB consume 门控（normal/trap/freeze/busy）+ 兼容门面 tr_* 分解`；目标为通用 `Ch*StageT<Rv32iIsa>`（含 `ChMemStageT<Rv32iIsa,32,32,4>`）+ `ChWbStage` 门面 `tr_mepc_we/tr_mcause_we` 分解；按 design §1.4。
- [x] **Step 4 (Red)**: 新增 `ch-cpu V2 adapter helper: stream_out/reverse_out + slave ready + size_log2`：`master_reverse_out`（字段 + `bad=(status!=Okay)`）、`master_stream_out`、`slave_forward_ready`、`slave_reverse_ready`、slave 正反向；`ch_cpu_size_log2` SW=1/2/4/8 断言；不改/不删 `master_reverse_out`。
- [x] **Step 5 (Green)**: 全绿；直接组件用例全部输入显式驱动 + `rst_n`。

### Task 8 (P2-13 / A13): Isa 契约编译负例 + 正例 + CMake 注册

**Files:**
- Create: `tests/compile_fail/ch_cpu_isa_missing_trait.cpp`
- Create: `tests/compile_fail/ch_cpu_isa_missing_hook.cpp`
- Create: `tests/compile_fail/ch_cpu_isa_missing_system_state.cpp`
- Modify: `tests/compile_fail/ch_cpu_positive_control.cpp`
- Modify: `tests/CMakeLists.txt`
- Test: `tests/CMakeLists.txt`

- [x] **Step 1**: 写 3 个 TU（各继承 `Rv32iIsa` 并只隐藏/破坏一个成员：`kXlen` / `wb_decode` / `SystemState`，并强制实例化 `ChCpuCoreT<BadIsa>` + `describe()` 使检查触发）；固定 token 分别 `kXlen` / `wb_decode` / `SystemState`。
- [x] **Step 2**: 扩展 `ch_cpu_positive_control.cpp`：include `ch-cpu/ch_cpu_core.h`，加函数强制 `ChCpuCoreT<Rv32iIsa>` 构造 + `describe()` 实例化；保留既有 4 宽度 sizeof 正例。
- [x] **Step 3**: `tests/CMakeLists.txt` 注册 3 个 `add_test(NAME test_ch_cpu_isa_missing_*_compile_fail ...)`（`expect_compile_failure.cmake`、`LABELS base`、`TIMEOUT 120`）；重新 configure。
- [x] **Step 4**: 跑 3 个新 ctest 条目 + `test_ch_cpu_positive_control_compile_ok`：负例 PASS（含 token 命中），正例 PASS；既有宽度负例/正例保持 PASS。
- [x] **Step 5**: `ctest -N` 实测 `^test_ch_cpu` = 22、总 lib 计数增量 +3。

### Task 9 (P2-14 / A14): 错误路径全集 + 运行中复位 / 多次陈旧响应

**Files:**
- Modify: `tests/test_ch_cpu.cpp`
- Test: `tests/test_ch_cpu.cpp`

- [x] **Step 1 (Red)**: 新增 `ch-cpu V3 错误路径: 全部非 Okay 状态注入（fetch/load/store）`：`{ExOkay=1, SlaveErr=2, DecErr=3, Retry=4, Denied=5}` 在 I 取指 / D load / D store 注入；单拍观测脉冲不粘、无 trap（bus error 不入 ISA）、load 清写回仍退休、store 视为完成。
- [x] **Step 2 (Red)**: 新增 `ch-cpu V3 复位: 运行中 rst_n=0 输出 valid=0 + 多次中途复位陈旧响应`：经 `begin_reset()` 在取指/访存在途逐拍断言 `i_m.a_valid==0 / d_m.a_valid==0 / d_m.dw_valid==0`（tick 后）、释放后无陈旧 accept/交付；循环多次中途复位 + 注入旧 tag 响应：旧 tag 丢弃、tag 单调续号/回绕 `1..15,0`、不死锁；回绕上界记录为系统前提。
- [x] **Step 3 (Green)**: 新用例绿；既有半笔写复位/陈旧 R 用例保持绿。
- [x] **Step 4**: 核对 `end_reset()` 后 `in_reset=false` 且 `sample()`/`settle()` 不产生伪 accept（负向自检）。
- [x] **Step 5**: 记录复位场景的逐拍断言输出摘要。

### Task 10 (A15–A17): 变异自证 + 锚点/文档 + 全量验证 + 遗留清扫

**Files:**
- Modify: `tests/CMakeLists.txt`
- Modify: `AGENTS.md`
- Modify: `include/ch-cpu/AGENTS.md`
- Modify: `openspec/changes/ch-cpu-test-gap-closure/design.md`
- Modify: `openspec/changes/ch-cpu-test-gap-closure/tasks.md`

- [x] **Step 1**: 对 key P1 判据做临时变异自证（反压保持 / kill 写使能 / trap-branch 优先级 / ExceptionUnit 写序与 busy / CSR trap 优先 / MemBridge `r_valid` 保持）→ 对应新增用例必红 → 还原复绿；逐条写进 design.md §8（含恢复后复绿证据）。
- [x] **Step 2**: 更新锚点：根 `AGENTS.md` `CTEST_TOTAL` lib 370→373、`VERILATOR_E2E_TOTAL` 不变、`DUAL_BACKEND_PARITY_PAIRS` 395→398、non-perf 375→378、Test counts 快照；`include/ch-cpu/AGENTS.md` 覆盖/缺口指针。重新 configure + `ctest -N` 实测核对。
- [x] **Step 3**: 全量重构建（`nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`）+ `ctest -R '^test_ch_cpu'`（22 项）+ `test_ch_cpu_mem_bridge` 双后端全绿；记录运行时间确认未超 timeout。
- [x] **Step 4**: 跑护栏：`verify_test_counts.sh` / `verify_dual_backend_parity.sh` / `verify_ch_cpu_no_cpu_dep.sh`（主+self-test）/ `verify_rst_n_wiring.sh` / `verify_interconnect_field_contracts.sh`（主+self-test）/ `verify_interconnect_protocol_isolation.sh` / `verify_header_self_contained.sh` / `verify_input_port_required_registry.sh`（主+self-test）/ `verify_port_naming.sh` / `verify_component_naming.sh` / `verify_docs_links.sh` / `verify_guard_reachability.sh`；保护面与 `include/ch-cpu/**` 零 diff 核对。
- [x] **Step 5**: 遗留清扫（TODO/调试日志/注释代码/skip/临时 fallback/半截实现）+ 更新 tasks.md 勾选 + design §8 回填；`git diff --name-only` 白名单核对；提交（工具层 commit gate）。
