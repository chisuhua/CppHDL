# P4 决策记录：stream 线维持并行轨（不替换 legacy）

- **日期**：2026-12-15
- **角色**：architect（记录者）· 决策授权：用户（`question` 选择 A）
- **性质**：**决策记录**（不是新 ADR；不修改任何已签批 ADR）
- **关联**：
  - 前置条件清单与证据 = `.rddf/roadmap/stream-soc-integration-track-2026-12.md` §7.1（planner 交付 · 2026-12-15）
  - 证据汇总输入 = `.rddf/handoffs/p4-legacy-replacement-preconditions-2026-12-15.md`（`a66ac52e`）
  - 既有决策 = `docs/adr/ADR-088-stream-bus-product-line.md` D2（并行轨）· D1（legacy 冻结 golden）
  - 边界 ADR = `docs/adr/ADR-086-...` D1（就地替换须受控修订）

## 1. 决策（用户拍板 · 2026-12-15）

1. **维持 ADR-088 D2 并行轨**：legacy full SoC（`AxiInterconnect4x4`）与 stream SoC 并存；本线**不就地替换 legacy**。
2. **不启动 ADR-086 D1 受控修订**，**不退役** `test_full_interconnect.cpp` 的 U6；不为此批 930 断言回归预算。
3. **P4 关闭**：§7.1 的 10 条前置条件清单作为**长期备查**（不设定期复核；触发条件见 §3）。
4. **无新 ADR**：方向 = 既有 ADR-088 D2 的维持，不构成新决策/决策反转；故不触发 ADR 编写与 oracle→critic 审定链。

## 2. 依据（证据面）

- §7.1 中 8/10 条已闭合：同固件整机跑通（A2 归档）· 封装三钩子（A3 归档）· DECERR/trap/复位/golden 差分 ·
  两形态交付证据 · 故意差异 Δ1–Δ4 登记 · 地址表 N==S · 单引擎单表 · 全量回归 270/270。
- 另 2 条非技术缺口：#9（本决策）· #10 多 outstanding master（设计 §2.5 I2 明确不做）。
- 替换的代价面（ADR-088 §3 选项 A）：踩 ADR-086 D1 ⇒ 须受控修订 + U6 退役 + 930 断言重回归面；当前无功能必要性。
- ADR-088 D2 的成立前提（legacy 需长期保留 + 双份维护成本已接受）**仍成立**。

## 3. 重新开启的条件（触发即回到 architect 走 ADR 流程）

满足任一条件时，本决策的「维持并行」前提被推翻，MUST 重新评估（不得在 builder 侧静默逐步替换）：

1. ADR-088 D2 的前提之一不再成立（legacy 不再需长期保留，或双份维护成本不再被接受）；
2. 出现外部兼容义务，要求对 `kReserved` 的 legacy 挂死语义做变更（ADR-088 §3 选项 A 的前提）；
3. 发生必须单产品线的维护性/一致性事件（例如 stream 与 legacy 地址语义分叉导致用户事故）。

## 4. 后续

- **planner**：把 `stream-soc-integration-track-2026-12.md` §7.3 的 P4 出口标为「已关闭（维持并行 · 2026-12-15 裁定）」，
  并在 §7.2 记下三问的裁定结果（并行 / 长期备查 / 不做替换）。
- **architect / 用户**：无当前待办；触发 §3 条件时重开。
- **builder**：无当前待办（P4 不产生实现 change）。
- 其余 stream 剩余项不变：P3-② 首次真实 IP 接入登记（未来义务）· 跨仓 backlog（归档门读证据）。

## 5. 说明（为何无 oracle / critic）

本记录**未新建 ADR、未修改任何已签批 ADR、未反转既有决策**（ADR-088 D2 原样维持），
也不落入 `arch_paths` 的架构文档范围 ⇒ 属治理/决策留痕（`.rddf/reviews/`），不适用 ADR 的 oracle→critic 审定链。
若将来按 §3 重开并起草 ADR 修订 ⇒ 届时按 architect 的固定审查配对走 oracle → critic。
