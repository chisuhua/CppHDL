# fabric-window-target-2026-12 Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.
>
> 权威引用：决策 = `docs/adr/ADR-103-window-routing-target-and-kerr.md`（Accepted 2026-12-29 · D1–D4 / V1–V6）·
> 范围与 AC = `.rddf/improvements/fabric-window-target-2026-12.md`（V1–V7 · `## metis 结论` 逐条处置）+
> `openspec/changes/fabric-window-target-2026-12/proposal.md`。
> **不改** `MemMappedCore` / `AxiLiteCrossbar` / `ch-riscv-soc-mini` 专属 `N=S=3` / `stream-bus-product-line` 专属 `N==S`。

**Goal:** 落地 ADR-103：在 `include/interconnect/window_desc.h` 新增非聚合路由描述符 `RoutedWindowDesc{base,size,target}` 与 `kErr`，把 `WindowTable<Map,S,ADDR_W>` 的 `N==S` 解耦为 `target < S || target == kErr`（保留全表两两不重叠、`decode` 把 `kErr`/未命中统一映射错误档 `S`），并同批迁移 26 文件 / 28 个路由 map + 判据面 + spec delta + 公开面/文档/锚点。

**Architecture:** 几何 `WindowDesc` 保持不动（`ch-cache` / `ch-dev` 零 API 改动，仅 `ch_cache_config.h` 两处泛化）；`WindowTable` 不再接受 `WindowDesc` map（新谓词 `is_routed_window_map<Map>`，仅 C 数组 map）；helper 泛型化（`window_overlap` 同/异型 · `window_is_valid`/`window_fits` 任意 `W` · `windows_non_overlapping` 保留 C 数组 / `std::array` 两个重载）；`decode` 命中窗返回 `target`（`kErr` ⇒ `S`）、未命中 ⇒ `S`。存量 28 map 用 identity target（原下标 i）迁移，行为逐位不变。

**Tech Stack:** C++23, CMake, Catch2 v3.7.0, 双后端（interpreter + verilator），bash 护栏。

---

## 开工基线（P1 实测 · 行号锚点须开工复核）

| 项 | 实测（2026-12-29） | 复核命令 / 位置 |
|---|---|---|
| 基线 SHA | 开工时 `git rev-parse HEAD` 记入 `.rddf/checks` 或验收报告（**不写进本 plan**） | — |
| `window_desc.h` | `N==S` assert 在 `:68` · `decode` 未命中初值 `N` 在 `:83` · 双 `windows_non_overlapping` 重载 `:43-61` · 无 `<type_traits>` | `include/interconnect/window_desc.h` |
| `ch_cache_config.h` | 契约注释 `:115` · `const WindowDesc fw = FabricMapT::windows[i];` `:123` | `include/ch-cache/ch_cache_config.h` |
| 主题文档 | `窗口不重叠 + N==S` 在 `:97` · 预告块 `:98-101` | `docs/architecture/generic-interconnect-architecture.md` |
| ADR-092 | ⑧ `N==S` 在 `:141` · dated 注记 `:142-146` | `docs/adr/ADR-092-generic-interconnect-layering-and-canonical-model.md` |
| 主 spec | Requirement 1 `:38-65`（3 Scenario）· Requirement 2 `:67-109`（4 Scenario · `N!=S` 在 `:88`） | `openspec/specs/generic-interconnect-contract/spec.md` |
| 路由 map 清单 | **26 文件 / 28 map**（`grep -rn 'WindowDesc windows\['` 剔除 `tests/compile_fail/` 与 `ch_cache_config.h:115` 注释） | 见下「File Structure」 |
| `DUAL_BACKEND_TEST_PAIR` | `tests/test_interconnect_fabric.cpp` 现有 **8** 个宏调用；新增 1 个 ⇒ Δ=+1 | `grep -c 'DUAL_BACKEND_TEST_PAIR(' tests/test_interconnect_fabric.cpp` |
| AGENTS 锚点 | `CTEST_TOTAL: lib=391, riscv-mini=3, riscv-full=13` · `VERILATOR_E2E_TOTAL: lib=98, riscv-mini=1, riscv-full=1` · `DUAL_BACKEND_PARITY_TOTAL: riscv-mini=85, riscv-full=1` · `DUAL_BACKEND_PARITY_PAIRS: riscv-mini=444, riscv-full=0` | 根 `AGENTS.md:517,531,550,577` |
| CMake 编译负例 | `NAME/SRC/TOKEN/set_tests_properties` 四处在 `tests/CMakeLists.txt:1742-1757` | 开工复核 |
| 删除确认 | 删 `tests/compile_fail/interconnect_n_ne_s.cpp` 前向用户确认一次（§何时暂停询问「删除用户工件」） | — |

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/interconnect/window_desc.h` | `<type_traits>` · `RoutedWindowDesc`（三参 `constexpr` ctor，非聚合）· `inline constexpr uint32_t kErr = 0xFFFF'FFFFu;` · helper 泛型化（4 个 + `windows_non_overlapping` 双重重载）· `is_routed_window_map<Map>` · `WindowTable`：N≠S / `interconnect-window-desc-invalid` / `interconnect-window-target-invalid` / 保留 overlap+single guard · `decode` 初值 `S`、命中窗 `kErr` 先判再 `< S`（`kErr`/未命中 ⇒ `S`） |
| `include/interconnect/fabric/mem_mapped_fabric.h` | `FabricLite2x2Map`（target 0,1）· `FabricFull4x4Map`（target 0..3）迁 `RoutedWindowDesc` |
| `include/ch-cache/ch_cache_config.h` | `:115` 契约注释泛化（元素含 `base`/`size`：`WindowDesc` 或 `RoutedWindowDesc`）· `:123` 改 `const auto &fw` |
| （其余 23 个存量 map 文件） | 见 Task 6 清单：identity target = 原窗口下标 i，行为逐位不变 |

