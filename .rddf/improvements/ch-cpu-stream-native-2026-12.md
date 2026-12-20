---
name: ch-cpu-stream-native-2026-12
priority: P1
source: 用户 2026-12-19 二次裁决（方向反转）+ 已签批 ADR-096（Accepted）： `include/ch-cpu/**` 不得调用
  `include/cpu/**` 任何设计，重新基于 Stream 接口开发 RV32I 核逻辑；全链路 stream；核逻辑优先；单一最小示例 `examples/ch-riscv-mini`。
phase: phase-6
category: core-impl
type: feature
状态: "✅ **已完成并归档**（2026-12-20 归档） · 原记录：approved"
状态依据: planner 起草并批准 2026-12-19（ADR-096 Accepted 后立项 · metis 第 1 轮 gap 分析已逐条处置）；
  旧方向首期实现已按 ADR-096 作废，待 builder P0/实施清理并重写。
created_at: 2026-12-19
evidence: unmeasured
依赖: ADR-096, ADR-092, ADR-093, ADR-094, ADR-091, ADR-095, ADR-078
roadmap_ref:
  project_id: 层次化父侧落点收口 + mem 端口实参跨层支持 + RV32I ISA 缺口 + PortPolicy 三档分化
  phase: phase-6
---

# Improvement: stream-native CPU 族（`include/ch-cpu`）首期 — 独立 stream-native RV32I 微架构

**主题**: 通用可插拔互连（协议可插拔互连 + 自定义 NoC 接口协议）
- **关联 ADR**: `docs/adr/ADR-096-ch-cpu-stream-native-packet-channel.md`（**Accepted** · 2026-12-19）
- **审稿记录**: `.rddf/reviews/ADR-096-ch-cpu-stream-native-packet-channel.md`
- **metis 结论**（2026-12-19，第 1 轮，已逐条处置）：
  - **已并入本稿**：① Acceptance 改为「以 ADR-096 V1–V8 为唯一真相 + 本 change 增补判据」，补齐旧实现清理清单与锚点回退公式；
    ② 冻结面统一为 `include/{chlib,core,bundle,utils}/**` 且 `examples/riscv-mini/tests/riscv-tests/**` 只读复用；
    ③ `product-lines.md` 为 `gen_product_lines.py` 派生 ⇒ 不得手改，跨线资产依赖改经生成器数据源/另立手工 check 文件（互引）；
    ④ 端到端 CTest 判据具名化；⑤ `parse_test_case_names` 扫描面扩展列为同 change 必做；
    ⑥ 「无整文件复制旧核」改为人工 review 项（非机器护栏名下）；⑦ 官方套件分片目标名/覆盖守恒/TIMEOUT/`CTEST_TOTAL` 增量规则可判定化；
    ⑧ A3/A4/A5/A6/A8 补全 V1–V8 遗漏子项（含 `a_opcode/a_addr` 反压稳定、相邻访存无下降沿、`valid` 不依赖 `ready` 判据方法、
    禁止 `stream_*_pipe`/`stream_fifo` 负向检查、decoder `sys_trap_kind`、hazard 具体条件、CSR 仲裁用例、排除项名称与 `tohost` 观测点定义、
    tb main/无 TEST_CASE、`N>0` 非零失败、emit 三函数、exclusions 字段、单后端锚点不变断言）；⑨ 补实施顺序（核逻辑优先分阶段门）；
    ⑩ 旧残留点名全清单（含 `tests/test_ch_cpu.cpp`、`examples/ch-riscv-mini/src/`、旧 TB 的 `cpu/**` include、旧 AGENTS 契约表）。
  - **转 architect 裁决的 8 条架构口径**：已由 architect 2026-12-19 在 ADR-096 **§2.7 D7（R1–R8）** 全部裁决并回填
    （oracle REJECT→修订→APPROVE + critic APPROVE_WITH_CONDITIONS；见审稿记录 D7 段）⇒ 见本稿 §架构口径裁决（D7）与
    Acceptance 增补判据。

## 架构依据

