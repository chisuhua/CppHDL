# Design: fabric-window-target-2026-12

## 开工基线

- 基线 commit（P1 起始）：`dd3b572ef8d75082ae211d3e2b8f839c4d687564`
- 执行分支基线（P2 建树）：`49d885f8`（`git rev-parse HEAD` · `openspec/fabric-window-target-2026-12` 起点）
- P2 worktree：`.rddf/wt/fabric-window-target-2026-12`（2026-12-29）
- 工作树基线：本 change 的 `openspec/changes/fabric-window-target-2026-12/` 与 `.rddf/improvements/fabric-window-target-2026-12.md`（P0 载体格式修复）；另有无关未跟踪文件 `.rddf/reviews/ch-riscv-soc-arch-conflict-options-2026-12-23.md`（保持不动）
- 保护面（开工应零改动）：`include/interconnect/core/mem_mapped_core.h`、`include/axi4/**`、`include/cpu/**`、`examples/riscv-mini/**`

## 锚点复核（2026-12-29 实测）

| 项 | 实测 |
|---|---|
| `include/interconnect/window_desc.h` | `N==S` static_assert `:68` · `decode` 未命中初值 `N` `:83` · 两个 `windows_non_overlapping` 重载 `:43-61` · 头包含 `<array>/<cstdint>`（无 `<type_traits>`） |
| `include/ch-cache/ch_cache_config.h` | 契约注释 `:115` · `const WindowDesc fw = FabricMapT::windows[i];` `:123` |
| `docs/architecture/generic-interconnect-architecture.md` | 正文 `:97`（`窗口不重叠 + N==S`）· 预告块 `:98-101` |
| `docs/adr/ADR-092-*.md` | ⑧ `:141` · dated 注记 `:142-146` |
| `openspec/specs/generic-interconnect-contract/spec.md` | Req1 `:38-65`（3 Scenario）· Req2 `:67-109`（4 Scenario · `N!=S` `:88`） |
| `tests/CMakeLists.txt` | overlap 负例 `:1742-1749` · n-ne-s 负例 `:1750-1757` |
| `tests/test_interconnect_fabric.cpp` | `DUAL_BACKEND_TEST_PAIR(` 8 个 → 新增 1 个 → 9 |
| 根 `AGENTS.md` | `CTEST_TOTAL:517` · `VERILATOR_E2E_TOTAL:531` · `DUAL_BACKEND_PARITY_TOTAL:550` · `DUAL_BACKEND_PARITY_PAIRS:577` |

## 核心实现设计

### `RoutedWindowDesc`（非聚合）

```cpp
struct RoutedWindowDesc {
    uint64_t base;
    uint64_t size;
    uint32_t target;
    constexpr RoutedWindowDesc(uint64_t b, uint64_t s, uint32_t t)
        : base(b), size(s), target(t) {}
};
inline constexpr uint32_t kErr = 0xFFFF'FFFFu;
```

- 无两参构造 / 无默认实参 ⇒ 编译期锁死「必须显式 target」。
- `is_routed_window_map<Map>`：仅 C 数组合约（`decltype(Map::windows[0])` 去 cv/ref 后 `is_same_v<..., RoutedWindowDesc>`）；不支持 `std::array` map。

### helper 泛型化（最小实现）

- `template <typename W> constexpr bool window_is_valid(const W &w)`
- `template <typename W> constexpr bool window_fits(const W &w, unsigned addr_width)`
- `template <typename A, typename B> constexpr bool window_overlap(const A &a, const B &b)`（保持 `? ((b.base - a.base) < a.size) : ...` 的 `< a.size` 字面锚点，供 `--self-test` 投毒）
- `windows_non_overlapping`：保留两个重载（`const W (&)[N]` 与 `const std::array<W, N>&`），两者泛型 `W`；不引入 concepts / trait 矩阵。

### `WindowTable<Map, S, ADDR_W>`