### Test / Guard / Build

| File | Responsibility |
|---|---|
| `tests/test_interconnect_scaffold.cpp` | `SparseMap` 迁 `RoutedWindowDesc`（identity）· 新增非恒等 + `kErr` map（N=3,S=2：target 1/kErr/0）手推四断言 · N<S map（N=2,S=3：未命中⇒3≠2）· 多窗口同 target map（两不重叠窗同 target=1） |
| `tests/test_interconnect_fabric.cpp` | `FabricLitePartialMap` 迁 `RoutedWindowDesc` · 新增 1 个 `DUAL_BACKEND_TEST_PAIR`（带 `kErr` 窗：读+写均 `DecErr`、全从口 `req_valid=0`） |
| `tests/compile_fail/interconnect_n_ne_s.cpp` | **删除**（token `interconnect-window-n-ne-s` 退役） |
| `tests/compile_fail/interconnect_window_target_invalid.cpp` | **新建**：非法 target（`>= S && != kErr`）+ 其余条件全合法；token `interconnect-window-target-invalid` |
| `tests/compile_fail/interconnect_window_overlap.cpp` | 改写：不同合法 target（0/1）+ 对齐且重叠几何 `{0x2000,0x2000,0}` / `{0x3000,0x1000,1}`，S=2 |
| `tests/compile_fail/interconnect_positive_control.cpp` | 扩写：Routed map（N≠S · `kErr` 窗 · 多窗同 target）· `!is_aggregate_v` / `!is_constructible_v<2 参>` · `is_routed_window_map` 双向断言 · `window_overlap` 同型正反 + 异型 `WindowDesc × RoutedWindowDesc` · `static_assert(ch::interconnect::kErr == axi4::kErr)`（`axi4::` 限定，不同时 using 两 namespace） |
| `tests/compile_fail/ch_cache_positive_control.cpp` | 保留 2 个几何夹具 + 新增 1 个 `RoutedWindowDesc` map 夹具并断言 `ch_cache_window_subset_of_fabric` 为真 |
| `tests/CMakeLists.txt` | 4 处 1 换 1：`test_interconnect_n_ne_s_compile_fail` → `test_interconnect_window_target_invalid_compile_fail`（NAME / SRC / TOKEN / `set_tests_properties`） |
| `scripts/verify_interconnect_window_guard.sh` | 新增 `RoutedWindowDesc` ↔ `AxiLiteMapWindow` 向量组（含 `kErr` 等值断言 + 多窗同 target）；保留投毒锚点 `< a.size` |