- **ADR-096 D1**：`include/ch-cpu/**` = RV32I stream-native 微架构的**独立第二条权威**
  （与旧 `include/cpu/**` 并行）；**零 `#include` / 零链接符号依赖 `include/cpu/**`**
  （含传递闭包；禁整文件复制旧核实现；ISA 与 mem-map 常量允许在 `include/ch-cpu/` 自有头独立定义）。
- **ADR-096 D2**：对外总线面 = canonical **PacketChannel** 三通道（A / DW / R，各独立 `ch_stream`；
  payload 为 `PacketChannelPayload`，带强制 `dst`/`opcode`/`last`）；CPU profile 自有 opcode
  `kChCpuOp*` = 0/1/2（Get / PutFull / PutPartial，不复用 `fields.h` 的 `kOp*`）；表外 opcode
  闭集拒收（master 零事务 + `opcode_err`；slave 丢弃 + 观测口），不合成错误应答包。
- **ADR-096 D3/D4**：全链路 stream —— 5 个 stream stage（IF/ID/EX/MEM/WB）级间 `ch_stream`
  + 显式前端流/共享状态口/带外控制口；方案 A 精确按序 trap（ID 识别随 token 携带、最老未提交级
  MEM/WB 执行 entry；同拍 `trap > branch_flush > stall`；被 kill token 写使能清 0）；
  `valid` 不组合依赖 `ready`；级间缓冲用 ch-cpu 自有可 flush 1 深槽（禁 chlib pipe）；
  `rst_n` 纪律 + 每事务唯一 tag（tag 寄存器不随 `rst_n` 清零）+ 半笔写复位契约。
- **ADR-096 D5**：首期显式边界（单拍 / 单 outstanding / 无预取 / 无 forwarding / 无分支预测 /
  无 cache / 无中断 / `MRET` 延后 / 错误仅观测口 / 单后端 interpreter / emit smoke 不跑 lint）。
- **ADR-096 D6**：验证与登记（单元测试 · 官方 riscv-tests 40 个 + 手推 micro-programs ·
  最小示例轻量形态 · emit CLI 契约 · 两条新护栏 · 簿记与 spec delta）。
- **ADR-096 D7（§2.7 · R1–R8）**：8 条口径补全（adapter/端口分层 · `ch::ch_cpu` · 每腿 tag 初值 · 未对齐静默对齐 + `SW==4` · 错误单拍脉冲/本地消费 · early-DW 暂存槽 · 共享 RAM 仲裁 · CSR 9 寄存器/未实现/非法 funct3）；见本稿 §架构口径裁决。
- 约束文件：`include/interconnect/canonical/{packet_channel,fields}.h` · `include/chlib/stream.h`
  · `include/rtl_emit/cli.h` · `scripts/lib/interconnect_protocol_isolation.py`
  · `scripts/verify_no_duplicate_rv32i_headers.sh` · `examples/riscv-mini/tests/riscv-tests/PROVENANCE.md`
  · `.rddf/checks/runtime-budget-registry.tsv`。

## 范围

