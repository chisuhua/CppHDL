---
name: ch-cpu-test-gap-closure
priority: P1
source: >-
  用户 2026-12-22 指示 planner 对 ch-cpu 单元测试充分性审计的 P1/P2 缺口立项（选方案：P1+P2 全部，单个 improvement）；
  依据 = 2026-12-22 审计复查（`tests/test_ch_cpu.cpp` 30 用例/1594 断言 + official 40 镜像 + 负向对照 +
  `tests/test_ch_cpu_mem_bridge.cpp` 16 用例源含 5 dual pair + `tests/compile_fail/ch_cpu_*` 7 负例 2 正例）+ ADR-096/097/098 契约条文
phase: phase-6
category: testing
type: feature
状态: "✅ **已完成并归档**（2026-12-23 归档） · 原记录：approved（planner 2026-12-22 批准 · metis 第 1 轮已处置 · 待 builder P0）"
状态依据: planner 2026-12-22 起草并批准（用户选 P1+P2 全部 · 单个 improvement；metis 第 1 轮 gap 分析已逐条处置，见 `## metis 结论`）
created_at: 2026-12-22
evidence: unmeasured
依赖: ADR-096, ADR-097, ADR-098
roadmap_ref:
  project_id: 层次化父侧落点收口 + mem 端口实参跨层支持 + RV32I ISA 缺口 + PortPolicy 三档分化
  phase: phase-6
---

# Improvement: `ch-cpu` 单元测试缺口收口（P1 契约判据 + P2 边界/组件/编译负例）

**主题**: stream-native RV32I 微架构（ADR-096/ADR-097）

- **关联 ADR**: `docs/adr/ADR-096-ch-cpu-stream-native-packet-channel.md`（Accepted · 2026-12-19）D2/D4/D5 L1/D7 R3-R8 · V3/V4/V7 ·
  `docs/adr/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md`（Accepted · 2026-12-20）D2/D3 · V2/V3 ·
  `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md`（Accepted · 2026-12-21）D2/V2/V7（`ChCpuMemBridge`）
- **上游 change（均已归档）**: `openspec/changes/archive/2026-12-20-ch-cpu-stream-native-2026-12/` ·
  `.../2026-12-21-ch-cpu-isa-independent-core-2026-12/` ·
  `.../2026-12-21-ch-cpu-stream-native-gap-closure-2026-12/` ·
  `.../2026-12-22-ch-cpu-mem-bridge-2026-12/`
- **审计来源**: 2026-12-22 对 `tests/test_ch_cpu.cpp` / `tests/ch_cpu_tb.h` /
  `tests/test_ch_cpu_mem_bridge.cpp` / `tests/compile_fail/ch_cpu_*` 的充分性复查
  （P1 6 项 + P2 8 项；基线复跑 `./build/tests/test_ch_cpu` = `All tests passed (1594 assertions in 30 test cases)`）
- **关联 change**: `openspec/changes/ch-cpu-test-gap-closure/`（待 builder P0 由本 improvement 生成；
  **无 spec delta ⇒ `.openspec.yaml` 声明 `skip_specs: true`**；若测试暴露契约冲突按 `design_drift` 停下路由
  architect，不得用 `skip_specs` 掩盖）
- **审稿指针**: 本文件 `## metis 结论`（planner 固定审查者 metis 第 1 轮已逐条处置）

## metis 结论

- **第 1 轮（2026-12-22 · 单份审查）已逐条处置**：
  1. **隐藏意图 → 验收判据形态**：本 change 不是「多写测试」，而是把 P1/P2 每条缺口变成**可复跑、可判别、
     期望值手推**的判据（反压 payload/valid 保持、kill 后写使能归零、CSR/ExceptionUnit 逐拍时序、
     MemBridge 单 outstanding/响应保持）；同时修正既有**虚假覆盖**（JALR 标题与空断言、CSR「6 指令」实为 5 条、
     仅测初始复位的 reset 用例）。TB 仅增加测试侧反压/延迟/复位/观测能力，不改公开端口。
  2. **可达性裁定（已写入 §设计前置 1）**：trap token 实际驻留在 `ChMemStageT` 的 `v` 寄存器
     （`phase==0` 时 `out.valid_eff=1`），`ChWbStageT` **无 token 寄存器**、在 `can_accept = !busy & !is_freeze`
     下组合消费 MEM 输出 token 并产生 `trap_start=consume & is_trap`。⇒ 单 MEM 槽 + 无 WB 寄存器下，
     「trap 在 WB 且更年轻 token 同时在 MEM」**结构不可达**；ADR-096 V3「trap 在 MEM（WB 空）与 trap 在 WB
     两场景」在当前实现折叠为一个可观测 trap 点（younger 只能位于 EX/ID/IF）。处置：Core 级测可达场景 +
     `ChMemStageT` 直测 phase0/1/2 flush 表（含 phase2 响应排空，独立组件契约）+ `ChWbStageT` consume 门控；
     可达性结论写入 change `design.md`；ADR-096 正文措辞收口归 architect（**本 change 不改 ADR 正文**，
     若 builder 发现与契约矛盾 ⇒ 停下 `design_drift`）。
  3. **kill/commit 语义澄清（已写入 §设计前置 1）**：`commit` 只是 WB 写使能门控，不是 flush/kill 事件；
     被 kill token 的 `rf_we/sys_we/commit` 必须为 0；但 `ChMemStageT` 已发出的 store（`phase==2`）不可撤回，
     只断言「未发起新 A/DW 事务 / 未写盘」；`ChMemStageT` phase0 的 `out.valid` 刻意不与 flush 门控（防组合环）
     ⇒ 不写泛化「flush 拍 out.valid=0」断言，改逐相位表；`ChIdStageT`/`ChExStageT` 的 `tok_*` 寄存器 flush
     时不清零（仅由 valid 语义门控）⇒ 测试不得假设 flush 后读回 0。
  4. **`trap_start`/`busy` 波形钉死（已写入 §设计前置 1）**：`trap_start` 为单拍脉冲（trap token 同拍被消费
     离开）；`busy` 纯寄存器 ⇒ `trap_start` 拍 `busy==0`、下一拍才为 1；写序 = 当拍 `mepc ← trap_pc`、
     下拍 `mcause ← trap_cause_r`；`trap_target = trap_vec` / SystemState `trap_target = mtvec_value`。
     复位断言一律在 `tick()` 后（同步复位，不假定同拍组合立即归零）。
  5. **CSR 单写口仲裁口径（已写入 §设计前置 5）**：Core 级测「更老 CSR 指令写先提交、后续 trap 不丢，handler
     读回」；组件级测「同地址同拍 `we` 与 trap 写 ⇒ trap 优先；不同地址各写各的」。不要求「同拍双写合并」。
  6. **`master_reverse_out` 措辞与处置（已写入 §设计前置 8）**：改述为「`ChCpuAdapter::master_reverse_out`
     在 ch-cpu 测试/示例**无调用点**」（其他适配器同名方法不计）；本 change **补直接测试并在 design 记录为
     兼容 API，不删除公开 API**（Zero-Debt 的「仓内零消费者」不推出可删公开符号）。
  7. **P1/P2 归类与系统前提（已写入 §设计前置 10）**：trap 两场景折叠 / 连续复位回绕上界 / 系统排空前提
     属规格/可达性/系统假设，不包装为单纯缺测试；核心单测只验「旧 tag 丢弃 + tag 连续递增 + 当前 tag 才接收」，
     `2^IDW` 回绕上界作为 fabric 系统前提记录，不由 Core 单测宣称已证明。
  8. **组件目标类型钉死（已写入 §设计前置 7/9）**：stage 直测目标 = **通用模板 `Ch*StageT<Rv32iIsa>`**；
     兼容门面 `ChIdStage/ChExStage/ChMemStage/ChWbStage/ChCpuHazard` 由整核微程序 + `rst_n` 用例间接覆盖，
     仅补 `ChWbStage` 门面的 `tr_mepc_we/tr_mcause_we` 分解直接断言（该分解只存在于门面）。既有 TEST_CASE 名
     一律不改（`.rddf/checks/interconnect-adapter-field-contracts.md` 引用其子串）。
  9. **测试结构与 AI slop 收敛（已写入 §设计前置 2）**：按表/循环合并（decoder 表、ALU 表、CSR 表、反压场景表、
     阶段表），不按每变体拆 TEST_CASE/dual pair；新 Catch2 用例并入既有 `tests/test_ch_cpu.cpp` /
     `tests/test_ch_cpu_mem_bridge.cpp`（既有文件已按 V2/V3/V4 组织；不新建 `tests/test_*.cpp` 避免
     `tests/test_*.cpp` 计数与扫描面扩散）；新增源文件仅 `tests/compile_fail/ch_cpu_isa_*.cpp` ×3；
     不新增 guard 脚本 / capability / BFM/scoreboard / 第二个 ISA。
  10. **锚点先算对再动代码（已写入 §设计前置 11）**：3 个新 compile-fail TU → 3 个新 CTest 条目
      （`CTEST_TOTAL` lib **370 → 373**、`non-perf` 快照 **375 → 378**、`^test_ch_cpu` ctest 19 → 22）；
      3 个新 MemBridge `DUAL_BACKEND_TEST_PAIR` → `DUAL_BACKEND_PARITY_PAIRS` **395 → 398**
      （每个 pair 展开 2 个 Catch2 case ⇒ +6 case）；`DUAL_BACKEND_PARITY_TOTAL` 80 /
      `VERILATOR_E2E_TOTAL` 93 / `tests/test_*.cpp` 198 / `tests/chlib/test_*.cpp` 52 /
      `tests/jit/test_*.cpp` 3 / `EXAMPLES_TEST_SOURCES` / samples 45 / examples main 54 不变。
      新 Catch2 TEST_CASE 在既有 target 内 ⇒ 不增 `CTEST_TOTAL`。数字以重新 configure 后 `ctest -N` 实测为准。
  11. **编译负例判别性与正例（已写入 §设计前置 11）**：3 个 TU 各自只触发一个条件，稳定诊断 token
      `kXlen`（缺 trait）/ `wb_decode`（缺 hook）/ `SystemState`（缺有状态组件）；正例对照必须**强制实例化
      `ChCpuCoreT<Rv32iIsa>` 并触发 `describe()`**（仅 `sizeof` adapter/fetch/data 不足以覆盖 hook/SystemState）；
      既有 4 个宽度负例 + 正例保持不变。
  12. **判别力自证与验收纪律（已写入 A15/A16）**：每个关键 P1 判据至少 1 条临时变异（破坏 gating/顺序/反压保持）
      ⇒ 对应新增用例必红 ⇒ 还原复绿，记录于 change design / 验收报告；期望值全部显式手推字面量，禁抄仿真输出/
      用实现 helper 算 oracle/只用 `>=N` 宽松上界；双后端 pair 必须实际执行 interpreter + verilator（不得只看
      WARN skip）；同步 `include/ch-cpu/AGENTS.md` 覆盖指针与根 `AGENTS.md` 锚点；无 SKIP/TODO/空断言/临时日志。
  13. **缺陷处置与范围收敛（已写入 §设计前置 12）**：P1→P2 排序实施；生产代码预期零 diff，若暴露真实缺陷
      按 ch-cache 先例（引用具体 spec/ADR 条文 + 最小修复 + design 记录 + 独立回归用例）；契约冲突/不可达
      立即停下路由 architect；保护面零 diff；不新增 capability/guard/第二 ISA；不重命名既有 TEST_CASE。

