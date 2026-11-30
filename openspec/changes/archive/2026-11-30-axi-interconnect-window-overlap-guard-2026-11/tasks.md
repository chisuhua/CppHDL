# tasks · `axi-interconnect-window-overlap-guard-2026-11`

> **顺序**：T0（helper）→ T1（AC1 单测）→ T2（三组件**类作用域**接入 + 注释订正）→ T3（护栏脚本 + 登记）
> → T4（变异）→ T5（收口）。
> **判据源**：`design.md`（契约）· `proposal.md`（AC 列表）。
> ⚠️ **口径基线 = ADR-081 rev.3**（本文件已按 rev.3 回改；rev.2 的 7 项分叉已闭）。
> ⚠️ **口径由 ADR-081 最终裁定**（`design.md` §5）⇒ ⇒ **默认按口径 A（三个组件统一）**；
> 若最终裁口径 B ⇒ ⇒ **只去掉 T2.3 的 2×2 接入** + T2.7 的注释订正只剩 2 处 + AC6 改写 ⇒ ⇒ 其余任务**不变**。

## 0. 基线

```
BASELINE = 498e87d                                  # change 起点的父（创建 change 时的 HEAD）
```

⚠️ **优先序**：本 change 声明的 `BASELINE` 优先于验证方缺省的 `origin/main`。
⚠️ **不得**把基线改成 `origin/main`，也不得「随 HEAD 漂移」。

## 1. 提交计划（每批必须是**可在该提交上站住的绿**）

| 批 | 内容 | **同批必带**（否则该提交 CI 红） |
|---|---|---|
| **C0** | T0 + T1（helper + AC1 单测） | 新增 ctest target ⇒ **`CTEST_TOTAL`（lib +1）** |
| **C1** | T2（三组件类作用域接入 + 注释订正） | 既有全部 target 照旧编译（**零行为变化** ⇒ 全部测试绿） |
| **C2** | T3（护栏脚本 + 4 处登记） | `guard-reachability.md`（**由 `--render` 生成，禁手改**）+ `.github/workflows/ci.yml`（**双向 1:1**）|
| **C3** | T4（变异结论 · **不改代码**：只在提交基线上做变异、还原、重建、重跑，结论落 `design.md` §4） | — |
| **C4** | T5（锚点终检 + 收口） | 全部锚点 |

⚠️ **禁止**「先红后补锚点」（把测试与锚点拆成两个提交）—— 中间态 CI 红。

## 2. T0 —— helper（`include/axi4/interconnect_common.h`）

- [x] T0.1 `axi_window_overlap(a, b)`：**溢出安全**实现（「小数减大数 + 比 size」）
      ⇒ **MUST NOT** 用 `a.base + a.size`（`addr_width == 64` 时它可**恰等于** `2^addr_width`
      ⇒ 64 位运算下回绕 ⇒ 把「相交」误判为「不相交」）
- [x] T0.2 `axi_windows_non_overlapping(windows)`：`O(N²)` 两两比较；**泛型**（`AxiAddrWindow` 与
      `AxiLiteMapWindow` **同型可用** ⇒ **不得**写两份）
- [x] T0.3 `axi_first_overlapping_pair(windows)`：返回**窗口下标对**（`i*1000+j`，−1 = 无重叠）
      ⇒ ⇒ 供开发者二分（`static_assert` 的 message **不能内插**）
- [x] T0.4 模板参数**全部推导** ⇒ 调用点 MUST NOT 显式写 `N`（写死 ⇒ 窗口数变了会漏改调用点）
- [x] T0.5 头注释写明「**有效覆盖集**」语义（`[base, min(base+size, 2^addr_width))` · 溢出不回绕）
      + 「相邻 ⇒ 不重叠」+ 「溢出安全」的**理由** + 「等价性仅对合法窗口成立」

## 3. T1 —— AC1 单测（`tests/test_axi_window_overlap_guard.cpp`）

- [x] T1.1 `STATIC_REQUIRE` 覆盖 **6 行**（`design.md` §3.1 表）：
      ① 相邻（不重叠）② 分离（不重叠）③ 部分重叠 ④ 完全包含 ⑤ 同 base 不同 size
      **⑥ 溢出声判别行**（两个窗口**均合法**且**均恰止于** `2^addr_width`、其中一个被另一个完全包含
      ⇒ **重叠**）⇒ ⇒ 同批 MUST 断言 `STATIC_REQUIRE(axi_window_is_valid(a) && axi_window_is_valid(b))`
      （证明判别行**不踩非法窗口**）
