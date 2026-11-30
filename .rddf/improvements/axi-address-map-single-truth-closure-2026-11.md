---
name: axi-address-map-single-truth-closure-2026-11
priority: P1
phase: phase-6
category: axi4
type: tooling
状态: implemented
进度: '**2026-11-30 已完成并归档**：C0–C3 四批 + **T-A**（ADR-083 §6 第 7 条「文档形态收口」）
  + 归档前载体同步 ⇒ ⇒ 归档为 `2026-11-30-axi-address-map-single-truth-closure-2026-11`；
  verifier 验收 **PASS（AC1–AC8 + ADR-083 V1–V10 · 轮次 1/3）**；**零 delta** ⇒ 主 spec
  `axi-interconnect-routing` **逐字未变**；**零产品代码改动**。
  前置：✅ ADR-081 实现已落地（V9）· ✅ ADR-083 的 L1–L7 已收口。'
主题: 已知功能缺口清零
依赖: ADR-083（Accepted）· ADR-081（**实施顺序在前**）· ADR-078 D10 · capability `axi-interconnect-routing`
来源: Lite-X 互连调研（2026-11-29）的**建议 3**（声明式 region / 地址自动分配）⇒ 评估后**只取「护栏化」**部分
生成时间: 2026-11-29
evidence: probe:scripts/verify_address_map_single_truth.sh
roadmap_ref:
  project_id: 已知功能缺口清零
  phase: phase-6
---

# Improvement: 地址映射的**单一真相**收口（护栏为主 · 不引自动分配）

**主题**: 已知功能缺口清零

- **Status**: ✅ **已完成并归档**（2026-11-30 · change `axi-address-map-single-truth-closure-2026-11`
  的 C0–C3 四批 + T-A（ADR-083 §6 第 7 条收口）全部落地 ⇒ ⇒ verifier 验收 **PASS**
  （AC1–AC8 + ADR-083 V1–V10 · 轮次 1/3）⇒ ⇒ 归档为
  `openspec/changes/archive/2026-11-30-axi-address-map-single-truth-closure-2026-11`；
  **零 delta** ⇒ 主 spec 逐字未变 · **零产品代码改动** ⇒ ⇒ **无残余工作**）

> ⚠️ **为什么 type = tooling**：本项**不改任何产品代码**（不改地址布局 · 不改 `AddressDecoder` 实现 ·
> 不改 `SocCrossbarMap`）⇒ 只新增 1 条护栏 + 1 张登记表 + 1 行状态标注。
> ⇒ 归 `tooling` 桶，**不是** `refactor`（那会让 roadmap 把它排进「产品代码重构」）。

---

## 架构依据

**权威 = ADR-083（`docs/adr/ADR-083-axi-address-map-single-truth-closure.md` · Accepted · 2026-11-29）**。
**审稿记录** = `.rddf/reviews/ADR-083-axi-address-map-single-truth-closure.md`（oracle 2 轮 + critic 2 轮）。

⚠️ **事实表不在本文件重复**：**单一真相 = 已归档 change 的 `openspec/changes/archive/2026-11-30-axi-address-map-single-truth-closure-2026-11/design.md` §2 （14 条事实 · 2026-11-30 由 ADR-083 §1.1 下沉）**。
本项实施**实际用到**的是 **③④⑤⑥⑦⑨⑩⑫⑬⑭** —— ⚠️ 其中 **④⑤** 是 **D3（`AddressDecoder` 保留并登记）**的承重事实
（11 个片选 + 零生产消费者），**⑦** 是 **D2（不引自动分配）**的承重事实（既有 N 段零移动）。
⇒ ⇒ 读本文件时若只看「护栏」会误以为 D2/D3 无需事实依据。

### 裁决已落盘（**不再是待裁决项** · 内容详见 ADR-083）

