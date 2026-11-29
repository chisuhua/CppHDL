# Proposal: AXI 互连窗口表的**两两不重叠**编译期校验

> **Change**：`axi-interconnect-window-overlap-guard-2026-11`
> **母 improvement**：`.rddf/improvements/axi-interconnect-window-overlap-guard-2026-11.md`（**待 planner 立项**）
> **架构依据**：**ADR-081**（`docs/adr/ADR-081-axi-window-table-non-overlap-guard.md` · **rev.4 · Accepted** · 2026-11-29）
> **外部对照**：LiteX 2026.08 `SoCBusHandler.add_slave` 的**重叠硬检查**（`litex/soc/integration/soc.py:915-924`
> · `check_region_overlap` 定义 `:477`）—— **借鉴其「构建期硬失败」纪律，不借鉴其实现**
> **spec 变更**：`axi-interconnect-routing` **ADDED ×4**（① 窗口表两两不重叠 ② 重叠判定溢出安全
> ③ 不依赖「窗口顺序即优先级」 ④ 重叠表在编译期被拒收）
> **性质**：**纯库层 · 零端口面变更 · 零运行期行为变更**（仓内全部窗口表两两不重叠）
> ⚠️ **口径基线 = ADR-081 rev.4 · Accepted**（2026-11-29）：本文件与 `design.md` / `tasks.md` / delta 已按
> rev.3 回改，rev.4 的 4 项（B4 的 ⑥ 行表值 + `axi_window_is_valid` 双断言 / SF-1 的 D3② 措辞 /
> SF-2 的 ADDED ×4 / SF-3 的 D1 收敛条款）亦已落地 ⇒ ⇒ **口径无分叉**（逐项见 ADR §7）

---

## Why

**互连的「地址窗口表」是整个 SoC 的路由真相，但它的编译期校验只覆盖「单窗口自洽」，不覆盖「窗口之间不重叠」。**

### 1.1 实测事实（可复算，逐条已复核源码；标「实测」者附探针结果）

