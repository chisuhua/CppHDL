# 审稿报告 · ADR-081（AXI 窗口表两两不重叠的编译期校验）

> **被审对象**：`docs/adr/ADR-081-axi-window-table-non-overlap-guard.md`
> **关联 change**：`openspec/changes/axi-interconnect-window-overlap-guard-2026-11/`
> **审稿链**：oracle → critic（顺序不可颠倒）· **已用轮次：oracle 1 / critic 2**（critic 第 2 轮 = 复审）
> ⚠️ **预算**：critic 最多 2 轮 ⇒ **第 3 轮需用户明确批准**（本篇 writes 至此停手待批）
> **报告作者**：architect 角色（build agent）—— 审查者一律只读，本报告由 architect 誊写

---

## 0. 意图检查点的处置（oracle 调用前）

| 项 | 处置 |
|---|---|
| 意图是否明确 | ✅ 明确（问题 = 窗口表无「两两不重叠」的编译期校验 ⇒ 重叠即静默错路由；范围边界 = 不改 RTL/端口面/运行期行为、不管覆盖度、不裁 D-4′、不做运行期检测、不在 SoC 装配层单独加断言） |
| 是否存在 ≥2 种合理解读 | **否**（唯一的开放选择 D3「是否连 2×2 一起统一」是**决策点**，不是意图歧义 ⇒ 由 ADR 的选项对比表承载） |
| 是否调 metis | **否**（意图已定且歧义/边界已在 design.md §7 枚举 ⇒ 按闸门表「意图明确且不存在 ≥2 种合理解读 ⇒ 直接调 oracle」） |
| 是否问用户 | **否**（意图来自用户消息，无隐藏意图） |

---

## 1. oracle 第 1 轮（**判定: 不通过**）

**输入**：`审查域: 其他审查` + 可判定意图陈述 + 7 条重点攻击项 + ADR rev.2 与 change 工件路径。
**结论**：4 BLOCKER + 6 SHOULD_FIX + 2 NIT + 14 条建议（S1–S14）。

### 1.1 BLOCKER 与处置

| # | finding | 复核（architect 自查） | 处置 | 状态 |
|---|---|---|---|---|
| R1 | 判据 TU 用「类型别名」⇒ 类作用域 `static_assert` **不求值** ⇒ 「期望编译失败」永不发生 | **实测成立**（仅 `using Dut=...` ⇒ exit 0；加 `sizeof(Dut)>0` ⇒ exit 1 且命中守卫文本） | 写入 ADR 事实 ⑨ + D5「TU MUST 强制实例化」 | ✅ 闭 |
| R2 | 4×4 / 2×2 的守卫落在**非 static 成员函数体内** ⇒ 求值依赖 unspecified 行为 | **实测成立且更精确**：仅完整类型 ⇒ exit 0；`template class ...;` ⇒ exit 1 ⇒ 缺陷是「依赖求值时机」，非「完全死代码」 | 写入 ADR 事实 ⑩ + D1「守卫 MUST 位于类作用域」+ 既有 8/4 条断言**上移** | ✅ 闭（依据在 rev.3 订正：**非虚函数** ⇒ 去掉 [temp.inst]/11） |
| R3 | 窗口语义写成「无界半开区间」⇒ 与 `window_hit` 的**掩码**语义不符 ⇒ AC1⑥ 期望值会写反 | **成立**（`addr_width==64` 时 `base+size` 可达 `2^64` ⇒ 截断、不回绕） | D2 改为「**有效覆盖集**」+ 等价性骨架 + 「仅对合法窗口成立」限定 | ✅ 闭 |
| R4 | change 的 delta 含**不可满足** Scenario（「MUST NOT 静默按窗口顺序选中」而运行期就是这么做的） | **成立** | delta 已删该句，改为「重叠形态 MUST NOT 成为**可依赖**的行为（由编译期拒收保证）」（现 delta R3） | ✅ 闭 |

### 1.2 SHOULD_FIX（处置摘要）

S1（V1⑥ 判别行措辞不钉住 M2 条件）· S2（等价性需「合法窗口」限定）· S3（[temp.inst]/11 依据失真）·
S4（发现式扫描未闭合 + 缺反向面）· S5（D4 应「改 2 补 1」+ tasks 缺注释任务）· S6（规范面适用对象漏 crossbar）·
S7（delta 缺「溢出安全」条款）· S8（Status 行承载审稿链）⇒ **全部处置**（载体见 ADR D1′/D2/D4/D5/V2/V3/V4/V8 与 change 工件）。

### 1.3 NIT
R10①（ADR-010 与本篇无关 ⇒ Parent 已改）· R10②（登记路径应为 `.rddf/checks/guard-reachability.md`）· R11（诊断不可定位 ⇒ D7 + `axi_first_overlapping_pair`）⇒ **全部处置**。

