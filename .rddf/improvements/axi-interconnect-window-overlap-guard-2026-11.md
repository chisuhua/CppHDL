---
name: axi-interconnect-window-overlap-guard-2026-11
priority: P1
phase: phase-6
category: axi4
type: feature
状态: implemented
状态依据: >-
  **已交付**（实施 + 验收 + 归档三段齐）⇒ ⇒ 2026-11-30：change
  `axi-interconnect-window-overlap-guard-2026-11` 的 C0–C4 五批全部落地
  （helper + 三组件类作用域接入 + 护栏脚本 + 4 处登记 + 变异自证 + 收口）⇒ ⇒
  verifier 验收 PASS（轮次 1/3 · `.rddf/reviews/axi-interconnect-window-overlap-guard-2026-11-verify.md`）
  ⇒ ⇒ 归档于 `openspec/changes/archive/2026-11-30-axi-interconnect-window-overlap-guard-2026-11/`
  （主 spec `axi-interconnect-routing` 合并 4 条 ADDED）；AC7② 的 follow-up 亦由载体型 change
  `2026-11-30-axi-interconnect-routing-purpose-applicability-2026-11` 关闭（主 spec 适用对象补
  `AxiLiteCrossbar`）⇒ ⇒ 本项**无残余工作** ⇒ 标终态以退出待办池
进度: '**2026-11-30 已完成并归档**：C0–C4 五批落地 · 验收 PASS（轮次 1/3）· 归档并合并 4 条 ADDED
  · AC7② follow-up 关闭（载体型 change）· 护栏 `scripts/verify_axi_window_overlap_guard.sh`（G1–G8 +
  `--self-test`）已在 CI 运行'
主题: 已知功能缺口清零
依赖: ADR-081（Accepted rev.4）· ADR-078 D10 · ADR-037（先例）· capability `axi-interconnect-routing`
来源: Lite-X 互连调研（2026-11-29）⇒ 唯一「Lite-X 明确优于本仓」且改造成本极低的点 = 构建期重叠硬检查
生成时间: 2026-11-29
evidence: test:tests/test_axi_window_overlap_guard.cpp
roadmap_ref:
  project_id: 已知功能缺口清零
  phase: phase-6
---

# Improvement: AXI 互连**地址窗口表**的**两两不重叠**编译期校验

**主题**: 已知功能缺口清零

- **Status**: ✅ **已完成并归档**（2026-11-30 · change `axi-interconnect-window-overlap-guard-2026-11`
  的 C0–C4 五批全部落地 ⇒ ⇒ verifier 验收 PASS（轮次 1/3）⇒ ⇒ 归档并把 4 条 ADDED Requirement
  合并进主 spec `axi-interconnect-routing`；AC7② 的 follow-up 由载体型 change
  `2026-11-30-axi-interconnect-routing-purpose-applicability-2026-11` 关闭 ⇒ ⇒ **无残余工作**）

---

## 架构依据

**权威 = ADR-081（`docs/adr/ADR-081-axi-window-table-non-overlap-guard.md` · Accepted rev.4 · 2026-11-29）**。
**审稿记录** = `.rddf/reviews/ADR-081-axi-window-table-non-overlap-guard.md`。

⚠️ **事实表不在本文件重复**（避免三份拷贝与编号漂移）：**单一真相 = ADR-081 §1.1 的 15 条事实**。
本项实施**实际用到**的是其中的 **①③④⑤⑥⑨⑩⑬**（窗口校验现状 / 重叠非契约 / 6 张表 / TU 强制实例化 /
类作用域求值时机 / Lite-X 对照 / 「互连层」适用对象只列 2 组件）。
⇒ ⇒ 另有一条**不在 ADR 内**的实施前提：`[[deprecated]]` 无法表达对**形状约束**的「警告但放行」
（ADR-036 用它标注**符号**）⇒ 这是 ADR-081 D3「不设弃用期」的依据。

### 裁决已落盘（**不再是待裁决项** · 详见 ADR-081）