| # | 事实 | 证据 |
|---|---|---|
| ① | `axi_window_is_valid()` **只查单个窗口自洽**（`size` 非 0 且为 2 的幂 · `base` 按 `size` 对齐） | `include/axi4/interconnect_common.h:42-44` |
| ② | `axi_window_fits()` **只查窗口落在 `addr_width` 位地址空间内**；**`addr_width == 64` 时恒返回 true**（不兜底 64 位溢出） | `include/axi4/interconnect_common.h:55-57` |
| ③ | `AxiLiteCrossbar::windows_are_valid()` **逐窗口**调 ①+② 并查 `target` 合法 ⇒ **无任何两两比较** | `include/axi4/axi_lite_crossbar.h:265-282` |
| ④ | `AxiInterconnect4x4` 的编译期校验是 **8 条逐窗口 `static_assert`** ⇒ **无任何两两比较** | `include/axi4/axi_interconnect_4x4.h:266-281` |
| ⑤ | `AxiLiteMatrix2x2::decode_addr` 内嵌 **4 条逐窗口 `static_assert`** ⇒ **无任何两两比较** | `include/axi4/axi4_lite_matrix.h:239-248` |
| ⑥ | **重叠时的运行期解 = 「窗口越靠前优先级越高」**（crossbar 倒序循环 + `select` 覆盖 ⇒ 窗口 0 恒赢；4×4 为 `select` 链；2×2 为 `select(h0,false,h1)`）⇒ ⇒ **静默错路由**（不是报错） | `axi_lite_crossbar.h:297-309` · `axi_interconnect_4x4.h:282-289` · `axi4_lite_matrix.h:249-252` |
| ⑦ | ⚠️ **重叠的解未被任何规范性契约定义**：capability `axi-interconnect-routing` **无** overlap / priority 条款；`include/axi4/AGENTS.md`「互连层」7 条契约**无** ⇒ ⇒ 属**未定义行为**，**不是**「已定义语义」 | `openspec/specs/axi-interconnect-routing/spec.md`（全文）· `include/axi4/AGENTS.md:87-88` |
| ⑧ | **仓内窗口表实为 6 张，全部两两不重叠**：`AxiDefaultInterconnectMap`（`interconnect_common.h:62`）· `AxiLiteDefaultMatrixMap`（`:73`）· `SocCrossbarMap`（`examples/riscv-soc/src/rv32i_soc_top.h:56`）· 2×2 `SparseTestMap`（`tests/test_axi_lite_matrix_2x2.cpp:43`）· 4×4 `SparseTestMap`（`tests/test_axi_interconnect_4x4.cpp:40`）· crossbar `CrossTestMap`（`tests/test_axi_lite_crossbar.cpp:43` · 7 窗口 · 含 `kErr` 档） | 同左（**发现式扫描产出**，非手写清单） |
| ⑨ | ⚠️ **类作用域的 `static_assert` 在「仅类型别名」时不被求值**（类型别名**不**实例化类模板）⇒ ⇒ 任何「期望编译失败」的判据 TU **MUST 强制实例化**被测组件 | **实测**：crossbar + 非法窗口 + 仅 `using Dut = ...` ⇒ **编译通过**（exit 0）；同 TU 加 `static_assert(sizeof(Dut) > 0, "")` ⇒ **编译失败**且诊断命中守卫文本 |
| ⑩ | ⚠️ **4×4 / 2×2 的既有逐窗口断言位于「非 static 成员函数」体内**（`decode_addr`）⇒ ⇒ 仅在该成员函数被 odr-use（实例化）时才求值 ⇒ ⇒ 判据**不应**依赖该时机（**非**虚函数 ⇒ 不涉 [temp.inst]/11） | **实测**：4×4 / 2×2 + 非法窗口 + `sizeof(Dut) > 0` ⇒ **编译通过**（exit 0）；改为 `template class ...;`（显式实例化整个类）⇒ **编译失败**且断言触发 ⇒ ⇒ 真实装配路径**会**触发，但时机不受本仓控制 |
| ⑪ | **`AxiLiteMapWindow` 带 `target`** ⇒ 「同一从口的两个不连续区间」**已**可用两个**不重叠**窗口指向同一 `target` 表达 ⇒ ⇒ **别名不需要重叠**；而 `AxiAddrWindow`（4×4 / 2×2）**无 `target`** ⇒ 窗口下标**恒等于**从口下标 ⇒ ⇒ 重叠**只能**造成错路由，**永远不可能**造成别名 | `include/axi4/interconnect_common.h:86-90` vs `:34-37` |
| ⑫ | **仓内只有 2 处注释声明优先级语义**（crossbar `axi_lite_crossbar.h:298` · 2×2 `axi4_lite_matrix.h:252`）；4×4 的 `axi_interconnect_4x4.h:282-289` 是 select 链、**无注释** | 同左 |
| ⑬ | **`include/axi4/AGENTS.md`「互连层」7 条契约的适用对象只列 2 个组件**（`AxiInterconnect4x4` + `AxiLiteMatrix2x2`）⇒ **不含** `AxiLiteCrossbar`（**既有遗漏**） | `include/axi4/AGENTS.md:87-88` |
| ⑭ | LiteX 在 `add_slave` 时做**重叠硬检查**（区间相交 ⇒ `SoCError`）⇒ ⇒ LiteX **没有**本仓这个缺口 | `litex/soc/integration/soc.py:915-924` · `check_region_overlap` `:477` |

### 1.2 问题

**互连的「地址窗口表」是整个 SoC 的路由真相，但它的编译期校验只覆盖「单窗口自洽」，不覆盖「窗口之间不重叠」。**
⇒ ⇒ 两张窗口区间相交时：**编译通过** · 零报错 · 零日志 ⇒ ⇒ 访问被**静默路由到错的从口**
⇒ ⇒ 该缺陷只在「某地址恰落在重叠区」时显形 ⇒ ⇒ 在回归里表现为「某个外设偶发不响应」⇒ ⇒ **发现成本极高**。

### 1.3 为什么现在（触发时机）