- [x] T1.2 期望值按**有效覆盖集（截断）语义**手推并**逐行注明推导** ⇒ ⇒ **禁**从实现反推
- [x] T1.3 每行注释**并列写出**「按无界半开区间语义会得到什么」⇒ ⇒ 防再次翻车
- [x] T1.4 如实登记「第 ⑥ 行是 M2 的**唯一**判别行；『高窗口 vs 低地址』**不是**判别行（实测同答）」
- [x] T1.5 注册 ctest target ⇒ **同批更新 `CTEST_TOTAL`（lib +1）**
      （⚠️ `CTEST_TOTAL` 是 CI 锚点 · `scripts/verify_test_counts.sh` 与 `ci.yml` 都读它 ⇒ 漏改即红）
      ⇒ ⇒ **注册形式** = `add_catch_test(test_axi_window_overlap_guard test_axi_window_overlap_guard.cpp)`
      （对照 `tests/CMakeLists.txt` 的既有行）⇒ ⇒ ⚠️ **MUST NOT** 用 `add_dual_backend_test`
      （与 T1.6「不打 `verilator_e2e`」一致）
- [x] T1.6 **不**打 `verilator_e2e` 标签（本项是纯 constexpr 判据 ⇒ 无双后端语义）⇒ ⇒
      `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` **不变**

## 4. T2 —— 三组件接入（**类作用域** + 零运行期变化）

- [x] T2.1 `AxiLiteCrossbar`：**另起一条独立的类作用域 `static_assert`**
      `static_assert(axi_windows_non_overlapping(Map::windows), "axi-window-overlap-guard: ...")`
      ⇒ ⇒ ⚠️ **MUST NOT 折进 `windows_are_valid()`**（既有 message 是纯中文、且同时覆盖四类错误
      ⇒ 折进去会让 G2 无 token 可命中 + 诊断无法区分「非法」与「重叠」）
- [x] T2.2 `AxiInterconnect4x4`：既有 8 条逐窗口断言**收敛成** `static constexpr bool windows_are_valid()`
      循环（**不是原样搬位置**）并置于**类作用域**（`axi_interconnect_4x4.h:266-281` → `:166` 附近）
      + 另起 1 条独立的**重叠** `static_assert`
      ⇒ ⇒ ⚠️ **循环上界 MUST 是常量 `4`**（或 `static_assert(std::size(Map::windows) == 4)`）
      —— **MUST NOT** 用 `std::size`（会静默放开「窗口数必须为 4」这条既有契约）
- [x] T2.3 `AxiLiteMatrix2x2`：同上（4 条 → `static constexpr windows_are_valid()` 循环 + 1 条独立重叠断言）
      ⇒ ⇒ ⚠️ **循环上界 MUST 是常量 `2`**（同 T2.2 的理由）
      ⇒ ⚠️ **口径 B 时跳过本项**（`design.md` §5）
- [x] T2.4 三处守卫文本**含同一纯 ASCII token**（如 `axi-window-overlap-guard`），中文仅作人读说明
      ⇒ ⇒ AC3 的「诊断命中 token」依赖它 ⇒ ⇒ **禁**用中文作为唯一可 grep 标识
- [x] T2.5 仓内**全部**窗口表（**发现式扫描**产出，当前 6 张）**零改动** ⇒ ⇒ 全部照旧编译
- [x] T2.6 `include/axi4/AGENTS.md`「互连层」契约 **+ 第 8 条**（窗口表不重叠 + 编译期拒收）
      **+ 适用对象补 `AxiLiteCrossbar`**（既有遗漏 · proposal 事实 ⑬）
- [x] T2.7 **注释订正 = 改 2 处 + 补 1 处**（`design.md` §1.4）：
      ① 2×2 `axi4_lite_matrix.h:252`（`// s0 优先（窗口重叠时）`）**改**
      ② crossbar `axi_lite_crossbar.h:298`（`// 窗口越靠前优先级越高`）**改**
      ③ 4×4 `axi_interconnect_4x4.h:282-289`（select 链，**无注释**）**补** 1 处说明

