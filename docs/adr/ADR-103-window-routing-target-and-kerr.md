# ADR-103 —— 通用互连窗口描述符的目标语义：`RoutedWindowDesc{base,size,target}` + `kErr` + `N ≠ S`

- **Status**: **Accepted**（2026-12-29 用户签批 · oracle 5 轮 → 第 5 轮 APPROVE · critic 第 1 轮 **APPROVE_WITH_CONDITIONS**（`mergeable: yes` · 0 BLOCKER · 1 SHOULD_FIX 已收编）· 审稿记录见审稿指针；§2.1–2.4 取代 ADR-092 D3 ⑧ `N==S` 一句自其实施 change 合并落地之日起生效）
- **Date**: 2026-12-29
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-092 D3 ⑧（**部分取代**：「`N==S` 守卫」一句 —— **已签批 2026-12-29；自实施 change 合并落地之日起生效**；
  落地前现行代码与主 spec 仍为 `N==S`，不得据本 ADR 提前实例化 `N≠S` map）· ADR-101 D4（fabric 的 MemMapped crossbar 形态）·
  ADR-094（AXI4 新层与 legacy 并行）· ADR-081（窗口重叠 guard 口径 A）· 主题文档 `docs/architecture/generic-interconnect-architecture.md`
- **关联 change**: `openspec/changes/fabric-window-target-2026-12/`（归档后路径 `openspec/changes/archive/2026-12-29-fabric-window-target-2026-12/`）· 片 2 消费端迁移 change `backlog: axilite-crossbar-fabric-migration-2026-12` 另见 ADR-101 §7
- **AC 映射**: V1→AC-1 · V2→AC-2 · V3→AC-3 · V4→AC-4 · V5→AC-5 · V6→AC-6（本 change `proposal.md` 的 Acceptance）；V7（回填动作本身）→ AC-7
- **审稿指针**: `.rddf/reviews/ADR-103-window-routing-target-and-kerr.md`
- **来源请求单**: `.rddf/checks/decision-request-fabric-window-target-2026-12.md`（builder 起草 · 2026-12-29）

---

## 1. 背景与问题

片 2 要把 `riscv-soc` / `riscv-full-soc` 的 `AxiLiteCrossbar` 产品消费端迁到
`ch::interconnect::fabric::MemMappedFabric`；但 canonical 的窗口描述符当前只有几何字段且强制窗口数等于从口数，
**无法表达**两处 SoC 已有的窗口语义：

| 事实 | 证据 |
|---|---|
| `WindowDesc` 只有 `base` / `size`，无「目标」字段 | `include/interconnect/window_desc.h:22-25` |
| `WindowTable<Map,S,ADDR_W>` 强制 `N == S`（`interconnect-window-n-ne-s`）；两两不重叠 `interconnect-window-overlap` | `include/interconnect/window_desc.h:64-70` |
| `decode()` 返回命中的窗口下标 i，未命中返回 N ⇒ **窗口下标即从口下标**（无 target 通道） | `include/interconnect/window_desc.h:81-92` |
| `MemMappedCore` 把 `tgt == S` 判为未映射 ⇒ 自应答 DECERR；`tgt < S` 路由到 slave[tgt] | `include/interconnect/core/mem_mapped_core.h:111,195-199,239,321,404-409,476` |
| legacy crossbar：`AxiLiteMapWindow{base,size,target}`，target = slave 索引或 `kErr`（`0xFFFF'FFFFu`）；`kNumSlaves=7` 而 `kNumWindows=size(Map::windows)` ⇒ **N 与 S 解耦**；`kErr` 窗口与未命中同一错误档 | `include/axi4/interconnect_common.h:79-89` · `include/axi4/axi_lite_crossbar.h:57-63,288-312,328-341` |
| 「同一从口的不连续区间可用两个不重叠窗口指向同一 target 表达」是既有契约明文（ADR-081 迁移指引） | `.rddf/checks/public-api-surface.md` 的窗口重叠收窄项行 |
| `riscv-soc`：`SocCrossbarMap` **8 窗口**，`kClint`/`kDma` → `kErr`，其余 6 段 → s0..s5；窗口下标与 target **不恒等**（`windows[2]→0`、`windows[7]→2`） | `examples/riscv-soc/src/rv32i_soc_top.h:47-66` 及逐段 `static_assert` |
| `riscv-full-soc`：`FullSocCrossbarMap` **8 窗口**，仅 `kDma` → s6，其余 7 段 → `kErr` | `examples/riscv-full-soc/src/rv32i_full_soc_top.h:60-78` |
| 存量几何消费者：`ch-cache` / `ch-dev` 以 `WindowDesc` 表达**单窗口区间**（无 target 语义） | `include/ch-cache/ch_cache_config.h:106-129` · `include/ch-dev/ch_dev_common.h:107` |
| 现存路由 map（审计口径：`static constexpr ... WindowDesc windows[`，剔除 `compile_fail/` 与注释）= **26 文件 / 28 个 map**（明细见 §2.3） | 2026-12-29 grep 实测 |
| 主 spec 现行要求含 `窗口不重叠 + N==S`（取代「`N==S`」须随 change 做 spec delta） | `openspec/specs/generic-interconnect-contract/spec.md:44-48` |
| `AxiLiteCrossbar` 不在 ADR-094 §7 G5（4 符号）与 ADR-101 D4 继任者表（详见 ADR-101 的 2026-12-29 dated addendum） | `docs/adr/ADR-094-*.md` · `docs/adr/ADR-101-*.md` |