### Docs / Registry

| File | Responsibility |
|---|---|
| `openspec/changes/fabric-window-target-2026-12/specs/generic-interconnect-contract/spec.md` | D3 spec delta（P0 已生成 · 两条 MODIFIED Requirement / 7 Scenario；仅指定句改动，其余逐字不动；不含 change 名） |
| `docs/architecture/generic-interconnect-architecture.md` | `:97` 正文 `窗口不重叠 + N==S` 替换为路由窗口子句；删 `:98-101` 预告块 |
| `docs/adr/ADR-092-generic-interconnect-layering-and-canonical-model.md` | `:141` ⑧ 的 `N==S` 子句替换为 `RoutedWindowDesc` + `kErr` + `N≠S`（保留「窗口两两不重叠」）；删 `:142-146` dated 注记 |
| `.rddf/checks/public-api-surface.md` | 「新增公开符号」节登记 `RoutedWindowDesc` / `kErr` 及新泛型重载；「行为变更」节登记 `WindowTable` map 类型变更 + 显式补 `target = i` 迁移指引 |
| `docs/CHANGELOG.md` | 顶部新增 2026-12-29 条目 |
| `include/interconnect/AGENTS.md` | 窗口条款更新（`RoutedWindowDesc`/`kErr`/N≠S/`decode→S`） |
| 根 `AGENTS.md` | `DUAL_BACKEND_PARITY_PAIRS` riscv-mini 444 → **445**（Δ=+1）+ 日期注记；其余锚点 Δ=0（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL`） |
| `openspec/changes/fabric-window-target-2026-12/proposal.md` | 追加 `## 用户可见变更` 节（归档前） |
| `docs/adr/ADR-103-window-routing-target-and-kerr.md` | 归档后回填 `AC 映射`（V1–V6 → change AC 编号）+ `关联 change` 指针 |
| `openspec/changes/fabric-window-target-2026-12/design.md` | 写实现设计（锚点复核、map 清单、测试几何、变异记录） |

---

### Task 1: 开工基线冻结 + 行号/符号复核 + `design.md` 起草

**Files:**
- Create: `openspec/changes/fabric-window-target-2026-12/design.md`

- [ ] Step 1：记录基线 `git rev-parse HEAD`（写入 `design.md` 的「开工基线」节，不进本 plan）；记录工作树状态（只允许本 change 产物与已知无关未跟踪文件 `.rddf/reviews/ch-riscv-soc-arch-conflict-options-2026-12-23.md`）
- [ ] Step 2：复核下表锚点（文本/符号定位优先，行号仅参考）：`window_desc.h:68/:83/:43-61` · `ch_cache_config.h:115/:123` · 主题文档 `:97-101` · ADR-092 `:141-146` · 主 spec `:38-65/:67-109/:88` · CMake `:1742-1757` · 根 `AGENTS.md:517,531,550,577`
- [ ] Step 3：复核 map 计数：`grep -rn 'WindowDesc windows\[' --include='*.h' --include='*.cpp' include src tests examples | grep -v '^tests/compile_fail/' | grep -v 'ch_cache_config.h'` 应为 **28 命中 / 26 文件**；`DUAL_BACKEND_TEST_PAIR(` 在 `tests/test_interconnect_fabric.cpp` 为 **8**
- [ ] Step 4：起草 `design.md`：记录 map 清单（26 文件 / 28 map + identity target 表）、测试几何与手推期望、`decode` 实现伪码（先判 `kErr` 再 `< S`）、spec delta 逐句改动位置、回滚点
- [ ] Step 5：确认保护面（`include/interconnect/core/mem_mapped_core.h` · `include/axi4/**` · `include/cpu/**` · `examples/riscv-mini/**`）开工零改动基线

### Task 2 (V1/V2/V3 判据先行): 判别性测试与负例面（Red）

