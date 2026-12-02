---
name: rv32i-full-fetch-bus-2026-11
priority: P1
phase: phase-6
category: cpu
type: feature
状态: implemented
进度: '**b1 已实施并归档**（2026-12-01 · change `rv32i-full-fetch-bus-2026-11` ⇒
  `openspec/changes/archive/2026-12-01-rv32i-full-fetch-bus-2026-11` · 验收 PASS 轮次 1/3）；
  **b2 已实施并归档**（2026-12-01 · change `rv32i-full-soc-assembly-2026-12` ⇒
  `openspec/changes/archive/2026-12-01-rv32i-full-soc-assembly-2026-12` · 验收 PASS 轮次 1/3
  ⇒ 核装配 + 两级顶层 + RTL 产物面 + per-line 护栏化 + D-4′ 的 2:1 串行 mux 全部落地）'
主题: 已知功能缺口清零
依赖: ADR-079 · ADR-078 · ADR-046 · ADR-048 · ADR-070 · ADR-077 · ADR-069 · rv32i-i-l1-ready-semantics-correction-2026-11（X-1）
来源: ADR-078 的 S4c-1 批 + 归档 change 2026-11-29-rv32i-i-l1-axi-full-2026-11 的 design.md
  §6「S4c-1b 接手」+ §4 F5
生成时间: 2026-11-29
evidence: test:tests/test_full_fetch_backpressure.cpp
evidence_2: test:tests/test_full_fetch_golden.cpp
evidence_3: probe:scripts/verify_full_fetch_isolation.sh
roadmap_ref:
  project_id: 已知功能缺口清零
  phase: phase-6
last_feedback_id: feedback-20261129-001
残余: ① b1 的实现口径偏差（ADR-079 D1② 的「inline」字面 vs capability 的 8-module 面）
  已登记在验收报告 §3，待 architect 决定是否补 ADR addendum；
  ② b2 的 4 条口径偏差已登记在 `.rddf/reviews/rv32i-full-soc-assembly-2026-12-verify.md` §4
  （AC5 的「按 marker 分组」与 ADR-078 D8/N1 不符 ⇒ 按 ADR-078 执行；AC-S4c1b-6 的
  「引出 11 根」字面 ⇒ 按 ADR-084 D1 = B 走共口；AC-S4c1b-8 的「产物字节级等式」
  按 AC 自身豁免未做 ⇒ 仓内无基线 ⇒ 恒绿 ⇒ 零判别力；AC-S4c1b-10 的期望值初稿订正）
  ⇒ ⇒ 均**未改 ADR / capability** ⇒ 交 architect 裁决；
  ③ **full 线的取指周期性停顿**（每条 I-L1 line 一次 miss ⇒ 顺序取指下该 I-L1 不命中）
  ⇒ 属 b1 / S4c-1a 的 I-L1 容量 / 相联度设计的**性能**后果（非缺陷）⇒ 如实登记，
  改设计归独立 work item；
  ④ **DMA boot 闭环**（C-B4）**已于 2026-12-02 落地并归档**
  （`openspec/changes/archive/2026-12-02-rv32i-full-dma-boot-2026-12` · 判据
  `examples/riscv-full-soc/tests/test_dma_boot.cpp`）⇒ ⇒ **本 improvement 的残余只剩**
  **full 互连 + L2/DRAM**（C-B5 / ADR-078 D8 的 S4c-3 · 未做 · 属另一个 improvement 的范围）
last_feedback_at: '2026-11-29T03:23:32+00:00'
feedback_status: noted
---

# Improvement: RV32I **full 线取指总线化**（S4c-1b · 取指接口 fork + 核的 AXI4-full 取指主口）

**主题**: 已知功能缺口清零

> **批次**（用户 2026-11-29 裁决 D-2 = 拆两批）：
> **b1** = 取指 fork + 握手契约 + 逐拍 golden + 共享件零 diff 护栏（+ X-1 口径订正作为**硬前置**）；
> **b2** = 核装配 + 两级顶层 + 产物面 + per-line 护栏化（其前置 = D-4′ 共口裁决）。

---

## 架构依据

**权威 = ADR-079（`docs/adr/ADR-079-full-line-fetch-bus-and-stall-semantics.md` · Accepted 2026-11-29）**。
本节只列**本项实施要用到的事实**；推导见 ADR 正文，**不在此复述**。

### 1.1 实测事实（可复算）

