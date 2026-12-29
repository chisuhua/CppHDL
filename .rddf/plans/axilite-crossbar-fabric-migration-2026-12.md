# axilite-crossbar-fabric-migration-2026-12 Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.
>
> 权威引用：架构 = `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md` §2.4.1 / §2.4.2 / §7（Accepted 2026-12-29）·
> 前置 = ADR-103（`RoutedWindowDesc` / `kErr` / N≠S · 已归档落地）· 范围与 AC = `.rddf/improvements/axilite-crossbar-fabric-migration-2026-12.md`（A1–A7）+
> `openspec/changes/axilite-crossbar-fabric-migration-2026-12/proposal.md` ·
> 实现设计 = `openspec/changes/axilite-crossbar-fabric-migration-2026-12/design.md`。
> **不授权**：`AxiLiteCrossbar` 物理移除 / 弃用登记 · `include/axi4/**` 改动 · `include/interconnect/fabric/**` 改动 · 新增 wrapper / 薄壳组件。

**Goal:** 把 `riscv-soc` / `riscv-full-soc` 两处 SoC 顶层的 `AxiLiteCrossbar` 消费端迁到通用互连装配层 `MemMappedFabric`（mini 2×6 · full 2×7），窗口表迁 `RoutedWindowDesc`（保 8 窗口 + `kErr` 语义），并用 legacy-vs-fabric 逐拍差分 + 手推期望 + 判别变异证明等价，同时同步 module 期望 / 台账 / 文档面。

**Architecture:** 窗口表 `AxiLiteMapWindow` → 非聚合 `RoutedWindowDesc{base,size,target}`（`kErr` 来源换 `ch::interconnect::kErr`）；互联实例 `AxiLiteCrossbar<Map>`（2×7 · prot 2 bit · 无 size）→ `MemMappedFabric<2,S,32,1,32,4,Map,Axi4LiteAdapter<32,32,4>>`（prot 3 bit · **新增** `awsize/arsize` 3 bit 输入）；按侧接线：master 侧 `awsize/arsize` tie `2_d`（`log2(DW/8)`）+ `awprot/arprot` tie `0_d`（核侧 prot 恒 0 ⇒ 0→0 保值），slave 侧 `awprot/arprot` 经 `ch::core::bits<1,0>` 显式 slice 到 2-bit 外设口、`awsize/arsize`（fabric 侧输出）不接。

**Tech Stack:** C++23, CMake, Catch2 v3.7.0, 双后端（interpreter + verilator）, bash 护栏（71 个）, `MemMappedFabric` / `WindowTable`（ADR-101 / ADR-103）。

---

## 开工基线（P1 实测 · 行号锚点须开工复核）