**缺口**：① 没有「窗口 → target（slave / `kErr`）」表达；② `N == S` 强迫窗口数等于从口数；
③ 需保留「全表两两不重叠（跨 target 也判）」强不变式；④ 不能破坏几何窗口（`ch-cache` / `ch-dev`）的既有类型语义。

---

## 2. 决策

### 2.1 **D1** —— 描述符职责分离：几何 `WindowDesc` 不动；新增非聚合路由描述符 `RoutedWindowDesc`

- **保留** `WindowDesc{base, size}` = **纯几何窗口**（及其 `window_is_valid` / `window_fits` 校验）。**不新增 `target` 字段**；
  `ch-cache` / `ch-dev` 等单窗口几何消费者**零改动**。
- **新增**（同头 `include/interconnect/window_desc.h` · namespace `ch::interconnect`；该头需显式 `#include <type_traits>`——
  现头仅 `<array>`/`<cstdint>`，而新增谓词用 `std::is_same_v` / `std::remove_cvref_t` / `std::is_aggregate_v` / `std::is_constructible_v`）：
  - `RoutedWindowDesc`：字段与 `AxiLiteMapWindow` 同形（`base` / `size` / `target`），但**非聚合**——只提供三参 `constexpr` 构造函数，
    **不提供两参构造 / 不给 `target` 默认实参**：

    ```cpp
    struct RoutedWindowDesc {
        uint64_t base;
        uint64_t size;
        uint32_t target;
        constexpr RoutedWindowDesc(uint64_t b, uint64_t s, uint32_t t)
            : base(b), size(s), target(t) {}
    };
    ```

    ⇒ 禁止 `RoutedWindowDesc{base, size}`（C++ 聚合值初始化会把 target 静默补 0 ⇒ 静默路由到从口 0）；V2 以
    `static_assert(!std::is_aggregate_v<RoutedWindowDesc>)` + `static_assert(!std::is_constructible_v<RoutedWindowDesc, uint64_t, uint64_t>)`
    在正例对照中锁定（不新增 ctest target）。
  - `inline constexpr uint32_t kErr = 0xFFFF'FFFFu;`（与 `axi4::kErr` 同值同义：窗口目标哨兵 ⇒ 互连自应答 DECERR、不落任何从口）；
  - `target` 合法值 = `[0, S)` 的 slave 索引 **或** `kErr`；**必须显式声明**（不设默认 target）。
- **helper 泛型化（单一实现，不写两份判据）**：
  - `window_overlap` 接受两个（同型或异型）含 `base`/`size` 字段的类型 `A`/`B`；
  - `window_is_valid` / `window_fits` 接受任意含 `base`/`size` 的类型 `W`；
  - `windows_non_overlapping` **保留现有两个重载形态**——`const W (&windows)[N]` **与** `const std::array<W, N>&`——两者都泛型 `W`
    （现状 `include/interconnect/window_desc.h:43-61` 的双形态是公开 API，**不得**删掉 `std::array` 重载）；
  - 与 legacy `axi4::axi_windows_non_overlapping` 逐条同构，共享一致性夹具双跑（含新增的 `RoutedWindowDesc` ↔ `AxiLiteMapWindow` 向量组）。

