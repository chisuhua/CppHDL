---
name: fabric-window-target-2026-12
priority: P1
source: ADR-103（Accepted · 2026-12-29 用户签批）D1–D4 / V1–V6 · 用户 2026-12-29 指令 planner 按方案 A 立项
phase: phase-6
category: interconnect
type: feature
状态: "✅ **已完成并归档**（2026-12-29 归档） · 原记录：approved（planner 2026-12-29 批准 · metis 第 1 轮批量已逐条处置 · 待 builder P0）"
状态依据: "ADR-103 Accepted（2026-12-29 用户签批；oracle 5 轮 → APPROVE · critic 第 1 轮 APPROVE_WITH_CONDITIONS · 0 BLOCKER）· 关联 change `backlog: fabric-window-target-2026-12`（ADR-103 头部）· metis 第 1 轮已处置（见 `## metis 结论`）"
created_at: 2026-12-29
evidence: unmeasured
依赖: ADR-103, ADR-092, ADR-101, ADR-081, ADR-094
上游依赖: 无（ADR-103 已签批；与 `axilite-matrix-removal-2026-12` / `axilite-crossbar-fabric-migration-2026-12` 相互独立 —— 它们是下游/并行，不是本稿前置）
roadmap_ref:
  project_id: 通用可插拔互连（协议可插拔互连 + 自定义 NoC 接口协议）
  phase: phase-6
---

# Improvement: 窗口路由描述符 `RoutedWindowDesc` + `kErr` + `N≠S`（ADR-103 实施）

**主题**: 通用可插拔互连（协议可插拔互连 + 自定义 NoC 接口协议）

- **关联 ADR**: `docs/adr/ADR-103-window-routing-target-and-kerr.md`（**Accepted** · 2026-12-29 用户签批）·
  ADR-092 D3 ⑧（`N==S` 一句自本 change 合并落地被取代）· ADR-101 D4（fabric MemMapped crossbar 形态）· ADR-094 · ADR-081 迁移指引
- **关联 change**: `openspec/changes/fabric-window-target-2026-12/`（待 builder P0 由本 improvement 生成）
- **审稿指针**: `.rddf/reviews/ADR-103-window-routing-target-and-kerr.md`
- **来源请求单**: `.rddf/checks/decision-request-fabric-window-target-2026-12.md`
- **不在本稿范围**: 片 2 的 `AxiLiteCrossbar` 消费端迁移 ⇒ `axilite-crossbar-fabric-migration-2026-12`（依赖本稿落地）；任何 legacy 物理移除 ⇒ `axilite-matrix-removal-2026-12`

## metis 结论

- **第 1 轮（2026-12-29 · 批量 3 份合并轮）已逐条处置**：

