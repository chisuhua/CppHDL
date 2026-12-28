---
id: decision-request-fabric-window-target-2026-12
日期: 2026-12-29
提出者: builder（build 会话 · 片 2 前置）
状态: **待裁决**（architect / 用户）
关联:
  - include/interconnect/window_desc.h（canonical 窗口描述符 / WindowTable）
  - include/interconnect/core/mem_mapped_core.h（L1 未映射 ⇒ DECERR 自应答）
  - include/axi4/interconnect_common.h（legacy AxiLiteMapWindow / kErr）
  - include/axi4/axi_lite_crossbar.h（被迁移的 legacy crossbar）
  - examples/riscv-soc/src/rv32i_soc_top.h（SocCrossbarMap · 8 窗口）
  - examples/riscv-full-soc/src/rv32i_full_soc_top.h（FullSocCrossbarMap · 8 窗口）
  - docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md（fabric 装配层 / D4）
  - .rddf/checks/public-api-surface.md（窗口重叠收窄项的迁移指引）
evidence: probe:include/interconnect/window_desc.h
---

# 决策请求单：fabric 的窗口描述符如何表达「目标 (kErr)」与「多窗口指同一从口」
（片 2 = `AxiLiteCrossbar` → `MemMappedFabric` 的前置裁决）

> **文档性质**：**决策前材料**（builder 起草 ⇒ 体征 / 选项 / 影响面 / 建议）。
> **提请对象**：architect（决策）+ 用户（若需修订已签批 ADR / 批准新 ADR）。
> **本文件不是 ADR、不是决策记录，也不授权任何实现改动。** 裁决前 builder 不开工片 2 的库层改动。

---

## 0. 一句话

片 2 要把 `riscv-soc` / `riscv-full-soc` 的 `AxiLiteCrossbar` 产品消费端迁到
`ch::interconnect::fabric::MemMappedFabric`；但 canonical 的 `WindowDesc` / `WindowTable`
**没有「窗口目标」概念**且**强制窗口数 N == 从口数 S** ⇒ **无法表达**两处 SoC 现有的
8 窗口 / `CLINT`·`DMA`→`kErr` 映射（`AxiLiteMapWindow{base,size,target}`）以及
「多窗口指同一从口」的既有契约。需裁决 canonical 形状。

---

## 1. 裁决问题（精确表述）

| # | 问题 | 说明 / 可选项（详见 §3） |
|---|---|---|
| **Q1** | 窗口的「目标」（slave 索引 或 `kErr`）如何表达？ | **A**：扩展共享的 `WindowDesc` 加 `target`（+ `kErr` 哨兵）；**B（建议）**：保留几何 `WindowDesc` 不动，新增带 `target` 的路由窗口类型（或用 `RoutedWindowDesc` / 并行 targets）；**C**：不改 canonical，维持 `N == S` 且**不建** `kErr` 窗口 |
| **Q2** | 是否允许窗口数 **N ≠ S**（多窗口→同一从口 / `kErr` 窗口）？ | A/B 允许；C 不允许（只保留 `N == S` + 窗口下标恒等从口） |
| **Q3** | **「窗口不重叠」强不变式**的口径是否维持「**全表两两不重叠（跨 target 也判）**」？ | 建议维持（与 `axi_windows_non_overlapping` 同义；否则重叠 + 不同 target 会重新引入「下标优先」的隐含优先级，违背 spec 的「互连层 MUST NOT 依赖窗口顺序即优先级」要求） |
| **Q4** | 若批准 Q1=A/B：是否同意把 `tests/compile_fail/interconnect_n_ne_s.cpp`（负例 token `interconnect-window-n-ne-s`）**替换**为「target 非法（`>= S && != kErr`）」负例 + 保留正例对照？ | 若是：`N != S` 从「编译期错误」改为「合法」；原负例语义消失，须补新的 fail-closed 负例 |
| **Q5**（附带） | `AxiLiteCrossbar` 在 ADR-094 §7 G5 的 4 符号与 ADR-101 D4 的继任者表中**均无记录**（全仓 ADR grep 0 命中）⇒ 片 2 迁其产品消费端属「采用新层」而非「legacy 退役」。是否在 ADR-101 D4 补一行登记其继任关系？（**本请求不要求物理移除 `AxiLiteCrossbar`**） | 补 / 不补 |

---

## 2. 事实（全部可取证 · 2026-12-29）

### 2.1 canonical 现状（缺口）

