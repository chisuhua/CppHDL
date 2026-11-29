# ADR-081 —— AXI 互连**地址窗口表**的**两两不重叠**编译期校验

- **Status**: **Accepted**（**rev.4** · 2026-11-29 · 审稿链：oracle 1 轮（不通过 ⇒ 4 BLOCKER 全闭）+ critic 2 轮（第 1 轮 REJECT ⇒ 3 BLOCKER 全闭；复审 REJECT ⇒ 新增 1 BLOCKER 已按 rev.4 修并用**实测**闭合）；**用户 2026-11-29 裁决 = 认可实测证据、不补第 3 轮**；轮次流水见 `.rddf/reviews/ADR-081-axi-window-table-non-overlap-guard.md`）
- **Date**: 2026-11-29
- **Author**: architect 角色（build agent）
- **Parent**: capability **`axi-interconnect-routing`**（`openspec/specs/axi-interconnect-routing/spec.md`）· **ADR-078 D10**（crossbar 2×6→2×7 的端口面扩张）· **ADR-037**（stub 退役 · **移除资格**的先例）
- **关联**: **ADR-077**（两级顶层与 SoC 组合）· **ADR-079**（full 线取指链 · D-4′「fetch/DMA 是否共从口」**未裁** ⇒ 与本篇**正交**）
- **关联 change**: `openspec/changes/axi-interconnect-window-overlap-guard-2026-11/`（**4/4 工件齐备**；⚠️ 口径已回改到本篇 rev.3 ⇒ 回改清单见 §7 ⇒ **回改完成前不得开工**）
- **外部对照**: LiteX 2026.08 `SoCBusHandler.add_slave` 的**重叠硬检查**（`litex/soc/integration/soc.py:915-924` · `check_region_overlap` 定义 `:477`）
- **审稿记录**: `.rddf/reviews/ADR-081-axi-window-table-non-overlap-guard.md`（**待写**）
- **取代关系**: **不取代**任何 ADR；本篇只定「窗口表的**形状约束**与**拒收机制**」。未来的**豁免**走本篇的**修订**流程（§4.5 定义）；**回滚**走 §4.4。

---

## 1. 背景与问题

### 1.1 实测事实（可复算 · 逐条已复核源码；标「实测」者附探针结果）