- **In Scope**：
  - `include/ch-cpu/**`：stream-native RV32I 5-stage 流水线 + 模块（`ChCpuDecoder` / `ChCpuAlu` /
    `ChCpuRegfile` / `ChCpuHazard` / `ChCpuCsr` / `ChCpuException` / `ChCpuPc` / load 车道与符号扩展 /
    store 对齐 / 自有 mem-map 常量）· `ChFetchUnit` / `ChDataUnit`（stream 版）·
    `ChCpuPorts` / `ChCpuAdapter`（按 D2 必改项 5 条修正）· `include/ch-cpu/AGENTS.md`（9 CSR 复位/WARL 表 +
    KNOWN LIMITATIONS 与 D5 同文）。
  - `tests/test_ch_cpu*.cpp`（单后端 `add_catch_test` · 手推期望 + 显式 PASS/FAIL）。
  - `examples/ch-riscv-mini`（设计头 `ch_riscv_mini_top.h` 直接在示例目录、**无 `src/`**；`tb_ch_riscv_mini.cpp` main 程序）。
  - 新护栏：`scripts/verify_ch_cpu_no_cpu_dep.sh`（带 `--self-test`）· `scripts/verify_examples_ch_cpu_emit.sh`（带 `--self-test`）；
    挂 `ci.yml` + `guard-reachability.md` 双向登记（根 `AGENTS.md` 护栏索引 61→63）。
  - `scripts/lib/interconnect_protocol_isolation.py`：R3 增「core 级 master 端口面（无 `proto/` 目录）」类别 + `--self-test`（不建空 `proto/ch_cpu/`）。
  - 登记：`tests/CMakeLists.txt`、`examples/CMakeLists.txt`、`examples/.non-product-lines`、
    `.rddf/checks/examples-rtl-sim-exclusions.tsv`、`.rddf/checks/interconnect-canonical-fields.md`、
    `.rddf/checks/interconnect-adapter-field-contracts.md`、`.rddf/checks/input-port-required-registry.md`、
    `.rddf/checks/runtime-budget-registry.tsv`、`.rddf/checks/address-map-sites.tsv`、根 `AGENTS.md`
    （锚点 + Test counts + 护栏索引）、`include/AGENTS.md`；`scripts/lib/interconnect_field_contracts.py::parse_test_case_names`
    扫描面扩展覆盖 `tests/test_ch_cpu*.cpp`（含 `--self-test`）；`product-lines.md` 为 `scripts/gen_product_lines.py`
    **派生物（不得手改）** ⇒ 跨线镜像资产依赖经生成器数据源登记（或另立手工 check 文件并互引）。
  - spec delta：`rv32i-canonical-home`（收窄「唯一权威」为旧产品线 + 新增 ch-cpu 独立条款；`## Purpose` 段
    按 `docs/developer_guide/openspec-specs-guide.md` 在**归档后**手工同步）。
- **Out of Scope**：
  - cache（i/d sync/async）· CLINT · `address_decoder`（MMIO 外设）· TCM · branch predictor 系列 ·
    中断（`mtip`/`meip` 源）· `MRET` · 多 outstanding · 突发 · 预取 · 顶层 A/DW/R 端口产品单元 ·
    双后端 parity · 与旧核的逐拍微架构等价 · forwarding · 分支预测。
  - 旧线零改动：`include/cpu/**` · `include/axi4/**` · `include/interconnect/**` · `src/**` ·
    `include/{chlib,core,bundle,utils}/**`（基线 `83380118`）；`examples/riscv-mini/tests/riscv-tests/**`
    为**只读复用**（镜像资产，不修改）。

## Why

- 用户 2026-12-19 二次裁决：原「只读复用 `include/cpu` 流水线 + 换总线面」被否（= 旧核套壳，不是独立产品线）；
  新线必须**独立**（零 `include/cpu` 依赖，基于 Stream 接口重写核逻辑），才能摆脱旧微架构历史包袱、
  独立演进与回归（`include/cpu` 出问题不影响它）。
- 旧 RV32I 产品线（`examples/riscv-mini`/`riscv-full`）总线面是旧 stream-bus / AXI / TCM，与通用互连层
  canonical PacketChannel（ADR-092 D2c）不通 ⇒ 新线原生说 canonical PacketChannel，与通用互连层同构。
- 首期聚焦**核逻辑**（正确性优先），性能非目标（无 forwarding / 无分支预测 / 无 cache / 无中断）。

## What Changes

- **清理旧方向残留**（ADR-096「实现先于 ADR 的裁定」；全清单点名）：
  - 删除 `examples/ch-riscv-full/`（目录 + `examples/.non-product-lines` 行 + `examples-rtl-sim-exclusions.tsv` 行 +
    `examples/CMakeLists.txt` 对应行）；全仓 `grep -rn "ch-riscv-full\|tb_ch_riscv_full"` 零命中（CMake / 登记表 / tsv）。
  - 删除 `examples/ch-riscv-mini/src/` 目录，设计头移到 `examples/ch-riscv-mini/ch_riscv_mini_top.h`；
    `examples/ch-riscv-mini/CMakeLists.txt` 不再引用 `src` 路径、注释不再写「复用 `Rv32iPipeline`」；
    `examples/ch-riscv-mini/tb_ch_riscv_mini.cpp` 去掉 `cpu/riscv/rv32i_asm_encode.h` 等 `cpu/**` include（改用 ch-cpu 自有常量）。
  - 重写/替换 `include/ch-cpu/{ch_data_unit,ch_fetch_unit}.h` 及旧 `include/ch-cpu/AGENTS.md` 的旧契约表
    （不得留旧版兼容壳/死头）；重写 `tests/test_ch_cpu.cpp`（不得把旧测试期望当新期望来源）。
  - 锚点回退公式：以基线 `83380118` 为基准 → 清理旧增量 → 按新目标实际值更新：
    `main()` 程序最终应为 **54**（基线 53 + 新 mini 1）；`CTEST_TOTAL` lib 先由 342 回到基线 **341** 再按新 target 数增加；
    `product-lines.md` 经 `gen_product_lines.py` 再生成（不得手改）；`VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` /
    `DUAL_BACKEND_PARITY_PAIRS` 不因本 change 改变（单后端偏差）。
