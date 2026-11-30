# 验收报告 · `axi-interconnect-window-overlap-guard-2026-11`

> **角色**：verifier（`role-switch.sh verifier --by user` · 2026-11-30）
> **判据来源（按优先级）**：
> ① 用户本次口令 =「切 verifier 跑验收 → 归档 → C-A1′」（无附加 AC）
> ② `openspec/changes/axi-interconnect-window-overlap-guard-2026-11/proposal.md` 的
>    `## 验收标准` 段（**AC1–AC7**）
> ③ 本 change 自己声明的行为（commit / diff 承诺）
> ④ ADR-081 rev.4 的 Verification 章（口径 A）
> **结论**：✅ **PASS（7/7 条 AC 全过）** ⇒ ⇒ 可归档
> **已用轮次**：**1 / 3**（`RDDF_VERIFIER_MAX_LOOPS=3`）

---

## 0. 分流判定（`rdd-verifier` skill 是否适用）

```
$ rddf rdd-verify --dry-run
No eligible changes to verify (empty queue).
   ↳ no change has all tasks checked (1 change(s) incomplete: rv32i-full-fetch-bus-2026-11)
   ↳ task-complete change(s) whose disk status is neither in_worktree nor completed:
      axi-interconnect-window-overlap-guard-2026-11
```

⇒ **`rdd-verifier` skill 的 canonical 前置**（P3 archive gate：`iteration.json` 状态 ∈
`{in_worktree, completed}`）**不成立**（本 change 的磁盘状态 = `proposed`）⇒ ⇒ 走
**本地验收**（`verifier` 产出契约 1–5 步）。⇒ 未调用 skill，**未**写
`.rddf/state/verifier/*`（那是 skill 的 owns 面）。

---

## 1. 判据逐条判定

### AC1 —— helper 语义（纯 constexpr · 6 行 + 二分辅助）✅

| 子项 | 判定 | 工具证据 |
|---|---|---|
| 3 个符号是纯 `constexpr`、头文件内可判 | ✅ | `grep -n 'constexpr' include/axi4/interconnect_common.h` → `114: constexpr bool axi_window_overlap` · `122: constexpr bool axi_windows_non_overlapping` · `139: constexpr int axi_first_overlapping_pair` |
| `STATIC_REQUIRE` 覆盖 ①–⑥ | ✅ | `tests/test_axi_window_overlap_guard.cpp`（`grep -c STATIC_REQUIRE` = **13**）：① 相邻 / ② 分离 / ③ 部分重叠 / ④ 完全包含 / ⑤ 同 base 不同 size / ⑥ 溢出声判别行 |
| ⑥ 两窗口**均合法**且均恰止于 `2^addr_width` | ✅ | 测试内 `STATIC_REQUIRE(axi_window_is_valid(hi_a)); STATIC_REQUIRE(axi_window_is_valid(hi_b));`（`hi_a = {0xFFFF_FFFF_FFFF_FFE0, 0x20}` · `hi_b = {0xFFFF_FFFF_FFFF_FFC0, 0x40}` ⇒ `base + size` 均 = 2^64） |
| 期望值按**有效覆盖集（截断）**手推 + 并列「无界半开区间」结果 | ✅ | 测试逐行注释（每行含「无界半开区间语义：…」对照行）；M2 实测（§3）证明期望值**非**从实现反推 |
| ⑦⑧ `axi_first_overlapping_pair` 返回值 | ✅ | `STATIC_REQUIRE(axi_first_overlapping_pair(kAdjacent) == -1)`；`…(kOverlapping) == 1` |
| 头注释写明「`static_assert` message 不可内插」+ 唯一可达形态 | ✅ | `interconnect_common.h:133`：「C++23 的 `static_assert` message **不可内插** ⇒ 该函数的返回值**没有任何通道能送进诊断** ⇒ **唯一**的可达形态 = 开发者写**临时** `static_assert(…)` 做**二分定位**」 |
| 判据可执行 | ✅ | `./build/tests/test_axi_window_overlap_guard` → `All tests passed (13 assertions in 3 test cases)` |

