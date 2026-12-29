---
name: axilite-matrix-removal-2026-12
priority: P1
source: ADR-094 §8 G6（Accepted · 2026-12-29 用户签批：逐符号就绪 + 仅 #4 下游窗口等待期明示豁免）V12–V17 · 用户 2026-12-29 指令 planner 按方案 A 立项
phase: phase-6
category: interconnect
type: chore
状态: approved（planner 2026-12-29 批准 · metis 第 1 轮批量已逐条处置 · 待 builder P0）
状态依据: "ADR-094 §8 G6 已决生效（2026-12-29 用户签批 · oracle 5 轮至 APPROVE · critic 第 1 轮 APPROVE_WITH_CONDITIONS · 0 BLOCKER）· 关联 change `backlog: axilite-matrix-removal-2026-12`（ADR-094 元数据）· metis 第 1 轮已处置（见 `## metis 结论`）"
created_at: 2026-12-29
evidence: unmeasured
依赖: ADR-094, ADR-101, ADR-103, ADR-081
上游依赖: 无（matrix 就绪证据已齐：ADR-101 D4/V6 · 片 1 已迁 `b01dbff2` · `test_interconnect_fabric` 双后端）—— 与 `fabric-window-target-2026-12` 相互独立
roadmap_ref:
  project_id: 通用可插拔互连（协议可插拔互连 + 自定义 NoC 接口协议）
  phase: phase-6
---

# Improvement: `AxiLiteMatrix2x2` 独立移除 change（ADR-094 §8 G6 · V12–V17）

**主题**: 通用可插拔互连（协议可插拔互连 + 自定义 NoC 接口协议）

- **关联 ADR**: `docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md` §8（**Accepted** · 2026-12-29 用户签批）·
  ADR-101 D4/V6 · ADR-081 迁移指引
- **关联 change**: `openspec/changes/axilite-matrix-removal-2026-12/`（待 builder P0 由本 improvement 生成）
- **审稿指针**: `.rddf/reviews/ADR-103-window-routing-target-and-kerr.md` · `.rddf/reviews/ADR-094-real-protocol-adapters-and-axi4-family.md`
- **来源请求单**: `.rddf/checks/decision-request-axilite-matrix-removal-2026-12.md`
- **不在本稿范围**: #1–#3 (`AxiLiteSlave` / `AxiToAxiLiteConverter` / `AxiLiteToAxiAdapter`) · `AxiLiteCrossbar` / `AxiInterconnect4x4`（类 3 · 非 G5 行 ⇒ 须先另立 ADR 决策淘汰）

## metis 结论

- **第 1 轮（2026-12-29 · 批量 3 份合并轮）已逐条处置**：