| 决策面 | 裁决 |
|---|---|
| `AddressDecoder` | ✅ **保留并登记为 test-only**（**用户 2026-11-29 裁决 = ②**）|
| 生成 `SocCrossbarMap` | ❌ **不采纳**（会使 8 条断言恒真 ⇒ 静默削弱判别力 + 段↔从口位置耦合）|
| 自动空洞分配 | ❌ **不采纳**（既有 base/size 是**已登记的公开契约** + 下游期望值是**手推判据**）|
| 实施顺序 | **ADR-081 之后**（其发现式覆盖 + 反向面必须作用在最终形态的窗口表上）|

---

## Why

地址映射的「单一真相」在**生产路径上已经存在**（`rv32i_mem_map.h` + 核的 `in_mmio()` + `SocCrossbarMap` 的断言）。
⇒ ⇒ 真正的剩余缺口**只有两条**：

- **(a)「无登记」**：新增一个依赖 MMIO 地址的下游时，**没有任何机制**要求它登记 ⇒ 漂移无人拦。
- **(b)「检测偶然」**：既有判据只覆盖**被某条判据观测到的**地址。

⚠️ ⚠️ **本项的输入是【两套不同的集合】，MUST NOT 混用**（metis P0-2）：

| 集合 | 口径 | 规模（实测） | 服务的判据 |
|---|---|---|---|
| **S1 = 字面量依赖集** | 按 `0x8010` 字面量 grep（ADR-083 事实⑥） | **7 个文件** | **P1 / P1-b**（逐站点期望值比对）|
| **S2 = 符号引用集** | 按库层地址符号的引用（ADR-083 事实⑥ + D1-a 的 P2′） | **另一个 7 个文件 / ≈120+ 站点** | **P2′**（引用扫描）|

⚠️ 二者**只交 4 个文件** ⇒ ⇒ 工作量**不能**从 S1 推出（metis 实测）：
- **S2 会命中**：`address_decoder.h`（16–20 处）· `riscv-soc/src/rv32i_soc_top.h`（32 处）·
  `riscv-soc/tb_riscv_soc.cpp`（≥13）· `riscv-mini/src/rv32i_core_top.h`（2）·
  `riscv-mini/tests/test_riscv_tests_soc.cpp`（≈60，几乎全用 `ADDR_*`）·
  `test_rv32i_core_mmio.cpp`（3）· `test_rv32i_soc_dual_parity.cpp`（2）。
- **S2 命中不到**（只有字面量）：`tb_riscv_soc.sv` · `test_rv32i_hier_rtl.cpp` · `test_axil_mmio_master.cpp`。

⚠️ **本项不是「补一个缺失的真相」**，而是**把「偶然覆盖」升级为「系统性覆盖」** ——
且覆盖面**只到 S2 能命中的形态**（`ADDR_*` 别名口径见 L6；裸字面量是**盲区**，见下）。

---

## What Changes