## 设计前置（规划期已裁决 · builder 按此实现，不再重开）

1. **可达性与契约裁定（记录于 change `design.md`，不改 ADR 正文）**
   - **trap 可观测点**：`ChMemStageT` 的 `v` 寄存器持有 token；`phase==0` 时 `out.valid_eff = v`
     （**不** `& !flush`，防 WB trap→MEM 组合环）；`ChWbStageT` 无 token 寄存器，按 `can_accept = !busy & !is_freeze`、
     `consume = can_accept & in.valid`、`trap_start = consume & is_trap` 组合消费；`trap_redirect = trap_start`；
     `busy` 纯寄存器（`in_trap_wr_mcause`）⇒ `trap_start` 拍 `busy==0`、T+1 `busy==1`、T+2 归 0。
   - **写序**：T 拍 `tr_we=1, tr_waddr=kCsrMepc, tr_wdata=trap_pc`；T+1 拍 `tr_we=1, tr_waddr=kCsrMcause,
     tr_wdata=trap_cause_r`（捕获的 cause，不跟随 live `trap_cause`）。
   - **场景折叠**：单 MEM 槽 + 无 WB 寄存器 ⇒「trap 在 WB + 更年轻 token 同时在 MEM」结构不可达；
     ADR-096 V3「trap 在 MEM（WB 空）与 trap 在 WB 两场景」在本实现折叠为一个 trap 点（younger 只能在 EX/ID/IF）。
     测试映射：① Core 级可达场景（trap token 在 MEM 输出 + 年轻 taken branch 在 EX + 年轻 store/CSR 在 ID/IF）；
     ② `ChMemStageT` 直测 phase0/1/2 flush 表（含 phase2 响应排空，**独立组件契约**，不冒充 trap 场景）；
     ③ `ChWbStageT` 直测 consume 门控（normal/trap/freeze/busy）。ADR 措辞收口归 architect（另案，不阻塞本 change）；
     若 builder 实测与上述矛盾 ⇒ 停下 `design_drift`。
   - **kill 语义**：`commit` 只是 WB 写使能门控；被 kill token 的 `rf_we/sys_we/commit` 必须为 0；但
     `ChMemStageT` **已发出**的 store（`phase==2`）不可撤回 ⇒ 只断言未发起新 A/DW 事务/未写盘；`ChMemStageT`
     phase0 `out.valid` 不因 flush 归零（防组合环）⇒ 逐相位断言，不写泛化 flush 断言；`ChIdStageT`/`ChExStageT`
     的 `tok_*` 寄存器 flush 时不清零（仅 valid 门控）⇒ 测试不得假设 flush 后读回 0。
   - **`trap_start` 协议**：单拍脉冲（trap token 同拍被消费离开）；不定义连续高行为；复位断言在 `tick()` 后。