| # | 事实 | 证据 |
|---|---|---|
| F1 | `WindowDesc` 只有 `base` / `size` 两字段，**无目标字段**；文件头定义为「中立窗口描述符」 | `include/interconnect/window_desc.h:21-25` |
| F2 | `WindowTable<Map,S,ADDR_W>`：`N >= 1`；`static_assert(N == S, "interconnect-window-n-ne-s")`；`static_assert(windows_non_overlapping(Map::windows), "interconnect-window-overlap")` | `include/interconnect/window_desc.h:64-70` |
| F3 | `WindowTable::decode()` 返回**命中的窗口下标** i，未命中返回 N；**窗口下标即从口下标**（无独立 target 通道） | `include/interconnect/window_desc.h:81-92` |
| F4 | `MemMappedCore` 只把 `tgt == S` 判为未映射 ⇒ 自应答 DECERR；`tgt < S` 即路由到 slave[tgt]（读写两侧同形） | `include/interconnect/core/mem_mapped_core.h:111`（`mapped`）· `:195-199` / `:239`（读 DECERR）· `:321` / `:404-409` / `:476`（写侧） |

### 2.2 legacy crossbar 的语义（被迁移对象必须等价保留）

| # | 事实 | 证据 |
|---|---|---|
| F5 | `AxiLiteMapWindow{base, size, target}`：**每窗口带目标**（slave 索引或 `kErr`）；`kErr = 0xFFFF'FFFFu` | `include/axi4/interconnect_common.h:79-89` |
| F6 | `AxiLiteCrossbar`：固定 `kNumSlaves = 7`，`kNumWindows = size(Map::windows)` ⇒ **N（窗口数）与 S（从口数）解耦**；target 校验 `w.target == kErr || w.target < kNumSlaves`；全表两两不重叠 `static_assert` | `include/axi4/axi_lite_crossbar.h:57-63` · `:288-312` |
| F7 | `kErr` 窗口与「未命中任何窗口」**同一错误档**（`kErrRoute = kNumSlaves` 末档 / 互连自应答 DECERR），不挂死 | `include/axi4/axi_lite_crossbar.h:30` · `:328-341` · `include/axi4/interconnect_common.h:79-83` |
| F8 | **「同一从口的不连续区间可用两个不重叠窗口指向同一 target 表达」是既有契约明文** | `.rddf/checks/public-api-surface.md` 的「`AxiLiteMatrix2x2` 窗口表 … 同批 `AxiInterconnect4x4` / `AxiLiteCrossbar`」行（ADR-081 口径 A 的迁移指引） |

### 2.3 两处 SoC 消费端（片 2 的对象）

| # | 事实 | 证据 |
|---|---|---|
| F9 | `riscv-soc`：`SocCrossbarMap` **8 窗口** = 库层表 8 段；`kClint` / `kDma` → `kErr`，其余 6 段 → s0..s5；每段有 `static_assert` 钉「窗口 == 库层表」 | `examples/riscv-soc/src/rv32i_soc_top.h:47-66`（8 窗口表）及紧随其后的逐段 `static_assert` 块 |
| F10 | `riscv-full-soc`：`FullSocCrossbarMap` **8 窗口**；只有 `kDma` → s6（`AxiDmaLiteRegs`），其余 7 段 → `kErr`；同样逐段 `static_assert`（含 `windows[6].target == 6u`） | `examples/riscv-full-soc/src/rv32i_full_soc_top.h:60-78` |
| F11 | ⇒ 迁到 fabric 的缺口不是单点：① 两处 **N = 8** 而真实从口数更少（riscv-soc：s0..s5 = 6 个；full-soc：仅 s6 一个真实从口，s0..s5 显式 tie-off）；② 需要「窗口 → target」以表达 8 段里部分→`kErr`，以及 `SocCrossbarMap` 的 target 与窗口下标**不恒等**（`windows[2]→0`、`windows[7]→2`） | 由 F9/F10 直接推出（target 列）；fabric 侧受限见 F2/F3 |
| F12 | legacy crossbar 的 `awprot/arprot` 2-bit 透传；fabric Lite adapter 按 ADR-094 D1 **丢弃 prot**（slave 侧 tie 0）⇒ 片 2 是 ADR-101 §2.4.2 差异表第 1 行的落点（需做消费者迁移验证 / shim 或显式裁决） | `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md` §2.4.2 · `include/interconnect/proto/axi4_lite/axi4_lite_adapter.h` |

### 2.4 改动 canonical 会牵动的锚点（可点数）