| 面 | 内容 |
|---|---|
| **L0（形态裁决 · **已裁**）** | **纯脚本形态**：`scripts/verify_address_map_single_truth.sh`（bash 壳）+ `scripts/lib/address_map_single_truth.py`（分析器）⇒ ⇒ **不新建 ctest target** ⇒ **`CTEST_TOTAL` 不变**（理由：P1 的「按符号解析取值」在 C++ 侧也拿不到 —— 站点是**别的 TU 的局部量** ⇒ ctest 分支只多一个锚点而不多判别力）|
| **护栏（交付主体）** | P1（逐站点期望值比对 · 基准 = **手写**期望值）· P1-b（期望值 ↔ 表值一致性）· P2′（库层符号引用扫描 · 主判据）· P3（登记下游 MUST 用派生表达式）+ **两条反向判据**（登记集 == P2′ 命中集 · 陈旧行 ⇒ 红）+ **fail-closed**（表缺失/为空/`kind` 列缺失 ⇒ 红）|
| **登记表** | 新增 `.rddf/checks/address-map-sites.tsv`。**列** = `kind, 文件, 符号/行锚, 期望值, 对应库层表表达式`（**第 5 列按 `kind` 条件必填** · 见 L3）<br>**粒度 = 站点级**：**每处引用一行**（**MUST NOT** 退化到「每文件一行」—— 那会让 P1 退化成「文件里出现过这个值」）<br>**首建行数预算** = **≈120+ 行**（= S2 的站点数下界）|
| **排除（**派生**，不是脚本参数）** | 登记表里的 `kind=definition`（**库层表自身** `rv32i_mem_map.h`）· `kind=guard`（**分析器自身**）⇒ ⇒ **MUST NOT** 用 `--exclude` 之类的手写参数（与 D5 纪律 4「排除 MUST 派生」冲突）|
| **登记（公开面）** | `public-api-surface.md` 的「**新增公开符号**」章或「**状态标注**」章 +1 行「`AddressDecoder` 仅测试使用」（⚠️ **MUST NOT** 在「已移除」章 · **MUST NOT** 含 `**移除**`/`**改名**`/`**物理删除**` 三个粗体 token —— R2 行数锚点 33）|
| **登记（护栏可达性）** | `.github/workflows/ci.yml` 引用 + `.rddf/checks/guard-reachability.md`（**由 `--render` 生成 · 禁手改**）|
| **CHANGELOG** | ⚠️ **不新增条目**（本项**零用户可见变更**）⇒ 与 ADR-083 V6④「`docs/CHANGELOG.md` 无退役条目」一致；<br>但 change 自身的 `## 用户可见变更` 段 MUST **存在且写明「无」**（`scripts/verify_public_api_visibility.sh` 的 R1 要求该段非空）|

### `--self-test` 的**两张表**（MUST NOT 混成一体 · metis P1-10）

| 表 | 变异 | 注入点 |
|---|---|---|
| **A · 夹具投毒**（`--self-test` 实跑） | M1（未登记派生式引用 ⇒ 红）· M3（登记项改成通配 ⇒ 红）· M4（删登记项 ⇒ 红）· **schema 正反例**（缺列 / 第 5 列按 kind 缺失 ⇒ 红）| **`/tmp/opencode/` 的合成夹具树**（合成 `mem_map.h` + 1 站点 + 1 行登记）⇒ **不动真仓** |
| **B · 一次性真仓变异**（**不进** `--self-test`） | M2（登记期望值改成另一段基址 ⇒ 红）· M5（改 `kMmioBase` ⇒ 红，与既有判据同红）· M6（字面量站点改成另一段 ⇒ 红）· **M7（窗口值 ≠ 表值 ⇒ 编译必红 · 见 L5）** | **`cp -a` 到 `/tmp/opencode/…`**（含 `include/` + `examples/`）⇒ 结论落 **change 的 `design.md §4`**（照 ADR-081 的 `tasks.md:26` 形态）；生产路径 `REPO_ROOT` **硬编码** |

---

## Acceptance

**权威 = ADR-083 §5 的 V1–V9 + §5.1 映射**（本文件不复制判据细节，只列**本项的交付面**与**已裁决的收缩**）：

