---
name: hier-delivery-evidence-2026-12
priority: P1
source: ADR-089（Accepted · 2026-12-13 · 交付证据义务）+ A1 归档绕过的实测教训 + metis 1 轮处置
phase: phase-6
category: process
type: process
状态: implemented
状态依据: >-
  2026-12-13 归档（`openspec/changes/archive/2026-12-13-hier-delivery-evidence-2026-12/` · tasks 10/10）·
  验收报告 `.rddf/reviews/hier-delivery-evidence-2026-12-verify.md`（8/8 pass · archive-ready）·
  交付证据 `…/hier-delivery-evidence-2026-12/evidence.md`（HEAD 可归属 · 两护栏 rc=0 · 4 单元两形态）·
  spec Requirement 已并入 `openspec/specs/examples-rtl-sim-coverage/spec.md`（生效 2026-12-13）。
created_at: 2026-12-13
evidence: probe:scripts/verify_examples_rtl_sim.sh
---

# Improvement: 层次化两形态交付单元 MUST 交可审计证据（落 ADR-089）

**主题**: 真层次化 RTL 输出（成层粒度由用户显式声明 · 默认 inline · 与扁平逐字节一致）
- **关联 ADR**: `docs/adr/ADR-089-hierarchical-two-form-delivery-gate.md`（Accepted · 本提案**只执行，不再论证**口径）
- **上游提案**: `stream-soc-integration-gate-2026-12`（P1 已交付判据资产；本提案承接其 P2 的落地）
- **审稿指针**: `.rddf/reviews/ADR-089-hierarchical-two-form-delivery-gate.md`

**delta**: added examples-rtl-sim-coverage
**语义要求**: 两形态交付单元 MUST 提交可审计的产物面证据 | 适用于 examples-rtl-sim-coverage 登记表中 status=verified 的 kind=hier 行（riscv-mini-rv32i-soc-hier、riscv-full-rv32i-soc-hier、stream-mini-rv32i-soc-hier、stream-full-rv32i-soc-hier），生效日期 2026-12-13（只约束此后新交付或新改动的交付单元）。证据 MUST 含 git HEAD sha、两支护栏 verify_examples_rtl_sim.sh 与 verify_hierarchical_rtl.sh 的退出码、两形态 RESULT: checks=N fails=0、端口表手推判定、⑧′ 形态判定、⑩ 零驱动判定、工作树干净声明；以「跑过了」或「人工确认」代替者不构成证据。⑩ 的 -Wno-fatal -Wwarn-UNDRIVEN 调用是独立采集调用，不构成对既有 lint 条款（禁 -Wno-fatal 或任何 -Wno-单项）的规避。内联的 target 名集合 MUST 与 .rddf/checks/examples-rtl-sim-targets.tsv 的 kind=hier 集合双向相等。 | verifier 按 AC 收取两形态证据 | 交付单元（status=verified 的 kind=hier 行）被交付 | 证据块 7 项齐备且 HEAD 可归属

## 架构依据

- 口径与取舍**全部在 ADR-089**（D1–D5 / §3 / §4 / V1–V5）：作用域 = 有独立 `kind=hier` 行的交付单元（当前 4 个）；
  判据 = G3a 全套；载体 = capability Requirement + verifier AC；不改归档门（跨仓）。
- 本提案只补 ADR 尚未落地的那一半：**可 grep 的规范文本** + **唯一缺失的独立判据**（3 个单元的可机判手推 tuple）
  + **证据块的具名载体**。本提案**不**重述 ADR 的论证。

## 范围

**In Scope**（5 项）：

1. **spec delta**：`examples-rtl-sim-coverage` 增 1 条 Requirement + 1 Scenario，正文内联 4 个 target 名、
   生效日期 `2026-12-13`、「⑩ 是独立采集调用，不构成对既有 lint 条款的规避」；**不内联 `min_checks` 数值**
   （tsv 为唯一真相）；并加一条机判子句：**内联 target 集合 MUST == tsv `kind=hier` 集合**（防第 5 个单元静默漏掉）。