| 项 | 实测（2026-12-29） | 复核命令 / 位置 |
|---|---|---|
| 基线 SHA | `9874f02ed289d60a025a6473176bc46d3b327e08` | `git rev-parse HEAD`（**不写进本 plan**） |
| 硬前置 | `openspec/changes/archive/2026-12-29-fabric-window-target-2026-12/` 存在 | `ls openspec/changes/archive/2026-12-29-fabric-window-target-2026-12/` |
| `RoutedWindowDesc` / `kErr` | `include/interconnect/window_desc.h:34-40` / `:43` | 开工复核 |
| 片 1 先例 | `examples/axi4/axi_soc_example_top.h:50-52`（别名）· `:219`（`ch_layer` 第二实参）· `:230-233`（端口访问路径）· `:237-238`（size/prot tie）· `:264`（3→2 slice） | 开工复核 |
| legacy 端口面 | `include/axi4/axi_lite_crossbar.h`：master 19 根（prot **2 bit** · 无 size）· slave 19 根 · `kNumSlaves = 7` 固定 | 开工复核 |
| fabric 端口面 | `include/interconnect/proto/axi4_lite/axi4_lite_ports.h`：master 21 根（size/prot **3 bit**）· slave 21 根（size/prot **3 bit** 输出） | 开工复核 |
| 核的 prot 恒 0 | `include/axi4/axil_mmio_master.h:163,173` | 开工复核 |
| 产物 module 名 | `MemMappedFabric<2,6,32,1,32,4>` ⇒ `MemMappedFabric_2_6_32_1_32_4_`（片 1 同规则 `MemMappedFabric_2_2_32_1_32_4_`） | `include/codegen_naming.h:43` |
| AGENTS 锚点 | `CTEST_TOTAL: lib=391, riscv-mini=3, riscv-full=13` · `VERILATOR_E2E_TOTAL: lib=98, riscv-mini=1, riscv-full=1` · `DUAL_BACKEND_PARITY_TOTAL: riscv-mini=85, riscv-full=1` · `DUAL_BACKEND_PARITY_PAIRS: riscv-mini=445, riscv-full=0` | 根 `AGENTS.md` §NOTES |
| 锚点预期 | 本 change **不新增 ctest target / 测试源 / dual pair** ⇒ 上列 4 个锚点 **Δ=0** | `scripts/verify_test_counts.sh` |

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `examples/riscv-soc/src/rv32i_soc_top.h` | `SocCrossbarMap` 迁 `RoutedWindowDesc`（8 窗 · 2 个 `kErr` + 6 段 → s0..s5）· `axi4::kErr` → `ch::interconnect::kErr` · `AxiLiteCrossbar<SocCrossbarMap>` → `MemMappedFabric<2,6,32,1,32,4,SocCrossbarMap,Axi4LiteAdapter<32,32,4>>`（`ch_layer` 第二实参 `"MemMappedFabric<2,6,32,1,32,4>"`）· master 侧 size/prot tie + slave 侧 3→2 slice · 删 s6 面的 8 根 tie（11 根输出本来就不接） |
| `examples/riscv-full-soc/src/rv32i_full_soc_top.h` | `FullSocCrossbarMap` 迁 `RoutedWindowDesc`（8 窗 · `kDma`→s6 + 7 个 `kErr`）· `AxiLiteCrossbar<FullSocCrossbarMap>` → `MemMappedFabric<2,7,32,1,32,4,FullSocCrossbarMap,Axi4LiteAdapter<32,32,4>>` · 同型按侧接线 |

### Test / Guard / Build

| File | Responsibility |
|---|---|
| `examples/riscv-full-soc/tests/test_rv32i_full_soc.cpp` | **新增 1 个 TEST_CASE**（既有 target `test_rv32i_full_soc` ⇒ 锚点 Δ=0）：legacy-DUT（`AxiLiteCrossbar<FullSocCrossbarMapLegacy>`）vs fabric-DUT（`MemMappedFabric<2,7,...>`）逐拍 + 载荷精确 · legacy map 镜像 + 逐窗 `static_assert` 绑定 · `prot` 0→0 scoreboard · 多 master 同从口串行契约 |

### Docs / Registry

| File | Responsibility |
|---|---|
| `examples/riscv-soc/src/soc_product_face.h` | `"AxiLiteCrossbar"` → `"MemMappedFabric_2_6_32_1_32_4_"`（1 换 1 · 仍 17）· 「2×7 / 17」推导注释改「2×6」 |
| `.rddf/checks/soc-rtl-expectations.md` | `:279` module 集合 `AxiLiteCrossbar` → `MemMappedFabric_2_6_32_1_32_4_`（仍 17） |
| `.rddf/checks/examples-rtl-expectations.md` | `:1922` `AxiLiteCrossbar` → `MemMappedFabric_2_7_32_1_32_4_`（仍 18） |
| `.rddf/checks/examples-rtl-sim-targets.tsv` | `tb_riscv_soc` / `riscv-full-rv32i-soc-hier` 两行 note 的 module 名单 + 「2×7」→「2×6」（mini 行）· 同批修正 `riscv-full-rv32i-soc-hier` 行「17 module」（缺 `FullSocL2`）⇒ **18** |
| `examples/riscv-soc/README.md` · `examples/riscv-full-soc/README.md` | `AxiLiteCrossbar` 散文 → fabric 形态（2×6 / 2×7） |
| `docs/CHANGELOG.md` | 顶部新增 2026-12-29 条目 |
| `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md` | 归档后回填 §7 `AC 映射` + `关联 change` 指针（A7） |

---

### Task 1: 开工基线冻结 + 锚点复核

**Files:**
- Modify: `openspec/changes/axilite-crossbar-fabric-migration-2026-12/design.md`