| # | 事实 | 证据 |
|---|---|---|
| ① | `axi_window_is_valid()` **只查单个窗口自洽**（`size` 非 0 且为 2 的幂 · `base` 按 `size` 对齐） | `include/axi4/interconnect_common.h:42-44` |
| ② | `axi_window_fits()` **只查窗口落在 `addr_width` 位地址空间内**；**`addr_width == 64` 时恒返回 true**（不兜底 64 位回绕） | `include/axi4/interconnect_common.h:55-57` |
| ③ | `AxiLiteCrossbar::windows_are_valid()` **逐窗口**调 ①+② 并查 `target` 合法 ⇒ **无任何两两比较** | `include/axi4/axi_lite_crossbar.h:265-282` |
| ④ | `AxiInterconnect4x4` 的编译期校验是 **8 条逐窗口 `static_assert`** ⇒ **无任何两两比较** | `include/axi4/axi_interconnect_4x4.h:266-281` |
| ⑤ | `AxiLiteMatrix2x2::decode_addr` 内嵌 **4 条逐窗口 `static_assert`** ⇒ **无任何两两比较** | `include/axi4/axi4_lite_matrix.h:239-248` |
| ⑥ | **重叠时的运行期解 = 「窗口越靠前优先级越高」**（crossbar 倒序循环 + `select` 覆盖 ⇒ 窗口 0 恒赢；4×4 为 `select` 链；2×2 为 `select(h0,false,h1)`）⇒ ⇒ **静默错路由** | `axi_lite_crossbar.h:297-309` · `axi_interconnect_4x4.h:282-289` · `axi4_lite_matrix.h:249-252` |
| ⑦ | ⚠️ **重叠的解未被任何规范性契约定义**：capability `axi-interconnect-routing` **无** overlap / priority 条款；`include/axi4/AGENTS.md`「互连层」7 条契约**无** ⇒ ⇒ 属**未定义行为**，**不是**「已定义语义」 | spec 全文 · `include/axi4/AGENTS.md:87-88` |
| ⑧ | **仓内窗口表实为 6 张，全部两两不重叠**：`AxiDefaultInterconnectMap`（`interconnect_common.h:62`）· `AxiLiteDefaultMatrixMap`（`:73`）· `SocCrossbarMap`（`examples/riscv-soc/src/rv32i_soc_top.h:56`）· 2×2 `SparseTestMap`（`tests/test_axi_lite_matrix_2x2.cpp:43`）· 4×4 `SparseTestMap`（`tests/test_axi_interconnect_4x4.cpp:40`）· crossbar `CrossTestMap`（`tests/test_axi_lite_crossbar.cpp:43` · 7 窗口） | 同左（**发现式扫描**产出）|
| ⑨ | ⚠️ **类作用域的 `static_assert` 在「仅类型别名」时不被求值**（类型别名**不**实例化类模板）⇒ ⇒ 「期望编译失败」的判据 TU **MUST 强制实例化** | **实测**：crossbar + 非法窗口 + 仅 `using Dut = ...` ⇒ **exit 0**；加 `static_assert(sizeof(Dut) > 0, "")` ⇒ **exit 1** 且诊断命中守卫文本 |
| ⑩ | ⚠️ **4×4 / 2×2 的既有逐窗口断言位于「非 static 成员函数」体内**（`decode_addr`）⇒ ⇒ 仅在该成员函数被 **odr-use**（实例化）时求值 ⇒ ⇒ 判据**不应**依赖该时机（**注**：`decode_addr` **不是**虚函数 ⇒ 不涉 [temp.inst]/11；依据是「非 static 成员函数体仅在被 odr-use 时实例化」） | **实测**：4×4 / 2×2 + 非法窗口 + `sizeof(Dut) > 0` ⇒ **exit 0**；改 `template class ...;` ⇒ **exit 1** 且断言触发 ⇒ ⇒ 真实装配路径**会**触发，但时机不受本仓控制 |
| ⑪ | **`AxiLiteMapWindow` 带 `target`** ⇒ 「同一从口的两个不连续区间」**已**可用两个**不重叠**窗口指向同一 `target` 表达 ⇒ ⇒ **别名不需要重叠**；`AxiAddrWindow`（4×4 / 2×2）**无 `target`** ⇒ 窗口下标**恒等于**从口下标 ⇒ ⇒ 重叠**只能**造成错路由，**永远不可能**造成别名 | `interconnect_common.h:86-90` vs `:34-37` |
| ⑫ | **仓内只有 2 处注释声明优先级语义**（crossbar `axi_lite_crossbar.h:298` · 2×2 `axi4_lite_matrix.h:252`）；4×4 的 `axi_interconnect_4x4.h:282-289` 是 select 链、**无注释** | 同左 |
| ⑬ | ⚠️ **「互连层」7 条契约的适用对象只列 2 个组件**（`AxiInterconnect4x4` + `AxiLiteMatrix2x2`）⇒ **不含** `AxiLiteCrossbar`（**既有遗漏**）⇒ ⇒ 新增覆盖 3 个组件的条款 MUST 一并闭合 | `include/axi4/AGENTS.md:87-88` · `openspec/specs/axi-interconnect-routing/spec.md` 的适用对象段 |
| ⑭ | LiteX 在 `add_slave` 时做**重叠硬检查**（区间相交 ⇒ `SoCError`）⇒ ⇒ LiteX **没有**本仓这个缺口 | `litex/soc/integration/soc.py:915-924` |
| ⑮ | ⚠️ **ADR-037 的 Decision 是「Defer physical removal by 6 months (until 2027-04-17)」**，其 §3 明写弃用期的理由 =「让**外部 fork** 看到 `[[deprecated]]` 诊断并有时间反应」⇒ ⇒ 先例确立的是**移除资格** + **条件化的**观察期，**不是**「未定义行为一律免弃用期」 | `docs/adr/ADR-037-cache-stub-removal.md:55-60`（Decision）· `:84-100`（§3） |

### 1.2 问题

**互连的「地址窗口表」是整个 SoC 的路由真相，但它的编译期校验只覆盖「单窗口自洽」，不覆盖「窗口之间不重叠」。**
⇒ ⇒ 两窗口区间相交时：**编译通过** · 零报错 · 零日志 ⇒ ⇒ 访问被**静默路由到错的从口**
⇒ ⇒ 只在「某地址恰落在重叠区」时显形 ⇒ ⇒ 在回归里表现为「某个外设偶发不响应」⇒ ⇒ **发现成本极高**。

### 1.3 为什么现在

full 线正要接第二套、第三套窗口表（S4c-1b → S4c-2 · crossbar 2×6→2×7 · **+19 根端口** · ADR-078 D10
→ S4c-3 · `AxiInterconnect4x4` + L2/DRAM）⇒ ⇒ 事实 ⑧ 的 6 张表零使用重叠是**巧合**，不是**机制**。
⇒ ⇒ 且这是唯一一个「Lite-X 明确优于本仓」且改造成本极低的点（事实 ⑭）。