### 2.2 **D2** —— `WindowTable<Map,S,ADDR_W>`：`N ≠ S` 合法化 + target 校验 + 错误档 = `S`（`MemMappedCore` 零改动）

- **Map 契约**：`Map::windows[N]` 元素类型 MUST 为 `RoutedWindowDesc` ⇒ 抽出 `constexpr` 类型谓词（例 `is_routed_window_map<Map>`）
  + 类作用域 `static_assert`（token `interconnect-window-desc-invalid`）；正例对照 `interconnect_positive_control.cpp` 写
  `static_assert(is_routed_window_map<RoutedMap>)` **与** `static_assert(!is_routed_window_map<LegacyWindowDescMap>)`（双向判别力，
  不新增 ctest target）；`N >= 1`（保留 `interconnect-window-empty`）。
- **移除 `N == S` 强断言**（token `interconnect-window-n-ne-s` 退役）：`N` 与 `S` 解耦 ⇒ 允许 **N > S**（多窗口指同一从口 · 含 `kErr` 窗口）
  与 **N < S**（有从口无窗口）。
- **保留 / 新增编译期判据**：
  1. 每窗口 `window_is_valid` 且 `window_fits(ADDR_W)`（`interconnect-window-single-guard`，类作用域 assert 保留）；
  2. **新增** 每窗口 `target < S || target == kErr`（token `interconnect-window-target-invalid`，fail-closed）；
  3. **保留** 全表两两不重叠 `windows_non_overlapping(Map::windows)`（token `interconnect-window-overlap`）——**跨 target 也判**，
     不因 target 不同而放宽（否则重新引入「下标优先」的隐含优先级，违背 ADR-092 的「互连层 MUST NOT 依赖窗口顺序即优先级」）。
- **`decode(addr)` 路由档契约**：命中窗口 i ⇒ `windows[i].target < S ? target : S`（`kErr` ⇒ 错误档 `S`）；未命中 ⇒ `S`。
  ⇒「`kErr` 窗口」与「未命中地址」落在**同一既有错误档 `S`** ⇒ `MemMappedCore` 的既有判据（`tgt != S` 为 mapped、`== S` 自应答 DECERR）
  **无需改动**。⚠️ **`decode` MUST 把 `kErr` 映射为 `S`，不得直接返回 `0xFFFF'FFFFu`**：后者会让 `mapped=1` 但 `tgt != j (j<S)` ⇒ 无 slave 被选中且不发错误应答 ⇒ **静默挂死**（V1 以运行期行为判据直接断言精确等于 `S`）。
- **编译负例面（1 换 1，`CTEST_TOTAL` 不变）**：
  - `tests/compile_fail/interconnect_n_ne_s.cpp` **删除**；新建 `tests/compile_fail/interconnect_window_target_invalid.cpp`
    （非法 target `>= S && != kErr` + **其余条件全合法且相互隔离**（合法且两两不重叠几何），编译失败 + token `interconnect-window-target-invalid`），
    ctest 名同步改为 `test_interconnect_window_target_invalid_compile_fail`；CMake 同步点共 4 处（`tests/CMakeLists.txt` 的
    `NAME` / `SRC` / `TOKEN` / `set_tests_properties` 名）；
  - 改写 `tests/compile_fail/interconnect_window_overlap.cpp` 用**两个不同的合法 target** + **对齐且重叠**的几何
    （现状 `:6` 的 `base=0x1000,size=0x2000` 未按 size 对齐，会同时触发 `single-guard` ⇒ 须修）；
  - `interconnect-window-empty` / `interconnect-window-single-guard` **不新增 ctest target**（保留类作用域 `static_assert`，由实施评审 + 既有 guard 核对）；
  - 正例对照 `tests/compile_fail/interconnect_positive_control.cpp` 覆盖 N≠S · `kErr` 窗口 · 多窗口同 target 合法 · 非聚合/禁两参 init 断言 ·
    `is_routed_window_map` 双向断言。

### 2.3 **D3** —— 存量 map / 判据面 / spec / 公开面同批同步（本决策的落地范围）

**路由 map 全量迁移规则**：下列 **26 文件 / 28 个 map** 的 `WindowDesc windows[N]` 全部改为 `RoutedWindowDesc windows[N]`，
`target` **显式填原窗口下标 i**（identity ⇒ 行为逐位不变）：

