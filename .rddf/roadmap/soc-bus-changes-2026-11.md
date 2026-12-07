# SoC 总线：全部 change 的建立与实施路线（含新会话启动提示词）

> **生成**：2026-11-30 · **作者**：planner 角色（build agent）
> **输入（全部已签批 / 已实测，本文件不新增架构义务）**：
> `docs/adr/ADR-077`（两级顶层）· `ADR-078`（双产品线 · **D8 分批** · D10 crossbar 2×7）·
> `ADR-079`（full 线取指链 · **D-4′ 未裁**）· `ADR-080`（I-L1 相位）·
> `ADR-081`（窗口表两两不重叠 · **Accepted rev.4**）· `ADR-082`（寄存器面收敛 · **不采纳**）·
> `ADR-083`（地址映射单一真相 · **Accepted rev.2026-11-30**）
> **活跃 change**：`rv32i-full-fetch-bus-2026-11`（b1 在飞）
> **已归档（2026-11-30）**：`axi-interconnect-window-overlap-guard-2026-11`（**C-A1** · 5 批 + 验收 PASS + 归档）·
> `2026-11-30-axi-interconnect-routing-purpose-applicability-2026-11`（**C-A1′** · 载体型 · 主 spec 适用对象）
> **已 approved 未建 change**：`axi-address-map-single-truth-closure-2026-11`
>
> ⚠️ **本文件是「顺序与任务清单」的载体**；**判据细节一律以各 change 的 `design.md` / `tasks.md` 为准**，
> 本文件**不复制**判据（避免第三份真相）。
> ⚠️ **同一时刻只推一个 change**：SoC 总线的改动面互相重叠（`include/axi4/**`、`examples/riscv-soc/**`、
> `ci.yml`、`guard-reachability.md`），并行会互相踩。
>
> ⚠️ **2026-12-05 口径变更（full 线执行面）**：
> ① full 线的**执行跟踪**改由 **`.rddf/roadmap/full-line-acceptance-track-2026-12.md`** 承担（唯一状态面）；
> 本文件的 **C-B6 / C-B7 / C-B8** 行仍保留（作为全景索引），但**状态以跟踪文档为准**。
> ② **C-B6 的拓扑由 `docs/adr/ADR-086`（Accepted 2026-12-05 · ⚠️ 审查降级）改定**：**单视图透明 L2**
> —— DRAM 段 `0xF001_0000` ⇒ **s3 = L2** · DRAM 私有于 L2 · `w2`/s2 保持预留（**不再**是「L2 接 s2 · DRAM 接 s3」的两个独立视图）。

---

## 1. 全景状态表