### 1.4 范围边界（本篇**不**回答的）

D-4′（fetch/DMA 共口）· 区域属性（`mode`/`cached`）· 互连级 timeout · CSR 总线分离 · 地址自动空洞分配
⇒ ⇒ 各自独立。

---

## 2. 决策

> **决策面 = D1–D7**。

### D1 —— **窗口表 MUST 两两不重叠；MUST 在编译期被拒收；守卫 MUST 位于类作用域；判据 MUST 唯一**

- 每个互连组件 MUST **引用唯一的判据** `axi_windows_non_overlapping`（MUST NOT 写第二份）⇒ ⇒
  **MUST NOT** 只在某一层（如 SoC 装配层）检查 —— 缺陷在**库层**，任何 `Map` 都能触发。
- 拒收 MUST 是**编译期**的 ⇒ ⇒ **MUST NOT** 只在运行期报错、**MUST NOT** 引入运行期节点。
- ⚠️ **守卫 MUST 位于类作用域** ⇒ ⇒ **MUST NOT** 放在非 static 成员函数体内
  （事实 ⑨⑩：那里不被求值 / 求值时机不受控）⇒ ⇒
  **本篇同时把 4×4 的 8 条 / 2×2 的 4 条既有逐窗口断言上移到类作用域**
  ⇒ ⇒ ⚠️ **MUST 收敛成单个 `windows_are_valid()` 循环**（crossbar 形态，`axi_lite_crossbar.h:265-282`）
  ⇒ ⇒ **MUST NOT** 只把 8/4 条原样搬到类作用域（那样**重复与 message 分叉并未消除**，
  「成本近乎为零」的论据也不成立）。

### D1′ —— **新增互连组件时 MUST 同批接入；覆盖面 MUST 是发现式且带反向面**

- 新增互连组件 MUST 在**同批**接入该判据 ⇒ ⇒ 护栏覆盖面 MUST **发现式**扫描
  「**以 `Map::windows` 为数据源的互连组件**」⇒ ⇒
  ⚠️ **MUST NOT** 只按字面 `Map::windows` 匹配（经别名 / 转发读取者会漏扫 ⇒ ⇒ 漏接恒绿）。
- ⇒ ⇒ **反向面**：新增消费者 MUST 出现在接入清单中 ⇒ ⇒ 否则红。

### D2 —— **窗口语义 = 「有效覆盖集」；判据 MUST 溢出安全；相邻 MUST 判为不重叠**

- **有效覆盖集** = `[base, min(base + size, 2^addr_width))`（= 运行期 `window_hit` 的掩码比较语义）
  ⇒ ⇒ **溢出部分 MUST NOT 回绕到低地址**。合法窗口满足 `base + size ≤ 2^addr_width`
  ⇒ ⇒ **仅** `addr_width == 64` 时可**恰等于** `2^addr_width`（命中集触顶截断）。
- **相邻不算重叠**（前窗末 == 后窗首 ⇒ 不相交）。
- **判据 MUST 溢出安全** ⇒ ⇒ **MUST NOT** 用 `base + size` 与另一窗口的 `base` 比较
  ⇒ ⇒ MUST 用「**小数减大数 + 比 `size`**」。
- **等价性骨架**：`a.base ≤ b.base` ⇒ 覆盖集相交 ⟺ `b.base < a.base + a.size` ⟺ `b.base − a.base < a.size`
  ⇒ ⇒ 与「有效覆盖集不相交」**完全等价** ⇒ ⇒ 无漏判 · 无误判。
  ⚠️ **等价性仅对合法窗口成立**（base 非对齐 ⇒ 掩码命中集为空 ⇒ 由既有单窗口校验**先行拒收**）。

### D3 —— **三个组件统一口径**（**移除未定义行为**，不是收窄已定义契约）

- 事实 ⑦ ⇒ 重叠的解**未被任何规范性契约定义** ⇒ ⇒ 属**未定义行为** ⇒ ⇒
  D3 是「**移除未定义行为**」，**不是**「单方面收窄已定义契约」⇒ ⇒ **不越权**。