| ADR-083 判据 | 本 improvement 的交付面 |
|---|---|
| V1（P1 + P1-b） | 登记表 + 护栏两条独立检查；**`kind=literal` 行 MUST 带第 5 列**（否则 P1-b 对字面量站点不闭合 —— L3）|
| V2（P2′ 零假红 · M1 必红） | 护栏 + `--self-test` 表 A 的 M1 投毒（**不是** ctest 用例 —— metis 指出 ctest 不能往仓里写文件）|
| V3（`.sv` 走行为判据） | **不改 `.sv`** ⇒ 只需跑 `scripts/verify_examples_rtl_sim.sh`（⑥ 绿 + `tb_riscv_soc` 的 **A7/A8/A9**）⇒ ⚠️ **完整跑 ⑥，不是「只看 ⑥ 绿」**（V3 含 A7/A8/A9）|
| V4（按 `kind` 判站点文本） | 登记表 schema 校验（判定规则见 **L4** —— 现版「格式校验」是**空判据**）|
| V5（8 条断言非恒真） | **不改 `SocCrossbarMap`** ⇒ 交付 = **一次变异实验**（M7）⇒ 结论落 `design.md §4`（**L5** 把它补进 ADR 的变异表）|
| V6（D3 处置） | `AddressDecoder` **保留** + 登记行。⚠️ **零锚点变动**的判据 = `bash scripts/verify_test_counts.sh` 绿（读 `AGENTS.md` 的三条锚点）+ `git diff --stat` **只允许**「`public-api-surface.md` / 登记表 / 脚本 / `ci.yml` / `guard-reachability.md`」⇒ ⚠️ 本项**不新增** ctest target ⇒ `CTEST_TOTAL` 不变（L0）|
| V7（D5 交付义务） | `ci.yml` + `guard-reachability.md`（`--render`）+ `--self-test`（**不依赖**网络 / `HEAD~1` / verilator）+ CI 真跑绿 |
| V8（零运行期行为变化） | `tb_riscv_soc` 16 + 核级 24 + 双后端 parity + ⑥ 等式全绿 |
| V9（顺序） | **三段可执行**：① `grep -q 'axi_windows_non_overlapping(' include/axi4/{interconnect_common.h,axi_lite_crossbar.h,axi_interconnect_4x4.h,axi4_lite_matrix.h}`（各 1 处）② `guard-reachability.md` 有 ADR-081 的护栏行 ③ `ci.yml` 双向 1:1 绿<br>⚠️ **前置扩成**「ADR-081 的 **L1–L7 已收口**（`.rddf/improvements/axi-interconnect-window-overlap-guard-2026-11.md` §待落地项）+ 实现已落地」<br>✅ **前置已满足（2026-11-30）**：C-A1（`axi-interconnect-window-overlap-guard-2026-11`）**已归档** ⇒ 三段可执行判据逐条成立（helper + 三组件接入各 1 处 / `guard-reachability.md` 有 ADR-081 护栏行 / `ci.yml` 双向 1:1 绿）⇒ ⇒ **本项现在就可建 change** |

### spec 面决策（**已裁** · metis P0-4）

- **维持「零 delta」**，**且不使用 `--skip-specs`**（`.openspec.yaml` **不加** `skip_specs`）。
  理由：仓内有 **93 个**零 delta 归档先例；本项**不改任何 Requirement**。
- ⚠️ **ADR-083 §6.6② 的 spec Scenario 订正（`axi-interconnect-routing:383-388` 的不可满足 Scenario）
  MUST 走独立立项** —— **不在本项**（它不是「地址单一真相」的实现面，是**既有 spec 缺陷**）。

---

## Capabilities

| capability | 关系 |
|---|---|
| **`axi-interconnect-routing`** | **无 delta**（本项不改 spec）⇒ ⇒ 其 `:383-388` 的 Scenario 订正走**独立立项**（见上）|
| `rtl-soc-output` | 无影响（既有地址期望源**属另一产品** `axi_soc_example` ⇒ 与本项对象 `riscv_soc` 无关 —— ADR-083 事实⑭）|

⇒ ⇒ **不新建 capability**；⇒ ⇒ **V↔AC↔载体映射的单一真相 = ADR-083 §5.1**（不在此复制）。

---

## Impact