- [ ] Step 1：记录基线 `git rev-parse HEAD`（写入 `design.md` §0，不进本 plan）；记录工作树状态（只允许本 change 产物 + 已知无关未跟踪文件 `.rddf/reviews/ch-riscv-soc-arch-conflict-options-2026-12-23.md` **不动**）
- [ ] Step 2：复核 design.md §0 表的全部锚点（**文本/符号定位优先**，行号仅参考）：`window_desc.h` 的 `RoutedWindowDesc`/`kErr` · `axi_soc_example_top.h` 的 5 处片 1 先例 · `axi_lite_crossbar.h` 的 `kNumSlaves = 7` 与 19 根端口面 · `axi4_lite_ports.h` 的 3-bit size/prot · `axil_mmio_master.h:163,173` 的 prot 恒 0 · `codegen_naming.h:43` 的 sanitize 规则
- [ ] Step 3：复核硬前置：`ls openspec/changes/archive/2026-12-29-fabric-window-target-2026-12/` 存在且含 `proposal.md` · `grep -n 'RoutedWindowDesc\|kErr' include/interconnect/window_desc.h` 命中
- [ ] Step 4：确认保护面开工零改动基线：`git diff <BASE> -- include/axi4 include/interconnect include/cpu` 为空；`git status --short` 只有上述无关未跟踪文件
- [ ] Step 5：把复核结果（含任何与 design.md 不一致的实测值）回写 `design.md` §0（**逐条注明「开工复核」**）

### Task 2 (A4 判据先行 · Red): 等价判据 TEST_CASE 骨架 + legacy map 镜像 + 逐窗绑定

**Files:**
- Modify: `examples/riscv-full-soc/tests/test_rv32i_full_soc.cpp`
- Test: `examples/riscv-full-soc/tests/test_rv32i_full_soc.cpp`

- [ ] Step 1 (Red · 引用不存在的产品类型)：在测试文件里新增 `TEST_CASE("full-soc: fabric 互连的 legacy 等价 + 窗口语义", "[full-soc][fabric]")`，其**第一条断言**引用**尚未存在**的产品类型别名 `riscv_full_soc::FullSocFabric`（Task 4 才引入）⇒ ⇒ **此刻编译红**（`error: 'riscv_full_soc::FullSocFabric' is not a member of 'riscv_full_soc'`）⇒ 记录该错误文本作为 Red 证据
- [ ] Step 2：测试文件内定义 **legacy map 镜像** `struct FullSocCrossbarMapLegacy { static constexpr axi4::AxiLiteMapWindow windows[8] = {...}; };`（8 段 base/size 派生自 `riscv::k*` · target 与产品 map 一致：`kDma`→6，其余 `axi4::kErr`）⇒ **禁手写基址字面量**
- [ ] Step 3：逐窗 `static_assert` 绑定（**8 条 × 3 项**）：`FullSocCrossbarMapLegacy::windows[i].base == riscv_full_soc::FullSocCrossbarMap::windows[i].base` · `.size` 同 · `.target` 同 ⇒ ⇒ 两张表**不可能漂移**（`RoutedWindowDesc` 与 `AxiLiteMapWindow` 的 `target` 都是 `uint32_t` ⇒ 直接比较）
- [ ] Step 4 (Red · 判据面)：写 golden harness 的**骨架**（IO accessor + `compare_snap` + 驱动循环），但**故意留一处必红断言**（例如手推期望先写成占位 `0xFFFFFFFFu`）⇒ 确认「红 ⇒ 绿」的推进路径可跑（红点必须是**断言**，不是编译错误）
- [ ] Step 5：确认 `cmake --build build --target test_rv32i_full_soc` 此刻**红**（编译红 = Task 2 Step 1 的类型缺失）⇒ 记录 Red 证据（错误文本）到 `design.md` 的「判别力自证」节

### Task 3 (A2/A3 · Green): `riscv-soc` 顶层迁 fabric（2×6）

**Files:**
- Modify: `examples/riscv-soc/src/rv32i_soc_top.h`
- Test: `examples/riscv-soc/tb_riscv_soc.cpp`（产品级判据）