---

## 2. critic 第 1 轮（**REJECT · mergeable: no · scope_exceeded: false**）

**profile**：`arch`（ADR）+ `plan`（change 工件）。
**结论**：3 BLOCKER + 8 SHOULD_FIX + 6 NIT。

### 2.1 BLOCKER 与处置

| # | finding | 处置 | 状态 |
|---|---|---|---|
| B1 | **缺回滚路径**（仓内 arch 判据明文：`ADR-078:234`「缺备选方案 / 缺回滚路径 / 自相矛盾 / 把未决写成已决 ⇒ 任一命中即 BLOCKER」） | 新增 **§4.4 回滚路径**（触发条件 / 回滚动作 / 回滚后旧语义 / 回滚成本 + append-only 登记 + 全程可回滚 + 回滚 vs 修订分工）+ **§4.5 修订流程** | ✅ 闭（复审确认） |
| B2 | **所引先例与结论相反**：ADR-037 的 Decision 是「Defer physical removal by 6 months」，其 §3 明写弃用期理由 = 让外部 fork 看到 `[[deprecated]]` | 新增 **事实 ⑮** + D3「**弃用期自裁**」段（不设日历锁 + 针对**仓外下游**的四条显式理由 + 代价如实承认 + 迁移指引写全）+ 先例改述为「**移除资格** + 条件化观察期」 | ✅ 实质闭合（复审）；⚠️ 理由② 措辞失真 ⇒ 见 §3 SHOULD_FIX |
| B3 | 本篇与关联 change **正面矛盾**（change 工件仍是 rev.1 口径）+ delta 含不可满足条款 | change 4 件工件**全部回改**到 rev.3；ADR 元数据改「回改完成前不得开工」+ 新增 **§7 口径清单**（11 行 × rev.3 口径 × 载体） | ✅ 主体闭合（复审）；⚠️ 回改引入 1 处新矛盾 ⇒ 见 §3 |

### 2.2 SHOULD_FIX（8 条）与处置

S1（M2 判别行）· S2（合法窗口限定）· S3（依据订正）· S4（消费者集合口径 + 反向面）· S5（改 2 补 1）·
S6（规范面适用对象）· S7（delta 溢出安全条款）· S8（Status 瘦身）⇒ **全部落地**（复审从 diff 确认方向正确）。

### 2.3 NIT（6 条）与处置
门径表述（→ `verify_openspec_delta.sh`）· §6.4 限定 · V4 不硬编码计数 · D7 返回形态 ·
修订流程定义 · 登记路径 ⇒ **全部落地**。

---

## 3. critic 第 2 轮（**复审** · **REJECT · mergeable: no · scope_exceeded: false**）

**范围**：只判「上一轮 BLOCKER 是否闭合」+「新 diff 是否引入新 BLOCKER」。

### 3.1 上一轮 BLOCKER 的闭合判定（复审原文）

- **B1 闭合** —— §4.4 四要素齐全 + §4.5 分工。
- **B2 实质闭合** —— 事实 ⑮ 与 ADR-037 逐句一致；**但新引入理由② 失真**（见下）。
- **B3 主体闭合** —— delta 不可满足 Scenario 已删、4 件工件已回改；**但本轮新增一处同类矛盾**（见下）。

### 3.2 新增 BLOCKER（1 条）与处置

**B4 —— AC1 第 ⑥ 行用的是「非法窗口」**

- **事实**（可复算）：`a = {0xFFFF_FFFF_FFFF_FFF0, 0x20}` ⇒ `base & (size-1) = 0xF0 & 0x1F = 0x10 ≠ 0` ⇒ **非法**；
  `b = {0xFFFF_FFFF_FFFF_FF80, 0x100}` ⇒ `0x80 & 0xFF = 0x80 ≠ 0` ⇒ **非法**。
- **三重问题**：① 与 delta「非法窗口 MUST NOT 对该形态给出结论」**正面冲突**；
  ② 与自身声明的形态「较小者刚好结束于 `2^addr_width`」**算术矛盾**（`0xFFF...FF0 + 0x20 = 2^64 + 0x10 ≠ 2^64`）；
  ③ M2 的**唯一**判别行建立在非法输入上 ⇒ **判别力地基不成立**。
- **处置**：改用 critic 给出的合法替代行 ——
  `a = {0xFFFF_FFFF_FFFF_FFE0, 0x20}` · `b = {0xFFFF_FFFF_FFFF_FFC0, 0x40}`
  ⇒ **architect 已实测**：两者 `base % size == 0`（合法）· 两者 `base + size` **均恰为 `2^64`**（回绕为 0）
  · 正确实现判「**重叠**」· `base + size` 版判「**不重叠**」⇒ ⇒ **判别力成立且窗口全部合法**；
  并在 V1 增设「MUST 断言 `axi_window_is_valid(a) && axi_window_is_valid(b)`」。