| # | metis finding | 处置（落点） |
|---|---|---|
| 隐藏意图-1 | 三份共享 `tests/test_interconnect_fabric.cpp` / `soc_product_face.h` / `CHANGELOG.md` / `public-api-surface.md` / `AGENTS.md` 锚点 ⇒ 「独立」不等于可并发落盘 | 加「推荐执行顺序与冲突面」节（本稿先行；共享文件串行/rebase） |
| 隐藏意图-2 | —（#2 项，见该稿） | — |
| 隐藏意图-3 | fabric 是 legacy crossbar 的**语义等价继任**（`prot` 丢弃按 0→0 保值记账） | 由 #3 承接（A4 写明）；本稿只保证窗口目标语义 |
| 隐藏意图-4 | 三份未把「回填 ADR `AC 映射`」列入同步项 | 新增 V7（**回填 ADR-103 `AC 映射`：V1–V6 → change AC 编号**） |
| 歧义-1 | V6「`interconnect-window-n-ne-s` token 0 命中」scope 不明 | 写死 scope = `openspec/specs/generic-interconnect-contract/spec.md`（ADR/reviews 历史必然保留该 token，不作全仓断言） |
| 歧义-3 | `DUAL_BACKEND_PARITY_PAIRS` Δ=+N 的 N 未定义 | 钉死 **N=1**：单个 `DUAL_BACKEND_TEST_PAIR`（同一 `TEST_CASE` 内读 + 写 kErr 窗口） |
| 歧义-4 | V2 `N==0` / 单窗口合法性不是可机判 AC | 改为：评审记录逐字引用 2 条类作用域 `static_assert` 源行 + 正例对照；并注明 C++ 零长 C 数组不可移植 ⇒ `N==0` 以评审说明，不新增 ctest target |
| 歧义 | 行号锚点可漂移（`:97` vs `:96`） | 全稿行号锚点一律加「开工复核」（文本/符号定位优先） |
| 歧义 | 三份 ADR V 编号跨文档串号（V12/V13 各有一义） | 引用一律带 ADR 前缀（如「ADR-094 §8 V14」「ADR-101 §7 V13」） |
| slop-1 | helper 泛型化不得引入 concepts / trait 矩阵 / 额外重载族 | What Changes 1 明示最小实现：4 个 helper 泛型 + 保留 `windows_non_overlapping` 两个重载即止 |
| slop-2 | 不得为 `is_routed_window_map` / 类型守卫另造新 ctest target | V2/V5 明示 `CTEST_TOTAL` Δ=0；判别力靠正例对照 `static_assert` |
| slop-4 | spec delta 只改指定句，不顺手润色其它正文 | In Scope 6 / V6 明示「仅替换指定句，其余正文逐字不动」 |
| 缺失 AC-1 | **`decode` miss 初值 N→S**（当前 `window_desc.h:83` 初值 `N`）；N<S 时返 N 会静默命中真实 slave | In Scope 1 + V1：`decode` 初值改 `S`；新增 **N=2, S=3** 手推断言（未命中 ⇒ `3`，≠ `2`）+ 变异（保留 `N` 初值必红） |
| 缺失 AC-2 | 「多窗口同 target」无测试落点 | In Scope 5 + V1：scaffold 新增第 2 个 map（或把 N=3 扩为 N=4）· 两不重叠窗同 `target` · 两段地址都路由到该从口（手推断言） |
| 缺失 AC-3 | `window_overlap` 同/异型无落点 | In Scope 2 + V3：`interconnect_positive_control.cpp` 写异型 `static_assert(window_overlap(WindowDesc{...}, RoutedWindowDesc{...}))` 同型正反各 1 |
| 缺失 AC-4 | `ch_cache_window_subset_of_fabric` 泛化无正例 | In Scope 4：`tests/compile_fail/ch_cache_positive_control.cpp` 新增 `RoutedWindowDesc` map 夹具并断言 helper 为真（保留 2 个几何夹具） |
| 缺失 AC-5 | `kErr` 与 `axi4::kErr` 未锁等值 | In Scope 5 + V2：共享向量 / 正例对照加 `static_assert(ch::interconnect::kErr == axi4::kErr)` |
| 缺失 AC-6 | 护栏名单偏窄 + `verify_openspec_delta.sh` 跑在 archive 后才零信号 | V5/V6 补 `verify_examples_interconnect_emit.sh` / `verify_public_api_visibility.sh` / `verify_header_self_contained.sh`；`verify_openspec_delta.sh` 指定在 `openspec archive` **之前**（change active）运行 |
| 缺失 AC-7 | 26 文件 / 28 map 缺机械点检 | V4 加 grep 点检（剥注释后路由 map 元素类型仅剩 `RoutedWindowDesc`；`WindowDesc windows[` 仅剩 compile_fail 夹具 / `ch_cache` 注释） |
| 边界-1 | `kErr` 命名碰撞（`ch::interconnect::kErr` vs `axi4::kErr` 同名同值） | V2 静态断言等值 + 正例对照/共享向量一律限定写法（不同时 `using namespace` 两者） |
| 边界-2 | `Map::windows` 形态 | In Scope 1 写明：**仅 C 数组**（谓词/重叠判据沿用 C 数组合约；不支持 `std::array` map） |
| 边界-3 | `verify_interconnect_window_guard.sh --self-test` 投毒锚点 `< a.size` | In Scope 5 + V3：泛型化改名/改形 MUST 同步该投毒字符串（`--self-test` 绿 = 锚点仍在） |
| 边界-4 | overlap 负例新几何须两窗均对齐 | In Scope 2 钉死几何：`{0x2000,0x2000,target=0}` 与 `{0x3000,0x1000,target=1}`（S=2，均对齐且重叠） |
| 边界-5 | `target == kErr` 分支先判；`uint32_t target` 与 `unsigned S` 比较 | In Scope 1 写明：先判 `kErr` 再判 `< S`（避免极端 S 值误判） |
| 建议-执行顺序 | 三份需顺序/冲突管理 | 见下「推荐执行顺序与冲突面」：本稿 → #3；#2 独立可并行（公告批先于删除批）；共享文件串行 |

