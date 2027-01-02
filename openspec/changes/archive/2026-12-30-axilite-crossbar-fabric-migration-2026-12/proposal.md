# axilite-crossbar-fabric-migration-2026-12

**ac_sharing**: full
**source_improvement**: axilite-crossbar-fabric-migration-2026-12
**siblings**: []

## Why

片 2 是把 `AxiLiteCrossbar` 产品消费端迁到 `MemMappedFabric`（ADR-101 §2.4.2 / §7）的收口，完成后未再需要 legacy crossbar 承载本两处 SoC；
前置 ADR-101 §7 已签批、ADR-103 解决窗口目标/N≠S 阻塞。本稿同时把端口与几何差异（3-bit prot / `awsize/arsize` / S=6·7）按侧钉死，并同步 module 期望文件，避免 CI ④″ 与 RTL 期望失配。
…

> 完整 Why 见 `.rddf/improvements/axilite-crossbar-fabric-migration-2026-12.md`

## What Changes

**In Scope**:

- **In Scope**（固定文件集合 · 如实现需新增文件 MUST 先更新本表）：
  1. `examples/riscv-soc/src/rv32i_soc_top.h`：`SocCrossbarMap`（8 窗口）迁 `RoutedWindowDesc`（`kClint`/`kDma` → `kErr`，其余 6 段 → s0..s5，含 `windows[2]→0`、`windows[7]→2` 逐段 `static_assert` 保留）；
     `AxiLiteCrossbar` 实例替换为 `MemMappedFabric<2,6,32,1,32,4,?,Axi4LiteAdapter<32,32,4>>` 按侧接线（`m0`/`m1` 输入 tie-off、slave 侧 `bits<1,0>` slice、`awsize/arsize` 不接）；
     含注释/常量同步：`axi4::kErr` → `ch::interconnect::kErr`（`:97,:99`）· `:157` 「2×6 互联」注释；
  2. `examples/riscv-full-soc/src/rv32i_full_soc_top.h`：`FullSocCrossbarMap`（8 窗口 · 仅 `kDma`→s6，其余 7 段 → `kErr`）同型迁移；`MemMappedFabric<2,7,...>`；
  3. 等价判据（ADR-101 §2.4.1/§2.4.2 · **最小判别集**）：落 `examples/riscv-full-soc/tests/test_rv32i_full_soc.cpp` 新增 TEST_CASE（已有 target，**不新增 ctest target/测试源**）；
     - 公共可等价子集：legacy-DUT vs fabric-DUT（同 simulator）逐拍 + 载荷精确，手推期望；legacy map 用 `AxiLiteMapWindow` 镜像 + 逐窗 `static_assert` 与主 `RoutedWindowDesc` map 绑定；
     - 多 master 同从口串行 / 异从口并发：仅**契约判据**（不逐拍、不比 grant 序列）；非等价行：`prot` 转发端恒 0 scoreboard（手推字面量 + 变异必红）、仲裁并发；
     - 判别变异清单（落 `design.md`）；
  4. module 集 / 期望文件同批同步：`examples/riscv-soc/src/soc_product_face.h`（`product_modules()` · `:49` 字面量 `"AxiLiteCrossbar"` → `"MemMappedFabric_2_6_32_1_32_4_"` · `:26-32` 2×7 / 17 推导注释，CI ④″ `--check-products`）·
     `.rddf/checks/soc-rtl-expectations.md#riscv-soc`（`:279`）· `.rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc`（`:1922`）·
     `.rddf/checks/examples-rtl-sim-targets.tsv` 对应行（含修正 `:82` 17 vs expectations 18 的旧漂移）· 两份 `examples/riscv-{soc,full-soc}/README.md` 的 `AxiLiteCrossbar` 散文
     （`examples/riscv-soc/AGENTS.md:60` 为 S4b 历史叙事，保留不改）· `docs/CHANGELOG.md` 条目；
  5. 判据：`tb_riscv_soc --check-products` 绿；`verify_examples_rtl_sim.sh` **全表**绿（覆盖 `tb_riscv_soc` `kind=soc` · `tb_riscv_full_soc` `kind=target` · `riscv-full-rv32i-soc-hier` `kind=hier`，`examples-rtl-sim-targets.tsv:80-82`）+
     核对两份期望文件的 module 名集 == 实际发射 module 集；`verify_docs_links.sh` 绿。