## 5. T3 —— 护栏脚本 + 登记

- [x] T3.1 `scripts/verify_axi_window_overlap_guard.sh`：
      G1 接线（**调用点存在** + **位于类作用域**）· G2 拒收（重叠 TU ⇒ 编译失败**且诊断命中 token**）·
      G3 放行（非重叠 TU ⇒ 编译成功）· G4 覆盖面（消费者集合**每个**组件一条）·
      G5 **反向面**（新增消费者未接 ⇒ 红）· G6 `--self-test` 投毒
- [x] T3.2 **TU MUST 含 `static_assert(sizeof(Dut) > 0, "")`** ⇒ ⇒ 强制实例化
      ⇒ ⇒ **否则类作用域断言不被求值 ⇒ 「期望编译失败」永不发生**（实测：仅别名 ⇒ exit 0）
- [x] T3.3 编译调用形态：`-std=c++23 -fsyntax-only -w -Iinclude -Iinclude/core -Iinclude/ast -Iinclude/utils`
      ⇒ ⚠️ `-fsyntax-only` ⇒ **不链接** ⇒ 不需要 gmp/mpfr ⇒ ⇒ 护栏**秒级**
- [x] T3.4 编译器缺失 ⇒ **fail-closed**（红 + 明确消息）⇒ ⇒ **不得**静默跳过
- [x] T3.5 TU 只 include 被测头 + 定义一张 `Map` ⇒ ⇒ 「编译失败」的**原因唯一**
      ⇒ ⇒ ⚠️ **窗口数 MUST 等于被测组件的硬下标数**：4×4 ⇒ **恰好 4 个** · 2×2 ⇒ **恰好 2 个**
      （否则失败原因是越界而非重叠 ⇒ G2 会正确报「原因不符」但会误导实现者）
      ⇒ ⇒ ⚠️ **两种窗口类型、两套 TU 模板**：crossbar 用 `AxiLiteMapWindow`（**`target` MUST 合法**）；
      4×4 / 2×2 用 `AxiAddrWindow`
- [x] T3.6 **窗口表消费者集合的识别口径 MUST 不止字面 `Map::windows`**
      ⇒ ⇒ 扫描「以 `Map::windows` 为数据源的互连组件」⇒ ⇒ 并断言它们**都在接入清单里**（G5 反向面）
- [x] T3.7 登记：`ci.yml` 加引用 ⇒ ⇒ **`.rddf/checks/guard-reachability.md` 由
      `scripts/verify_guard_reachability.sh --render` 生成 ⇒ 禁手改** ⇒ ⇒ 跑 `--render` 落表
      ⇒ ⇒ ⚠️ **脚本 MUST 以 git index mode `100755` 入库**（`chmod +x` ⇒ `git add` 后核对 `100755`）
      ⇒ ⇒ ⚠️ **脚本头 MUST 声明前提**：C++23 编译器（`$CXX`，默认 `g++`）· `include/**` 无 gmp/mpfr 头
      ⇒ ⇒ 并与 `ci.yml` 该 step 的实际环境对齐
- [x] T3.8 公开面登记：`.rddf/checks/public-api-surface.md`（「新增公开符号」节 **3 个符号**
      + 「行为变更」节 + **迁移指引写全**）+ `docs/CHANGELOG.md` 一行

## 6. T4 —— 变异（`design.md` §4 · **不改代码**）

- [x] T4.1 M1「相邻判成重叠」⇒ AC1 ① 必红
- [x] T4.2 M2「`base + size` 回绕版」⇒ **AC1 ⑥ 必红**（⚠️ 第 ⑥ 行 MUST 是「两个窗口**均合法**、
      且**均恰止于 `2^addr_width`**、其中一个被另一个完全包含」⇒ 「高窗口 vs 低地址」**恒绿**
      ⇒ 不得用作判别行；⚠️ **MUST 先断言两窗口 `axi_window_is_valid` 通过**）
