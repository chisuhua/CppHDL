# ADR-095 审稿报告

- ADR: `docs/adr/ADR-095-examples-interconnect-protocol-demos.md`
- 日期: 2026-12-18
- 角色: architect

## oracle（第 1 轮 + 增量闭合复核）

- **第 1 轮**：REJECT（见 ADR-094 审稿报告的 F-01～F-11；本 ADR 相关项 F-01 BLOCKER / F-02 / F-08 / F-09 / F-11）。
  - F-01（BLOCKER）：纳入 `CH_TRACKED_EXAMPLE_TARGETS` 却把 `.rddf/checks/examples-rtl-sim-targets.tsv` 列为不做
    ⇒ 与 `verify_examples_rtl_sim_coverage.sh` ① 守恒冲突（CI 红）。
  - F-02：TL-C/CHI 示例拓扑表述含糊 ⇒ 统一为点对点独立通道链路。
  - F-08：漏 `examples/.non-product-lines`、根 AGENTS 四锚点/主程序计数/体积上限、CMake 头部计数注释。
  - F-09：emit smoke 无机器入口、未钉死 `rtl_emit/cli.h` 契约。
  - F-11：未禁 `TEST_CASE` / `examples/interconnect/tests/`。
- **修订后增量复核**：F-01～F-11 **全部 CLOSED**，无新 BLOCKER；`判定: APPROVE`（ADR-095）。

## critic（第 1 轮 + 闭合复审）

- **第 1 轮（arch 档）**：REJECT（mergeable: no · scope_exceeded: false；见 ADR-094 审稿报告）。
  - 涉及本 ADR 的 SHOULD_FIX：
    - SF3：emit-only smoke 载体二选一（「或 CTest」）⇒ 未钉死单一入口/CI 挂点。
    - SF4：未写 `run_all_ported_tests.sh` 运行时预算登记影响。
  - NIT：审稿指针/AC 映射待回填。
- **修订处置**：
  1. SF3：D2/V4 钉死唯一载体 `scripts/verify_examples_interconnect_emit.sh`（循环全部示例 `--emit-rtl --out`，`--self-test`
     悬空输入/未具名端口投毒），挂 `ci.yml` + `guard-reachability.md` 双向登记。
  2. SF4：D2 增运行时预算条（默认沿用 `TIMEOUT_SECONDS`；实测超默认预算 MUST 在
     `.rddf/checks/runtime-budget-registry.tsv` 新增 `guard-example` 行，ADR-085 D4 口径）。
  3. NIT：审稿指针/关联 change 已回填。
- **闭合复审（第 2 轮）**：**未执行** —— critic subagent 返回 `Model unavailable: opencode/iceman-contributor-free`
  （调用失败不重试，按降级路径处理）。

## 降级自检（architect 内置清单，代替 critic 闭合复审）

⚠️ 未启用 critic 闭合复审（原因：network/model unavailable）—— 已用内置自检清单代替；不将「不可用」当作通过。

**architect 产出形态契约 · 必备四要素**
1. 元数据：齐（Status/Date/Author/Parent/关联 change backlog/AC 待回填/审稿指针）。
2. 选项对比表 ≥3 行：齐（4 决策点共 12 行，含结论+理由）。
3. 独立「后果 / 代价」章：齐（正面/负面风险/回滚）。
4. Verification 前瞻可勾选判据：齐（V1–V6）。

**arch 档审稿判据摘要**
- BLOCKER 四类：无冲突未走取代；有备选/取舍/回滚；无自相矛盾（emit-rtl 标题/正文已统一；`tests/**` 例外已写明）；
  未决项为 backlog/待回填且明示。
- SHOULD_FIX 六类：正文 ~150 行、决策密度足够；无过程日志；有独立后果章；Verification 前瞻；元数据未膨胀；单决策主题
  （示例集形态与验证/登记口径）。
- 结论：自检通过；ADR Status 转 **Proposed**（待用户签批），并在 Metadata 注明 critic 闭合复审降级情况。

## 2026-12-18 dated addendum（G2）审稿补记

- 变更：V5 的 `WSkid` 措辞由「新参可带默认值保持源码兼容」改为指向 ADR-094 §6.2「必填 `rst_n`、无默认值」。
- oracle：随 ADR-094 §6 addenda 同轮审（首轮 AF 全闭 → 增量复核 APPROVE；G2 已核实两个既有 call site 均有 `rst_n`、`stream_fifo(input, flush)` 重载存在，无冲突）。
- critic：**未执行**（`Model unavailable: opencode/iceman-contributor-free`）→ 按降级路径以 architect 内置自检清单代替（必备四要素齐、无自相矛盾、决策陈述未稀释）。


## 2026-12-28 治理对齐批复审（oracle 第 6 轮 + critic 第 1 轮）

- **批次**：`adr-092-102-governance-alignment-2026-12`（主审账本 = `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7–§8）。
- **oracle（arch 档 · 第 6 轮 · 用户 2026-12-28 明确批准）**：判定 **REJECT**（6 BLOCKER B1–B6 + 6 SHOULD_FIX + 文档卫生项）⇒ 已同批处置（账本 §6.2）。
- **critic（arch 档 · 第 1 轮）**：**APPROVE_WITH_CONDITIONS**（`mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER** · 2 SHOULD_FIX（均范围外，登记 backlog）+ 2 NIT）⇒ 判定与处置见账本 §8。
- **本 ADR 本批落笔**：6 条 checkbox 收口 + AC 映射字段行。