- [ ] Step 1：加 include：`interconnect/fabric/mem_mapped_fabric.h` + `interconnect/proto/axi4_lite/axi4_lite_adapter.h`（+ 必要的 `interconnect/window_desc.h`）；`SocCrossbarMap::windows` 元素类型 `axi4::AxiLiteMapWindow` → **`ch::interconnect::RoutedWindowDesc`**（**逐窗显式写 target** —— 非聚合类型漏写即编译红）；`axi4::kErr` → **`ch::interconnect::kErr`**（2 处 `static_assert` + map 内 2 处）
- [ ] Step 2：**保留全部既有 `static_assert`**（8 条 base/size + 7 条 target）⇒ 语义逐字不变；把「2×7 互联」注释改「**2×6**（s6 = full 线的 DMA 面，mini 线无窗口命中 ⇒ 本层不设 s6）」
- [ ] Step 3：类型别名 + 实例：`using SocFabric = ch::interconnect::fabric::MemMappedFabric<2, 6, 32, 1, 32, 4, SocCrossbarMap, ch::interconnect::proto::Axi4LiteAdapter<32, 32, 4>>;` + `ch::ch_layer<SocFabric> lite{"lite", "MemMappedFabric<2,6,32,1,32,4>"};`（**第二实参 = 显式类型名** ⇒ 产物 module 名 `MemMappedFabric_2_6_32_1_32_4_`）
- [ ] Step 4：接线（**端口访问路径 = `lite.io().ports.master<0>()` / `slave<j>()`**）：取 `auto &m0 = lite.io().ports.master<0>();` `auto &m1 = lite.io().ports.master<1>();` `auto &s0 = lite.io().ports.slave<0>();` … `s5`；`rst_n` 仍 `lite.io().rst_n <<= !io().ext_rst;`
- [ ] Step 5：master 侧 m0（**13 根直连 + 4 根 tie**）：`m0.awaddr <<= core.io().axil_awaddr;` `m0.awsize <<= ch_uint<3>(2_d);` `m0.awprot <<= ch_uint<3>(0_d);` `m0.awvalid <<= core.io().axil_awvalid;` `core.io().axil_awready <<= m0.awready;` `m0.wdata/wstrb/wvalid` 直连 · `core.io().axil_wready <<= m0.wready;` `core.io().axil_bresp <<= m0.bresp;` `core.io().axil_bvalid <<= m0.bvalid;` `m0.bready <<= core.io().axil_bready;` `m0.araddr/arprot(0)/arsize(2)/arvalid` · `core.io().axil_arready <<= m0.arready;` `core.io().axil_rdata <<= m0.rdata;` `core.io().axil_rresp <<= m0.rresp;` `core.io().axil_rvalid <<= m0.rvalid;` `m0.rready <<= core.io().axil_rready;`
- [ ] Step 6：master 侧 m1（**全输入 tie 0 · 真实位宽**）：`m1.awaddr(32) · m1.awsize(3)=2_d · m1.awprot(3)=0_d · m1.awvalid=false · m1.wdata(32) · m1.wstrb(4) · m1.wvalid=false · m1.bready=false · m1.araddr(32) · m1.arsize(3)=2_d · m1.arprot(3)=0_d · m1.arvalid=false · m1.rready=false`
- [ ] Step 7：slave 侧 s0..s5（**每面 19 根**）：请求侧 11 根直连（`awaddr` · `awprot ← ch::core::bits<1,0>(s{j}.awprot)` · `awvalid` · `wdata` · `wstrb` · `wvalid` · `bready` · `araddr` · `arprot ← bits<1,0>(s{j}.arprot)` · `arvalid` · `rready`）+ 响应侧 8 根直连（`awready` · `wready` · `bresp` · `bvalid` · `arready` · `rdata` · `rresp` · `rvalid`）；**`s{j}.awsize` / `arsize` 不接**（fabric 侧输出 · legacy 2-bit 外设无此口 ⇒ 接了会 `WIDTHEXPAND`）
- [ ] Step 8：**删 s6 面的 8 根 tie**（`s6_awready/wready/bresp/bvalid/arready/rdata/rresp/rvalid`）—— S=6 ⇒ 无 s6 面 ⇒ 旧代码的 `lite.io().s6_*` 全部消失（**编译期即证**）
- [ ] Step 9 (Green · 编译 + 产品判据)：`cmake --build build --target tb_riscv_soc` 0 error / 0 warning；`build/examples/riscv-soc/tb_riscv_soc` ⇒ `RESULT: checks=10 fails=0`（**手推期望的 2 个计数不变** ⇒ 路由仍对）；`build/examples/riscv-soc/tb_riscv_soc --check-products --out out/chk` ⇒ `PRODUCTS-CHECK: PASS`（**此时 module 名期望尚未同步 ⇒ 这一步预期红** ⇒ 留给 Task 6 修）

### Task 4 (A2/A3 · Green): `riscv-full-soc` 顶层迁 fabric（2×7）

