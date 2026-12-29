---
name: axilite-crossbar-fabric-migration-2026-12
priority: P1
source: ADR-101 §7（Accepted · 2026-12-29 用户签批 · D4 第 4 行 + V11–V13）· ADR-103（Accepted · 前置）· 用户 2026-12-29 指令 planner 按方案 A 立项
phase: phase-6
category: interconnect
type: feature
状态: "✅ **已完成并归档**（2026-12-30 归档） · 原记录：approved（planner 2026-12-29 批准 · metis 第 1 轮批量已逐条处置 · 待 builder P0）"
状态依据: "ADR-101 §7 已决生效（2026-12-29 用户签批 · oracle 5 轮至 APPROVE · critic 第 1 轮 APPROVE_WITH_CONDITIONS · 0 BLOCKER）· 关联 change `backlog: axilite-crossbar-fabric-migration-2026-12`（ADR-101 元数据）· metis 第 1 轮已处置（见 `## metis 结论`）"
created_at: 2026-12-29
evidence: unmeasured
依赖: ADR-101, ADR-103, ADR-094, ADR-087, ADR-088, ADR-099
上游依赖: fabric-window-target-2026-12（**硬前置**：片 2 需要 `RoutedWindowDesc` + `kErr` + `N≠S` 能力落地；ADR-101 §7 明文「ADR-103 为片 2 前置」）
roadmap_ref:
  project_id: 通用可插拔互连（协议可插拔互连 + 自定义 NoC 接口协议）
  phase: phase-6
---

# Improvement: 片 2 —— `riscv-soc` / `riscv-full-soc` 的 `AxiLiteCrossbar` 消费端迁往 `MemMappedFabric`（ADR-101 §7 · V13）

**主题**: 通用可插拔互连（协议可插拔互连 + 自定义 NoC 接口协议）

- **关联 ADR**: `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md` §2.4 / §2.4.1 / §2.4.2 / §7（**Accepted** · 2026-12-29）·
  ADR-103（**Accepted** · 2026-12-29 · `RoutedWindowDesc`/`kErr`/N≠S）· ADR-094 · ADR-087/088（等价判据 / golden 差分）· ADR-099
- **端口访问路径（fabric）**：`fabric.io().ports.master<0>()` / `slave<j>()`（`include/interconnect/fabric/mem_mapped_ports.h`），不是 `fabric.io().m0_*`；
  module 名走 `ch_layer` 第二实参（片 1 先例 `examples/axi4/axi_soc_example_top.h:219`：显式串 `"MemMappedFabric<2,2,32,1,32,4>"` 经 `sanitize_verilog_name`）
- **本稿不改**：两处 SoC 的**顶层端口面**、产品行为契约（仅换内部互连 + 同步 module 期望 + `axi4::kErr` 常量来源）
- **关联 change**: `openspec/changes/axilite-crossbar-fabric-migration-2026-12/`（待 builder P0 由本 improvement 生成）
- **审稿指针**: `.rddf/reviews/ADR-103-window-routing-target-and-kerr.md` · `.rddf/reviews/ADR-101-interconnect-fabric-and-noc-layers.md`
- **来源请求单**: `.rddf/checks/decision-request-fabric-window-target-2026-12.md`（§4.1 第 5 步）
- **不在本稿范围**: `AxiLiteCrossbar` 物理移除（类 3 ⇒ 须先按 ADR-094 D1:45 另立 ADR）· 其它 SoC / 其它 legacy 资产

## metis 结论

- **第 1 轮（2026-12-29 · 批量 3 份合并轮）已逐条处置**：