| # | metis finding | 处置（落点） |
|---|---|---|
| 隐藏意图-2 | 公告必须是**独立 commit 且先于**删除 commit（发布纪律） | In Scope 1 + V14：公告 commit 早于删除 commit，附 `git log` 证据（两个 commit 摘要） |
| 隐藏意图-4 | 回填 ADR `AC 映射` 未列同步项 | 新增 V18（回填 ADR-094 元数据 §8 的 V12–V17 → change AC 编号） |
| 歧义-2 | V16「主 spec 无 matrix 义务 / grep 证据」scope 不明（`:37` 由来叙事保留） | V16 写死 scope = 义务条款 + Purpose `:15`/`:48-50`；允许命中仅 `:37` 由来叙事；`test_axi_lite_matrix_2x2.cpp` 0 命中 |
| 歧义 | V14 漏 `**移除**` 记号 | V14 明写：`public-api-surface.md` 新行 MUST 带 `**移除**` 记号（`verify_public_api_visibility.sh:264` 正则 `\*\*(移除\|改名\|物理删除)\*\*`），否则 `EXPECTED_REMOVAL_ROWS=37→38` 必红 |
| 歧义 | 「第 0 批」与「归档后同批 Purpose」可执行顺序未统一 | V16 写死顺序：`verify_openspec_delta.sh`（active 时）→ `openspec archive`（严禁 `--skip-specs`）→ `## Purpose` 两处手工更新 → 归档后 grep 证据；公告批 = 独立 commit 先于删除批 |
| 缺失 AC | V15 SHA 记录位置 + 文件头注释位置 + 不新增 ctest target | V15：SHA 落 verify 报告且取**删除前父提交**；test-only 文件头注释置于 `#pragma once` **之前**；`tests/support/` 不新增 ctest target |
| 缺失 AC | 历史引用缺逐条裁定 | V14 补「历史引用裁定表」（至少 `public-api-surface.md:131` · `docs/usage_guide/02-component-design.md:1062` · `.rddf/roadmap/soc-bus-changes-2026-11.md:387-388` · `docs/CHANGELOG.md` 历史条 · ADR-073/077/081/087/094/101 历史句）逐条标「保留（历史）/ 改写」 |
| slop | 防漂移不得包装成新永久护栏 | V15：只做一次性证据归档（`git show` 比对），**不新增**永久护栏脚本（ADR-094 §8 明文） |
| slop | G12 只改活账、不改历史 | In Scope 7 / V14：只改活账/现行描述，不改 CHANGELOG 历史段、ADR 历史句、archive、roadmap 历史条 |
| 边界 | `tests/support/*.h` 可能触发 `verify_rst_n_wiring.sh` 等 | V17：确认 `verify_rst_n_wiring.sh` / `verify_header_self_contained.sh` / `verify_public_api_visibility.sh` 对该头零误报（含触发 token 检查） |
| 边界 | 删夹具后 `verify_axi_window_overlap_guard.sh` 的 CONSUMER 清单/自测循环同步 | In Scope 4 + V14：同步删除该脚本的 matrix 夹具接入与自测循环项（G7/G8 对剩余 4 组件仍有效） |
| 边界 | 基线 SHA 必须取删除前 commit | V15：若公告批未提交则先提交公告批，删除前父提交作 `<固定 SHA>` |
| 执行顺序 | 与 #1/#3 共享 `docs/CHANGELOG.md` 等 | 见下「推荐执行顺序与冲突面」 |

## 推荐执行顺序与冲突面

- 本稿**独立**于 `fabric-window-target-2026-12` / `axilite-crossbar-fabric-migration-2026-12`（无硬前置），可并行；
  但**公告批（第 0 批）MUST 独立成 commit 且早于任何物理移除 commit**。
- **共享文件串行清单**：`docs/CHANGELOG.md`（三份均追加条目，本稿需追加两处：公告 + 移除）· `.rddf/checks/public-api-surface.md`（本稿 #4 行/新增移除行；#1 新增公开符号）·
  `tests/test_interconnect_fabric.cpp`（本稿换 golden include；#1 加 kErr 用例）· 根 `AGENTS.md` 计数锚点（本稿多 Δ；#1 `PAIRS` +1）。
  ⇒ 串行落盘；后落者先 `rebase` 再重算锚点 Δ。

## 架构依据

- **ADR-094 §8.1（逐符号就绪）**：§7.1 的「4 符号同生共死」由逐符号就绪取代；#4 `AxiLiteMatrix2x2` 就绪（继任者 `MemMappedFabric<2,2,32,1,32,4,FabricLite2x2Map,Axi4LiteAdapter<32,32,4>>` · ADR-101 V6 等价判据 · `test_interconnect_fabric` 双后端 · capability 覆盖由本 change spec delta 撤销 · 产品消费端片 1 已迁 `b01dbff2`）；
- **ADR-094 §8.2.2（下游窗口明示豁免 · 仅 #4）**：2026-12-29 用户签批明示豁免 #4 的下游窗口等待期（不冒称自然届满；#1–#3 仍受原规则）；
- **ADR-094 §8.2.3（G6-D2c 硬前置公告）**：任何物理移除改动开始前（同一 change 第 0 个独立文档批/commit，或先行独立文档批）须更新 `public-api-surface.md` #4 行迁移指引 + 新增 `docs/CHANGELOG.md` 当日公告（不回改 2026-12-25 历史段）；
- **ADR-094 §8.2 G6-D2a / G6-D2b**：V6 golden 冻结为 test-only golden（`tests/support/` · 原名/类体逐字 · 不进 `include/` · 不登记公开符号）；spec delta A/B 两通道（Requirement 完整重述保非 matrix Scenario；`## Purpose` 两处归档后手工更新，严禁 `--skip-specs`）；
- **ADR-094 §8.2 原子迁移面（G1–G12）**：探针 2 条（`removed include` + `nofile include/axi4/axi4_lite_matrix.h`）、锚点 Δ、G12 台账。

