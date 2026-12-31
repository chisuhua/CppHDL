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
| A-1 | 流族「复位清在途期望」口径三处不一致 | SHOULD_FIX #1（措辞） | 中 | architect（改 ADR-105 / 契约 §10 正文） |
| A-2 | 裁决 C 未进 ADR 链（ADR-035 dated Amends 缺位） | SHOULD_FIX #3（决策载体） | 中 | architect |
| ~~A-3~~ | ~~「根组件自有 >64 位 `ch_out`」无回归用例~~ | 验证建议 / backlog | 低 | ✅ **已补**（2026-12-31 · 见下） |

---

## A-1 · 流族「复位清在途期望」口径三处不一致

**事实（可取证）**
- `docs/adr/ADR-105-ch-verif-stream-family-traffic-generator.md:127`：「复位行为沿用 `MemMappedBfm`
  钩子：`notify_reset()` 清空在途期望与握手游标；`set_reset_state(true)` 期间豁免保持类判据」。
- `docs/architecture/ch-verif-traffic-library-contract.md:198`（MemMapped 家族）：「复位 | 清空在途队列、
  待发响应与 `valid`…」。
- 实现（`include/ch-verif/ch_verif_stream.h`）：`StreamProducer::notify_reset()` 清 BFM 在途**激励**队列
  （`queue_`）+ 握手游标；`StreamConsumer::notify_reset()` 清 `observed_` + 游标；
  `StreamScoreboard` **无** reset 钩子、**不**清期望 —— 且 `tests/test_ch_verif_stream_fetchdata.cpp`
  的期望在复位脉冲**之前**登记 ⇒ 依赖「期望跨复位存活」。
- 已同步（本轮）：`StreamConsumer::notify_reset` 注释 + change design §4.4（`notify_reset` / `idle()` 行）。

**选项**

| 选项 | 做法 | 代价 |
|---|---|---|
| **A（建议）** | 收窄 ADR-105:127 / 契约 §10 措辞为「`notify_reset()` 清 BFM 在途**激励**队列与握手游标；`StreamScoreboard` 期望**不**由复位清（跨复位期望登记是合法场景；中段复位残留期望 ⇒ `finalize()` 判 `stream-count` 为**预期行为**）」 | 纯文字 · 零代码 |
| B | 给 `StreamScoreboard` 加显式 `reset()` / `clear()` 钩子供测试侧中段复位时调用 | 新公开 API + 用例 + 重建复跑（5 个流族双后端 target） |

**建议**：A。**影响面**：仅 ADR-105 与契约 §10 两处文字。

---

## A-2 · 裁决 C 未进 ADR 链（ADR-035 dated Amends 缺位）

**事实（可取证）**
- 用户 2026-12-31 裁决 C（`openspec/changes/archive/2026-12-31-ch-verif-stream-family-2026-12/design.md`
  §13）：`VerilatorBackend` 的 64-bit 端口上限放宽为**只查顶层端口**（`src/core/verilator_backend.cpp`
  的 `build_port_access_table` + `emit_sim_main_postlude` · `tests/dual_backend_fixture.h::max_top_output_bitwidth`）。
- 该上限是 backend 的 standing 契约（影响所有设计）；但 ADR 链上没有它的修订记录 —— 目前出处仅：
  change design §13（归档后属过程产物）· 根 `AGENTS.md` VERILATOR BACKEND RULES ·
  `include/core/verilator_backend.h` 注释 · `src/core/verilator_backend.cpp` 注释（引 `ADR-035 §M1.7 (R3 fix)`）。
- ⚠️ 另发现：`docs/adr/ADR-035-verilator-backend.md` 正文**并未载明** 64-bit 端口上限
  （其 M1.7 是「cache key 扩展（R4）」）⇒ 代码注释引的 `§M1.7` 在 ADR 文档里对不上。
- 对照：同 change 的 ADR-104 走了完整「Amends ①–④ + dated 修订注」流程。

**选项 / 建议**
- **建议**：architect 在 ADR-035 补一段 **dated Amends**（口径 = 只查顶层端口；引 change
  `2026-12-31-ch-verif-stream-family-2026-12` design §13 为裁决出处；注明顶层宽端口仍拒 +
  后代宽 `ch_out` 跳过 + 回滚路径）。
- 代价：只改 ADR 文字（可顺带订正代码注释的 `§M1.7` 指向）。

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