## 推荐执行顺序与冲突面

- **顺序**：本稿（`fabric-window-target-2026-12`）**先** → `axilite-crossbar-fabric-migration-2026-12`（硬前置 = 本稿已归档）；
  `axilite-matrix-removal-2026-12` 独立可并行（但公告批必须早于其删除批）。
- **共享文件串行清单**（跨三份不得并发编辑）：`tests/test_interconnect_fabric.cpp`（本稿 + #2 golden include）· `docs/CHANGELOG.md`（三份各追加条目）·
  `.rddf/checks/public-api-surface.md`（本稿新增符号 + #2 行）· 根 `AGENTS.md` 计数锚点（本稿 `DUAL_BACKEND_PARITY_PAIRS` + #2 多个 Δ）· `examples/riscv-soc/src/soc_product_face.h`（仅 #3）。
  ⇒ 串行落盘；后落者先 `rebase` 再重算锚点 Δ。

## 架构依据

- **ADR-103 D1**：保留几何 `WindowDesc{base,size}`（`ch-cache` / `ch-dev` 单窗口消费者零改动）；同头 `include/interconnect/window_desc.h` 新增
  **非聚合三参 `constexpr` `RoutedWindowDesc{base,size,target}`**（无两参构造 / 无默认实参，防聚合值初始化静默补 `target=0`）+ `inline constexpr uint32_t kErr = 0xFFFF'FFFFu;`；
  helper 泛型化（`window_overlap` 同/异型、`window_is_valid`/`window_fits` 任意 `W`、`windows_non_overlapping` **保留 C 数组 + `std::array` 双重重载**）+ 显式 `#include <type_traits>`。
- **ADR-103 D2**：`WindowTable<Map,S,ADDR_W>` 移除 `N==S`（`interconnect-window-n-ne-s` 退役）；新增 Map 元素类型谓词 `is_routed_window_map<Map>`（token `interconnect-window-desc-invalid`）、
  每窗 `target < S || target == kErr`（token `interconnect-window-target-invalid`）；**保留跨 target 全表两两不重叠**（`interconnect-window-overlap`）；
  `decode(addr)`：命中窗 `i` ⇒ `windows[i].target < S ? target : S`；未命中 ⇒ `S`。⇒ `kErr` 与未命中落**同一既有错误档 `S`** ⇒ `MemMappedCore` **零改动**。
  ⚠️ `decode` MUST 把 `kErr` 映射为 `S`，不得返回 `0xFFFF'FFFFu`（否则 `mapped=1` 且无 slave 命中、不发错误应答 ⇒ 静默挂死）。
- **ADR-103 D3**：存量路由 map 全量迁移（**26 文件 / 28 map**，identity target = 原窗口下标 i）· 判据面同步 · spec delta 两条 MODIFIED Requirement ·
  公开面/CHANGELOG/主题文档 §6/ADR-092 ⑧ 同批翻转 · `ch_cache_config.h:123` `const auto &fw` + `:115` 契约注释泛化（critic SF-1）。
- **ADR-103 D4**：不改 `MemMappedCore` 行为、不改 `AxiLiteCrossbar`、不改几何 `WindowDesc` 消费者 API、不改 `ch-riscv-soc-mini` 的 N=S=3 约束、不授权任何 legacy 物理移除。

## 范围