## 范围

- **In Scope**（固定文件集合 · 如实现需新增文件 MUST 先更新本表）：
  1. **前置公告（第 0 批 · 独立 commit · 先于任何物理移除 commit）**：`public-api-surface.md` 的 **#4 行**迁移指引改指 `MemMappedFabric<2,2,32,1,32,4,FabricLite2x2Map,Axi4LiteAdapter<32,32,4>>` + `size`/`prot` 迁移注意
     （仅改 #4 行；不写粗体 `**移除**`/`**改名**`/`**物理删除**`；#1–#3 行与 §7.1 表不动）；`docs/CHANGELOG.md` 新增当日 dated 公告条目（不回改 2026-12-25 历史段）；
  2. 删 `include/axi4/axi4_lite_matrix.h`；撤 `tests/test_axi_lite_matrix_2x2.cpp`（17 `DUAL_BACKEND_TEST_PAIR`）与 ctest target；
  3. `tests/support/legacy_axi_lite_matrix_golden.h`（原名 `axi4::AxiLiteMatrix2x2` / 类体逐字冻结，文件头注 test-only）；`tests/test_interconnect_fabric.cpp:16` 换 include（其余对照代码零改动）；
  4. 撤 3 个 window-overlap matrix 夹具 + `scripts/verify_axi_window_overlap_guard.sh` 接入清单；
  5. spec delta A 类（`openspec/specs/axi-interconnect-routing/spec.md` 3 条 Requirement 完整重述：`:54-84` 删 `:70-71` 整句；`:255-316` 删 `:257` 合称 + 整条删理由第 3 条 `:281-289` 并重排编号；`:318-337` 删 `:318-322` 与 Scenario `:331`；`rv32i-mmio-channel/spec.md:14-44` 同型句改端口契约描述，保留全部非 matrix Scenario；delta 正文不写 change 名）
     + B 类 `## Purpose` 两处（`axi-interconnect-routing` `:15` 对象清单 + `:48-50` 维护者 MUST 删已删测试文件引用；在 `openspec archive` 之后手工写；严禁本 change 用 `--skip-specs`）；
  6. 锚点按 Δ 同步：`example-only-headers.tsv` / `verify_example_only_headers.sh` Δ−1 · `port-naming-exempt.tsv` 77 行 + `verify_port_naming.sh` Δ−77 ·
     `input-port-required-registry.md` 删 matrix 行 · `public-api-surface.md` 剪弃用行→移除行（**新行 MUST 带 `**移除**` 记号**，首格同时含符号名与完整路径）+
     `public-api-removals.tsv` 2 条探针（`EXPECTED_PROBES` Δ+2 / `EXPECTED_REMOVAL_ROWS` Δ+1）·
     `CTEST_TOTAL` Δ−1 · `VERILATOR_E2E_TOTAL` Δ−1 · `DUAL_BACKEND_PARITY_TOTAL` Δ−1 · `DUAL_BACKEND_PARITY_PAIRS` Δ−17 · 根 `AGENTS.md` 非锚点表 `tests/test_*.cpp` Δ−1 / `non-perf` Δ−1；
  7. G12 文档/台账：`include/axi4/AGENTS.md`（`:103,:127,:158` 等 + grep 命令）· `examples/riscv-mini/AGENTS.md:356` · `examples/riscv-soc/src/soc_product_face.h:30` 历史注释 ·
     `.rddf/checks/port-naming-registry.md:74` · `.rddf/checks/axi-interconnect-residuals-backlog.md` 残留⑭（`:30-49`）+ 残留⑯（`:57-59` 三行，两处「3 组件」→「2 组件」）· `docs/CHANGELOG.md` 移除条目。
- **Out of Scope**：#1–#3 的弃用/缺口 · `AxiLiteCrossbar` / `AxiInterconnect4x4`（须先按 ADR-094 D1:45 另立 ADR）· D1 对类 1/2/3/5 的冻结表述 ·
  `include/axi4/interconnect_common.h`（`AxiLiteMapWindow` 保留，`AxiLiteCrossbar` 仍引用）· 其它 legacy 头。

## 关键场景