- **采纳理由**：① 事实 ⑧：仓内 6 张表**零使用**重叠 ⇒ ⇒ 移除**不影响任何现存行为**；
  ② 「s0 优先」是**未定义行为的副产品**（事实 ⑥⑦ 的解码顺序产物）⇒ ⇒ **不是契约**；
  ③ 「窗口表」是**一个概念** ⇒ ⇒ 三个组件**两套口径**（两个拒收、一个接受）**比统一移除更坏**。
- ⚠️ **弃用期自裁**：**不设日历锁 / 警告期**。**显式理由**（针对**仓外下游**，不只「仓内零使用」）：
  ① 收窄的是**未定义行为**（事实 ⑦）⇒ ⇒ 下游若依赖它 ⇒ 依赖的是未定义行为；
  ② ⚠️ **`[[deprecated]]` 无法表达对「形状约束」的「警告但放行」** —— 它标注的是**符号**
  （ADR-036 用它标注 `ch_bool` 的 `&&`/`||`），而本篇约束的对象是**窗口表的取值**
  ⇒ ⇒ 常规弃用机制在此**无对应形态**（事实 ⑮ 的「先给警告再移除」无从落地）；
  ③ 代之以**公开面登记 + 迁移指引 + CHANGELOG + 回滚路径（§4.4）**作为通知机制；
  ④ ⚠️ **代价如实承认**：**仓外下游若使用重叠窗口表 ⇒ 升级后编译失败（无过渡期）**
  ⇒ ⇒ 迁移指引 MUST 写全：「改用不重叠窗口表；确需『同一从口的不连续区间』⇒ 走
  `AxiAddrWindow` 加 `target` 的 API 扩展（事实 ⑪ ⇒ **与重叠无关**）」。
- ⚠️ **退路（若复审判定统一移除的代价高于收益）** = 只管 crossbar + 4×4 ⇒ ⇒
  退路**MUST 落到具体动作**：① 2×2 的 `decode_addr` **保留**「s0 优先」语义；
  ② `axi4_lite_matrix.h:252` 注释 **MUST 改写**为「重叠形态 = 未定义行为，本组件**不**拒收」；
  ③ `public-api-surface.md`「行为变更」节 **MUST +1 行**登记该差异；
  ④ §6 的已知边界 **MUST 登记**「2×2 仍可静默错路由」。

### D4 —— **MUST NOT 依赖「窗口顺序即优先级」语义；改 2 处注释 + 补 1 处**

- 一旦两两不重叠被强制，「优先级」**永远不会被触发** ⇒ ⇒ 「窗口 0 优先」从「已定义语义」降级为
  「解码顺序的偶然结果」⇒ ⇒ **任何新逻辑 MUST NOT 依赖它**。
- ⇒ ⇒ **注释订正面 = 仓内 2 处 + 补 1 处**（事实 ⑫）：
  ① 2×2 `axi4_lite_matrix.h:252`（`// s0 优先（窗口重叠时）`）**改**
  ② crossbar `axi_lite_crossbar.h:298`（`// 窗口越靠前优先级越高`）**改**
  ③ 4×4 `axi_interconnect_4x4.h:282-289`（select 链，**无注释**）**补** 1 处说明

### D5 —— **判别力 MUST 落在「守卫真的接上了」；TU MUST 强制实例化；token MUST 纯 ASCII**

- helper 存在但**没接上** ⇒ 所有 TU 照旧编译 ⇒ ⇒ 任何「测 helper」的用例**恒绿**⇒ ⇒
  判别力 MUST 来自**真编译**判据。
- ⚠️ **判据 TU MUST 强制实例化被测组件**（事实 ⑨）⇒ ⇒ TU MUST 含
  `static_assert(sizeof(Dut) > 0, "")` ⇒ ⇒ 该式要求**完整类型** ⇒ ⇒ 类作用域守卫即被求值
  （**跨编译器稳定**，不依赖事实 ⑩ 的 odr-use 时机）。
- **诊断 MUST 可定位** ⇒ ⇒ MUST 同时断言**诊断命中纯 ASCII token**（如 `axi-window-overlap-guard`），
  中文仅作人读说明 ⇒ ⇒ 抗 locale / 非 ASCII 编码漂移（否则判据会变成**永红**）。

### D6 —— **借鉴边界：只借 Lite-X 的「构建期重叠硬检查」纪律**

**借鉴**事实 ⑭ 的「形状错误 MUST 在构建期暴露」；**不借鉴** Lite-X 的互连 RTL / `Wishbone` 协议 /
共享总线拓扑 / 单 outstanding 仲裁（⇒ 本仓 AXI 路径已含 ID / burst / DECERR / error responder，
**强于** LiteX ⇒ ⇒ 「未映射地址靠 timeout」的错误语义**不引入**）。