| # | 事实 | 证据 |
|---|---|---|
| F13 | 负例 `test_interconnect_n_ne_s_compile_fail` 依赖 `WindowTable<OneMap,2>` 触发 token `interconnect-window-n-ne-s`；正例对照用 `WindowTable<GoodMap,2>` | `tests/compile_fail/interconnect_n_ne_s.cpp` · `tests/compile_fail/interconnect_positive_control.cpp` · `tests/CMakeLists.txt`（`-DTOKEN=interconnect-window-n-ne-s`） |
| F14 | 现存 fabric map 均为 2 字段 `WindowDesc` aggregate init：`FabricLite2x2Map`（2 窗口）、`FabricFull4x4Map`（4 窗口） | `include/interconnect/fabric/mem_mapped_fabric.h:32-43` |
| F15 | `ch-cache` 的窗口断言助手消费 `WindowDesc` 的**几何字段** `base`/`size`（`FabricMapT::windows[N]`） | `include/ch-cache/ch_cache_config.h:111-129`（`ch_cache_window_subset_of_fabric`） |
| F16 | `WindowDesc` 的**单窗口几何**消费者（无 target 语义）：`ch-dev` 的 `static constexpr WindowDesc window{WINDOW_BASE, WINDOW_SIZE}`；`ch-cache` 的 window 类型 / compile-fail fixture 同样用 2 字段 init | `include/ch-dev/ch_dev_common.h:107` · `tests/compile_fail/ch_cache_positive_control.cpp` · `tests/compile_fail/ch_cache_window_*.cpp` |
| F17 | `WindowTable` / `windows_non_overlapping` 的其它判据源：`tests/test_interconnect_scaffold.cpp`（`WindowTable<SparseMap,2>` 与 decode）· `scripts/verify_interconnect_window_guard.sh` · `tests/compile_fail/interconnect_window_overlap.cpp` | 同名文件 |
| F18 | `AxiLiteCrossbar` 在 ADR-094 §7 G5 与 ADR-101 D4 中**均无**记录（grep 0 命中） | `docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md` · `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md` |

---

## 3. 选项对比（≥3 行 · 逐条含理由）

| # | 选项 | 改动面 | 优点 | 代价 / 风险 | 改已签批决策？ |
|---|---|---|---|---|---|
| **A** | **扩展共享的 `WindowDesc` = `{base, size, target}`** + 中立 `kErr`；`WindowTable` 去 `N==S`、改断言 `target < S \|\| target == kErr`；`decode` 按 target 给路由档（`kErr` / 未命中 ⇒ 错误档 `S`）；保留全表两两不重叠 | `window_desc.h` + 现有 fabric maps + 所有 `WindowTable` 测试/负例 + `ch-cache`/`ch-dev` 的 2 字段 init 点（F15/F16） | 单一窗口类型；与 legacy `AxiLiteMapWindow` 1:1 同形（V6 等价判据可直接复用）；一次解决 `kErr` / N≠S / 多窗口同从口；不重叠不变式不减弱；若 `decode` 把 `kErr`/未命中都映射到 `S` ⇒ `MemMappedCore` 零改动 | **改公开中立头** + 强迫「纯几何窗口」消费者（`ch-cache` / `ch-dev`）也带上无意义的 `target`（需默认值或全量补字段——默认值会引入隐式语义）；F13–F17 全部要改 | ❌ 否（公开 API 形状变更 ⇒ 仍需 architect 裁决 + change） |
| **B（建议）** | **拆两类描述符**：保留 **几何 `WindowDesc{base,size}`**（`ch-cache` / `ch-dev` 等单窗口语义**零改动**）；新增**路由地图描述符**（例：`RoutedWindowDesc{base,size,target}`）用于 `WindowTable`；`window_is_valid` / `window_fits` / `windows_non_overlapping` 泛型化为 `template <typename W,...>`（与 legacy `axi_window_overlap` 写法同型）；`WindowTable` 要求 `Map::windows` 为该路由描述符；`decode` 同上（`kErr` ⇒ `S`） | `window_desc.h`（新增类型 + 泛型化）+ 2 个 fabric map + 3 个 `WindowTable` 负例/正例 + `test_interconnect_scaffold` + `ch_cache_window_subset_of_fabric` 的 `auto`/字段读取（F15） | 几何 / 路由两种语义**各自单一类型**（不把 `target` 强加给无路由语义的几何窗口）；N≠S / `kErr` / 多窗口同从口一次解决；全表两两不重叠不变式保持；`MemMappedCore` 可零改动（`decode` 输出错误档 = `S`） | 新增一个类型（描述符族两成员）；现有 fabric map 与 `WindowTable` 测试需改字段；`test_interconnect_n_ne_s_compile_fail` 语义消失需替换负例（同 Q4） | ❌ 否（但公开头增型 ⇒ change） |
| **C** | **不改 canonical**：维持 `N == S`、窗口下标恒等从口、**不建 `kErr` 窗口**；未映射地址本来就走 DECERR；两处 SoC 把窗口表**按真实从口缩减/重排**（mini 8→6，full 8→1） | 仅两处 SoC 顶层 + 期望/模块面/文档 | 零库层改动；零编译负例 / 锚点改动；两处 SoC 行为上 DECERR 仍成立 | **丢失**「显式 `kErr` 窗口」与「多窗口→同从口」既有契约（F8）⇒ 不是 `AxiLiteCrossbar` 的**等价**继任（只对当前两例成立，无法表达将来的 target/multi-window map）；两处顶层端口面/模块名/期望集要改（fabric S=6 / S=1 与 legacy 2×7 不同构）；`static_assert` 由 8 条缩为 6/1 条（护栏缩面） | ❌ 否（但「是否接受非等价 + 是否仍叫迁移」是裁决） |
| **D** | 保留 `WindowDesc` 且 `N == S`，用**额外错误从口**承担 `kErr`（每 `kErr` 窗口接一个错误应答从端） | 新错误从端 IP + 每 SoC 更多端口 | 不改 canonical 形状 | 与既有「不留死从口」口径相悖；增端口/模块数；未映射地址仍要 DECERR 自应答 ⇒ **两套错误通路**（双重判据） | ❌ 否 |