**Files:**
- Modify: `examples/riscv-full-soc/src/rv32i_full_soc_top.h`
- Test: `examples/riscv-full-soc/tests/test_rv32i_full_soc.cpp`

- [ ] Step 1：同 Task 3 Step 1-2：`FullSocCrossbarMap::windows` → `ch::interconnect::RoutedWindowDesc`（8 窗 · 窗 6 `kDma`→target 6 · 其余 7 窗 `ch::interconnect::kErr`）· `axi4::kErr` → `ch::interconnect::kErr` · 既有 `static_assert` 全保留
- [ ] Step 2：类型别名 + 实例：`using FullSocFabric = ch::interconnect::fabric::MemMappedFabric<2, 7, 32, 1, 32, 4, FullSocCrossbarMap, ch::interconnect::proto::Axi4LiteAdapter<32, 32, 4>>;` + `ch::ch_layer<FullSocFabric> lite{"lite", "MemMappedFabric<2,7,32,1,32,4>"};`（⇒ 产物 module 名 `MemMappedFabric_2_7_32_1_32_4_`）⇒ **Task 2 的 Red 引用（`riscv_full_soc::FullSocFabric`）此刻可解析**
- [ ] Step 3：接线（按侧，同 Task 3 Step 5-7）· **S=7 ⇒ s6 保留**（= `AxiDmaLiteRegs` 的寄存器面，19 根直连 · prot 经 `bits<1,0>` slice）
- [ ] Step 4：s0..s5 的**响应侧 8 根 tie 0**（真实位宽：`awready/wready/bvalid/arready/rvalid` = `ch_bool(false)` · `bresp/rresp` = `ch_uint<2>(0_d)` · `rdata` = `ch_uint<32>(0_d)`）—— 与 legacy 现状**逐字一致**
- [ ] Step 5：m1 全输入 tie（13 根 · 同 Task 3 Step 6）
- [ ] Step 6 (Green · 编译 + 产品判据)：`cmake --build build --target tb_riscv_full_soc test_rv32i_full_soc` 0 error / 0 warning；`build/examples/riscv-full-soc/tb_riscv_full_soc` ⇒ `RESULT: checks=8 fails=0`；`build/examples/riscv-full-soc/test_rv32i_full_soc` ⇒ 既有 4 个 TEST_CASE 全绿（**Task 2 的新 TEST_CASE 仍红** ⇒ 留给 Task 5）

### Task 5 (A4 · Green): 等价判据跑通（逐拍 + 手推期望 + prot scoreboard + 多 master 契约）

**Files:**
- Modify: `examples/riscv-full-soc/tests/test_rv32i_full_soc.cpp`
- Test: `examples/riscv-full-soc/tests/test_rv32i_full_soc.cpp`

- [ ] Step 1：补完 golden harness（沿用 `tests/test_interconnect_fabric.cpp` 的 `lite_write` / `lite_read` / `compare_snap` 纪律，**但按本 design.md §3.3 的比较集**：从口侧 9 项 + 主设备侧 7 项，**不含** `m0_wready`）：legacy DUT = `axi4::AxiLiteCrossbar<FullSocCrossbarMapLegacy>` · fabric DUT = `riscv_full_soc::FullSocFabric`
- [ ] Step 2：驱动纪律 —— 握手推进**以 legacy 为参考**（`a.awready()` / `a.wready()` / `a.bvalid()` 决定何时撤 `valid`）⇒ 两侧施加**同一波形**
- [ ] Step 3：序列 ①（写 `kDma` 段 → s6）：手推断言 `s6_awaddr == 目标地址` · `s6_wdata == 目标数据` · `s6_wstrb == 目标掩码` · **s0..s5 的 `awvalid/wvalid/arvalid` 恒 0**
- [ ] Step 4：序列 ②（读 `kDma` 段 → s6）：手推断言 `s6_rdata == 手推读回值` · `s6_rresp == 0b00` · 主设备侧 `rresp == 0b00` · `rdata` 逐字相等
- [ ] Step 5：序列 ③（`kErr` 段 = 窗 0 `kClint`）：读 ⇒ 主设备 `rresp == 0b11`（DECERR）· `rdata == 0` · **所有从口 `arvalid == 0`**；写 ⇒ `bresp == 0b11` · **所有从口 `awvalid/wvalid == 0`**
- [ ] Step 6：`prot` 0→0 保值 scoreboard：断言 fabric 从口侧 `awprot/arprot`（3 bit）恒 `0` ⇒ `bits<1,0>` slice 后仍 `0` ⇒ 与 legacy 转发的核 prot（恒 0）**同值**
- [ ] Step 7：多 master 契约（**只做「同从口串行」**）：m0 与 m1 同时向 **s6** 发起 ⇒ 断言任一时刻 s6 至多一笔在途（从口侧 `awvalid` 不重叠）⇒ **不比 grant 序列**
- [ ] Step 8 (Green)：`cmake --build build --target test_rv32i_full_soc` 绿；`build/examples/riscv-full-soc/test_rv32i_full_soc` ⇒ **新 TEST_CASE 全绿**（含逐拍对比 + 手推期望 + prot scoreboard + 串行契约）
- [ ] Step 9：**诚实收窄登记**（design.md §7）—— 异从口并发（full 线只有 1 个映射从口 ⇒ 结构性不可达）· mini 2×6 的逐拍差分（include 面不可达 ⇒ 由 mini 的产品级端到端判据 + 逐窗 `static_assert` 覆盖）⇒ 写入验收报告的「未覆盖项」节，**不得**在正文里假装覆盖