1. **full 线正要接第二套、第三套 SoC 窗口表**：S4c-1b → S4c-2（crossbar 2×6→2×7 · **+19 根端口** · ADR-078 D10）
   → S4c-3（`AxiInterconnect4x4` + L2/DRAM）⇒ ⇒ 窗口表从 1 张变 3 张 ⇒ ⇒ **重叠的引入面同步放大**。
2. **fact ⑧ 的 6 张表全部两两不重叠** ⇒ ⇒ 今天的 mini 线**侥幸安全** ⇒ ⇒ 但那是**巧合**，不是**机制**。
3. **这是唯一一个「Lite-X 明确优于本仓」且改造成本极低的点** ⇒ ⇒ 与「互连 RTL 本体不借鉴 Lite-X」
   的结论**不冲突**（借鉴的是**构建期校验纪律**，不是 RTL / 拓扑 / 协议）。

### 1.4 范围边界（本 change **不**做的）

| 项 | 理由 | 归属 |
|---|---|---|
| 互连 RTL 本体改造 / 引 Wishbone / Lite-X 拓扑移植 | 本仓 AXI 路径已含 ID/burst/DECERR/error responder ⇒ **强于** LiteX | **不做** |
| **运行期**重叠检测 | 与本仓「编译期暴露」纪律冲突；且错路由在报错前**已发生** | **不做** |
| SoC 装配层额外加断言 | 库层已覆盖 ⇒ 装配层重复 = 两处真相 | **不做** |
| 区域属性扩展（`mode` / `cached` / IO 窗口） | 需扩 `AxiAddrWindow` 的公开结构 ⇒ 独立 change | **独立** |
| 互连级 timeout（slave 不应答的 watchdog） | 改互连时序 ⇒ 独立 change | **独立** |
| CSR 总线分离 / 寄存器映射导出 | 架构级取舍 ⇒ 独立 ADR | **独立 ADR** |
| 地址自动空洞分配 | 依赖「区域属性」模型 | **独立** |
| D-4′（fetch/DMA 是否共从口）裁决 | 属 ADR-079 的未决项，与本项**正交** | **ADR-079 续** |

---

## What Changes

### A. 库层新增**纯 constexpr** 判据（`include/axi4/interconnect_common.h`）

- `axi_window_overlap(a, b)`：**两个**窗口是否相交。
  **溢出安全**实现 = 「小数减大数 + 比 size」（`a.base < b.base ? (b.base - a.base) < a.size : (a.base - b.base) < b.size`）
  ⇒ ⇒ 无 `base + size` 的 64 位回绕风险（`addr_width == 64` 时 `fits()` 不再兜底，fact ②）。
- `axi_windows_non_overlapping(windows)`：窗口表**两两不重叠**（`O(N²)`，N ≤ 8 ⇒ 编译期零成本）。
- `axi_first_overlapping_pair(windows)`：返回**首个相交窗口对的下标**（无则 −1）⇒ 供开发者二分定位
  （`static_assert` 的 message **不能内插** ⇒ ⇒ 只能靠这个辅助函数给线索）。
- **泛型模板**（对 `AxiAddrWindow` 与 `AxiLiteMapWindow` **同型可用** —— 两者都只有 `base`/`size` 参与判定）
  ⇒ ⇒ **同一套判据**（MUST NOT 写两份）。
- ⚠️ **窗口语义 = 「有效覆盖集」**（= 运行期 `window_hit` 的掩码比较语义）⇒ ⇒
  **溢出部分不回绕到低地址**；等价性**仅对合法窗口**成立（fact ⑦ 的限定见 design.md §1.3）。

### B. 三个互连组件在**类作用域**接入（拒收重叠窗口表）

| 组件 | 接入形态 | 现状 |
|---|---|---|
| `AxiLiteCrossbar` | 已是类作用域（`axi_lite_crossbar.h:265-282`）⇒ **只需加一条两两校验** | 逐窗口（fact ③）|
| `AxiInterconnect4x4` | 8 条逐窗口断言**上移**到类作用域 + 加 1 条两两 `static_assert`（`axi_interconnect_4x4.h:166` 附近） | 断言在成员函数体内（fact ⑩）|
| `AxiLiteMatrix2x2` | 4 条逐窗口断言**上移**到类作用域 + 加 1 条两两 `static_assert`（`axi4_lite_matrix.h:152` 附近） | 同上 |