- `N = sizeof(Map::windows) / sizeof(Map::windows[0])`
- `static_assert(N >= 1, "interconnect-window-empty: ...")`（保留）
- `static_assert(is_routed_window_map<Map>, "interconnect-window-desc-invalid: ...")`
- **移除** `N == S`（token `interconnect-window-n-ne-s` 退役）
- 每窗 `target == kErr || target < static_cast<uint32_t>(S)`（失败 token `interconnect-window-target-invalid`）—— 先判 `kErr` 再 `< S`
- 保留 `windows_non_overlapping(Map::windows)`（`interconnect-window-overlap` · 跨 target 也判）
- 保留 `all_windows_valid()`（`interconnect-window-single-guard` · `window_is_valid` + `window_fits`）

### `decode(addr)`

```cpp
ch_uint<32> hit = ch_uint<32>(S);          // 未命中 ⇒ S（原为 N）
for (int i = N - 1; i >= 0; --i) {
    const auto &w = Map::windows[i];
    const ch_bool in = ...;                 // 与现状一致的掩码比较
    const bool is_err = (w.target == kErr) || !(w.target < static_cast<uint32_t>(S));
    const ch_uint<32> tgt = is_err ? ch_uint<32>(S)
                                   : ch_uint<32>(static_cast<uint64_t>(w.target));
    hit = select(in, tgt, hit);
}
```

- `kErr` 与未命中统一映射到既有错误档 `S` ⇒ `MemMappedCore` 的 `tgt != S ⇒ mapped` 判据零改动。
- 不得直接返回 `kErr`（`0xFFFF'FFFFu`）⇒ 否则 `mapped=1` 但无 slave 命中且不发错误响应（挂死）。

## 存量路由 map 清单（26 文件 / 28 map · identity target = 原下标 i）

| 组 | 文件 · map（target） |
|---|---|
| fabric（2） | `include/interconnect/fabric/mem_mapped_fabric.h`：`FabricLite2x2Map`（0,1）· `FabricFull4x4Map`（0..3） |
| SoC core（1） | `examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h`：`ChRiscvSocWinMap`（0,1,2） |
| 协议示例（9 文件 / 9 map） | `examples/interconnect/{ahb_lite,apb,avalon_mm,axi4_full,axi4_lite,tilelink_uh,tilelink_ul,wishbone_classic,wishbone_pipelined}/*_example_top.h` 的 `*WinMap`（各 target 0） |
| 库级测试（15 文件 / 16 map） | `tests/test_ch_dev.cpp` `RamMap`（0）· `tests/test_interconnect_core.cpp` `MapOne`（0）/`MapTwo`（0,1）· `tests/test_interconnect_dual.cpp` `DualMapOne`（0）· `tests/test_interconnect_scaffold.cpp` `SparseMap`（0,1）· `tests/test_interconnect_fabric.cpp` `FabricLitePartialMap`（0,1）· `tests/test_interconnect_{ahb_lite,apb,avalon_mm,axi4_full,axi4_lite,mem_mapped,tilelink_uh,tilelink_ul,wishbone_classic,wishbone_pipelined}.cpp` 各 `MapOne`（0） |

合计 26 文件 / 28 map（`grep -rn 'WindowDesc windows\['` 剔除 `compile_fail/` 与 `ch_cache_config.h:115` 注释）。

## 判据面设计（手推期望）

### `tests/test_interconnect_scaffold.cpp`