**Files:**
- Modify: `tests/test_interconnect_scaffold.cpp`
- Modify: `tests/test_interconnect_fabric.cpp`
- Create: `tests/compile_fail/interconnect_window_target_invalid.cpp`
- Modify: `tests/compile_fail/interconnect_window_overlap.cpp`
- Modify: `tests/compile_fail/interconnect_positive_control.cpp`
- Modify: `tests/compile_fail/ch_cache_positive_control.cpp`
- Modify: `scripts/verify_interconnect_window_guard.sh`
- Modify: `tests/CMakeLists.txt`
- Test: `tests/test_interconnect_scaffold.cpp`
- Test: `tests/test_interconnect_fabric.cpp`

- [ ] Step 1 (Red · scaffold)：`tests/test_interconnect_scaffold.cpp` 把 `SparseMap` 改 `RoutedWindowDesc`（target 0/1 identity，既有手推断言保持）；新增：
  - `NonIdentityErrMap`（N=3, S=2 · 不重叠且对齐：`{0x1000,0x1000,1}` · `{0x2000,0x1000,kErr}` · `{0x3000,0x1000,0}`）——命中窗 0 ⇒ `1`、命中窗 1 ⇒ `2`（`==S`，≠ `0xFFFF'FFFF`）、命中窗 2 ⇒ `0`、未命中 ⇒ `2`；
  - `LessWindowThanSlaveMap`（N=2, S=3 · `{0x1000,0x1000,0}` · `{0x2000,0x1000,2}`）——命中 ⇒ 0 / 2、未命中 ⇒ **`3`**（≠ N=2；杀死「返回 N」变异）；
  - `SharedTargetMap`（N=3, S=2 · `{0x1000,0x1000,1}` · `{0x2000,0x1000,1}` · `{0x3000,0x1000,0}`）——0x1000 与 0x2000 两段均路由到 `1`（手推断言）；
  - 全部经 `WindowDecodeDut`/`ch_device`+`Simulator` 逐地址 tick 断言（期望手推，不抄仿真输出）
- [ ] Step 2 (Red · fabric kErr 双后端)：`tests/test_interconnect_fabric.cpp` 把 `FabricLitePartialMap` 迁 `RoutedWindowDesc`（target 0/1）；新增 `FabricLiteKErrMap`（N=3, S=2：`{0x0000'0000,0x1000,0}` · `{0x0000'1000,0x1000,1}` · `{0x0000'2000,0x1000,kErr}`）并新增**恰好 1 个** `DUAL_BACKEND_TEST_PAIR`（同一 `TEST_CASE` 内：读 `0x2000` ⇒ `rresp==DecErr`（canonical 3 → AXI4-Lite `0b11`）、`rlast` 收尾；写 `0x2000` ⇒ `bresp==DecErr`；每拍所有从口 `arvalid==0`/`awvalid==0`/`wvalid==0`；不挂死）
- [ ] Step 3 (Red · 编译负例)：删除 `tests/compile_fail/interconnect_n_ne_s.cpp`（**先向用户确认一次**）；新建 `interconnect_window_target_invalid.cpp`（S=2，N=2，几何合法且不重叠，如 `{0x1000,0x1000,0}` + `{0x2000,0x1000,2}` ⇒ target `2 >= S && != kErr`）；改写 `interconnect_window_overlap.cpp` 为 `{0x2000,0x2000,0}` / `{0x3000,0x1000,1}`（S=2）
- [ ] Step 4 (Red · 正例对照)：扩写 `interconnect_positive_control.cpp`（`#include "axi4/interconnect_common.h"`，一律 `axi4::` 限定）：Routed map N≠S / `kErr` 窗 / 多窗同 target 经 `WindowTable` 编译通过；`static_assert(!std::is_aggregate_v<RoutedWindowDesc>)`；`static_assert(!std::is_constructible_v<RoutedWindowDesc, uint64_t, uint64_t>)`；`static_assert(is_routed_window_map<RoutedMap>)` 与 `static_assert(!is_routed_window_map<LegacyWindowDescMap>)`；`window_overlap` 同型正反 + 异型 `WindowDesc × RoutedWindowDesc`；`static_assert(ch::interconnect::kErr == axi4::kErr)`；`ch_cache_positive_control.cpp` 保留 2 几何夹具 + 新增 `RoutedFabric` 夹具并断言 `ch_cache_window_subset_of_fabric<GoodWindow, RoutedFabric>()`
- [ ] Step 5 (Red · guard)：`scripts/verify_interconnect_window_guard.sh` 增一组 `RoutedWindowDesc` ↔ `AxiLiteMapWindow` 共享向量双跑（合法/重叠/`kErr` 窗口 target + 多窗同 target），并保留 `--self-test` 投毒锚点 `< a.size`；确认此刻红（类型未落地）

