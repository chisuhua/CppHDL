# ADR-089 —— 层次化形态的**交付证据义务**：两形态产物面 MUST 有可审计证据

- **Status**: **Accepted**（2026-12-13 **用户签批** · 起草同日完成 oracle ×2（首轮 REJECT 6B → 复审 APPROVE）· critic ×1（APPROVE_WITH_CONDITIONS · 0 BLOCKER · 7 SF + 2 NIT 全部吸收））
- **Date**: 2026-12-13
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-061（两作用域端口表）· ADR-066（父侧落点 / 扇出）· ADR-072 D1-c（manifest 只覆盖顶层端口表）· ADR-074（RTL 验证单一真相）· ADR-077 V5（riscv-soc 34 端口契约）· ADR-078（双产品线划分）· ADR-088（stream 产品线）
- **关联 change**: `openspec/changes/archive/2026-12-13-hier-delivery-evidence-2026-12/`（2026-12-13 归档 · tasks 10/10 · 验收 8/8 pass · 交付证据 `evidence.md`；上游提案 `stream-soc-integration-gate-2026-12` 的 P2 已回填为「已收口」）*（2026-12-13 收口回填 · 无决策变更）*
- **AC 映射**: **V1** → change **V1**（spec delta 可 grep + 作用域守恒）· **V2** → **V4**（3 个欠账单元的字面量端口表）· **V3** → **V6**（证据块 7 项 + HEAD 可归属）· **V4** → **V7**（触发面**机器侧** = 发射层路径命中 `G3c`；「评审门」半条按本 ADR D4 明文保持**无机器阻断**）· **V5** → **V3**（判别力：`--self-test` 16/16 · 含新增 12/13/14）*（2026-12-13 收口回填 · 无决策变更）*
- **审稿指针**: `.rddf/reviews/ADR-089-hierarchical-two-form-delivery-gate.md`

---

## 1. 背景与问题

A1 缺陷（2026-12-12 · change `stream-interface-hw-and-soc-2026-12` 归档后）暴露的是**判据面**问题：

- 同一设计，扁平产物 `checks=8 fails=0`，层次化产物 `checks=4 fails=8` ⇒ 缺陷**只在层次化形态暴露**；
- 根因 = 父侧 inline `ch_in` 声明了却无 `assign` ⇒ 读 0 ⇒ 静默错值（A1 形态）；
- 修复已收口（`82fc96d4` + `2e7bc5d9`），复发防护判据资产亦已交付（提案 `stream-soc-integration-gate-2026-12` 的 P1：⑩ 零驱动门 / ⑪ 列守恒 / 成本闸门分类器 · `a03eb5f1` / `26846bb3`）。

**缺口在「交付义务」这一层**：

- 护栏**存在**：`scripts/verify_examples_rtl_sim.sh` 同时跑两形态（③ 发射 · ⑥ 跑 TB（**断言等式在 ⑥**）· ⑧ 端口表（同源一致性）· ⑧′ 形态 · ⑨ C++ 侧 `interp_checks` 等式 · ⑩ 零驱动），CI step `Verify examples RTL simulation (independent Verilog TB)`（job `pr-verilator-fast`）会跑它。
- 但 **capability `rtl-hierarchical-output` 没有交付义务**：它只有「层次化产物 MUST 与扁平产物**等价**（可机械判定）」这条抽象要求，没有规定「交付单元 MUST 交两形态证据」。
- 而归档门（`rdd-builder/phase3_archive.sh::archive_gate_check`，ADR-0035）**只读** verifier 的 verdict cache（`.rddf/state/verifier/.ac-verdict-<change>.json`），**不跑**本护栏（本 ADR 已核对实现，非转述）。
- ⇒ ⇒ **归档可以完全绕开形态判据**，只要该 change 的 AC 没写这一条。A1 就是这样归档的。

⇒ 结论：要补的不是「护栏」，而是「**交付时必须有可审计的两形态证据**」这条义务。

## 2. 决策

### 2.1 **D1** = 作用域用机械定义；判据集 = G3a 全套（含**真正手推**的端口表）

**作用域（机械）** = 「**在 `.rddf/checks/examples-rtl-sim-targets.tsv` 中有独立 `kind=hier` 登记行**的交付单元」。当前 4 个：

| 交付单元 | 登记行 | `min_checks` | 手推端口表现状 |
|---|---|---|---|
| `riscv-mini` | `riscv-mini-rv32i-soc-hier` | 24 | ✅ R8′（53 根 · 字面量 tuple） |
| `riscv-full-soc` | `riscv-full-rv32i-soc-hier` | 8 | ❌ **欠账** |
| `stream-mini` | `stream-mini-rv32i-soc-hier` | 8 | ❌ **欠账** |
| `stream-full-soc` | `stream-full-rv32i-soc-hier` | 8 | ❌ **欠账** |