| 组 | 文件 · map |
|---|---|
| fabric（2 map） | `include/interconnect/fabric/mem_mapped_fabric.h`：`FabricLite2x2Map`（0,1）· `FabricFull4x4Map`（0..3） |
| V6 partial | `tests/test_interconnect_fabric.cpp`：`FabricLitePartialMap`（0,1） |
| SoC core | `examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h`：`ChRiscvSocWinMap`（0,1,2 · 保持 N=S=3） |
| 9 个协议示例（9 map · 各 1 窗口，target 0） | `examples/interconnect/{ahb_lite,apb,avalon_mm,axi4_full,axi4_lite,tilelink_uh,tilelink_ul,wishbone_classic,wishbone_pipelined}/*_example_top.h`：`{AhbLite,Apb,AvalonMm,Axi4Full,Axi4Lite,TileLinkUh,TileLinkUl,WishboneClassic,WishbonePipelined}WinMap` |
| 库级测试（14 文件 / 15 map） | `tests/test_ch_dev.cpp` `RamMap`；`tests/test_interconnect_core.cpp` `MapOne`/`MapTwo`；`tests/test_interconnect_dual.cpp` `DualMapOne`；`tests/test_interconnect_scaffold.cpp` `SparseMap`；`tests/test_interconnect_{ahb_lite,apb,avalon_mm,axi4_full,axi4_lite,mem_mapped,tilelink_uh,tilelink_ul,wishbone_classic,wishbone_pipelined}.cpp` 各 `MapOne` |

- **compile-fail / 夹具**：`tests/compile_fail/ch_cache_positive_control.cpp` 的 2 个几何 `WindowDesc` 夹具**保留**（证明几何 map 仍可用于子集断言）；
  `interconnect_positive_control.cpp` 与 `interconnect_window_overlap.cpp` 改为 `RoutedWindowDesc`（补 target）。
- **`ch-cache` / `ch-dev`**：几何 `WindowDesc` API 不变；`include/ch-cache/ch_cache_config.h` 两处同步：
  `:123` 的 `const WindowDesc fw = FabricMapT::windows[i];` 改为 `const auto &fw`（同时兼容 `WindowDesc` 与 `RoutedWindowDesc`）；
  `:115` 的契约注释（「`FabricMapT` MUST 提供 `static constexpr WindowDesc windows[N];`（与 `interconnect::WindowTable` 的约定同形）」）
  同批泛化（改为 `RoutedWindowDesc` 或「提供 `windows[N]` 且元素含 `base`/`size`」），否则会与本 ADR 落地同批变假（critic SF-1）。
- **判别性测试落点（必须补，不可恒绿）**：
  - `tests/test_interconnect_scaffold.cpp` 除把 `SparseMap` 改 identity 外，**新增非恒等 + `kErr` map**（N=3, S=2：
    `windows[0].target=1` · `windows[1].target=kErr` · `windows[2].target=0`）并手推断言：命中窗 0 ⇒ `1`（≠ 下标 0）·
    命中窗 1 ⇒ `2`（`==S`，≠ `0xFFFFFFFF`）· 命中窗 2 ⇒ `0` · 未命中 ⇒ `2`（杀死「返回 i」「返回 kErr」两类变异）；
  - 在 `tests/test_interconnect_fabric.cpp`（双后端 target）加**带 `kErr` 窗口的 MemMappedCore/Fabric 运行期行为用例**
    （用 `DUAL_BACKEND_TEST_PAIR`）：读、写访问 `kErr` 窗口 ⇒ 收到 `DecErr` 且所有从口 `req_valid=0`（同时防挂死）；
    新增 macro 调用 ⇒ `DUAL_BACKEND_PARITY_PAIRS` 同步增量（Δ = 新增对数）；
  - `scripts/verify_interconnect_window_guard.sh` 增一组 **`RoutedWindowDesc` ↔ `AxiLiteMapWindow`** 共享一致性向量（现有向量为 `WindowDesc` ↔ `AxiAddrWindow`）。