**建议 = 选项 B**：
1. 与 legacy `AxiLiteMapWindow` 语义 **1:1 对齐**（字段同形，V6 等价判据可原样迁移到新层），且**不发明第二套窗口语义**；
2. 几何窗口（`ch-cache` / `ch-dev` / 单窗口类型）不被强加无意义的 `target`（选项 A 的主要痛点，F16）；
3. 一次解决 `kErr` / `N≠S` / 多窗口同从口，并**保住最强不变式**「全表两两不重叠（跨 target 也判）」；
4. 若 `WindowTable::decode` 把 `kErr` 与未命中都映射到既有错误档 `S`，则 `MemMappedCore`（F4）**无需改动**，改动面收敛在 `window_desc.h` + 测试/Maps。
⚠️ 若选 **C**，请同时明示「接受 `AxiLiteCrossbar` 的 `kErr` 窗口与多窗口同从口能力不随 fabric 保留」，并裁决片 2 是否仍按「等价迁移」立项。

---

## 4. 若批准（后续动作与归属）

### 4.1 若 Q1 = A / B（建议的最小实施序列）
1. **canonical 头**：`include/interconnect/window_desc.h` —— 新增路由窗口描述符（B）或扩展 `WindowDesc`（A）；中立 `kErr` 常量落此头（建议值 `0xFFFF'FFFFu`，与 `axi4::kErr` 对齐 —— 请 architect 钉死）；`WindowTable` 断言改为 `N >= 1` + 每窗口 `target < S || target == kErr` + 仍全表两两不重叠；`decode` 返回 target（`kErr`/未命中 ⇒ `S`）。
2. **L1 core**：若 `decode` 映射到既有错误档 `S` ⇒ `MemMappedCore` 零改动；否则同步 `mapped` / err 判据。
3. **判据面**：替换 `tests/compile_fail/interconnect_n_ne_s.cpp`（token 同步改）为「target 非法（`>= S && != kErr`）」负例；`tests/compile_fail/interconnect_window_overlap.cpp` 与正例对照补 target 字段；`tests/test_interconnect_scaffold.cpp` 补 decode 新语义（`kErr` / N≠S / 多窗口同 target）；`tests/test_axi_window_overlap_guard.cpp` 与 `scripts/verify_interconnect_window_guard.sh` 的夹具同步（若受 shape 影响）。
4. **存量 map**：`FabricLite2x2Map` / `FabricFull4x4Map` 补 target（行为不变：窗口 i → 从口 i）。
5. **片 2 消费端**（另 change，待 ①② 裁决后开工）：`riscv-soc` / `riscv-full-soc` 的 `AxiLiteCrossbar` → `MemMappedFabric`；同步处理 `awsize/arsize` 显式输入、`prot` 3→2 slice 或按差异表记录、`AxiLiteMapWindow` → 新描述符的 target 搬运、顶层端口面 / `soc_product_face.h` / `examples-rtl-sim-targets.tsv` / `soc-rtl-expectations.md` / `examples/*/AGENTS.md`；**等价判据按 ADR-101 §2.4.1/§2.4.2**（公共可等价子集逐拍 + 非等价行事务级 scoreboard + 手推期望 + 判别变异）。