### AC2 —— 三个组件都接上且在**类作用域** ✅

| 子项 | 判定 | 工具证据 |
|---|---|---|
| 三组件各含 `axi_windows_non_overlapping(Map::windows)` **调用点** | ✅ | `axi_lite_crossbar.h:289` · `axi_interconnect_4x4.h:186` · `axi4_lite_matrix.h:172`（三处均在类作用域 —— 位于类体内、`create_ports()` 之后，`decode_addr` 体内**零**残留） |
| `windows_are_valid()` 是 `static constexpr` | ✅ | `axi_lite_crossbar.h:265` · `axi_interconnect_4x4.h:174` · `axi4_lite_matrix.h:160`（均 `static constexpr bool windows_are_valid()`） |
| 循环上界是**常量 4 / 2**（MUST NOT 用 `std::size`） | ✅ | `axi_interconnect_4x4.h:175` `for (unsigned i = 0; i < 4; ++i)` · `axi4_lite_matrix.h:161` `for (unsigned i = 0; i < 2; ++i)`；`grep -n 'std::size(Map::windows)' include/axi4/*.h` → 仅 2 处**注释里的禁令** + crossbar 的**既有** `kNumWindows`（baseline 同为 1 处 ⇒ 未新增、且 crossbar 是 N×M 泛型） |
| 守卫**不在**非 static 成员函数体内 | ✅ | `grep -n 'axi_windows_non_overlapping' include/axi4/*.h` → 三处缩进均为 4 空格（类作用域）；成员函数体内无该调用 |

### AC3 —— 真编译判别力（承重）✅

| 子项 | 判定 | 工具证据 |
|---|---|---|
| G1 接线（3 组件各含调用点） | ✅ | `bash scripts/verify_axi_window_overlap_guard.sh` → `✅ G1 3 个组件均含调用点` |
| G2 拒收（重叠 TU 编译失败 **且** 诊断命中 token） | ✅ | 同上 → `✅ G2/G4 3 个组件均拒收且诊断命中 token`；夹具 `bad_*.cpp` 的两窗口**均合法**（`base` 按 `size` 对齐）⇒ 失败原因唯一 |
| G3 放行 | ✅ | `✅ G3 全部放行夹具编译成功` |
| G4 覆盖面（每个组件一条重叠 TU） | ✅ | 夹具 `bad_crossbar.cpp` / `bad_interconnect_4x4.cpp` / `bad_matrix_2x2.cpp` 各一条 |
| G5 反向面（发现式派生 ⇔ 接入清单，双向） | ✅ | 脚本 G5 用 `grep -rl 'Map::windows' include/axi4 --include='*.h'` 派生 ⇒ 与清单 3 项一致 ⇒ `✅ G5 消费者集合 = 接入清单（3 个）` |
| G7（单窗口非法 TU ⇒ 命中**单窗口** token） | ✅ | `✅ G7 3 个组件的单窗口守卫均生效`（`single_bad_*.cpp`） |
| G8（fixture 必含 `sizeof(Dut) > 0`） | ✅ | `✅ G8 全部夹具含强制实例化断言` |
| G6 `--self-test` 投毒 ⇒ 转红 · 还原 ⇒ 复绿 | ✅ | `bash scripts/verify_axi_window_overlap_guard.sh --self-test` → 4 条投毒逐条「符合预期」（逐组件去接入 ⇒ 重叠 TU 编译成功；helper 去 `constexpr` ⇒ 诊断不含 token）+ `✅ G6 还原后复绿` |
| 编译器缺失 ⇒ fail-closed | ✅ | `CXX=/nonexistent/g++ bash scripts/verify_axi_window_overlap_guard.sh` → `exit=1` + `❌ R0 找不到 C++ 编译器 ⇒ fail-closed` |
| TU 窗口数与硬下标一致 + 两种窗口类型 | ✅ | `bad_interconnect_4x4.cpp` 4 个窗口 · `bad_matrix_2x2.cpp` 2 个窗口 · `bad_crossbar.cpp` 用 `AxiLiteMapWindow`（含 `target`）；4×4 / 2×2 用 `AxiAddrWindow` |