| # | metis finding | 处置（落点） |
|---|---|---|
| 隐藏意图-4 | 不改两处 SoC 的产品行为与顶层端口面，只换内部互连 + 同步产品期望台账 | Why / Out of Scope 明示「不新增 wrapper/能力，不改顶层端口面」；Capabilities 改为无 spec delta |
| 歧义-1 | Capabilities `modified ch-riscv-soc-mini` 对象错误（该 capability 不辖两处 SoC 的 module 名表） | Capabilities 改为 `**delta**: none`（仅 `.rddf/checks/*` 期望台账 + README/AGENTS）；删错误 delta |
| 歧义-3 | A3「`AxiLiteCrossbar` 实例零残留」范围歧义 | 改为「**仅两处 SoC 顶层**（`examples/riscv-soc/src/rv32i_soc_top.h` / `examples/riscv-full-soc/src/rv32i_full_soc_top.h`）零实例」；`tests/`/fixtures 仍保留 crossbar |
| 歧义-4 | 「双跑」与「双后端」重名 | 拆清：① legacy-DUT vs fabric-DUT（同 simulator，仅公共可等价子集逐拍）② 后端覆盖 = 既有 `tb_*` RTL 判据 + `test_rv32i_full_soc` 单后端；不要求新测试上 `DUAL_BACKEND_TEST_PAIR` |
| 歧义-5 | module 新名未钉死 | 钉死沿用片 1 口径：`ch_layer<LiteFabric>{"fabric", "MemMappedFabric<2,6,32,1,32,4>"}` / `"MemMappedFabric<2,7,32,1,32,4>"` ⇒ 发射名 `MemMappedFabric_2_6_32_1_32_4_` / `MemMappedFabric_2_7_32_1_32_4_`（sanitize） |
| 歧义-6 | 新等价测试落点 / 锚点 Δ 未写 | 钉死：落 `examples/riscv-full-soc/tests/test_rv32i_full_soc.cpp` 新增 TEST_CASE（已有 target `test_rv32i_full_soc`）⇒ **不新增 ctest target / 测试源** ⇒ `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` / `EXAMPLES_TEST_SOURCES` / 根 `AGENTS.md` 非锚点表 **Δ=0**（若必须新增 target 则先更新本表） |
| 隐藏意图-4 | 回填 ADR `AC 映射` | 新增 A7（回填 ADR-101 §7 的 AC 映射） |
| 缺失 AC-1 | A1 不可机判 | A1 改为机判：`openspec/changes/archive/*fabric-window-target-2026-12/` 存在 + `include/interconnect/window_desc.h` 含 `RoutedWindowDesc` / `kErr` |
| 缺失 AC-2 | A5 module 名集缺执行机制（full-soc 无 `--check-products`；tsv 17 vs expectations 18 旧漂移） | A5：`riscv-soc` 走 `tb_riscv_soc --check-products`；`riscv-full-soc` 走人工核对命令（`grep '^module '` 产物 module 集 == 期望集，写入 verify 报告）+ `verify_examples_rtl_sim.sh` 全表绿；**同批修正旧漂移**（`examples-rtl-sim-targets.tsv:82` 17 → 实际；`examples-rtl-expectations.md:1922` 18 → 实际） |
| 缺失 AC-3 | 改面遗漏 | In Scope 补：`soc_product_face.h:26-32`（2×7 / 17 推导注释）· `rv32i_soc_top.h:157`（2×6 注释）· `rv32i_soc_top.h` 的 `axi4::kErr` → `ch::interconnect::kErr` · `docs/CHANGELOG.md` 条目 |
| 缺失 AC-4 | 未用从口 / `m1` tie-off 真实位宽清单 + 层次化 fail-closed 缺 | A3 补 tie-off 清单：full-soc s0..s5 响应侧 8 类 `ch_in` 按真实位宽 tie-off；`m1` 全部输入（含 3-bit `awsize/arsize/awprot/arprot`）tie-off；层次化发射 fail-closed（ADR-072 D1-f）验收 |
| 缺失 AC-5 | `prot` 0→0 scoreboard 缺落点 | A4：落 `test_rv32i_full_soc.cpp` 新增 TEST_CASE 内手推字面量（`prot` 转发端恒 0）+ 判别变异（改成非 0 ⇒ scoreboard 必红） |
| slop-1/2/3 | 不造通用差分框架 / 不造 wrapper / 不改 `include/axi4/**`·`include/interconnect/fabric/**` / 多 master 不做逐拍 | In Scope/Out of Scope/A4 收窄最小判别集；明示不逐拍比较多 master（并行并发只做契约判据）；禁止新增 wrapper |
| 边界 | fabric 端口访问路径 + legacy 镜像 map + 合入 `ch_layer` 名字 | 架构依据补 `fabric.io().ports.master<0>()` / `slave<j>()` 路径；legacy `AxiLiteMapWindow` 镜像用逐窗 `static_assert` 与主 `RoutedWindowDesc` map 绑定；module 名见上 |
| 执行顺序 | 与 #1/#2 共享文件 | 见下「推荐执行顺序与冲突面」；硬前置 = #1 归档 |
| 行号锚点 | 行号可漂移 | 全稿行号锚点一律「开工复核」 |