| 面 | 影响 |
|---|---|
| **端口面 / 运行期行为 / 产物 / 地址布局** | **全部零变化**（只加静态护栏 + 一行状态标注）|
| **公开 API** | **零符号变化**；`AddressDecoder` **保留**（仅加一行「仅测试使用」标注）|
| **规范面** | 主 spec **零 delta**（**不加 `skip_specs`**）|
| **锚点** | **`CTEST_TOTAL` 不变**（不新增 ctest target —— L0）；`EXAMPLES_TEST_SOURCES` 不变；`AGENTS.md` 的「护栏索引 56 个」**不是锚点**（实测已是 59，无护栏校验）⇒ ⇒ **本项不声称改它**，但 review 时 MUST 说明这一点 |
| **覆盖** | **扩**（新增「未登记 ⇒ 红」+「陈旧行 ⇒ 红」双向判据）⇒ **无缩面** |
| ⚠️ **正面成本（必须排期）** | **未来每次地址布局变更都要改登记表** —— 因为期望值 MUST 手写且 P1-b 要求 `期望值 == 表值` ⇒ ⇒ **S4c 加第 9 段时 `kMmioBytes` 的登记行必红，必须人工改** ⇒ ⇒ 这是 D2 想要的**显式化**，但它是**持续成本**，不是一次性 |
| ⚠️ **能力边界** | ① **裸字面量新增下游是盲区**（P2″ 仅 advisory）⇒ 靠 P3 纪律；② **P1 的「期望值手写」不可机械强制** ⇒ 靠 code review + **schema 代理**（L3：期望值列 MUST 纯整数字面量）；③ `link.ld` 一致性乃人工耦合；④ **`ADDR_*` 别名口径未定**（L6 决定它算不算库符号）⇒ 现在 M1 有一族漏洞 |

---

## metis 结论

<!-- 第 1 轮 · 2026-11-29 · 预算 1/1 已用 · 逐条处置见下段 -->


### metis 第 1 轮（2026-11-29 · 预算 1/1 已用）· 逐条处置

> 输入 = 本 improvement + ADR-083 + 审稿报告。输出 = 6 节（无判定行 · **材料**）。
> 处置标记：`✅ 已落` / `⏳ 待落地（**ADR 侧** ⇒ 见「待落地项」）` / `❌ 不采纳 + 理由`。

#### 隐藏意图（5 条）

| # | finding | 处置 |
|---|---|---|
| H1 | 真实诉求是「**S4c 扩容前的准入闸门**」，而本文件的 Why **删掉了** ADR §1.3 的「为什么现在」⇒ 排期上会被当可无限后置的治理优化 | ✅ **已落**（§Why 首段已按 ADR §1.3 补齐「full 线要接第 2/3 套窗口表」的排期理由）|
| H2 | 「登记表」被同时当**机器 allow-list** 与**人读台账**（两者判据不同：前者要「未登记 ⇒ 红」，后者要「陈旧行 ⇒ 红」）⇒ 本文件两者都没选 | ✅ **已落**：选**两者都要** ⇒ 机器侧 = P2′ + 反向判据（L2）；人读侧 = 登记表本身（站点级粒度）|
| H3 | P2′ 的真实意图是「把 **P3 纪律机械化**」，但落到 AC 后 P3 只剩「格式校验」⇒ **意图与判据脱钩** | ⏳ **待落地**（L4：V4 改真判据 —— 按 `kind` 判站点文本）|
| H4 | Impact **未登记**「未来每次地址布局变更都要改登记表」这个**持续成本** | ✅ **已落**（Impact 的「正面成本（必须排期）」行）|
| H5 | 元数据形态不符（`type: refactor` → 应 `tooling`） | ✅ **已落**（`type: tooling`）|

#### 歧义（11 条）