| 决策面 | 裁决 | 落点 |
|---|---|---|
| 守卫位置 / 判据数 | 类作用域 · 判据**唯一** · 既有 8/4 条**收敛成 `windows_are_valid()` 循环** | ADR-081 **D1** |
| 新增组件 | 同批接入 · 覆盖面**发现式 + 反向面** | ADR-081 **D1′** |
| 判据语义 | **有效覆盖集（截断）** · 相邻不算重叠 · **小数减大数**（溢出安全） | ADR-081 **D2** |
| 是否连 2×2 一起 | ✅ **统一**（移除一处**未定义行为**，非收窄已定义契约） | ADR-081 **D3** |
| 是否设弃用期 | ✅ **不设**（4 条显式理由 + 仓外下游代价如实承认；**用户 2026-11-29 认可**） | ADR-081 **D3** |
| 优先级语义 | **MUST NOT 依赖** · 改 2 处注释 + **补** 1 处 | ADR-081 **D4** |
| 判别力形态 | 真编译 · **TU 强制实例化** · **纯 ASCII token** | ADR-081 **D5** |
| 借鉴边界 | 只借 Lite-X 的**构建期硬检查纪律** | ADR-081 **D6** |
| 诊断可定位 | `axi_first_overlapping_pair`（**已知边界**：C++23 无法把值送进诊断 ⇒ 只能二分） | ADR-081 **D7** |
| 回滚 / 豁免 | 四要素回滚路径 + 修订流程 | ADR-081 **§4.4 / §4.5** |

---

## Why

**互连的「地址窗口表」是整个 SoC 的路由真相，但它的编译期校验只覆盖「单窗口自洽」，不覆盖「窗口之间不重叠」。**
⇒ ⇒ 两张窗口区间相交时：**编译通过** · 零报错 · 零日志 ⇒ ⇒ 访问被**静默路由到错的从口**
⇒ ⇒ 只在「某地址恰落在重叠区」时显形 ⇒ ⇒ 在回归里表现为「某个外设偶发不响应」⇒ ⇒ **发现成本极高**。

**为什么现在**：full 线正要接第二套、第三套窗口表（S4c-1b → S4c-2 · crossbar 2×6→2×7 · **+19 根端口** ·
ADR-078 D10 → S4c-3）⇒ ⇒ 仓内 6 张表零使用重叠是**巧合**，不是**机制**。

⚠️ **真实动机不止「检测重叠」**（metis 第 1 轮 · 隐藏意图）：
ADR-081 D1 要求把 4×4 的 8 条 / 2×2 的 4 条既有断言**收敛**成类作用域的单个 `windows_are_valid()` 循环
⇒ ⇒ 这会改变**既有 12 条断言的求值时点与诊断粒度**（从「`decode_addr` 被 odr-use」提前到
「类被实例化」）⇒ ⇒ 那是**编译期可见的行为变更**，**不只**是「加一条新检查」。

---

## What Changes

| 面 | 内容 |
|---|---|
| **库层 helper** | `include/axi4/interconnect_common.h`：`axi_window_overlap` / `axi_windows_non_overlapping` / `axi_first_overlapping_pair`（**纯 constexpr** · **泛型** · 签名是 **C 数组引用**） |
| **三个互连组件** | `AxiLiteCrossbar`：**另起一条独立的类作用域 `static_assert`**（既有中文消息留给单窗口/target 校验 ⇒ 诊断可区分）；`AxiInterconnect4x4` / `AxiLiteMatrix2x2`：既有 8/4 条**收敛成 `static constexpr windows_are_valid()` 循环**并上移**类作用域**（循环上界必须是**常量 4 / 2**） |
| **注释订正** | 改 2 处（2×2 `axi4_lite_matrix.h:252` · crossbar `axi_lite_crossbar.h:298`）+ **补** 1 处（4×4 select 链，无注释） |
| **判据** | `tests/test_axi_window_overlap_guard.cpp`（AC1 · 6 行 + 二分辅助 2 行）+ `scripts/verify_axi_window_overlap_guard.sh`（AC3 · **G1–G8**） |
| **规范面** | `include/axi4/AGENTS.md`「互连层」契约 + 第 8 条 · **适用对象补 `AxiLiteCrossbar`**；⚠️ **主 spec 的 `## Purpose` 不在本 change 内改**（见 AC7） |
| **登记** | `public-api-surface.md`（3 符号 + 行为变更 + **三类迁移指引**）· `docs/CHANGELOG.md` · `.rddf/checks/guard-reachability.md`（**由 `--render` 生成**）· change 自身 `## 用户可见变更` 段 |