- **状态**：✅ **已按 rev.4 修**（ADR V1 的形态描述 + change 侧表值）—— ⚠️ **但本轮已用满 critic 预算，未经第 3 轮确认**。

### 3.3 复审的 SHOULD_FIX（3 条）与处置

| # | finding | 处置 | 状态 |
|---|---|---|---|
| SF-1 | ADR D3 理由②「本仓**无** `[[deprecated]]` 可警告通道」**不成立**（ADR-036 正是用 `[[deprecated]]` 标注 `ch_bool` 的 `&&`/`||`） | 改为「**`[[deprecated]]` 无法表达对「形状约束」的『警告但放行』**（它标注**符号**，本约束的对象是**窗口表的取值**）」 | ✅ 已修（rev.4） |
| SF-2 | `proposal.md:8` 写「ADDED **×2**」而 delta 实为 **4** 条 | 改为 ×4 并列条目 | ✅ 已修（builder 侧） |
| SF-3 | ADR D1 称「顺带消除 8/4 条手抄重复」，而 design 只写「上移」 | D1 补「**MUST 收敛成单个 `windows_are_valid()` 循环**（crossbar 形态）⇒ MUST NOT 只原样搬位置」；design §2.2 同步 | ✅ 已修（rev.4 + builder 侧） |

### 3.4 复审的 NIT（4 条）与处置

| # | finding | 处置 | 状态 |
|---|---|---|---|
| N1 | `design.md:130` 笔误「两**非** `static_assert`」 | 应为「两两」 | ✅ 已修（builder 侧） |
| N2 | Status 行仍承载轮次流水 | 已瘦身为「Draft · rev.4 · 轮次流水见 `.rddf/reviews/`」 | ✅ 已修（rev.4） |
| N3 | V4「D10 后为 7 张」与 design「第 8 个窗口」口径不一致 | V4 改为「D10 给**同一张** `CrossTestMap` 加窗口 ⇒ **表数仍 6**」 | ✅ 已修（rev.4） |
| N4 | delta 的「优先级不可依赖」Scenario 前提空真（两窗口相交已被编译期拒收 ⇒ 不可达） | 已加注「**设计约束（代码评审判）**，非可执行判据；verifier MUST NOT 为它构造运行期用例」 | ✅ 已修（builder 侧） |

---

## 4. 结论与状态

| 项 | 状态 |
|---|---|
| oracle | 1 轮 · **不通过** ⇒ 4 BLOCKER 全闭 |
| critic 第 1 轮 | **REJECT** ⇒ 3 BLOCKER 全闭 |
| critic 第 2 轮（复审） | **REJECT** ⇒ 新增 **1 BLOCKER（B4）** ⇒ 已按 **rev.4** 修并用**实测**验证；3 SF + 4 NIT **全部已修** |
| **ADR Status** | **Accepted**（**rev.4** · 2026-11-29）—— 用户裁决 = 认可实测证据、不补第 3 轮；剩余 finding 已全部闭 |
| 预算 | critic **2/2 已用** ⇒ 第 3 轮由**用户明确批准**的方式解决（**批准「不补」**，以实测证据替代） |

### 4.1 未闭合项（如实登记）

1. **B4 的闭合未经独立复审**（预算用满）⇒ 现有证据 = architect 的**实测**
   （两窗口 `base % size == 0` 合法 · 两者 `base + size` 均恰为 `2^64` · correct=重叠 / mutant=不重叠）
   ⇒ ⇒ 是否补一轮由**用户批准**。
2. **rev.4 的 4 项修改未经任何评审**（SF-3 / N1 / N4 / SF-2）⇒ 均为**机械性**修订
   （措辞 / 计数 / 注释 / 表值），无架构内容变更 ⇒ 风险低但仍属「未经审」。
3. 复审未能 1:1 核对上一轮的 8 SF + 6 NIT（因为本报告当时尚未落盘）⇒ 本轮已补齐逐条对账。

### 4.2 给用户的裁决点

- **A（推荐）**：认可 B4 的实测闭合证据 ⇒ **不补第 3 轮** ⇒ 直接转 `Accepted` 并进入 planner 的 improvement + 立项。
- **B**：要求补第 3 轮 critic（需你明确批准）⇒ 只验 B4 闭合 + 新增 diff。
- **C**：改 ADR D3 的「不设弃用期」裁决（唯一跨仓破坏面）⇒ 需先定观察期形态，再回 architect。
