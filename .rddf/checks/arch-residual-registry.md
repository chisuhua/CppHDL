---
# ⚠️ 本文件是**活账**（★ 架构台账「已知残留」的**唯一真相**）⇒ ⇒ ⇒ 护栏
#    `scripts/verify_arch_ledger_residuals.sh` 对它做**双向 + 1:1**核对。
evidence: probe:scripts/probe_arch_ledger_residuals.sh
---

# 残留状态登记表（唯一真相）

> **权威**：本表是「哪些残留已闭口 / 未闭口 / 不做 / 已知」的**唯一登记处** ⇒ ⇒ ⇒
> 台账 §7 的状态格 MUST 以本表**确定性生成**的规范句开头 ⇒ ⇒ ⇒ 散文保留在规范句之后。
>
> ★ **列语义**：`台账` · `section`（台账内章节锚）· `id`（台账 `#` 列的**标签**，★ **不是**物理行号）
> · `状态`（枚举：`已收口` / `已裁决` / `不做` / `已知` / `未决`）· `日期`（`YYYY-MM-DD`
> ⇒ ★ **该状态在本台账**首次落账**之日**（★ **不是**归一化日期；★ 底层 ADR / 裁决**可能更早**
> ⇒ ⇒ 行 7 / 8 即此类 ⇒ ⇒ 证据列指向该 ADR）⇒ ⇒ 逐行锚点见
> `.rddf/reviews/arch-residual-registry-normalization-2026-11.md` §2）
> · `后缀`（★ **终态行 MUST 非空** ⇒ 否则同态同日的多行会生成**逐字节相同**的规范句 ⇒ 碰撞
> ⇒ ★ **无加粗 · 无反引号 · 不含证据路径**）
> · `闭口证据`（★ `path1,path2`：**半角逗号 · 无空格 · 无反引号 · 无空段 · 不重复**；
> archive 类 MUST 含 `proposal.md`）· `复核条件`（★ `未决` 行 MUST 非空）· `归属`（终态行填 `—`）
>
> ★ **键 = (台账, section, id)** ⇒ 同一台账的不同残留表里出现同号**不会**误配。

★ **architect 裁定（2026-11-07 · 归一化）**：模板 = `✅ 已收口（<日期> · <后缀>）` / `✅ 已裁决（…）`
/ `不做 ⇒ <后缀>` / `⚠️ 已知 ⇒ <后缀>` / `⚠️ 未决 ⇒ <后缀>` ⇒ ★ **行 14 = `已裁决`**（架构问题已由
ADR-062 §2.5 决策⑤ 裁决；★ **下游实现待办** ⇒ 故 `归属 = 下游` ⇒ ★ 这是「终态行 `归属` 填 `—`」的
**唯一例外**，已登记以免被当成格式错误改回）。
★ **行 20 的例外已消解（2026-11-10 · P5 归档）**：行 20 曾因「ADR-066 决策 ⑦ 不纳入 mem 端口
实参 ⇒ 归下游独立立项」而带 `归属 = 下游`（第二例外）⇒ ⇒ **P5 已实施并归档**
（`openspec/changes/archive/2026-11-10-mem-port-arg-cross-layer-2026-11`）⇒ ⇒ 行 20 改记
`已收口` · `归属 = —` ⇒ ⇒ ★ 本段（第二例外的登记）**仅作历史留痕** ⇒ ⇒ **行 20 已不再是例外**
⇒ ⇒ 若有工具按「行 20」判定例外 ⇒ ⇒ **该判定 MUST 一并订正**。