| # | finding | 处置 |
|---|---|---|
| A1 | ⚠️ **`见「待落地项」L1」指向不存在的段**（而 L1 正是决定实现形态的那一项） | ✅ **已落**：新增 L0（形态已裁）+ 本「待落地项」段（L1–L7）|
| A2 | `C0` 未定义（那是 ADR-081 change 的批名） | ✅ **已落**（frontmatter 改为「首个提交批（C0）」并给出定义）|
| A3 | 「实际用到 ③⑥⑨⑩⑫⑬⑭」**漏 ④⑤⑦**（D3 / D2 的承重事实） | ✅ **已落**（改为 ③④⑤⑥⑦⑨⑩⑫⑬⑭ + 明写 ④⑤ 属 D3、⑦ 属 D2）|
| A4 | 「7 个下游文件里只有 6 处被覆盖」**混了单位**，且 7 是**字面量口径**（≠ P2′ 会命中的 7） | ✅ **已落**（§Why 拆 **S1 / S2 两套集合** + 只交 4 个文件 + 各自清单）|
| A5 | V3 被缩成「只需确认 ⑥ 绿」⇒ 与 V8 语义重叠，且**掉了 A7/A8/A9** | ✅ **已落**（Acceptance 的 V3 行改为「完整跑 ⑥ + A7/A8/A9」）|
| A6 | V5 被缩成「人工验证一次」⇒ ADR 写的是**变异实验**，且**无载体**、无归档位置 | ⏳ **待落地**（L5：把 M7 补进 ADR 的变异表 + 结论落 `design.md §4`）|
| A7 | ⚠️ 「`axi-interconnect-routing` 无 delta」与 ADR §6.6② **冲突**（ADR 说「可选随本项带 delta」）⇒ 本文件单方面推成独立项 | ✅ **已落**（新增「spec 面决策（已裁）」段：**维持零 delta + 不加 `skip_specs`** + 理由 + Scenario 订正**走独立立项**）|
| A8 | 「CHANGELOG +1 行」与「零用户可见变更」矛盾 | ✅ **已落**（改为「**不新增条目**」+ change 的 `## 用户可见变更` 写「无」）|
| A9 | ⚠️ 「第 4 字段 MUST 每行都有」对 `ADDR_NULL_BASE`（`address_decoder.h:67`）**不可满足** | ⏳ **待落地**（L3）|
| A10 | 事实⑬ / V3 把 `.sv` 里的东西叫「**LUI 立即数**」，实际是**整条指令字**（`0x80102237`；立即数是 `0x80102`）⇒ 措辞会误导实现者去写立即数解析 | ⏳ **待落地**（L7）|
| A11 | V9 在当前树上**是假话**（`grep -rn axi_windows_non_overlapping` 在 `include/`/`src/` **0 命中**），且判据**太弱**（只查一个符号） | ✅ **已落**（Acceptance 的 V9 行改**三段可执行** + 前置扩成「ADR-081 的 **L1–L7 收口**」）|

#### AI slop 风险（7 条）

| # | finding | 处置 |
|---|---|---|
| S1 | 「4 字段 MUST 每行都有」**过度规约**（派生式站点的第 4 字段只是复述） | ⏳ **待落地**（L3：按 `kind` **条件必填**）|
| S2 | 9 行「裁决已落盘」表**重复** ADR 的 D1–D6 | ✅ **已落**（压到 **4 行**：`AddressDecoder` / 生成窗口表 / 自动分配 / 顺序）|
| S3 | **P2″（advisory）是没人会读的输出** | ⏳ **待落地**（**ADR 侧**：要么接进 PR 模板要求贴输出，要么删。本项**不**把它当交付面）|
| S4 | 「1 条负向用例」**没有载体**（ctest 不能往仓里写文件） | ✅ **已落**（改为 `--self-test` **表 A** 的 M1 投毒）|
| S5 | 「`verify_address_map_single_truth.sh`（**+ 分析器**）」—— 形态一字未定就写进交付面 | ✅ **已落**（L0 已裁：bash 壳 + `scripts/lib/address_map_single_truth.py`）|
| S6 | **V4 是空判据**（格式校验绿 ≠ P3 被遵守） | ⏳ **待落地**（L4）|
| S7 | 「把偶然覆盖升级为系统性覆盖」**丢了限定**（只有 S2 命中的形态） | ✅ **已落**（§Why 末段 + Impact 能力边界）|

#### 缺失的验收标准（8 条）