2. **用例落点与文件白名单**：
   - 修改：`tests/ch_cpu_tb.h`（测试侧新增能力：可配置响应延迟 `rsp_delay`（默认 2 保持既有行为）、
     `stall_dw[2]`、运行中复位辅助（设置 `in_reset` + 可选择保留/注入 fabric 陈旧响应）、顶层标量端口逐拍采样）
     · `tests/test_ch_cpu.cpp`（新增/扩展现有 TEST_CASE） · `tests/test_ch_cpu_mem_bridge.cpp`（+3 dual pair）
     · `tests/compile_fail/ch_cpu_positive_control.cpp`（扩正例） · `tests/CMakeLists.txt`（注册 3 个编译负例）
     · 根 `AGENTS.md`（锚点 + Test counts 快照）· `include/ch-cpu/AGENTS.md`（覆盖/缺口指针，不改契约语义）
     · change 文档（design 记录可达性/变异/缺陷修复）。
   - 新增：`tests/compile_fail/ch_cpu_isa_missing_trait.cpp` /
     `ch_cpu_isa_missing_hook.cpp` / `ch_cpu_isa_missing_system_state.cpp` 仅此 3 个源文件。
   - **不**新建 `tests/test_*.cpp`（`tests/test_*.cpp` 保持 198）；不重命名既有 TEST_CASE（字段契约表引用）；
     不新增 guard 脚本 / capability / BFM/scoreboard / 第二个 ISA；不改公开端口。
3. **Core 侧反压/握手（P1-1）**：
   - I 腿 A：`stall_a[0]=true`（或等价）保持 ≥2 拍：每拍断言 `i_m.a_valid==1` 且
     `a_addr/a_size/a_len/a_mask/a_tag/a_opcode/a_dst/a_last` **逐字段不变**、slave 零 accept；解除后恰好一次
     accept 且继续取指。D 腿 A 同理（`stall_a[1]`），用 load/store 程序覆盖。
   - D 腿 DW：`stall_dw[1]=true` 保持 ≥2 拍：断言 `d_m.dw_valid==1` 且 `dw_data/dw_mask/dw_tag` 不变、
     零提交/零重复写；解除后恰好一次提交→内存值正确。
   - R 延迟：`rsp_delay` 变体（如 0 与 8）下无重复/丢响应，最终内存/寄存器结果手推一致；`data_err`/`fetch_err`
     不误脉冲；反压中顶层标量侧 `a_opcode/a_addr` 稳定（ADR-096 V3）。
   - 新增 TEST_CASE：`ch-cpu V3 反压: I/D A 通道 valid/payload 保持 + 恢复后单次握手`、
     `ch-cpu V3 反压: D 写 DW 通道 valid/payload 保持 + 单次提交`。
4. **控制面 kill 域与 trap/branch 优先级（P1-2）**：
   - branch 杀年轻 store/CSR 写：taken branch 后紧跟 store 与 csrrw（本应执行）⇒ 内存不变、CSR 读回旧值、
     无对应 D 腿 A accept；`obs_instret`/`minstret` 不含 killed 指令。
   - trap 杀年轻 store/CSR 写 + **trap 指令不退休**：ecall 后紧跟 store 与 csrrw ⇒ handler 里读回分旧值与
     内存未写；handler 首个 `csrrs rd, minstret, x0` 读值按手推 = trap 之前完成退休的指令数（含 trap 不计），
     写内存断言精确值；配套 `obs_instret` 断言。
   - **同拍 trap + 年轻 taken branch**：用可配置慢响应 load（1–2 条）在 MEM 堵住流水、使 token 排队，响应释放后
     形成「trap token 在 MEM 输出被 WB 消费、年轻 taken branch 在 EX」同拍构造；程序 = mtvec setup + 慢 load +
     ecall + taken branch（+ 中间一条）；断言 trap handler 执行、branch target 不执行、`mepc == ecall PC`、
     被 kill 的 store/CSR 不生效。若实测排队窗口不成立 ⇒ 停下报告，不伪造同拍断言；辅以组件级
     `ChExStageT` flush 拍 `taken==0` 与 `ChPcRegT` trap>branch（既有 PC 用例保持）。
   - 新增 TEST_CASE：`ch-cpu V3 控制面: branch 杀年轻 store/CSR 写`、
     `ch-cpu V3 控制面: trap 杀年轻 store/CSR 写 + 不退休`、
     `ch-cpu V4 trap 同拍年轻 taken branch：trap 胜出`。
5. **ExceptionUnit / SystemState 直测与 CSR 覆盖（P1-3 / P1-4）**：
   - `Rv32iExceptionUnit` 直测（`ch_device`，全部输入驱动 + `rst_n`）：按 §设计前置 1 的 T/T+1/T+2 逐拍表断言
     `busy/trap_redirect/trap_target/tr_we/tr_waddr/tr_wdata`；`trap_start` 未 tick 前 `busy==0` 证明纯寄存器；
     T+1 改 live `trap_cause` 不影响已捕获 `trap_cause_r`；复位清 `busy/trap_cause_r`。
   - `Rv32iSystemState` 直测：`tr_waddr=mepc/mcause` 分别写对应 CSR；其他地址两写口均不触发；
     `trap_target == mtvec_value`（复位值 + 写后）；`we` 与 `tr_*` 同地址 ⇒ trap 优先，不同地址独立生效；
     trap 不改写 `mtval`；复位在 tick 后断言。
   - `ChCpuCsr` 直测：9 CSR 复位值保持；`mstatus/mcause/mtval/mscratch` 可写读回；`mhartid/mcycle/minstret`
     写忽略（读回硬件值）；`mcycle` 每拍递增（按 tick 手推）；`minstret` 仅 `commit==1` 递增；`mtvec/mepc`
     WARL 低两位清零保持。
   - Core 微程序：`csrrc` 清位；`csrrwi/csrrsi/csrrci`（zimm 零扩展、`zimm=0` 对 set/clear 不写、`rd=x0`、
     `rs1=x0`）；`rd` 返回旧值；相邻 CSR RAW；更老 CSR 指令写先提交且 trap 后 handler 读回未丢；
     handler/主程序可覆盖 6 条 CSR 指令 + WARL + 未实现地址；`minstret` 程序读值按手推断言。
   - 新增 TEST_CASE：`ch-cpu V2 Rv32iExceptionUnit: busy 纯寄存器 + 2 拍写序列（逐拍）`、
     `ch-cpu V2 Rv32iSystemState: tr 写口路由 + trap_target + 优先级`、
     `ch-cpu V2 CSR: mcycle/minstret 递增与只读 + 全部可写寄存器`、
     `ch-cpu V4 CSR: csrrc + csrrwi/csrrsi/csrrci + zimm/rd 边界`。
6. **JALR 微程序修正（P1-5）**：扩展既有 `ch-cpu V4 分支 taken / not-taken + JAL/JALR link（手推）`
   程序使**真的执行 `jalr`**：`jalr rd, rs1, imm` 跳转目标 `(rs1+imm)&~1`（奇地址最低位清 0）、`rd=pc+4`、
   零/正/负 imm；断言跳转后路径执行与顺序路径被 flush（内存/寄存器结果手推）；删除常量自洽断言
   `REQUIRE(jalr_target == base + 0x1cu)` 并修正标题/注释为与实际程序一致；jump link 与 flush 结果断言。
7. **MemBridge 三个新双后端 pair（P1-6）**（`tests/test_ch_cpu_mem_bridge.cpp`；既有 5 个 dual pair 与
   11 个 plain 用例保持不动）：
   1. `ch-cpu mem bridge: response backpressure holds r_valid and payload` — `r_ready=0` 持有读/写响应：
      `r_valid==1` 且 `r_data/r_mask/r_status/r_tag/r_bad` 不变、不重复交付；同时断言待交付响应期间
      `a_ready==0`（单 outstanding）；解除后恰好一次交付；`rd_beat` 优先 + `wr_resp` 1 深保持既有语义保持。
   2. `ch-cpu mem bridge: fabric request backpressure holds valid and payload` — `rd_req_ready=0` /
      `wr_addr_ready=0` / `wr_beat_ready=0` 各自保持：对应 `fabric.*_valid==1` 与全部 payload 字段跨拍不变、
      不前进状态/不重复；请求在途期间 `a_ready==0`；解除后恰好一次握手。
   3. `ch-cpu mem bridge: reset across read/write phases clears state and drains stray` — 读在途/写地址等待/
      写数据等待/响应待交付各阶段拉 `rst_n=0`（tick 后断言 `r_valid==0`、`fabric.*_valid==0`、early-DW 槽清空）；
      释放后新请求正常；空闲 stray `rd_beat` 被 ready 排空但不上送；`opcode_err` 单拍且 `& rst_n`。
   - 锚点：`DUAL_BACKEND_PARITY_PAIRS` **395 → 398**；双后端两半必须实际执行（不得仅 WARN skip）。