| # | 事实 | 证据 |
|---|---|---|
| ① | **mini 取指零反压**：`instr_ready` 接 `InstrTCM.ready`（**恒 true**）⇒ 取指无「等待」语义 | `examples/riscv-mini/src/rv32i_core_top.h:208-209` · `include/cpu/pipeline/rv32i_tcm.h:73` |
| ② | **共享 pipeline 顶层硬编码取指组件**：`ch_layer<IfStage>{"if_stage","IfStage"}` ⇒ ⇒ 换不动 ⇒ 想换取指组件**必须 fork 顶层**（真正的约束 = mini 产物的 **module 集 / 端口表 MUST 不变**，不是「模块类型名是契约」）| `include/cpu/pipeline/rv32i_pipeline.h:154` · ADR-077 D2 · ADR-079 事实② |
| ③ | **共享 `IfStage` 在 `instr_ready=0` 时是「丢弃」不是「停顿」**：`instr_ready` 只出现在 2 处（skid 填充门控 `:315` · `if_id_valid_reg` 取值 `:385`），`pc_update_en` / `if_id_update_en` **都不含**它 ⇒ ⇒ 拉低它 ⇒ **PC 继续前进 + 指令被丢** | `include/cpu/pipeline/stages/if_stage.h:57,184-190,264-274,315,385` |
| ④ | **I-L1 的 `ready` = 「数据此刻可用」**（`ready` 与 `data` **同拍**）⇒ 请求拍 T ⇒ 数据在 **T+1**（hit）/ **T+N**（miss，N ≥ 5）⇒ ⇒ **取指侧不需要额外的对齐寄存器** | `include/cpu/cache/i_cache_sync.h:275,284,288` |
| ⑤ | **`miss` 不被 `req` 门控**（`miss = !hit`，`hit` 来自每拍都发起的 `sread`）⇒ 自由运行、**不携带请求信息** ⇒ 推进判据**只能**是 `ready` | `include/cpu/cache/i_cache_sync.h:153-163,285` |
| ⑥ | **`req` MUST 在整个 outstanding 期间保持高**（`ar_valid = miss & req & …`）⇒ 撤 `req` ⇒ AR 被静默撤回（零报错）| `include/cpu/cache/i_cache_sync.h:205,213` |
| ⑦ | **`fill_done_r` 吞掉下一次 miss 的 AR 一拍** ⇒ 第二次及以后的 miss 拍数 **≠** 第一次 | `include/cpu/cache/i_cache_sync.h:213`（注释自陈）|
| ⑧ | **D 侧已有同型协议层范式**：`DCacheSync → AXI4 full → TcmAxiSlave → DataTCM`（核内实例化 + `ar_id` tie 0）⇒ full 线取指可沿用（零新协议）；⚠️ **协议层同型 ≠ `ready` 语义层同型**（D-L1 组合 `ready` / I-L1 寄存器 `ready`）| `examples/riscv-mini/src/rv32i_core_top.h:186,312-318` |
| ⑨ | **ADR-048 的三条前提依赖「imem = 1 拍 `sread`」**（skid 深度 1 · `primed` · `fetch_pc_reg` 单拍对齐）⇒ 变延迟下逐条失效 ⇒ 替换见 ADR-079 D3（skid 深度仍 1 · `primed` 保留 · 对齐靠 PC 冻结）| `include/cpu/pipeline/stages/if_stage.h:252,280-298,358-399` · ADR-048 §1.3.3 / §8 |
| ⑩ | **`TcmAxiSlave` 读写互斥**（`ar_ready <<= !r_active & !aw_valid`）⇒ ⇒ 取指 miss 延迟**无上界** ⇒ 「停顿拍数手推可对账」只在**无并发写**场景成立 | `include/axi4/tcm_axi_slave.h:44-88,113` |
| ⑪ | ⚠️ **IP 级 `examples/riscv-full/` 零构建接线**（无 `CMakeLists.txt`；只有 `README.md` + `.rddf-line.yaml`）⇒ 在那里新建的头 = 零护栏覆盖的死代码面（⇒ b2 的 AC）| `examples/CMakeLists.txt:125-133` |
| ⑫ | **护栏扫描面不含 full 线**：C1/C4 只扫 `include/cpu/**` × `examples/riscv-mini/src/**` ⇒ 「basename 独立」在 full 线侧**无机械判据** | `scripts/verify_no_duplicate_rv32i_headers.sh:129-130` |
| ⑬ | ⚠️ **X-1**：`ready` 语义**五处不一致**（实现 = 事实④；capability `rv32i-i-l1-timing` Req 3 / 归档 `design.md` §5.2 / ADR-078 §7.1 / `i_cache_sync.h:37-41,80` 头注释 / `include/cpu/AGENTS.md` KEY FILES 行 都与实现相反）⇒ ⇒ **以实现为准** ⇒ **b1 的硬前置** | `openspec/specs/rv32i-i-l1-timing/spec.md:63-81` · `docs/adr/ADR-078-…md:272-273` · `include/cpu/cache/i_cache_sync.h:37-41,80` |
| ⑭ | ⏳ **待实测（b1 的 P0 任务）**：`hit` 判定用的 `tag`/`valid` 来自**上一拍** `sread` ⇒ **地址刚变更那拍必判 miss** ⇒ 跨 line 边界必发一次 AR（即使已缓存）⇒ **实测前不得写成期望值**（探针：每拍变更 `addr`，记录 `hit`/`miss`/`ar_valid`/`ar_addr` 序列）| `include/cpu/cache/i_cache_sync.h:142-163,284-288` |
| ⑮ | **ADR-046 D1/D2**：「**可复用的** RV32I 微架构组件 MUST 位于 `include/cpu/` 之下」+ D2 表「流水线数据通路组件 → `include/cpu/pipeline/`」⇒ ⇒ pipeline 顶层 fork 落库层才是合规选项 | `docs/adr/ADR-046-rv32i-canonical-home.md:144-167` |
| ⑯ | **产品线护栏的 per-line 到期义务在 S4c-1**：`product_line_scope.tsv` 行数 MUST == 14（12 sh + 2 py）+ 两行 `grouped_when` 明写 S4c-1 ⇒ **b2 承接** | `scripts/product_line_scope.tsv:3,19-20` |