- **In Scope**（固定文件集合 · 如实现需新增文件 MUST 先更新本表）：
  1. `include/interconnect/window_desc.h`：`<type_traits>` 包含 · `RoutedWindowDesc`（三参 `constexpr` ctor，非聚合）· `kErr` · helper 泛型化（保留双重重载）· `WindowTable` N≠S / target 校验 / `decode` 错档映射 / 谓词；
     - `decode` 未命中初值 MUST **由 `N` 改为 `S`**（当前 `window_desc.h:83` 初值 `N`）；命中窗 `i` ⇒ `window.target < S ? target : S`（**先判 `kErr` 再判 `< S`**，`uint32_t target` 与 `unsigned S` 比较不误判）；
     - `Map::windows` 形态 = **仅 C 数组**（`is_routed_window_map` / `sizeof` 计数沿用 C 数组合约；不支持 `std::array` map）；
     - helper 泛型化**最小实现**：4 个 helper 泛型 + 保留 `windows_non_overlapping` 的 C 数组 / `std::array` 两个重载即止（**不**引入 concepts / trait 矩阵 / 额外重载族）；
  2. 判据面：删 `tests/compile_fail/interconnect_n_ne_s.cpp`，新建 `tests/compile_fail/interconnect_window_target_invalid.cpp`
     （非法 target + **其余条件全合法且隔离**，token `interconnect-window-target-invalid`），`tests/CMakeLists.txt` **4 处同步**（NAME/SRC/TOKEN/set_tests_properties，1 换 1）；
     改写 `tests/compile_fail/interconnect_window_overlap.cpp`（**两个不同合法 target + 对齐且重叠几何**：`{0x2000,0x2000,target=0}` 与 `{0x3000,0x1000,target=1}`，S=2）；扩写 `tests/compile_fail/interconnect_positive_control.cpp`
     （N≠S · `kErr` 窗 · 多窗同 target · `!is_aggregate_v<RoutedWindowDesc>` + `!is_constructible_v<...,uint64_t,uint64_t>` · `is_routed_window_map` 双向断言 ·
     `window_overlap` 异型 `WindowDesc × RoutedWindowDesc` 正反各 1 · `static_assert(ch::interconnect::kErr == axi4::kErr)`）；
     `interconnect-window-empty` / `single-guard` 不新增 ctest（保留类作用域 `static_assert`；**零长 C 数组不可移植 ⇒ `N==0` 以评审说明**）；
  3. 存量 map（**26 文件 / 28 map** 全迁 `RoutedWindowDesc` + 显式 `target = 原下标 i`）：`include/interconnect/fabric/mem_mapped_fabric.h`
     （`FabricLite2x2Map`、`FabricFull4x4Map`）· `tests/test_interconnect_fabric.cpp` `FabricLitePartialMap` · `examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h`
     `ChRiscvSocWinMap`（N=S=3 维持）· 9 个协议示例 `*WinMap` · `tests/test_ch_dev.cpp` `RamMap` · `tests/test_interconnect_core.cpp` `MapOne`/`MapTwo` ·
     `tests/test_interconnect_dual.cpp` `DualMapOne` · `tests/test_interconnect_scaffold.cpp` `SparseMap` · 其余 `tests/test_interconnect_*.cpp` `MapOne`；
  4. 几何消费者：`include/ch-cache/ch_cache_config.h:123` → `const auto &fw`，`:115` 契约注释同批泛化；`tests/compile_fail/ch_cache_positive_control.cpp`
     **保留 2 个几何夹具 + 新增 1 个 `RoutedWindowDesc` map 夹具**并断言 helper 为真（否则泛化零覆盖）；
  5. 判别性测试：`tests/test_interconnect_scaffold.cpp` 新增 **非恒等 + kErr map**（N=3, S=2：`w[0].target=1` · `w[1].target=kErr` · `w[2].target=0`）手推四断言；
     **N<S 手推断言**（N=2, S=3：未命中 ⇒ `3`，≠ `N=2`；杀死「返回 N」变异）；**多窗口同 target 落点**（scaffold 增第 2 个 map：两不重叠窗同 `target=1`、两段地址都路由到该从口，手推断言）；
     `tests/test_interconnect_fabric.cpp` 新增**带 `kErr` 窗口的双后端运行期用例**（**1 个** `DUAL_BACKEND_TEST_PAIR`，同一 `TEST_CASE` 内读 + 写：均 `DecErr` 且所有从口 `req_valid=0`）；
     `scripts/verify_interconnect_window_guard.sh` 新增 `RoutedWindowDesc` ↔ `AxiLiteMapWindow` 共享一致性向量组（含 `kErr` 等值断言）；
     ⚠️ 泛型化若改 `window_overlap` 形态 MUST 同步 `--self-test` 的投毒锚点 `< a.size`（`--self-test` 绿 = 锚点仍在）；
  6. spec delta：`openspec/specs/generic-interconnect-contract/spec.md` 的 `## MODIFIED Requirements` **两条**（完整重述、标题逐字、保留 7 个 Scenario）：
     `三族规范 profile 与多拍 framing 不变量 MUST 被定义并保持`（`:38-65`，替换 `:47` 的 `N==S` 子句）与
     `规范字段编码、适配器契约与能力不足 MUST 编译期 fail-closed`（`:67-109`，`:88` 的 `` `N!=S` `` 换为「非法路由窗口 target」）；delta 正文不写 change 名；
     **只改上述指定句，其余正文逐字不动**（不得顺手润色）；**不动** `ch-riscv-soc-mini` / `stream-bus-product-line` 的专属 `N==S`；
  7. 文档/登记同步：主题文档 `docs/architecture/generic-interconnect-architecture.md`（开工复核行号 `:97`）替换正文 `窗口不重叠 + N==S` + 删预告块（`:98-101`）；
     `docs/adr/ADR-092-*.md`（开工复核 `:141` / `:142-146`）替换 `N==S` 子句 + 删 dated 注记；`.rddf/checks/public-api-surface.md` 新增公开符号 + 契约变更迁移指引；
     `docs/CHANGELOG.md` 条目；`include/interconnect/AGENTS.md` 窗口条款；归档 proposal 带 `## 用户可见变更`；
     归档后**回填 ADR-103 元数据的 `AC 映射`**（V1–V6 → change AC 编号；与 `关联 change` 指针）。