### Task 3 (D1/D2 核心): `window_desc.h` 实现（Green）

**Files:**
- Modify: `include/interconnect/window_desc.h`
- Test: `tests/test_interconnect_scaffold.cpp`
- Test: `tests/test_interconnect_fabric.cpp`

- [ ] Step 1：加 `#include <type_traits>`；定义非聚合 `RoutedWindowDesc`（三参 `constexpr` ctor，字段 `base/size/target`，**无两参构造 / 无默认实参**）与 `inline constexpr uint32_t kErr = 0xFFFF'FFFFu;`
- [ ] Step 2：helper 泛型化（最小实现，**不引 concepts / trait 矩阵**）：
  - `template <typename W> constexpr bool window_is_valid(const W &w)`；`template <typename W> constexpr bool window_fits(const W &w, unsigned addr_width)`；
  - `template <typename A, typename B> constexpr bool window_overlap(const A &a, const B &b)`（表达式保持 `< a.size` 字面锚点，`--self-test` 投毒依赖）；
  - `windows_non_overlapping` 保留两个重载：C 数组 `template <typename W, unsigned N> constexpr bool windows_non_overlapping(const W (&windows)[N])` 与 `std::array<W, N>`
- [ ] Step 3：`is_routed_window_map<Map>`（仅 C 数组合约：取 `Map::windows[0]` 去 cv/ref 后 `std::is_same_v<..., RoutedWindowDesc>`；支持 cv）
- [ ] Step 4：`WindowTable<Map,S,ADDR_W>`：`N = sizeof(Map::windows)/sizeof(Map::windows[0])`；保留 `N >= 1`（`interconnect-window-empty`）；删 `N == S`；加 `static_assert(is_routed_window_map<Map>, "interconnect-window-desc-invalid: ...")`；加每窗 `target < S || target == kErr`（token `interconnect-window-target-invalid`，先判 `kErr`）；保留 `windows_non_overlapping(Map::windows)`（`interconnect-window-overlap`）与 `all_windows_valid()`（`interconnect-window-single-guard`）
- [ ] Step 5 (Green)：`decode` 未命中初值 **`N` → `S`**；命中窗 `i` 的映射值先判 `w.target == kErr` 再判 `w.target < static_cast<uint32_t>(S)`，否则 `S`（**绝不返回 `0xFFFF'FFFFu`**）；`select` 迭代返回；Task 2 的 scaffold 三 map 手推断言全绿；`test_interconnect_scaffold` 编译通过

### Task 4 (V5 判据面 · 1 换 1): CMake 4 处同步 + `ch_cache_config.h` 两处

**Files:**
- Modify: `tests/CMakeLists.txt`
- Modify: `include/ch-cache/ch_cache_config.h`
- Test: `tests/compile_fail/interconnect_positive_control.cpp`
- Test: `tests/compile_fail/ch_cache_positive_control.cpp`

