---
evidence: probe:.rddf/reviews/ch-verif-stream-family-2026-12-arch-review.md
---

# 待 architect 裁决清单（2026-12-31 · ch-verif-stream-family-2026-12 归档后）

> **定位**：只列「事实 / 选项 / 影响面 / 建议」，**不做决定**；裁决权在 architect（+ 用户）。
> **来源**：change `ch-verif-stream-family-2026-12`（已归档
> `openspec/changes/archive/2026-12-31-ch-verif-stream-family-2026-12/`）的 critic 第 1 轮审稿
> `APPROVE_WITH_CONDITIONS`（0 BLOCKER · `mergeable: yes`）中 **2 条 SHOULD_FIX 未做项**
> + **1 条验证建议 backlog 项**（全文见 `.rddf/reviews/ch-verif-stream-family-2026-12-arch-review.md`）。
> **状态**：全部**不阻断**（变更已归档；无 open change）。

| # | 项 | 类型 | 优先级 | 归属 |
|---|---|---|---|---|
| ~~A-1~~ | ~~流族「复位清在途期望」口径三处不一致~~ | SHOULD_FIX #1（措辞） | 中 | ✅ **已闭合**（2026-12-31 · 见下） |
| ~~A-2~~ | ~~裁决 C 未进 ADR 链（ADR-035 dated Amends 缺位）~~ | SHOULD_FIX #3（决策载体） | 中 | ✅ **已闭合**（2026-12-31 · 见下） |
| ~~A-3~~ | ~~「根组件自有 >64 位 `ch_out`」无回归用例~~ | 验证建议 / backlog | 低 | ✅ **已补**（2026-12-31 · 见下） |

---

## A-1 · 流族「复位清在途期望」口径三处不一致 ⇒ ✅ **已闭合（2026-12-31）**

**已落地（选 A · 纯文字）**
- `docs/adr/ADR-105-ch-verif-stream-family-traffic-generator.md:127`：措辞收窄为
  「`notify_reset()` 清 BFM 在途**激励**（producer `queue_`）/ `observed_`/`observed_count_` + 握手游标；
  `StreamScoreboard` 无 reset 钩子 ⇒ 期望不由复位清；初始/空闲复位可跨复位交付；中段在途复位 ⇒
  `finalize()` 照常抛 `protocol_error(stream-count)`（无特殊豁免）」+ 行尾 dated 修订注。
- `docs/architecture/ch-verif-traffic-library-contract.md` §10.2：同口径「复位口径（ADR-105 D3 修订 · 2026-12-31）」bullet。
- oracle round1 REJECT（F-1..F-6）→ 闭合复审 APPROVE；critic **APPROVE**（0 BLOCKER）。
- 审稿记录：`.rddf/reviews/ADR-035-verilator-backend-v2.4.md`。

---

## A-2 · 裁决 C 未进 ADR 链（ADR-035 dated Amends 缺位） ⇒ ✅ **已闭合（2026-12-31）**

**已落地（纯文档）**
- `docs/adr/ADR-035-verilator-backend.md`：修正审计链加 v2.4；末尾新增
  `## v2.4 补丁（2026-12-31 · architect · 用户裁决 C · 64-bit 端口上限只查顶层端口）`
  （P64-1 / 出处（design §13）/ 逐条决策 / 三方案取舍 / 后果代价（含观测盲区）/ 文档同步遗留 / Verification）。
- **未改代码注释**（已留痕）：错指 `§M1.7 (R3)` 的精确清单 = `src/core/verilator_backend.cpp:555,892`、
  `tests/test_verilator_backend.cpp:695`（后续小修）；`:127,1154` 指 cache key **禁改**。
- `docs/usage_guide/05-verilator-backend.md:140` 旧口径未改（已留痕，后续同步）。
- oracle 闭合复审 APPROVE；critic **APPROVE**（0 BLOCKER）。审稿记录：`.rddf/reviews/ADR-035-verilator-backend-v2.4.md`。

---

## A-3 · 「根组件自有 >64 位 `ch_out`」子形态无回归用例 ⇒ ✅ **已补（2026-12-31）**

**事实（可取证）**
- 既有 `WideSignalRejection`（`tests/test_verilator_backend.cpp:701`）用的是**无归属节点**
  （`ch_out<ch_uint<128>>` 顶层裸节点 ⇒ `get_parent()==nullptr` ⇒ `descendant_owned=false` ⇒ 被拒）。
- 裁决 C 的「顶层」判定 = `owner != nullptr && owner->parent() != nullptr` ⇒ 后代；
  **根组件自有**宽 `ch_out`（`owner != nullptr` 且 `owner->parent()==nullptr`）路径**无用例覆盖**
  （critic 代码审阅确认逻辑正确，仅无用例）。

**已补（2026-12-31）**
- `tests/test_verilator_backend.cpp` 新增 `TEST_CASE("VerilatorBackend - WideSignalRejection
  (root-component-owned port)")` + `RootWidePortDut`（根组件自有 `ch_out<ch_uint<128>>`）：
  `try_initialize` ⇒ `PortBitwidthOverflow` · `port_access_snapshot()` 空。
- 实跑：该 TEST_CASE 3 assertions PASS；`ctest -R "^test_verilator_backend$"` → PASS（214s）；
  `verify_rst_n_wiring` / `verify_test_counts` / `verify_dual_backend_parity` rc=0。
- ⚠️ 注：`try_initialize` 的 `compile_and_load` 在 `build_port_access_table` **之前**跑 ⇒ 该设计
  仍会先尝试 verilator 编译（`sim_main.cpp` 的 QData cast 报错 ⇒ 非致命 CHWARN）⇒ 最终仍由
  `PortBitwidthOverflow` 拒收（与既有 `WideSignalRejection` 同路径）。

---

## 附：非 architect 的小项（不在本清单裁决内 · 已记录）

- 3 项 perf 负载型失败未重跑（`perf_subprocess_isolation` / `perf_regression` / `perf_three_way`；
  load ~20 时）— 已记 `.rddf/checks/ch-verif-verification-evidence.md`。
- `verify_public_api_visibility` rc=1 基线（两条已归档 change 缺「## 用户可见变更」段）— 范围外。
- 能力落点偏差：4 条 ADDED 合入 `ch-verif` 而非新建 `ch-verif-stream` 能力目录
  （delta 落在 `specs/ch-verif/spec.md`）— 已注明于归档 tasks 9.3。