- [x] T4.3 M3/M4/M5 去掉三个组件各一处接入 ⇒ G2 / G4 必红
- [x] T4.4 M6 helper 去 `constexpr` ⇒ **须被识别为「失败原因不符」**（G2/G4 MUST 断言诊断命中 token
      ⇒ ⇒ 否则 M6 会被误判为「守卫生效」）
- [x] T4.5 M7「守卫留在成员函数体内（不收敛上移），而 TU **按 T3.2 已强制实例化**」
      ⇒ **TU 会编译成功** ⇒ ⇒ **G2 的「MUST 编译失败」即转红 ⇒ 有判别力**
      （⚠️ **不是**「恒绿」—— 原结论反了，metis 第 1 轮订正）
- [x] T4.6 M8「既有逐窗口断言被收敛上移**被回退**到成员函数体内」⇒ **G7（单窗口非法 TU）恒绿**
      ⇒ ⇒ G7 是它的**机械化 catcher**（取代不可判的文本位置分析）
- [x] T4.6b **M9「TU 去掉 `static_assert(sizeof(Dut) > 0, "")`」⇒ 全部 G2/G4/G7 恒绿**
      ⇒ ⇒ **登记为「无判别力」** ⇒ ⇒ MUST 由 **G8**（fixture 必含该断言）堵住
- [x] T4.7 每条变异 MUST 先确认**仍能编译**（编译失败 ⇒ 跑的是旧状态 ⇒ 假绿）；
      还原后 MUST **重建 + 重跑**；无效变异 MUST **如实登记**

## 7. T5 —— 收口

- [x] T5.1 `CTEST_TOTAL`（lib +1）与 `ctest -N -LE perf` 输出**一致**
- [x] T5.2 `ctest -LE perf` 全绿；`scripts/verify_examples_rtl_sim.sh` 绿
- [x] T5.3 mini 线**零影响**：判据 = `bash scripts/verify_examples_rtl_sim.sh` 的 **⑥/⑨ 等式**；
      核级 = `.rddf/checks/examples-rtl-sim-targets.tsv` 的 `tb_rv32i_soc` 行 `interp_checks` 列；
      SoC 级 = 同表 `tb_riscv_soc` 行的 `interp_checks` / `min_checks` 列（⚠️ **当前 = 16**；
      该行 note 文本里的「判据 10 条」**已陈旧** ⇒ **MUST NOT 抄 note 文本**）；
      另需 `ctest -LE perf` 全绿 + 双后端 parity 全绿
- [x] T5.4 **AC7 规范面适用对象**（**分两条通道**）：
      ① **本 change 内**：`include/axi4/AGENTS.md` 的「互连层」适用对象 MUST 补 `AxiLiteCrossbar`
      （那是**项目文档** ⇒ 可本批改；判据 = 该文件出现 `AxiLiteCrossbar`）；
      ② ⚠️ **主 spec 的 `## Purpose`（内含适用对象）MUST NOT 在本 change 内改** ——
      `docs/developer_guide/openspec-specs-guide.md` 明定它**只能归档后手工写**，且该通道要求载体
      change 声明 `skip_specs: true` ⇒ ⇒ **本 change 有 4 条 ADDED delta ⇒ 不可用**
      ⇒ ⇒ MUST 登记为 **follow-up**（落 `.rddf/checks/arch-residual-registry.md`；
      先例 = `openspec-purpose-placeholders-2026-11` 的「载体型 change」形态）
      ⇒ ⇒ 判据 = residual 登记存在 + `AGENTS.md` 已补
      （`openspec validate` **不在 CI 门内** ⇒ 实际门 = `scripts/verify_openspec_delta.sh`）
- [x] T5.5 零遗留：本次范围内**无** TODO / 半截实现 / 注释掉的代码 / 临时日志 / 被 skip 的测试 /
      未替换的 mock / 临时 fallback
- [x] T5.6 ADR-081 与本 change 的口径**一致**（若最终裁口径 B ⇒ T2.3 已跳过 + AC6 已改写）

## 8. 明确不做（**不在本 change 内**）

- 互连 RTL 本体改造 / 引 Wishbone / Lite-X 拓扑移植
- 运行期重叠检测 · SoC 装配层额外断言
- 区域属性扩展（`mode` / `cached`）· 互连级 timeout · CSR 总线分离 · 地址自动空洞分配
- D-4′（fetch/DMA 共口）裁决