### 1.2 裁决已落盘（**不再是待裁决项**）

| 原编号 | 问题 | 裁决 | 落点 |
|---|---|---|---|
| D-1 | fork 落点 + 停顿语义 + ADR-048 重推导 | ✅ **库层 `include/cpu/pipeline/`** · 局部 `fetch_stall` 三态 · 两相协议 · skid 深度仍 1 / `primed` 保留 / 对齐靠 PC 冻结 | ADR-079 **D1 / D2 / D2′ / D3** |
| D-2 | S4c-1b 是否再拆 | ✅ **拆两批**（b1 / b2 · 本文档按此组织）| 用户 2026-11-29 裁决 |
| D-3 | capability 归属 | ✅ **新建** `rv32i-full-fetch-timing`（组件级 capability 不扩张）+ `rv32i-i-l1-timing` 适用对象收窄为 full 线 + `cpu-cache-subsystem` 的地址稳定性 Requirement 改为「**outstanding 期间**」 | ADR-079 **D4** |
| D-4 | 取指的下级从设备 | ✅ **核内实例化 `TcmAxiSlave`**（对齐 D 侧先例 · 零新协议）| ADR-079 **D5** |
| D-5 | 逐线 scope 标注 | ✅ 排在 capability 落库**之后**（顺序依赖：否则把未定语义写成权威）| 本文 AC-4 / AC-12 |

### 1.3 仍未决（**不属 ADR 决策面** · 各自有归属）

| 项 | 内容 | 归属 / 时点 |
|---|---|---|
| **D-6** | fork **实现方式**：复制 pipeline 顶层（≈1.2k 行）vs 模板参数化 ⇒ **不改变 D1 落点** | **b1 的 P0 实测**（探针：模板参数化是否保持 mini 产物逐字节不变 ⇒ 二选一）|
| **S6**（= 事实⑭） | `hit` 滞后一拍 ⇒ 跨 line 边界必多一次 AR ⇒ I-L1 hit 路径在流式取指下可能不可达 | **b1 的 P0 实测**（实测前 AC 只列「待确认形态」，**禁**写期望值）|
| **D-4′** | fetch / DMA **是否共从口** ⇒ 决定 I-L1 是否需 ID（端口面 11 → 13）⇒ 决定 ADR-078 §7.1 是否需要 dated 订正 + D11 是否须复议 | **b2 的前置用户裁决**（ADR-079 **AC-12**）|
| **X-1** | `ready` 口径五处订正 | 独立缺陷单 = `rv32i-i-l1-ready-semantics-correction-2026-11`（**b1 的硬前置**）|

---

## 范围

### ✅ b1（取指 fork + 契约 + 判据）—— **已实施并归档 2026-12-01**

落地摘要：`stages/full_if_stage.h`（`FullIfStage` · 5 站点 + 排空独立 + `ready_d1`/`stall_d1`）·
`rv32i_full_pipeline.h`（`Rv32iFullPipeline` · 7 个 `ch_layer` 逐字保留）·
`tests/test_full_fetch_smoke.cpp`（5 用例）· `tests/test_full_fetch_backpressure.cpp`（4 pair / 8 用例）·
`tests/test_full_fetch_golden.cpp`（5 pair / 10 用例）· `scripts/verify_full_fetch_isolation.sh`（R1–R3 + 三投毒）。
验收报告 = `.rddf/reviews/rv32i-full-fetch-bus-2026-11-verify.md`。


1. **X-1 口径订正**（前置 · 独立 change）：五处同批订正 `ready` 口径（详见 `rv32i-i-l1-ready-semantics-correction-2026-11`）。
2. **取指 fork 落地**：full 线专属取指组件 + full 线 pipeline 顶层变体，**落库层 `include/cpu/pipeline/`**（D1），**共享件 `src-diff == 0`**。
3. **取指握手契约成文**：把 ADR-079 的 D2 / D2′ / D3 落成 change 的 `design.md`（含三态表、排空路径 `valid` 规则、推进判据、`req` 保持条件）⇒ ⇒ **契约先于实现**（否则 AC-4 不可判）。
4. **逐拍 golden（手推）**：派生自 X-1 订正后的拍序表 + 本项的握手契约；覆盖「连续两次不同 line 的 miss」「`ar_ready` 延迟 3 拍」「连续 3 个不同地址」「无并发写声明」+ 跨 line 边界的**待确认形态**。
5. **共享件零 diff 护栏**：`portset-eq`（基线 = **mini 层次化产物里的 `module IfStage` 端口表**，**不得**同批新写快照）+ `--self-test` 投毒。
6. **b1 的 2 个 P0 实测**：D-6（fork 实现方式）· S6（`hit` 滞后一拍）。