### Task 6 (A5): module 集 / 期望文件 / README / CHANGELOG 同步

**Files:**
- Modify: `examples/riscv-soc/src/soc_product_face.h`
- Modify: `.rddf/checks/soc-rtl-expectations.md`
- Modify: `.rddf/checks/examples-rtl-expectations.md`
- Modify: `.rddf/checks/examples-rtl-sim-targets.tsv`
- Modify: `examples/riscv-soc/README.md`
- Modify: `examples/riscv-full-soc/README.md`
- Modify: `docs/CHANGELOG.md`

- [ ] Step 1：`soc_product_face.h`：`"AxiLiteCrossbar"` → `"MemMappedFabric_2_6_32_1_32_4_"`（**1 换 1** ⇒ 仍 17 module）· `:26-32` 的推导注释改「**2×6** 互联（7 从口缩为 6：s6 = full 线的 DMA 面，mini 线无窗口命中）」
- [ ] Step 2：`.rddf/checks/soc-rtl-expectations.md`（`:279` 开工复核）：module 集合 `AxiLiteCrossbar` → `MemMappedFabric_2_6_32_1_32_4_`（仍 **17**）· 推导列「2×7 Lite 互联」→「2×6」
- [ ] Step 3：`.rddf/checks/examples-rtl-expectations.md`（`:1922` 开工复核）：`AxiLiteCrossbar` → **`MemMappedFabric_2_7_32_1_32_4_`**（仍 **18**）
- [ ] Step 4：`.rddf/checks/examples-rtl-sim-targets.tsv`：`tb_riscv_soc` 行 note 的 module 名单 + 「**2×7**（C-B4 起 · 原 2×6 · s6 在 mini 侧 tie-off）」→「**2×6**（s6 = full 线的 DMA 面 · mini 线无窗口命中）」；`riscv-full-rv32i-soc-hier` 行 note 的 module 名单 `AxiLiteCrossbar` → `MemMappedFabric_2_7_32_1_32_4_`；**同批修正旧漂移**：该行 note 的「层次化产物 = **17 module**」缺 `FullSocL2` ⇒ 改 **18**（与 expectations 的 18 一致；**以实测发射为准**）
- [ ] Step 5：两份 README 的 `AxiLiteCrossbar` 散文 → fabric 形态（mini **2×6** · full **2×7**）；`examples/riscv-soc/AGENTS.md:60` **不改**（S4b 历史叙事）
- [ ] Step 6：`docs/CHANGELOG.md` 顶部新增 2026-12-29 条目（用户可见变更：两处 SoC 的互连换成 fabric 装配层；`AxiLiteCrossbar` **仍未退役**（类 3 另立 ADR））
- [ ] Step 7 (Green · 产物判据)：`build/examples/riscv-soc/tb_riscv_soc --check-products --out out/chk` ⇒ `PRODUCTS-CHECK: PASS`；`bash scripts/verify_examples_rtl_sim.sh` ⇒ **全表绿**（含 `tb_riscv_soc` `kind=soc` · `tb_riscv_full_soc` `kind=target` · `riscv-full-rv32i-soc-hier` `kind=hier`）
- [ ] Step 8：**核对两份期望文件的 module 名集 == 实际发射 module 集**（`riscv-full-soc` 无 `--check-products` ⇒ 以 `grep '^module '` 产物核对 ⇒ 结果写入验收报告）