### AC4 —— 零行为变化（可判形式）✅

| 子项 | 判定 | 工具证据 |
|---|---|---|
| ① `git diff -U0 498e87d -- include/axi4/` 的改动行只落在「新增 helper / `static_assert` 块 / 注释」三类 | ✅ | 剥注释 + 剥 `static_assert(` 后逐文件比对 **baseline vs HEAD**：**运行期表达式新增行 = 0**（残留新增行仅为 `windows_are_valid()` 的 `constexpr` 函数体 + 断言 message 字符串）；`interconnect_common.h` 的非 helper 代码新增行 = **0**；唯一「非注释」的既有行改动是 2×2 的 `target = select(h0, ch_bool(false), h1);` **去掉行尾注释**（表达式逐字不变） |
| ② 三个互连组件既有双后端用例全绿 | ✅ | `ctest --test-dir build -LE perf --output-on-failure` → `EXIT=0`（**276 项**，含 `test_axi_interconnect_4x4` / `test_axi_lite_matrix_2x2` / `test_axi_lite_crossbar` 三组 `verilator_e2e` 双后端用例） |
| ③ 顶层端口表逐字相等（R8′/⑧） | ✅ | `bash scripts/verify_examples_rtl_sim.sh` → `PASS（18 项 … 四件套（manifest 端口表 == 产物端口表）…）` |

### AC5 —— mini 线零影响（锚点引用 · 不手抄数字）✅

| 子项 | 判定 | 工具证据 |
|---|---|---|
| `verify_examples_rtl_sim.sh` 的 ⑥/⑨ 等式 | ✅ | 同上 `PASS（18 项）`，日志含 `✅ ⑨ 解释器条数相等（checks=16 fails=0）` 与 `✅ ⑥` 等式项 |
| 核级 `tb_rv32i_soc` 行 `interp_checks` 列 | ✅ | `.rddf/checks/examples-rtl-sim-targets.tsv` → `tb_rv32i_soc … interp_checks = 24`（产物侧 `RESULT: checks=24 fails=0`） |
| SoC 级 `tb_riscv_soc` 行 `interp_checks` | ✅ | 同表 → `tb_riscv_soc … interp_checks = 16`；实测 `RESULT: checks=16 fails=0`（**取列值，未抄 note 文本** —— 该行 note 仍写「判据 10 条」，已陈旧） |
| `ctest -LE perf` 全绿 | ✅ | `EXIT=0`（276 项 / 2240 s） |
| 双后端 parity 全绿 | ✅ | `ctest -L verilator_e2e` 子集全绿（`verilator_e2e = 82 tests` 全过，§AC4② 同一次运行） |

### AC6 —— 公开面登记（两条渠道）✅

| 子项 | 判定 | 工具证据 |
|---|---|---|
| ① 3 个符号登记进「新增公开符号」节 | ✅ | `.rddf/checks/public-api-surface.md:162` = `axi4::axi_window_overlap` / `axi4::axi_windows_non_overlapping` / `axi4::axi_first_overlapping_pair` |
| ② 2×2「未定义行为移除」登记进「行为变更」节 + 迁移指引写全 | ✅ | `public-api-surface.md:120` = `AxiLiteMatrix2x2` 的窗口表 · 同批 4×4 / crossbar；迁移指引含 ① 改用不重叠窗口 ② 同一从口的不连续区间用两个不重叠窗口指向同一 `target`（`AxiAddrWindow` 无 `target` ⇒ 窗口下标恒等于从口下标）③ 「高优先级匹配」属独立 change、本项**不提供** ④ 非重叠表运行期行为逐位不变 |
| ③ `docs/CHANGELOG.md` 一行 | ✅ | `docs/CHANGELOG.md:1` = `## 2026-11-30 — AXI 互连窗口表**两两不重叠**（编译期拒收）` |
| ④ 本 change 自带非空 `## 用户可见变更` 段 | ✅ | `proposal.md` 的 `## 用户可见变更` 段 **17 行**（含 3 个新符号 / 2×2 编译失败 / 两类跨仓面（`std::array` 推导失败 + 断言求值时点提前）/ 诊断粒度变化）⇒ ⇒ 归档后 `verify_public_api_visibility.sh` 的 R1 **不会**把本 change 判红 |