- **Out of Scope**：
  - `include/interconnect/core/mem_mapped_core.h`（**零 diff** —— 错误档 = `S` 已覆盖）· `include/ch-cache/**` / `include/ch-dev/**` 几何 API（仅 `ch_cache_config.h` 2 处）
  - `AxiLiteCrossbar` 消费端迁移（片 2，另 change）· 任何 legacy 物理移除（另 change）· PacketChannel / StreamLink 规范模型
  - `ch-riscv-soc-mini` / `stream-bus-product-line` 的专属 `N==S` 约束 · `examples/**` 中 SoC 顶层（本稿不迁 SoC，只迁共用 `ChRiscvSocWinMap`）

## 关键场景

- **GIVEN** N=3, S=2 的非恒等 + `kErr` map（`w[0]→1`、`w[1]→kErr`、`w[2]→0`）· **WHEN** `WindowTable::decode` 依次查询三窗地址与未命中地址 ·
  **THEN** 返回 `1` / `2`（=`S`，≠ `0xFFFF'FFFF`）/ `0` / `2`（手推断言，杀死「返回 i」「返回 kErr」「miss 返回 N」变异）。
- **GIVEN** 带 `kErr` 窗口的 fabric/core · **WHEN** 读或写访问 `kErr` 窗口 · **THEN** 互连自应答 `DecErr`，且所有从口 `req_valid = 0`（不挂死、不落任何从口）。
- **GIVEN** 两个窗口 target 不同但几何重叠（对齐且重叠）· **WHEN** 编译实例化 `WindowTable` · **THEN** 编译失败（`interconnect-window-overlap` 仍 fail-closed）。
- **GIVEN** 某窗口 target `>= S && != kErr`，其余条件全合法 · **WHEN** 编译 · **THEN** 编译失败且诊断含 `interconnect-window-target-invalid`。
- **GIVEN** 存量 26 文件 / 28 个 map（含 fabric 两几何）· **WHEN** 迁移为 `RoutedWindowDesc` 并显式补 `target = i` · **THEN** 全部编译且行为逐位不变（`test_interconnect_fabric` V6 判据全绿）。
- **GIVEN** 已签批未落地的状态 · **WHEN** 本 change 合并落地 · **THEN** 主 spec 两条 MODIFIED Requirement 归档后 7 个 Scenario 标题仍在、`N==S`/`N!=S` 旧义务与 `interconnect-window-n-ne-s` token 0 命中，主题文档/ADR-092 同步翻转。

## Why

片 2 要把 `riscv-soc` / `riscv-full-soc` 的 `AxiLiteCrossbar` 消费端迁到 `MemMappedFabric`，但 canonical 窗口描述符（`WindowDesc{base,size}` + `WindowTable` 强制 `N==S` + `decode` 返回窗口下标）
**无法表达**两处 SoC 已有的窗口语义：`kErr` 窗口、窗口下标 ≠ 从口下标、8 窗口 → 6/7 个真实从口、多窗口指向同一从口（ADR-081 迁移指引的既有契约明文）。
ADR-103 已就上述问题完成架构裁决并签批；本稿是它的**实施载体**：在不破坏几何消费者与 `MemMappedCore` 的前提下补齐目标语义与 N≠S，
并把判据面 / 存量 map / spec / 公开面一次同步到位（避免「实现已改、spec/文档仍在说 N==S」的中间态）。