### Task 7 (A1–A6 校验): 全量构建 + 测试 + 护栏 + 变异自证 + 遗留清扫

**Files:**
- Create: `.rddf/reviews/axilite-crossbar-fabric-migration-2026-12-verify.md`

- [ ] Step 1：全量重建（并发预算 token + `nice -n 10`，**禁写死并发**）：`nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` ⇒ 0 error / 0 warning（含 `-Wall -Wextra -Wpedantic` 的新增文件）
- [ ] Step 2：`ctest -LE perf --output-on-failure` ⇒ **零回归**（396/396）；定向 `test_rv32i_full_soc` / `test_full_soc_dual_parity` / `test_full_soc_l2` / `test_dma_boot` / `test_full_interconnect` / `tb_riscv_soc` / `tb_riscv_full_soc` 全绿
- [ ] Step 3 (变异判别 · design.md §4 的 M1–M7)：逐条临时变异 ⇒ 对应判据**必红** ⇒ **还原源码后必须重建**再复绿；M6/M1 属编译期 ⇒ 记录编译错误文本；M2/M3/M5/M7 属运行期 ⇒ 记录失败的断言名
- [ ] Step 4 (护栏清单)：`verify_examples_rtl_sim.sh` · `verify_docs_links.sh` · `verify_test_counts.sh` · `verify_public_api_visibility.sh` · `verify_interconnect_fabric_boundary.sh` · `verify_interconnect_protocol_isolation.sh` · `verify_interconnect_window_guard.sh`（含 `--self-test`）· `verify_example_test_wiring.sh` · `verify_example_assertion_quality.sh` · `verify_dual_backend_parity.sh` · `verify_header_self_contained.sh` · `verify_riscv_soc_core_ports.sh` · `verify_input_port_required_registry.sh` · `verify_rst_n_wiring.sh` 全绿
- [ ] Step 5 (保护面)：`git diff <BASE> -- include/axi4 include/interconnect include/cpu examples/riscv-mini examples/ch-riscv-soc-common` **为空**；`git diff --stat <BASE>` 仅本 change 范围文件
- [ ] Step 6 (遗留清扫)：清点本 change 范围内的 TODO / 半截实现 / 注释掉的代码 / 临时调试日志 / 被 skip 的测试 / 未替换的 mock / 临时 fallback ⇒ **每条要么补完，要么写明「本次不做」**（范围外的历史遗留只记录不动）⇒ 写入验收报告
- [ ] Step 7：写 `.rddf/reviews/axilite-crossbar-fabric-migration-2026-12-verify.md`：判据来源（proposal 的 A1–A7）· 逐条判定 + **工具证据**（命令 + 输出摘要）· 未覆盖项（design.md §7）· 遗留清扫结果 · 已用轮次

### Task 8 (A7 归档收口): P2.5 审查 + P3 归档 + 归档后复核 + ADR-101 AC 回填

**Files:**
- Modify: `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md`
- Create: `.rddf/reviews/debt/axilite-crossbar-fabric-migration-2026-12.md`
- Modify: `openspec/changes/axilite-crossbar-fabric-migration-2026-12/tasks.md`

- [ ] Step 1：P2.5 review（**HARD pause · 用户显式选择**；debt gate 如触发则按契约落回执 `.rddf/reviews/debt/<change>.md`）；带 `git commit` 的命令**单独成段**（一次调用一条命令 · `workdir` 指定仓库 · `git add <path>` 显式路径 · **不 push**）
- [ ] Step 2：P3 归档（`openspec archive` **在 `scripts/verify_openspec_delta.sh` 之后**；本 change **无 spec delta** ⇒ 核对该脚本对本 change 的判定为「无需 delta」而非「红」）
- [ ] Step 3：归档后复核：两份期望文件 + tsv 的 module 名 == 归档前发射产物；`iteration.json` 状态 == 归档态；工作树保留无关未跟踪文件 `.rddf/reviews/ch-riscv-soc-arch-conflict-options-2026-12-23.md` **不动**
- [ ] Step 4：回填 `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md` 元数据 §7：`AC 映射`（本 change 的 A1–A7 编号）+ `关联 change` 指针 ⇒ 消除「待立项 / 立项后回填」占位
- [ ] Step 5：汇报本轮**未 push** 的提交列表（`git log --oneline <BASE>..HEAD`）⇒ **等用户确认再 push**