⚠️ **守卫 MUST 位于类作用域** ⇒ ⇒ **MUST NOT** 放在非 static 成员函数体内（fact ⑨⑩：那里不被求值 / 时机不受控）。

### C. 判据面（**判别力必须落在「守卫真的接上了」**）

- **AC1（helper 语义）**：`STATIC_REQUIRE` 覆盖 **6 行** ⇒ 期望值**手推**（禁抄仿真输出）。
  ⚠️ 判别 M2（`base + size` 版）的**判别行 MUST 触及 `2^addr_width` 上界**
  （**实测**：高窗口 vs 低地址 ⇒ 两实现**同答** ⇒ **无判别力**；
  「两个都靠近上界、较小者恰止于 `2^addr_width`」⇒ 两实现**异答** ⇒ **有判别力**）。
- **AC2（接线）**：三个组件的编译期校验 MUST 引用该 helper，且 MUST 位于**类作用域**。
- **AC3（承重 · 真编译）**：**重叠窗口的 TU MUST 编译失败**且诊断命中**纯 ASCII token**；
  **非重叠 TU MUST 编译成功**；**TU MUST 含 `static_assert(sizeof(Dut) > 0, "")`**（fact ⑨）
  ⇒ ⇒ 护栏脚本 `scripts/verify_axi_window_overlap_guard.sh`
  （真调编译器 ⇒ 真判别力；`--self-test` 投毒「去掉某组件的接入」⇒ MUST 转红、还原 ⇒ MUST 复绿）。
  ⚠️ **覆盖面 MUST 是发现式**：扫出**窗口表消费者集合**（不止字面 `Map::windows`）
  ⇒ ⇒ **反向面**：新增消费者 MUST 出现在接入清单中，否则红。
- **AC4（零行为变化）**：仓内**全部**窗口表（**发现式扫描**产出，当前 6 张）**全部照旧编译**；
  三个互连组件的**运行期行为逐位不变**。

### D. 登记面

- `.rddf/checks/public-api-surface.md`：「新增公开符号」节 +1 行（3 个符号）· 「行为变更」节 +1 行（2×2 收窄 + **迁移指引写全**）。
- `docs/CHANGELOG.md`：一行。
- `include/axi4/AGENTS.md`：「互连层」契约**+ 第 8 条**（窗口表不重叠）**+ 适用对象补 `AxiLiteCrossbar`**（fact ⑬ 的既有遗漏）。
- `openspec/specs/axi-interconnect-routing/spec.md` 的**适用对象**同步（fact ⑬）⇒ 按 `docs/developer_guide/openspec-specs-guide.md` 的 `## Purpose` 修改通道处理。
- **护栏可达性登记表** = `.rddf/checks/guard-reachability.md` ⇒ ⚠️ **由 `scripts/verify_guard_reachability.sh --render` 从 `ci.yml` 派生 ⇒ 禁手改**
  ⇒ ⇒ 登记动作 = 改 `.github/workflows/ci.yml` + 跑 `--render`。

---

## 验收标准