### 关键场景

- **GIVEN** `riscv-soc` 8 窗口 / 6 从口（`kClint`/`kDma` → `kErr`）· **WHEN** 访问 6 个映射段与两个 `kErr` 段 · **THEN** 6 段路由到对应从口（含 `windows[2]→0`、`windows[7]→2` 手推断言），`kErr` 段自应答 `DecErr` 且不落任何从口。
- **GIVEN** `riscv-full-soc` 8 窗口 / 7 从口 · **WHEN** 访问 `kDma` 段与其余 7 个 `kErr` 段 · **THEN** `kDma` → s6，其余 `DecErr`；未用从口 tie-off 且无挂死。
- **GIVEN** 上游核 2-bit `axil_awprot/arprot` 恒 0 · **WHEN** 迁到 fabric（master 侧 3-bit `ch_in` · slave 侧 3-bit `ch_out`）· **THEN** master 侧常量 tie 0、slave 侧 `bits<1,0>` slice 到 2-bit 外设，prot 未转发仍为 0（差异表第 1 行 scoreboard 记录）。
- **GIVEN** 迁移后 RTL 产物 · **WHEN** 跑 `tb_riscv_soc --check-products` 与 `verify_examples_rtl_sim.sh` · **THEN** module 名集与期望文件一致、全表绿。

**Out of Scope**:

- `AxiLiteCrossbar` 物理移除 / 弃用登记（类 3 须先另立 ADR）· `include/axi4/**` 改动 · `include/interconnect/fabric/**` 改动 · **不新增 wrapper/薄壳组件**
- `AxiInterconnect4x4` / 其它 SoC · `ch-riscv-soc-mini` 产品线 · 其它 crossbar 实例（`tests/test_axi_lite_crossbar.cpp` / fixtures 保留）

## Capabilities

- **delta**: none（两处 SoC 的 module 名期望在 `.rddf/checks/soc-rtl-expectations.md` / `examples-rtl-expectations.md` / `examples-rtl-sim-targets.tsv` 台账 + README/AGENTS，无 capability spec 管辖 per-product module 集合；`ch-riscv-soc-mini` 不辖 `examples/riscv-soc` / `examples/riscv-full-soc` ⇒ **不改任何 capability spec**）
- **既有 capability 的可执行性提升**：`axi-interconnect-routing` 等行为契约不变（仍由等价判据覆盖）。
- **新增 capability**：无（不新造能力，属既有产品形态迁移）。

## Impact

- **正面**：两处 SoC 产品消费端迁至 fabric 装配层，窗口语义（`kErr`/非恒等 target）等价保全；legacy crossbar 失去本两处消费者（为未来类 3 另立 ADR 提供证据，但本稿不授权移除）。
- **负面 / 风险**：端口/几何差异（3-bit prot、`awsize/arsize`）与 module 期望同步面易漏（缓解：A3/A5 逐项 + CI ④″）；`prot` 丢弃须显式记录（缓解：差异表 scoreboard 记录 0→0 保值）；
  RTL 产物 module 变化可能触发期望文件失配（缓解：本批同批同步 + 全表实跑）。
- **不授权**：不删 `AxiLiteCrossbar` / 不改 `include/axi4/**` / 不做任何 legacy 退役。

## Acceptance

> 基线：开工时记录 `<BASE>`；**硬前置 = `fabric-window-target-2026-12` 已合并落地**（否则 `RoutedWindowDesc` / `kErr` / N≠S 不存在）。