## What Changes

1. `include/interconnect/window_desc.h`：新增 `RoutedWindowDesc`（非聚合三参 `constexpr` ctor，字段 `base/size/target`）+ `kErr = 0xFFFF'FFFFu`；
   helper 泛型化（`window_overlap` 同/异型 · `window_is_valid`/`window_fits` 任意含 `base`/`size` 类型 · `windows_non_overlapping` 保留 C 数组与 `std::array` 重载）；
   `WindowTable`：去掉 `N==S`；新增元素类型谓词 `is_routed_window_map<Map>` + `target < S || target == kErr` 校验；保留全表不重叠；`decode` 返回 target（`kErr`/未命中 ⇒ `S`）。
2. 编译负例与正例对照按「1 换 1（`CTEST_TOTAL` 不变）」同步（详见 In Scope 2）；CMake `tests/CMakeLists.txt` 4 处同步。
3. 26 文件 / 28 个路由 map 迁 `RoutedWindowDesc`（显式 `target = 原下标 i`，行为逐位不变）；`ch_cache_config.h` 两处（`:123` / `:115`）。
4. 判别性测试（scaffold 非恒等+kErr 手推四断言 · fabric kErr 窗口双后端用例 · window-guard 新向量组）。
5. spec delta 两条 MODIFIED Requirement + 文档/公开面/CHANGELOG 同批同步（主题文档 §6 与 ADR-092 ⑧ 翻转）。

## Acceptance

> 基线：开工时记录 `<BASE>`；锚点一律**按 Δ 增量 + 开工基线重算**，不在文档写死绝对终值。行号锚点均须开工复核（文本/符号定位优先）。

- [ ] **V1 路由语义（含运行期判别）**：`WindowTable` 接受 N≠S 的合法 map；`test_interconnect_scaffold` 非恒等 + `kErr` map 手推断言（命中窗 0⇒`1`、窗 1(`kErr`)⇒`2`=`S`、窗 2⇒`0`、未命中⇒`2`）全绿；
  **`decode` 未命中初值已由 `N` 改为 `S`**：N<S 手推断言（N=2, S=3：未命中 ⇒ `3`，≠ `2`；保留 `N` 初值变异必红）；`kErr` 窗读/写均 `DecErr` 且全从口 `req_valid=0`（1 个 `DUAL_BACKEND_TEST_PAIR`）；
  多窗口同 target 落点（scaffold 第二 map：两不重叠窗同 `target=1`，两段地址均路由到该从口）。
- [ ] **V2 强不变式与 fail-closed**：不同 target 重叠仍编译拒收（`interconnect-window-overlap`）；非法 target 编译拒收（`interconnect-window-target-invalid`）；
  `!std::is_aggregate_v<RoutedWindowDesc>` + `!std::is_constructible_v<RoutedWindowDesc, uint64_t, uint64_t>` 在正例对照锁定；
  `is_routed_window_map` 双向断言（正例 + legacy `WindowDesc` map 负断言）；`static_assert(ch::interconnect::kErr == axi4::kErr)`；`window_overlap` 异型断言；
  `N==0` 与单窗口合法性以**评审记录逐字引用 2 条类作用域 `static_assert` 源行**核对（不新增 ctest target；零长 C 数组不可移植 ⇒ 不以负例 TU 表达）。
- [ ] **V3 多窗口同从口 & 与 legacy 一致**：`verify_interconnect_window_guard.sh` 新增 `RoutedWindowDesc` ↔ `AxiLiteMapWindow` 向量组双跑 + `--self-test` 绿（投毒锚点 `< a.size` 仍在）；
  `window_overlap` 同/异型可用；`windows_non_overlapping` 两个重载（C 数组 + `std::array`）保留且泛型。
- [ ] **V4 存量消费者零回归**：26 文件 / 28 map 全迁并编译（grep 点检：剥注释后路由 map 元素类型仅 `RoutedWindowDesc`；`WindowDesc windows[` 仅剩 compile_fail 夹具 / `ch_cache` 注释）；
  `FabricLite2x2Map` / `FabricFull4x4Map` 行为逐位不变（`test_interconnect_fabric` V6 判据全绿）；`ch-cache` / `ch-dev` 几何 API 不变（`ch_cache_config.h` 仅 2 处，
  含 `RoutedWindowDesc` map 正例）；`MemMappedCore` **diff 为空**；全量构建后 `ctest -LE perf` 零回归。