- [ ] **AC1 helper 语义（纯 constexpr · 6 行 + 二分辅助）**：`axi_window_overlap` /
      `axi_windows_non_overlapping` / `axi_first_overlapping_pair` 是**纯 `constexpr`**、头文件内可判；
      `STATIC_REQUIRE` 覆盖
      ① 不重叠（相邻）② 不重叠（分离）③ 部分重叠 ④ 完全包含 ⑤ 同 base 不同 size
      **⑥ 溢出声判别行**（两窗口**均合法**且**均恰止于** `2^addr_width`、其中一个被另一个完全包含
      ⇒ 判为**重叠**；并 MUST 断言 `axi_window_is_valid(a) && axi_window_is_valid(b)`）
      **⑦⑧ `axi_first_overlapping_pair` 的返回值**（无重叠 ⇒ `-1`；有重叠 ⇒ 解出的窗口下标对）
      ⇒ 期望值 MUST 按**有效覆盖集（截断）语义**手推 ⇒ ⇒ 测试注释 MUST 并列写出
      「按无界半开区间语义会得到什么」⇒ ⇒ 防再次翻车。
      ⚠️ 该函数的用途 MUST 在头注释写明：**C++23 的 `static_assert` message 不可内插**
      ⇒ ⇒ 开发者只能靠写**临时** `static_assert(axi_first_overlapping_pair(w) == <猜测>)` 做**二分**
      ⇒ ⇒ 这是它**唯一**的可达形态（**已知边界**，不得宣称「诊断会显示窗口对」）。
- [ ] **AC2 三个组件都接上且在类作用域**：MUST 引用 `axi_windows_non_overlapping`
      （接线判据 MUST 命中**调用点**）⇒ ⇒ 守卫 MUST NOT 位于非 static 成员函数体内
      ⇒ ⇒ 且 `windows_are_valid()` MUST 是 **`static constexpr`**
      ⇒ ⇒ ⚠️ **循环上界 MUST 是常量 `4` / `2`（或加 `static_assert(std::size(Map::windows) == 4/2)`）**
      —— **MUST NOT** 改用 `std::size(Map::windows)`（那会让「窗口数少于 4/2 ⇒ 编译错误」这条
      **既有契约静默消失**）。
- [ ] **AC3 真编译判别力（承重）**：护栏脚本 `scripts/verify_axi_window_overlap_guard.sh` MUST
      ① **G1 接线**：三个组件各含 `axi_windows_non_overlapping(` **调用点**
      ② **G2 拒收**：重叠窗口 TU ⇒ **编译失败**且诊断命中**纯 ASCII token**
      ③ **G3 放行**：非重叠 TU ⇒ 编译成功
      ④ **G4 覆盖面**：消费者集合**每个**组件各一条重叠 TU ⇒ 均编译失败且命中 token
      ⑤ **G5 反向面**：新增消费者未在接入清单 ⇒ 红
      ⑥ **G7**：**单窗口非法** TU ⇒ MUST 编译失败**且诊断命中单窗口断言的 token**
      （⇒ 这是「断言真的在类作用域生效」的**机械化 catcher**，取代不可判的「文本位置分析」）
      ⑦ **G8**：TU fixture MUST 含 `static_assert(sizeof(Dut) > 0, "")`（fixture 属性可判）
      ⑧ **G6** `--self-test` 投毒 ⇒ 转红；还原 ⇒ 复绿；
      ⑨ 编译器缺失 ⇒ **fail-closed**（红 + 明确消息）。
      ⚠️ **TU MUST 与被测组件的硬下标数一致**：4×4 ⇒ **恰好 4 个**窗口、2×2 ⇒ **恰好 2 个**
      （否则失败原因不是重叠 ⇒ G2 会正确报「原因不符」但会误导实现者）。
      ⚠️ **两种窗口类型、两套 TU 模板**：crossbar 用 `AxiLiteMapWindow`（`target` 合法）；
      4×4 / 2×2 用 `AxiAddrWindow`。
- [ ] **AC4 零行为变化（可判形式）**：① `git diff -U0 "$BASELINE" -- include/axi4/` 的**改动行**
      MUST 只落在「新增 helper / `static_assert` 块 / 注释」三类；
      ② 三个互连组件既有双后端用例**全绿**；③ 顶层端口表**逐字相等**（R8′/⑧）。
      ⇒ ⇒ **MUST NOT** 只写「运行期行为逐位不变」（无判据）。