- **spec delta（实施 change 必带）**：`openspec/specs/generic-interconnect-contract/spec.md` 的 `## MODIFIED Requirements` **两条**
  （均按 `openspec-specs-guide.md:92` 完整重述、标题逐字一致、保留各条全部 Scenario；delta 正文不写 change 名，守 `verify_openspec_delta.sh` R1）：
  1. `### Requirement: 三族规范 profile 与多拍 framing 不变量 MUST 被定义并保持`（`:38-65`）：仅把 `:47` 的「窗口不重叠 + `N==S`」子句替换为
     「几何 `WindowDesc` 保留纯区间；路由表 `RoutedWindowDesc{base,size,target}` + `kErr` + N≠S + target 合法 + 全表不重叠 +
     `decode` 将 `kErr`/未命中映射到错误档 `S`」；**完整保留全部 3 个 Scenario**（`:50-54` / `:56-60` / `:62-65`）；
  2. `### Requirement: 规范字段编码、适配器契约与能力不足 MUST 编译期 fail-closed`（`:67-109`）：其 Scenario `能力不足的配置编译失败`（`:86-91`）
     的 `:88` 负例枚举中把 `` `N!=S` `` 替换为「非法路由窗口 target」（由新负例 `interconnect_window_target_invalid` /
     token `interconnect-window-target-invalid` 承接；`:91`「对应正例 TU MUST 编译通过」由扩写后的 `interconnect_positive_control.cpp` 满足）；
     **完整保留全部 4 个 Scenario**（`:86` / `:93` / `:99` / `:104`）；
  - 验收：`scripts/verify_openspec_delta.sh` 绿 **且**归档后人工/grep 复核：两条 Requirement 共 **7 个** Scenario 标题仍在主 spec；
    `generic-interconnect-contract/spec.md` 内 `N==S` / `N!=S` 旧窗口义务与 `interconnect-window-n-ne-s` token 均 0 命中；
  - **不动** `openspec/specs/ch-riscv-soc-mini/spec.md`（产品专属 N=S=3 仍满足）与 `openspec/specs/stream-bus-product-line/spec.md`（stream 引擎专属 N==S）。
- **公开面 / 文档同步**：`.rddf/checks/public-api-surface.md` 的「新增公开符号」节登记 `ch::interconnect::RoutedWindowDesc`、
  `ch::interconnect::kErr` 及新重载；契约变更节登记 `WindowTable` map 类型变更与「显式补 `target = i`」迁移指引；
  `docs/CHANGELOG.md` 条目；归档 proposal 带 `## 用户可见变更`；`include/interconnect/AGENTS.md` 窗口条款；
  主题文档 §6 与 ADR-092 D3 ⑧ —— **签批/落地前**为「现行 `N==S` + Draft 目标态预告」，**实施 change 合并落地同批**：
  ① 删主题文档 `:98-101` 预告块并把 `:97` 正文 `窗口不重叠 + N==S` 替换为新路由窗口子句；
  ② 删 `ADR-092:142-146` dated 注记并把 `:141` ⑧ 里的 `N==S` 子句替换为 `RoutedWindowDesc` + `kErr` + `N≠S`（保留「窗口两两不重叠」）；
  ③ 与主 spec delta 同批归档。

### 2.4 **D4** —— 范围边界（非目标）

- 不改 `AxiLiteCrossbar` 自身（legacy 保留；其继任者登记见 ADR-101 的 2026-12-29 dated addendum）；
  **不授权任何 legacy 物理移除**；片 2 的 `AxiLiteCrossbar` 消费端迁移是**独立 change**，按 ADR-101 §2.4.1/§2.4.2 的等价判据立项。
- 不改 `MemMappedCore` 行为（见 D2 的错误档映射）；不改 PacketChannel / StreamLink 的规范模型；
  窗口排序不构成优先级语义（地址唯一命中由「target + 全表不重叠」共同保证）。
- 不改 `ch-cache` / `ch-dev` 的**单窗口几何** API（`WindowDesc` 路径）；不改 `ch-riscv-soc-mini` 的 N=S=3 产品约束。

---

## 3. 选项对比表