- [ ] **V5 判据面与锚点同步**：`interconnect_n_ne_s.cpp` 已删、`interconnect_window_target_invalid.cpp` + ctest 名/token（CMake 4 处）已换（1 换 1，`CTEST_TOTAL` Δ=0）；
  `interconnect_window_overlap.cpp`（对齐几何 `{0x2000,0x2000,0}` / `{0x3000,0x1000,1}`） / `interconnect_positive_control.cpp` 已改；
  `test_interconnect_fabric.cpp` 新增 **1 个** `DUAL_BACKEND_TEST_PAIR` ⇒ `DUAL_BACKEND_PARITY_PAIRS` **Δ=+1** 已同步、`DUAL_BACKEND_PARITY_TOTAL` / `VERILATOR_E2E_TOTAL` Δ=0；`verify_dual_backend_parity.sh` 绿。
- [ ] **V6 spec / 公开面 / 文档 / 护栏**：`generic-interconnect-contract/spec.md` 两条 MODIFIED Requirement 完整重述（7 Scenario，仅替换指定句），
  `verify_openspec_delta.sh` **在 `openspec archive` 之前（active 时）**运行绿；归档后 3+4=7 个 Scenario 标题仍在，且**该 spec 内** `N==S`/`N!=S` 旧窗口义务与 `interconnect-window-n-ne-s` token 0 命中（scope 限定该文件，不作全仓断言）；
  `public-api-surface.md` 新增公开符号 + 契约变更登记；`docs/CHANGELOG.md` 条目；`include/interconnect/AGENTS.md`；
  主题文档 `:97`（开工复核）+ ADR-092 `:141` 正文句替换、预告块/dated 注记删除；`verify_docs_links.sh` · `verify_interconnect_window_guard.sh` · `verify_interconnect_protocol_isolation.sh` ·
  `verify_interconnect_fabric_boundary.sh` · `verify_dual_backend_parity.sh` · `verify_examples_interconnect_emit.sh` · `verify_public_api_visibility.sh` ·
  `verify_header_self_contained.sh` · `verify_test_counts.sh` 全绿（含各自 `--self-test` 相关档）。
- [ ] **V7 回填 ADR-103 `AC 映射`**：归档后回填 ADR-103 元数据的 `AC 映射`（V1–V6 → 本 change 的 AC 编号）与 `关联 change` 指针（消除「立项后回填」占位）。

## Capabilities