| 编号 | change / 事项 | 状态 | 前置 | 批数 |
|---|---|---|---|---|
| **C-A1** | `axi-interconnect-window-overlap-guard-2026-11`（互连**窗口表**两两不重叠） | ✅ **已归档**（2026-11-30 · C0–C4 5 批全落地 · 验收 PASS 轮次 1/3 · 主 spec 合并 4 条 ADDED）| 无（L1–L6 已收口） | **C0–C4**（5 批 · **已完成**）|
| **C-A2** | `axi-address-map-single-truth-closure-2026-11`（地址映射**登记护栏**） | ✅ **已归档**（2026-11-30 · C0–C3 + **T-A** 收口 · 验收 **PASS** 轮次 1/3 · **零 delta** ⇒ 主 spec 逐字未变 · 零产品代码改动）| 无（C-A1 已落地 ⇒ V9 满足）| **C0–C3**（4 批）+ **T-A**（architect）· **已完成** |
| **C-B1** | **D-4′ 共口裁决**（fetch / DMA 是否同一 AXI 从口） | ✅ **已裁 = B**（2026-11-30 用户 · **ADR-084 Accepted**）⇒ 共口 + **2:1 单事务串行 mux**（5 通道 · 每 burst 切换 · fetch 停摆 ≤ 1 burst）| 无 | **已闭**（草案 + 审稿 2 轮 + 裁决 + ADR 收口）|
| **C-B1′** | `axi-tcm-slave-b-response-hold-2026-11`（`TcmAxiSlave` 的 **B 保持** + `aw_ready` 门控）| ✅ **已归档**（2026-12-01 · 1 批 · 验收 **PASS** 轮次 1/3 · 主 spec `axi4-full-slave-burst` **+1 requirement**）| 无 | **1 批**（已完成）|
| **C-B2** | `rv32i-full-fetch-bus-2026-11`（b1：取指 fork + 握手契约 + 逐拍 golden） | ✅ **已归档**（2026-12-01 · C1–C6 全落地 · 验收 **PASS** 轮次 1/3 · 主 spec：新建 `rv32i-full-fetch-timing`（+5）+ `rv32i-i-l1-timing`（+1/~2）+ `cpu-cache-subsystem`（~3））| X-1 已归档 | **C1–C6**（6 批 · **已完成**）|
| **C-B3** | `rv32i-full-soc-assembly-2026-12`（full 线 **b2**：核装配 + 两级顶层 + 产物面 + per-line 护栏化） | ✅ **已归档**（2026-12-01 · `openspec/changes/archive/2026-12-01-rv32i-full-soc-assembly-2026-12` · 验收 PASS 轮次 1/3）· C1 = `TcmAxiPortMux`（8 用例）· C2 = full 线核顶层（端到端 smoke）**含两处缺陷修复**（mux 的 R/W mask 改寄存态 `holder` · b1 的 `FullIfStage` 补 `!ready_d1`）· C3 = SoC 级顶层接核（根端口面 9）· C4 = per-line 护栏（`--line` + C6 逐线快照 + 扫描面按 marker + C1b）· C5 = RTL 产物面（扁平 + 层次化 + 独立 TB · 8 条手推判据）· **C6 = 收口**（全量 `ctest -LE perf` 282/282 · mini 零回归四条 · 验收报告 · 归档 + 回填）· **另补做** AC-S4c1b-10（两线取指分叉的可观测性 · 4 用例 / 88 断言 · 2 条变异各自必红）⇒ ⇒ **查出并登记** full 线取指的**周期性停顿**（性能性质 · 非缺陷） | **C-B1 裁决** + C-B2 归档（均已满足） | ✅ **已归档**（C-B4 的前置解除） |
| **C-B4** | `rv32i-full-dma-boot-2026-12`（**S4c-2**：DMA boot 闭环 + `AxiLiteCrossbar` 2×6→**2×7**） | ✅ **已归档**（2026-12-02 · `openspec/changes/archive/2026-12-02-rv32i-full-dma-boot-2026-12` · 验收 PASS 轮次 **1/3**）· C1 = `AxiDma` 行为判据（8 dual pair / 196 断言 · 零 `name()` 断言）· C2 = crossbar **2×7**（`kNumSlaves=7` · s6 19 根具名 · 14 对全覆盖）· C3 = `AxiDmaLiteRegs`（映射表 + 从口五件套 · DECERR）· C4 = full 核 **19 根 `axil_*` 主口**（核端口 34→53 · pre-cache 旁路）· C5 = 装配（核端口 53→**69** · SoC 根端口仍 **9** · 层次化 14 module）· **C6 = 端到端**（`test_dma_boot` 11 断言 · `store_count == 5` 手推 · 变异 3 条各自必红）· **C7 = 收口**（全量 `ctest -LE perf` 284/285 ⇒ 唯一失败是 `test_rv32i_soc_dual_parity` 900 s 超时，实测 718 s ⇒ 抬时限 1500 · 补 AC3 的单元级 L6 回归 + M11 必红）⇒ ⇒ **本 change 查出并修三个真缺陷**：① MMIO store 被重放污染 D-TCM（C4）② `AxiDmaLiteRegs` 用整地址译码 ⇒ SoC 里 MMIO 全失效（C6）③ 多拍 MEM 反压的同指令再发射 ⇒ **取代** C4 的错误修法（C6 · 「已发射」互锁 `exmem_issued`） | C-B3 ✅ + C-B1 裁决 ✅ | ✅ **已归档**（C-B5 的前置解除）|
| **C-B5** | **S4c-3**（full-soc 全互连 + L2/DRAM） | 🔵 **拆两批**：**C-B5a = 互连落地 + 核纯化** ✅ **已归档**（2026-12-03 · change `rv32i-full-interconnect-2026-12` · `openspec/changes/archive/2026-12-03-rv32i-full-interconnect-2026-12` · 4 批 a1–a4 · 验收 **1/3 轮 PASS** · critic 2 轮（第 1 轮 REJECT ⇒ 1 条 BLOCKER 已闭 ⇒ 第 2 轮 APPROVE）· 用户裁决 = **完整核纯化**：两个 TCM 都外移到 SoC 级 · 核端口面 **69 → 117** · 层次化 **17 module**）· **C-B5b = L2 + DRAM**（未建 · 用户裁决 = L2 write-through + DRAM 可编程数组 · 互连已就位 ⇒ s2/s3 预留 tie 0）| C-B4 ✅ | **C-B5b**（另立 change）|
| **C-B6** | `rv32i-full-l2-dram-2026-12`（**C-B5b**：SoC 级 **L2**（write-through · s2）+ **DRAM**（可编程数组 · s3））| ✅ **已归档**（2026-12-07 · `openspec/changes/archive/2026-12-07-rv32i-full-l2-dram-2026-12` · 验收轮次 3 PASS（builder 自查）· b1–b4 四批）⇒ ⇒ **Q1 已裁决**：**用户 2026-12-03 采纳 ①′** = full 线采用 mini 2026-11-11 的装载语义裁决（`prog_addr` = 绝对字节地址 + SoC 侧按同一张映射表译码装载目标 · 端口面 9 不变 · **不触** ADR-077 D3）⇒ ⇒ 载体 = `.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md` §1（推荐）+ 末尾 dated（裁决）⇒ ⇒ 落地路径 = 同文件 §1.6 ⇒ ⇒ **状态 = 已裁决** ⇒ ⇒ 破坏面 = 同文件 §1.5（5 处消费方 + 公开面两处 + capability 落点））| C-B5 ✅ + A1 ✅ | **b1–b4**（4 批）|
| **C-B7** | `rv32i-full-interconnect-parity-2026-12`（互连路由的**产物面**等价判据 —— C-B5a 残余③）| ✅ **已归档**（2026-12-06 · `openspec/changes/archive/2026-12-06-rv32i-full-interconnect-parity-2026-12` · 验收 **PASS（轮次 2 / 3）** · 报告 `.rddf/reviews/rv32i-full-interconnect-parity-2026-12-verify.md`）· p1 = 三层盘点 + 三个必答项 + Q2/Q3 定案 · p2 = 产物面判据（13 字固件：命中侧哨兵闭环 + 未映射 DECERR 活性 · 新 ctest `test_full_soc_dual_parity`（hand-crafted dual · 310 断言）+ 产品 TB 两形态 `checks=8 fails=0` · 变异 R1/R2 必红且还原复绿）· p3 = 锚点重算（CTEST riscv-full 7 · VERILATOR_E2E riscv-full 1 · PARITY_TOTAL 74）+ 全量零回归（`ctest -LE perf` 287/287）⇒ **Q1 已裁决**：**用户 2026-12-03 采纳 ①** = 接受边界（根端口面 9 不变 · 命中侧哨兵闭环 + DECERR 活性侧 liveness · 码值面归互连层）⇒ ⇒ **读法 = 「产物面判据的边界」**（用户明确确认 ⇒ ⇒ 库层已覆盖码值面 ⇒ ⇒ 无需动作）⇒ ⇒ 载体 = `.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md` §2（推荐）+ 末尾 dated（裁决）⇒ ⇒ 落地路径 = 同文件 §2.5 ⇒ ⇒ **状态 = 已裁决** ⇒ ⇒ **Q1 降级为 builder 的判据设计项**）| C-B5 ✅ | **p1–p3**（3 批）|
| C-B8 | `rv32i-tcm-slave-cache-port-cleanup-2026-12`（库层 **R1**（`TcmAxiSlave` AR/W 并发窗口 ⇒ 丢 W beat ⇒ 从口死锁）+ **R2**（`tcm_ready` 死输入）+ **R3**（`DCacheSync` B 通道死端口）—— C-B5a §9.1 残差）| ✅ **已归档**（2026-12-05 · `openspec/changes/archive/2026-12-05-rv32i-tcm-slave-cache-port-cleanup-2026-12` · 验收 **PASS 轮次 1/3** · 报告 `.rddf/reviews/rv32i-tcm-slave-cache-port-cleanup-2026-12-verify.md`）· c1 = R1 修复 + 库层级判据（变异 3 判别点必红）；c2 = R2/R3 移除 + 移除登记 + 探针（56/37）+ 锚点重算；**c3 = 零回归**（`ctest -LE perf` 286/286 · `examples_rtl_sim` PASS · `run_all_ported_tests` 30/0）| C-B5 ✅ | **c1–c3**（已完成）|
| **C-D2** | `guard-ci-red-debt-2026-12`（预存红 ①–④ + **CI `main` 全红**的定位 + **空转护栏** ④ 修成 fail-closed）| 🟢 **已完成并归档**（2026-12-03 立项 · 批次 g1–g5 · 归档 `openspec/changes/archive/2026-12-04-guard-ci-red-debt-2026-12/`）⇒ ⇒ **g1 + g2 + g3 + g4 已完成**（2026-12-03 · ④ 空转护栏 fail-closed / ② 分析器词法误判 / ① 命名债登记 / ③ 运行时预算口径 + 登记 + ctest 按配置定值）⇒ ⇒ **g5 进行中**（T5.1–T5.4 已完成：CI 三条失败逐条给结论 + 两个运行时护栏补 `--self-test` + 新护栏进 CI + 预存红 ⑥ 收口 + **③ 地址映射登记补 32 行** + **④ 浅克隆假红**（`verify_full_fetch_isolation` 的 R3 改按内容哈希判）⇒ ⇒ CI 四条红全处置）⇒ ⇒ **g5 ⑦ 已完成**（2026-12-04 · **用户裁决 = A**）：第五个红 = 护栏 C3 在「无 verilator 的构建」里判 verilator-only 条目（`test_rv32i_hier_rtl` exit 4）⇒ ⇒ 显式例外（`verilator_e2e` 标签 ∧ `BUILD_VERILATOR=OFF` ∧ wrapper 空 ⇒ 不判但 MUST 列出+计数）+ `--self-test` 3→7 条 + 三个变异对照；顺带修好 `pr-verilator-fast` 的第六个红（ON 构建注入 wrapper 目录）⇒ ⇒ **g5 ⑧ 已完成**（2026-12-04 · 第七个红 = **C3 的预算上限比 ctest 更严** ⇒ 慢条目假超时（本地 ON 配置暴露；`pr-verilator-fast` 也会暴露）⇒ ⇒ 受影响**恰好 3 条**（= C3 域 ∩ CI-ctest-排除集）⇒ 按 schema 补登记（预算 = **ctest 的既有 TIMEOUT** · 值一字未改）+ 接进 `ch_apply_test_budget()` foreach（零行为变化）⇒ ⇒ **g5 ⑨ 已完成**（2026-12-04 · **用户裁决 = A** · CI 成本收口）：C3 从 Debug leg 移出（该 step 实测 **~3 h** = 与同 job 的 `Run tests` **纯重复**）⇒ 只给主 step 加 `if: matrix.build_type == 'Release'`；**保留** Debug 的 `Run tests`（55 个 `assert()` 只在无 `-DNDEBUG` 的构建里执行 ⇒ 仓内已有「被 NDEBUG 掩盖」的缺陷先例）⇒ ⇒ **T5.5 验收报告**（verifier **轮 2** · **AC1–AC7 全 PASS** · 无返工）· **T5.6 已归档**（`openspec/changes/archive/2026-12-04-guard-ci-red-debt-2026-12/` · 3 个 spec 已合并）· 前置 CI run `47278165659`（`82d6fceb`）**整轮 success** | 无 + **ADR-085 ✅** | **g1–g5**（5 批）|
| **C-D3** | full 线 SoC 根的 `kind` 归属（`kind=target` + `kind=hier` 两行 vs ADR-077 **D4**「单行 `kind=soc`」）| ⏸ **待开工**（**已裁决 = A**（原则先行 + 盘点后改 · 「**恰好一行**」落 `soc` 桶 · floor/ceiling 都钉死）⇒ ⇒ **用户 2026-12-03 采纳** ⇒ ⇒ 载体 = `.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md` §3（推荐）+ 末尾 dated（裁决）⇒ ⇒ **前置 = ADR-077 的 D4′ dated 订正**（**下一轮 architect 回合**单独做 · oracle → critic · arch 档）⇒ ⇒ 实现层**MUST 先盘点**护栏三桶消费面（④″ `--check-products` 对 full TB 未实现 ⇒ fail-open 风险）⇒ ⇒ **独立 change** ⇒ ⇒ 任何修正都会动锚点 `REGISTERED_TARGETS`/`REGISTERED_SOC`/`REGISTERED_HIER` 与护栏桶口径）| ADR-077 D4 (+ **D4′ 待做**) | 未建 |
| **C-C1** | `rv32i_soc_top.h:68-70` 注释口径订正（「窗口值 ≠ 表值」） | 未立项（ADR-083 §6.6① 登记） | 无 | 1 批 |
| **C-C2** | 主 spec `axi-interconnect-routing:383-388` 的**不可满足 Scenario**（⚠️ 行号因 C-A1 归档合并 4 条 ADDED 而 **+1**）| 未立项（ADR-083 §6.6② 登记） | 无 | 1 批 |
| **C-D1** | CI **既有红**清理（`verify_public_api_visibility` R1×4 + R2 锚点 · `verify_docs_links` C3）| 未立项（**非 SoC 总线** · 卫生） | 无 | 1 批 |
| **C-A1′** | C-A1 的 **AC7 follow-up**：主 spec 的**适用对象**补 `AxiLiteCrossbar` | ✅ **已完成**（载体型 change `skip_specs: true` · 归档于 2026-11-30 · follow-up 登记 `obs O8` 已 closed） | C-A1 归档后（**已满足**） | 1 批（**已完成**）|