| map | 几何（base,size,target） | S | 手推 `decode` |
|---|---|---|---|
| `SparseMap`（迁 identity） | `(0x1000,0x1000,0)` · `(0x4000,0x1000,1)` | 2 | 0x1000⇒0 · 0x4ABC⇒1 · 0x2000/0x0000⇒2 |
| `NonIdentityErrMap` | `(0x1000,0x1000,1)` · `(0x2000,0x1000,kErr)` · `(0x3000,0x1000,0)` | 2 | 0x1000⇒1 · 0x2000⇒2（`==S` ≠ 0xFFFFFFFF）· 0x3000⇒0 · 未命中⇒2 |
| `LessWindowThanSlaveMap`（N<S） | `(0x1000,0x1000,0)` · `(0x2000,0x1000,2)` | 3 | 0x1000⇒0 · 0x2000⇒2 · 未命中⇒**3**（≠ N=2） |
| `SharedTargetMap` | `(0x1000,0x1000,1)` · `(0x2000,0x1000,1)` · `(0x3000,0x1000,0)` | 2 | 0x1000⇒1 · 0x2000⇒1 · 0x3000⇒0 · 未命中⇒2 |

### `tests/test_interconnect_fabric.cpp`

- `FabricLiteKErrMap`（N=3, S=2）：`(0x0000'0000,0x1000,0)` · `(0x0000'1000,0x1000,1)` · `(0x0000'2000,0x1000,kErr)`，实例化 `MemMappedFabric<2,2,32,1,32,4,FabricLiteKErrMap,Axi4LiteAdapter<32,32,4>>`
- 新增恰好 1 个 `DUAL_BACKEND_TEST_PAIR`：对 `0x2000` 读 / 写 ⇒ `rresp`/`bresp` = DecErr（AXI4-Lite `0b11`）、读 `rlast=1`，且过程中所有从口 `arvalid/awvalid/wvalid == 0`、不挂死。

### 编译负例 / 正例对照

- 删除 `tests/compile_fail/interconnect_n_ne_s.cpp`（删除前按 §何时暂停询问 向用户确认一次）。
- 新建 `tests/compile_fail/interconnect_window_target_invalid.cpp`：S=2、N=2、几何均合法不重叠，仅一窗 `target=2`（`>= S && != kErr`）⇒ 诊断含 `interconnect-window-target-invalid`。
- 改写 `tests/compile_fail/interconnect_window_overlap.cpp`：`(0x2000,0x2000,0)` 与 `(0x3000,0x1000,1)`（S=2 · 两个不同合法 target · 均对齐且重叠）。
- `tests/compile_fail/interconnect_positive_control.cpp`：Routed map 正例（N≠S / `kErr` / 多窗同 target）· `!std::is_aggregate_v<RoutedWindowDesc>` · `!std::is_constructible_v<RoutedWindowDesc, uint64_t, uint64_t>` · `is_routed_window_map` 双向断言 · `window_overlap` 同型正反 + 异型 `WindowDesc × RoutedWindowDesc` · `static_assert(ch::interconnect::kErr == axi4::kErr)`（`axi4::` 限定）。
- `tests/compile_fail/ch_cache_positive_control.cpp`：保留 2 个几何夹具 + 新增 `RoutedFabric` 夹具并断言 `ch_cache_window_subset_of_fabric` 为真。

## Spec delta 逐句改动

- `openspec/changes/fabric-window-target-2026-12/specs/generic-interconnect-contract/spec.md`（P0 生成）含两条 `## MODIFIED Requirements`（7 Scenario 全部保留）：Req1 仅替换 `N==S` 子句；Req2 Scenario `能力不足的配置编译失败` 仅把 `` `N!=S` `` 换为「非法路由窗口 target」；其余正文逐字不变；delta 不含 change 名。
- 归档前（active 时）跑 `scripts/verify_openspec_delta.sh fabric-window-target-2026-12`；归档后主 spec 两条 Requirement 共 7 Scenario 标题仍在，该文件内 `N==S`/`N!=S` 与 `interconnect-window-n-ne-s` token 0 命中。

## 回滚点

- 实现面：逆序 revert `window_desc.h` + 28 map 迁移 + 判据面 + CMake 1 换 1 + `ch_cache_config.h` 两处。
- 文档/spec 面：同批 revert 两条 spec delta、主题文档 `:97` 与 ADR-092 `:141` 的翻转；`MemMappedCore` 与几何 `WindowDesc` 消费者未改动，无需回滚。