8. **P2 表驱动用例（尽量并入少量 TEST_CASE）**：
   - `ch-cpu V2 decoder: 立即数 I/S/B/U/J + 非法保留组合表 + freeze/rd_we`（P2-7，单后端）：I/S/B/U/J 立即数
     正/负/符号位逐位手推；`illegal_reason=3` 表（OP-IMM shift f7、STORE f3 非法、BRANCH f3=2/3、JALR f3≠0、
     FENCE f3≠0、SYSTEM f3=4、SYSTEM 未定义 imm）；未知 opcode=2；MRET reason=1 + freeze=1；`sys_trap_kind`
     1/2/0；store/branch/MRET `rd_we=0`（**不**断言未定义的非法 LOAD `rd_we`）。
   - `ch-cpu V2 ALU: shamt 掩码与比较/移位边界表`（P2-8）：`b=32/33/0x1f` 的 `b[4:0]` 掩码、shift 0/31、
     SRA 符号填充、SLT/SLTU 极值/相等边界，覆盖 12 操作。
   - `ch-cpu V4 访存字节道: SB 四偏移 + LB/LBU 跨偏移 + SH@3 + SH@1 怪癖`（P2-9a）：SB @0/1/2/3、LB/LBU @1/2/3、
     LH/LHU @0..3（`addr[1]` 选择、忽略 bit0）、SH @3、SH @1 怪癖保留、SW 忽略低位；期望全部手推。
   - `ch-cpu V3 数据腿: 事务字段与 PutFull/PutPartial opcode 分流`（P2-9b）：DataUnit 直测/或 top-level accept
     逐字段断言 `PutFull`（全 mask）/`PutPartial`（部分 mask）/`Get` 的 opcode、mask、wdata、tag；TB
     `AcceptEvent` 不再只查 `ev.opcode != 0`。
   - `ch-cpu V3 取指单元: served_valid 去重 / stale tag / redirect / addr=0 / 输出反压`（P2-10a）：
     `ChFetchUnit` 直测 `pc_in=0` 发起取指；out_fire 后同 pc 不重发（去重）；错 tag R 被丢弃（不置 out/fetch_err）；
     `redirect` 取消在途并取新 pc；`a_out.ready=0` valid+payload 保持；响应延迟变化；`opcode_err` tie 0。
   - `ch-cpu V3 数据单元: 单 outstanding / stale tag / 输出反压 / 响应脉冲`（P2-10b）：`ChDataUnit` 直测
     `req_ready` 仅 idle；写 full/partial opcode + mask/wdata/tag/len/last/size；错 tag R 忽略；
     `a_out.ready=0`/`dw_out.ready=0` 保持；`rsp_valid` 单拍、`rsp_err`/`data_err` 单拍且 `& rst_n`；复位。
   - **stage 直测（P2-11，目标 = 通用模板 `Ch*StageT<Rv32iIsa>`）**：
     - `ch-cpu V3 stage 级: IF/ID/EX 握手/反压/flush/stall/token`：capture/transfer/valid/ready、`out.ready=0`
       payload 保持、flush 杀（`out.valid`/`in.ready` 行为）、ID `stall` 反压、EX `taken` 在 flush 拍为 0、
       `tok_dest_*`/`tok_key_*` 捕获与 valid 门控（**不**假设 flush 清零）。
     - `ch-cpu V3 stage 级: MEM phase0/1/2 + flush phase2 排空`：phase0 可转移；phase1 `mem_req_valid` 且
       `!flush` 门控；phase2 等 `mem_rsp_valid`、`out.valid==0`、`in.ready==0`；flush 于 phase2 ⇒ 等响应排空后
       `phase→0`，期间不接受新 token、不串线；flush 于 phase0 ⇒ token 被杀、`out.valid` 不因 flush 直接归零
       （记录现状）；reset 归零。
     - `ch-cpu V3 stage 级: WB consume 门控（normal/trap/freeze/busy）+ 兼容门面 tr_* 分解`：`ChWbStageT` 直测
       normal ⇒ `rf_we/sys_we/commit` 按 payload、trap ⇒ 三者全 0 + `trap_redirect=1`、freeze ⇒ `in.ready=0` 无写、
       busy ⇒ `in.ready=0` 无写；`ChWbStage` 门面（兼容层）直测 `tr_mepc_we/tr_mcause_we/tr_*_val` 按
       `tr_waddr == kCsrMepc/kCsrMcause` 分解。
   - `ch-cpu V2 adapter helper: stream_out/reverse_out + slave ready + size_log2`（P2-12）：直接 DUT 测
     `master_reverse_out`（字段 + `bad=(status!=Okay)`）、`master_stream_out`、`slave_forward_ready`、
     `slave_reverse_ready`、slave 正反向；`ch_cpu_size_log2` 对 SW=1/2/4/8 断言；`master_reverse_out`
     在 ch-cpu 测试/示例无调用点 → 记录为兼容 API，**不删**。
9. **compile-fail 负例（P2-13）**：
   - 3 个 TU：`ch_cpu_isa_missing_trait.cpp`（隐藏/缺 `kXlen`，token `kXlen`）、
     `ch_cpu_isa_missing_hook.cpp`（隐藏/缺 `wb_decode`，token `wb_decode`）、
     `ch_cpu_isa_missing_system_state.cpp`（隐藏/缺 `SystemState`，token `SystemState`）。每个 TU 只触发
     一个失败点（其余成员继承自 `Rv32iIsa` 或最小化），并强制实例化 `ChCpuCoreT<BadIsa>` + 调用 `describe()`
     使契约检查真正触发（仅 `sizeof` 不足）。
   - CMake 注册 3 个条目：`test_ch_cpu_isa_missing_trait_compile_fail` /
     `test_ch_cpu_isa_missing_hook_compile_fail` / `test_ch_cpu_isa_missing_system_state_compile_fail`
     （`LABELS base`、`TIMEOUT 120`，`expect_compile_failure.cmake` 固定 token）。
   - 正例：扩展 `tests/compile_fail/ch_cpu_positive_control.cpp` 强制实例化 `ChCpuCoreT<Rv32iIsa>` 并触发
     `describe()`（同时保留既有 4 个宽度负例 + 正例）。
   - 锚点：`CTEST_TOTAL` lib **370 → 373**；`non-perf` 快照 **375 → 378**；`^test_ch_cpu` ctest **19 → 22**；
     `tests/test_*.cpp` **198 不变**。