> **`S4c-0`（产品线抽象）已归档**（`openspec/changes/archive/2026-11-28-rv32i-full-product-line-2026-11`）⇒ 不在本表。
> **ADR-082（建议 2 · 寄存器面收敛）结论 = 不采纳** ⇒ 无 change；其「已评估」登记见 `.rddf/improvement-suggestions.md`。

---

## 2. 依赖图

```
                 ┌──────────────────────────────┐
                 │ C-A1  窗口表两两不重叠（5 批） │  ✅ 已归档 2026-11-30
                 └───────────────┬──────────────┘
                                 │ V9 顺序门（发现式覆盖必须作用在最终形态窗口表上）· ✅ 已解锁
                                 ▼
                 ┌──────────────────────────────┐
                 │ C-A2  地址映射登记护栏（✅ 已归档）│
                 └──────────────────────────────┘

  ┌────────────────┐        ┌──────────────────┐
  │ C-B1  D-4′ 裁决 │───────▶│ C-B3 b2（核装配） │
  └────────────────┘        └────────┬─────────┘
          ▲                          │
          │                          ▼
  ┌───────┴────────┐        ┌──────────────────┐
  │ C-B2 b1（✅ 归档）│───────▶│ C-B4 S4c-2（2×7） │
  └────────────────┘        └────────┬─────────┘
                                     ▼
                            ┌──────────────────┐
                            │ C-B5 S4c-3（全互连）│
                            └──────────────────┘

  C-C1 / C-C2 / C-D1：与上面互不阻塞，可插空做（**C-D1 已于 2026-11-30 关闭**）
  C-A1′：✅ 已完成（2026-11-30 · 载体型 change 归档）
```

**两条线可以交替推进**（不同文件面）：
- **A 线（C-A1 → C-A2）** 只碰 `include/axi4/**`（互连层）+ 护栏 + 登记 → 与 full 线装配**不重叠**
  ⇒ ⇒ **A 线已清零**（C-A1 + C-A2 均于 2026-11-30 归档）。
- **B 线（C-B1 → C-B2 → C-B3 → C-B4 → C-B5）** 碰 `include/cpu/**` + `examples/riscv-full-soc/**`。

⚠️ **唯一硬串行是 `C-A1 → C-A2`**（ADR-083 的 V9）⇒ ⇒ **该串行已于 2026-11-30 解除**（C-A1 归档）。
其余可并行，但**同一会话只做一项**。

---

## 3. 逐 change：建立 + 实施任务

### 3.1 C-A1 —— 互连窗口表两两不重叠（✅ **已归档** 2026-11-30 · 5 批全落地）

**载体（已归档）**：`openspec/changes/archive/2026-11-30-axi-interconnect-window-overlap-guard-2026-11/`。
**验收报告**：`.rddf/reviews/axi-interconnect-window-overlap-guard-2026-11-verify.md`（PASS · 轮次 1/3）。
**落地摘要**：helper = `include/axi4/interconnect_common.h` 的 3 个 `constexpr` · 三组件类作用域守卫 ·
护栏 = `scripts/verify_axi_window_overlap_guard.sh`（G1–G8 + `--self-test`）· 登记 4 处 ·
主 spec `axi-interconnect-routing` 合并 **4 条 ADDED**（requirement 12 → 16）。

**原始计划（已执行，供追溯）**：
**单一真相**：`docs/adr/ADR-081-…md`（Accepted rev.4）· `.rddf/reviews/ADR-081-…md`（审稿链）。

| 批 | 任务 | 同批必带（否则该提交红） |
|---|---|---|
| **C0** | T0（helper：`include/axi4/interconnect_common.h` 加 3 个 `constexpr`）+ T1（`tests/test_axi_window_overlap_guard.cpp`，6 行 + 2 行） | 注册 ctest target（`add_catch_test`，**不要** `add_dual_backend_test`）+ `CTEST_TOTAL` lib **283 → 284** |
| **C1** | T2（三组件**类作用域**接入：crossbar 独立 `static_assert`；4×4/2×2 8/4 条**收敛**成 `static constexpr windows_are_valid()`）+ T2.7（注释订正：改 2 补 1） | 既有全部 target 照旧编译 + 全绿（零行为变化）|
| **C2** | T3（`scripts/verify_axi_window_overlap_guard.sh` + 分析器 · G1–G8）+ 4 处登记 | `ci.yml` 引用 + `guard-reachability.md`（**`--render` 生成，禁手改**）+ `public-api-surface.md` + `CHANGELOG` |
| **C3** | T4 变异（**不改代码**：基线上变异 → 还原 → 重建 → 重跑，结论落 `design.md §4`）| — |
| **C4** | T5 收口（锚点终检 · 全量构建 + `ctest -LE perf` + `verify_examples_rtl_sim.sh` · AC7 规范面） | 全部锚点 |
| **A1′** | （归档后）主 spec 的**适用对象**补 `AxiLiteCrossbar` | 见 T5.4 的两条通道 |

**8 条会真写出静默 bug 的硬约束**（详见 §4.1）。

---

### 3.2 C-A2 —— 地址映射登记护栏（✅ **已归档 · 2026-11-30**）