- [ ] Step 1：`tests/CMakeLists.txt` 4 处同步：`NAME test_interconnect_window_target_invalid_compile_fail` · `SRC compile_fail/interconnect_window_target_invalid.cpp` · `-DTOKEN=interconnect-window-target-invalid` · `set_tests_properties(...)` 同名；旧 `test_interconnect_n_ne_s_compile_fail` 块整体移除（1 换 1，`CTEST_TOTAL` Δ=0）
- [ ] Step 2：`include/ch-cache/ch_cache_config.h:115` 契约注释改为「`FabricMapT` MUST 提供 `static constexpr windows[N]`，元素类型含 `base`/`size`（`WindowDesc` 或 `RoutedWindowDesc`）」；`:123` 改 `const auto &fw = FabricMapT::windows[i];`
- [ ] Step 3 (Green)：`test_interconnect_window_target_invalid_compile_fail` / `test_interconnect_window_overlap_compile_fail` 红且命中对应 token；`test_interconnect_positive_control_compile_ok` / `test_ch_cache_positive_control_compile_ok` 绿
- [ ] Step 4：`ch_cache_config.h` diff 仅这两处（不得改其他行）
- [ ] Step 5：`verify_header_self_contained.sh` 对 `window_desc.h` / `ch_cache_config.h` 通过

### Task 5 (V5 双后端用例): fabric `kErr` 运行期用例落位（Green）

**Files:**
- Modify: `tests/test_interconnect_fabric.cpp`
- Test: `tests/test_interconnect_fabric.cpp`

- [ ] Step 1：确认新增 `FabricLiteKErrMap` + 1 个 `DUAL_BACKEND_TEST_PAIR` 在 Task 3 之后编译通过
- [ ] Step 2：运行 `test_interconnect_fabric`：kErr 读/写 `DecErr`、全从口 `req_valid=0`、不挂死；既有 8 个 pair 全绿（行为逐位不变）
- [ ] Step 3：若 Verilator 侧端口宽度/驱动失败 ⇒ 按根 `AGENTS.md §VERILATOR BACKEND RULES` 排查，不得跳过 verilator half
- [ ] Step 4：`grep -c 'DUAL_BACKEND_TEST_PAIR(' tests/test_interconnect_fabric.cpp` 应为 **9**（Δ=+1）；`DUAL_BACKEND_PARITY_TOTAL` 文件数不变
- [ ] Step 5：重建该 target 后复跑（禁止只改源码不重建）

### Task 6 (V4 存量迁移): 26 文件 / 28 map 迁 `RoutedWindowDesc`（identity target）

**Files:**
- Modify: `include/interconnect/fabric/mem_mapped_fabric.h`
- Modify: `examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h`
- Modify: `examples/interconnect/ahb_lite/ahb_lite_example_top.h`
- Modify: `examples/interconnect/apb/apb_example_top.h`
- Modify: `examples/interconnect/avalon_mm/avalon_mm_example_top.h`
- Modify: `examples/interconnect/axi4_full/axi4_full_example_top.h`
- Modify: `examples/interconnect/axi4_lite/axi4_lite_example_top.h`
- Modify: `examples/interconnect/tilelink_uh/tilelink_uh_example_top.h`
- Modify: `examples/interconnect/tilelink_ul/tilelink_ul_example_top.h`
- Modify: `examples/interconnect/wishbone_classic/wishbone_classic_example_top.h`
- Modify: `examples/interconnect/wishbone_pipelined/wishbone_pipelined_example_top.h`
- Modify: `tests/test_ch_dev.cpp`
- Modify: `tests/test_interconnect_core.cpp`
- Modify: `tests/test_interconnect_dual.cpp`
- Modify: `tests/test_interconnect_scaffold.cpp`
- Modify: `tests/test_interconnect_fabric.cpp`
- Modify: `tests/test_interconnect_ahb_lite.cpp`
- Modify: `tests/test_interconnect_apb.cpp`
- Modify: `tests/test_interconnect_avalon_mm.cpp`
- Modify: `tests/test_interconnect_axi4_full.cpp`
- Modify: `tests/test_interconnect_axi4_lite.cpp`
- Modify: `tests/test_interconnect_mem_mapped.cpp`
- Modify: `tests/test_interconnect_tilelink_uh.cpp`
- Modify: `tests/test_interconnect_tilelink_ul.cpp`
- Modify: `tests/test_interconnect_wishbone_classic.cpp`
- Modify: `tests/test_interconnect_wishbone_pipelined.cpp`
- Test: `tests/test_interconnect_fabric.cpp`
- Test: `tests/test_ch_dev.cpp`
- Test: `tests/test_ch_cache.cpp`