2. **R8′ 参数化 + 覆盖守恒**：`verify_hierarchical_rtl.sh` 从「单 emitter + 单 tuple」改为「(emitter, tuple) 表」；
   emitter/产物参数**从 tsv 的 `emitter` / `emitter_args` / `tb` 列派生**（不再写第二份）；
   新增**双向覆盖守恒**（tuple 键集合 == `kind=hier` 行集合；检查数 == 登记锚点；未知单元 fail-closed）
   + **路由自证**（每个单元各打印一条判定行，总数 == 单元数）。
3. **3 个单元的可机判手推 tuple**：`riscv-full-soc` / `stream-mini` / `stream-full-soc`。
   ⚠️ 事实更正：三者**已有手推推导**（`.rddf/checks/examples-rtl-expectations.md` 的 9 / 53 / 9 根表），
   缺的是**有序字面量 tuple**（R8′ 可比对形态）⇒ 本项 = 把推导固化成 tuple + 推导指针，**禁抄产物输出**。
4. **证据块的具名载体**（替代原稿的 `ASP` 占位）：
   - `.rddf/checks/stream-soc-integration-gates.md` 增 `GATE: G3c bash scripts/verify_hierarchical_rtl.sh`
     + 一行 `EVIDENCE:`（字段清单）；该文件已是机器可读单一真相（`select_integration_gates.sh` 直接读）；
   - **人读模板只留一处**（`docs/developer_guide/` 下一节），不在 spec 正文重复；
   - 证据块 7 项：`HEAD` sha · 两支护栏退出码 · 两形态 `RESULT:` · 端口表判定 · ⑧′ · ⑩ · 工作树干净声明。
5. **期望源修订 + 上游回填**：`examples-rtl-expectations.md` 的 `riscv-full-soc`「权威」列不再写 manifest（同源）；
   `stream-mini` 折叠表展开或明示「tuple 为权威、本表为组视图」；归档时回填上游提案 `残余`（P2 → 已收口）。

**Out of Scope**：

- 归档门机制（`rdd-workflow` 跨仓）· 共享实现（`include/chlib/**` 等）触发面 · 测试 DUT 语料
  · `examples/riscv-soc`（无独立 hier 行；取得即自动纳入，见 ADR）
- 门定义 `RULE: PATH` 对 `src/hierarchy_*.h` 的窄口（未命中 ⇒ 全量兜底，安全但非显式）⇒ 只登记，不在本 change 出口
- `verify_examples_rtl_sim.sh` 头注释「21 条」的历史注释债 ⇒ 登记，不属本 change

**降级路径**（不拆 change 时）：机制（In Scope 1/2/4）先落；tuple 允许分两批（mini 双线 → full 双线），
每批落地时 V4 只对已批单元成立、其余单元在**覆盖守恒**下判红（不允许「静默跳过」）。

## Why

判据资产已齐（⑩ / ⑪ / 成本闸门 · `a03eb5f1`），缺两样：① **义务没有可 grep 的载体**（spec 无此 Requirement）
② **唯一独立于产物的端口面判据只覆盖 riscv-mini**。本 change 把这两样补齐。

⚠️ **本 change 不关闭 A1 的绕过**：归档门仍不读该义务；「不可绕过」需 ADR-089 §3-C 的重开条件（另案（backlog：归档门读取交付证据义务）· 触发面 = ADR-089 §3-C 的重开条件）。

## What Changes

- `openspec/changes/<name>/specs/examples-rtl-sim-coverage/spec.md`（delta，经 archive 合并进主 spec）。
- `scripts/verify_hierarchical_rtl.sh`：R8′ 参数化 + 覆盖守恒 + 路由自证 + 每单元 tuple 字面量（4 个）。
- `.rddf/checks/stream-soc-integration-gates.md`：`GATE: G3c` + `EVIDENCE:` 行。
- `docs/developer_guide/`（一处）：证据块人读模板。
- `.rddf/checks/examples-rtl-expectations.md`：full-soc 权威列订正 + stream-mini 表口径声明。

## 验收标准