| 决策点 | 选项 | 结论 | 理由 |
|---|---|---|---|
| 描述符形态 | **A 扩展共享 `WindowDesc` 加 `target`** | ❌ 拒 | 强迫无路由语义的几何消费者（`ch-cache` / `ch-dev` / 单窗口类型）携带 target（需默认值 ⇒ 隐式路由语义）；波及全部两字段 compile-fail 夹具 |
| 描述符形态 | **B 几何 `WindowDesc` 不动 + 新增路由 `RoutedWindowDesc`（本 ADR D1）** | ✅ 采纳 | 两种语义各自单一类型；几何消费者零改动；字段与 legacy `AxiLiteMapWindow` 同形（等价判据可复用）；helper 泛型化保持单一判据 |
| 描述符形态 | **C 不改 canonical，维持 `N==S` 且不建 `kErr` 窗口** | ❌ 拒 | 丢失「显式 `kErr` 窗口」与「多窗口→同一从口」既有契约（ADR-081 迁移指引）⇒ 非等价继任；两处 SoC 顶层端口面/模块面被迫改形 |
| 描述符形态 | **D 保留 `N==S`，用额外错误从口承担 `kErr`** | ❌ 拒 | 与「不留死从口」相悖；未映射地址仍需 DECERR 自应答 ⇒ 两套错误通路（双重判据）；增端口/模块数 |
| `RoutedWindowDesc` 初始化 | **A 纯聚合体（省略 target 默认 0）** | ❌ 拒 | C++ 聚合值初始化会把漏写的 target 静默补 0 ⇒ 静默路由到从口 0（比「默认 = 下标」更差），且 `target < S` 断言照过 |
| `RoutedWindowDesc` 初始化 | **B 三参 `constexpr` ctor（非聚合，禁两参/默认实参）（本 ADR D1）** | ✅ 采纳 | 编译期锁死「必须显式 target」；V2 以 `!is_aggregate` + `!is_constructible(2 参)` 断言验证 |
| 窗口目标 | **A 沿用「窗口下标 == 从口下标」** | ❌ 拒 | 两处 SoC 的 target 与窗口下标不恒等（`windows[2]→0`、`windows[7]→2`）；无法表达 `kErr` 与多窗口同从口 |
| 窗口目标 | **B 显式 `target` 字段（slave 索引 或 `kErr`）+ 无默认值（本 ADR D1/D2）** | ✅ 采纳 | 可编译期校验（`target < S \|\| kErr`）；无隐式下标语义；与 legacy 语义一致 |
| 错误档映射 | **A `decode` 把 `kErr`/未命中映射到既有错误档 `S`** | ✅ 采纳 | `MemMappedCore` 的 `tgt == S` 错误判据**零改动**；核内仍是两个路由档（slave / 错误） |
| 错误档映射 | **B 新增独立路由档编码并改 L1** | ❌ 拒 | 无收益（错误行为同义），却要改 `MemMappedCore` 读写两侧并扩大回归面 |
| N 与 S | **A 保留 `N==S`** | ❌ 拒 | 无法表达 8 窗口映射到 6/1 个真实从口 + `kErr` 窗口 |
| N 与 S | **B 解耦 `N` 与 `S` + 保留全表两两不重叠（本 ADR D2）** | ✅ 采纳 | 直接匹配两处 SoC；不重叠是最强不变式（跨 target 也判）；以 `target < S \|\| kErr` 新守卫补位 |

---

## 4. 后果 / 代价

**正面**：
- 窗口目标 / `kErr` / `N≠S` / 多窗口→同一从口一次补齐；fabric 可等价承接 `AxiLiteCrossbar` 的窗口语义；
- 几何窗口消费者（`ch-cache` / `ch-dev`）零改动；`MemMappedCore` 零改动（错误档 = `S`）；
- 「全表两两不重叠（跨 target 也判）」强不变式**保持**；重叠仍编译期 fail-closed；
- `RoutedWindowDesc` 与 legacy `AxiLiteMapWindow` 字段同形，等价判据与手推期望可直接迁移。

**负面 / 代价**：
- 公开中立头 `include/interconnect/window_desc.h` 新增类型 + helper 泛型化（源码级影响：**26 文件 / 28 个路由 map** 须改 `RoutedWindowDesc` 并显式补 `target = i`）；
- `N == S` 编译负例（`interconnect-window-n-ne-s`）退役并替换为 target 非法负例（1 换 1）；正例对照需覆盖非聚合/禁两参 init；
- `ch_cache_config.h:123` 一行类型泛化；`generic-interconnect-contract` spec delta + 公开面/CHANGELOG 登记。