10. **错误路径与复位（P2-14）**：
   - Core 注入 canonical 全部非 Okay 状态 `{ExOkay=1, SlaveErr=2, DecErr=3, Retry=4, Denied=5}`：
     fetch（I 腿）/load（D 腿读）/store（D 腿写）各覆盖；断言观测脉冲单拍且不粘、bus error 不进 ISA
     （不产生 trap；load 清写回但退休；store 视为完成）；`r_bad`/`r_status` 不误判。
   - 运行中复位：经 TB 显式 `enter_reset()/leave_reset()`（设置 `in_reset`）在取指/访存事务在途时断言
     每拍 `i_m.a_valid==0 / d_m.a_valid==0 / d_m.dw_valid==0`（tick 后），释放后无陈旧 accept/交付；
     既有半笔写复位/陈旧 R 用例保持通过。
   - 多次中途复位 + 陈旧响应循环：保留旧 tag 响应注入路径，断言旧 tag 被丢弃、tag 仍单调续号（含回绕语义
     `1..15,0`）、不死锁；**`2^IDW` 回绕上界作为 fabric 系统前提记录**（Core 单测不宣称独立证明）。
   - 新增 TEST_CASE：`ch-cpu V3 错误路径: 全部非 Okay 状态注入（fetch/load/store）`、
     `ch-cpu V3 复位: 运行中 rst_n=0 输出 valid=0 + 多次中途复位陈旧响应`。
11. **精确锚点（先改锚点再写用例；以重新 configure 后 `ctest -N` 实测为准）**：
   - `CTEST_TOTAL` lib **370 → 373**（+3 compile-fail）；`non-perf` **375 → 378**；`^test_ch_cpu` **19 → 22**。
   - `DUAL_BACKEND_PARITY_PAIRS` **395 → 398**（+3 新 dual pair = +6 Catch2 case）。
   - 不变：`DUAL_BACKEND_PARITY_TOTAL` 80 · `VERILATOR_E2E_TOTAL` 93 · `tests/test_*.cpp` 198 ·
     `tests/chlib/test_*.cpp` 52 · `tests/jit/test_*.cpp` 3 · `EXAMPLES_TEST_SOURCES` · samples 45 ·
     examples main 54。新增 Catch2 TEST_CASE 在既有 target 内 ⇒ `CTEST_TOTAL` 不因它们变化。
12. **缺陷处置与范围**：生产代码预期零 diff；若测试暴露缺陷，按 ch-cache 先例（引用具体 spec/ADR 条文 + 最小 diff
   + design 记录手推期望/修复点 + 独立回归用例）；需改契约语义/ADR 口径 ⇒ 停下 `design_drift` 路由 architect；
   不借补测扩 `include/ch-cpu/**` 公开 API/端口；保护面（`include/cpu/**`、`include/axi4/**`、
   `include/interconnect/**`、`include/chlib/**`、`include/core/**`、`include/bundle/**`、`include/utils/**`、
   `src/**`、既有 examples、ADR-092..098 正文）零 diff。

## 精确用例清单（P1/P2 → TEST_CASE 映射）

| 项 | 落点（TEST_CASE / target） | 后端 | 新增 ctest target |
|---|---|---|---|
| P1-1 | `test_ch_cpu.cpp`：`ch-cpu V3 反压: I/D A 通道 valid/payload 保持 + 恢复后单次握手`；`ch-cpu V3 反压: D 写 DW 通道 valid/payload 保持 + 单次提交` | interpreter | 否 |
| P1-2 | `test_ch_cpu.cpp`：`ch-cpu V3 控制面: branch 杀年轻 store/CSR 写`；`ch-cpu V3 控制面: trap 杀年轻 store/CSR 写 + 不退休`；`ch-cpu V4 trap 同拍年轻 taken branch：trap 胜出` | interpreter | 否 |
| P1-3 | `test_ch_cpu.cpp`：`ch-cpu V2 Rv32iExceptionUnit: busy 纯寄存器 + 2 拍写序列（逐拍）`；`ch-cpu V2 Rv32iSystemState: tr 写口路由 + trap_target + 优先级` | interpreter | 否 |
| P1-4 | `test_ch_cpu.cpp`：`ch-cpu V2 CSR: mcycle/minstret 递增与只读 + 全部可写寄存器`；`ch-cpu V4 CSR: csrrc + csrrwi/csrrsi/csrrci + zimm/rd 边界` | interpreter | 否 |
| P1-5 | `test_ch_cpu.cpp`：扩展既有 `ch-cpu V4 分支 taken / not-taken + JAL/JALR link（手推）`（真执行 jalr + 删除空断言 + 修标题注释） | interpreter | 否 |
| P1-6 | `test_ch_cpu_mem_bridge.cpp`：3 个新 `DUAL_BACKEND_TEST_PAIR`（见 §设计前置 7） | interpreter + verilator | 否 |
| P2-7 | `test_ch_cpu.cpp`：`ch-cpu V2 decoder: 立即数 I/S/B/U/J + 非法保留组合表 + freeze/rd_we` | interpreter | 否 |
| P2-8 | `test_ch_cpu.cpp`：`ch-cpu V2 ALU: shamt 掩码与比较/移位边界表` | interpreter | 否 |
| P2-9 | `test_ch_cpu.cpp`：`ch-cpu V4 访存字节道: SB 四偏移 + LB/LBU 跨偏移 + SH@3 + SH@1 怪癖`；`ch-cpu V3 数据腿: 事务字段与 PutFull/PutPartial opcode 分流` | interpreter | 否 |
| P2-10 | `test_ch_cpu.cpp`：`ch-cpu V3 取指单元: served_valid 去重 / stale tag / redirect / addr=0 / 输出反压`；`ch-cpu V3 数据单元: 单 outstanding / stale tag / 输出反压 / 响应脉冲` | interpreter | 否 |
| P2-11 | `test_ch_cpu.cpp`：`ch-cpu V3 stage 级: IF/ID/EX 握手/反压/flush/stall/token`；`ch-cpu V3 stage 级: MEM phase0/1/2 + flush phase2 排空`；`ch-cpu V3 stage 级: WB consume 门控（normal/trap/freeze/busy）+ 兼容门面 tr_* 分解` | interpreter | 否 |
| P2-12 | `test_ch_cpu.cpp`：`ch-cpu V2 adapter helper: stream_out/reverse_out + slave ready + size_log2` | interpreter | 否 |
| P2-13 | 新 TU ×3 + `test_ch_cpu_isa_missing_trait_compile_fail` / `_hook_` / `_system_state_`；正例扩展 `ch_cpu_positive_control.cpp` | 编译期 | **是（+3）** |
| P2-14 | `test_ch_cpu.cpp`：`ch-cpu V3 错误路径: 全部非 Okay 状态注入（fetch/load/store）`；`ch-cpu V3 复位: 运行中 rst_n=0 输出 valid=0 + 多次中途复位陈旧响应` | interpreter | 否 |

## 架构依据

- **ADR-096 V3（`docs/adr/ADR-096-...md:222`）**：`valid && !ready` payload 稳定 / 反压保持 / 反压期间标量侧
  `a_opcode`·`a_addr` 稳定；控制面逐事件逐拍用例（`branch_flush`/`trap_flush`/`commit` kill 域 + 同拍
  `trap > branch_flush > stall` + 被 kill token 的 regfile/CSR/store 写使能=0）；trap 场景；`len!=0`/`last!=1`
  拒收；错误路径；任意地址含 0 取指；CSR 9 项/单写口仲裁；exception；PC。
- **ADR-096 V4（`:223`）**：官方 40 镜像 + 手推 micro-programs（load-use / store→load / branch / **JAL/JALR link** /
  x0 / LB·LBU·LH·LHU 车道 / store 字节道 + mask 分流 PutFull·PutPartial / **CSR 6 指令** / trap entry
  `mepc`+`mcause`+不退休 + **同拍 trap 与年轻 branch** / 非法 4 态 / ECALL·EBREAK·FENCE·WFI / MRET 冻结 /
  SRET trap / trap 写序列 2 拍 / **未对齐访存含 `SH@1` 怪癖与 `SB@四偏移`** / CSR 未实现·只读写·非法 funct3 /
  bus error 不入 ISA）。