### D7 —— **诊断 MUST 能点名冲突的两扇窗口**

`static_assert` 的 message **不能内插** ⇒ ⇒ helper MUST 提供 `axi_first_overlapping_pair(windows)`
⇒ ⇒ 返回**窗口下标对**（`i * 1000 + j`，N ≤ 8 ⇒ 编码唯一可解；−1 = 无重叠）⇒ ⇒ 供开发者二分定位。

---

## 3. 选项对比表

| # | 选项 | 结论 | 理由 |
|---|---|---|---|
| ① | **运行期**检测 | ❌ **拒** | 错路由在报错前**已发生** ⇒ 报告太晚 ⇒ 发现成本**不降反升**；且与本仓「编译期暴露」纪律冲突 |
| ② | 只在 **SoC 装配层**加断言 | ❌ **拒** | 缺陷在**库层** ⇒ 装配层只挡**一处** ⇒ 4×4 / 2×2 的消费者**零保护** ⇒ 且成「同一概念两处真相」 |
| ③ | 只管 crossbar + 4×4（2×2 保留「s0 优先」） | ⚠️ **次优**（D3 的退路） | 事实 ⑦ 推翻了它唯一的论据（「重叠是已定义契约」**不成立**）⇒ ⇒ 「同一概念两套口径」的理由消失 ⇒ ⇒ 而口径 A 的**实测代价为 0**（事实 ⑧）⇒ ⇒ 口径 A 的成本**低于**口径 B 的长期分叉成本 |
| ④ | 库层 helper + **三个组件统一**拒收（**类作用域**） | ✅ **采用** | 库层一次收口 + **判据唯一** + 类作用域（消除 odr-use 时机依赖）⇒ ⇒ 零运行期开销 · 零端口面变化 · 6 张表全部照旧编译 ⇒ ⇒ 代价 = **移除一处未定义行为**（事实 ⑦ ⇒ 非契约）+ 公开面登记 + 仓外下游无过渡期（D3 的显式代价） |

---

## 4. 后果 / 代价

### 4.1 正面

- **静默错路由在编译期暴露** ⇒ ⇒ 把「偶发外设不响应」这类**高发现成本**缺陷前移为**编译错误**。
- **零运行期开销** · **零端口面变化** · **零运行期行为变化**（事实 ⑧）。
- **顺带修复事实 ⑩**：4×4 / 2×2 的既有逐窗口断言从「依赖 odr-use 时机」升为**类作用域承重**。
- 与 LiteX 的**构建期纪律**对齐（唯一一处 Lite-X 明确优于本仓且成本极低的点）。

### 4.2 负面 / 代价

- **移除 2×2 的未定义行为**（D3）⇒ ⇒ MUST 登记为**公开 API 行为变更**
  （`public-api-surface.md`「行为变更（非符号移除）」节）⇒ ⇒ 该节**无机器探针** ⇒ ⇒
  **只人读** ⇒ ⇒ 迁移指引 MUST 自足：「下游若用过 2×2 的重叠窗口 ⇒ **编译失败** ⇒ 改用不重叠窗口表」。
- ⚠️ **仓外下游无过渡期**（D3 的自裁）⇒ ⇒ 这是本篇**唯一**的跨仓破坏面 ⇒ ⇒ 已由「公开面登记 +
  迁移指引 + CHANGELOG + 回滚路径（§4.4）」四项补偿。
- **新增一条编译期约束** ⇒ ⇒ 「同一从口的不连续区间」（4×4 / 2×2 需给 `AxiAddrWindow` 加 `target`）
  走**独立的 API 扩展**，**不是**走本篇豁免 ⇒ ⇒ 本篇**不**为它开豁免口。
- **规范面适用对象须补**（事实 ⑬）⇒ ⇒ 触及 `include/axi4/AGENTS.md` 与主 spec 的适用对象段。

### 4.3 风险

| 风险 | 缓解 |
|---|---|
| 溢出实现写错（用 `base + size`） | D2 等价性骨架 + V1⑥ 的**溢出声判别行**（⚠️ 判别行形态 MUST 是「两个都靠近 `2^addr_width` 上界、较小者恰止于该上界」⇒ **实测**：「高窗口 vs 低地址」两实现**同答** ⇒ **无判别力** ⇒ 不得用作判别行）|
| 判据只落在 helper（没接上）⇒ 恒绿 | **D5**：真编译 + **接线**判据（AC3）|
| 「期望编译失败」被无关编译错误伪装 | **D5**：MUST 同时断言**诊断命中纯 ASCII token** |
| TU 未强制实例化 ⇒ 「期望编译失败」永不发生 | **D5**：TU MUST 含 `sizeof(Dut) > 0`（事实 ⑨）|
| 「接了但在成员函数体内」⇒ 仍不承重 | **D5 + D1**：守卫 MUST 在**类作用域** ⇒ 判据 MUST 断言**位置**（不只「出现过该名字」）|
| 新增第 4 个互连组件时**漏接** | **D1′**：覆盖面 MUST 发现式 + **反向面**（新消费者未在清单 ⇒ 红）|