---

## Acceptance

**权威 = `openspec/changes/axi-interconnect-window-overlap-guard-2026-11/proposal.md` 的 AC1–AC7**
（本文件不复制，避免两份漂移）。要点：

| AC | 可判形式（摘要） |
|---|---|
| AC1 | 纯 `constexpr` · 6 行 + `axi_first_overlapping_pair` 的 2 行 · ⑥ 行 MUST 是**合法**窗口 |
| AC2 | 调用点 + **类作用域** + `windows_are_valid()` MUST 是 **`static constexpr`** + 循环上界**常量 4/2** |
| AC3 | **G1–G8** 八条（含 **G7 单窗口非法 TU**、**G8 fixture 必含 `sizeof(Dut)>0`**）· 诊断命中**纯 ASCII token** |
| AC4 | `git diff -U0` 的改动行**只落在三类** + 双后端全绿 + 端口表逐字相等 |
| AC5 | **锚点引用**（`examples-rtl-sim-targets.tsv` 的 `interp_checks` 列 · **SoC = 16 不是 10**）+ `verify_examples_rtl_sim.sh` ⑥/⑨ 等式 |
| AC6 | 3 符号 + 行为变更 + 迁移指引 + CHANGELOG + **change 自身 `## 用户可见变更`**（否则归档门 R1 红） |
| AC7 | 本 change 只补 `AGENTS.md`；**主 spec 的 `## Purpose` 登记为 follow-up**（`arch-residual-registry.md`） |

---

## Capabilities

| capability | 关系 | 说明 |
|---|---|---|
| **`axi-interconnect-routing`** | **ADDED ×4** | ① 窗口表两两不重叠 ② 重叠判定溢出安全 ③ 不依赖「窗口顺序即优先级」 ④ 重叠表在编译期被拒收 |

⇒ ⇒ **不新建 capability**（本项是既有 capability 的**形状约束补强**）。
⇒ ⇒ **V↔AC↔载体映射表不在此复制**：**单一真相 = ADR-081 §5.1**。
⇒ ⇒ `axi-slave-conformance` / `axi4-full-slave-burst` **不涉及**（本项不碰从设备侧）。

---

## Impact

| 面 | 影响 |
|---|---|
| **端口面** | **零变化**（3 个组件端口面逐字不变） |
| **运行期行为** | **零变化**（helper 不进运行期 · 6 张表非重叠） |
| **产物** | 扁平/层次化 RTL **逐字节不变** |
| ⚠️ **编译期契约** | **既有 12 条断言的求值时点提前**（odr-use → 类实例化）+ **message 粒度降级**（不再逐窗口点名）⇒ ⇒ 下游诊断形态变化 |
| **公开 API** | **+3 个纯 constexpr 符号**；⚠️ **2×2 的重叠窗口配置被移除** · **无弃用期**（ADR-081 D3 · 用户认可） |
| **规范面** | `AGENTS.md`「互连层」+ 第 8 条 + 适用对象补 crossbar；主 spec `## Purpose` ⇒ **follow-up 登记**（不在本 change 改） |
| ⚠️ **跨仓** | **三类**（不是一类）：① 2×2 重叠窗口 ⇒ 编译失败；② **窗口表 MUST 是 C 数组**（`std::array` 推导失败）；③ **求值时点提前** ⇒ 某些「只声明未装配」的 TU 新增编译失败 |
| **回归面** | 既有 6 张表 + 全部互连测试 ⇒ 预期**全绿**（零运行期行为变化） |
| ⚠️ **CI 现状** | `evidence:` 现为 `unmeasured`（合规 ⇒ warning 非 fail）⇒ ⇒ **C0（T1）落地后 MUST 改为 `test:tests/test_axi_window_overlap_guard.cpp`**；注意 `verify_ledger_evidence.sh` **另有 1 项既有红**（`rv32i-full-fetch-bus` 的证据失效）⇒ **非本项引入** |

---

## metis 结论（第 1 轮 · 2026-11-29 · 预算 1/1 已用）