**结果**：change `axi-address-map-single-truth-closure-2026-11` 已归档为
`openspec/changes/archive/2026-11-30-axi-address-map-single-truth-closure-2026-11`。
**零 delta**（主 spec `axi-interconnect-routing` 逐字未变）· **零产品代码改动** ·
护栏 `scripts/verify_address_map_single_truth.sh`（P1 + P1-b + P2′ + P3 + R-a/R-b · `--self-test` 表 A）·
登记表 `.rddf/checks/address-map-sites.tsv`（195 行）· CI 两个 step · 验收 **PASS**（AC1–AC8 + ADR-083 V1–V10 · 轮次 1/3）。
**跨角色收尾**：ADR-083 §6 第 7 条（四张可枚举清单下沉 + 指针外置）由 architect 于 2026-11-30 完成
（oracle 1 + critic 1 · 0 BLOCKER）；ADR 定稿 402 行 ⇒ 「≤250」经用户裁决放弃（变体 A）。

**以下为当时的建立任务记录（保留作复盘口径）**：

**建立（change 创建）任务**：

1. 读 `docs/adr/ADR-083-…md`（Accepted rev.2026-11-30）+ `.rddf/reviews/ADR-083-…md` + 该 improvement。
2. ⚠️ **先做 ADR-083 §6 第 7 条的搬家**（**2026-11-30 已完成**）：把 **① §1.1 的 14 条事实表 ② D1-a 的登记表
   schema 表 ③ P2′ 的符号清单表 ④ D5 的变异表** 从 ADR 搬到本 change 的 `design.md`
   （ADR 只留决策摘要 + 指针）⇒ ⇒ ⚠️ **订正**：此步**不会**让 ADR 回到 250 行内 —— 残余仍是决策正文与 V1–V10，
   用户 2026-11-30 裁决 = **变体 A**（只搬四处）⇒ ADR 定稿 **402 行**，残余登记为已接受。
3. 建 `openspec/changes/axi-address-map-single-truth-closure-2026-11/{proposal,design,tasks}.md`：
   - **零 delta**（主 spec 不改）+ ⚠️ **`.openspec.yaml` 不加 `skip_specs`**（improvement 已裁；
     仓内有 93 个零 delta 归档先例）。
   - `proposal.md` MUST 有非空的 **`## 用户可见变更`** 段（否则归档时 `verify_public_api_visibility` R1 必红）；
     其内容 = 「无」。
4. 任务拆分（建议）：
   - **C0**：分析器 + 护栏骨架（P1 / P1-b / P2′ / P3 + **R-a 双向 1:1** + **R-b 站点存活** + fail-closed）
     + 登记表 `.rddf/checks/address-map-sites.tsv`（**站点级粒度** · 首建 ≈120+ 行）
   - **C1**：`AddressDecoder` 的**状态标注**（`public-api-surface.md` 的「新增公开符号」章或新开「状态标注」章；
     ⚠️ **禁入「已移除」章**、**禁含** `**移除**`/`**改名**`/`**物理删除**` 三个粗体 token）
   - **C2**：`ci.yml` + `guard-reachability.md`（`--render`）+ `--self-test`（表 A 夹具投毒 M1/M3/M4 + schema 正反例；
     表 B 一次性真仓变异 M2/M5/M6/M7/M8）
5. **验收**：ADR-083 的 **V1–V10**（⚠️ V10 = R-a / R-b 是本轮新增，别漏）。

**不得**：改 `AddressDecoder` 实现 · 引入自动分配 · 生成 `SocCrossbarMap` · 改 `link.ld`。

---

### 3.3 C-B1 —— D-4′ 共口裁决（**1 次用户裁决** · 阻塞 B3/B4/B5）

**是什么**：full 线的**取指 master**（I-L1 的 AR/R）与未来的 **DMA master** 是否**共用同一个 AXI 从口**。

**为什么必须先裁**（ADR-079 AC-12）：

| 若「不共口」 | 若「共口」 |
|---|---|
| I-L1 读通道保持 **11 根**（无 ID） | I-L1 **11 → 13 根**（加 `ar_id` / `r_id`）|
| ADR-078 **D11**（「DMA 数据面不经 full 互连」）保持有效 | **D11 须复议**（走**取代/修订**流程，不是 dated 订正）|
| S4c-2 的 crossbar 2×7 按原计划 | 提前触发 S4c-3（需 `AxiInterconnect4x4` 多 master）|

⇒ ⇒ **裁决包要素**：两条路径的**改写面**（I-L1 端口面 / ADR-078 §7.1 实现形态 / D11 是否复议 / 产物端口表）+ **影响面清单**。
⇒ ⇒ 落地 = ADR-079 的 **dated 订正**（§7.1 属实现形态）+ **取代流程**（若动 D11）。

#### 3.3.1 起草输入（**2026-11-30 已钉死的事实** · 供 architect 出三件套）

| # | 事实 | 出处 |
|---|---|---|
| 1 | `TcmAxiSlave` 是**完整 full AXI4 从口**（五通道 + burst + **ID** + 支持写）| `include/axi4/tcm_axi_slave.h:44-88` · ADR-078 事实 ⑩ |
| 2 | `AxiDma` 的 master 面**已带 ID**（`arid/awid/wid/rid/bid`）| `include/axi4/peripherals/axi_dma.h:23-35` |
| 3 | `AxiInterconnect4x4`（full · ID）与 `AxiLiteCrossbar`（**2×6** · Lite · 无 ID）**无法直接共存** | ADR-078 事实 ⑪ |
| 4 | **共口** ⇒ I-L1 端口面 **11 → 13**（`ar_id`/`r_id`）· §7.1 实现形态 · capability `rv32i-i-l1-timing` 描述 | ADR-079:140 / N5 |
| 5 | **D11 属决策** ⇒ 若共口 MUST 走**取代/修订**；`§7.1` 才是 dated 订正 | ADR-079 AC-12 |
| 6 | ⚠️ **两条路径都必须复议 D11** —— D11 的前提「1 master × 1 slave」（ADR-078 事实 ⑩）已被 I-L1 的 AXI 读 master 打破 ⇒ 「不共口」并非零成本（DMA 需换存储目标或加第二从口 / TCM 双口）| 本表 1 + ADR-079:140 |

**三件套草案应含**：① 两路径的**逐文件改写面**（`i_cache_sync.h` 端口面 · `rv32i_soc_top.h` 装配 · capability 文本 · 产物端口表基线）② **影响面清单**（下游 / 锚点 / 双后端 parity / 层次化产物 R8 端口表）③ **修订工具选择**（D11 = 取代流程 vs dated 订正的分界，按 AC-12 第 5 条）④ **裁决项清单**（用户只需回答的那几条）。
⇒ ⇒ **前置**：architect 写 ADR 前先做 §审查配对 的 oracle → critic；本草案**不改**任何已签批决策（等到裁决后才落地）。

---

### 3.4 C-B2 —— `rv32i-full-fetch-bus-2026-11`（b1 · **在飞** · 剩余 5 批）

**进度**：C0（ε 改造）已提交 `91daeac`；T1.1（P0-1 结论）已提交 `4f0fe9e`。**11 done / 24 pending**。

| 批 | 任务 |
|---|---|
| **C1** | T1 fork：`include/cpu/pipeline/` 新增 full 线取指变体 + pipeline 顶层变体（basename 独立 · per-line 标记）|
| **C2** | T2/T3：AC-4 单测（`tests/test_full_fetch_*.cpp`）+ AC-5 逐拍 golden |
| **C3** | T4 护栏（`scripts/verify_full_fetch_isolation.sh` + 登记 · 共享件零 diff）|
| **C4** | T5 变异（基线上做，结论落 `design.md`）|
| **C5** | T6 收口 |
| **C6** | 归档 |