- **ADR-096 D3（`:51,:60,:131,:133`）**：核组件清单（decoder/ALU/regfile/hazard/CSR/exception/PC/load 车道/store
  对齐）；CSR 9 地址/复位值/WARL/读写语义；`OP_SYSTEM` funct3 细分。
- **ADR-097 V2（`:65,:142`）**：逐拍方程 MUST 被钉死（`busy` 纯寄存器、`trap_redirect` 0 拍组合、`tr_we`/
  `tr_waddr`/`tr_wdata` 合成、WB `consume` 门控三写口、`mem_rsp_update` 带寄存 `is_load`）；缺 hook/组件契约编译期失败；
  `Rv32iSystemState` 内嵌 `ChCpuCsr` 仅口适配。
- **ADR-098 D2/V2 + `include/ch-cpu/AGENTS.md`**：`ChCpuMemBridge` 单 outstanding、ready 捕获窗口、响应合流、
  tag 回填、违例本地消费、reset 清状态。
- **既有审计结论（2026-12-22）**：基线 `test_ch_cpu` 30 用例 / 1594 断言全过；官方 40 镜像 + 负向对照；mem_bridge
  16 用例源；compile_fail 7 负例 2 正例；缺口证据见本文件 P1/P2 与 `## metis 结论`。

## 范围

- **In Scope**：
  - `tests/test_ch_cpu.cpp`（新增/扩展 TEST_CASE，单后端 interpreter）
  - `tests/ch_cpu_tb.h`（测试侧：可配置响应延迟、`stall_dw`、运行中复位辅助、顶层标量采样；既有默认行为不变）
  - `tests/test_ch_cpu_mem_bridge.cpp`（+3 `DUAL_BACKEND_TEST_PAIR`）
  - `tests/compile_fail/ch_cpu_isa_missing_{trait,hook,system_state}.cpp` ×3 + 扩展
    `tests/compile_fail/ch_cpu_positive_control.cpp`
  - `tests/CMakeLists.txt`（注册 3 个编译负例 target）
  - 根 `AGENTS.md`（锚点 + Test counts 快照）；`include/ch-cpu/AGENTS.md`（覆盖/缺口指针，不改契约语义）
  - change 文档（`openspec/changes/ch-cpu-test-gap-closure/**`，含 design 可达性/变异记录）
- **Out of Scope**：
  - 生产代码 `include/ch-cpu/**` 语义/公开 API/端口变更（仅测试暴露缺陷时按 §设计前置 12 最小修复）
  - core 测试双后端化（ADR-096 D5 L5 显式维持单后端）；emit smoke 的 Verilator lint（L5 残余）
  - 新 guard 脚本 / CI job / capability / 第二个 ISA / 新字段契约行
  - ADR-096/097/098 正文修改（含「trap 在 MEM（WB 空）与 trap 在 WB 两场景」措辞收口 → 另行 architect 立项）
  - 删除 `ChCpuAdapter::master_reverse_out`；重命名既有 TEST_CASE
  - 保护面：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`include/chlib/**`、
    `include/core/**`、`include/bundle/**`、`include/utils/**`、`src/**`、既有 examples、`examples/riscv-mini/tests/riscv-tests/**`
  - 性能/拍数优化、新功能、新 ISA 指令

## Why

- 2026-12-22 审计发现：ch-cpu 的主路径覆盖扎实，但 **6 项 P1 是 ADR-096/097/098 明文要求、当前却零判据**
  （反压保持、控制面 kill 域/优先级、ExceptionUnit/SystemState 逐拍方程、CSR 计数器与 csrrc/立即数形式、JALR
  手推、MemBridge 反压/单 outstanding）；另有 8 项 P2 边界/组件/编译负例缺口。
- 现状存在**虚假覆盖**：JALR 标题但程序无 jalr、`:1274` 只是常量自洽；CSR 用例标题「6 指令」实际只有
  csrrw/csrrs；`ChCpuMemBridge` 全部测试把所有 ready 恒置 1（无 ready=0 注入）；`ChCpuTb::stall_a` 反压注入
  钩子定义了却从未使用；trap 用例标题写「不退休」但未断言 `obs_instret`/`minstret`。这些会被「测试全绿」掩盖。
- 补测后，任何反压丢拍/重复、kill 后仍写使能、trap 写序颠倒、CSR 计数器失配、MemBridge 反压丢响应等缺陷都会
  被手推期望值直接抓住；同时为后续 ch-riscv-mini/full SoC 装配提供可复跑的 core 级判据。

## What Changes

- **P1（6 项）**：
  1. Core 侧反压/握手保持（I/D A、D DW、R 延迟）+ 顶层标量稳定；
  2. 控制面 kill 域（branch/trap 杀年轻 store/CSR）、trap 指令不退休（minstret 精确值）、同拍 trap vs 年轻
     taken branch 优先级（慢 load 排队构造）；
  3. `Rv32iExceptionUnit` / `Rv32iSystemState` 直接逐拍/映射/优先级用例；
  4. CSR 扩展：`mcycle`/`minstret` 递增与只读、可写寄存器补齐、`csrrc` + 立即数 4 条、同地址 trap 优先与
     Core 级不丢更老写；
  5. JALR 微程序做实（清最低位/link/边界 imm）+ 修正虚假标题与空断言；
  6. `ChCpuMemBridge` 3 个新 dual pair（响应反压/单 outstanding、fabric 请求反压、各阶段 reset + stray 排空）。
- **P2（8 项）**：decoder 立即数/非法表；ALU 边界表；访存字节道全偏移 + PutFull/PutPartial 断言；
  FetchUnit/DataUnit 直测；5 stage 直测（含 MEM phase 表与 WB consume 门控 + 兼容门面 `tr_*` 分解）；
  adapter helper 直测 + `size_log2`；3 个 Isa contract 编译负例 + 正例强制 `describe()` 实例化；
  全非 Okay 状态错误路径 + 运行中复位/多次中途复位陈旧响应用例。
- **TB 扩展（`tests/ch_cpu_tb.h`）**：可配置 `rsp_delay`（默认 2）、`stall_dw[2]`、`enter_reset()/leave_reset()`
  （置 `in_reset`、可保留/注入 fabric 陈旧响应）、顶层标量字段采样；既有测试默认行为不变。
- **锚点/文档**：根 `AGENTS.md` 锚点（`CTEST_TOTAL` lib 370→373、non-perf 375→378、
  `DUAL_BACKEND_PARITY_PAIRS` 395→398；Test counts 快照同步）；`include/ch-cpu/AGENTS.md` 覆盖/缺口指针。

## Acceptance

- [ ] **A1 反压与握手保持（P1-1）**：I/D A 与 D DW 反压 ≥2 拍期间 `valid==1`、全部 payload 字段逐字段稳定、
      零 accept/零重复提交；解除后恰好一次握手且事务完成；顶层标量侧 `a_opcode/a_addr` 稳定；`rsp_delay` 变体
      无重复/丢响应、无虚假 `fetch_err`/`data_err`；既有默认延迟 2 与既有测试行为不变。