| # | finding | 处置 |
|---|---|---|
| M1 | **V1 的「期望值手写」零机械面** ⇒ 用 schema 代理（期望值列 MUST **纯整数字面量**）+「本表 MUST NOT 由 `--render` 生成」 | ⏳ **待落地**（L3）|
| M2 | **V4 换可判形态**（`kind ∈ {derived, literal, size_exempt, alias, none, definition, guard}` 并按 kind 判站点文本） | ⏳ **待落地**（L4）|
| M3 | **V5 无载体** ⇒ 补 **M7** + 结论落 `design.md §4` | ⏳ **待落地**（L5）|
| M4 | **V6③「零锚点变动」无命令** | ✅ **已落**（Acceptance 的 V6 行给出 `verify_test_counts.sh` + `git diff --stat` 允许集）|
| M5 | **缺反向判据：陈旧登记行**（「站点被删 / 行锚失效 ⇒ 红」）⇒ 登记表会单调膨胀 | ⏳ **待落地**（L2）|
| M6 | **缺 fail-closed**（表缺失 / 为空 / `kind` 列缺失 ⇒ 红） | ✅ **已落**（What Changes 的护栏行 + 表 A 的 schema 正反例）|
| M7 | **V3 没有新交付物** ⇒ 给命令 + 记录 | ✅ **已落**（Acceptance 的 V3 行）|
| M8 | ⚠️ **`tests/test_axi_address_map_guard.cpp` 是未定交付物**，且两分支锚点后果不同 | ✅ **已落**（**L0 已裁 = 纯脚本 · 不新增 ctest target** ⇒ `CTEST_TOTAL` 不变）|

#### 边界情况（10 条）· 全部已处置

| # | finding | 处置 |
|---|---|---|
| E1 | **P2′ 命中集与事实⑥ 的 7 文件只交 4 个** | ✅ **已落**（§Why 的 S1/S2 两表 + 各自文件清单）|
| E2 | **首建粒度未定**（每引用一行 ≈120+ / 每 (文件,符号) ≈40 / 每文件 ≈9） | ✅ **已落**（**站点级**：每处引用一行 · 首建预算 ≈120+ · 明写 MUST NOT 退化到每文件一行）|
| E3 | **自指未完全消除**（库层表自身在 `include/**`；分支 B 下 guard 自己落在 `tests/**`） | ⏳ **待落地**（L1：两条**派生**排除 = `kind=definition` / `kind=guard`）|
| E4 | `--self-test` 与 M1–M6 的**注入点不同** | ✅ **已落**（拆**表 A 夹具投毒 / 表 B 一次性真仓变异** + `/tmp/opencode/` + `REPO_ROOT` 硬编码）|
| E5 | **「仅尺寸用途」豁免会退化成白名单** | ⏳ **待落地**（L3：`size_exempt` 只允许**尺寸符号**，任何 `.base` 引用一律不得豁免）|
| E6 | **`ADDR_*` 别名会让 M1 有漏洞** | ⏳ **待落地**（L6：符号集**显式清单** + `ADDR_*` 别名口径）|
| E7 | `.sv` 不会给 P2″ 制造噪声（15 处是指令字、末位 `0x37`/`0xB7` ⇒ 不满足 4 字节对齐） | ✅ **已落**（**不**为 `.sv` 写 P2″ 排除条款 —— 伪问题）|
| E8 | 空/删表、空/删章节无规则 | ✅ **已落**（fail-closed）|
| E9 | **排期边界**：不解决 ADR-081 的 L1–L7，本项连 change 都开不了 | ✅ **已落**（frontmatter 的「硬前置两条」）|
| E10 | **登记表行锚可能被 ADR-081 的接线改动顶偏**（本项以「最终形态的窗口表」为基准） | ✅ **已落**（frontmatter 前置②；且**首建 MUST 在 ADR-081 落地之后**）|

#### ❌ 不采纳（1 条）