- **`examples/riscv-soc`（`tb_riscv_soc`）的排除条件（可判定）**：它 `kind=soc` 且 `emitter_args` 含 `--hierarchical`，但**没有**独立 `kind=hier` 行、**也没有扁平对照行** ⇒ 不属「两形态交付单元」。
  ⚠️ **不要**把它归给 ADR-077 V5：V5 的主语是 `Rv32iCoreComplex` **子 module** 的 34 端口表，**不覆盖**该单元的**顶层**端口表（10 根 · `docs/adr/ADR-077` V1 与 `.rddf/checks/soc-rtl-expectations.md`），且该顶层表在 `soc-rtl-expectations.md` 里明写「权威 = `manifest.port_table[]`，与产物**同源**」（⇒ 不提供独立判据）。
  **一旦它为层次化形态取得独立登记行（含扁平对照），本 ADR 自动适用于它**（无需修订本 ADR）。
- ⚠️ 因此本 ADR 的标题与正文一律用「**两形态交付单元**」，不用「四条产品线」——后者不是机械定义。

**判据集（G3a 全套 · 全部落在既有护栏上）**：

1. **两形态 TB 断言等式**：`RESULT: checks=N fails=0`（`N` == 登记 `min_checks` 的**等式**语义由 capability `examples-rtl-sim-coverage` 定义，本 ADR **引用不复述**）；
2. **顶层端口表 == 手推期望集**（**条件义务**）—— ⚠️ **必须独立于产物**：`⑧` 比较的是 `manifest.port_table[]` 与 `top.v`，**两者由同一次发射产生** ⇒ 它是**同源一致性检查**，**不**承担「端口面正确性」。手推义务由 R8 / R8′ 的机制承担（`verilator --json-only` 提取 + 脚本内**字面量 tuple**）。**该单元存在手推期望集时适用**；不存在时，该单元的义务降为 ①③④，且 MUST 以条目形式**登记欠账**（V2），**不得**因为「四行 `verified`」当作已满足；
3. **层次化形态非退化**（≥ 2 module 且含根 `top` · ⑧′）；
4. **产品级零驱动门 == 基线**（⑩ · 双向等式）。

**载体纪律**：**不新建**护栏入口、**不新建**第二套判据实现。
⚠️ 「扩期望语料」的实际含义 = 把 R8′ 的**单 emitter 硬编码块**（`scripts/verify_hierarchical_rtl.sh` 的 `$RV32I_HIER_EMITTER` + 一个字面量 tuple）
**参数化成「每单元 (emitter, tuple)」表** ⇒ 这是**既有判据的参数化**，不是第二套实现；3 个欠账单元的字面量 tuple MUST 手推（禁抄产物输出）。

### 2.2 **D2** = 落点 = capability Requirement + verifier AC 判据；**证据必须可审计**

- 载体 = **`openspec/specs/examples-rtl-sim-coverage/spec.md`**（该 capability 的 Purpose 已含「登记与**自证**契约」；
  `rtl-hierarchical-output` 保留它对**被判定性质**（等价性 / 端口 / 形态）的定义，**不**加交付过程义务 —— 否则超出其 Purpose 边界）。
- 增**一条** Requirement + 1 Scenario，正文**逐字内联 4 个 target 名**（范围名单先例 = `rtl-hierarchical-output/spec.md:811`），
  **不内联 `min_checks` 数值**（登记值以 `.rddf/checks/examples-rtl-sim-targets.tsv` 为唯一真相；内联 = 第二份可变副本），
  并内联**生效日期 2026-12-13**：本义务**只**适用于该日期之后**新交付 / 新改动**的交付单元（spec 本身无时间语义 ⇒ 豁免必须写在 Requirement 正文，不能只写在本 ADR）。
- **证据形态（可审计 · 四条同时满足）**：
  1. `git rev-parse HEAD` 的 sha；
  2. **两支护栏各自的退出码**：`verify_examples_rtl_sim.sh` 与 `verify_hierarchical_rtl.sh`；
  3. 两形态 `RESULT:` 判定行 + ⑧′ / ⑩ 判定行**原文**；
  4. **端口表手推比对判定行原文**（R8 / R8′ 载体）+ 该脚本退出码。
  四项 MUST 落进 change 目录下的日志文件（或 `.rddf/reviews/` 的报告正文），由 AC 记录**日志路径**；`引不出路径` = 未取证。
- **不动**归档门实现（见 §3-C：那是**范围约束**，不是「技术上 B 更优」）。

### 2.3 **D3** = 边界（按**期望源**切，不按「行为/形态」切）