- [ ] **A2 控制面 kill 域与 trap/branch 优先级（P1-2）**：branch 杀年轻 store（无 D 腿 A accept/不写盘）与 CSR 写
      （读回旧值）；trap 杀年轻 store/CSR 写且 trap 指令不退休（handler 读 `minstret` 精确值 + `obs_instret`
      断言）；慢 load 排队构造下同拍 trap（更老）vs 年轻 taken branch ⇒ trap handler 执行、branch target 不执行、
      `mepc == ecall PC`；若同拍构造实测不成立则停下报告（不伪造）；组件级 `ChExStageT` flush 拍 `taken==0`
      与 `ChPcRegT` trap>branch 覆盖；kill 逐相位语义按 §设计前置 1 记录（不写泛化 flush→out.valid=0，
      不假设 `tok_*` flush 清零，已发 store 不宣称可回滚）。
- [ ] **A3 ExceptionUnit 逐拍（P1-3a）**：直接 `Rv32iExceptionUnit` 用例按 T/T+1/T+2 表断言 `busy`（T 拍 0、
      T+1 拍 1、T+2 拍 0）、`trap_redirect`（仅 T 拍 1）、`trap_target==trap_vec`、`tr_we`/`tr_waddr`/`tr_wdata`
      （T 拍 mepc/trap_pc；T+1 拍 mcause/捕获的 trap_cause_r，改 live `trap_cause` 不影响）；`trap_start`
      未 tick 前 `busy` 仍 0；复位清 `busy/trap_cause_r`（tick 后断言）。
- [ ] **A4 SystemState 映射（P1-3b）**：直接 `Rv32iSystemState` 用例：`tr_waddr=mepc`/`mcause` 分别写对应 CSR、
      其他地址不写；`trap_target==mtvec_value`（复位 + 写后）；`we` 与 `tr_*` 同地址 trap 优先、不同地址独立；
      trap 不改写 `mtval`；复位后断言。
- [ ] **A5 CSR 覆盖（P1-4）**：`ChCpuCsr` 直测 9 CSR 复位值 + `mstatus/mcause/mtval/mscratch` 可写读回 +
      `mhartid/mcycle/minstret` 写忽略 + `mcycle` 每拍递增（手推 tick 数）+ `minstret` 仅 `commit==1` 递增 +
      `mtvec/mepc` WARL 保持；Core 微程序覆盖 `csrrc` 与 `csrrwi/csrrsi/csrrci`（含 `zimm=0` 不写、`rd=x0`、
      `rs1=x0`、相邻 CSR RAW、旧值返回、未实现地址、mtvec/mepc WARL）；更老 CSR 写跨 trap 不丢（handler 读回）；
      同地址 trap 写优先/不同地址独立按 §设计前置 5 断言。
- [ ] **A6 JALR 微程序（P1-5）**：既有 branch/JAL/JALR 用例**真的执行 jalr**：目标 `(rs1+imm)&~1`（奇地址最低位
      清 0）、`rd=pc+4`、零/正/负 imm、顺序路径被 flush；删除常量自洽断言；标题/注释与程序一致。
- [ ] **A7 MemBridge 反压与单 outstanding（P1-6）**：3 个新 `DUAL_BACKEND_TEST_PAIR` 按 §设计前置 7 名字与断言
      全部通过（响应反压 hold、fabric rd_req/wr_addr/wr_beat ready=0 hold、单 outstanding `a_ready==0`、
      各阶段 reset + stray 排空 + `opcode_err` 单拍 `& rst_n`）；interpreter 与 verilator 两半均实际执行；
      既有 5 dual pair / 11 plain 不变。
- [ ] **A8 Decoder/ALU 表（P2-7/8）**：decoder 立即数 I/S/B/U/J 正负/符号位逐位手推 + `illegal_reason` 表
      （OP-IMM shift f7、STORE f3、BRANCH f3=2/3、JALR f3≠0、FENCE f3≠0、SYSTEM f3=4/未定义 imm、未知 opcode=2、
      MRET reason=1+freeze）+ `sys_trap_kind` + 已定义 `rd_we`；ALU 12 操作含 shamt 掩码（b=32/33/0x1f）、0/31、
      SRA 符号、SLT/SLTU 极值/相等边界。
- [ ] **A9 访存字节道与事务字段（P2-9）**：SB @0/1/2/3、LB/LBU @1/2/3、LH/LHU @0..3（`addr[1]` 选择）、SH @3、
      SH @1 怪癖保留、SW 忽略低位，最终内存/读回全部手推正确；DataUnit/顶层 accept 断言 `Get`/`PutFull`
      （全 mask）/`PutPartial`（部分 mask）的 opcode/mask/wdata/tag/len/last/size（不再只查 `ev.opcode != 0`）。
- [ ] **A10 Fetch/Data 直测（P2-10）**：`ChFetchUnit`：`pc_in=0` 取指、`served_valid` 同 PC 去重、错 tag R 丢弃、
      `redirect` 取消在途、`a_out.ready=0` valid+payload 保持、响应延迟变化、`opcode_err==0`；
      `ChDataUnit`：`req_ready` 仅 idle（单 outstanding）、写 full/partial opcode + 字段、错 tag R 忽略、
      `a_out.ready=0`/`dw_out.ready=0` 保持、`rsp_valid`/`rsp_err`/`data_err` 单拍且 `& rst_n`、复位。
      两组件直测全部输入显式驱动并驱动 `rst_n`。
- [ ] **A11 Stage 级直测（P2-11）**：通用 `Ch*StageT<Rv32iIsa>` 直测：IF/ID/EX 握手/反压/flush/stall/token
      （flush 拍 `taken==0`、`tok_*` 不以 flush 清零）；MEM phase0/1/2（phase2 等响应、`out.valid==0`、
      `in.ready==0`；flush 于 phase2 排空后 `phase→0`、不接受新 token）；WB normal/trap/freeze/busy 的
      `rf_we/sys_we/commit/trap_redirect/in.ready` 精确值；兼容门面 `ChWbStage` 的
      `tr_mepc_we/tr_mcause_we/tr_*_val` 按 `tr_waddr` 分解直测。
- [ ] **A12 Adapter helper 与 size_log2（P2-12）**：直测 `master_reverse_out`（字段 + `bad=(status!=Okay)`）、
      `master_stream_out`、`slave_forward_ready`、`slave_reverse_ready`、slave 正反向；
      `ch_cpu_size_log2` SW=1/2/4/8 断言；`master_reverse_out` 记录为无 ch-cpu 调用点的兼容 API（不删）。
- [ ] **A13 Isa 编译负例与正例（P2-13）**：3 个新 TU 各自只触发单一失败点并命中固定 token（`kXlen` /
      `wb_decode` / `SystemState`）；3 个 `test_ch_cpu_isa_missing_*_compile_fail` ctest 条目 PASS；
      `ch_cpu_positive_control.cpp` 强制实例化 `ChCpuCoreT<Rv32iIsa>` 并触发 `describe()` PASS；既有 4 个
      宽度负例 + 正例保持 PASS；`CTEST_TOTAL` lib 370→373、non-perf 375→378、`^test_ch_cpu` 19→22 与
      `ctest -N` 实测一致。
- [ ] **A14 错误路径与复位（P2-14）**：Core 对 `{ExOkay=1, SlaveErr=2, DecErr=3, Retry=4, Denied=5}` 在
      fetch/load/store 路径注入：观测脉冲单拍不粘、无 trap（bus error 不入 ISA）、load 清写回仍退休、
      store 视为完成；运行中 `rst_n=0` 经 TB 辅助在事务在途时每拍 `i_a/d_a/d_dw valid==0`（tick 后）、释放后
      无陈旧交付；多次中途复位 + 注入旧 tag 响应循环：旧 tag 丢弃、tag 单调续号/回绕（`1..15,0`）、不死锁；
      回绕上界记录为系统前提（不由 Core 单测宣称证明）。