### 4.4 回滚路径（**承重**）

- **触发条件**：① 任一现有实例化点因本守卫**编译失败**（⇒ 判据误判）；② 下游反馈「重叠窗口表是既有意图」
  且**不接受**编译期硬失败；③ 判据自身被证伪（V1⑥ 的等价性在某个合法窗口上不成立）。
- **回滚动作**：revert 实施 commit ⇒ 连带回滚 helper（3 个符号）、3 处 `static_assert` 接入、
  4×4/2×2 既有断言的**位置回迁**、2 处注释改 + 1 处注释补、`include/axi4/AGENTS.md` 第 8 条与适用对象补齐。
- **回滚后旧语义**：= §6.1 的已知边界 —— 「重叠形态未被拒收 ⇒ 运行期按窗口顺序选一个」⇒ ⇒
  **静默错路由风险恢复**（与本篇实施前同）。
- **回滚成本**：实现侧 = 单个 commit 的 revert（**无数据迁移** · **无序列化格式变更** · **无 ABI 变更** ·
  **无端口面变更** ⇒ **全程可回滚**）；登记侧 = `public-api-surface.md`「行为变更」行与
  `docs/CHANGELOG.md` 一行 **只能追加撤销行、MUST NOT 删除**（append-only ⇒ 审计链完整）。
- **回滚 vs 修订的分工**：① 判据**本身错了** ⇒ **回滚**；② 判据对，但「某处确需重叠」⇒ **修订**
  （§4.5）⇒ ⇒ **MUST NOT** 用回滚处理「确需重叠」。

### 4.5 修订流程（**豁免**的通道）

- **谁批**：architect 角色（ADR 修订）+ 用户确认（涉**跨仓破坏面**，见 D3）。
- **改什么**：本篇新增一条**豁免条款**（限定组件 / 限定窗口表形态 / 限定条件）+ **公开面登记** + **CHANGELOG**。
- **代码形态**：该组件 MUST **显式**声明其「允许重叠」意图（如独立的 Map 类型或模板参数）⇒ ⇒
  **MUST NOT** 通过「把断言删掉」实现豁免 ⇒ ⇒ 否则「豁免」会退化成「随手关掉守卫」。

---

## 5. Verification（可勾选验收判据）

> **前瞻方法**（不是「已跑完」的日志）。载体 = `openspec/changes/axi-interconnect-window-overlap-guard-2026-11/`。

- [ ] **V1（helper 语义）**：3 个 helper 是**纯 `constexpr`**；`STATIC_REQUIRE` 覆盖 **6 行**
      （相邻 / 分离 / 部分重叠 / 完全包含 / 同 base 不同 size / **溢出声判别行**）⇒
      期望值 MUST 按**有效覆盖集（截断）语义**手推 ⇒ ⇒ 注释 MUST **并列写出**「按无界半开区间语义会得到什么」
      ⇒ ⇒ ⑥ MUST 是「两个窗口**均合法**（`axi_window_is_valid` 通过）**且均恰止于** `2^addr_width`，
      其中一个被另一个**完全包含**」形态 ⇒ ⇒ 并 MUST 断言
      `axi_window_is_valid(a) && axi_window_is_valid(b)`
      （证明判别行**不踩非法窗口** ⇒ ⇒ 与「非法窗口 MUST 由单窗口校验先行拒收」不冲突）。
- [ ] **V2（接线 + 位置）**：三个互连组件 MUST **引用**该判据 ⇒ 且守卫 MUST 位于**类作用域**
      ⇒ ⇒ 判据 MUST 命中**调用点**（非「文件里出现过这个名字」）⇒ ⇒ **位置**也 MUST 被断言。
- [ ] **V3（承重 · 真编译）**：**重叠窗口 TU MUST 编译失败**且**诊断命中纯 ASCII token**；
      **非重叠 TU MUST 编译成功**；**TU MUST 含 `static_assert(sizeof(Dut) > 0, "")`**；
      每个组件各一条重叠 TU ⇒ ⇒ 覆盖面 MUST **发现式**（窗口表消费者集合）⇒ ⇒
      **反向面**：新增消费者未在接入清单 ⇒ **红**。