- [ ] Step 1：fabric（1 文件 / 2 map）`include/interconnect/fabric/mem_mapped_fabric.h`：`FabricLite2x2Map`（0,1）· `FabricFull4x4Map`（0..3）
- [ ] Step 2：SoC core（1 文件 / 1 map）`examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h`：`ChRiscvSocWinMap`（0,1,2；N=S=3 与既有 `static_assert` 保持）
- [ ] Step 3：9 个协议示例（9 文件 / 9 map，各 1 窗 target 0）：`examples/interconnect/{ahb_lite,apb,avalon_mm,axi4_full,axi4_lite,tilelink_uh,tilelink_ul,wishbone_classic,wishbone_pipelined}/*_example_top.h` 的 `*WinMap`
- [ ] Step 4：库级测试（15 文件 / 16 map）：`tests/test_ch_dev.cpp` `RamMap` · `tests/test_interconnect_core.cpp` `MapOne`/`MapTwo` · `tests/test_interconnect_dual.cpp` `DualMapOne` · `tests/test_interconnect_scaffold.cpp` `SparseMap`（Task 2 已完成）· `tests/test_interconnect_fabric.cpp` `FabricLitePartialMap`（Task 2 已完成）· `tests/test_interconnect_{ahb_lite,apb,avalon_mm,axi4_full,axi4_lite,mem_mapped,tilelink_uh,tilelink_ul,wishbone_classic,wishbone_pipelined}.cpp` 各 `MapOne`
- [ ] Step 5 (V4 点检)：剥注释后 `grep -rn 'WindowDesc windows\[' include src tests examples`（剔除 `compile_fail/` 与 `ch_cache_config.h:115` 注释）**必须 0 命中**；`RoutedWindowDesc windows[` 命中 28 map；全量构建后 `test_interconnect_*` / `test_ch_dev` / `test_ch_cache` 绿

### Task 7 (V6 文档/公开面/锚点): 登记、翻转与锚点同步

**Files:**
- Modify: `docs/architecture/generic-interconnect-architecture.md`
- Modify: `docs/adr/ADR-092-generic-interconnect-layering-and-canonical-model.md`
- Modify: `.rddf/checks/public-api-surface.md`
- Modify: `docs/CHANGELOG.md`
- Modify: `include/interconnect/AGENTS.md`
- Modify: `AGENTS.md`
- Modify: `openspec/changes/fabric-window-target-2026-12/proposal.md`

- [ ] Step 1：主题文档 `:97` 正文 `窗口不重叠 + N==S` 替换为路由窗口子句（`RoutedWindowDesc{base,size,target}` + `kErr` + N≠S + target 合法 + 全表两两不重叠（跨 target 也判）+ `decode` 把 `kErr`/未命中映射错误档 `S`），**删 `:98-101` 预告块**（开工复核行号）
- [ ] Step 2：ADR-092 `:141` ⑧ 的 `N==S` 子句替换为 `RoutedWindowDesc` + `kErr` + `N≠S`（保留「窗口两两不重叠」），**删 `:142-146` dated 注记**（开工复核行号）
- [ ] Step 3：`.rddf/checks/public-api-surface.md`「新增公开符号」节登记 `ch::interconnect::RoutedWindowDesc` / `ch::interconnect::kErr` / 泛型重载；「行为变更」节登记 `WindowTable` map 元素类型变更 + 「显式补 `target = i`」迁移指引；`docs/CHANGELOG.md` 顶部加 2026-12-29 条目（用户可见变更 + 迁移指引）；`include/interconnect/AGENTS.md` 窗口条款更新
- [ ] Step 4：根 `AGENTS.md` 锚点：`DUAL_BACKEND_PARITY_PAIRS: riscv-mini=444` → **445**（Δ=+1）+ dated 注记说明来源；确认 `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` 逐字不变（1 换 1 + 既有文件 + 既有 target）
- [ ] Step 5：`openspec/changes/fabric-window-target-2026-12/proposal.md` 追加 `## 用户可见变更` 节；核对 spec delta 仍为两条 MODIFIED / 7 Scenario / 不含 change 名 / 其余正文逐字不动；**归档前（active 时）**跑 `scripts/verify_openspec_delta.sh fabric-window-target-2026-12` 绿