- [ ] **AC5 mini 线零影响（锚点引用 · 不手抄数字）**：判据 = `bash scripts/verify_examples_rtl_sim.sh` 的
      **⑥/⑨ 等式**；核级 = `.rddf/checks/examples-rtl-sim-targets.tsv` 的 `tb_rv32i_soc` 行
      `interp_checks` 列；SoC 级 = 同表 `tb_riscv_soc` 行的 `interp_checks` / `min_checks` 列
      （⚠️ **当前 = 16**，该行 note 文本里的「判据 10 条」已陈旧 ⇒ **MUST NOT 抄 note 文本**）；
      另需 `ctest -LE perf` 全绿 + 双后端 parity 全绿。
- [ ] **AC6 公开面登记（两条渠道）**：
      ① **新增** 3 个符号登记进 `public-api-surface.md`「新增公开符号」节；
      ② 2×2 的**未定义行为移除**登记进「行为变更（非符号移除）」节 **且迁移指引写全**
      （「改用不重叠窗口表；确需『同一从口的不连续区间』⇒ 走 `AxiAddrWindow` 加 `target` 的 API 扩展」）；
      ③ `docs/CHANGELOG.md` 一行；
      ④ ⚠️ **本 change 自己的某个文件 MUST 带非空的 `## 用户可见变更` 段**
      （否则**归档时** `scripts/verify_public_api_visibility.sh` 的 **R1 必红** —— `:197-235`）。
- [ ] **AC7 规范面适用对象（**重新定通道**）**：
      ① **本 change 内**只做 `include/axi4/AGENTS.md` 的适用对象补齐（补 `AxiLiteCrossbar`）——
      那是**项目文档**，可本批改；
      ② ⚠️ **主 spec 的 `## Purpose`（内含适用对象）不可在本 change 内改**：
      `docs/developer_guide/openspec-specs-guide.md` 明定 `## Purpose` **只能归档后手工写**，
      且该通道要求载体 change 声明 `skip_specs: true` ⇒ ⇒ **本 change 有 4 条 ADDED delta ⇒ 不可用**
      ⇒ ⇒ 主 spec 的适用对象修正 MUST **登记为 follow-up**
      （落 `.rddf/checks/arch-residual-registry.md`；先例 = `openspec-purpose-placeholders-2026-11`
      的「载体型 change」形态）。
      ③ 判据 = `include/axi4/AGENTS.md` 出现 `AxiLiteCrossbar`（可机械判）+ residual 登记存在。

## 用户可见变更

- **新增 3 个纯 `constexpr` 公开符号**（`axi4::axi_window_overlap` / `axi4::axi_windows_non_overlapping` /
  `axi4::axi_first_overlapping_pair`）⇒ ⇒ 下游可直接用于自检窗口表。
- ⚠️ **行为变更（无弃用期）**：`AxiLiteMatrix2x2` 的**重叠窗口表**从「运行期按 `s0` 优先静默错路由」
  变为**编译失败**。依据 = 重叠的解**未被任何规范性契约定义**（属未定义行为）⇒ 迁移 = 改用不重叠窗口表。
  ⇒ ⇒ 仓外下游若使用该配置 ⇒ **升级后编译失败**（ADR-081 D3 自述 · 用户 2026-11-29 认可）。
- ⚠️ **另外两类跨仓面（如实申报，MUST 补进迁移指引）**：
  ① **窗口表 MUST 是 C 数组** —— helper 签名是 `const W (&windows)[N]`
  ⇒ 用 `std::array` 存窗口表的下游会**推导失败**（今天能编译）；②
  **断言求值时点提前** —— 从「`decode_addr` 被 odr-use」提前到「类被实例化」
  ⇒ 某些「只声明组件、未走 `describe()`」的 TU 会**新增编译失败**（那是**正确**的收紧，但属可见变更）。
- **编译期契约变更**：4×4 的 8 条 / 2×2 的 4 条逐窗口断言**收敛**为类作用域的单个
  `windows_are_valid()` 循环 ⇒ 诊断**粒度与文本**变化（不再逐窗口点名）。


---

## Out of Scope（明确不做）

见 §1.4 的六项（互连 RTL 本体 / 运行期检测 / SoC 装配层额外断言 / 区域属性 / timeout / CSR 总线 /
自动空洞分配 / D-4′ 裁决）。