- [ ] **V1 spec delta 可 grep 且作用域守恒**：`openspec/changes/<name>/specs/examples-rtl-sim-coverage/spec.md` 含
      4 个 target 名 + `2026-12-13` + 「⑩ 是独立采集调用」；`scripts/verify_openspec_delta.sh` PASS；
      **且** delta 内联的 target 集合 == tsv `kind=hier` 集合（双向，机判）。
      另设后置项：archive 后主 spec 已合并（复核命令 + owner 写进 evidence.md）。
- [ ] **V2 覆盖守恒（机制）**：`verify_hierarchical_rtl.sh` 的 tuple 键集合 == tsv `kind=hier` 行集合（双向）；
      实际检查数 == 登记锚点；未知单元 `exit 1`；每个单元各有一条判定输出（路由自证，总数 == 单元数）。
- [ ] **V3 参数化后的判别力**：`verify_hierarchical_rtl.sh --self-test` PASS，且**新增至少一条**针对新单元
      （或路由）的投毒（改/删一条 tuple 端口名 ⇒ 必红）；不得以「只跑 riscv-mini 的旧投毒」充当。
- [ ] **V4 三个 tuple 是手推且可审计**：每条 tuple 内有**推导指针**（源文件 + `__io` 行区间 + 规则
      「`top_<成员名>` · 声明序 · +框架 2」）；删/改任一端口名 ⇒ 必红（按批覆盖，见降级路径）。
- [ ] **V5 期望源已订正**：`examples-rtl-expectations.md` 的 full-soc 权威列不再引 manifest；
      stream-mini 表标明「tuple 为权威 / 组视图」；`grep -n` 可定位两处。
- [ ] **V6 证据块可产出且可归属**：`openspec/changes/<name>/evidence.md` 含 7 项（`HEAD` · 两退出码 ·
      两形态 `RESULT:` · 端口表判定 · ⑧′ · ⑩ · 工作树干净声明）；块边界 = 该单元 `info <target>` 行起；
      **性质 = 自我适用**（证明能产出），不宣称对未来 change 强制。
- [ ] **V7 绑定面存在**：`stream-soc-integration-gates.md` 有 `GATE: G3c` 与 `EVIDENCE:` 行；
      `select_integration_gates.sh --self-test` 对发射层路径命中 **G3b + G3c**。
- [ ] **V8 上游回填**：`stream-soc-integration-gate-2026-12` 的 `残余` 更新（P2 → 已由本 change 收口 + change 名）。

## Acceptance

同 `## 验收标准`（判据只维护一处；本节为 brainstorm HARD-GATE 的固定段名，内容不复制）。

## Capabilities

- **承载 capability** = `examples-rtl-sim-coverage`（**不新增 capability**）。
- **MUST**：判据只由既有两支护栏承担；证据绑定 `HEAD`，且 `HEAD` 只在工作树干净时有效（证据同时记录
  `git status --porcelain` 为空；被验 sha 之后只允许 docs-only 提交）。
- **MUST**：3 个 tuple 的手推性由**推导指针**承担（第三方可按源重推），不以「与产物无派生关系」自证。
- **MUST NOT**：新建第三支护栏 / 第二套判据实现；把 `⑧`（manifest vs 产物）当手推期望；
  在 spec 正文内联 `min_checks` 数值；用计数（投毒条数）当判据。

## Impact

- **影响面**：spec delta + `verify_hierarchical_rtl.sh`（参数化/守恒/路由自证）+ 门定义（G3c/EVIDENCE）
  + 期望源订正 + 一处人读模板；**不改产品行为**。
- **成本**：`verify_hierarchical_rtl.sh` 从 1 个产品发射变 4 个（各自二进制 + 发射 + `verilator --json-only`），
  `--self-test` 同步增加 ⇒ **改前/改后墙钟 MUST 实测并写进 evidence.md**（不写预估；若逼近 CI job 30 min 上限 ⇒ 登记）。
  ⚠️ 原稿把 `verify_examples_rtl_sim.sh` 的 5.5 分钟当作增量，属**归因错误**（它本来就每个 PR 都跑）。
- **已知残留（如实登记）**：① 本 change 不关闭 A1 绕过（评审门）；② 共享实现触发面不在 D4；
  ③ `RULE: PATH` 对 `src/hierarchy_*.h` 的窄口（靠 fail-closed 兜底）；④ `verify_examples_rtl_sim.sh:45`
  的「21 条」注释债。