- **GIVEN** 移除后 · **WHEN** `grep` 全仓 `AxiLiteMatrix2x2`（剥注释与字符串后）· **THEN** `include/` / `src/` / `examples/` 引用为 0（历史注释清单逐条裁定）。
- **GIVEN** `test_interconnect_fabric` · **WHEN** 用 test-only golden 副本跑双后端 · **THEN** V6 golden 判据全绿；副本不在 `include/**`、未登记公开符号表。
- **GIVEN** spec delta 归档后 · **WHEN** 检查 `axi-interconnect-routing/spec.md` · **THEN** 无 matrix 义务、非 matrix Scenario 标题仍在、Purpose `:15`/`:48-50` 旧引用 0 命中。
- **GIVEN** 前置公告批 · **WHEN** 检查活账 #4 行 / CHANGELOG · **THEN** 迁移指引已指向具体继任者、CHANGELOG 有当日条目（且 2026-12-25 历史段未改）。
- **GIVEN** 移除批 · **WHEN** 跑相关护栏（`verify_public_api_visibility.sh` / `verify_example_only_headers.sh` / `verify_port_naming.sh` / `verify_axi_window_overlap_guard.sh` / `verify_input_port_required_registry.sh` / `verify_test_counts.sh` / `verify_rst_n_wiring.sh` / `verify_interconnect_fabric_boundary.sh` 及其 `--self-test`）· **THEN** 全绿。

## Why

`AxiLiteMatrix2x2` 与 fabric 继任者已并存且等价证据齐备（ADR-101 V6），片 1 产品消费端已迁移完毕（`b01dbff2`）；ADR-094 §8 已签批「逐符号就绪 + #4 下游窗口明示豁免」。
继续保留该头/专门单测/spec 义务/77 条命名豁免/3 个夹具与 ADR-094 §7.1 的退役路径和 ZERO-DEBT 政策冲突。本稿按 ADR-094 §8 的 V12–V17 与 G1–G12 执行**独立移除 change**，并先发前置公告不让下游踩空。

## What Changes

1. 第 0 批公告（前置）：活账 #4 迁移指引 + CHANGELOG 当日公告（不回改历史段）；
2. 删头 + 撤专门单测/target + 撤 3 个 overlap 夹具与 guard 接入；
3. 新建 test-only golden 副本并换 `tests/test_interconnect_fabric.cpp` include（原类体逐字，防漂移以固定 SHA 同规则 diff 证据）；
4. spec delta A（3+1 条 Requirement 完整重述）归档 + B（Purpose 两处）归档后手工更新；
5. 锚点 Δ 同步（探针/豁免/计数/非锚点表）+ G12 文档台账同步。

## Acceptance

> 基线：开工时记录 `<BASE>`；锚点按 **Δ 增量 + 开工基线重算**。**公告前置（AC1）MUST 在任何物理移除改动前完成。**

- [ ] **V12 取代落盘核**：ADR-094 §7.1 4 行就绪矩阵表体逐字未变；#1–#3 弃用/缺口与 D1 类 1/2/3/5 冻结表述未变（本 change 零改动）。
- [ ] **V13 就绪 + 豁免 + 公告前置**：ADR-094 §8.2.1 五项证据指针齐；公告前置批完成：`public-api-surface.md` #4 行迁移指引已更新（仅 #4 行，无粗体 `**移除**`）+ `docs/CHANGELOG.md` 当日 dated 公告（2026-12-25 历史段未改）。
- [ ] **V14 移除完整性**：`include/axi4/axi4_lite_matrix.h` 不存在；`tests/test_axi_lite_matrix_2x2.cpp` 与 ctest target 已撤；剥注释与字符串后 `include/`/`src/`/`examples/` 引用为 0；
  **历史引用裁定表**逐条列出（至少：`public-api-surface.md:131` · `docs/usage_guide/02-component-design.md:1062` · `.rddf/roadmap/soc-bus-changes-2026-11.md:387-388` ·
  `docs/CHANGELOG.md` 历史条 · ADR-073/077/081/087/094/101 历史句），逐条标「保留（历史）/ 改写」；3 个夹具 + `verify_axi_window_overlap_guard.sh` 接入与自测循环项已撤；
  锚点 Δ 同步（example-only −1 · port-naming −77 · 探针 +2（`removed` + `nofile` 各 1，**新行带 `**移除**` 记号**、首格含符号名与完整路径）· `EXPECTED_REMOVAL_ROWS` +1 ·
  `CTEST_TOTAL` −1 · `VERILATOR_E2E_TOTAL` −1 · `DUAL_BACKEND_PARITY_TOTAL` −1 · `DUAL_BACKEND_PARITY_PAIRS` −17 · 非锚点表 −1/−1）；G12 文档/台账（含残留⑭ `:30-49`、残留⑯ `:57-59`）同批同步；
  **公告 commit 早于删除 commit**（两 commit 摘要 / `git log` 证据）。