## 推荐执行顺序与冲突面

- **硬前置**：`fabric-window-target-2026-12` 已归档（`RoutedWindowDesc`/`kErr`/N≠S 可用）；本稿在 #1 之后。
- **共享文件串行清单**：`docs/CHANGELOG.md`（三份各追加条目）· `tests/test_interconnect_fabric.cpp`（#1/#2，本稿不改）· `examples/riscv-soc/src/soc_product_face.h`（仅本稿）·
  `.rddf/checks/examples-rtl-expectations.md` / `examples-rtl-sim-targets.tsv`（仅本稿）。串行落盘；后落者先 `rebase` 再重算锚点。

## 架构依据

- **ADR-101 §7（D4 第 4 行）**：`AxiLiteCrossbar`（类 3 · 非 ADR-094 §7 G5 行）的继任者 = `fabric` 的 MemMapped 家族 crossbar 形态；**只登记继任关系，不授权物理移除**；片 2 消费端迁移由独立 change 承担。
- **ADR-101 §2.4.1 / §2.4.2**：公共可等价子集（单请求者等）逐拍 + 载荷精确；多 master 争用 = 契约判据（不比 grant 序列）；非等价行（`prot` 丢弃 · `wid` · `len` 宽度 · `W-before-AW` · 非法 size/burst · 仲裁并发）用事务级 scoreboard / 迁移验证；每格配手推期望 + 判别变异。
- **ADR-103**：`RoutedWindowDesc{base,size,target}` + `kErr` + `N≠S`（8 窗口 → S=6 / S=7）+ 全表不重叠；`decode` 把 `kErr`/未命中映射错误档 `S`。
- **ADR-101 §7.4 V13 端口/几何要点**（按侧）：
  - master 侧（`Axi4LiteMasterPorts` `ch_in`）：`m0.awsize/arsize <<= ch_uint<3>(2_d)`（同 `b01dbff2` 片 1）· `m0.awprot/arprot <<= ch_uint<3>(0_d)`（常量 tie 0，核 `axil_awprot/arprot` 2-bit 输出且契约恒 0 ⇒ 实为 0→0 保值）· `m1` 未用主口全部输入按真实位宽 tie-off；
  - slave 侧（`Axi4LiteSlavePorts` `ch_out`）：`s{j}.awsize/arsize` 是输出（legacy 2-bit 外设无此口 ⇒ 不接）；`s{j}.awprot/arprot`（3-bit 输出）经 `ch::core::bits<1,0>` slice 到 2-bit `ch_in`；
  - 几何钉死：`riscv-soc` `MemMappedFabric<2,6,32,1,32,4,...>`（target 最大 5）· `riscv-full-soc` `MemMappedFabric<2,7,32,1,32,4,...>`（`kDma target=6`，其余从口 tie-off；**不可缩为 `S=1`**）；N=8 由 `RoutedWindowDesc` 承接。

## 范围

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
- **Out of Scope**：
  - `AxiLiteCrossbar` 物理移除 / 弃用登记（类 3 须先另立 ADR）· `include/axi4/**` 改动 · `include/interconnect/fabric/**` 改动 · **不新增 wrapper/薄壳组件**
  - `AxiInterconnect4x4` / 其它 SoC · `ch-riscv-soc-mini` 产品线 · 其它 crossbar 实例（`tests/test_axi_lite_crossbar.cpp` / fixtures 保留）