- [ ] **A1（硬前置 · 机判）**：`openspec/changes/archive/*fabric-window-target-2026-12/` 存在 且 `include/interconnect/window_desc.h` 含 `RoutedWindowDesc` / `kErr`；本 change 引用 ADR-103 与 ADR-101 §2.4.1/§2.4.2。
- [ ] **A2（窗口语义）**：`riscv-soc` 8 窗口（2 个 `kErr` + 6 段）与 `riscv-full-soc` 8 窗口（1 `kDma` + 7 `kErr`）在 `RoutedWindowDesc` 下逐段 `static_assert` 与手推断言通过；`kErr` 段 `DecErr` 且无死从口。
- [ ] **A3（端口/几何按侧 + tie-off 位宽）**：按架构依据的 master/slave 动作落实（`awsize/arsize` `ch_uint<3>(2_d)` · prot 常量 tie 0 / `bits<1,0>` slice · `m1` 全输入 tie-off）；
  `S=6` / `S=7` 几何钉死；**仅两处 SoC 顶层** `AxiLiteCrossbar` 实例零残留；
  **tie-off 真实位宽清单**：full-soc s0..s5 响应侧 8 类 `ch_in`（`awready/wready/bresp/bvalid/arready/rdata/rresp/rvalid`）按真实位宽 tie-off；`m1` 全部输入（含 3-bit `awsize/arsize/awprot/arprot`）tie-off；
  层次化发射 fail-closed（ADR-072 D1-f：任何未驱动后代 `ch_in` 必红）+ Verilator lint 无 `WIDTHEXPAND`。
- [ ] **A4（等价判据 · 最小判别集）**：落 `test_rv32i_full_soc.cpp` 新增 TEST_CASE（不新增 ctest target/源）：公共可等价子集 legacy-DUT vs fabric-DUT 逐拍 + 载荷精确（手推期望，禁抄仿真）；legacy `AxiLiteMapWindow` 镜像逐窗 `static_assert` 绑定；
  多 master 只做契约判据（**同从口串行**；**异从口并发 = 未覆盖**（full 线只有 1 个映射从口 ⇒ 结构性不可达 · 见 `design.md` §7.2），不逐拍、不比 grant 序列）；**`prot` 0→0 保值 scoreboard 落点**（手推字面量 + 变异非 0 ⇒ 必红）；判别变异清单齐（落 `design.md` / verify 报告）。
- [ ] **A5（期望同步与 RTL 判据）**：`soc_product_face.h`（`"MemMappedFabric_2_6_32_1_32_4_"` + `:26-32` 注释）、`soc-rtl-expectations.md:279`、`examples-rtl-expectations.md:1922`（`"MemMappedFabric_2_7_32_1_32_4_"`）、`examples-rtl-sim-targets.tsv` 对应行、两份 README、
  `docs/CHANGELOG.md` 同批同步（并修正 tsv `:82` 17 vs expectations 18 旧漂移至实际值）；`tb_riscv_soc --check-products` 绿；`verify_examples_rtl_sim.sh` 全表绿；
  两份期望 module 名集 == 实际发射 module 集（`riscv-full-soc` 无 `--check-products` ⇒ 以 `grep '^module '` 产物核对并写 verify 报告）；`verify_docs_links.sh` 绿。
- [ ] **A6（未越界）**：`include/axi4/**` 与 `include/interconnect/fabric/**` 零改动（不做物理移除/弃用、不造 wrapper）；其它 crossbar 实例（tests/fixtures）保留；`ctest -LE perf` 零回归。
- [ ] **A7 回填 ADR-101 §7 `AC 映射`**：归档后回填 ADR-101 元数据 §7 的 AC 映射与 `关联 change` 指针。

## 用户可见变更

- **产品行为**：`examples/riscv-soc` 与 `examples/riscv-full-soc` 的互连由 legacy `axi4::AxiLiteCrossbar` 换成通用互连装配层 `ch::interconnect::fabric::MemMappedFabric`（mini 线 2×6 · full 线 2×7）—— **两处 SoC 顶层端口面不变**（mini 10 根 / full 9 根）· **产品行为契约不变**。
- **窗口表**：`Map::windows` 元素类型改 `ch::interconnect::RoutedWindowDesc{base,size,target}`（非聚合）· `axi4::kErr` → `ch::interconnect::kErr`。
- **RTL 产物面**：module 名单逐字同步（1 换 1 ⇒ module 数不变）· 期望文件同批同步。
- **不授权**：`AxiLiteCrossbar` 未退役（物理移除另立退役 ADR）· `include/axi4/**` 与 `include/interconnect/fabric/**` 零改动。