- **新建/重写 `include/ch-cpu/**`**（ADR-096 D1–D4）：5 个 stream stage + 模块 + stream 版 `ChFetchUnit`/`ChDataUnit`
  + `ChCpuPorts`/`ChCpuAdapter`（D2 必改项 5 条）；`include/ch-cpu/AGENTS.md` 9 CSR 表（手推期望，禁抄仿真输出）+
  KNOWN LIMITATIONS 逐条同 D5。
- **测试**：`tests/test_ch_cpu*.cpp` 进 `tests/CMakeLists.txt`（lib 桶 · 单后端 `add_catch_test` · 无 `verilator_e2e` 标签）；
  端到端 CTest 判据：`stage/核 → ChCpuAdapter → canonical ch_stream → slave`（含反压）；
  官方 riscv-tests 40 个（复用 `examples/riscv-mini/tests/riscv-tests/images/` · 按实测拍数拆独立分片二进制
  `test_ch_cpu_official_g1..gN` · 40 个恰好各跑一次 · TIMEOUT/`kMaxCycles` 登记 `.tsv` · `CTEST_TOTAL` 增量 = 分片 target 数；
  双 TCM 地址布局：I `0x8000_0000` / D+tohost `0x8001_0000`）+ 手推 micro-programs。
- **示例**：`examples/ch-riscv-mini`（设计头无 `src/`；单一平坦 RAM slave 覆盖两区；`--emit-rtl --out` 走 `rtl_emit/cli.h`
  的 `strip_mode_flags` + `require_out_dir` + `run_emit_cli` 三件套）。
- **护栏**：新增 `scripts/verify_ch_cpu_no_cpu_dep.sh` + `scripts/verify_examples_ch_cpu_emit.sh`（均带 `--self-test`，
  `ci.yml` + `guard-reachability.md` 双向登记 · 根 `AGENTS.md` 护栏索引 61→63）；`interconnect_protocol_isolation.py` R3 增核心级 master 类别 + `--self-test`。
- **spec delta**：`openspec/changes/<name>/specs/rv32i-canonical-home/spec.md`（唯一权威收窄 + ch-cpu 条款）。
- **实施顺序（核逻辑优先的分阶段门；每阶段内部先跑局部 guard，避免最后一次性爆红）**：
  ① 清理旧方向残留 → ② 组件 + stream 契约单元测试 → ③ 流水线 + ISA micro-programs → ④ 官方套件分片与预算 →
  ⑤ 示例 / emit / 护栏 / 登记 / spec delta（同 change 最终全闭合）。

## 架构口径裁决（D7 · 已由 architect 回填 ADR-096 §2.7）

metis 提出的 8 条口径缺口已由 architect 在 **ADR-096 §2.7 D7（R1–R8）** 钉死（oracle 两轮 + critic APPROVE_WITH_CONDITIONS）：