## 关键场景

- **GIVEN** `riscv-soc` 8 窗口 / 6 从口（`kClint`/`kDma` → `kErr`）· **WHEN** 访问 6 个映射段与两个 `kErr` 段 · **THEN** 6 段路由到对应从口（含 `windows[2]→0`、`windows[7]→2` 手推断言），`kErr` 段自应答 `DecErr` 且不落任何从口。
- **GIVEN** `riscv-full-soc` 8 窗口 / 7 从口 · **WHEN** 访问 `kDma` 段与其余 7 个 `kErr` 段 · **THEN** `kDma` → s6，其余 `DecErr`；未用从口 tie-off 且无挂死。
- **GIVEN** 上游核 2-bit `axil_awprot/arprot` 恒 0 · **WHEN** 迁到 fabric（master 侧 3-bit `ch_in` · slave 侧 3-bit `ch_out`）· **THEN** master 侧常量 tie 0、slave 侧 `bits<1,0>` slice 到 2-bit 外设，prot 未转发仍为 0（差异表第 1 行 scoreboard 记录）。
- **GIVEN** 迁移后 RTL 产物 · **WHEN** 跑 `tb_riscv_soc --check-products` 与 `verify_examples_rtl_sim.sh` · **THEN** module 名集与期望文件一致、全表绿。

## Why

片 2 是把 `AxiLiteCrossbar` 产品消费端迁到 `MemMappedFabric`（ADR-101 §2.4.2 / §7）的收口，完成后未再需要 legacy crossbar 承载本两处 SoC；
前置 ADR-101 §7 已签批、ADR-103 解决窗口目标/N≠S 阻塞。本稿同时把端口与几何差异（3-bit prot / `awsize/arsize` / S=6·7）按侧钉死，并同步 module 期望文件，避免 CI ④″ 与 RTL 期望失配。

## What Changes

1. 两处 SoC 顶层：窗口表迁 `RoutedWindowDesc`（保 8 窗口语义）+ crossbar 实例换 `MemMappedFabric<2,6/2,7,...>` 并完成两侧端口接线/切片/tie-off；
2. 等价判据：公共可等价子集逐拍 + 多 master 契约 + 非等价行 scoreboard（`prot` 0→0 保值）+ 手推期望 + 判别变异；
3. module 集/期望文件/README 同批同步；
4. RTL 产物判据（`--check-products` · `verify_examples_rtl_sim.sh` 全表 · module 名集核对）。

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

## Capabilities

- **delta**: none（两处 SoC 的 module 名期望在 `.rddf/checks/soc-rtl-expectations.md` / `examples-rtl-expectations.md` / `examples-rtl-sim-targets.tsv` 台账 + README/AGENTS，无 capability spec 管辖 per-product module 集合；`ch-riscv-soc-mini` 不辖 `examples/riscv-soc` / `examples/riscv-full-soc` ⇒ **不改任何 capability spec**）
- **既有 capability 的可执行性提升**：`axi-interconnect-routing` 等行为契约不变（仍由等价判据覆盖）。
- **新增 capability**：无（不新造能力，属既有产品形态迁移）。

## Impact

- **正面**：两处 SoC 产品消费端迁至 fabric 装配层，窗口语义（`kErr`/非恒等 target）等价保全；legacy crossbar 失去本两处消费者（为未来类 3 另立 ADR 提供证据，但本稿不授权移除）。
- **负面 / 风险**：端口/几何差异（3-bit prot、`awsize/arsize`）与 module 期望同步面易漏（缓解：A3/A5 逐项 + CI ④″）；`prot` 丢弃须显式记录（缓解：差异表 scoreboard 记录 0→0 保值）；
  RTL 产物 module 变化可能触发期望文件失配（缓解：本批同批同步 + 全表实跑）。
- **不授权**：不删 `AxiLiteCrossbar` / 不改 `include/axi4/**` / 不做任何 legacy 退役。