**该 change 的两个已知欠账**（在 tasks 里，别忘）：D-6（模板参数化与 AC-1 互斥 ⇒ 落「复制」）· S6 已闭。

---

### 3.5 C-B3 —— b2（核装配 + 两级顶层 + 产物面 · ✅ **已归档**）

> ✅ **已归档**（2026-12-01 · change **`rv32i-full-soc-assembly-2026-12`** ⇒
> `openspec/changes/archive/2026-12-01-rv32i-full-soc-assembly-2026-12` · 验收 **PASS 轮次 1/3**）：
> 六批落地 —— **C1** `TcmAxiPortMux`（2:1 单事务串行 mux · ADR-084 D1/D2 · 8 用例 / 88 断言）
> · **C2** full 线核顶层（I-L1 → 共口 mux → `TcmAxiSlave` → I/D-TCM · 端到端 smoke）
> · **C3** SoC 级顶层接核（根端口面 **9** · 两级顶层 · ADR-077 D1）
> · **C4** per-line 护栏（`--line` 逐线参数 + C6 逐线快照 + 扫描面按 marker + **C1b 反向判据**）
> · **C5** RTL 产物面（扁平 + 层次化 · 独立 Verilog TB · 8 条手推判据）
> · **C6** 收口（全量 `ctest -LE perf` **282/282** · mini 零回归四条 · 验收报告 · 归档 + 回填）。
> ⚠️ **C2 批查出的两处真实缺陷**（已修 + 变异实证）：mux 的 R/W mask 用了**组合 grant**
> ⇒ ⇒ 结构上成环 ⇒ ⇒ 改用**寄存态 `holder`**；b1 的 `FullIfStage` 漏 `!ready_d1`
> ⇒ ⇒ 上升沿那拍数据陈旧 ⇒ ⇒ 站点① 的 kill 集补 `!ready_d1`。
> ⚠️ **C6 批查出的第三处发现**：full 线的取指**周期性停顿**（每条 I-L1 line 一次 miss
> ⇒ ⇒ 顺序取指下该 I-L1 **不命中**）⇒ 属 b1 / S4c-1a 的 I-L1 设计的**性能**后果
> ⇒ ⇒ **非缺陷** ⇒ ⇒ 如实登记，不改设计。
> ⚠️ **C4 批的口径订正**：立项稿 AC5 的「C1/C4/C6 按 marker 分组」与 **ADR-078 D8/N1 +
> `scripts/product_line_scope.tsv`** 不符 ⇒ ⇒ **按 ADR-078 执行**（C1 **不**按线分组；
> 改的是**扫描面**与 **C6 快照**）⇒ ⇒ 逐条论证见该 change 的 `design.md` §5b。

**内容**（来自 b1 的 Out of Scope）：核装配 `ICacheSync` + `TcmAxiSlave`、两级顶层接线、
`examples/riscv-full` 进构建（当前**无 `CMakeLists.txt`** ⇒ 新建的头 = 零护栏覆盖的死代码面）、
per-line 护栏化、D-4′ 裁决成果落地（**B**：2:1 单事务串行 mux · 5 通道 · 每 burst 切换）。

**内容**（来自 b1 的 Out of Scope）：核装配 `ICacheSync` + `TcmAxiSlave`、两级顶层接线、
`examples/riscv-full` 进构建（当前**无 `CMakeLists.txt`** ⇒ 新建的头 = 零护栏覆盖的死代码面）、
per-line 护栏化、D-4′ 裁决成果落地（**B**：2:1 单事务串行 mux · 5 通道 · 每 burst 切换）。
**前置**：C-B1 **已裁**（ADR-084 Accepted = **B**：2:1 单事务串行 mux）· **C-B1′ 已完成**（2026-12-01 归档）· **C-B2 已归档**（2026-12-01）⇒ ⇒ **三项前置全部满足，可立项**。
⚠️ **不得**先做 mux 后修 slave —— 顺序反了会在装配期撞「写死锁」（ADR-084 事实 ⑧⑨ / V7）。

⚠️ **C-B1′ 留下的前置缺口（必须在本 change 的第一批处理）**：**`TcmAxiSlave` 无 `rst_n`**
⇒ ⇒ 它的保持态（`b_valid`）**只能被框架 `default_reset` 清除**（`w_active` / `r_active` 同样，属既有边界）
⇒ ⇒ 与 **ADR-084 §2.2**「mux 的 `rst_n` MUST 与下游 slave **同窗口**复位」**对不上**
⇒ ⇒ **C-B3 必须先给 `TcmAxiSlave` 补 `rst_n`**（= **公开端口面变更** ⇒ 触发
`public-api-surface.md` 登记 + `verify_rst_n_wiring.sh` 的 `COMPONENTS_W_RST_N` 登记 +
`verify_input_port_additions.sh` 的**全部实例化点**核对：`rv32i_core_top.h:186` · `tests/test_tcm_axi_slave.cpp`）
⇒ ⇒ **建议作为 C-B3 的第一批**（不另立 change）—— 登记载体 = C-B1′ 的验收报告 §4.4 + ADR-084 §7.2。

> ✅ **该缺口已关闭**（2026-12-01 · change **`axi-tcm-slave-rst-n-2026-12`** · **已归档**
> `openspec/changes/archive/2026-12-01-axi-tcm-slave-rst-n-2026-12` · 验收 PASS 轮次 1/3）：
> `TcmAxiSlave` 现有 `ch_in<ch_bool> rst_n`（低有效 · 时钟沿生效）+ 9 个状态寄存器全部复位 pattern；
> 生产实例化点 `rv32i_core_top.h` 已接线（`ext_rst` 高有效 ⇒ 取反）；护栏
> `scripts/verify_tcm_axi_slave_rst_n.sh`（R1–R4 + `--self-test` 四投毒）；主 spec
> `axi4-full-slave-burst` 已合并该 requirement（330 → 378 行）。
> ⚠️ **对原文「不另立 change」的偏离（如实登记）**：C-B3 本体被 **C-B2 归档**阻塞，
> 而本项文件面与判据都独立 ⇒ 另立独立 change 以便先验收归档；C-B3 立项时 MUST 复述
> 「`rst_n` 已就位」并把它当作装配前提（不再作为第一批任务）。
> ⚠️ **C-B3 装配义务不变**：mux 的 `rst_n` MUST 与 slave **同窗口、窗口 ≥ 1 拍**
> （复位在时钟沿生效 ⇒ 复位拉低当拍的组合输出仍是旧值，见该 change 的 `design.md` §5.2）。

---

### 3.6 C-B4 —— `rv32i-full-dma-boot-2026-12`（S4c-2 · DMA boot 闭环 · 🔵 **在飞** 2026-12-02）

**立项（2026-12-02）**：change `openspec/changes/rv32i-full-dma-boot-2026-12`（`openspec validate --strict` **valid** ·
delta 4 条 = `axi-interconnect-routing` MODIFIED ×1 + 新 capability `axi-dma-boot` ADDED ×5 requirement）。
**用户裁决（2026-12-02）= 完整闭环**：full 核加 19 根 AXI4-Lite 主口 + pre-cache MMIO 旁路（`AxilMmioMaster` 上移到库层两线共用）
+ full-soc 实例化 **2×7** crossbar（s0..s5 tie-off · s6 = `AxiDmaLiteRegs`）⇒ ⇒ **DMA 寄存器由 CPU 固件配置**。

**批次（C1–C7）**：C1 `AxiDma` 行为判据（D12 · **行为测试先行**，ADR-078 R4）→ C2 crossbar 2×7 + mini 的 s6 tie-off（D10）→
C3 `AxiDmaLiteRegs`（D6）→ C4 核 MMIO 通道（核端口 34 → 53）→ C5 装配（mux `m1` → 核端口 53 → 69 + full-soc 接
crossbar / `AxiDma` / **源内存**）→ C6 端到端「DMA 装载后核能取指」→ C7 收口。