**风险与缓解**：
1. 漏写 target 静默路由到 s0 ⇒ 三参 ctor（非聚合）+ 无默认实参 + V2 编译期断言；
2. `decode` 误返回 `kErr` 哨兵导致挂死 ⇒ D2 明文要求返回 `S` + V1 运行期行为判据（含全从口 `req_valid=0`）；
3. 重叠 + 不同 target 被误放宽 ⇒ 保留跨 target 全表不重叠（V2 负例：不同 target 重叠仍编译拒收）；
4. 漏迁存量 map ⇒ §2.3 全量清单（26 文件 / 28 map）+ V4 全目标编译/行为回归；
5. 误以为 `N≠S` 放宽了其它不变量 ⇒ 仅 `N==S` 一句被取代；两两不重叠 / 空表 / 单窗口合法性 / `std::array` 重载全部保留。

**回滚路径**：撤销 `RoutedWindowDesc` / `kErr` 与泛型化，恢复 `N==S` 与旧 compile-fail token；
落地后的回滚 change MUST 同批 revert `generic-interconnect-contract` 的两条 spec delta 与主题文档/ADR-092 的上述翻转；
`MemMappedCore` 与几何 `WindowDesc` 消费者无需回滚（本决策未改它们）。

---

## 5. Verification（前瞻可勾选验收判据）

> **AC 映射**：V1→AC-1 · V2→AC-2 · V3→AC-3 · V4→AC-4 · V5→AC-5 · V6→AC-6（change `fabric-window-target-2026-12` 的 Acceptance；已回填）。

- [ ] **V1 路由语义（含运行期判别）**：`WindowTable` 接受 N≠S 的合法 map；`scaffold`（target `test_interconnect_scaffold`）非恒等 + `kErr` map 手推断言
  （命中窗 0⇒`1`、命中窗 1(`kErr`)⇒`2`=`S`、命中窗 2⇒`0`、未命中⇒`2`）全绿；带 `kErr` 窗口的 MemMappedCore/Fabric 行为用例：
  读、写均 `DecErr` 且全从口 `req_valid=0`；多窗口同 target 两段地址均路由到该从口。
- [ ] **V2 强不变式与 fail-closed**：任意两窗口重叠（**即使 target 不同**）⇒ 编译期拒收（`interconnect-window-overlap` + 正例对照）；
  非法 target（`>= S && != kErr`）⇒ 编译期拒收（`interconnect-window-target-invalid` + 正例对照）；
  `RoutedWindowDesc` 非聚合 / 禁两参 init 由正例对照 `static_assert(!is_aggregate_v<...>)` + `!is_constructible_v<..., uint64_t, uint64_t>` 锁定；
  `Map::windows` 元素类型守卫（`interconnect-window-desc-invalid`）在位；`N == 0` 与单窗口合法性保留类作用域 `static_assert`
  （不新增 ctest target；由实施评审 + 既有 guard 核对）。
- [ ] **V3 多窗口同从口 & 与 legacy 一致**：共享夹具新增 `RoutedWindowDesc` ↔ `AxiLiteMapWindow` 向量组双跑（与现有
  `WindowDesc` ↔ `AxiAddrWindow` 组同绿）；`window_overlap` 同/异型可用、两个 `windows_non_overlapping` 重载（C 数组 + `std::array`）保留；
  片 2 迁移按 ADR-101 §2.4.1/§2.4.2 给出等价判据（公共可等价子集逐拍 + 非等价行事务级 scoreboard + 手推期望 + 判别变异）。
- [ ] **V4 存量消费者零回归**：§2.3 清单中 **26 文件 / 28 个 map** 全迁 `RoutedWindowDesc`（identity target）并编译（全量构建 + `ctest -LE perf` 兜底）；
  `FabricLite2x2Map`/`FabricFull4x4Map` 行为逐位不变（`test_interconnect_fabric` V6 判据全绿）；
  `include/ch-cache/**` 与 `include/ch-dev/**` 几何 `WindowDesc` API 不变（仅 `ch_cache_config.h:123` 改 `const auto &fw`、`:115` 契约注释同批泛化），
  `test_ch_cache` / `test_ch_dev` 目标全绿；`MemMappedCore` diff 为空。
- [ ] **V5 判据面同步**：`interconnect_n_ne_s.cpp` 已删、`interconnect_window_target_invalid.cpp` 与 ctest 名/token 已换（1 换 1，`CTEST_TOTAL` 不变）；
  `interconnect_positive_control.cpp` / `interconnect_window_overlap.cpp` 已改 `RoutedWindowDesc`；`test_interconnect_scaffold.cpp` 已加非恒等+kErr 用例；
  `test_interconnect_fabric.cpp` 已加 `kErr` 窗口双后端运行期用例（`DUAL_BACKEND_TEST_PAIR`；`DUAL_BACKEND_PARITY_PAIRS` 锚点同批 +N，
  `verify_dual_backend_parity.sh` 绿）；`verify_interconnect_window_guard.sh` 已扩向量组。