### Task 8 (V1–V6 校验): 全量构建 + 测试 + 护栏 + 变异自证

**Files:**
- Create: `.rddf/reviews/fabric-window-target-2026-12-verify.md`
- Modify: `.rddf/checks/public-api-surface.md`

- [ ] Step 1：全量重建（并发预算 token + `nice -n 10`，**禁止写死并发**）：`nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` 0 error / 0 warning on changed files
- [ ] Step 2：`ctest -LE perf --output-on-failure` 零回归；定向 `test_interconnect_scaffold` / `test_interconnect_fabric` / `test_ch_cache` / `test_ch_dev` / `test_interconnect_*` 全绿
- [ ] Step 3 (变异判别)：① 把 `decode` 未命中初值临时改回 `N` ⇒ `test_interconnect_scaffold` **必红**；② 把 `target` 校验去掉 / 允许 `target >= S` ⇒ target-invalid 负例必红；③ `verify_interconnect_window_guard.sh --self-test` 绿（投毒锚点 `< a.size` 仍在）；还原源码后必须**重建**再复绿
- [ ] Step 4 (护栏清单)：`verify_docs_links.sh` · `verify_interconnect_window_guard.sh`（含 `--self-test`）· `verify_interconnect_protocol_isolation.sh` · `verify_interconnect_fabric_boundary.sh` · `verify_dual_backend_parity.sh` · `verify_examples_interconnect_emit.sh` · `verify_public_api_visibility.sh` · `verify_header_self_contained.sh` · `verify_test_counts.sh` 全绿
- [ ] Step 5 (保护面)：`git diff <BASE> -- include/interconnect/core/mem_mapped_core.h include/axi4 include/cpu examples/riscv-mini` 为空；`git diff --stat` 仅本 change 范围文件；Grep 点检：每窗 `target == kErr` 先判、`decode` 无 `kErr` 返回路径

### Task 9 (V6/V7 归档收口): P2.5 审查 + P3 归档 + 归档后复核 + ADR-103 AC 回填

**Files:**
- Modify: `docs/adr/ADR-103-window-routing-target-and-kerr.md`
- Create: `.rddf/reviews/debt/fabric-window-target-2026-12.md`
- Modify: `openspec/changes/fabric-window-target-2026-12/tasks.md`

- [ ] Step 1：遗留清扫复核（TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock / 临时 fallback；范围外历史遗留只记录不动）⇒ 写 `.rddf/reviews/<change>-verify.md`（verifier 契约由 P2.5/P3 触发时按其判据；此处先留证据）
- [ ] Step 2：P2.5 review（HARD pause · 用户显式选择；debt gate 如触发则按契约落回执）；带 `git commit` 单独成段（一次调用一条命令，`workdir` 指定仓库，`git add <path>` 显式；**不 push**）
- [ ] Step 3：P3 归档（`openspec archive` **在 `verify_openspec_delta.sh` 之后**）；归档后复核：主 spec 两条 Requirement 共 **7 个 Scenario 标题仍在**；`generic-interconnect-contract/spec.md` 内 `N==S` / `N!=S` 旧窗口义务与 `interconnect-window-n-ne-s` token **0 命中**（scope 仅该文件）
- [ ] Step 4：回填 `docs/adr/ADR-103-window-routing-target-and-kerr.md` 元数据：`AC 映射` V1–V6 → 本 change AC 编号；`关联 change` 指向已立项 `openspec/changes/`（或归档路径）；消除「待立项 / 立项后回填」占位
- [ ] Step 5：`iteration.json` 状态与归档一致性复核；工作树保留无关未跟踪文件 `.rddf/reviews/ch-riscv-soc-arch-conflict-options-2026-12-23.md` 不动；汇报未 push 的提交