- **本证据义务保**：两形态 TB 的 `fails=0`（断言等式）+ 产物面（端口表手推 / 形态非退化 / 零驱动）。
- **数值期望的手推义务不在本义务内**：归各线期望源（`.rddf/checks/examples-rtl-expectations.md` 与 golden manifest / ADR-088 的交付 Requirement）。
  ⇒ ⇒ 消掉「本义务判形态不判行为」与「`fails=0` 是行为」的字面矛盾。
- **测试 DUT 语料不在范围内**，定义用**登记桶**而非目录：`tests/hier_rtl_products` 走 `verify_hierarchical_rtl.sh` 的 R1–R9；本 ADR 只认 `kind=hier` 登记行。
- **存量**：§2.2 的生效日期条款是豁免载体；同时 V2 要求把 3 个欠账**登记成可追踪项**（不许因为「今天绿」而当作已满足）。

### 2.4 **D4** = 触发面补一条：**触及发射层的 change**

- 只改**发射层**（`src/hierarchy_*.cpp` / `src/hierarchy_*.h` / `src/codegen_verilog.cpp` / `include/hierarchy_*.h`）的 change（不碰任何产品目录）
  ⇒ MUST 至少给**一个**两形态交付单元的两形态证据。
  ⚠️ 枚举用 **glob** 而非逐文件：发射实现实际 include 了 `src/hierarchy_chain.h` / `hierarchy_port_check.h` /
  `hierarchy_signal_map_check.h` / `hierarchy_synth_count.h`（`src/hierarchy_verilog.cpp:18-22`）⇒ 逐文件枚举会漏。
- 理由：A1 的机制在共享发射层；否则「改发射层却不碰产品」正好绕过所有产品级 AC。
- 与 §3-D 的关系：D 的**论据**（机制在发射层）成立，但结论（只钉 stream 双线）不成立 ⇒ 本 ADR 用**触发面**消解，而不是缩作用域。

### 2.5 **D5** = 与既有规范的两处显式消解

1. **lint 义务不冲突**：`openspec/specs/rtl-hierarchical-output/spec.md` 既有条款禁「用 `-Wno-fatal` 或任何 `-Wno-<单项>` 规避 lint」；
   ⑩ 的调用是 `-Wno-fatal -Wwarn-UNDRIVEN`，用于**采集 UNDRIVEN**，与 R1 的产物 lint **是两次独立调用**。
   Requirement 正文 MUST 写明：「⑩ 是独立采集调用，不构成对该条款的规避」。
2. **不改变既有 ADR**：ADR-061 / 066 / 072 D1-c / 074 / 077 V5 / 078 均不受影响；ADR-074「单一真相」被**强化**（判据源仍是既有两支护栏 `verify_examples_rtl_sim.sh` + `verify_hierarchical_rtl.sh`，**不新建第三支**）。

## 3. 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **A 只留 CI / 文档措辞** | ❌ 拒 | 现状即如此，A1 已证明**可绕过**（归档门不看 CI 跑过什么） |
| **B Requirement + verifier AC 判据 + 可审计证据**（本 ADR） | ✅ **采纳** | 零机制成本；判据源单一；证据可审计（HEAD + 退出码 + 原文）；不动归档门 |
| **C 接进归档门机制**（`archive_gate_check` 跑本护栏） | ❌ 拒（**范围约束**，不是技术劣势） | 归档门在 `rdd-workflow`（**仓外**）⇒ 跨仓改动；本 ADR 的范围不含跨仓机制。⚠️ 承认：B 在结构上**无法阻止**「change 不写该 AC」的绕过（见 D4 的补丁，仍非机器阻断）。**重开条件**：若诉求升级为「不可绕过」⇒ C 的**范围过滤版**（仅当 change 触及产品/发射层路径时跑）严格优于 B，另立决策。 |
| **D 只钉 stream 双线** | ❌ 拒 | 论据（机制在共享发射层）成立，但推出的应是「触发面含发射层」（已收进 D4），而不是缩作用域 ⇒ 只钉双线会留下其它线同型静默错值的路 |
| **E 覆盖所有层次化产物（含测试 DUT）** | ❌ 拒 | 测试语料判据是 R1–R9（另一套目的）；并入会造第二套判定标准。⚠️ 如实登记代价：唯一现成的手推端口表恰在测试语料机制里 ⇒ 本 ADR 的做法是**复用其机制**（R8/R8′），不是复用其语料 |
| **F 以「逐拍等价」当交付证据** | ❌ 拒 | 它比较**同源两份产物**，对该族缺陷结构性失明；且是测试资产，不是交付面判据 |
| **G 把 `⑧` 当「手推期望」**（原稿写法） | ❌ 拒 | 事实错误：manifest 与 `top.v` 同源 ⇒ 发射底座算错时两侧一起错 |

## 4. 后果 / 代价