- [ ] **A15 判别力自证**：对关键 P1 判据（反压保持、flush kill 写使能、trap/branch 优先级、ExceptionUnit
      写序/busy、CSR trap 优先、MemBridge `r_out.valid` 保持）各做至少 1 条临时变异 ⇒ 对应新增用例必红 ⇒
      还原复绿；记录于 change design / 验收报告；不新增常驻 guard 脚本；期望值全部手推字面量（无仿真抄值/
      实现 helper oracle/宽松 `>=N` 替代）。
- [ ] **A16 全绿/零回归/清洁/锚点**：全量重构建后运行 `ctest -R '^test_ch_cpu'`（22 项，含 3 新编译负例）
      与 `test_ch_cpu_mem_bridge`（双后端真跑）全 PASS；`verify_test_counts.sh` / `verify_dual_backend_parity.sh` /
      `verify_ch_cpu_no_cpu_dep.sh`（主 + `--self-test`）/ `verify_rst_n_wiring.sh` /
      `verify_interconnect_field_contracts.sh`（主 + `--self-test`）/ `verify_interconnect_protocol_isolation.sh` /
      `verify_header_self_contained.sh` / `verify_input_port_required_registry.sh`（主 + `--self-test`）/
      `verify_port_naming.sh` / `verify_component_naming.sh` / `verify_docs_links.sh` /
      `verify_guard_reachability.sh` 全绿；`DUAL_BACKEND_PARITY_PAIRS` 实测 398、`CTEST_TOTAL` lib 373、
      non-perf 378；改动文件落在白名单；保护面零 diff 且 `include/ch-cpu/**` 预期零 diff（若有缺陷修复须按
      §设计前置 12 留 design 记录与回归）；无 SKIP/空测试/注释掉测试/临时日志；记录 `test_ch_cpu` 运行时间
      并确认未超既有 timeout。
- [ ] **A17 可达性记录与范围收敛**：change `design.md` 记录 §设计前置 1 可达性表（trap 点/场景折叠/
      `ChMemStageT` phase 表/`tok_*` 现状/`trap_start` 单拍协议）与 A15 变异记录；不改 ADR-092..098 正文；
      不新增 capability/guard/CI job/第二个 ISA；不改公开端口/API；不删 `master_reverse_out`；既有 TEST_CASE
      名保持不变（字段契约表引用完整）；`include/ch-cpu/AGENTS.md` 覆盖指针与根 `AGENTS.md` 锚点同步。

## Capabilities

- **MUST**：新增/修改用例全部手推期望（显式字面常量/手推表；禁调用实现 helper 计算 oracle、禁抄仿真输出）；
  每个直接组件用例显式驱动全部输入（含 `rst_n`）且断言在 `tick()` 后；新增 TEST_CASE 带 `[ch-cpu]` 标签并驱动
  `rst_n`；P1 判据按 §设计前置 1 的可达性/逐拍语义断言；新 compile-fail TU 各自隔离单一失败点 + 固定 token；
  正例强制 `ChCpuCoreT<Rv32iIsa>` `describe()` 实例化；同步锚点/文档并跑护栏。
- **MUST**：只修改 §范围 白名单内的文件；既有 TEST_CASE 名与既有断言保持（只增/扩展，不删减既有覆盖）；
  `DUAL_BACKEND_TEST_PAIR` 新 pair 保持原名/字段语义并在两个后端真实执行；TB 新增能力默认值保持既有行为
  （`rsp_delay=2`、`stall_* = false`、reset 辅助默认清队列如旧）。
- **MUST NOT**：修改 protect surface（`include/cpu/**` 等）或缩窄既有覆盖；使用 `SKIP`/空测试/注释掉测试/
  临时调试日志；把不可达/未定义行为（如「trap 在 WB + 年轻 token 在 MEM」、「同拍双写合并」、未定义非法 LOAD
  `rd_we`、`tok_*` flush 读回 0）写成断言；为凑覆盖改生产代码语义或公开端口；把 core 测试转双后端；
  新建 guard 脚本 / capability / 新字段契约行；删除 `master_reverse_out`；重命名既有 TEST_CASE。
- **SHOULD**：同类变体合并为少量表驱动/循环 TEST_CASE（decoder/ALU/CSR/字节道/反压/阶段各 1–2 个）；
  关键 P1 判据配临时变异自证；缺陷修复仅按 §设计前置 12 门槛最小化；`tests/ch_cpu_tb.h` 只增测试侧能力与
  默认兼容的辅助方法。

## Impact

- **正向**：把 ADR-096/097/098 明文要求却未判别的 6 项 P1（反压保持、控制面 kill 域/同拍优先级、
  ExceptionUnit/SystemState 逐拍方程、CSR 计数器与 csrrc/立即数形式、JALR 手推、MemBridge 反压/单 outstanding）
  与 8 项 P2 边界/组件/编译负例变成可复跑 Catch2 判据；修正 3 处虚假覆盖（JALR 标题/空断言、CSR「6 指令」
  实为 5 条、MemBridge ready 恒 1 的反压空白）；若暴露真实缺陷可在同 change 按门槛最小修复并留回归。
- **改动面（预计）**：`tests/test_ch_cpu.cpp`（主要）· `tests/ch_cpu_tb.h` · `tests/test_ch_cpu_mem_bridge.cpp` ·
  `tests/compile_fail/ch_cpu_isa_missing_{trait,hook,system_state}.cpp` ×3 ·
  `tests/compile_fail/ch_cpu_positive_control.cpp` · `tests/CMakeLists.txt` · 根 `AGENTS.md` ·
  `include/ch-cpu/AGENTS.md` · change 文档。生产代码 `include/ch-cpu/**` 预期零 diff。
- **锚点**：`CTEST_TOTAL` lib **370 → 373**（+3 compile-fail）· `non-perf` **375 → 378** ·
  `^test_ch_cpu` ctest **19 → 22** · `DUAL_BACKEND_PARITY_PAIRS` **395 → 398**（+3 dual pair = +6 Catch2 case）；
  `DUAL_BACKEND_PARITY_TOTAL` 80 / `VERILATOR_E2E_TOTAL` 93 / `tests/test_*.cpp` 198 /
  `tests/chlib/test_*.cpp` 52 / `tests/jit/test_*.cpp` 3 / `EXAMPLES_TEST_SOURCES` / samples 45 /
  examples main 54 不变。
- **风险**：同拍 trap+branch 的排队窗口可能需按实际 TB 时序调慢响应参数（若不成立按 A2 停下报告，不伪造）；
  新增测试增加解释器运行时间（`test_ch_cpu` 现约 >2 min）需记录并确认未超 timeout；双后端新 pair 增加
  Verilator 时间（确认 <600s 余量）；若触发 `include/ch-cpu/**` 最小缺陷修复，须严格按 §设计前置 12 留证并
  重跑全部相关护栏；3 个新编译负例需同步锚点否则 `verify_test_counts.sh` 红。
- **验证结束判据**：A1–A17 全勾；`ctest -R '^test_ch_cpu'` 22 项 + `test_ch_cpu_mem_bridge` 双后端全绿；
  相关护栏全绿；保护面零 diff 且 `include/ch-cpu/**` 预期零 diff；本 improvement 已批准并登记
  `improvement-approved.md`，由 builder P0 生成 `openspec/changes/ch-cpu-test-gap-closure/`。