- [ ] **V6 spec / 公开面 / 文档 / 护栏**：`generic-interconnect-contract/spec.md` 已按 D3 做**两条** MODIFIED delta（完整重述保留共 **7 个** Scenario，
  不动 `ch-riscv-soc-mini` / `stream-bus-product-line` 的专属 `N==S`），`verify_openspec_delta.sh` 绿且归档后 7 个 Scenario 标题仍在、
  `N==S`/`N!=S` 旧窗口义务与 `interconnect-window-n-ne-s` token 0 命中；
  `public-api-surface.md` 新增公开符号 + 契约变更登记；`docs/CHANGELOG.md` 条目；
  `include/interconnect/AGENTS.md`；主题文档 §6 与 ADR-092 D3 ⑧ 已按 D3 的三步**同批翻转**（预告块/dated 注记已删，正文 `:97` 与 ADR-092 `:141` 的
  `N==S` 子句已替换为 `RoutedWindowDesc` + `kErr` + `N≠S`）；`verify_docs_links.sh` · `verify_interconnect_window_guard.sh` ·
  `verify_interconnect_protocol_isolation.sh` · `verify_interconnect_fabric_boundary.sh` · `verify_dual_backend_parity.sh` ·
  `verify_test_counts.sh` 全绿（含各自 `--self-test` 相关档）。

---

## 6. 变更记录

| 日期 | 变更 | 依据 |
|---|---|---|
| 2026-12-29 | 起草（Draft）：窗口描述符拆分（几何 `WindowDesc` / 路由 `RoutedWindowDesc`）+ `kErr` + `N≠S` + 全表不重叠不变式 | `.rddf/checks/decision-request-fabric-window-target-2026-12.md` · ADR-092 D3 ⑧ · ADR-101 D4 · ADR-081 迁移指引 |
| 2026-12-29 | oracle 第 1 轮 REJECT 后修订：三参 constexpr ctor 锁显式 target · 补全 26 文件/28 map 清单 · `generic-interconnect-contract` spec delta · 判别性 decode/kErr 运行期判据 · 公开面登记 | `.rddf/reviews/ADR-103-window-routing-target-and-kerr.md` |
| 2026-12-29 | oracle 第 2 轮（F1–F4）修订：生效时点统一为「签批且实施 change 落地」（V6/主题文档落地时翻转）· MODIFIED 完整重述保留全部 3 Scenario · kErr 用例钉到 `test_interconnect_fabric.cpp` 双后端 + `DUAL_BACKEND_PARITY_PAIRS` 锚点 · 类型谓词双向断言 / `<type_traits>` 包含 / 负例隔离几何 | `.rddf/reviews/ADR-103-window-routing-target-and-kerr.md` |
| 2026-12-29 | oracle 第 3 轮（N1–N5）修订：spec delta 扩为**两条** MODIFIED Requirement（7 个 Scenario；`N!=S` 编译拒收 Scenario 换为「非法路由窗口 target」）· 落地翻转写实两处正文句（主题文档 `:97` / ADR-092 `:141`）· 回滚补 revert spec delta · V1/V4 点名 target 与全量 `ctest -LE perf` | `.rddf/reviews/ADR-103-window-routing-target-and-kerr.md` |
| 2026-12-29 | oracle 第 4/5 轮闭合后 critic 第 1 轮 `APPROVE_WITH_CONDITIONS`（0 BLOCKER · 1 SHOULD_FIX · 2 NIT）⇒ 同批收编：D3/V4 补 `ch_cache_config.h:115` 契约注释泛化（SF-1）· 头部注明关联 change 与片 2 迁移 change 非同一 · 审稿记录落盘 | `.rddf/reviews/ADR-103-window-routing-target-and-kerr.md` |
| 2026-12-29 | **用户签批 → Status: Accepted**（三份 Draft 同批：ADR-103 · ADR-094 §8 · ADR-101 §7）；生效条件不变（本 ADR 对 `N==S` 的取代自实施 change 合并落地生效） | `.rddf/reviews/ADR-103-window-routing-target-and-kerr.md` |