## metis 结论

**metis 1 轮（2026-12-13 · 预算 1/1）** —— 处置如下（未采纳项写明理由）。

| # | metis 指出的问题 | 处置 |
|---|---|---|
| 1 | `ASP` 无定义、无承载者 | ✅ 换成具名载体：`GATE: G3c` + `EVIDENCE:` 行（`.rddf/checks/stream-soc-integration-gates.md`）+ 一处人读模板 |
| 2 | Why 过度承诺「可执行」 | ✅ 改为「可 grep 载体 + 补齐唯一缺的独立判据」，并**单列**「本 change 不关闭 A1 绕过」 |
| 3 | 缺覆盖守恒（新单元静默不受检） | ✅ 新增 **V2**（双向集合 + 检查数 + 未知单元 fail-closed + 路由自证） |
| 4 | 「手推」不可判 | ✅ V4 改为**推导指针**（源 + 行区间 + 规则），删除「与产物无派生关系」自述 |
| 5 | 欠账策略未定 | ✅ 定 **无欠账**：hier 行无 tuple ⇒ 判红；ADR-089 V2 的「欠账条目化」在本 change 后无对象 ⇒ 已在 Impact 登记 |
| 6 | V4「演练」不可判 | ✅ 删除演练；改为 **V7**（门定义绑定 + 分类器 self-test 机判）+ 残留如实登记 |
| 7 | V1 判主 spec（验证时不存在） | ✅ 改判 delta 路径；主 spec 合并设为后置项（owner + 命令） |
| 8 | 证据块字段数 6/7 不一致、漏 ⑧′ | ✅ 统一 **7 项**（补 ⑧′），并定义块边界 |
| 9 | 证据不可归属（脏工作树 / 固定 work 根） | ✅ Capabilities 加「工作树干净」条件；原文承重、日志路径标注为非审计物（或 `RTL_SIM_WORK` 指 change 目录） |
| 10 | V5 拿计数当判据 + 自检条数漂移 | ✅ V3 改判 `--self-test` PASS（条数从脚本 PASS 行读，不写死）；注释债登记进 Impact |
| 11 | 成本归因错（5.5 min 是既有） | ✅ Impact 改为「`verify_hierarchical_rtl.sh` 改前/改后**实测**」 |
| 12 | 上游残项没人回填 | ✅ 新增 **V8**（回填 `stream-soc-integration-gate-2026-12` 的 `残余`） |
| 13 | 「3 个欠账」与事实不符 | ✅ 事实更正：三者**已有手推推导**，缺的是**有序字面量 tuple**（In Scope 3 已改写） |
| 14 | full-soc 期望源引 manifest（同源）与 ADR 冲突 | ✅ 新增 **V5**（权威列订正） |
| 15 | 53 行 tuple 双线复制 | ✅ 允许共享 profile，但**两侧仍各自比对**（V4 按批覆盖）；共享时加「两 tuple 逐字相等」判据 |
| 16 | 建议拆成两个 change | ❌ **不拆**（ADR 把 V1+V2 定为同一次落地）⇒ 采用 metis 的**降级路径**：机制先落、tuple 分两批，且每批不允许静默跳过 |
| 17 | Capabilities 段臃肿（ADR 的第三份副本） | ✅ 瘦身为 1 条承载 + 5 条纪律，口径指回 ADR |
| 18 | 用 tsv 作 emitter 单一真相 | ✅ 采纳（In Scope 2：emitter/参数从 tsv 列派生） |
| 19 | 门定义 `RULE: PATH` 窄口 | ✅ 只登记（Out of Scope + Impact 残留），不在本 change 出口 |
| 20 | 边界 B1–B12（新单元 / pending 行 / 顺序 / 发射失败 / 宽端口 / 时间窗…） | ✅ 由 V2（覆盖守恒 + fail-closed）、V4（顺序由声明序 + 推导指针）、V6（退出码原文）覆盖；pending 行与宽端口作为 spec 的作用域边界写入 Requirement 正文（V1 的 grep 词表含「`status=verified`」） |