**端口面账（可复算）**：核 34 → **53**（+19 `axil_*`）→ **69**（+16 DMA 写通道）· full-soc 根 **9 不变**（源内存住 SoC 内，
理由见该 change 的 `design.md §3f`：引成根端口要 16 根且 C-B5 还要拆一次）。
**已登记的推导**（`design.md §3a`，C1 用判据实测确认）：`AxiDma` 的 FSM 在 `DONE` 态落回 `WR_RESP`（可能永久停摆）、
`curr_raddr/curr_waddr` 取寄存器**旧值**（地址慢一事务）、数据相位 `arvalid/awvalid` 仍高而地址被驱成 0（幻影请求）。


**内容**（ADR-078 D8 + D6/D10 + N3/N4）：

| 项 | 内容 |
|---|---|
| **D6 / N3** | 新写 `AxiDmaLiteRegs`（寄存器映射 + 写副作用 + 读回语义）|
| **D10 / N2** | `AxiLiteCrossbar` **2×6 → 2×7**：`kNumSlaves` 6→7 + **19 根具名端口** + fixture `set7/get7` + `CrossTestMap` **第 8 窗口** + capability `spec.md:304` + mini 源 s6 面 19 根 tie-off + 「12→14 对」判据 |
| **N4** | `AxiDma` 行为测试从零判别力补到可用（现 11 个断言只查 `name()`）|
| 装配 | `AxiDma`（full master）→ `TcmAxiSlave` → I-TCM（**D11：不经 full 互连**）|
| 判据 | 「DMA 装载后核能取指」|

⚠️ **D10 是 mini 线的唯一回归面**（ADR-078 N2 原文）⇒ 同批必须接受产物端口表变化。
⚠️ **一旦 D10 落地，ADR-082 的触发条件 ① 即「尚未触发」但「再下一次加口就触发」**（ADR-082 D2 已写清）。

---

### 3.7 C-B5 —— S4c-3（full 全互连 + L2/DRAM · 🔵 **拆两批** · **a 批已归档 2026-12-03**）

**内容**：`AxiInterconnect4x4`（full 多主多从）+ `AxiToAxiLite` 桥 + L2/DRAM 从设备。
**前置**：C-B4 ✅。**内容另立**（ADR-078 D5）。⚠️ 若 C-B1 裁「共口」⇒ 本项提前且需 ID 通道。

**用户裁决（2026-12-02）**：
① **范围 = 拆两批** —— **C-B5a = 互连落地**（本 change）· **C-B5b = L2 + DRAM**（另立）；
② **a 批形态 = 完整核纯化**（**I-TCM 与 D-TCM 都外移到 SoC 级**）⇒ 核 = 流水线 + I-L1 + 共口 mux +
D-L1 + MMIO master（**零 TCM**）⇒ 核引出 **D 侧 22 根 `d_*`** + **I 侧 29 根 `i_*`** ⇒
**核端口面 69 → 117**；
③ **D11 改口径**（DMA 数据面改经互连 ⇒ 需 ADR-078 的 dated addendum · 其理由「本批 1×1 无需互连 IP」
在互连落地批自动失效）；
④ mini 线**不跟着动**（保 ADR-078 P1 的零回归面）· ⑤ MMIO **继续挂 Lite 互联**（核的 `axil_*` 19 根不动）。

**C-B5a 的批次（change `rv32i-full-interconnect-2026-12` · a1–a4）**：
**a1 = 接线批（原子）**：核纯化 + 端口面 69 → 117 + SoC 级 `AxiInterconnect4x4`
（m0 = 核 D 侧 · m1 = 核 I 侧 · s0 = I-TCM · s1 = D-TCM）+ **自绘窗口表**（下标 == 从口下标 ·
逐段 `static_assert`）+ SoC 级 TCM + 装载路径迁移（`prog_*` → SoC 级 I-TCM · **SoC 根端口面
仍 9**）+ **核级判据迁移** ⇒ ⇒ ⚠️ 三者互为依赖 ⇒ ⇒ 拆批则工作树**不可能绿** ⇒ ⇒ 合并为一批；
a2 = 判据批（等价性 + DECERR + 变异自证）· a3 = 产物面批 · a4 = 收口批。

**a1 状态（2026-12-02 · 已完成 · 已提交 `bc98c44f`）**：核端口 **117**（框架 2 + 核自有 115 = 38 IN + 77 OUT）
· `verify_riscv_soc_core_ports.sh --line riscv-full` **V1/V2/V3/V4/V5 全绿**（**两线**都绿）·
三条核级判据（经 `tests/full_core_harness.h` 的最小装配）**期望值逐字未变**且逐字绿 ·
C-B4 的 `test_dma_boot`(11 断言) / `tb_riscv_full_soc`(checks=8) **逐字仍绿** ·
`verify_full_fetch_isolation` PASS（共享件零 diff）。
⚠️ **a1 查出 2 条**：① 分层发射器拒收 **3 处未驱动输入**（`i_rid` 漏接 + `DCacheSync` 的两个
**死输入** `b_resp`/`b_valid`）—— 平铺仿真读 0 ⇒ 测试全绿，**只有分层判据如实拒绝**；
② SoC demo 固件的 `sw x1, 0(x0)`（地址 0）在旧拓扑靠 12 位别名写进 D-TCM，新拓扑**未映射
⇒ DECERR**（`store_count` 仍 +1，因 write-through 不等写响应）⇒ ⇒ 留 a2 用「DECERR + TCM
内容不变」判据 + 把 demo 固件改用**真实 D-TCM 全局地址**同批收口。

**判据（承重）**：**等价性**（改路径前后逐拍比对：store / 写回次数 · 取指地址序列 · TCM 内容
逐项相等）⇒ ⇒ 期望值 MUST 手推（禁抄仿真输出）⇒ ⇒ 相对（改前 == 改后）+ 绝对（手推值）两条都要。
⚠️ **互连是组合路由** ⇒ 预期**不引入额外拍** ⇒ ⇒ 若实测不等 ⇒ ⇒ 是**缺陷**（不是「互连加了延迟」）。

**待 architect 的 addendum（builder 不单方面改 ADR）**：A1 = ADR-078 D11 的 dated addendum ·
A2 = ADR-077 D1 的 dated addendum（full 线核复合体不再含 TCM · 两线形态分叉的理由）·
A3 = capability `axi-dma-boot` 的「DMA 数据面直连（不经 full 互连）」条款改写（**本 change 的
spec delta 已带** ⇒ **随归档合并**（已发生：2026-12-03 归档进 `openspec/specs/axi-dma-boot`））。

**C-B5a 归档状态（2026-12-03 · ✅ 已归档）**：change `rv32i-full-interconnect-2026-12` →
`openspec/changes/archive/2026-12-03-rv32i-full-interconnect-2026-12/`；4 个 spec delta 合并进主 spec
（`axi-dma-boot` MODIFIED · `axi-interconnect-routing` ADDED · **`rv32i-full-memory-bus` 新建**（3 条
requirement）· `rv32i-mmio-channel` MODIFIED）；验收 **1/3 轮 PASS**（`.rddf/reviews/
rv32i-full-interconnect-2026-12-verify.md`）；架构面 critic **2 轮**（`.rddf/reviews/
rv32i-full-interconnect-2026-12-arch-review.md` · 第 1 轮 REJECT ⇒ BLOCKER = spec delta 写了实现不存在的
`i_wid` ⇒ 已修 ⇒ 第 2 轮 APPROVE）。
⇒ ⇒ **本批的残余三条**（已写进母 improvement `.rddf/improvements/rv32i-soc-platform-2026-11.md`
的 `残余` 段）：① **C-B5b = L2 + DRAM**（互连已就位 · s2/s3 预留 tie 0）② **ADR-078 D11 的 dated
addendum 待 architect**（决策面不变 = 目标仍是 I-TCM）③ **互连路由在 Verilog 侧是否等价 = 无判据**
（U1–U6 只在解释器 + test-only 探针 · full 线 `VERILATOR_E2E_TOTAL=0` / dual parity = 0 ⇒ 产物级只覆盖
store/writeback 事件，**不覆盖**「哪一路被选中」）。