### ✅ b2（核装配 + 两级顶层 + 产物面 + per-line 护栏化）

7. **full 线核装配**：核内实例化 `ICacheSync` + `TcmAxiSlave`（D5）⇒ 核顶层引出 **11 根 AXI4-full 读通道**（只读 · `ar_id` tie 0）。
8. **两级顶层接线**：`examples/riscv-full/src/<full 核顶层>.h`（basename 与 mini **全不相同**）+ `examples/riscv-full-soc/` 接线。
9. **full 线进入构建面**：新建 `examples/riscv-full/CMakeLists.txt` + `examples/CMakeLists.txt` 增 `add_subdirectory(riscv-full)`。
10. **per-line 护栏化**：`verify_no_duplicate_rv32i_headers` 的 C1/C4/C6 扫描面按 marker 分组 · `verify_riscv_soc_core_ports` 加 `--line` + per-line 端口表 · `product_line_scope.tsv` 行数 14 → 15 + 两行 `grouped_when=S4c-1` 结清。
11. **产物面与登记**：full 线 `--emit-rtl` + 独立 Verilog TB + `examples-rtl-sim-targets.tsv` / `exclusions.tsv` 增删 + 锚点重算（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES`）。
12. **D-4′ 共口裁决**（b2 前置）：用户裁决 + 影响面清单 + 修订工具（§7.1 **dated 订正** / D11 **取代流程**）。

### ❌ Out of Scope

- **DMA boot 闭环**（S4c-2）· **full 互连 + L2/DRAM**（S4c-3）。
- **mini 线的任何行为改动**（共享 `IfStage` / 共享 pipeline 顶层 / mini 核顶层 `src-diff == 0`）。
- 取指的**写**通道 · I-L1 的 ID 通道（ADR-078 §7.1 已裁「无 ID」；⚠️ 若 D-4′ 裁共口则反转）。
- **`IfStage` 的模板化重构**（ADR-078 D14 已裁）· **ADR-048 的 skid 结构改动**（ADR-079 D3：结构不变）。
- **产物字节级 golden 基线**（仓内无基线 ⇒ 同一次构建比两次 ⇒ 恒绿 ⇒ 零判别力）⇒ **如实登记为未覆盖**。

---

## Why

full 线（S4c-1b → S4c-2 → S4c-3）要「总线化取指 + DMA 装载」，但取指侧现在**没有任何总线化地基**：

- mini 的取指是「IF → TCM 直连」、**零反压**（事实①）⇒ full 线接 I-L1（miss 要 4 beat burst）时，**停顿语义无处安放** ⇒ 不改取指接口，full 核在 miss 期间会**读到错误指令**或**跑飞**。
- I-L1 已在 S4c-1a 具备 **AXI4-full 读通道 11 根**（事实④）⇒ **协议侧已就绪**，缺的是「**谁**驱动它 / **谁**在 miss 时拉反压 / **谁**把 AR/R 引到核外」。
- ADR-078 D14 已把机制裁死（**fork** 独立取指变体 · 共享 `IfStage` 一字不改），ADR-079 又把**落点 / 停顿语义 / ADR-048 重推导 / 契约载体 / 参考拓扑**五项裁完 ⇒ ⇒ 本项**不是**设计决策批次，而是**把已裁决策落地**的批次。

⇒ ⇒ 真正的 KPI **不是**「full 线有取指总线」，而是「**第二条产品线可独立演进的证明**」⇒ ⇒ 「零影响 mini 线」MUST 落成**产物级等式**（`portset-eq` + 层次化端口表 + ctest + R1–R8），而不是「文件没被编辑」。

---

## What Changes

### b1

| 组 | 文件 / 对象 | 动作 | 关联 AC |
|---|---|---|---|
| 取指实现 | `include/cpu/pipeline/stages/<full 取指变体>.h` | **新增**（C++ 类名 MUST 与 `IfStage` 不同 ⇒ ODR）| AC-2 / AC-3 |
| | `include/cpu/pipeline/<full pipeline 变体>.h` | **新增**（keep 7 个 `ch_layer` 成员 + 同一批类型名；新增取指组件 **MUST inline**）| AC-3 / AC-9 |
| 契约 | change 的 `design.md`（三态表 + 排空路径 `valid` + 推进判据 + `req` 保持）| **写死** | AC-4 / AC-5 |
| 判据 | `examples/riscv-full/tests/*.cpp`（b1 的取指 DUT 级用例）| **新增** | AC-4 / AC-5 |
| 护栏 | `scripts/verify_full_fetch_isolation.sh` | **新建**（`portset-eq` + `--self-test`）| AC-1 / AC-2 |
| 登记 | `.rddf/checks/example-only-headers.tsv` + `scripts/verify_example_only_headers.sh:42` 的 `EXPECTED` | **改**（+1 笔 · 39 → 40）| AC-2 |
| 登记 | `scripts/product_line_scope.tsv` | **改**（+1 行 ⇒ 15 行 = 13 sh + 2 py · **b1 新建护栏即同批登记**，否则登记面与真相不一致）| AC-S4c1b-11（b1 部分）|
| | `.rddf/checks/guard-reachability.md` + `.github/workflows/ci.yml` | **改**（双向 1:1）| AC-11 |
| 口径 | X-1 五处（capability / 归档 dated 段 / ADR-078 dated 段 / 头注释 / AGENTS 行）| **改**（前置 change）| AC-12 |

### b2

| 组 | 文件 / 对象 | 动作 | 关联 AC |
|---|---|---|---|
| 核 | `examples/riscv-full/src/<full 核顶层>.h` | **新增**（`ICacheSync` + `TcmAxiSlave` 核内实例化 · 11 根 full 读通道）| AC-6 / AC-8 |
| | `examples/riscv-full-soc/src/rv32i_full_soc_top.h` | **改**（接核 + 取指总线 + 常量 `kFullSocTopPorts`）| AC-8 |
| 构建 | `examples/riscv-full/CMakeLists.txt` · `examples/CMakeLists.txt` | **新建 / 改** | AC-10 |
| | `examples/riscv-full-soc/CMakeLists.txt` | **改**（include dir + `--emit-rtl`）| AC-9 |
| 护栏 | `scripts/verify_no_duplicate_rv32i_headers.sh` · `scripts/verify_riscv_soc_core_ports.sh` | **改**（扫描面按 marker 分组 / `--line` + per-line 端口表）| AC-11 |
| 登记 | `examples-rtl-sim-targets.tsv` / `examples-rtl-sim-exclusions.tsv` / `examples-rtl-expectations.md` / `public-api-surface.md` | **改**（**期望值单一真相源**：测试引用而非内联复写）| AC-9 / AC-11 |
| 文档 | 根 `AGENTS.md` + `include/cpu/AGENTS.md` | **改**（逐线 scope 标注 · 自述行数计数）| AC-12 |
| openspec | `openspec/changes/<change>/specs/**` | **走 delta**（新建 `rv32i-full-fetch-timing` · 修 `rv32i-i-l1-timing` 适用对象 · 改 `cpu-cache-subsystem` 地址稳定性）| AC-8 |

---

> ✅ **2026-12-01 · 两段（b1 + b2）全部实施并归档** ⇒ ⇒ 上列 AC-S4c1b-1..15 **逐条勾选**。
>
> ⚠️ **三条口径注记**（**判据的「意图」已满足**，但与**字面**有差异 ⇒ ⇒ 如实登记，**未改判据本身**）：
>
> | AC | 字面 | 实际 | 依据 |
> |---|---|---|---|
> | **6** | 核顶层**引出** 11 根只读通道 | 11 根通道**接进**共口 mux 的 m0 侧（**不引出成核端口**） | ADR-084 **D1 = B（共口 + 单事务串行 mux）** ⇒ ⇒ 引出则 SoC 级须驱动 ⇒ 而 SoC 级无 DMA ⇒ 未驱动输入读到未定义值 ⇒ ⇒ 零死端口优先（`design.md` §3b ②） |
> | **8** | 产物**字节级**等式 | **未做**（按 AC 自身的豁免） | 仓内无基线 ⇒ 同一次构建比两次 ⇒ **恒绿 ⇒ 零判别力** ⇒ ⇒ 如实登记为未覆盖；其余三项（mini 端口表逐字相等 · mini 层次化 R1–R8 · 全量 ctest）**已做** |
> | **10** | 「full 在 miss 期间 `if_id_valid=0` 且 **PC 冻结** · mini 恒 1」 | 分叉**已可观测**（`test_full_line_fetch_divergence` 4 用例 / 88 断言）⇒ mini **恒 1** ✓ · full 停顿 ✓；**「PC 冻结」在 IF-stage 级**由 b1 的 `test_full_fetch_backpressure` A4-1 判（`dbg_id_pc` 是 **ID 级**的 PC ⇒ 顶层判据判不了它） | 两级判据分工（顶层判「分叉」· stage 级判「冻结」） |

## Acceptance

> 编号前缀 `AC-S4c1b-N`（免与 ADR-078 撞号）。**b1 / b2 的归属写在行尾**。
> ⚠️ **期望值 MUST 手推**；⚠️ 每条变异 MUST 先确认编译通过、还原后 MUST **全量重建**再跑 ctest。

### b1

- [x] **AC-S4c1b-1 共享件零 diff（源码）**：共享 `IfStage` / 共享 pipeline 顶层的 `git diff` 为空 ⇒ 载体 = 共享件的既有组件测试**零 diff 且全绿**（`tests/test_rv32i_pipeline_behavior.cpp`）· **b1**
- [x] **AC-S4c1b-2 共享件端口集合等式（`portset-eq`）**：新护栏解析 **mini 层次化产物里的 `module IfStage` 端口表**为基线（**不得**同批新写快照 ⇒ 否则出生即绿）⇒ 判「集合相等」+ `--self-test` 投毒（改端口集合 ⇒ 必红）· **b1**
- [x] **AC-S4c1b-3 fork 差异白名单**：full 线 pipeline 顶层 与 共享顶层的差异**仅限白名单 hunk**（四要素：锚定标记 + 期望条数 + 理由 + 失效条件）⇒ 基线 = 共享件当前内容 ⇒ 投毒「共享件加一行白名单类改动而 fork 未同步 ⇒ 必红」· **b1**
- [x] **AC-S4c1b-4 取指真反压（三态）**：miss 期间 `fetch_stall` ⇒ **PC 冻结 + IF/ID 不装 + skid 不填**；`fetch_stall & hazard_stall` 同拍 ⇒ `valid` **保持**（不丢指令）；**排空拍**（`skid_valid` ∧ 排空）⇒ IF/ID 装 `skid_instr`/`skid_pc` 且 **`valid` 置 1**（**不取** `instr_ready`）· **b1**
- [x] **AC-S4c1b-5 逐拍 golden（手推）**：期望值由 **X-1 订正后的拍序表 + 本项握手契约**派生（周期 / `ar_valid` / `ar_addr` / 4 beat / `ready` / `miss` / `if_id_valid` / `pc` / 退休数）⇒ **禁从实现反推** ⇒ MUST 覆盖 ① 连续两次不同 line 的 miss（拍数差异 · 事实⑦）② `ar_ready` 延迟 3 拍（`ar_valid` 连续保持）③ 连续 3 个不同地址（`ar_addr` 序列 == PC 序列）④ 场景显式声明「**无并发写**」（事实⑩）⑤ 跨 line 边界的「多一次 AR + 停顿」⇒ **S6 实测前只作「待确认形态」列出，禁写期望值** · **b1**
- [x] **AC-S4c1b-6 核的 AXI4-full 取指主口**：核顶层引出 **11 根**只读通道（`ar_*` 6 + `r_*` 5）⇒ 与 I-L1 端口面逐字对齐（`ar_len=3` / `ar_size=2` / `ar_burst=INCR`）⇒ `ar_id` 显式 tie 0 · **b2**
- [x] **AC-S4c1b-7 新增输入端口全驱动**：full 核的 5 根 AXI 输入（`ar_ready` + `r_data`/`r_resp`/`r_last`/`r_valid`）在 SoC 顶层**全部显式接线或显式 tie**，且 tie 的后果写明（读通道 tie 0 ⇒ fill 永不完成 ⇒ 取指停死）⇒ `scripts/verify_input_port_additions.sh` 跑一次并留痕 · **b2**
- [x] **AC-S4c1b-8 mini 线零回归（产物级等式）**：mini 端口表逐字相等（`verify_riscv_soc_core_ports` V1/V2）+ mini 层次化 **R1–R8 全绿** + 全量 `ctest` 全绿 ⇒ ⚠️ 产物**字节级**等式本批**不做** ⇒ 如实登记为「未覆盖」· **b2**
- [x] **AC-S4c1b-9 双后端 + 期望值单一真相源**：取指链在 interpreter 与 Verilator **逐拍相等**，期望值落 `.rddf/checks/examples-rtl-expectations.md` 的 full 线小节（测试引用而非内联复写）⇒ **落地项同批做**：`--emit-rtl` + 独立 Verilog TB + 两个 tsv 增删 + 锚点重算 ⇒ ⚠️ 若本批不做双后端 ⇒ 本条**降级**为「解释器侧 golden（AC-S4c1b-5）」+ 双后端归位条件登记到下一批（**不得**写成不可执行的 AC）· **b2**
- [x] **AC-S4c1b-10 两线行为分叉可观测**：同一固件在 mini / full 两线的取指**停顿拍数不同**（full 在 miss 期间 `if_id_valid=0` 且 PC 冻结 · mini 恒 1）⇒ 差异**手推**且可观测 · **b2**
- [x] **AC-S4c1b-11 护栏可达性 + 产品线登记完备**：新护栏在 `guard-reachability.md` 与 `ci.yml` **双向 1:1**（`verify_guard_reachability.sh` 绿）+ `verify_product_lines.sh` C1/C2/C3 绿 + `product_line_scope.tsv` 两行 `grouped_when=S4c-1` 结清（**行数 14 → 15 由 b1 新建护栏时同批完成** ⇒ 见 §What Changes b1）· **b2**
- [x] **AC-S4c1b-12 capability 落库 + 逐线标注（**顺序依赖**）**：① 新建 `rv32i-full-fetch-timing`（流水线侧取指契约 + **已知边界**「从设备读写互斥 ⇒ miss 延迟无上界」）② `rv32i-i-l1-timing` 适用对象收窄为 full 线 ③ `cpu-cache-subsystem` 的地址稳定性 Requirement 改为「**outstanding 期间**」④ 根 / 库层 `AGENTS.md` 的 imem-`sread` 红线与停顿矩阵标注「mini 线专属」⇒ ⚠️ **④ MUST 在 ①②③ 之后**（否则把未定语义写成权威）· **b1（①②③）+ b2（④）**
- [x] **AC-S4c1b-13 变异纪律**：≥ **2 条**变异 + 逐条判别力归属 + **无效变异如实登记**；每条变异 MUST 先确认**编译通过**；还原后 MUST **全量重建**再跑 ctest · **b1 / b2**
- [x] **AC-S4c1b-14 X-1 口径订正闭合（硬前置）**：五处同批订正 `ready` 口径（openspec delta + 归档 dated 段 + ADR-078 §7.1 dated 段 + 头注释 + AGENTS 行）⇒ 订正后 grep 不到「数据在下一拍可用」类残留 ⇒ 该 change **MUST 先于** b1 的新 capability 落地 · **b1 前置**
- [x] **AC-S4c1b-15 full 线进入构建面**：`examples/riscv-full/` 有 `CMakeLists.txt` + `examples/CMakeLists.txt` 增 `add_subdirectory(riscv-full)` ⇒ full 线**不**是零护栏覆盖的死代码 · **b2**

### b1 的 P0 实测任务（**产出事实，不是勾选项**）

- [ ] **P0-1（D-6）**：探针实测「模板参数化是否保持 mini 产物逐字节不变」⇒ 是 ⇒ 采模板参数化（复制方案可消除）；否 ⇒ 复制 ⇒ 结论写进 b1 的 `design.md` 并据此定 fork 的**实现方式**（**不改 D1 落点**）
- [ ] **P0-2（S6）**：探针实测「每拍变更 `addr` 时的 `hit`/`miss`/`ar_valid`/`ar_addr` 序列」⇒ 若确认「跨 line 边界必多一次 AR」⇒ 写进 AC-S4c1b-5 的**形态⑤**并把 D4 的边界范围按实测收窄

---

## Capabilities

| capability | 动作 | 说明 |
|---|---|---|
| **`rv32i-full-fetch-timing`** | **ADDED**（新建）| full 线取指的**流水线侧契约**：`instr_ready` 语义 · 停顿拍数与恢复条件 · 核侧 AXI4-full 取指主口面 · **已知边界**（从设备读写互斥 ⇒ miss 延迟无上界）|
| `rv32i-i-l1-timing` | MODIFIED | **Req 3 口径订正**（X-1）+ **适用对象收窄为 full 线**（mini 线不实例化 I-L1）|
| `cpu-cache-subsystem` | MODIFIED | 「`miss` 期间保持 `addr`」⇒「**outstanding 期间**保持 `addr`」（D4 末条）|
| `rv32i-data-forwarding` | MODIFIED（仅标注）| 取指时序矩阵标注「**mini 线专属**」（ADR-078 AC17）|
| `rtl-hierarchical-output` | **不动** | 模块类型名非契约 + 「MUST 含 8 个 module」Scenario ⇒ 靠 D1 的两条硬约束（7 个 `ch_layer` + 取指组件 inline）**天然满足**，**零 delta** |

---

## Impact

- **对 mini 线**：**零行为变化**（`src-diff == 0` + `portset-eq` + 既有测试零 diff 全绿 + 端口表逐字相等）⇒ ⚠️ 但**仓级 diff ≠ 0**（新增 full 线文件 + 登记面 + 护栏参数化）⇒「零影响」指**行为与产物面**，不是 diff 为空。
- **对 full 线**：从「空壳」变为「**有取指 fork + 有握手契约 + 有核与取指总线 + 参与构建**」⇒ ⚠️ **本节写于 b1/b2 落地时**（当时「仍无外设 / 无 DMA」）⇒ ⇒ **C-B4（S4c-2）已补上 MMIO 段 + Lite 互联 2×7 + DMA（boot 闭环）** ⇒ ⇒ 现在**仍无**的是 **full 互连 + L2 / DRAM**（S4c-3 / C-B5）。
- **对护栏面**：新增 1 个护栏（`verify_full_fetch_isolation.sh`）+ 2 个既有护栏改参数化 + 1 个 tsv 行数变更 ⇒ 权威登记面 = `.rddf/checks/guard-reachability.md`（根 `AGENTS.md` 的「护栏索引」是**标题**不是权威源）。
- **对 CI 锚点**：新增测试 ⇒ `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` / `EXAMPLES_TEST_SOURCES` 按产品线分组重算。
- **对既有 ADR**：`ADR-078 §7.1` 的 `ready` 句 = **实现形态** ⇒ dated 订正（X-1）；若 D-4′ 裁共口 ⇒ §7.1 再订正 + **D11（决策）走取代流程**。
- **风险**：① fork 变体与共享 `IfStage` **行为分叉**（预期，非缺陷 ⇒ AC-S4c1b-10 把它变成可观测判据）；② 手推 golden 若抄仿真输出 ⇒ 双后端一致性会**掩盖**同构缺陷；③ **S6 的实测未做前**拍表不可写死（否则 AC-S4c1b-5 变成「抄实现」）；④ `TcmAxiSlave` 读写互斥 ⇒ miss 延迟无上界 ⇒ golden 必须声明「无并发写」。

---

## metis 结论（第 1 轮 · 2026-11-29 · 预算 1/1 已用）

> 载体说明：planner 的机器写集**不含** `.rddf/reviews/` ⇒ 落盘载体 = 本段。
> metis 的 6 节 = **材料**，不是判定行。

| metis 条目 | 处置 | 落点 |
|---|---|---|
| P0-1（E-1/2/3/5/6）取指握手契约节 | ✅ 已补 | §取指握手契约（现并入 AC-S4c1b-5 的派生源 + change design.md 写死要求）|
| P0-2（E-4）ADR-048 变延迟重推导 | ✅ 已落盘为**决策**（ADR-079 D3）| §1.1 事实⑨ + §1.2 D-1 |
| P0-3（A-1）fork 停顿语义 | ✅ 已落盘为**决策**（ADR-079 D2/D2′）| §1.2 D-1 |
| P0-4（S-1）AC1 基线来源 | ✅ 已改：基线 = mini 层次化产物的 `module IfStage` 端口表；**禁止**同批新写快照 | AC-S4c1b-2 |
| P0-5（S-2）「逐字节不变」不可执行 | ✅ 已改：删 byte-eq，换 `portset-eq` + R1–R8 + ctest；如实登记未覆盖 | AC-S4c1b-8 + Out of Scope |
| P0-6（M-1）full 核端口表 + per-line 护栏 | ✅ 已补 | AC-S4c1b-6/-11 + §What Changes b2 |
| P0-7（S-4）文件清单补机械义务面 | ✅ 已补（按 b1/b2 分组）| §What Changes |
| P0-8（A-7/S-7）openspec 通道 | ✅ 已改：MUST NOT 直接改主 spec ⇒ 走 change delta | §What Changes b2「openspec」行 |
| P0-9（A-5）AC 编号撞号 + 悬空 AC17 | ✅ 已改：前缀 `AC-S4c1b-N` + 映射表 | §Acceptance |
| P1-10（M-2）两线行为分叉可观测 | ✅ 已补 | AC-S4c1b-10 |
| P1-11（M-3）逐拍 golden 派生源 | ✅ 已补（含连续两次 miss / `ar_ready` 延迟 / 连续 3 地址）| AC-S4c1b-5 |
| P1-12（M-5）双后端落地项 | ✅ 已补（含 5 项落地 + 降级口径）| AC-S4c1b-9 |
| P1-13（M-6/M-7/M-8）输入端口驱动 / 期望值单一真相源 / 错位探针 | ✅ 已补 | AC-S4c1b-7 / -9 / -5④ |
| P1-14（M-4）护栏可达性 + 产品线登记完备 | ✅ 已补 | AC-S4c1b-11 |
| P1-15（S-3）变异纪律 | ✅ 已补 | AC-S4c1b-13 |
| P1-16（S-5）`rv32i-i-l1-timing` 适用对象 | ✅ 已补 | §Capabilities + AC-S4c1b-12 |
| P1-17（H-2/E-8/E-7）D-4 三选项 + 无界延迟 + `ar_id` tie 0 | ✅ 已裁（核内 `TcmAxiSlave` · 无界延迟登记 · tie 0）| §1.2 D-4 + 事实⑩ |
| P2-18（S-6）护栏数权威源 | ✅ 已改：引 `guard-reachability.md` | §Impact |
| P2-19（A-4）术语三分 | ✅ 已改（`src-diff` / `portset-eq` / `byte-eq`）| §Why + AC-S4c1b-1/-2/-8 |
| P2-20（A-6/E-10/H-5）点名护栏 / `kFullSocTopPorts` / D-2 可数判据 | ✅ 已补 | §What Changes + §1.2 D-2 |
| 事实订正：原 §1.1 的 ⑪⑫ 与实现相反（`ready` 口径） | ✅ **已改写**（事实④⑤为现口径；原文「`ready` = 请求已被接受 ⇒ 数据下一拍」= X-1 的**错误文本**，不得再进本文件）| §1.1 事实④ / ⑬ |

### metis 之后的增量（不在第 1 轮范围内，据实登记）

- **两份文档的「待裁决」节已按 ADR-079 裁决结果重写**（D-1..D-5 从「待裁」变为「已落盘」，D-4′ / D-6 / S6 的归属写明）⇒ 属**范围收缩**，不是新增需求面。
- **批次拆分（b1/b2）按用户 D-2 裁决落入本文档**（AC 行尾标注归属）⇒ 不改变 AC 的语义，只改**实施顺序**。

### ⏸ 未采纳

无。

## Feedback

### feedback-20261129-001

- **source**: rdd-builder
- **kind**: noted
- **created_at**: 2026-11-29T03:23:32+00:00
- **resolution**: open

#### Body

立项补遗（b1 的两处偏差，需回填 improvement）：① I-L1 的 ε 改造（i_cache_sync 的 tag/valid aread + line sread + ready 组合 + data 接受拍锁存）未在 improvement 的 b1 表列出，但 ADR-080 D5/R1 明文「与实现修复同批」，且 AC-5 的 ar_*/ready/miss 全由 I-L1 产生 ⇒ 已在 change 的 proposal 的「立项补遗 ①」纳入 b1；② b1 的逐拍 golden 落 tests/ 而非 examples/riscv-full/tests/ —— 该目录在 b2 之前无构建面（事实⑪ + AC-15=b2）⇒ 放那里 = 零覆盖死代码。另：AC-14 的文本方向与 ADR-080 相反（写的是 X-1 的「数据下一拍」订正方向已由 ADR-080 反转）⇒ proposal 已按 ADR-080 重写。