| 原缺口 | D7 裁决（摘要 · 详见 ADR-096 §2.7） |
|---|---|
| adapter 放置 / 核端口形态 | **R1**：级间 `StagePayload`；Fetch/Data 外侧至 Core 边界 = `ch_stream<PacketChannelPayload>`；顶层封装 `ch_riscv_mini_top.h` = Core + 每腿 `ChCpuAdapter`（对外平铺标量 I/D 两腿 + `rst_n` + 观测口；slave 在示例 TB/父层） |
| namespace | **R2**：`ch::ch_cpu`（保留版 ports/adapter 也改名）；头文件禁 `using namespace` |
| `next_tag` 初值 | **R3**：每腿独立，上电初值 1；`tag = ((n-1) mod 2^IDW)+1`；`rst_n` 不清零 |
| 未对齐访存 / `ma_data` | **R4**：沿用旧线静默对齐（不 trap）；核/前端 `static_assert(SW==4)`、adapter 参数化；`ma_data` 继续排除；注记 `SH @ addr[1:0]=1` 沿旧线怪癖 |
| 错误观测口 | **R5**：寄存单拍脉冲 `& rst_n`；master 表外 opcode 本地消费（不等 R、丢配对 DW）；错误事务「完成、数据无效」：fetch 清 `req_addr` 可重发、load 清 `reg_write` 且照常退休计 `minstret`、store 视为完成；无 trap |
| DW/A 对称边界 | **R6**：slave 1 深 early-DW 暂存槽；异 tag A / 非写 A / `rst_n=0` 丢弃 + 单拍孤儿观测脉冲；复位清空 |
| 共享 RAM 并发 | **R7**：每拍至多接受一个 A（I 固定优先、D 反压）；写 DW 优先于新 A；R 按腿+接受顺序返回；逐拍判据 V3、功能并发 V5 |
| CSR 未实现 / 非法访问 | **R8**：9 CSR 地址/复位/WARL 逐项；未实现地址读 0 写忽略不 trap；只读写忽略；`OP_SYSTEM` `funct3=100` trap、`funct3=000` 按 imm 细分（ECALL 11 / EBREAK 3 / WFI NOP / MRET 冻结 / SRET·未定义 trap）；`mtval` trap entry 不改写（2 拍 mepc→mcause） |

## Acceptance

> **单一真相 = ADR-096 §5 的 V1–V8**（逐条可机判）。以下 A1–A8 与 V1–V8 一一对应，并列出本 change 的增补判据；
> 两者不一致时以 ADR-096 V1–V8 为准并须回修本稿。