---

### 3.8 C-C1 / C-C2 / C-D1 —— 独立小项（各 1 批，可插空）

| 编号 | 内容 | 判据 |
|---|---|---|
| **C-C1** | `examples/riscv-soc/src/rv32i_soc_top.h:68-70` 的注释改成「**窗口值 ≠ 表值 ⇒ 编译失败**」（现写「防换成手写字面量」，换成**同值**字面量时断言仍成立 ⇒ 不精确）| 注释文本；建议同批加一条自测：把窗口值改 ≠ 表值 ⇒ 必红 |
| **C-C2** | 主 spec `axi-interconnect-routing:383-388` 的 Scenario **不可满足**（WHEN 的第二合取「没有同步 SoC 窗口表」在**派生形态**下不可达）⇒ 改成可满足措辞 | `verify_openspec_delta.sh` + `openspec validate` |
| **C-D1** | 见 §3.8.1 的三件（R1×4 · R2 锚点 · C3）| 两条护栏转绿；**R2 的 34 行是真记录，MUST 抬锚点而不是删行** |

### 3.9 C-B5a 收口后的**剩余工作立项**（2026-12-03 · 四个 change + 两条 architect 项）

C-B5a 归档（2026-12-03）时的残余逐条立项（**登记载体**：母 improvement 的 `残余` 段 +
`.rddf/checks/decision-request-c-b5-s4c3-scope-2026-12.md` §6）：

| 编号 | 立项物 | 状态 | 前置 / 裁决 |
|---|---|---|---|
| **C-B6** | `rv32i-full-l2-dram-2026-12`（**C-B5b**）| ✅ **已归档**（2026-12-07 · 验收 3/3 PASS） | ✅ **Q1 已裁决（2026-12-03 · 采纳 ①′）** ⇒ ⇒ 不触 ADR-077 D3 ⇒ ⇒ 落地路径 = 建议书 §1.6 ⇒ ⇒ **可进 b1 批**（b1 = 库层/窗口表扩段 · 零行为变化）|
| **C-B7** | `rv32i-full-interconnect-parity-2026-12` | ✅ **已归档**（2026-12-06 · 验收 PASS 2/3）| 根端口面 9 不变 ⇒ 产物面判据 = 命中侧哨兵闭环（写回 9 / 读回错 8）+ 未映射 DECERR 活性（store 2 / 挂死 1）；码值 / ID 回显 / `rlast` 仍归互连层（U4/U5 + 库层 23 对双后端）|
| **C-B8** | `rv32i-tcm-slave-cache-port-cleanup-2026-12` | ✅ **已归档**（2026-12-05 · 验收 PASS 1/3）| R2 / R3 = **公开 API 变更** ⇒ 移除登记 + 机械探针；c3 零回归与报告已闭 |
| **C-D2** | `guard-ci-red-debt-2026-12` | 🟢 **已完成并归档**（2026-12-04 · AC1–AC7 全 PASS · CI run `47278165659` 整轮 success）（**后续**：`ci-runtime-u2404-2026-12` = runner 迁 24.04 + 编译器统一 g++-14 + Debug leg 排除 RV32I official suite + 3 条边际预算 ✅ **已归档 2026-12-05** · CI run `47478822875` 整轮 success）| ✅ **Q3 已裁决**（ADR-085 D1–D5）⇒ ⇒ g4 = 运行时预算口径（**V1–V7 / V11 / V12**）**已完成** · g5 = CI 定位与收口（T5.1–T5.4 + ⑦⑧⑨ 已完成 · **T5.5 验收报告**（verifier 轮 2 · AC1–AC7 全 PASS）· **T5.6 归档**（`openspec/changes/archive/2026-12-04-guard-ci-red-debt-2026-12/`））|
| **C-D3** | full 线 SoC 根的 `kind` 归属 | ⏸ 已裁决（= A）· **未建 change** | **前置 = ADR-077 的 D4′ dated 订正**（下一轮 architect 回合）⇒ ⇒ 实现层 MUST 先盘点三桶消费面 |
| **A1** | ADR-078 **D11** 的 dated addendum（架构面）| ✅ **已闭**（2026-12-03 · `docs/adr/ADR-078-...md` **§7.5** + §2.11 指针 + ADR-084 头部指针 · oracle 2 轮 + critic 2 轮全闭）| ⇒ ⇒ 「DMA 目标 = I-TCM」**锁死** ⇒ ⇒ C-B6 的 Q1 候选**收窄** |
| **A2** | ADR-077 **D1** 的 dated addendum（架构面）| ✅ **已闭**（2026-12-03 · `docs/adr/ADR-077-...md` §5 末尾 dated addendum）| ⇒ ⇒ full 线两级形态 + **根端口面 9** 已入 ADR ⇒ ⇒ C-B6/C-B7 的 Q1 **仍需 architect**（都触 D3）⇒ ⇒ 并派生 **C-D3**（`kind` 归属待裁决）|

⚠️ **A1 / A2 不立项为 change**：ADR 正文属 **architect** 的产出面 ⇒ ⇒ builder 只**登记 + 提出
所需内容**（见决策请求 §6）⇒ ⇒ **不得**自行改写已签批 ADR。

---

## 4. 统一纪律（**每个 change / 每一批都适用**）

### 4.1 C-A1 的 8 条硬约束（违反即静默 bug · 已在 `design.md` 写死）

1. **判据 TU 必须含** `static_assert(sizeof(Dut) > 0, "");` —— 只 `using Dut = ...` **不实例化**类模板 ⇒ 类作用域断言不求值 ⇒ 「期望编译失败」永不发生（实测：别名 ⇒ exit 0；加 sizeof ⇒ exit 1）。
2. 守卫 **必须在类作用域**；**不得**放非 static 成员函数体内（只在该函数被 odr-use 时求值）。
3. `AxiLiteCrossbar` **必须另起一条独立 `static_assert`**，**不得**折进 `windows_are_valid()`（既有 message 纯中文且覆盖四类错误 ⇒ G2 无 token 可命中、诊断不可区分）。三条守卫的 message 都要含纯 ASCII token `axi-window-overlap-guard`。
4. `windows_are_valid()` **必须 `static constexpr`**；循环上界 **必须常量 4 / 2**（**不得** `std::size` ⇒ 否则「窗口数必须为 4/2」这条既有契约静默消失）。
5. 重叠判据 **必须溢出安全**：`(a.base < b.base) ? ((b.base - a.base) < a.size) : ((a.base - b.base) < b.size)`。**不得**用 `base + size`。
6. AC1 第 ⑥ 行（M2 的**唯一**判别行）**必须两个合法窗口且 base+size 均恰为 2^64**：`{0xFFFFFFFFFFFFFFE0,0x20}` × `{0xFFFFFFFFFFFFFFC0,0x40}`，并断言 `axi_window_is_valid` 两者为真。⚠️ 「高窗口 vs 低地址」**无判别力**（实测同答）。
7. 变异结论已订正：M7（守卫留成员体内 + TU 已强制实例化）⇒ **有判别力**（不是恒绿）；M9（去 sizeof）⇒ 恒绿 ⇒ 由 G8 抓；M6（去 `constexpr`）⇒ 失败**原因不符** ⇒ G2/G4 必须断言诊断命中 token。
8. 护栏脚本：`g++ -std=c++23 -fsyntax-only -w -Iinclude -Iinclude/core -Iinclude/ast -Iinclude/utils`；编译器缺失 **fail-closed**；**100755** 入库；脚本头声明前提。`guard-reachability.md` **禁手改**（`--render` 生成）。