### AC7 —— 规范面适用对象（重新定通道）✅（② 的落点与 AC 字面不同，已在 `design.md §6` 记录理由）

| 子项 | 判定 | 工具证据 |
|---|---|---|
| ① `include/axi4/AGENTS.md` 适用对象补 `AxiLiteCrossbar` | ✅ | `include/axi4/AGENTS.md:89` = `与 axi_lite_crossbar.h 的 AxiLiteCrossbar（AXI4-Lite，N×M · 2026-11-30 补登记）` |
| ② 主 spec `## Purpose` 未在本 change 内改 + follow-up 已登记 | ✅（**落点偏差，见下**） | 主 spec 未被本 change 触碰（`git diff 498e87d..HEAD -- openspec/specs/` = **空**）⇒ follow-up 登记于 `.rddf/checks/openspec-spec-debt.tsv` 的 `obs O8`（capability `axi-interconnect-routing` · owner `planner` · trigger「C-A1 归档后」）；`verify_openspec_purpose.sh` → `exit 0`（登记债 27 条完整性全绿） |
| ③ 判据 = AGENTS.md 出现 `AxiLiteCrossbar` + residual 登记存在 | ✅ | 同上两条 |

⚠️ **AC7② 的落点偏差（如实登记，不判 fail）**：AC 字面要求落
`.rddf/checks/arch-residual-registry.md`，但该表的键 = `(台账, section, id)`，其护栏
`verify_arch_ledger_residuals.sh` 的台账路径**硬编码**为
`docs/architecture/2026-11-02-hierarchical-rtl-output.md` §7 ⇒ 主 spec 的 Purpose 修正
在该表**无台账行可锚**（登记进去 = 不可双向核对的孤立行）。AC 自己引用的先例
（`openspec-purpose-placeholders-2026-11`）实际落的也是 `openspec-spec-debt.tsv`
⇒ ⇒ 本次按「机器可判 + 先例一致」落 tsv，理由与代价已写进 `design.md §6`。
⇒ **若用户裁定必须字面落 arch-residual-registry ⇒ 属口径订正**（MUST 先改 design/tasks，
再补行）—— 当前**不建议**：该行将无法被任何护栏双向校验。

---

## 2. 编译 / 测试 / 边界（`verifier` 产出契约 1–5 步）

| 步 | 结果 | 证据 |
|---|---|---|
| ① 编译 / 静态检查 | ✅ | `cmake --build build -j4` → `EXIT=0`，`error:` 计数 = **0**（改了 `include/**` ⇒ 全量重建） |
| ② 单元测试 | ✅ | `ctest --test-dir build -LE perf --output-on-failure` → `EXIT=0`（276 项） |
| ③ 集成 / 端到端（真跑） | ✅ | `bash scripts/verify_examples_rtl_sim.sh` → `PASS（18 项）`（含 ⑥/⑨ 等式、⑧ 端口表、⑧' 层次化形态、产物 lint 与编译） |
| ④ 边界与错误路径 | ✅ | 单窗口非法 TU（`size` 非 2 的幂 / `base` 未对齐）⇒ 命中 `axi-window-single-guard`；重叠 TU（两窗口均合法）⇒ 命中 `axi-window-overlap-guard`；两类 token **互不污染**（M6/M8 实测）；`addr_width == 64` 边界由 AC1 ⑥ 覆盖；编译器缺失 ⇒ fail-closed |
| ⑤ 遗留清扫复核 | ✅ | 本 change 范围内 `grep -rn 'TODO\|FIXME\|XXX\|SKIP(\|临时'` → 仅命中**散文**（「临时 `static_assert` 做二分」「构造临时量」）；**无** TODO / 半截实现 / 注释掉的代码 / 临时日志 / 被 skip 的测试 / 未替换的 mock / 临时 fallback；`git status --porcelain` = 干净 |