**delta**: modified generic-interconnect-contract
**语义要求**: 三族规范 profile 与多拍 framing 不变量 MUST 被定义并保持 | 规范模型 MUST 为三类 profile 家族：MemMapped（`rd_req`/`rd_beat`/`wr_addr`/`wr_beat`/`wr_resp` 五条独立流，字段含 `addr`/`opcode`/`size`/`len`/`burst`/`id`/`data`/`resp`/`corrupt`/`last`/`wstrb`）、StreamLink（`ch_stream<LinkBeat>` + 可选 sideband；多拍/分帧 MUST 带 `TLAST`，无 `TLAST` 连续流为显式排除项）、PacketChannel（每通道独立 `payload` + 强制 `dst`/`opcode`/`last` + 可选 `ExtraHeader` 透传）。L1 MUST 保持 ADR-092 D3 的 framing 锁不变量 ①–⑨：命令面 live-until-locked · per-slave 串行门控（MUST NOT 用全局 `any_act`）· 写完成 = `wr_resp` 握手 / 读完成 = `rd_beat.last` 握手 · W 平面锁至 `wr_beat.last` · 错误应答保持型（写）/ 读 `len+1` 拍末拍 `last` · 无在途响应载荷清 0 · 同窗口复位 · 几何 `WindowDesc{base,size}` 保留为纯几何窗口；路由窗口表使用 `RoutedWindowDesc{base,size,target}` + `kErr`（`0xFFFF'FFFFu`），`WindowTable<Map,S,ADDR_W>` 允许窗口数 `N` ≠ 从口数 `S`，每窗 `target < S` 或 `target == kErr`，保留全表两两不重叠（跨 target 也判）；`decode` 将 `kErr` 与未命中地址统一映射到既有错误档 `S`（`MemMappedCore` 不变） · 仲裁指针让位防饿死。窗口描述符 MUST 落中立 `include/interconnect/window_desc.h` 且与 `include/axi4` 侧以共享一致性测试向量夹具双跑。 | 未映射地址或运行期未支持 opcode 走显式 DECERR | 使用非默认窗口映射实例发起未映射读或写，或线上收到运行期不支持的 opcode | 读 MUST 回 `len+1` 拍逐拍 `DecErr` 且末拍 `last`、ID 回显；写 MUST 收完末拍后置保持型 `wr_resp` `DecErr` 至握手
**语义要求**: 规范字段编码、适配器契约与能力不足 MUST 编译期 fail-closed | 所有规范 bundle MUST 满足 ADR-091 D3.1（`bundle_base` + `CH_BUNDLE_FIELDS_T`，固定宽度叶子为 `ch_bool`/`ch_uint<N>`/嵌套 Bundle）。`opcode`/`resp`/`burst` MUST 以 `ch_uint<N>` 承载且编码/保留位 登记 `.rddf/checks/interconnect-canonical-fields.md`。适配器契约 MUST 为 `XxxPorts` + `XxxAdapter`（仅存在实际模板消费者时才定义 `ProtocolTraits`，MUST NOT 预造空 Trait / 空模板参数）；`XxxPorts` MUST 位于宿主 `__io` 且递归叶子全为 `ch_in`/`ch_out`，`rst_n` MUST 留在 wrapper 根级。能力不匹配 MUST 编译期拒收（`static_assert`/concepts），MUST NOT 静默降级或 tie。缺失字段/转接/生成/拒收/扩展头 处置 MUST 逐项登记 `.rddf/checks/interconnect-adapter-field-contracts.md`，每条 tie 绑定捕获测试名 且错 tie 变异 MUST 转红（禁止抽样）。隐式跨族连接 MUST 编译期拒绝。`ExtraHeader` MUST 固定宽度且 含反压/多拍条件下跨 Core 逐位不变。未实施协议 MUST NOT 创建占位适配器文件。 运行期错误拦截 MUST 由 L2 适配器承担（ADR-094 §6.4）：非法 burst / 窄传（`size != log2(DW/8)`，适用保留 `size` 端口的真实协议 L2）/ 单拍协议 slave 侧 `len != 0` / TL 非法参数 MUST 显式应答（`SlaveErr` 或 TL 线 `d_denied`）且 MUST NOT 发出总线事务；读回 `len+1` 拍且末拍 `last`、写收完 W 末拍后 保持型响应、ID 一律回显；写拒收 MUST 排空至 `wlast`。含状态 L2（W skid / FSM / 响应保持）MUST 以实参接收 `rst_n` 并同步 flush 清空（`WSkid` 签名必填、无默认值）。TL/CHI 的 `opcode` 命名空间 MUST 逐项显式映射且 表外 opcode 闭集拒收（禁止别名到已定义码）；PacketChannel（TL-C/CHI）不合成协议级错误包。 | 能力不足的配置编译失败 | 编译单拍协议请求 burst、WRAP、多 outstanding、无 TLAST 多拍、窗口重叠、非法路由窗口 target、超宽 `ExtraHeader` 或隐式跨族连接的负例 TU | 编译 MUST 失败且诊断含固定 `static_assert` 子串；对应正例 TU MUST 编译通过

- **既有 capability 的可执行性提升**：`ch-cache` / `ch-dev` 几何窗口断言与 fabric 行为判据保持不变（无内容变更）。
- **新增 capability**：无独立新增（`RoutedWindowDesc` 属 `generic-interconnect-contract` 修订）。

## Impact

- **正面**：补齐路由窗口目标语义与 N≠S，fabric 可等价承接 `AxiLiteCrossbar` 窗口表；几何消费者与 `MemMappedCore` 零改动；跨 target 不重叠强不变式保持。
- **负面 / 风险**：公开中立头新增类型 + helper 泛型化（26 文件 / 28 map 源码级迁移）；`N==S` 负例 token 退役并 1 换 1 替换；`ch_cache_config.h` 两处同步；
  若漏迁某个 map ⇒ 编译期即红（缓解：清单 26/28 + 全量构建 + `ctest -LE perf`）。
- **不授权**：本稿不改 `MemMappedCore`、不迁 SoC 消费端、不做任何 legacy 物理移除。