| finding | 不采纳理由 |
|---|---|
| S3 的「删掉 P2″」 | P2″ 的价值是**暴露盲区**（`ADR-083` 事实⑫的如实登记）；删掉它会让「裸字面量」从「已知盲区」变成「未提及」⇒ 更糟。**但**是否接进 PR 模板（metis 建议）⇒ ⇒ 属**后续**，不在本项（本项只保留其 advisory 性质）|

---

## ✅ 已落地的待落地项（**2026-11-30 由 architect 收口**）

> L1–L7 全部落于 `docs/adr/ADR-083-axi-address-map-single-truth-closure.md`
> （Status 已标 **rev. 2026-11-30：实施形态修订 L1–L7 · 决策面 D1–D6 不变**）：
> **L1** → P2′ 的两条**派生**排除（`kind=definition` / `kind=guard`）· **L2** → **R-a 双向 1:1 + R-b 站点存活**（新增 **V10**）· **L3** → 登记表 schema（6 个 `kind` 条件必填 · 期望值纯整数 · 禁 `--render`）· **L4** → **V4 真判据**（按 `kind` 判站点文本）· **L5** → 变异表 **M7（+M8）** · **L6** → P2′ 的**显式符号清单**（含 `ADDR_*` 别名口径与非 MMIO 例外）· **L7** → 事实⑬/V3 的「整条指令字」。
> ⇒ ⇒ **本表全部闭合**；开工不再被 L 项阻塞（只剩 ADR-081 的实现 = V9 顺序门）。

| # | 项 | 落点 | 责任 |
|---|---|---|---|
| **L1** | **扫描路径集补两条【派生】排除**：`kind=definition`（库层表自身 `rv32i_mem_map.h`）· `kind=guard`（分析器自身）⇒ ⇒ **否则首跑必假红**（库层表 96-130 行全是这些符号）；且**MUST NOT** 用脚本参数排除（与 D5 纪律 4 冲突） | ADR-083 D1-a 的 P2′ | architect |
| **L2** | **补两条反向判据**：① **登记集 == P2′ 命中集**（双向 1:1，照 `verify_guard_reachability.sh` / `verify_chlib_naming_honesty.sh` 的形态）② **每条登记行指向的站点 MUST 存在**（陈旧行 ⇒ 红）⇒ ⇒ M4 成为 ① 的推论 | ADR-083 D1-a | architect |
| **L3** | **登记表 schema**：按 `kind` **条件必填**第 5 列；**期望值列 MUST 纯整数字面量**（堵「由表生成」）+「本表 MUST NOT 由 `--render` 生成」；`size_exempt` 只允许**尺寸符号**（禁 `.base`）；`ADDR_NULL_BASE` 的 `kind=none` 合法形态 | ADR-083 D1-a | architect |
| **L4** | **V4 改真判据**：按 `kind` 判站点文本（`derived` ⇒ 含第 5 列表达式原文；`literal` ⇒ 含期望值原文）⇒ 现版「格式校验」是**空判据** | ADR-083 V4 | architect |
| **L5** | **D5 变异表补 M7**（窗口值改 ≠ 表值 ⇒ 编译必红）= V5 的载体；结论落 change 的 `design.md §4` | ADR-083 D5 + V5 | architect |
| **L6** | **符号集写成显式清单**（8 个段 + 3 个常量 + `in_mmio`）+ **`ADDR_*` 别名口径**（含 `ADDR_NULL_BASE` / `ADDR_ITCM_*` / `ADDR_DTCM_*` 的非 MMIO 例外）⇒ 现版「`ADDR_*` 当 glob」与「零假红」互斥 | ADR-083 D1-a | architect |
| **L7** | **措辞**：事实⑬ / V3 的「LUI 立即数」→「**整条指令字**（LUI 的 `imm[31:12]` 编码在指令里）」 | ADR-083 事实⑬ / V3 | architect |