- [ ] **A1 边界 / 零 `include/cpu` / 旧线零改动 / spec delta**（V1）：`include/ch-cpu/**` 含 D3 IN 清单模块；
  基线 `83380118` 下 `include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`src/**`、
  `include/{chlib,core,bundle,utils}/**` diff 为空；`examples/riscv-mini/tests/riscv-tests/**` 只读复用（零修改）；
  `scripts/verify_ch_cpu_no_cpu_dep.sh` 绿（剥注释正则锚定路径边界 + 豁免 `ch-cpu/` + 合法 TU 不误报正例；
  `.d` 闭包不含 `include/cpu/**`；`--self-test` + 双向登记）；**无整文件复制旧核 = 人工 review 记录**（不作机器护栏名下判据）；
  无 `interconnect/proto/` 适配器内容（`grep -rn 'include "interconnect/proto/' include/ch-cpu` 无命中）；
  spec delta 已落（`verify_openspec_delta.sh` 绿）；**归档后** `## Purpose` 手工同步（单列勾选，不混入归档前门禁）；
  旧方向残留清理全清单（见 What Changes：`examples/ch-riscv-full` 全仓 grep 零命中、`examples/ch-riscv-mini/src/` 已删、
  旧 TB 无 `cpu/**` include、旧 `tests/test_ch_cpu.cpp` 已重写、锚点回退按公式落地）。
- [ ] **A2 通道模型 / profile 与字段契约登记**（V2）：A/DW/R 三通道独立 `ch_stream` 且 payload 为 `PacketChannelPayload`
  （强制 `dst`/`opcode`/`last`）；CPU profile 字段行登记 `.rddf/checks/interconnect-canonical-fields.md`
  （含 DW/R 的 `opcode` 取值、`dst` 生成规则、`size` 常量、A 地址对齐要求、`R.mask`/`bad`/`status` 错误映射
  `DecErr`/`SlaveErr`/`Denied`）；适配器 tie/生成/拒收行登记 `.rddf/checks/interconnect-adapter-field-contracts.md`
  （绑定真实 TEST_CASE 名 + 改错必红变异；`bad = (status != Okay)`）；`verify_interconnect_field_contracts.sh` 绿；
  `parse_test_case_names` 扫描面覆盖 `tests/test_ch_cpu*.cpp`（+ `--self-test` 正反例）；
  `verify_interconnect_protocol_isolation.sh` 绿（R3 核心级 master 类别 + `--self-test`；无 `proto/ch_cpu` 目录）；
  opcode 为自有 `kChCpuOp*` 0/1/2（不引用 `fields.h` 的 `kOp*`）；适配器必改项 5 条逐项落；表外 opcode 两方向行为断言；
  模板参数编译负例 TU ×4（`SW` 非 2 幂 / `DW != 8*SW` / `IDW < 1` / 核与 `ChFetchUnit`/`ChDataUnit` 的 `SW != 4`）固定诊断 token + 正例对照；
  **端到端 CTest 判据**（D7 R1）：Core 内部 `ch_stream` → `ChCpuAdapter` → 顶层平铺标量端口 → TB slave（含反压）；
  另可 Core↔stream slave 直连组件级用例；`ch_riscv_mini_top.h` 对外平铺标量 I/D 两腿 + `rst_n` + 观测口（slave 在 TB/父层）。
- [ ] **A3 stream 契约与组件级判据**（V3）：握手 `valid && !ready` payload 全字段稳定 / 气泡 / 满拍不丢不重 / 反压保持 /
  **反压期间 `a_opcode`、`a_addr` 稳定**；**相邻访存无下降沿**（语义在 `include/ch-cpu/AGENTS.md` 定义）；反压链无组合环且 ready 单一驱动；
  **`valid` 不组合依赖 `ready` 的判据方法**（IR 拓扑或静态检查 + 用例）；级间缓冲为自有可 flush 1 深槽 +
  **禁止 `stream_*_pipe`/`stream_fifo` 的负向检查**；控制面真值表逐事件逐拍用例（kill 域 + `trap > branch_flush > stall` +
  被 kill token 写使能清 0 + 触发级不停摆 + trap 在 MEM（WB 空）与 trap 在 WB 两场景）；flush/redirect/trap 后 token 不复活；
  在途复位（旧 R 丢弃、`rst_n=0` 时 valid=0、**`next_tag` 每腿初值=1 且 `tag=((n-1) mod 2^IDW)+1`、不复位清零（D7 R3）**、多次复位回绕上界、半笔写复位用例、`rst_n=0` 与握手同拍不算事务）；
  **写通道对称边界（D7 R6：DW 先于 A 正常配对 + 孤儿 DW（异 tag A/非写 A/复位）丢弃 + 单拍观测脉冲）**；
  **错误观测口（D7 R5：寄存单拍脉冲 `& rst_n` 不 sticky；master 表外 opcode 本地消费不等 R；`fetch_err` 清 `req_addr` 可重发；`data_err` load 清 `reg_write` 且照常退休计 `minstret`、store 视为完成）**；
  **R1 结构判据：Core 顶端口面无 `ChCpuMasterPorts`/裸露标量 `a_*` 口（adapter 仅在封装层）**；
  **R2 判据：namespace `ch::ch_cpu`、头文件 grep 无 `using namespace` + 独立编译探针**；
  **R7 逐拍仲裁用例（N 拍 I+D 同 valid ⇒ `i_a_ready=1`、`d_a_ready=0`；N+1 拍 `d_a_ready=1`；R 按腿+接受顺序返回）**；
  任意地址（含 0）可发起取指；`len!=0` / `last!=1` 闭集拒收；读·写错误路径（`DecErr`/`Denied`/`r_bad`）；
  组件级：decoder（非法 4 态 + 优先级 + `sys_trap_kind`）/ ALU / regfile（x0 硬零 + WB→ID 写透）/ hazard
  （load-use / CSR RAW / 写透所需 stall 条件）/ CSR（**9 CSR 地址/复位/WARL 逐项（D7 R8）+ 单写口仲裁不静默丢更老写** + 未实现地址读 0/只读写忽略/不 trap）/
  exception（`mepc`/`mcause`/`mtvec` 配对 + **2 拍写序列 `mepc`→`mcause`、`mtval` 不改写**）/ PC（复位值与分支目标解析）；单 outstanding 同腿不发第二笔用例。
- [ ] **A4 ISA 语义验收**（V4）：官方 riscv-tests `rv32ui-p-*` 40 个全过（`tohost` 协议；**负向对照 `tohost=3` 如实失败**；
  排除项**按名称** = `fence_i` / `ma_data`（`ma_data` 理由 = D7 R4 新核沿用静默对齐语义）；复用既有镜像并按双 TCM 布局映射；
  按实测分片 + 预算登记 `.tsv`）；`tohost` 观测点 = 对 `0x8001_0000` 的 store 事件（地址 + 数据）；
  手推 micro-programs 覆盖：load-use / store→load 同址 / branch **taken 与 not-taken** + flush / `JAL`/`JALR` link /
  x0 恒零 / `LB`·`LBU`·`LH`·`LHU` 车道与符号扩展 / store 字节道 + lane（核内左移对齐 + `mask` 分流 `PutFull`/`PutPartial` +
  从端 RMW）/ CSR 6 指令（含相邻 CSR RAW、`mtvec`/`mepc` WARL）/ trap entry（`mepc`=指令自身 PC、`mcause` 配对、
  trap 指令不退休、含同拍 trap 与年轻 branch 优先级）/ 非法 4 态 / ECALL / EBREAK / FENCE / WFI / `MRET` 冻结（不 trap）/ `SRET`·未定义 `imm` trap /
  **未对齐访存（D7 R4 静默对齐；含 `SH @ addr[1:0]=1` 沿旧线怪癖与 `SB @ 四偏移` 判别性用例，期望按 R4 手推并登记）** /
  **CSR 未实现地址 · 只读写 · 非法 funct3（D7 R8）**；bus error 不进 ISA（仅观测口，D7 R5）；禁以双后端 parity 或与旧核逐拍等价当证据。
- [ ] **A5 示例 / 登记守恒**（V5）：`examples/ch-riscv-mini` 进 `CH_TRACKED_EXAMPLE_TARGETS` 且被
  `run_all_ported_tests.sh` 运行（C1 无 UNTRACKED）；`.non-product-lines` / `examples-rtl-sim-exclusions.tsv`
  （`reason` / `return_condition` 齐全）登记且 `verify_examples_rtl_sim_coverage.sh` 绿；`verify_example_test_wiring.sh` 绿；
  `examples/CMakeLists.txt` 头部计数注释同步；`tb_*.cpp` 是 main 程序（**禁止** `TEST_CASE` / `tests/` 子目录）；
  tb 输出 `RESULT: checks=N fails=0`（**N>0**、失败非零退出；断言 = 退休指令数不变量 + store 事件序列 + 终态内存读回；
  不用固定拍数期望）；示例 slave 无死寄存器；emit 走 `rtl_emit/cli.h` 的 `strip_mode_flags`+`require_out_dir`+`run_emit_cli`；
  emit smoke（`--emit-rtl --out <dir>` exit 0 且产物存在；缺 `--out` exit 2）；`verify_examples_ch_cpu_emit.sh` 存在 +
  `--self-test`（含上述两种投毒的自证）+ 双向登记；`runtime-budget-registry.tsv` 登记实测预算；
  `verify_no_duplicate_rv32i_headers.sh` 绿（C1b 由无 `src/` 规避）；设计头顶层暴露平铺标量 I/D 两腿 + `rst_n` + 观测口（slave 在示例 TB 装配，D7 R1）；
  **并发 I/D 流量的功能断言**（D7 R7，不写固定拍数；逐拍仲裁判据在 A3）。
- [ ] **A6 实例化点驱动完整 / 护栏登记**（V6）：新增 `ch_in` 全部实例化点显式驱动；每个 `ch_out` 无条件驱动；
  所有带状态组件 `rst_n` 登记 `input-port-required-registry.md`（带判别性用例指针）；`verify_input_port_required_registry.sh` /
  `verify_rst_n_wiring.sh` 绿；`stream_ready_ownership.py` 的 **R6 `SCAN_ROOTS` 与 R8b 两套面**显式结论 + 落地
  （纳入 R8b 须改发现器 + self-test；不纳入写明豁免理由；tests/examples 由 R6 自动覆盖）；
  `verify_no_duplicate_rv32i_headers.sh` 绿（**新头不与旧核/旧示例同名**）；地址常量登记 `address-map-sites.tsv`；
  字节写使能端口补写入放大登记。
- [ ] **A7 首期边界登记可见**（V7）：ch-cpu 测试为单后端 `add_catch_test`（**无** `add_dual_backend_test` / `verilator_e2e` 标签 ⇒
  L5 偏差可见；断言 `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` 不因本 change 改变）；
  `include/ch-cpu/AGENTS.md` KNOWN LIMITATIONS 与 D5 L1–L7 同文（含 L5 emit smoke 不跑 lint 残余风险）；
  9 CSR 复位/WARL 表手推 + 与测试逐条对应；D5 每条边界有对应负例测试或登记行（`len!=0`/`last!=1` 拒收、tag、`fetch_err`、
  无 forwarding stall、半笔写复位）。
- [ ] **A8 文档 / 簿记与护栏**（V8）：`tests/CMakeLists.txt` 登记；根 `AGENTS.md` 锚点（`CTEST_TOTAL` 等）与
  Test counts 快照同步 + 护栏索引 61→63（2 行新增）；ADR-096 元数据「关联 change / AC 映射」回填；
  `include/AGENTS.md` / `include/ch-cpu/AGENTS.md`（含地址布局 / 产物命令 / 边界指针）/ `examples/ch-riscv-mini/AGENTS.md`
  存在且互引；`verify_test_counts.sh` / `verify_docs_links.sh` / `verify_agents_size.sh` / `verify_product_lines.sh` /
  `verify_header_self_contained.sh` / `verify_port_naming.sh` / `verify_guard_reachability.sh` 绿。

## Capabilities

- **新增**：`ch-cpu-stream-native` —— stream-native RV32I 微架构首期契约（D1–D6 / V1–V8：
  零 `include/cpu` 硬口径 · canonical PacketChannel 三通道 profile · 全链路 stream 握手/反压/控制面真值表 ·
  复位与陈旧响应/半笔写契约 · 首期能力上限与显式非承诺）。
- **MODIFIED**：`rv32i-canonical-home` —— 把「RV32I 微架构唯一权威在 `include/cpu/`」收窄为**旧产品线权威**
  + 新增 `include/ch-cpu/**` 独立 stream-native 权威条款（走 change spec delta，不直接改主 spec；
  `## Purpose` 归档后手工同步）。

## Impact

- **新增面集中于 `include/ch-cpu/**` + `tests/test_ch_cpu*.cpp` + `examples/ch-riscv-mini/`** ⇒ 可整体回滚
  （回滚路径见 ADR-096 §4）。
- **旧线零改动**：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`src/**`、
  `include/{chlib,core,bundle,utils}/**`（基线 `83380118`）；`examples/riscv-mini/tests/riscv-tests/**` 只读复用。
- **共享面改动**（受控）：`scripts/lib/interconnect_protocol_isolation.py`（R3 新类别 + self-test）、
  `scripts/lib/interconnect_field_contracts.py`（`parse_test_case_names` 扫描面扩展 `tests/test_ch_cpu*.cpp` + self-test）、
  `.github/workflows/ci.yml`、`.rddf/checks/guard-reachability.md`（2 条新护栏）、根 `AGENTS.md` 锚点/计数、
  `tests/CMakeLists.txt`、`examples/CMakeLists.txt` 及若干 `.rddf/checks/*` 登记行。
- **风险**：双微架构并存（语义漂移 ⇒ 官方 riscv-tests + 手推 micro-programs 缓解）；性能明显低于旧线（非目标）；
  单后端 + emit smoke 不跑 Verilator lint（残余风险已登记）；官方套件分片与预算登记维护成本。
- **依赖**：ADR-096（Accepted）为唯一设计权威；ADR-092/093/094/091/095/078 为既有契约约束。