- [ ] **V4（零行为变化）**：仓内**全部**窗口表（**发现式扫描**产出；**当前 6 张** ——
      ADR-078 D10 是给**同一张** `CrossTestMap` 加窗口 ⇒ ⇒ **表数仍为 6** ⇒ ⇒ **MUST NOT 硬编码计数**）
      **全部照旧编译**；三个组件的**端口面** / 路由锁存 / 仲裁 / DECERR / 复位**逐位不变**。
- [ ] **V5（mini 线零影响）**：判据 = `bash scripts/verify_examples_rtl_sim.sh` 的 **⑥/⑨ 等式**
      （**锚点引用** · **不手抄数字**：核级 = tsv `tb_rv32i_soc` 行 · SoC 级 = tsv `tb_riscv_soc` 行的
      `interp_checks` 列 —— ⚠️ **当前 = 16**，该行 note 文本里的「判据 10 条」**已陈旧**）
      + 双后端 parity + 扁平/层次化产物**零变化**。
- [ ] **V6（公开面登记）**：3 个新符号登记进「新增公开符号」节；2×2 的移除登记进「行为变更」节
      **且迁移指引写全** + `docs/CHANGELOG.md` 一行。
- [ ] **V7（变异自证）**：M1（相邻判成重叠）· M2（`base + size` 回绕版）· M3/M4/M5（去掉任一组件接入）·
      M6（去 `constexpr`）· M7（守卫留在成员函数体内 + TU 不强制实例化 ⇒ **恒绿** ⇒ MUST 由 V2/V3 的
      **位置**与**强制实例化**条款堵住）· M8（既有逐窗口断言回迁到成员函数体内 ⇒ 须由 V2 的位置断言抓住）
      ⇒ **每条 MUST 转红或如实登记为「无判别力」**。
- [ ] **V8（规范面适用对象闭合）**：`include/axi4/AGENTS.md` 与主 spec `axi-interconnect-routing`
      的**适用对象** MUST 补齐 `AxiLiteCrossbar`（事实 ⑬）⇒ ⇒ 否则新条款覆盖 3 个组件而规范面仍写 2 个。

### 5.1 AC 映射（供 verifier 对照 change 的 AC 列表）

| 本篇判据 | change AC | 载体 |
|---|---|---|
| V1 | **AC1** | `tests/test_axi_window_overlap_guard.cpp` |
| V2 | **AC2** | 护栏 G1（调用点 + 类作用域位置）|
| V3 | **AC3** | 护栏 G2/G3/G4/G5/G6（TU 强制实例化 + 发现式 + 反向面）|
| V4 | **AC4** | 发现式扫描 ⇒ 全部窗口表照旧编译 |
| V5 | **AC5** | 全量构建 + `ctest` + 产物端口表比对 |
| V6 | **AC6** | `public-api-surface.md` + `docs/CHANGELOG.md` |
| V8 | **AC7** | `include/axi4/AGENTS.md` + 主 spec 适用对象 |
| V7 | （判别力自证） | 变异清单（`design.md` §4）|

---

## 6. 已知边界与未决项（如实登记）

1. **编译期拒收是唯一防线**：运行期解码在重叠形态下**仍**按窗口顺序选一个（事实 ⑥）⇒ ⇒
   本篇**不**改变运行期行为 ⇒ ⇒ 该形态在**编译期已被拒收** ⇒ ⇒ **不可达** ⇒ ⇒
   ⇒ 「MUST NOT 静默按窗口顺序选中」**不是**本篇的条款（那是**不可满足**的条款 ⇒ 不得进 spec）。
2. **只管重叠，不管覆盖度**：哪些地址段**没被任何窗口覆盖**（⇒ 访问落到 DECERR）**不在本篇**。
3. **不校验跨组件的窗口语义一致性**：mini SoC / full SoC / full 互连三张表之间的**语义**关系属 SoC 装配层。
4. **`addr_width == 64` 的边界**：既有 `axi_window_fits` 在该宽度下**恒真**（事实 ②）⇒ ⇒
   本篇按**有效覆盖集（截断）**语义判定 ⇒ ⇒ 两者**互补**，**不重复也不冲突**。