### 4.2 若 Q1 = C
- 先由 architect 明确「是否接受非等价」（§3 C 的代价）并写入 ADR-101 D4 或 dated addendum；builder 再按缩减窗口表 + 顶层端口面改动立项。

### 4.3 附带（Q5）
- 若补 ADR-101 D4 的 `AxiLiteCrossbar` 继任行，请在 ADR 的 D4 表 / 元数据落行；**物理移除 `AxiLiteCrossbar` 不在本请求范围**。

---

## 5. 后果 / 代价（裁决前中立评估）

- **正面**：canonical 窗口描述符补齐「目标」与 N≠S 后，`AxiLiteCrossbar` 的目标/错误窗口语义可被 fabric 等价承接；同一能力也可服务后续 SoC 窗口扩段（不连续区间 / 多窗口同从口）。
- **负面**：若选 A ⇒ 改共享 `WindowDesc` 并波及纯几何消费者（F16）；若选 B ⇒ 新增一个描述符类型且 `WindowTable` 侧要求使用它（现 fabric map + 3 个 compile-fail/正例 + scaffold 测试需改）；`kErr` 哨兵值域（`uint32_t`）与从口数 `S` 的关系要一次钉死（避免 `target >= S` 误分支）。
- **风险**：① 若选 C，新层与 legacy 的「多窗口同从口 / `kErr` 窗口」契约漂移，将来再遇需 target 的 SoC 被迫二次改造（缓解：A/B）；② `AxiLiteCrossbar` 不在 G5/D4 表（F18）⇒ 迁移缺 ADR 依据（缓解：Q5 补登记或明示「采用新层」）；③ `prot` 丢弃差异（F12）若消费者有依赖 ⇒ 需迁移验证或 shim（缓解：差异表 + scoreboard）。

---

## 6. Verification（前瞻可勾选 · 裁决通过后适用）

- [ ] **canonical 语义**：`WindowTable` 接受 N≠S 的合法 map（例：8 窗口 / 6 从口）；`target == kErr` 的窗口访问 ⇒ DECERR 自应答且**不落到任何从口**；未命中地址 ⇒ 同样 DECERR（同一错误档）。
- [ ] **多窗口同从口**：两个不重叠窗口 `target` 指向同一从口 ⇒ 两段地址都路由到该从口（与 legacy 定义一致）。
- [ ] **强不变式保留**：任意两窗口重叠（**即使 target 不同**）⇒ 编译期拒收（token `interconnect-window-overlap` 保留 + 正例对照）；非法 target（`>= S && != kErr`）⇒ 编译期拒收（替换 `interconnect-window-n-ne-s` 的新 token + 正例对照）。
- [ ] **存量消费者**：`FabricLite2x2Map` / `FabricFull4x4Map` 行为逐位不变（`test_interconnect_fabric` 的 V6 判据全绿）；`ch-cache` / `ch-dev` 的几何窗口断言编译与行为不变。
- [ ] **片 2 等价判据**：按 ADR-101 §2.4.1/§2.4.2 给出公共可等价子集逐拍 + 非等价行（`prot` 丢弃等）事务级 scoreboard + 手推期望 + 判别变异；`riscv-soc` / `riscv-full-soc` 行为判据与 RTL 期望同步。
- [ ] **护栏与锚点**：`verify_interconnect_window_guard.sh` · `verify_axi_window_overlap_guard.sh` · `verify_interconnect_protocol_isolation.sh` · `verify_interconnect_fabric_boundary.sh` · `verify_test_counts.sh` 全绿（计数锚点同步）。

---

## 7. 变更记录

| 日期 | 变更 | 依据 |
|---|---|---|
| 2026-12-29 | 创建（片 2 前置裁决：canonical 窗口目标 / N≠S / 不重叠不变式 / 编译负例替换） | builder 起草 · 事实取自 `window_desc.h` / `mem_mapped_core.h` / `axi_lite_crossbar.h` / `interconnect_common.h` / 两处 SoC 顶层 / ADR-081 迁移指引 / ADR-101 |