**正面**：形态缺口在交付时可见；判据与证据形态统一；verifier 的 AC 有可审计凭据；`⑧` 的角色被如实降级（一致性检查），不再冒充正确性判据。

**负面（必须正视）**：

- **3 个单元的端口表手推期望是欠账**（full-soc / stream-mini / stream-full-soc）⇒ 本 ADR 生效后**首轮交付即需补齐**，否则 V2 不成立；
- 每次交付多跑两形态 TB（全量护栏当前 ≈ 5.5 分钟；⑩ 单项 0.57s × 6 target）；
- 「评审门」不是机器阻断 ⇒ 仍存在「change 不写 AC」的绕过路径（D4 只缩小不消除）；
- **已知残留（共享实现不在 D4 触发面）**：改 `include/chlib/**` / `include/cpu/**` / `src/lnode/**` 同样能改变某交付单元的两形态行为，但既不「改交付单元」也不「触及发射层」⇒ 其两形态回归由 CI 的 `Verify examples RTL simulation` step 承担；**若 CI 被绕过，本义务与 CI 同时失效**。不把它们纳入 D4 的理由：等于「几乎所有 change 都要交两形态证据」，与 §4 的成本面不相称。
- **本义务的废止 / 收窄**：走 ADR 修订流程（修订或取代本 ADR）+ spec 同步；不存在「悄悄失效」的通道。

**风险与对冲**：

| 风险 | 对冲 |
|---|---|
| 欠账被当成「已满足」（今天四行 `verified`） | V2 要求把 3 个欠账**登记成条目**（不是「绿即已满足」）；判定依据是「手推 tuple 是否存在」 |
| 证据可复制（旧日志冒充新交付） | HEAD + 退出码 + 日志路径三者绑定（D2）；AC 记录路径，verifier 复核 sha |
| 基线条目变成「例外垃圾桶」 | 双向等式（失效也红）+ 每条的「按设计」理由（⚠️ 现为注释形态，结构化 schema 属后续改进） |
| 判据因工具语义漂移静默失效 | ⑩-a flag 语义探针每次自证 |
| `fails=0` 被当成「行为正确」 | D3 明确：数值期望手推义务归各线期望源 |

## 5. Verification（前瞻验收判据 · AC 映射见元数据）

- [ ] **V1** **`openspec/specs/examples-rtl-sim-coverage/spec.md`** 正文**可 grep**：含 4 个 target 名 + 生效日期 2026-12-13 + 「⑩ 是独立采集调用」句（**不**内联 `min_checks` 数值）；
  门 = `scripts/verify_openspec_delta.sh`（**不是** `openspec validate --strict` —— 后者不在 CI 门内）。
- [ ] **V2** **3 个欠账闭合**：`riscv-full-soc` / `stream-mini` / `stream-full-soc` 各有**字面量**端口表期望（机制同 R8′），
  且护栏据它判定通过；欠账在修完前 MUST 以条目形式登记（不是「四行 verified 即满足」）。
- [ ] **V3** **4 个在册 `kind=hier` 交付单元**的证据块各含：`HEAD` sha · 护栏退出码 · 两形态 `RESULT: checks=N fails=0` · ⑧′ 判定 · ⑩ 判定
  （这 4 个单元都是 `kind=hier` ⇒ ⑩ 必跑；若将来某单元同时有 `kind=soc` 平级行，两行结果**单列**，不得互相代证）。
- [ ] **V4** 触发面：一个**只**改 `src/hierarchy_verilog.cpp` 的 change（或投毒副本）⇒ 其 AC MUST 出现「至少一个单元的两形态证据」；
  缺失时评审拒收（**评审门**：无机器阻断，靠 verifier 报告判定）。
- [ ] **V5** 判别力（护栏侧，已被自检覆盖，本 ADR 只要求它保持）：删一条「驱动父侧 inline 输入」的 `assign`（自检投毒 24）⇒ ⑩ 红；
  `lint_off UNDRIVEN`（投毒 23）⇒ 红；`--self-test` 全绿。

## 6. 已排除的替代方案

- **把 ⑧ 称作「手推期望」**：§3-G（同源事实）。
- **以「两形态逐字节相同」当判据**：层次化产物本就多 module；等价性只在「顶层可见行为」上定义。
- **以 manifest 扩面替代手推期望**：ADR-072 D1-c 明确 manifest 只覆盖顶层端口表，且它同源，解决不了语义错误。
- **把 `-Werror-UNDRIVEN` 写进本 ADR**：实测（verilator 5.048）该 flag **抑制**告警 ⇒ 门恒绿；本 ADR 只引用护栏现行实现，不复述 flag 组合（避免第二份真相）。
- **改归档门（C）**：见 §3-C —— 是**范围约束**，且保留「诉求升级为不可绕过」时的重开条件。