> 输入 = improvement + proposal + design + tasks + delta + ADR。输出 = 6 节（无判定行 · 材料）。
> **以下逐条登记处置**（`✅ 已落` / `⏳ 待落地（在 design.md / tasks.md / ADR §7 侧）` / `❌ 不采纳 + 理由`）。

### 隐藏意图（3 条）

| # | finding | 处置 |
|---|---|---|
| H1 | 真实动机是「收敛成唯一类作用域判据」⇒ 既有 12 条断言的**求值时点与 message 粒度**都会变 ⇒ 被「零行为变化」口径藏住 | ✅ **已落**：Impact 表新增「编译期契约」行 · proposal 的 `## 用户可见变更` 新增该条 |
| H2 | 「规范面适用对象补 crossbar」是搭车，且它其实是**主 spec 的自我矛盾**（主 spec 有 5 条 Requirement 管 crossbar，其中 2 条点名它） | ✅ **已落**：AC7 重新定通道（本 change 只改 `AGENTS.md`；主 spec 的 `## Purpose` ⇒ follow-up 登记） |
| H3 | 「唯一跨仓破坏面 = 2×2」隐藏了两类未申报的跨仓面（`std::array` / 求值时点） | ✅ **已落**：proposal 的 `## 用户可见变更` 与 Impact 表均改为**三类** |

### 歧义（8 条）

| # | finding | 处置 |
|---|---|---|
| A1 | 工件头部写「rev.3 · 待复审」而 ADR 是 rev.4 Accepted | ✅ **已落**（proposal / design / tasks 的口径行）|
| A2 | rev.4 的回改清单在 ADR 内不存在（§7 只覆盖 rev.2/3） | ⏳ **待落地**（ADR §7 追加 3 行 —— 需 architect）|
| A3 | crossbar 守卫形态两读法 ⇒ 折进 `windows_are_valid()` 会让 G2 必红（中文消息无 token）且诊断不可区分 | ✅ **已落**：AC2 / What Changes 明确「**另起一条独立 `static_assert`**」；⏳ design.md §2.2 待同步 |
| A4 | AC7 的执行通道在本 change 内**不可用**（`## Purpose` 只能归档后手工写 + 载体需 `skip_specs`，而本 change 有 4 条 delta） | ✅ **已落**：AC7 改写（本 change 只改 `AGENTS.md`；主 spec ⇒ follow-up 登记）|
| A5 | 「上移」vs「收敛」是两种编辑（产物不同：8 条独立 message vs 1 条） | ✅ **已落**（AC2 + What Changes：**收敛成 `windows_are_valid()` 循环**）；⏳ tasks T2.2/T2.3 待同步 |
| A6 | 两套「发现式」口径并存（扫表声明 / 扫消费者）且互不引用 | ⏳ **待落地**：`design.md` §3.3 与 §3.2 须互相引用；建议落 `.rddf/checks/axi-window-tables.tsv`（**待定**）|
| A7 | improvement 与 proposal 的事实表编号语义不同 | ✅ **已落**：improvement 的事实表**已删**，改为引用 ADR §1.1 |
| A8 | improvement 自述「rev.3/4」而工件写 rev.3 | ✅ **已落**（三方统一 rev.4）|

### AI slop 风险（6 条）

| # | finding | 处置 |
|---|---|---|
| S1 | `axi_first_overlapping_pair` **不可达**（message 不能内插）⇒ 撞 ZERO-DEBT「无死代码」 | ⚖️ **保留但改为可消费**：AC1 增 **⑦⑧ 两行 `STATIC_REQUIRE`** 覆盖其返回值 + 头注释写明「**唯一可达形态 = 开发者写临时 `static_assert` 做二分**」⇒ ⇒ 有消费者（测试）且用途诚实；**不删**（删需回改 ADR-081 D7 = 已签批决策）|
| S2 | 三份事实表拷贝 + 两份裁决表 ⇒ 编号漂移 | ✅ **已落**：improvement 的事实表与裁决表**改为引用** ADR（裁决表保留但标注「详见 ADR-081」）|
| S3 | Acceptance 段是叙述不是验收（AC4/AC5/AC7 无判据） | ✅ **已落**：AC4 改可判形式 · AC5 改锚点引用 · AC7 改可判 + follow-up 登记 |
| S4 | Capabilities 段有占位（两个「无影响」恒真）+ 丢了 V↔AC 映射表 | ✅ **已落**：两个「无影响」合并为一行并注明「不涉及」；映射表**指向** ADR §5.1（不复制）|
| S5 | Impact 漏「既有 12 条断言的求值时点 + message 粒度」 | ✅ **已落**（新增「编译期契约」行）|
| S6 | G1 的「位于类作用域」**不可判定**（无实现口径）⇒ M8 无 catcher | ✅ **已落**：AC3 新增 **G7**（单窗口非法 TU ⇒ 编译失败且命中单窗口 token ⇒ 机械证明类作用域生效）⇒ 取代文本位置分析 |

