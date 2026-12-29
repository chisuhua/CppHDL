# fabric-window-target-2026-12

**ac_sharing**: full
**source_improvement**: fabric-window-target-2026-12
**siblings**: []

## Why

片 2 要把 `riscv-soc` / `riscv-full-soc` 的 `AxiLiteCrossbar` 消费端迁到 `MemMappedFabric`，但 canonical 窗口描述符（`WindowDesc{base,size}` + `WindowTable` 强制 `N==S` + `decode` 返回窗口下标）
**无法表达**两处 SoC 已有的窗口语义：`kErr` 窗口、窗口下标 ≠ 从口下标、8 窗口 → 6/7 个真实从口、多窗口指向同一从口（ADR-081 迁移指引的既有契约明文）。
ADR-103 已就上述问题完成架构裁决并签批；本稿是它的**实施载体**：在不破坏几何消费者与 `MemMappedCore` 的前提下补齐目标语义与 N≠S，
并把判据面 / 存量 map / spec / 公开面一次同步到位（避免「实现已改、spec/文档仍在说 N==S」的中间态）。
…

> 完整 Why 见 `.rddf/improvements/fabric-window-target-2026-12.md`

## What Changes

**In Scope**:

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

### 关键场景

- **GIVEN** N=3, S=2 的非恒等 + `kErr` map（`w[0]→1`、`w[1]→kErr`、`w[2]→0`）· **WHEN** `WindowTable::decode` 依次查询三窗地址与未命中地址 ·
  **THEN** 返回 `1` / `2`（=`S`，≠ `0xFFFF'FFFF`）/ `0` / `2`（手推断言，杀死「返回 i」「返回 kErr」「miss 返回 N」变异）。
- **GIVEN** 带 `kErr` 窗口的 fabric/core · **WHEN** 读或写访问 `kErr` 窗口 · **THEN** 互连自应答 `DecErr`，且所有从口 `req_valid = 0`（不挂死、不落任何从口）。
- **GIVEN** 两个窗口 target 不同但几何重叠（对齐且重叠）· **WHEN** 编译实例化 `WindowTable` · **THEN** 编译失败（`interconnect-window-overlap` 仍 fail-closed）。
- **GIVEN** 某窗口 target `>= S && != kErr`，其余条件全合法 · **WHEN** 编译 · **THEN** 编译失败且诊断含 `interconnect-window-target-invalid`。
- **GIVEN** 存量 26 文件 / 28 个 map（含 fabric 两几何）· **WHEN** 迁移为 `RoutedWindowDesc` 并显式补 `target = i` · **THEN** 全部编译且行为逐位不变（`test_interconnect_fabric` V6 判据全绿）。
- **GIVEN** 已签批未落地的状态 · **WHEN** 本 change 合并落地 · **THEN** 主 spec 两条 MODIFIED Requirement 归档后 7 个 Scenario 标题仍在、`N==S`/`N!=S` 旧义务与 `interconnect-window-n-ne-s` token 0 命中，主题文档/ADR-092 同步翻转。

**Out of Scope**:

- `include/interconnect/core/mem_mapped_core.h`（**零 diff** —— 错误档 = `S` 已覆盖）· `include/ch-cache/**` / `include/ch-dev/**` 几何 API（仅 `ch_cache_config.h` 2 处）
- `AxiLiteCrossbar` 消费端迁移（片 2，另 change）· 任何 legacy 物理移除（另 change）· PacketChannel / StreamLink 规范模型
- `ch-riscv-soc-mini` / `stream-bus-product-line` 的专属 `N==S` 约束 · `examples/**` 中 SoC 顶层（本稿不迁 SoC，只迁共用 `ChRiscvSocWinMap`）

## Capabilities

- **既有 capability 的可执行性提升**：`ch-cache` / `ch-dev` 几何窗口断言与 fabric 行为判据保持不变（无内容变更）。
- **新增 capability**：无独立新增（`RoutedWindowDesc` 属 `generic-interconnect-contract` 修订）。

## Impact

- **正面**：补齐路由窗口目标语义与 N≠S，fabric 可等价承接 `AxiLiteCrossbar` 窗口表；几何消费者与 `MemMappedCore` 零改动；跨 target 不重叠强不变式保持。
- **负面 / 风险**：公开中立头新增类型 + helper 泛型化（26 文件 / 28 map 源码级迁移）；`N==S` 负例 token 退役并 1 换 1 替换；`ch_cache_config.h` 两处同步；
  若漏迁某个 map ⇒ 编译期即红（缓解：清单 26/28 + 全量构建 + `ctest -LE perf`）。
- **不授权**：本稿不改 `MemMappedCore`、不迁 SoC 消费端、不做任何 legacy 物理移除。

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

## 用户可见变更

- **新增公开符号**（`include/interconnect/window_desc.h`）：`ch::interconnect::RoutedWindowDesc{base,size,target}`（非聚合三参 `constexpr` ctor）·
  `ch::interconnect::kErr = 0xFFFF'FFFFu` · `is_routed_window_map<Map>` · 泛型 `window_overlap` / `window_is_valid` / `window_fits` /
  `windows_non_overlapping`（保留 C 数组 + `std::array` 双重重载）。
- **契约变更**：`WindowTable<Map,S,ADDR_W>` 移除 `N==S`（token `interconnect-window-n-ne-s` 退役）；`Map::windows` 元素类型 MUST 为
  `RoutedWindowDesc`（`interconnect-window-desc-invalid`）；每窗 `target < S || target == kErr`（`interconnect-window-target-invalid`）；
  保留全表两两不重叠（跨 target 也判）；`decode` 将 `kErr`/未命中统一映射到既有错误档 `S`（`MemMappedCore` 零改动）。
- **迁移指引**：每个路由 map 元素改用 `RoutedWindowDesc{base,size,target}` 并显式补 `target = 原窗口下标 i`（identity ⇒ 行为逐位不变）；
  多窗同 target / `kErr` 窗显式声明；几何单窗口 `WindowDesc`（`ch-cache` / `ch-dev`）API 不变。
- **无其它行为变化**：`MemMappedCore` / `AxiLiteCrossbar` / `ch-riscv-soc-mini` / `stream-bus-product-line` 零改动；
  `FabricLite2x2Map` / `FabricFull4x4Map` 及 26 文件 / 28 map identity 迁移后行为逐位不变。