| 台账 | section | id | 状态 | 日期 | 后缀 | 闭口证据 | 复核条件 | 归属 |
|---|---|---|---|---|---|---|---|---|
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 1 | 已收口 | 2026-11-07 | P8 公共 helper 归档 | openspec/changes/archive/2026-11-07-p8-hierarchical-equivalence-public-helper-2026-11 | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 1b | 已收口 | 2026-11-07 | 语料级回归归档 | openspec/changes/archive/2026-11-07-hierarchical-corpus-regression-2026-11 | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 2 | 已裁决 | 2026-11-02 | ADR-060 §2.1 第四行 | docs/adr/ADR-060-hierarchical-port-policy-and-module-reuse.md | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 3 | 已裁决 | 2026-11-02 | ADR-058 §2.1 v2.3 | docs/adr/ADR-058-hierarchical-rtl-output.md | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 4 | 已收口 | 2026-11-06 | T3-005 实施后收口 | .rddf/reviews/T3-005-equivalence-debt-review.md | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 5 | 已收口 | 2026-11-06 | 端口命名护栏 | openspec/changes/archive/2026-11-06-port-naming-contract-guard-2026-11,scripts/verify_hierarchical_port_naming.sh | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 6 | 不做 | 2026-11-02 | 先用「每类型一份 module」 | — | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 7 | 不做 | 2026-11-02 | 框架本身单时钟域（ADR-008） | docs/adr/ADR-008-single-clock-domain-constraint.md | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 8 | 不做 | 2026-11-02 | ADR-024 已评估，另案 | docs/adr/ADR-024-blackbox-ip-integration-evaluation.md | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 9 | 已知 | 2026-11-02 | Verilator 等价性验证的排除项 | docs/adr/ADR-035-verilator-backend.md | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 10 | 不做 | 2026-11-02 | 需真实综合工具，超出本仓范围 | — | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 14 | 已裁决 | 2026-11-02 | ADR-062 决策⑤ | docs/adr/ADR-062-hierarchical-unit-interface-typing.md | — | 下游 |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 12 | 已收口 | 2026-11-02 | C0-0 spike 提取器 | scripts/lib/verilog_tree_extract.py | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 13 | 已收口 | 2026-11-06 | 随 T3-005 关闭 | openspec/changes/archive/2026-11-06-hierarchical-rtl-equivalence-2026-11 | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 11 | 已收口 | 2026-11-07 | P6 + P8 双立项归档 | openspec/changes/archive/2026-11-07-p6-hierarchy-friendliness-diagnosis-2026-11,openspec/changes/archive/2026-11-07-p8-hierarchical-equivalence-public-helper-2026-11 | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 15 | 已收口 | 2026-11-15 | 边级诊断粒度与观测载体归档 | openspec/changes/archive/2026-11-15-hierarchy-synth-diagnostic-granularity-2026-11 | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 16 | 已裁决 | 2026-11-08 | ADR-066 决策 ① 落点语义裁定 | docs/adr/ADR-066-hierarchical-parent-side-landing-semantics.md | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 17 | 已收口 | 2026-11-08 | 语料登记归因与 tripwire 同批修订 | openspec/changes/archive/2026-11-09-hierarchical-parent-side-landing-implementation | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 19 | 已收口 | 2026-11-08 | 路径 B 父侧落点网 + 产物可编译 | openspec/changes/archive/2026-11-09-hierarchical-parent-side-landing-implementation | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 20 | 已收口 | 2026-11-10 | P5 实施归档（三桶判定 + (ii) 支持 + en fail-closed + 归因分桶） | openspec/changes/archive/2026-11-10-mem-port-arg-cross-layer-2026-11 | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 21 | 未决 | 2026-11-10 | route (c) 字面同名当前不做 · 触发条件 = 用户在看到 manifest 产物后仍要求人眼可读 | — | 用户在看到 manifest 产物后仍要求人眼可读 ⇒ ⇒ 重开 route (c) 裁定 ⇒ ⇒ ⚠️ **2026-11-15 用户已确认「不要求」**（保持现状）⇒ ⇒ 仅在用户**再次**要求时重开 | architect |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 21b | 未决 | 2026-11-10 | 根端口裸名目标钉 · 随 route (c) 一并处置 | — | route (c) 重开时一并处置 ⇒ ⇒ ⚠️ **2026-11-15 用户已确认「不要求」**（保持现状）⇒ ⇒ 仅在用户**再次**要求时重开 | architect |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 22 | 已收口 | 2026-11-15 | 分析层前置校验（用户裁决 A） | .rddf/checks/decision-request-hierarchical-sibling-name-collision-2026-11.md,src/hierarchy_analysis.cpp,tests/test_hierarchy_analysis.cpp | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 23 | 已收口 | 2026-11-17 | 产品端口面收敛（ADR-072 D1-f：后代 `ch_out` 一律落体内 `logic` ⇒ 产品顶层 = 根自有 IO；端口面唯一权威 = manifest `port_table[]`） | openspec/changes/archive/2026-11-17-rtl-productization-surface-2026-11 | — | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 24 | 已知 | 2026-11-13 | ADR-035 判据 (b) 对带日期评审快照面永久失明 ⇒ 快照内的过期引用不被清零要求覆盖 | — | 新增评审快照 ⇒ ⇒ 或快照内出现面向读者的现行接口声明 ⇒ ⇒ 重开排除口径裁决 | architect |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 25 | 已收口 | 2026-11-21 | 口径已收敛（R2–R8 全套 = 专用 DUT 语料） · RV32I 产品级语料的顶层端口表已由 R8′ 接入手推期望集（34 根 · 唯一独立于产物的判据） · R6 的 4 条树结构不变量今天恒绿（未来回归防护 · 按裁决不单独立项） | openspec/changes/archive/2026-11-21-hier-rv32i-r8-port-table-2026-11,.rddf/checks/decision-request-hierarchical-rv32i-corpus-r2-r8-2026-11.md | RV32I 层次化产物的顶层端口面变化 ⇒ ⇒ 或「R2–R8 全套」的闭口口径再次需要调整 ⇒ ⇒ 重开本项 | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 26 | 已裁决 | 2026-11-20 | UART IRQ 零消费者 —— 作用域订正为「SoC 无 IRQ 汇聚通路」；库层 irq 是 in-force spec dual-backend-test-coverage 强制的行为覆盖载体 ⇒ 不删端口 ⇒ 缺口归 example 层 · ⚠️ 2026-11-20 用户追认（采纳推荐） | docs/adr/ADR-074-rtl-verification-single-source.md | SoC 引入 IRQ 汇聚通路（中断控制器 / 第三从口）⇒ ⇒ 或 SoC 顶层需要暴露该信号 ⇒ ⇒ 重开 SoC 的 IRQ 方案 | architect |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 27 | 已收口 | 2026-11-21 | SoC 顶层零消费的 timer_irq 占位端口已物理删除 · 顶层端口 14 → 13（框架 2 + 根自有 11）· 场景期望值逐字不变（checks=15 不变） | openspec/changes/archive/2026-11-21-soc-timer-irq-port-removal-2026-11,examples/axi4/axi_soc_example_top.h | SoC 需要真实的 Timer 外设 ⇒ ⇒ 重开 SoC 的 Timer 立项（届时 MUST 提供真实消费方） | — |
| docs/architecture/2026-11-02-hierarchical-rtl-output.md | 7 | 28 | 未决 | 2026-12-12 | 层次化形态 mini 变体行为分叉 —— 断点已推进到「`ic.m0` 的 AR 从未被接受」（响应侧 arready/rvalid/rdata 恒 0）· 机制**已定位**：`ic` 的 `m0`（master 腿）端口方向在层次化产物中**整体反转**（`ch_out` 的 `arvalid` 成了 `ic` 的 input · `ch_in` 的 `arready` 成了 `ic` 的 output）⇒ ⇒ 顶层遂把 dcache 的 `arready` 接给 `ic` 的 `arvalid` ⇒ ⇒ 同设计扁平 8/0 · 层次化 8/4 · ⚠️ **2026-12-12 第五刀三角核对**：前两版机制结论（「m0 腿方向整体反转」/「adapter 路径方向相反」）**均被证伪并撤回** —— 方向**无缺陷**（`m0_arvalid`=`ch_in` ← `dcache.ar_valid` :313；`m0_arready`=`ch_out` → `dcache.ar_ready` :329）⇒ ⇒ 真实机制 = **父侧 inline 输入零驱动**（flat 有 `assign top_dcache_unnamed_input_8 = top_ic_m0_arready` 与 `assign top_dslave_unnamed_input_10 = top_ic_dtcm_arvalid` · **hier 两条皆无**）⇒ ⇒ 落点 = 层次化发射层「父侧落点网改接 + 跨模块驱动 assign 抑制」组合 ⇒ ⇒ **M1 补线实验（2026-12-12）**：完整边集复算 = flat 18 条 / hier 0 条（整类缺失）⇒ 产物级补齐 18 条后**仍 `checks=8 fails=4`** ⇒ ⇒ **零驱动候选被证伪为 4 红的成因** ⇒ 机制**仍未闭合**⇒ 下一步 = 首个分歧轨迹；⇒ 18 条缺线本身是**独立的真实缺陷**（父侧 inline 消费者拿不到 layered 输出）⇒ 单独修复| — | **复核时机**：第 3 刀取得合法 flat/hier 对照轨迹后**立即复核**（状态**保持** `未决`）· **闭口条件**：修复归档 + stream mini **扁平与层次化均** `checks=8 fails=0` + 两形态顶层端口表**均为 53** + 回归控制绿 + mini `kind=hier` 行登记 ⇒ ⇒ **机制判明本身不触发状态迁移**（知道怎么坏 ≠ 已修好）· 裁决记录 `.rddf/reviews/hier-bundle-port-struct-verdict-2026-12.md` | architect |