- [ ] **V15 V6 golden 持续（含防漂移 · 一次性证据）**：`tests/support/legacy_axi_lite_matrix_golden.h` 存在、原名/类体逐字；**test-only 文件头注释置于 `#pragma once` 之前**；
  两侧同规则处理（统一从 `#pragma once` 起逐字节，或两侧同剥文件头注释块）后与 `git show <固定 SHA>:include/axi4/axi4_lite_matrix.h` diff 为空
  （`<固定 SHA>` = **删除前父提交**，在 verify 报告中钉死；证据归档，**不新增永久护栏**）；`test_interconnect_fabric.cpp:16` 换 include；`test_interconnect_fabric` 双后端绿；
  `tests/support/` 不新增 ctest target；副本不在 `include/**`、未登记公开符号表。
- [ ] **V16 spec delta（通道正确 + 完整重述 + 可执行顺序）**：顺序 = ① `verify_openspec_delta.sh`（**active 时**）绿 → ② `openspec archive`（严禁 `--skip-specs`）→
  ③ `## Purpose` 两处手工更新 → ④ 归档后 grep 证据。A 类 Requirement delta 完整重述并保留全部非 matrix Scenario（`axi-interconnect-routing` 3 条 + `rv32i-mmio-channel` 1 条），
  归档后**义务条款 + Purpose `:15`/`:48-50` 无 matrix 义务 / 旧引用**、保留 Scenario 标题仍在；grep 允许命中仅 `spec.md:37` 由来叙事；`test_axi_lite_matrix_2x2.cpp` 0 命中。
- [ ] **V17 未越界**：`include/axi4/axi4_lite_slave.h` / `axi_to_axilite.h` / `axi_lite_crossbar.h` / `axi_interconnect_4x4.h` 仍在；#1–#3 与 `AxiLiteCrossbar` / `AxiInterconnect4x4` 零改动；
  `tests/support/legacy_axi_lite_matrix_golden.h` 不触发 `verify_rst_n_wiring.sh` / `verify_header_self_contained.sh` / `verify_public_api_visibility.sh` 误报；
  `ctest -LE perf` 零回归 + 相关护栏及其 CI 实跑 `--self-test` 档位全绿。
- [ ] **V18 回填 ADR-094 元数据 `AC 映射`**：归档后回填 ADR-094 元数据 §8 的 V12–V17 → 本 change AC 编号 与 `关联 change` 指针。

## Capabilities

- **delta**: modified axi-interconnect-routing
  **语义要求**: 移除 `AxiLiteMatrix2x2` 相关义务（Purpose 对象清单 · 4 对 · 低有效复位合称 · 专门单测文件；含 Purpose 归档后手工更新），保留 `AxiInterconnect4x4` 条款与全部非 matrix Scenario。
- **delta**: modified rv32i-mmio-channel
  **语义要求**: 「与 `AxiLiteMatrix2x2` 的 `m0_*` 同型」句改为端口契约描述（不引用将消失的符号），保留全部 Scenario。
- **新增 capability**：无。

## Impact

- **正面**：已就绪的 `AxiLiteMatrix2x2` 完成退役（ZERO-DEBT 收口）；V6 golden 判据保持可重跑；#1–#3 与类 3 资产零影响。
- **负面 / 风险**：大批锚点/探针/文档台账同步（G1–G12）；test-only golden 性质需评审明示（探针 scope 仅 `include`）；
  漏改锚点 ⇒ 护栏转红（缓解：Δ 清单 + 全量 ctest/护栏）；仓外下游未经新公告前移除的风险（缓解：第 0 批公告硬前置）。
- **不授权**：不移除 #1–#3，不移除 `AxiLiteCrossbar` / `AxiInterconnect4x4`，不改 D1 冻结句。