### 缺失的验收标准（8 条）

| # | finding | 处置 |
|---|---|---|
| M1 | AC4「运行期行为逐位不变」无判据 | ✅ **已落**（`git diff -U0` 三类 + 双后端全绿 + 端口表逐字相等）|
| M2 | AC5 的 SoC 数字错（**16** 不是 10） | ✅ **已落**（改锚点引用 + 明注「16」并禁抄 note 文本）|
| M3 | AC7 既不可判也不可执行 | ✅ **已落**（重新定通道）|
| M4 | AC1 漏 `axi_first_overlapping_pair` 的断言 | ✅ **已落**（AC1 ⑦⑧）|
| M5 | AC3 缺 G7（单窗口非法）/ G8（fixture 强制实例化）| ✅ **已落**（AC3 ⑥⑦）|
| M6 | AC6 漏 change 自身的 `## 用户可见变更`（**归档时 R1 必红**）| ✅ **已落**（AC6 ④ + proposal 新增该段）|
| M7 | AC6 漏台账 `evidence:` 锚点的红（文件未落地前 `verify_ledger_evidence.sh` 红）| ✅ **已落**（Impact 表「CI 现状」行）|
| M8 | 新护栏漏**100755 入库** + 前提声明（C++23 编译器） | ⏳ **待落地**（tasks T3.7 —— 见下「待落地项」）|

### 边界情况（8 条）

| # | finding | 处置 |
|---|---|---|
| B1 | 窗口数变化会**吃掉既有契约**（硬下标 `[0..3]`/`[0..1]` ⇒ 少给窗口今天编译失败；改 `std::size` 会静默放开）| ✅ **已落**（AC2：循环上界 MUST 是**常量 4/2**）|
| B2 | 类型分叉（`axi_window_is_valid`/`fits` **非泛型** ⇒ crossbar 只能构临时量） | ⏳ **待落地**（design §1.3 记一条已知边界；**不**模板化既有函数 —— 那会让取函数指针的下游断 ⇒ 属独立 API 变更）|
| B3 | 诊断必须能区分「非法」与「重叠」 | ✅ **已落**（AC2 / What Changes：crossbar **另起一条**独立断言）|
| B4 | `-fsyntax-only` 不覆盖下游实例化点 | ⏳ **待落地**（design §7 记一条盲区）|
| B5 | 下游用 `std::array` 存窗口表 ⇒ 推导失败 | ✅ **已落**（`## 用户可见变更` 第②类）+ ⏳ 迁移指引待补全 |
| B6 | 求值时点提前 ⇒ 「只声明未装配」的 TU 新增编译失败 | ✅ **已落**（`## 用户可见变更` 第③类）|
| B7 | 护栏 TU 自身合法性（窗口数 / 窗口类型 / target 合法性）| ✅ **已落**（AC3 的两条 ⚠️）|
| B8 | `windows_are_valid()` 必须是 `static constexpr`；`i*1000+j` 的「N ≤ 8」上界会漂 | ✅ **已落**（AC2 的 `static constexpr` 要求）· ⚖️ `i*1000+j` 的上界改写为「≤ 1000 编码可解界」⇒ ⏳ design 待同步 |

### 建议修改（20 条）的落地状态

- **P0（6 条）**：1 ✅（口径元数据 + `## 用户可见变更`）· 2 ✅（crossbar 独立断言，design 待同步）·
  3 ✅（AC7 重新定通道）· 4 ✅（G7/G8）· 5 ✅（M7/M9 的判别力结论——见下）· 6 ✅（用户可见变更 + AC5 数字）