5. **D2 的等价性仅对合法窗口成立**（base 非对齐 ⇒ 掩码命中集为空）⇒ ⇒ 该形态由既有单窗口校验先行拒收。
6. **D-4′ 未裁**（fetch/DMA 共口）⇒ ⇒ 若后续裁「共口」⇒ ⇒ 需 **ID** ⇒ ⇒ I-L1 端口面 11→13 ⇒ ⇒
   属 ADR-079 的影响面清单，**本篇不预判**。

---

## 7. 本篇对关联 change 工件的**口径清单**（⚠️ **回改完成前不得开工**）

关联 change 的 4 件工件已按本篇 rev.3 **回改完毕**；下表登记**回改项与回改后的载体**（供 verifier 核对）：

| # | rev.2/rev.1 的分叉点 | rev.3 口径 | 回改后的载体 |
|---|---|---|---|
| ① | 窗口语义 = 无界半开区间 | **有效覆盖集（截断）** + 等价性 + 合法窗口限定 | `design.md` §1.1/§1.2 · delta R1/R2 |
| ② | 守卫放在成员函数体内 | **类作用域** + 4×4/2×2 既有断言**上移** | `design.md` §2.2 · `tasks.md` T2.2/T2.3 |
| ③ | TU 只 `using Dut = ...` | **MUST 含 `static_assert(sizeof(Dut) > 0, "")`** | `design.md` §3.2 · `tasks.md` T3.2 |
| ④ | token 用中文 | **纯 ASCII token** | `design.md` §2.2/§3.2 · `tasks.md` T2.4 |
| ⑤ | 窗口表 5 张 | **6 张**（发现式扫描 · 不硬编码计数） | `proposal.md` 事实 ⑧ / AC4 · `design.md` §3.3 |
| ⑥ | 重叠 = 「文档化的已定义语义」 | **未定义行为**（fact ⑦） | `proposal.md` 事实 ⑦ · `design.md` §1.4 · ADR D3 |
| ⑦ | 新增符号只列 2 个 | **3 个**（含 `axi_first_overlapping_pair`） | `design.md` §2.1/§6 · `tasks.md` T0.3 |
| ⑧ | delta 含**不可满足** Scenario | **已删除**；改为「重叠形态 MUST NOT 成为可依赖的行为（由编译期拒收保证）」 | delta **R3** 的 Scenario（`## ADDED Requirements` 第 3 条） |
| ⑨ | 登记路径写成 `scripts/guard-reachability.md` | **`.rddf/checks/guard-reachability.md`**（**由 `--render` 生成 ⇒ 禁手改**） | `proposal.md` §D · `tasks.md` T3.7 |
| ⑩ | 门径写成「`openspec validate` 通过」 | **实际门 = `scripts/verify_openspec_delta.sh`**（`openspec validate` **不在 CI 门内**） | `tasks.md` T5.4 |
| ⑪ | 未登记「规范面适用对象」缺口 | **AC7**（`include/axi4/AGENTS.md` + 主 spec 适用对象补 crossbar） | `proposal.md` AC7 · `tasks.md` T2.6/T5.4 |

### 7.1 **rev.4 的回改项**（复审后 · 2026-11-29）

| # | 项 | rev.4 口径 | 回改后载体 |
|---|---|---|---|
| ⑫ | **AC1 第 ⑥ 行用非法窗口**（`0xF0 & 0x1F = 0x10 ≠ 0`）⇒ 与「非法窗口 MUST 先行拒收」冲突 + 形态描述自相矛盾 | 改用**两个均合法**、且 `base + size` **均恰为 `2^addr_width`** 的窗口（`{0xFFFF…FFE0, 0x20}` × `{0xFFFF…FFC0, 0x40}`）⇒ 并 MUST 断言 `axi_window_is_valid(a) && axi_window_is_valid(b)` | `design.md` §3.1 表 ⑥ + `proposal.md` AC1 + `tasks.md` T1.1/T4.2 · ADR V1 |
| ⑬ | **D3 理由② 失真**（「本仓无 `[[deprecated]]` 通道」⇒ ADR-036 正是用它标注 `&&`/`||`） | 改述为「**`[[deprecated]]` 无法表达对「形状约束」的『警告但放行』**（它标注**符号**）」 | ADR D3（本节所在一篇）|
| ⑭ | **D1 的「顺带消除 8/4 条手抄重复」与 design 的「只上移」不一致** | 明确：既有 8/4 条 MUST **收敛成 `static constexpr windows_are_valid()` 循环**（**MUST NOT** 只原样搬位置）⇒ 且循环上界 MUST 是**常量 4 / 2** | ADR D1 · `design.md` §2.2 · `tasks.md` T2.2/T2.3 |