### 4.2 基线（必须保持不变的基线资产）

- **6 张窗口表**全部照旧编译（发现式扫描，**不要硬编码计数**）：`interconnect_common.h:62` / `:73` · `examples/riscv-soc/src/rv32i_soc_top.h:56` · `tests/test_axi_lite_matrix_2x2.cpp:43` · `tests/test_axi_interconnect_4x4.cpp:40` · `tests/test_axi_lite_crossbar.cpp:43`。
- **3 个互连组件**（读 `Map::windows`）：`axi_lite_crossbar.h` · `axi_interconnect_4x4.h` · `axi4_lite_matrix.h`。
- 端口面零变化 / 运行期行为零变化 / 产物逐字节不变（D10 那批**例外**，它会改产物端口表）。

### 4.3 验证（早失败早停）

```bash
cmake --build build -j"$(nproc)"          # 改了 include/** 或 src/** 后 MUST 全量重建
ctest -LE perf --output-on-failure        # ctest 不会自动重建 ⇒ 不重建就是假绿
bash scripts/verify_examples_rtl_sim.sh
bash scripts/verify_test_counts.sh        # CTEST_TOTAL / VERILATOR_E2E_TOTAL / DUAL_BACKEND_* / EXAMPLES_TEST_SOURCES
openspec validate <change>
bash scripts/verify_openspec_delta.sh
bash scripts/verify_guard_reachability.sh # 新增护栏后
```

### 4.4 提交纪律

- `git add <path>` **逐条显式**；**禁** `git add -A`（本仓多会话并行 ⇒ 实测混入过别人的半成品）。
- `git commit` **必须单独成一次 shell 调用**（不能与 `cd` / `;` / `&&` / `|` 拼接 —— `commit-gate` 会整条拒绝）；切目录用 **workdir 参数**。
- conventional commits + 中文，**不加 emoji**；**每批一个提交**，且每批必须**可在该提交上站住**。
- `.rddf/commit-gate.json` **未声明** ⇒ 工具层不跑验证 ⇒ **你必须自己跑 §4.3 并把结果写进提交信息**（不得谎称「已验证」）。

### 4.5 角色与审查

| 面 | 角色 | 固定审查者 |
|---|---|---|
| `openspec/changes/**`（proposal/design/tasks/specs） | **builder** | `verifier`（每 change 完成必审 · 最多 3 轮）|
| `docs/adr/**` + `.rddf/reviews/**` | **architect** | `oracle` → `critic`（每 ADR 各 1 轮 + BLOCKER 后 1 次复审）|
| `.rddf/improvements/**` · `.rddf/roadmap/**` | **planner** | `metis`（每 improvement 1 轮）|

切角色：`~/.config/opencode/scripts/role-switch.sh <role> --by user --session "$OPENCODE_SESSION_ID"`

---

## 5. 新会话启动提示词（paste-ready · 一次一个 change）

> 用法：把下面整块粘进新会话，**只改最后一行**「本会话做：…」。

```
【项目】本仓根（CppHDL：C++23 header-only HDL 库，生成 SystemVerilog）
【路线】.rddf/roadmap/soc-bus-changes-2026-11.md ← 先读完它（含依赖图、逐 change 任务、纪律）
【当前基线】HEAD 见 `git log --oneline -1`；先 `git status --porcelain` 确认干净
【角色】先读 .rddf/state/role.json；按任务切角色（openspec/changes/** = builder，
       docs/adr/** = architect，.rddf/improvements/** 与 .rddf/roadmap/** = planner）：
       ~/.config/opencode/scripts/role-switch.sh <role> --by user --session "$OPENCODE_SESSION_ID"

【硬规则（每个 change 都适用，详见路线文件 §4）】
- 同一会话只做**一个** change；不并行、不顺手改别的 change 的文件。
- 改了 include/** 或 src/** ⇒ MUST 全量重建再跑 ctest（ctest 不自动重建 ⇒ 否则假绿）。
- 判据细节一律以该 change 的 design.md / tasks.md 为准（路线文件不复制判据）。
- 既有 CI 红不是你的任务（除非本会话就是 C-D1）：verify_public_api_visibility 的 R1×4 + R2 锚点 33→34、
  verify_docs_links 的 C3；遇到只在提交信息里注明「既有，非本批」。
- git add 逐条显式（禁 -A）；git commit 单独一次调用（禁与 cd/;/&&/| 拼接）；
  .rddf/commit-gate.json 未声明 ⇒ 自己跑验证并把结果写进提交信息。
- 完成判据：该 change 的每条 AC 都有工具证据；零遗留（无 TODO / 半截实现 / 注释掉的代码 /
  临时日志 / 被 skip 的测试 / 未替换的 mock）；然后走 verifier → 归档。

【本会话做：<在此填一项，例如 "C-A1 的 C0 批">】
```

#### 3.8.1 C-D1 的三件（**2026-11-30 诊断结果** · 逐件可执行）

**① R1×4 —— 4 个归档 change 缺 `## 用户可见变更` 段**（判据 = `scripts/verify_public_api_visibility.sh:197-237`：
任一自有 `.md` 里有**非空**该段即通过；祖父条款 MUST 双向，**MUST NOT** 把它们塞进 `GRANDFATHERED` 静默豁免）。

| 归档 change | 该段应写的内容（**真值，须逐条核后才落**）|
|---|---|
| `2026-11-29-rv32i-i-l1-axi-full-2026-11` | ⚠️ **破坏性**：`chlib::ICacheSync` / `ICachePrefetch` 的 AXI 侧由 **5 根简化握手口**改为 **11 根 AXI4-full 读通道**（`ba66c70`）⇒ 下游按旧口写的集成 MUST 改 |
| `2026-11-27-rv32i-soc-peripherals-interconnect-2026-11` | **新增**（非破坏）：5 个 Lite 外设 + `AxiLiteCrossbar`（N×M），公开面见 `public-api-surface.md` 的对应行 |
| `2026-11-28-rv32i-full-product-line-2026-11` | **无**（per-line marker / 元护栏 / full 线空壳；不改公开符号）|
| `2026-11-29-rv32i-i-l1-ready-semantics-correction-2026-11` | **无**（其 proposal 自述「零产品代码改动 · 只改注释 / 文档 / spec 文本」）|

**② R2 锚点 `EXPECTED_REMOVAL_ROWS` 33 → 34**（`scripts/verify_public_api_visibility.sh:69`）
- 第 34 行 = `ba66c70`（I-L1 AXI4-full 化）新增的「`ICacheSync`/`ICachePrefetch` 的 AXI **简化握手口** → **AXI4-full 读通道**」**改名记录** ⇒ ⇒ **是真实记录**（R5 的真值校验另判该符号是否真的消失）⇒ ⇒ **必须抬锚点，MUST NOT 删行**。
- 同时在该行注释里补一句「34 = 33 + 1（`ba66c70` 的 I-L1 AXI4-full 改名记录）」，下次不必重新推导。

**③ C3 —— `.rddf/state/builder/rv32i-full-fetch-bus-2026-11-handoff.md:16` 含本机绝对路径**
- 该目录**已被 `.gitignore:108` 覆盖**（`/.rddf/state/`）⇒ ⇒ **CI 看不到这条红**（只在本地 checkout 有该文件时红）。
- 处置 = **改该文件第 16 行**为仓相对表述（`本仓根`），**不**改护栏作用域（把 `.rddf/state/**` 排除出 C3 = 静默缩面，会放过真违规）。
- ⚠️ 该文件属**另一会话（C-B2）的交接工件**且未跟踪 ⇒ 只改这一行、不碰其余内容；若该会话正在重写它，改完须复核 `git status` 仍只有这一处。