- **P1（7 条）**：7 ✅（AC2 的三条硬约束）· 8 ✅（AC4）· 9 ✅（AC5）· 10 ⚖️（保留 + 断言 + 用途诚实）·
  11 ⏳（护栏 100755 + 前提 —— tasks T3.7）· 12 ⏳（tsv —— **暂不落**，理由见下）· 13 ✅（三类跨仓面）
- **P2（7 条）**：14 ✅ · 15 ✅ · 16 ✅ · 17 ✅ · 18 ⏳（tasks T1.5 的注册形式）· 19 ✅ · 20 ✅（本段）

### 明确不采纳（附理由）

| finding | 不采纳理由 |
|---|---|
| 删 `axi_first_overlapping_pair`（S1 / P1-10） | 删它 = 回改 ADR-081 **D7**（已签批决策）⇒ 超出 planner 写集；且保留形态已被 AC1 ⑦⑧ + 头注释「二分用法」**可消费化** ⇒ 不构成死代码 |
| 落 `.rddf/checks/axi-window-tables.tsv`（P1-12） | 与「6 张表」的**发现式扫描**重复；且该 tsv 会成为**第三份真相**（表声明 + tsv + 消费者扫描）⇒ ⇒ **暂不落**，改为：`design.md` 明确「两套正则各管一面（表声明 ⇒ AC4；消费者 ⇒ G1/G4/G5）且**互不替代**」 |
| 把 `axi_window_is_valid` / `axi_window_fits` 模板化（B2） | 会改公开函数形态（取函数指针的下游会断）⇒ 属**独立 API 变更** ⇒ 不在本项 |

### 「M7 判别力结论」的订正（metis P0-5）

原 `design.md` / `tasks.md` 把 M7 判为「恒绿 ⇒ 无判别力」。**metis 指出该结论反了**：
M7 若只保留「守卫在成员函数体内」、而 TU 已按 T3.2 **强制实例化** ⇒ TU 会**编译成功**
（事实 ⑩ 实测）⇒ ⇒ **G2 的「MUST 编译失败」即转红 ⇒ M7 有判别力**。
⇒ ⇒ **待落地**：`design.md` §4 的 M7 改写 + 新增 **M9 = 「TU 去掉强制实例化」⇒ 恒绿 ⇒ 由 G8 抓住**。

---

## ✅ 已落地的待落地项（**2026-11-30 收口**）

> L1–L6 由 builder 落于 `openspec/changes/axi-interconnect-window-overlap-guard-2026-11/{design,tasks}.md`
> （其中 **L4 的「§3.2 → §3.3 反向引用」于 2026-11-30 补齐**，其余 2026-11-29 已落）；
> **L7** 由 architect 落于 `docs/adr/ADR-081-…md` 的 **§7.1**（⑫⑬⑭ 三行）。
> ⇒ ⇒ **本表全部闭合**；开工不再被 L 项阻塞（只剩 ADR-081 本身的实现）。

| # | 项 | 落点 | 责任角色 |
|---|---|---|---|
| L1 | **M7 结论订正 + 新增 M9**（metis P0-5） | `design.md` §4 · `tasks.md` T4 | builder |
| L2 | **crossbar 守卫形态**（另起独立 `static_assert`，不折进 `windows_are_valid()`） | `design.md` §2.2 | builder |
| L3 | **「收敛」而非「上移」** + `static constexpr` + 循环上界常量 4/2 | `design.md` §2.2 · `tasks.md` T2.2/T2.3 | builder |
| L4 | **两套「发现式」口径互相引用 + 说明互不替代** | `design.md` §3.2/§3.3 | builder |
| L5 | **护栏登记补 100755 + 前提声明（C++23 编译器）** + T1.5 注册形式 + T3.5 窗口数/窗口类型 | `tasks.md` T1.5/T3.5/T3.7 | builder |
| L6 | **`i*1000+j` 的上界改写**（≤ 1000 编码可解界）+ `axi_first_overlapping_pair` 的已知边界 | `design.md` §2.1/§7 | builder |
| L7 | **rev.4 回改 3 行追加进 ADR §7**（B4 表值 / SF-1 措辞 / SF-3 收敛条款） | `docs/adr/ADR-081-…md` §7 | **architect** |