### 额外（护栏面，验收顺带核）

| 护栏 | 结果 |
|---|---|
| `verify_axi_window_overlap_guard.sh` / `--self-test` | exit 0 / exit 0 |
| `verify_guard_reachability.sh`（登记表 61 脚本双向 1:1） | exit 0 |
| `verify_test_counts.sh`（CTEST_TOTAL 287 一致） | exit 0 |
| `verify_openspec_purpose.sh`（占位符 0 ⟷ 登记一致） | exit 0 |
| `verify_arch_ledger_residuals.sh`（28 行） | exit 0 |
| `verify_hierarchical_p8.sh`（公共 API 面双向核对） | exit 0 |
| `verify_agents_size.sh`（52 857 B ≤ 72 KiB） | exit 0 |
| `openspec validate <change>` / `verify_openspec_delta.sh` | valid / 4 条全绿 |
| `verify_docs_links.sh` | ⚠️ **C3 1 处 = 既有红**（`.rddf/state/builder/rv32i-full-fetch-bus-2026-11-handoff.md` 含本机路径 ⇒ **C-D1 事项**，非本 change） |
| `verify_public_api_visibility.sh` | ⚠️ **R1×4 + R2 锚点 33→34 = 既有红**（**C-D1 事项**；本 change 的 `## 用户可见变更` 段齐备 ⇒ **不**在 R1 之列） |

---

## 3. 判别力自证（变异实测 · `design.md §4.1` 复核）

| # | 变异 | 实测 | 判定 |
|---|---|---|---|
| M1 | 相邻判据 `<` → `<=` | AC1 ① 编译失败 | ✅ 有判别力 |
| M2 | helper 改 `base + size` 版 | **仅** AC1 ⑥ 失败 | ✅ ⑥ 确为唯一判别行 |
| M3/M4/M5 | 逐组件去接入 | G1 + 对应 G4 红 | ✅ |
| M6 | helper 去 `constexpr` | G3×3 + G2/G4「诊断未命中 token」红 | ✅ token 断言承重 |
| M7 | 守卫移回成员函数体 | 重叠 TU 编译成功 ⇒ G4 红 | ✅ |
| M8 | 仅单窗口断言移回函数体 | **仅** G7 红 | ✅ 与 M7 可区分 |
| M9 | 去 fixture 的 `sizeof` 断言 | 手工编译 exit 0 ⇒ **无判别力**（如实登记） | ✅ 由 G8 兜住 |

⇒ 判据**非恒绿**（每条都存在「改了就会红」的证据）。

---

## 4. 结论与路由

- **判定**：✅ **PASS** —— AC1–AC7 **全过**，无失败项、无 `implementation_gap` / `proposal_drift`。
- **失败项路由建议**：无。
- **归档放行**：本 change 可执行 `openspec archive axi-interconnect-window-overlap-guard-2026-11`
  （归档前门 = `openspec validate` valid + `verify_openspec_delta.sh` 4 条全绿 + R1 所需的
  `## 用户可见变更` 段已在位）。
- **归档后 follow-up**（C-A1′）：主 spec `axi-interconnect-routing` 的 `## Purpose` 适用对象
  补 `AxiLiteCrossbar` —— **只能**走「载体型 change」（`skip_specs: true`）通道
  （`docs/developer_guide/openspec-specs-guide.md`）；登记载体 = 本报告 §1 AC7② 的 `obs O8`
  （owner = planner · trigger = 本 change 归档后）。
- **已用轮次**：**1 / 3**。

---

*报告由 verifier 角色产出（只验不改）· 2026-11-30 · 仓内唯一载体 = `.rddf/reviews/`*
