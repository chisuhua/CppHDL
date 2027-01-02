## 2027-01-02 — **DMA 继任 IP `ChDma`（单组件双面 canonical 设备）**（ADR-107 · change `ch-dev-dma-2027-01`）

- **新增公开 API（用户可见）**：`include/ch-dev/peripherals/ch_dma.h` ——
  `ch::ch_dev::ChDma<AW,IDW,DW,SW,MAX_BURST_LEN,WindowBase,WindowSize>`（`up` MMIO 从端 + `down`
  主端单拍数据面 + 寄存器表归本体 + 根级 `rst_n` / `irq`；`__io` 封闭清单 {`up`,`down`,`rst_n`,`irq`}）；
  `down↔MSig` cross-view helper（`read_msig_from_down` / `drive_down_from_msig`，落
  `include/ch-dev/ch_dev_slave_core.h`，与 `up↔SSig` 同头）。
- **行为 / 契约**：MMIO 映射保留旧 CTRL/STATUS/SRC/DST/LENGTH 语义（封闭 delta 白名单：`CTRL`
  触发要求 `wstrb[0]==1`、`stop` 排干不丢已接受响应、`LENGTH` 顶端值无回绕计数为缺陷修复三项；
  单拍请求 / `MAX_BURST_LEN` 内部分组 / `id` 恒 0 / 写错可部分写入 / 读错停发剩余读为总线粒度 delta）；
  数据面每字一笔 canonical 单拍请求（`Get`/`PutFull` · `size=2` · `len=0` · `INCR` · `wstrb=0xF` · `last=1`）。
- **测试侧**：`tests/test_ch_dev_dma.cpp`（V7 装配级 + helper 接线）· `tests/test_ch_dev_dma_up.cpp`（V3）·
  `tests/test_ch_dev_dma_engine.cpp`（V4/V5/V6）· `tests/test_ch_dev_dma_guards.cpp`（V1）+
  `tests/compile_fail/ch_dev_dma_*`（V2）+ `tests/odr/test_ch_dev_dma_odr_{a,b}.cpp` ·
  `examples/ch-dev/tests/test_ch_verif_dma_scenario.cpp`（V10 三场景）。
- **登记面**：`ch-verif-coverage.tsv` ChDma up/down baseline + excluded `irq,rst_n` 行 · 字段契约
  `core:ch_dev` 3 新行 · `input-port-required-registry.md` 1 行 · `example-only-headers.tsv` EXPECTED 77→78 ·
  计数锚点同步（`CTEST_TOTAL` lib 440→455 · `VERILATOR_E2E_TOTAL` lib 125→129 ·
  `DUAL_BACKEND_PARITY_TOTAL` 112→116 · `PAIRS` 525→551 · `EXAMPLES_TEST_SOURCES` ch-dev 8→9）。
- **不授权**：`include/axi4/**` 零改动（旧 DMA 仍在役；物理淘汰另立退役 ADR）；旧 `test_axi_dma*.cpp` /
  `test_dma_boot.cpp` 保持 golden；主 spec 不改（新 capability `ch-dev-dma` 走 change delta）。

## 2027-01-01 — **ch-dev 外设 IP 迁入（6 组件 + 共享骨架 + RegBlock 委托 + 行为 delta 白名单）**（ADR-106 · change `ch-dev-peripherals-2027-01`）

- **新增公开 API（用户可见）**：`include/ch-dev/peripherals/ch_{gpio,uart,timer,pwm,i2c,spi}.h` ——
  `ch::ch_dev::ChGpio` / `ChUart` / `ChTimer` / `ChPwm` / `ChI2c` / `ChSpi`（canonical 从端 `up` + 根级 `rst_n` + 功能引脚；
  一个 IP = 一个组件 = 一个 MMIO 窗口，寄存器归 IP 本体）；共享骨架 `include/ch-dev/ch_dev_slave_core.h`
  （非 Component · `up↔SSig` cross-view helper）。
- **行为 delta（软件可见 · 白名单已签批）**：错误码改 canonical `SlaveErr(2)`（原 AXI DECERR/SLVERR 分流由 L2 适配器承担）；
  低位截断别名消失（窗口外/未对齐回 `SlaveErr`）；读快照与读清/写副作用时点统一（`rd_accept` / `wr_commit` 拍）；
  Timer `enable` 门控 + TIMEOUT W1C；I2C 路线 A（`CTRL 0x07 → 读回 0x01` + 删未读 `_in` 引脚）；
  SPI `CTRL.START` 触发 + 修复活 `wdata` 取样；UART 写 `TX_DATA` 按 `wstrb` 门控。逐行见 change design.md `## delta 表`。
- **既有组件行为保持**：`ChMemMappedRegBlock` 内部委托共享骨架（公开模板签名 / 端口 / 观测行为不变；`test_ch_dev` golden 零回归）。
- **测试侧**：`tests/test_ch_dev_periph_*.cpp`（V1/V3/V5 双后端）· `tests/test_ch_dev_periph_assembly.cpp`（V9 IDW≠1 腿）·
  `examples/ch-dev/tests/test_periph_assembly_axi.cpp`（V9 AXI 腿 · 2027-01-01 V9 两腿载体分离 ADR-106 dated addendum）·
  `examples/ch-dev/tests/test_ch_verif_<ip>_scenario.cpp`（V10 6 场景）· 编译守卫负例 `tests/compile_fail/ch_dev_periph_*`。
- **登记面**：`ch-verif-coverage.tsv` 6 baseline + excluded 行 · 字段契约 `core:ch_dev` 6 新行 · `input-port-required-registry.md` 6 行 ·
  `example-only-headers.tsv` EXPECTED 71→77 · ODR 双 TU（`tests/odr/test_ch_dev_odr_{a,b}.cpp`）· 计数锚点同步。
- **不授权**：`include/axi4/**` 零改动（旧外设/旧 DMA 仍在役；物理淘汰另立退役 ADR）· 三份主 spec 不动。

## 2026-12-29 — **两处 SoC 的互连迁到通用互连装配层 fabric**（ADR-101 §7 · change `axilite-crossbar-fabric-migration-2026-12`）

- **产品面迁移（用户可见）**：`examples/riscv-soc`（mini 线 SoC 根）与 `examples/riscv-full-soc`（full 线 SoC 根）
  的互连由 legacy `axi4::AxiLiteCrossbar` 换成 **通用互连装配层**的
  `ch::interconnect::fabric::MemMappedFabric`（ADR-101 D4 指定的继任者）：
  mini 线 **2×6**（`MemMappedFabric_2_6_32_1_32_4_`）· full 线 **2×7**（`MemMappedFabric_2_7_32_1_32_4_`）。
  ⇒ ⇒ 两处 SoC 的**顶层端口面不变**（mini 10 根 / full 9 根）· **产品行为契约不变**。
  ⇒ ⇒ 产物 module 名单**逐字同步**（`soc_product_face.h` · `soc-rtl-expectations.md` ·
  `examples-rtl-expectations.md` · `examples-rtl-sim-targets.tsv`）⇒ **1 换 1 ⇒ module 数不变**。
- **窗口表迁移**：两处 `Map::windows` 的元素类型由 `axi4::AxiLiteMapWindow` 换成
  **`ch::interconnect::RoutedWindowDesc{base,size,target}`**（ADR-103 · 非聚合 ⇒ **漏写 target 即编译红**）；
  `kErr` 常量来源换血为 `ch::interconnect::kErr`（同值 `0xFFFF'FFFFu`）；
  **N=8 窗口 ≠ S=6/7 从口**（N≠S 形态）⇒ `kErr` 段与未命中地址统一映射到错误档 `S` ⇒ 互连自应答 DECERR。
- **端口面差异（按侧）**：fabric 侧 master 新增 **`awsize` / `arsize`**（3 bit）⇒ 显式 tie `2`（= `log2(DW/8)`）；
  fabric 侧 master 的 **`awprot` / `arprot`**（3 bit）由 L2 适配器**丢弃** ⇒ 显式 tie `0`（核侧 prot 恒 0 ⇒ 0→0 保值）；
  fabric 侧 slave 的 **`awprot` / `arprot`**（3 bit 输出）经 `ch::core::bits<1,0>` **显式 slice** 到 2-bit 外设口；
  fabric 侧 slave 的 `awsize` / `arsize`（输出）**不接**（legacy 外设无此口 ⇒ 接了会 `WIDTHEXPAND`）。
- **判据面**：`examples/riscv-full-soc/tests/test_rv32i_full_soc.cpp` 新增 1 个 TEST_CASE
  （legacy-DUT vs fabric-DUT **逐拍 + 载荷精确**差分 + 逐窗 `static_assert` 绑定 + `prot` 0→0 scoreboard +
  多 master 同从口串行契约）⇒ **不新增 ctest target / 测试源** ⇒ `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` /
  `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES` **Δ=0**。
- **不授权**：`AxiLiteCrossbar` **仍未退役**（物理移除属类 3 ⇒ 须先另立 ADR）· `include/axi4/**` 与
  `include/interconnect/fabric/**` **零改动** · 不造 wrapper / 薄壳组件。

## 2026-12-29 — **窗口路由描述符 `RoutedWindowDesc` + `kErr` + `N≠S`**（ADR-103 · change `fabric-window-target-2026-12`）

- **新增公开 API**（`include/interconnect/window_desc.h`）：非聚合三参 `constexpr` `RoutedWindowDesc{base,size,target}` ·
  `inline constexpr uint32_t kErr = 0xFFFF'FFFFu` · `is_routed_window_map<Map>` ·
  helper 泛型化（`window_overlap` 同/异型 · `window_is_valid` / `window_fits` 任意 `W` · `windows_non_overlapping` 保留 C 数组 / `std::array` 双重重载）。
- **`WindowTable<Map,S,ADDR_W>` 契约变更**：移除 `N==S`（token `interconnect-window-n-ne-s` 退役）；`Map::windows` 元素类型 MUST 为 `RoutedWindowDesc`
  （`interconnect-window-desc-invalid`）；每窗 `target < S || target == kErr`（`interconnect-window-target-invalid`）；
  保留全表两两不重叠（`interconnect-window-overlap`，跨 target 也判）；`decode` 返回命中窗 target，`kErr` 与未命中统一映射到既有错误档 `S`
  （`MemMappedCore` 零改动）。几何 `WindowDesc{base,size}` 保留为纯几何窗口（`ch-cache` / `ch-dev` API 不变；仅 `ch_cache_config.h` 改为 `const auto &fw` + 注释泛化）。
- **迁移指引**：每个路由 map 元素改用 `RoutedWindowDesc{base,size,target}` 并显式补 `target = 原窗口下标 i`（identity ⇒ 行为逐位不变）；
  多窗同 target / `kErr` 窗显式声明；`ch-riscv-soc-mini` / `stream-bus-product-line` 的专属 `N==S` 约束不变。
- **判据面**：新增 `interconnect_window_target_invalid.cpp` 负例（1 换 1 替换 `interconnect_n_ne_s.cpp`，`CTEST_TOTAL` Δ=0）·
  `interconnect_window_overlap.cpp` 改对齐重叠几何 · 正例对照补非聚合/禁两参/异型 overlap/`kErr == axi4::kErr` ·
  `test_interconnect_scaffold` / `test_interconnect_fabric`（+1 `DUAL_BACKEND_TEST_PAIR`）· `verify_interconnect_window_guard.sh` 新增 `RoutedWindowDesc` ↔ `AxiLiteMapWindow` 向量组；
  26 文件 / 28 map 全量迁移。spec delta：`generic-interconnect-contract` 两条 MODIFIED Requirement（7 Scenario 保留）。

## 2026-12-29 — **护栏 `verify_interconnect_fabric_boundary.sh` 的 C3 豁免落地**（CI 由红转绿）

- **修复的既有缺陷**：C3（`.d` 依赖闭包）对 `test_interconnect_fabric` 目标的 `.d` **整段文本**做
  denylist 正则搜索 ⇒ 无法按路径粒度豁免 ⇒ 而 V6 判据**必须**把 fabric 与 legacy golden
  **同 `TEST_CASE` 双跑** ⇒ TU 直接 include `axi4/**` 两个 golden 头 ⇒ **全量构建后该护栏必红**
  （guard 与 test 同一个 commit `14142e60` 引入 ⇒ **自始红**，CI `build-and-test` 亦红）。
  与 change `fabric-assembly-layer` 归档 AC A4 记载的意图（「扫描面只含 `include/**`
  （`tests/**` 双跑 include 豁免）」）矛盾 ⇒ 本次把该豁免**落地**。
- **豁免口径**：豁免集 = 该 TU 自身（**非 `interconnect/` 层**）直接 include 的头的**传递闭包**
  ⇒ ① 两个 golden 头及其传递闭包（`interconnect_common.h` / `axi_resp.h`）放行；
  ② **`interconnect/` 层自身不在豁免内** ⇒ fabric 头若（直接/间接）拉入禁止路径 ⇒ **仍红**
  ⇒ 判别力不缩水（⚠️ 变异自证抓到过「豁免过宽 ⇒ C3 失效」的中间形态 ⇒ 已按此收紧）。
- **判别力自证（真实树变异 · 逐条）**：
  ① 往 `include/interconnect/fabric/mem_mapped_fabric.h` 注入 `#include "axi4/peripherals/axi_gpio.h"`
  ⇒ 护栏**转红**（C2 + C3 各报该路径；随该 include 进入闭包的 `axi4/byte_lane.h` 亦被 C3 抓到）
  ⇒ 还原 + 重建 ⇒ **复绿**；
  ② `--self-test` 新增两向自证：链外禁止路径（`include/noc/`）仍红、链内路径不误报。
- **附带**：`test_interconnect_dual` 的 ctest `TIMEOUT` 300 → 600（见下一节）。

## 2026-12-29 — **`test_interconnect_dual` 的 ctest 超时预算 300 → 600**（只放宽墙钟 · 不动断言）

- 实测该用例**单条串行** 65 s（`ctest -R ^test_interconnect_dual$`），但 CI 以
  `-j$(nproc)` 跑 ⇒ 4 核上与 3 个重用例并发时**实测 > 300 s ⇒ 超时**（本机 2026-12-29
  全量 `-j4` 跑的唯一失败项 = 本用例 `Timeout 300.20 s` ⇒ 单条复跑 64.98 s 绿）。
- ⇒ 与**同族**的 `test_interconnect_fabric`（同 `add_dual_backend_test` · 600）对齐 ⇒
  **只放宽墙钟预算**，**不动任何断言 / 判据 / 覆盖口径**；`CTEST_TOTAL` 等计数锚点零变动。

## 2026-12-28 — **AXI4-Lite SoC 示例的互连换成通用装配层（fabric）**（legacy `AxiLiteMatrix2x2` 的产品消费者迁移）

- **产品消费者迁移**：`examples/axi4/axi_soc_example_top.h` 的互连 IP 由 legacy
  `axi4::AxiLiteMatrix2x2<32,32>` 换成
  `ch::interconnect::fabric::MemMappedFabric<2,2,32,1,32,4,FabricLite2x2Map,Axi4LiteAdapter<32,32,4>>`
  （ADR-101 D4 指定的继任者 · 逐拍等价证据 = `tests/test_interconnect_fabric.cpp` 同 `TEST_CASE` 双跑）
  ⇒ ⇒ 产物 module 名 `AxiLiteMatrix2x2_32_32_` → **`MemMappedFabric_2_2_32_1_32_4_`**
  （顶层端口面 13 根**不变** · `RESULT: checks=15 fails=0` 不变 · 双形态逐拍等价仍绿）。
- **端口面差异**（接线逐条对上）：`awsize` / `arsize` 是 fabric 侧**新增输入**（MUST 显式驱动 ·
  32 bit 数据 + 4 字节访问 ⇒ SIZE = 2；SIZE ≠ log2(DW/8) ⇒ 适配器判 `SlaveErr`）·
  `awprot` / `arprot` 是 **3 bit**（legacy 2 bit ⇒ 从设备侧 MUST **显式 slice 3→2**）·
  fabric 从设备侧的 `awsize` / `arsize` 是**输出** ⇒ GPIO / UART 无对应端口 ⇒ 不接。
- **顺带修掉 fabric 的一处位宽缺陷**（本次迁移暴露 · 此前 fabric 从未发射成 Verilog ⇒ 该缺陷不可观测）：
  L2 AXI4 适配器的 `to_axi_resp` 用 `ch_uint<2>(r.impl())` 做 3→2 截断 —— 该写法命中
  `explicit ch_uint(lnodeimpl *)`（**包节点**、**不截断**）⇒ mux 两个分支宽度不一致 ⇒
  产物面 `WIDTHEXPAND` / `WIDTHTRUNC`（Verilator lint 红）⇒ ⇒ 改为 `bits<1,0>` 真截断
  （`include/interconnect/proto/axi4_lite/axi4_lite_adapter.h` + `axi4_full_adapter.h`）
  ⇒ ⇒ **行为等价**（canonical resp 恒 ≤ 3 ⇒ 截断为恒等）。
- **零公开 API 移除**：legacy `AxiLiteMatrix2x2` **仍在**（弃用登记见活账「已弃用（尚未移除）」章）·
  本次只迁移**产品消费者**。其**库级单元测试**（`tests/test_axi_lite_matrix_2x2.cpp`）受
  `openspec/specs/axi-interconnect-routing/spec.md` 的「MUST 各有专门的单元测试文件」条款约束
  ⇒ MUST 与**移除 change** 同批撤销；`tests/test_interconnect_fabric.cpp` 的 legacy 对照是
  **等价证据本身** ⇒ 保留到移除 change。
- 登记面同步：`.rddf/checks/soc-rtl-expectations.md`（module 期望集 + 窗口表来源 + `m1` tie-off 根数 11 → 13）·
  `.rddf/checks/examples-rtl-sim-targets.tsv`（SoC 行 note）· `docs/usage_guide/02-component-design.md` ·
  `include/axi4/AGENTS.md` · `examples/axi4/tb_axi_soc_example.cpp`（冻结的 module 期望集）。

## 2026-12-28 — **Verilator 子模块升版：v5.048 → v5.052**（工具链 · 无 API 变化）

- **子模块 pin**：`third_party/verilator` `d0aa828c`（v5.048）→ **`ea338be9`**（上游 **v5.052** tag · 2026-09-05）⇒ CI 的 verilator 构建缓存 key（`verilator-build-<os>-<submodule sha>`，取自 `git rev-parse HEAD:third_party/verilator`）随之失效 ⇒ nightly-verilator job 首次跑会重建一次 verilator（10–30 min）· 之后恢复命中。
- **当前态版本声明同步**（**只改当前态**；历史实测记录原样保留，不改写任何带日期的测量结论）：
  - `docs/usage_guide/05-verilator-backend.md` · `docs/developer_guide/verilator-integration.md` · `scripts/verify_hierarchical_tree_extract.sh` · `scripts/verify_examples_rtl_sim.sh` · `scripts/verify_verilator_pch.sh` · `CMakeLists.txt`：版本引用 v5.048 → **v5.052**；PCH 探测块的 `file:line` 引用随之上移（`configure.ac:704-712` → **`:796-809`**，5.052 里 `CFG_CXXFLAGS_PCH_I` / `CFG_GCH_IF_CLANG` 的定义在 800–805 · `AC_SUBST` 在 807–809）。
  - `docs/adr/ADR-058-hierarchical-rtl-output.md` §5 Verification：「仓内钉的 verilator 是 5.048（`configure.ac:15`）」→ **5.052**（`configure.ac:15` 行号不变 · 仍为 `AC_INIT([Verilator],[5.052 2026-09-05]`）⇒ 其引用的 `Changes:228` 在 5.052 已漂移 ⇒ 同步改为 **`Changes:606`**（「Remove deprecated `--xml-only`」在 5.052 的实际行号）⇒ ⇒ **判据本体零改动**：提取工具仍 MUST 用 `--json-only`（**5.052 实测** `--json-only` 存在 · `--xml-only` 已无 ⇒ 判据依旧成立；`scripts/verify_hierarchical_tree_extract.sh` 在 5.052 下 R0/R1/R2 全绿）。
  - `tests/fixtures/hierarchical_tree_extract/README.md`：提取机制标注补「**5.052 下复测同样成立**」；`Changes:228` → `Changes:606`。
- ⚠️ **本地构建可用宿主预编译 Verilator 跳过 submodule 冷构建**（既有先例 = ADR-101 / ADR-102 的验收报告即用宿主 5.052 产出）：`cmake -B build -DBUILD_VERILATOR=OFF -DCPPHDL_VERILATOR_DIR=<prefix> -DCPPHDL_VERILATOR_WRAPPER=<prefix>/bin/verilator -DCPPHDL_VERILATOR_BIN=<prefix>/bin/verilator_bin`（`set(... CACHE PATH ...)` 不带 `FORCE` ⇒ 传入的路径不被覆盖 ⇒ ctest 仍把该 bin 注入子进程 PATH ⇒ 双后端用例**真跑**而非 SKIP）。
- **零公开 API 变化** · **零 capability spec delta** · **零实现改动**（`include/**` · `src/**` 零 diff；仅子模块指针 + 文档/注释引用）。

## 2026-12-27 — **NoC 多跳路由层：`include/noc/**`**（ADR-102 · change `noc-routing-layer`）

**新增公开 API**（新顶层库 `include/noc/**` · namespace `ch::noc`；`include/interconnect/**`、`chlib`、
`core`、`bundle`、`utils`、`ch-*`、`axi4`、`src/**` 零改动）：

- `include/noc/route.h`：`Route` 双模型（标量 `route_port` + 硬件 `select_port`）+ `Route::Ports`
  （`RoutePorts<Payload,DEG>` / `NocLinkPort<I,WTotal>` · 平铺 `p{i}_*`）+ `LocalPortsView` concept。
- `include/noc/mesh_2d_xy.h`：pilot `Mesh2DXY<W,H>`（XY 维序 · 边界不 wrap · loopback · `kDEG=5` ·
  `kLocalPort=0` · `kDropPort=5`）。
- `include/noc/noc_router_core.h` / `noc_router.h`：`NocRouterCore<Payload,Route>` helper（FIFO(2) ·
  wormhole 包级锁 · hop-local RR · 越界 drain）+ `NocRouter<Payload,Route>` Component 薄包装
  （`rst_n` + `Route::Ports` · `node_id` 越界 `CHFATAL_EXCEPTION`）。
- `include/noc/noc_mesh_2d.h`：`NocMesh2D<W,H,Payload>`（`W*H` 个 router + 邻接 + tie-off · 根端口
  `6*W*H+1` · 本地口 `l{n}_*`）+ `NocMesh2DBuilder<W,H,Payload>` helper；聚合入口 `include/noc.h`。
- 编译期守卫 token：`W_TOTAL_GT_64` · `DST_WIDTH_MISMATCH` · `NODE_COUNT_EXCEEDS_DST_W`。
- 判据：`tests/test_noc_router.cpp`（7 个双后端 pair · `add_dual_backend_test` · `TIMEOUT 600`）+
  3 负例 TU + 1 正例对照 ⇒ 新增 5 个 ctest 条目；计数锚点 `CTEST_TOTAL` lib 386 → **391**、
  `VERILATOR_E2E_TOTAL` lib 97 → **98**、`DUAL_BACKEND_PARITY_TOTAL` riscv-mini 84 → **85**、
  `DUAL_BACKEND_PARITY_PAIRS` riscv-mini 437 → **444**、`tests/test_*.cpp` 201 → **202**。
- 护栏：新增 `scripts/verify_noc_boundary.sh` · `verify_noc_protocol_neutral.sh` ·
  `verify_noc_single_hop_guard.sh` · `verify_noc_ready_ownership.sh`（各带 `--self-test`），
  登记 `ci.yml` / `.rddf/checks/guard-reachability.md` / 根 `AGENTS.md §护栏索引`。
- 登记面：`include/AGENTS.md` · `include/noc/AGENTS.md`（新）· `.rddf/checks/public-api-surface.md` ·
  `.rddf/checks/example-only-headers.tsv`（`EXPECTED` 69 → 70）· `.rddf/checks/input-port-required-registry.md`
  （`NocRouter` / `NocMesh2D` 两行）· ADR-102 AC 映射/关联 change 回填（决策正文零改动）。

## 2026-12-26 — **fabric 装配层：`MemMappedFabric<M,S,AW,IDW,DW,SW,Map,Adapter>`**（ADR-101 · change `fabric-assembly-layer`）

- 新增 `include/interconnect/fabric/**`（ns `ch::interconnect::fabric`）：per-profile 装配骨架
  `FabricAssembly` + `FabricMemMappedPorts` + `MemMappedFabric`（两几何：Lite 2×2 与 Full 4×4）+ `AGENTS.md`；
  不聚合进 `include/interconnect.h`，不带 `ch-` 前缀。
- 双后端判据 `tests/test_interconnect_fabric.cpp`（target `test_interconnect_fabric` · `add_dual_backend_test` · `TIMEOUT 600`）：
  公共可等价子集逐拍 vs legacy golden（`AxiLiteMatrix2x2` / `AxiInterconnect4x4` 同 TEST_CASE 双跑）+
  多 master 契约 + 非等价行 scoreboard + 边界/复位/反压 + 6 条判别变异自证。
- 护栏 `scripts/verify_interconnect_fabric_boundary.sh`（core helper-only + 依赖边界 + 反向 + `.d` 闭包 + `--self-test`），
  登记 `ci.yml` / `.rddf/checks/guard-reachability.md` / 根 `AGENTS.md §护栏索引`。
- 登记面：`include/AGENTS.md` 库族分类表 · `include/interconnect/AGENTS.md` ·
  `docs/architecture/generic-interconnect-architecture.md` stale DAG 修正 ·
  `.rddf/checks/input-port-required-registry.md` · `.rddf/checks/example-only-headers.tsv`（`EXPECTED` 70 → 69；
  fabric 新头登记 1 条，两个 L2 适配器头因获得 fabric 库侧消费者移出登记表）。

## 2026-12-25 — **`ch-stream` 视图层：`ChStreamMux<N, T>`（`chlib::stream_mux` 的薄 Component 包装）**（ADR-100 · change `stream-component-library-2026-12`）

**新增公开 API**（新顶层库 `include/ch-stream/**` · namespace `ch::ch_stream_component`；`include/chlib/**`、
`include/core/**`、`include/axi4/**`、`include/interconnect/**`、`include/cpu/**`、`include/ch-cpu/**`、
`include/ch-cache/**`、`include/ch-dev/**`、`src/**` 零改动）：

- `include/ch-stream/ch_stream_mux.h`：`ChStreamMux<N, T>` / `ChStreamMuxPorts<N, T>` ——
  `chlib::stream_mux` 的薄 Component 包装（零算法委托）。平铺具名端口
  `in{i}_payload` / `in{i}_valid` / `in{i}_ready`（i ∈ [0,N)）· `select`（`ch_uint<compute_idx_width(N)>`）·
  `out_payload` / `out_valid` / `out_ready`；C++ 访问路径 `io().ports.<member>`。
  路数支持集 `{2,3,4,8}`（越界编码仅 `N=3` 存在）；`T ∈ {ch_uint<W> (W<=64), ch_bool}`；无 `rst_n`。
- 聚合入口 `include/ch-stream.h`。
- 编译期守卫 token：`ch_stream_component_n_violation`（N ∉ {2,3,4,8}）·
  `ch_stream_component_payload_violation`（T 不在支持包络）。
- 判据：`tests/test_ch_stream_mux.cpp`（4 个双后端 pair · 9 用例 · 112 断言）+ 3 负例 TU + 1 正例对照
  ⇒ 新增 5 个 ctest 条目；计数锚点 `CTEST_TOTAL` lib 380 → **385**、`VERILATOR_E2E_TOTAL` lib 95 → **96**、
  `DUAL_BACKEND_PARITY_TOTAL` riscv-mini 82 → **83**、`DUAL_BACKEND_PARITY_PAIRS` riscv-mini 425 → **429**（`N=2/3/4/8` 各 1 对）。
- 护栏：新增 `scripts/verify_ch_stream_no_forbidden_dep.sh`（denylist + 反向同守 + `.d` 闭包 +
  行为调用白名单 + `--self-test`），登记 `ci.yml` / `.rddf/checks/guard-reachability.md` / 根 `AGENTS.md §护栏索引`。
- 文档：`include/ch-stream/AGENTS.md`（新）· `include/AGENTS.md` · `docs/usage_guide/`（仓外用法）。

## 2026-12-25 — **legacy AXI4 退役 R1 批次：类 4 三头 4 符号弃用登记 + `byte_lane` 中立化**（ADR-094 §7 G5 · change `axi4-legacy-retirement-2026-12`）

**弃用公告（跨仓迁移指引）** —— 以下 4 个公开符号**已弃用（尚未移除）**（活账
`.rddf/checks/public-api-surface.md`「已弃用（尚未移除）」章）：

- `AxiLiteSlave`（`include/axi4/axi4_lite_slave.h`）
- `AxiToAxiLiteConverter`（`include/axi4/axi_to_axilite.h`）
- `AxiLiteToAxiAdapter`（`include/axi4/axi_to_axilite.h`）
- `AxiLiteMatrix2x2`（`include/axi4/axi4_lite_matrix.h`）

**迁移指引**：**不建议新设计采用；继任能力尚未确立；现有下游暂无可执行替换路径**。
**移除窗口**：就绪矩阵全满足 + 下游窗口届满（复审目标日 2027-06-30 · 流程触发点：新层 AXI4-Lite
从端能力立项/就位 · 任何触及 `include/axi4/**` 的 change 启动）。依据：ADR-094 §7 G5（Accepted）。

**`byte_lane` 中立化（行为逐位不变 · 消费者零改动）**：

- 新增 `include/chlib/byte_lane_mask.h`（`::chlib::detail` 下 3 个 `inline` 函数：
  `byte_lane_mask` / `byte_lane_valid_mask` / `byte_lane_apply`）。
- `include/axi4/byte_lane.h` 改为**转发头**（`namespace axi4::detail { using ...; }`）⇒
  `axi4::detail::byte_lane_mask<32>` 等旧符号路径**全部可用** ⇒ `include/cpu/**` 等消费者零改动。
- `include/chlib.h` 聚合头加一行；`include/chlib/AGENTS.md` STRUCTURE 加一行。

## 2026-12-23 — **`ch-dev` 片上从端设备库（canonical MemMapped RAM 从端 + 寄存器块）**（ADR-099 D4 · change `ch-riscv-soc-product-shape-2026-12`）

**新增公开 API**（新顶层库 `include/ch-dev/**` · namespace `ch::ch_dev`；`include/cpu/**`、
`include/axi4/**`、`include/interconnect/**`、`include/ch-cpu/**`、`include/ch-cache/**`、
`include/chlib/**`、`include/core/**`、`include/bundle/**`、`include/utils/**`、`src/**`、
既有 examples 零改动）：

- `include/ch-dev/ch_mem_mapped_ram_slave.h`：`ChMemMappedRamSlave<AW, IDW, DW, SW, Words, WindowBase, WindowSize>`
  —— canonical MemMapped **从端** RAM：4 字节银行（4 × `ch_mem<ch_uint<8>, Words>` · 无 RMW ·
  读 1 拍并行 `sread` · 写沿上提交）· 根级 `rst_n` · **direct 写口**（绝对字节地址 · 4B 对齐 ·
  单拍脉冲 · 不受 `rst_n` 影响 · 窗口外/未对齐无效果）· **`wr_obs_*` 写观测口**（仅合法已提交
  总线写产生 ⇒ direct 写不产生）· 合计单 outstanding · 响应反压保持 · `DecErr` / `SlaveErr` 分层 ·
  禁止低位截断别名。
- `include/ch-dev/ch_mem_mapped_reg_block.h`：`ChMemMappedRegBlock<AW, IDW, DW, SW, RegSpec>`
  —— `RegSpec` 策略驱动的寄存器块（RO / RW / W1C · 保留位 · 读副作用 = 读握手拍 · 写副作用 =
  提交拍且 `wstrb != 0` · 可观测计数）。
- `include/ch-dev/ch_dev_common.h`：公共策略模型 `RegAccess` / `RegEntry` / `ChRegSpec` /
  `ChDevBasicRegSpec` + 几何/窗口助手。
- 编译期守卫 token：`ch_dev_width_violation` · `ch_dev_capacity_violation` ·
  `ch_dev_window_violation` · `ch_dev_regspec_violation`（各配负例 TU + 正例对照）。
- 新增 capability `ch-memmapped-device`（`openspec/specs/ch-memmapped-device/spec.md`）。
- 判据：`tests/test_ch_dev.cpp`（19 个双后端 pair 共 38 用例 · 1258 断言）+ 4 负例 TU +
  1 正例对照 ⇒ 新增 6 个 ctest 条目；计数锚点 `CTEST_TOTAL` lib 373 → **379**、
  `VERILATOR_E2E_TOTAL` lib 93 → **94**、`DUAL_BACKEND_PARITY_TOTAL` 80 → **81**、
  `DUAL_BACKEND_PARITY_PAIRS` 398 → **417**。
- 护栏：新增 `scripts/verify_ch_dev_no_forbidden_dep.sh`（正反向 + `.d` 闭包 + `--self-test`），
  登记 `ci.yml` / `.rddf/checks/guard-reachability.md` / 根 `AGENTS.md §护栏索引`。
- 文档：`include/ch-dev/AGENTS.md`（新）· `include/AGENTS.md` ·
  `docs/architecture/generic-interconnect-architecture.md`（§2 分层图 + Primary ADRs）·
  ADR-098 Amends ①⑦ dated 修订。
- **首期已知限制**：窄读不支持（⇒ `SlaveErr`）· direct 写 × 总线写同拍同址 = 未定义
  （调用方 MUST NOT 依赖）· 仅单拍全字（`size == log2(DW/8)` · `len == 0` · `burst == INCR`）。

## 2026-12-23 — **ch-cpu 单元测试缺口收口 + `csr_zimm` 解码修正**（change `ch-cpu-test-gap-closure`）

**行为修正**（`include/ch-cpu/**` 语义面唯一改动）：

- `include/ch-cpu/riscv/rv32i_decoder.h`：`csr_zimm` 解码由 `bits<4,0>(ins)` 改为 `bits<19,15>(ins)`
  （CSR 立即数来自指令 `[19:15]` 位段）⇒ 修正 `csrrwi` / `csrrsi` / `csrrci` 等立即数形式的 zimm 值。

**测试面**（无新公开 API / 无新 capability · `skip_specs: true`）：

- `tests/test_ch_cpu.cpp` / `tests/ch_cpu_tb.h` / `tests/test_ch_cpu_mem_bridge.cpp` 补 P1/P2 判据
  （反压保持 · 控制面 kill 域与同拍优先级 · ExceptionUnit/SystemState 逐拍方程 · CSR 计数器与 csrrc/
  立即数形式 · JALR 手推 · MemBridge 反压/单 outstanding 等）；新增 3 个编译负例 TU
  （`ch_cpu_isa_missing_{trait,hook,system_state}`）⇒ 新增 3 个 ctest 条目；
  计数锚点 `CTEST_TOTAL` lib 370 → **373** · `non-perf` 375 → **378** ·
  `DUAL_BACKEND_PARITY_PAIRS` 395 → **398**。

## 2026-12-22 — **ch-cache 单元测试缺口收口（纯补测）**（change `ch-cache-test-gap-closure-2026-12`）

**无公开 API / 行为变更**（`include/ch-cache/**` 生产代码零改动 · `skip_specs: true`）：

- 补 `tests/test_ch_cache.cpp` 之前未判别的分支（下游反压 · 单 outstanding · 读错误变体 · 非法写字段 ·
  I-cache 多拍 · reset 指针/响应寄存器 · 双后端异常路径等）并转为双后端判据；新增 2 个编译负例 TU
  （`ch_cache_window_invalid_violation` / `ch_cache_window_fits_violation`）⇒ 新增 2 个 ctest 条目；
  计数锚点 `CTEST_TOTAL` lib 368 → **370** · `DUAL_BACKEND_PARITY_PAIRS` 382 → **395** ·
  `non-perf` 373 → **375**。

## 2026-12-22 — **ch-cache stream-native I/D cache 库**（ADR-098 D1/D5 · change `ch-cache-stream-native-2026-12`）

**新增公开 API**（新顶层库 `include/ch-cache/**` · namespace `ch::ch_cache`；保护面零改动）：

- `include/ch-cache/ch_stream_i_cache.h`：`ChStreamICache`（I 腿只读）·
  `include/ch-cache/ch_stream_d_cache.h`：`ChStreamDCache`（D 腿读写）—— stream-native cache，
  canonical MemMapped 双边端口（上游从端 / 下游主端）+ 根级 `rst_n`；write-through · 单拍 fill ·
  单 outstanding · 窗口旁路 · 窗口子集 constexpr 助手。
- `include/ch-cache/ch_cache_config.h`：配置 / 几何 / 窗口助手 / 编译期守卫 token。
- 新增 capability `ch-cache-stream-semantics`（`openspec/specs/ch-cache-stream-semantics/spec.md`）。
- 判据：`tests/test_ch_cache.cpp`（双后端 · `verilator_e2e`）+ 编译负例 TU；新增护栏
  `scripts/verify_ch_cache_no_cpu_dep.sh`（双向零依赖 + `.d` 闭包 + `--self-test`），登记 `ci.yml` /
  `.rddf/checks/guard-reachability.md` / 根 `AGENTS.md §护栏索引`；字段契约表增 `core:ch_cache` 行；
  `rst_n` 登记表增两行；计数锚点 `CTEST_TOTAL` lib 360 → **368** · `VERILATOR_E2E_TOTAL` lib 92 → **93** ·
  `DUAL_BACKEND_PARITY_TOTAL` 79 → **80** · `DUAL_BACKEND_PARITY_PAIRS` 377 → **382**。

## 2026-12-22 — **ch-cpu ↔ canonical MemMapped 单拍桥**（ADR-098 D2 · change `ch-cpu-mem-bridge-2026-12`）

**新增公开 API**（`include/cpu/**`、`include/interconnect/**`、`include/chlib/**`、
`include/core/**`、`src/**`、既有 examples 零改动；`include/ch-cpu/**` 的既有头 / 类名 /
端口面 / 常量零变化）：

- `include/ch-cpu/core/mem_bridge.h`：`ChCpuMemBridge<AW, IDW, DW, SW, kWriteCapable>`
  （namespace `ch::ch_cpu`）—— CPU-profile PacketChannel（A / DW / R）↔ canonical MemMapped
  （`rd_req` / `rd_beat` / `wr_addr` / `wr_beat` / `wr_resp`）的单拍桥：映射真值表**逐条显式登记**
  （禁按值透传 opcode）、`norm(resp, corrupt)` 与 `bad == (status != Okay)` 恒等、
  `R.tag` 由桥**锁存的请求 tag 回填**（不透传下游 id ⇒ 无 ID 协议恒 0 也安全）、读写响应合流为
  单一 R（**读优先** + 写 1 深保持）、`rd_beat.last != 1` ⇒ **显式失败应答**（SlaveErr · data=0 ·
  bad=1）+ `opcode_err` 单拍脉冲；违例帧 / 孤儿写数据**本地消费**（不发起事务 · 不等 R ·
  不合成错误应答包）；I 腿只读特化（`kWriteCapable=false`）**不暴露 DW 输入**且写通道全 tie 0。
- 新增 capability `ch-cpu-mem-bridge`（`openspec/specs/ch-cpu-mem-bridge/spec.md`）。
- 判据：`tests/test_ch_cpu_mem_bridge.cpp`（21 用例 · 5 个双后端 pair · 含两腿装配断言）+
  3 个模板宽度编译负例 TU + 1 个正例对照 ⇒ 新增 5 个 ctest 条目；计数锚点
  `CTEST_TOTAL` lib 355 → **360**、`VERILATOR_E2E_TOTAL` lib 91 → **92**、
  `DUAL_BACKEND_PARITY_TOTAL` 78 → **79**、`DUAL_BACKEND_PARITY_PAIRS` 372 → **377**。

## 2026-12-21 — **ch-cpu ISA 无关内核分层（`core/` + `riscv/`）+ 首期缺口收口**（ADR-097 · change `ch-cpu-isa-independent-core-2026-12` · change `ch-cpu-stream-native-gap-closure-2026-12`）

**新增公开 API**（无破坏性变更；`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`src/**`、
`include/{chlib,core,bundle,utils}/**` 零改动）：

- `include/ch-cpu/core/**`：ISA 无关通用微架构模板（`ChPcRegT` / `ChRegfileT` /
  `ChFetchUnitT` / `ChDataUnitT` / `ChHazardT` / 5 个 `Ch*StageT` / `ChCpuCoreT` + 通道契约）；
- `include/ch-cpu/riscv/**`：RV32I 适配器（`Rv32iIsa` / payload / decoder / ALU / CSR /
  `Rv32iExceptionUnit` / mem-map / 兼容门面）；
- 旧 14 个 `include/ch-cpu/*.h` 根头保留为转发/兼容层（旧类名 / 默认实例名 / 端口面 / 常量
  `kChCpuOp*` / `kAlu*` / `kCsr*` / `kPcReset` / `kCause*` 等保持可用）；`tests/**` 与
  `examples/ch-riscv-mini/**` 零改动即可编译运行；官方 40 镜像 `cycles`/`retired` 逐值不变。
- **首期缺口收口**（gap-closure）：slave 模型 early-DW 暂存槽 + 孤儿 DW 观测脉冲（D7 R6）·
  `ChCpuAdapter::slave_forward_out` 返回 `ch_bool` 拒收 `len!=0`/`last!=1`（字段集零变化）·
  半笔写 + 复位 / tag 回绕上界用例 · `valid` 不组合依赖 `ready` 机判 · R7 共享 RAM 单拍 R 仲裁；
  `test_ch_cpu` 30 用例 / 1594 断言、`tb_ch_riscv_mini` checks=27 fails=0、官方 8 片全绿。
- 无新增 ctest target / 测试计数锚点不变。

## 2026-12-20 — **ch-cpu stream-native RV32I 微架构 + `examples/ch-riscv-mini`**（ADR-096 · change `ch-cpu-stream-native-2026-12`）

**新增公开 API**（独立第二条 RV32I 微架构权威；与旧 `include/cpu/**` 并行，零 `#include` /
零链接符号依赖 `include/cpu/**`）：

- `include/ch-cpu/**`：stream-native RV32I 5-stage 微架构（`ChCpuDecoder` / `ChCpuAlu` /
  `ChCpuRegfile` / `ChCpuHazard` / `ChCpuCsr` / `ChCpuException` / `ChCpuPc`、
  `ChFetchUnit` / `ChDataUnit`、`ChCpuPorts` / `ChCpuAdapter`，namespace `ch::ch_cpu`）；
  对外总线面 = canonical `PacketChannel`（A / DW / R 三通道 `ch_stream`，CPU profile opcode `kChCpuOp*`）。
- 新增示例 `examples/ch-riscv-mini/`（`ch_riscv_mini_top.h` + 驱动 `tb_ch_riscv_mini.cpp`）；
  新护栏 `scripts/verify_ch_cpu_no_cpu_dep.sh` / `scripts/verify_examples_ch_cpu_emit.sh`。
- 首期边界（ADR-096 D5）：单拍 / 单 outstanding / 无预取 / 无 forwarding / 无分支预测 / 无 cache /
  无中断；`MRET` 延后、错误仅观测口、组件/示例判据单后端 interpreter（无 Verilator 双后端 parity）。
- 旧线零改动：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`src/**`、
  `include/{chlib,core,bundle,utils}/**`、`examples/riscv-mini/tests/riscv-tests/**`。

## 2026-12-18 — **通用互连层真实协议适配器 + examples/interconnect 示例集**（ADR-094 / ADR-095 · change `interconnect-real-protocol-adapters-and-examples`）

**新增公开 API**（新层独立并行；`include/chlib/**`、`include/core/**`、`include/bundle/**`、`include/axi4/**`、`src/**`、`include/interconnect/{core,canonical}/**`、`examples/stream-*` 零改动）：

- 11 个真实协议 L2 适配器（`Ports + Adapter`）：`axi4_full`、`axi4_lite`、`apb`、`wishbone_classic`、
  `wishbone_pipelined`、`ahb_lite`、`avalon_mm`、`tilelink_ul`、`tilelink_uh`、`tilelink_c`、`chi`
  （`include/interconnect/proto/<proto>/`）；共享 `tilelink_mm_core.h` 与两侧错误门 `l2_err_gate.h`。
- `PilotMemAdapter::WSkid` 改为必填 `rst_n`（复位时 flush skid 存拍；`pilot_mem`/`dual` 调用点同步）。
- 12 协议示例集 `examples/interconnect/`（`<proto>_example_top.h` + `tb_<proto>_example.cpp`，
  含既有 `axi4_stream`）；新护栏 `scripts/verify_examples_interconnect_emit.sh`（emit-only smoke + `--self-test`）。
- 字段契约表 `.rddf/checks/interconnect-adapter-field-contracts.md` 扩至 11 协议；
  `interconnect-canonical-fields.md` 增 PacketChannel opcode 命名空间小节；
  `interconnect_protocol_isolation.py` / `interconnect_field_contracts.py` 派生白名单与 R4/R5 校验。
- 新测试 11 个协议测试 + 11 个 dual pair + 14 个编译负例/正例对照 + 11 个协议示例登记
  （`CH_TRACKED_EXAMPLE_TARGETS` 35→47 · `examples-rtl-sim-exclusions.tsv` 12→24）。

## 2026-12-18 — **通用可插拔互连层 P0**（ADR-092 / ADR-093 · change `generic-interconnect-architecture-2026-12`）

**新增公开 API**（独立并行新层；既有 `stream-bus` / `include/axi4/**` / `include/chlib/**` / `src/**` 零改动）：

- 聚合头 `include/interconnect.h`（`window_desc.h` + `canonical/**` + `core/**` + 三个 pilot 适配器）。
- 三族规范 profile：`MemMapped` 五条规范流（`rd_req`/`rd_beat`/`wr_addr`/`wr_beat`/`wr_resp`）、
  `StreamLink`（`ch_stream<StreamLinkBeat>`，TLAST 强制 + 可选 sideband）、
  `PacketChannel`（每通道 payload + 强制 `dst`/`opcode`/`last` + 可选 `ExtraHeader`）。
- L1 协议无关 Core：`MemMappedCore`（静态译码 / per-slave 串行 / framing 锁 / DECERR / 公平仲裁）与
  `PacketChannelCore`（每通道独立缓冲）。
- L2 pilot 适配器：`pilot_mem`（合成 MemMapped 协议，非 AXI4；W-before-AW skid）、
  `axi4_stream`（真实 AXI4-Stream；TLAST 强制）、`pilot_noc`（自定义 NoC 合成协议；`ExtraHeader` 透传）。
- 两张登记表 `.rddf/checks/interconnect-{canonical-fields,adapter-field-contracts}.md`；
  新护栏 `verify_interconnect_{protocol_isolation,field_contracts,window_guard}.sh`；
  R8b 扩至 `include/interconnect/**`；窗口守卫 G5 多根；双后端 parity 与宽 payload 产物面 lint 用例。

## 2026-12-17 — **ch_flow ↔ ch_stream 转换 API 收口**（`include/bundle/flow_bundle.h`）

- 新增 `ch_flow<T>::toStream(const ch_bool &ready)`（显式 ready，保留反压语义）
  与 `ch_flow<T>::fromStream(const ch_stream<T> &)`（只取 payload / valid，丢弃 ready）。
- `ch_flow<T>::toStream()` 无参重载保留（ready 恒 1），文档明确标注「仅下游永不反压时可用」。
- `flow_bundle.h` 补齐自包含 include（`bundle/stream_bundle.h`），并补 Flow 无反压语义说明。
- 新增双后端 parity 测试 `tests/test_ch_flow_dual.cpp`（3 个 pair：显式 ready / 无参 ready 恒 1 / fromStream 丢弃 ready），
  `tests/test_ch_flow.cpp` 补图结构 / 返回类型断言；`samples/stream_flow_basic_example.cpp` 补转换示例与自检。

## 2026-12-17 — **文档：Stream 组件与复杂设计组合指南**（`docs/usage_guide/07-stream-components.md`）

新增用户使用指南 `07-stream-components.md`：`ch_stream<T>` 基本模型与方向/查询方法、
ready 归属与接线纪律（`as_master()` / `<<=` / 形态 E / FIFO 例外）、全套 chlib stream
组合子速查与分组用法（FIFO/flush · pipe · fork/join · mux/demux 与 safe-select ·
arbiter 策略/引擎 · width adapter · 过滤变换 · transaction · StreamBuilder · Bundle payload）、
复杂设计组合范式、陷阱表、验证与调试入口。同步更新 `docs/usage_guide/README.md`、
`docs/README.md`、`docs/DOCUMENT-ARCHITECTURE.md`、`README.md`、`READING-GUIDE.md`、
`QUICK_REFERENCE.md` 的索引与计数（用户指南 6 篇 → 7 篇）。

## 2026-12-16 — **chlib stream 接口组件库缺口补全**（ADR-091 · change `stream-interface-gap-remediation-2026-12`）

**用户可见变更**（公开 API 新增 + dated 行为订正；`stream-bus` 产品线与 `include/axi4/stream_interconnect*` 零改动）。

### Added

- `ch_stream::isFree()` / `ch_stream::queue<DEPTH>()`；`sync_fifo` / `stream_fifo` / `stream_queue`
  支持任意 `DEPTH >= 1` + 末尾可选 `flush`（取代 ADR-045 §2.3 的 2 的幂约束）。
- Bundle payload 支持（`bundle_base` + `CH_BUNDLE_FIELDS_T`，pack/unpack）：
  `stream_fifo` / `stream_queue` / pipe 族 / `stream_mux` / `stream_demux` / `stream_fork` /
  `stream_join` / `stream_join_combine` / `stream_arbiter_*`。
- 参数化仲裁引擎 `stream_arbiter_engine`（策略 × 锁）+ `stream_arbiter_lower_first` /
  `stream_arbiter_sequential_order`；safe-select `stream_mux_with_select` /
  `stream_demux_with_select`；`stream_join_combine`；`stream_transaction_extender` /
  `stream_transaction_counter`；width adapter `stream_width_order` + `ORDER`/`PADDING` 模板参。

### Changed（dated 行为订正）

- `stream_arbiter_round_robin` stall 期选中/payload 稳定（`last_grant` 仅在 `output.fire` 推进）·
  `stream_join` ready 门控（`output.ready & AND_{j≠i} valid[j]`）· `stream_s2m_pipe` 补 1 深度
  skid buffer · width adapter 非整数倍宽度默认 `static_assert` 拒收（`padding=true` 显式允许）·
  `stream_fork(..., false)` 改为真异步（取代 ADR-057 D2 的建图期拒绝）。
- 详情：`docs/adr/ADR-091-stream-interface-gap-remediation.md`；capability 契约见
  `chlib-stream-semantics` / `chlib-stream-ready-ownership` / `chlib-stream-arbitration`。

## 2026-12-13 — **层次化两形态交付的证据义务落地**（ADR-089 · change `hier-delivery-evidence-2026-12`）

判据面 + 门义务载体。**公开 API 零变化**（只改护栏、检查脚本、文档与 spec）。

- **R8′ 扩到 4 个交付单元**：`scripts/verify_hierarchical_rtl.sh` 的「顶层端口表 == 手推期望集」
  从 **1**（`riscv-mini`）扩到 **4 个 `kind=hier` 单元**（+ `riscv-full-soc` / `stream-full-soc` /
  `stream-mini`）；手推 tuple 落 `scripts/lib/hier_r8p_expectations.py`（每条带推导指针），
  比对器 `scripts/lib/hier_r8p_compare.py`（未知 target fail-closed）。
- **覆盖守恒 + 路由自证**：tuple 键集合 == tsv `kind=hier` 行集合（**双向**）+ `REGISTERED_HIER`
  锚点等值；每个单元各有一条判定输出（新增单元不写 tuple ⇒ 当场红，不静默跳过）。
- **判别力**：`--self-test` **11 → 16** 条投毒（新增：tsv 删行 / 发射器缺失点名 / 单单元宽度被改）。
- **成本**：`verify_hierarchical_rtl.sh` **14 s → 25 s**（多 3 个 emitter）。
- **门义务载体**：`.rddf/checks/stream-soc-integration-gates.md` 增 `GATE: G3c` + `EVIDENCE:` 行；
  发射层路径（`src/hierarchy_*.cpp` / `codegen_verilog.cpp`）命中 **G3b + G3c**（分类器 self-test 6 → 7）。
  人读模板 = `docs/developer_guide/patterns/HIERARCHICAL-DELIVERY-EVIDENCE.md`。
- **spec**：`openspec/specs/examples-rtl-sim-coverage/spec.md` 新增交付证据 Requirement（生效 2026-12-13）。
- **Fixed（guard 假红）**：`scripts/lib/docs_link_scope.py` 的文档扫描排除 `.rddf/state/` ——
  归档留下的 `.rddf/state/spec-backup/<change>/<cap>/spec.md` 是仓外**唯一**份 `spec.md` ⇒
  裸文件名引用（如 `spec.md:492`）会解析到它 ⇒ 行号越界**假红**（本地态；CI 不受影响，但会卡本地跑门）。

## 2026-12-14 — **stream 挂载点清单的端口面核对**：6 行 `todo` 核销 + 漏登记补登 + 判据常驻化

判据面（`stream-soc-integration-gate-2026-12` 的 P3-② 前置）。**公开 API 零变化**。

- **核销**：`.rddf/checks/stream-ip-inventory.tsv` 的 6 行 `verified=todo`（stream-full-soc 的
  `s0` / `itcm_slave` / `srcslave` / `dma` / `dma_regs` / `l2`）⇒ 逐条核对**源码级**端口面
  （名 × 方向 × 位宽 + tie 位宽 + 无未接线 input）⇒ **全部 `verified=prod`**。
- **补登**：核对暴露**第三个 `TcmAxiSlave` 实例 `dtcm_slave`（引擎腿 s1）整行缺失**
  ⇒ 已补 `s1` 行 ⇒ ⇒ 挂载点数 5 → 6 ⇒ ⇒ **「人口为零」此前只核了 5/6**。
- **口径订正**：`leg` 列此前**混着引擎腿名与实例名** ⇒ 现在写死为
  「依附的端口面/引擎腿（`m0`/`s0`/`s2`/`axil` …）或顶层实例名（不经腿时）」，实例名一律写进 `reason`。
- **判据常驻化**：新增 `scripts/lib/stream_ip_portface_check.py` ⇒ 作为既有护栏
  `verify_examples_rtl_sim.sh` 的 **⑪ 第 ⑤ 条**（**不新建 `verify_*.sh` 入口** ⇒ 免掉
  `ci.yml` + `guard-reachability` 登记成本）⇒ 覆盖：方向 / 位宽 / 未接线输入 /
  **覆盖守恒**（引擎腿挂载点 MUST 登记）/ 行映射（防编造）· fail-closed（类型表缺项 ⇒ 红）。
- **判别力自证**：`--self-test` 6 条投毒（漏登记 / 编造行 / 方向反 / tie 位宽 / 未驱动 / 类型缺项）
  各自必红 + 基线绿 + 还原复绿 ⇒ 已接进 `verify_examples_rtl_sim.sh --self-test`。

## 2026-12-14 — **主 spec 的交付证据义务升级为常驻判据**（ADR-089 载体 · ⑪ 第 ⑥ 条）

判据面。**公开 API 零变化**。

- **⑥ 规则**：`scripts/lib/stream_ip_inventory_check.py` 新增第 ⑥ 条 ⇒ **主 spec 内联的 hier target
  名集合 == `.rddf/checks/examples-rtl-sim-targets.tsv` 的 `kind=hier` 集合（双向）**
  ⇒ 提取口径 = Requirement 正文里形如 `xxx-hier` 的 token（**与 tsv 独立** ⇒ 双向等式才有判别力）。
  失败方向：**spec 少内联**（⇒ tsv 有、spec 无）/ **spec 多内联**（⇒ spec 有、tsv 无）/ Requirement 缺失
  （fail-closed）/ `REGISTERED_HIER` 锚点与实际行数不符。
- **判别力自证**：`stream_ip_inventory_check.py --self-test` ⇒ ⑥ 的 4 条投毒（spec 多一个名 /
  spec 少一个名 / tsv 多一行 / Requirement 被删）各自必红 + 基线绿 + 还原复绿；
  并**委托** ⑤ 端口面子套件（6 条投毒）⇒ 单点入口覆盖 ⑪ 的两条新规则。
- **接入既有门**：挂在 `verify_examples_rtl_sim.sh` 的 ⑪ 内 ⇒ **不新建 `verify_*.sh` 入口**
  ⇒ 无需 `ci.yml` + `guard-reachability` 登记。

## 2026-12-06 — **full 线 SoC 接入 SoC 级 L2 + 私有 DRAM**（C-B6 b2/b3）

change `rv32i-full-l2-dram-2026-12`（**b2/b3** 批）。**功能新增**（内存段可达）
⇒ ⇒ **顶层端口面 9 根逐字不变**（ADR-077 D3）。

- **SoC 级 L2**（`examples/riscv-full-soc/src/full_soc_l2.h` · `FullSocL2` · **example-local** ⇒
  公开面**零增长**）：**write-through · 无 dirty · 16 B 行（4×32 bit）· 16 KiB（1024 行）·
  直接映射（段等容 ⇒ 无替换）· 单 outstanding** ⇒ ⇒ 接在互连 **s3 = 内存段（w3 = `riscv::kDram`）**；
  下游 **私有直连 DRAM**（不经 m2/m3 · ADR-086 D2）。行有效性用 **`{valid, gen}` 复位代**机制
  （`ch_mem` 不可复位 ⇒ 复位期 `gen` 自增 ⇒ 陈旧行自动失效）；写穿 ⇒ 写必作废缓存行。
- **私有 DRAM**（`Rv32iFullSocTop` 内联 `ch_mem` · 4096 字 = 16 KiB）：**只**由 L2 私有下游口 +
  装载通道访问 ⇒ ⇒ 不是互连从口。**装载通道**（`prog_*` 绝对字节地址 · 与 I-TCM 同一张表译码）
  在装载期（L2 复位）**直写 DRAM 记忆体** ⇒ ⇒ 装载后无陈旧行（ADR-086 D2 / V9）。
- **行为**：内存段（`0xF001_0000`）的读写经 D/I-L1 → 互连 m0/m1 → **s3（L2）→ 私有 DRAM** 可达且正确；
  **w2（`0xF000_0000`）预留语义不变**（s2 仍 tie 0）⇒ ⇒ 未映射地址仍由互连 DECERR 应答。
- **产物面**：层次化 module 集 **17 → 18**（新增 `FullSocL2`）⇒ ⇒ 根端口面 / 其余 module 逐字不变。
- **验证**：组件级判据 J1–J6（`tests/test_full_soc_l2` · **41 断言**）· SoC 级「经 CPU 经 L2 读回
  装载值 + 未装载读 0」双后端（`tests/test_full_soc_dual_parity` 新增 TEST_CASE · **每后端 310 断言** ·
  逐拍根端口全等）· 6 条变异各自转红（写失效 / 提前应答 / 填充错位 / 复位代冻结 / 装载不写 DRAM /
  r_off 行号）。

## 2026-12-07 — **C-B6 b4：修 L2 写通路的 AW 偏移未锁存 + 补 store 方向判据**

change `rv32i-full-l2-dram-2026-12`（**b4** 批）。**缺陷修复**（实现缺口 F1）
⇒ ⇒ **顶层端口面 9 根逐字不变**（ADR-077 D3）· **公开面零增长**（L2 = example-local）。

- **缺陷 F1（写穿落到错误地址 + 作废错误的行）**：`FullSocL2` 的 `w_addr`（**唯一源**）只在接受
  写 beat 时前进（`w_beat_off + 4`）⇒ ⇒ **AW 握手时不锁存 AW 偏移** ⇒ ⇒ 在 **异拍**形态下
  （= **生产形态** · D-L1 的 `w_hold` ⇒ W 晚一拍）`w_beat_off` 取**陈旧**值 ⇒ ⇒
  ① 写落到**段首**（`0x00`）而非目标地址 ② 且**作废错误的行** ⇒ ⇒ 目标行**永不作废**
  ⇒ ⇒ 后续读命中**陈旧副本**（真陈旧读）。
- **修法 = 相位无关的**不变量**（不是「写法」）**：`w_addr` 语义改为「**下一个**将被接受的 beat 的
  段内字节偏移」⇒ ⇒ `aw_fire` 时 = 本事务 AW 偏移（**同拍**再收一个 beat ⇒ +4）/ `w_fire` 时 =
  当前 beat + 4 ⇒ ⇒ 不变量「`w_beat_off` == 本事务 AW 偏移 + 4 × 已接受 beat 数」对
  「同拍 / 异拍 / 单 beat / 多 beat」**同时**成立 ⇒ ⇒ `w_beat_off` → `w_index`（写失效）与
  `mem_addr`（下游地址）**同源**自动正确（**唯一源** = `w_addr` ⇒ 不需要分别改派生表达式）。
- **判据（组件级 · 新增 2 条）**：`test_full_soc_l2` 新增 **J7**（**异拍** 4-beat ⇒ 4 个 beat 落点
  MUST = `0x40 / 0x44 / 0x48 / 0x4C`）与 **J8**（**异拍** @ **非零偏移** `0x40` ⇒
  「读 → 异拍写 → 再读」⇒ MUST **重取** 4 笔且得写后的新值 ⇒ ⇒ 对「未修」与
  「**只修地址不修作废**」**双向转红**）⇒ ⇒ 组件级 **41 → 65 断言 / 3 → 5 用例**。
- **判据（SoC 级 · 新增 1 条）**：`test_full_soc_dual_parity` 新增 TEST_CASE
  `Rv32iFullSoc - DramStoreDualParity`（**store 方向端到端**：CPU `sw` → 内存段（w3）→ 互连
  s3（= L2）→ 私有 DRAM ⇒ ⇒ 随后的 `lw` 读回同值 ⇒ ⇒ 读回值经 `bne` **接进控制流** ⇒ ⇒
  **终值写回计数 == 5**（失败路径 4）⇒ ⇒ 判别力来自**终值计数**（**不是**双后端 parity ——
  两后端同源 ⇒ 同构缺陷一致地错 ⇒ parity 对该缺陷**结构性恒绿** ⇒ 实测：未修树上 300 条 parity
  断言全绿而终值计数那 2 条红）⇒ ⇒ 文件 **620 → 930 断言 / 2 → 3 用例**。
- **变异（新增 1 条 + 1 条负向对照 · 各自实测转红）**：**M7**（去掉 `aw_fire` 锁存项 ⇒ **J7** 红；
  且 **J1**（同拍）仍绿 ⇒ ⇒ 它是**生产形态专属**变异）· **半修负向对照**（只把 `mem_addr` 改成用
  `aw_off` 而**不动**唯一源 ⇒ **J1 / J7 / J8** 红）⇒ ⇒ 既有 **M1**（写失效）在**生产形态**下首次
  具备判别力（**J4** + **J8** 双红）。
- **登记面**：CI 锚点**不变**（无新增 ctest target / 无新增测试源文件）⇒ ⇒ 断言数与实测耗时
  在 `runtime-budget-registry.tsv` / 本文件**同批重算**。

## 2026-12-07 — **C-B6 b4 补审收口**：ADR-086 补审派生的 N1 / 偏移读 / 等容断言

change `rv32i-full-l2-dram-2026-12`（**b4** 批 · 补审收口）。ADR-086 补审（oracle `REJECT·2 BLOCKER` 已修 →
critic `APPROVE_WITH_CONDITIONS·无 BLOCKER`）派生三项 `FullSocL2` 实现缺口与四类 spec/AC 条款
⇒ ⇒ **顶层端口面 9 根逐字不变** · **公开面零增长**（L2 = example-local）。

- **N1（同拍 AW+AR 双接受 ⇒ 缓存行静默损坏）**：`ar_ready` 原为 `!busy`，`busy=0` 拍上
  `aw_ready`/`ar_ready` 同高 ⇒ 下一拍写 + 填充同真 ⇒ `mem_addr` 写优先 ⇒ 填充 beat 静默丢弃而
  `fill_beat` 自增 ⇒ 行静默损坏。**修**：`ar_ready <<= !busy & !aw_fire`（**接受互斥** · ADR-086 D2）⇒
  判据 `test_full_soc_l2` **J9**（同拍 AW+AR ⇒ `aw_ready`/`ar_ready` MUST NOT 同拍为高 · 写完成后 AR 不永久饥饿）。
- **⑨（偏移读静默返回行首字）**：读供数原用 `r_beat`（从 0）⇒ `ar_off[3:2]≠0` 时返回行首字（违反
  ADR-086 D2）。**修**：新增 `r_lane` 寄存器锁存 `ar_off[3:2]`，`r_data` 下标 = `r_index*4 + bits<1,0>(r_lane+r_beat)`
  ⇒ 行内偏移供数。判据 **J10**（单 beat 读 @ 偏移 8 ⇒ 得行内 word 2 = `pattern+2`，非行首字）。
- **⑧（等容不变量无编译期联系）**：`full_soc_l2.h` 加 `static_assert(kCacheWords*4 == riscv::kDramBytes)` +
  `static_assert((1u<<kOffsetBits) == riscv::kDramBytes)` ⇒ 段/DRAM/L2 不等容即编译失败（ADR-086 D1）。
- **spec / AC 回填**：capability `rv32i-full-memory-bus` 的 write-through 场景补「副本新鲜度 / 接受互斥 /
  burst 形态 / `prog_*` 仅装载期」；`proposal.md` **AC3** 扩为覆盖 B1/B2（副本新鲜度 / 接受互斥 / AW-W 异拍 /
  写后同址读回），点名 J1/J7/J8/J9/J10。
- **判据**：`test_full_soc_l2` 组件级 **65 → 72 断言 / 5 → 7 用例**（+J9 +J10）；`test_full_soc_dual_parity`
  930 断言 / 3 用例**不变且全绿**（非并发、行基址刺激下行为与既有逐字相同）。
- **变异（各实测转红 → 还原复绿）**：M9（`ar_ready` 去掉 `!aw_fire` ⇒ **J9** 红）· M10（`r_data` 回到 `r_beat`
  ⇒ **J10** 红）。
- **登记面**：CI 锚点**不变**（无新增 ctest target / 测试源文件）⇒ `runtime-budget-registry.tsv` 的
  `test_full_soc_l2`（J1–J10 · 72 断言 / 7 用例 · ~1.0 s）同批更新。

## 2026-12-06 — **full 线 SoC 根的运行期装载口改用绝对字节地址** + 地址表扩段（C-B6 b1）

change `rv32i-full-l2-dram-2026-12`（**b1** 批）。**行为变更**（运行期装载口的**地址语义**）
⇒ ⇒ **顶层端口面 9 根逐字不变**（ADR-077 D3）⇒ ⇒ 无新增端口。

- **改了什么**：`Rv32iFullSocTop` 的 `prog_addr` 由「**I-TCM 内的字索引**」改为
  「**绝对字节地址**」⇒ ⇒ 装载目标由**同一张地址表**译码（I-TCM 段 ⇒ I-TCM · 主存段 ⇒ **DRAM**）
  ⇒ ⇒ 裁决载体 = `.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md` §1
  （Q1 = ①′ · 用户 2026-12-03 采纳）⇒ ⇒ 根端口面 **9 不变**（**不触** ADR-077 D3）。
- **地址表扩段**（**公开面新增**）：`riscv::kDram`（`0xF001_0000` · **16 KiB** · 路由到 **s3 = L2**）·
  `riscv::kReserved`（`0xF000_0000` · 4 KiB · **预留** ⇒ s2 tie 0）· `riscv::kDramBytes` ·
  `riscv::in_dram(uint64_t)` ⇒ ⇒ **地址由 ADR-086 D1 钉死**（禁别处手写）⇒ ⇒ 窗口表由它**派生**
  （`full_soc_interconnect_map.h`）⇒ ⇒ 既有段（w0 / w1 / MMIO）**逐字未动**。
- **迁移指引**：驱动 SoC 根 `prog_addr` 的调用方 MUST 改为 `riscv::kItcm.base + 4 × 字索引`
  ⇒ ⇒ **沿用字索引者会静默把固件装丢**（装载被丢弃 ⇒ 程序跑 NOP ⇒ 表现为「计数为 0」）
  ⇒ ⇒ ⚠️ **核级 harness 的同名 `prog_addr` 不在此范围**（harness 自有字索引 ⇒ 本次**不改**）。
- **中间态（如实登记）**：b1 批只接 **I-TCM 段**；主存段**已在窗口表里**但 **s3 仍 tie 0**
  ⇒ ⇒ 访问主存段 = 「**路由到 s3 但无任何响应**」（**不是** DECERR）⇒ ⇒ 由
  `examples/riscv-full-soc/tests/test_full_interconnect.cpp` 的 **U8** 钉住
  ⇒ ⇒ **L2 与 DRAM 在 b2/b3 批接上**（ADR-086 D1/D2）。
- **验证**：全量重建 0 error（改动文件 0 warning）· 全量 `ctest -LE perf` **287/287**（2441 s ·
  `verilator_e2e` 88 条）· 定向复测 4/4 · **U8 单跑 5 断言全过** · `run_all_ported_tests`
  **30 PASS / 0 FAIL** · `verify_examples_rtl_sim` **PASS（20 项）** · 公开面 / 锚点 / 产品线 /
  端口命名 / 文档链接 / 断言质量 / openspec delta 护栏全绿。

## 2026-12-06 — **full SoC 根端口面的产物级路由判据**（C-B7 p2/p3）

change `rv32i-full-interconnect-parity-2026-12`。**只加判据** ⇒ ⇒ 产品面**零变更**
（无新增公开符号 · 无行为变更）⇒ ⇒ 迁移 = **无**。

- **为什么需要**：full 线 SoC 根的端口面只有 **9** 根（框架 2 + 根自有 7 · ADR-072 D1）⇒ ⇒
  「地址命中哪个从口」在根端口面**不可直接观测** ⇒ ⇒ 此前该行为**只在互连层**有判据
  （`examples/riscv-full-soc/tests/test_full_interconnect.cpp` 的 U1–U7 + 库层
  `tests/test_axi_interconnect_4x4.cpp` 的 **23** 对双后端用例）⇒ ⇒ 缺一条**产物面**
  （解释器 vs Verilog 产物）的等价判据。
- **判据形状**（Q1 = ① 的裁决边界：**码值 / ID 回显 / `rlast` 归互连层**，根端口面只判
  「命中侧闭环」+「未映射侧活性」）：**13 字固件** —— 哨兵 `0xDEADB5A5` 写入 D-TCM → `lw` 读回 →
  `bne` **控制流判别**（写回 **9**；读回错 ⇒ **8**）；`0x9000_0000`（**未映射**且**非 MMIO**）的读
  触发 **DECERR** ⇒ 程序**必须继续**（第二条 store ⇒ **2**；挂死 / trap ⇒ **1**）。
- **载体**：新 ctest `test_full_soc_dual_parity`（**hand-crafted 双后端**：同一 `TEST_CASE` 内
  2×`ch_device` + 2×`Simulator`，interpreter vs verilator **逐拍**比对 3 个根端口可变量 ——
  `DUAL_BACKEND_TEST_PAIR` 宏不支持跨后端逐拍 diff）+ 产品 TB（C++ 与手写 `.sv` **各自**手推
  同一组字面量）⇒ ⇒ 扁平 + 层次化两形态各 `checks=8 fails=0`。
- **判别力自证**：窗口表 base 错开（+0x4000）⇒ 写回 8（**只** C5 红）· 段序错位 ⇒ 零事件
  （C4 + C5 红）⇒ ⇒ 还原 + 重建**复绿**；产物面 M1/M2/M3 复测 3/1/1 红。
- **登记面 / 锚点**：`CTEST_TOTAL` riscv-full **6 → 7** · `VERILATOR_E2E_TOTAL` riscv-full
  **0 → 1**（full 线**首次**有 verilator 覆盖）· `DUAL_BACKEND_PARITY_TOTAL` **73 → 74**
  （`..._PAIRS` **339 不变** · 该用例不含 macro 调用）· `EXAMPLES_TEST_SOURCES` riscv-full **6 → 7**。
- **验证**：全量 `ctest -LE perf` **287/287**（2556 s · `verilator_e2e` **88** 条）·
  `run_all_ported_tests` **30 PASS / 0 FAIL** · `verify_examples_rtl_sim` **PASS（20 项）** ·
  `verify_example_test_wiring` **PASS** · 其余护栏（锚点 / 双后端 parity / 端口命名 / 断言质量 /
  产品线 / 预算登记表 / 公开面 / openspec delta）全绿。

## 2026-12-05 — **CI**：runner 迁到 Ubuntu 24.04 + 编译器统一 g++-14 + Debug leg 不再跑 RV32I official suite + 3 条边际预算

change `ci-runtime-u2404-2026-12`。六块改动都是 CI 与构建配置面，**不改任何测试的通过条件**（断言 / SKIP / 期望值）。

**A. runner `ubuntu-22.04` → `ubuntu-24.04`**

- 8 处（matrix + 2 include + 7 `runs-on`）· LLVM 源 6 处 `jammy` → `noble`
  （noble main 只有 llvm-18；`apt.llvm.org/noble/.../llvm-toolchain-noble-22` 实测 200）
- **删除 `zlibc`**（3 处 install 行）：noble **无此包**（`packages.ubuntu.com/noble/zlibc`
  ⇒ "No such package"）⇒ 原样迁会**直接装不上**；且它不提供 zlib 头（历史遗留）
- 编译器（g++ 版本 / PPA）见下方 **D** 块 —— 迁移时发现原 fallback 只改了 `GXX_BIN`、
  漏了 `GCC_BIN`（`gcc-12` + `g++-14` 错配），最终整体改为统一 `g++-14`
- ccache cache key 加 `u2404`：`runner.os` 两版都是 `Linux`，不分桶会把 22.04 的条目
  恢复进 24.04（不会错命中，但白恢复 + 占配额）
- 顺带：24.04 自带 ccache **4.9.1** ⇒ 「4.5.1 把 `-MT` 算进哈希」这个缺陷**根因消失**
  （钉死 4.14.4 的 step 仍保留，作为可复现性手段）

**B. Debug leg 不再跑 RV32I official suite（每轮省 ~30 min）**

- `Run tests` 的 `-E` 按 matrix 分支：**仅 Debug** 追加 `test_rv32i_official_suite_`；
  **Release 不变**（逐字保留原值，仍跑全部 4 组）
- **判据依据（实测）**：`-O0 --coverage`（`g++-13`/`gcov-13` 同版本 —— 这是**测量用**工具链，
  与 CI 编译器无关 · **无 `NDEBUG`**）
  测库内 **55 条 `assert()`** —— 官方套件 g1/g2/g4 覆盖 **0 / 55**
  （`include/cpu/**` 与 `src/**` 无 `assert()`，55 条全在 `include/bv/**`）
- 代价（已登记）：RV32I 一致性测试不再以 `-O0` 跑；Release `-O2` 仍全量执行同一套

**C. 三条边际测试的 Debug 预算（2 条抬到 600 s；1 条新增 600 s 上限）**

- `test_rv32i_stall_integrity`（153.3 s）· `test_full_mmio`（172.7 s）：原本就**显式**
  `TIMEOUT 300`，在 run `47311840577` 上 `Timeout 300.01` 翻红；同批测试耗时同比放大
  **2.15×**（整机慢，非回归）⇒ 按 ADR-085 D2 登记抬到 600（`raise-with-registration` ·
  `review_by=2026-12-24`）。
- `test_rv32i_mem_backpressure`（124.6 s）：**原无 TIMEOUT 属性**（`add_catch_test` 只设
  LABELS；仓内未设 `DART_TESTING_TIMEOUT`/`--timeout`；实测 ctest 3.28 对无 TIMEOUT 的
  测试**不施加超时** —— 1600 s 跑满未被杀）⇒ 登记 600 s 是**新增上限（收紧）**，按
  `baseline` 登记、无复核期。
- 全部接进 `ch_apply_test_budget()`；Release 侧不动。

**D. CI 编译器统一 `g++-14`（删掉 22.04 时代的 PPA）**

- 6 处 `Install g++`：删 `software-properties-common` + `add-apt-repository
  ppa:ubuntu-toolchain-r/test` + `GCC_BIN`/`GXX_BIN` if-else ⇒ `apt-get install -y g++-14 gcc-14`
- 符号链接固定 `gcc` → `/usr/bin/gcc-14` · `g++` → `/usr/bin/g++-14` ·
  **新增 `cc` → `/usr/bin/gcc-14`**（CMake 探 C 语言时找的是 `cc` 而不是 `gcc`；
  漏掉就是 C=gcc-13 + C++=g++-14 的混编）
- 理由：本机就是 24.04 + g++-14 ⇒ 只迁 OS 不迁编译器，漂移仍在；而 PPA 那套是 22.04 的
  补丁（22.04 档案没有 13），24.04 自带 13/14 ⇒ 已无存在理由，还多一层网络依赖
- 代价（已登记）：换编译器 = 换判定面；仓内无 `-Werror`，库 + 测试已在本机 g++-14 下通过；
  唯一无本地证据的是 vendored Verilator 用 14 冷构建 ⇒ 由 `nightly-verilator` dispatch 覆盖

**E. 既有缺陷：守卫脚本的 `/tmp/opencode` 默认值（由 AC9 暴露）**

- 症状：`nightly-verilator` 在 `Verify flat RTL emit products` 步 `exit 2`（`cannot create temp dir`）
- 根因：`scripts/verify_flat_rtl_emit.sh` 等写 `mktemp -d "${TMPDIR:-/tmp/opencode}/..."`，
  而 `/tmp/opencode` 是**开发机**的约定目录，runner 上不存在；`build-and-test` 之所以没炸，
  是因为同 job 里 `verify_address_map_single_truth.sh` 会先 `mkdir -p /tmp/opencode`（隐藏顺序耦合）
- 修法：`ci.yml` 顶层 `env` 加 `TMPDIR: /tmp`（1 行）；已审查仓内无 `rm -rf ${TMPDIR...}`
- 背景：`nightly-verilator` 自 2026-11-27 起每轮 cron 都失败，原因是 `zlibc` 装不上
  （22.04 也没有）—— 该阻塞由本 change 的 C 块修掉，修完才走到这个第 3 个阻塞项

**F. 既有缺陷：example 侧测试拿不到 `verilator` 的 PATH**

- 症状：nightly 的 `Run tests (including perf/verilator)` 296/297 通过，仅
  `test_rv32i_hier_rtl` 失败：`lint log: sh: 1: verilator: not found`
- 根因：根 `CMakeLists.txt` 里 `CPPHDL_VERILATOR_*` 三处赋值在
  `add_subdirectory(examples)` **之后** ⇒ example 侧测试构造 ctest PATH 注入
  （`_soc_vl_path_env`）时变量为空 ⇒ `ENVIRONMENT ""`
- 为什么没被发现：该测试带 `verilator_e2e` 标签 ⇒ `build-and-test` 的
  `-LE 'perf|verilator_e2e'` 把它排除；nightly 此前卡在更早的阻塞项
- 修法：三处赋值前移到 `add_subdirectory(examples)` 之前（ExternalProject 保持原位）；
  `build`（ON）生成的 `CTestTestfile.cmake` 已确认 PATH 里带 `verilator-install/bin`

**效应（预期）**：Debug `Run tests` 32.5 → ~12 min ⇒ 整轮 ~43 → **~27 min**；
迁移后首轮缓存全冷（cache key 加了 `u2404`）。

## 2026-12-04 — **CI**：ccache 升级到 4.14.4（钉死版本 + SHA256）⇒ 冷构建也能去重

**用户可见变更（CI 配置 · 不改任何判据 / 编译产物）**

- `.github/workflows/ci.yml` 三个装 ccache 的 job（`build-and-test` · `pr-verilator-fast` ·
  `nightly-verilator`）：不再 `apt install ccache`，改用**钉死版本**的官方静态二进制
  （`4.14.4` · `linux-x86_64-musl-static` · **SHA256 校验**）。
  - **为什么**：Ubuntu 22.04 的 ccache 是 **4.5.1**，它把 `-MT`（Makefile 生成器为**每个
    target** 生成的依赖目标名）算进哈希 ⇒ **233 个 test target 各编一遍
    `catch_amalgamated.cpp` 时互不命中**（CI 实测 `Hits: 0 / 658`）⇒ 冷构建把同一 TU 编 233 次。
  - **对照实测**（同一命令仅改 `-MT`）：`4.5.1` ⇒ **miss**；`4.14.4` ⇒ **hit**。
    （`-MF` 与 `-o` 在 4.5.1 已正确忽略，只有 `-MT` 是元凶。）
  - **为什么不用第三方 action**：官方 release 的 musl 静态包无 glibc / libhiredis 依赖
    ⇒ 一条 `curl` + `sha256sum -c` + `tar` 即可；版本与哈希都钉死，供应链面最小。
- 两处 `Cache ccache` 的 key 追加版本段（`v4.14.4`），`restore-keys` **不再回落到无版本前缀**
  —— ccache 缓存格式随版本而变，混用只会白恢复用不上的条目。
- 首次 run 仍是冷缓存（版本变了 ⇒ 旧条目失效）；升级后的第二轮起看命中率。

## 2026-12-04 — **CI**：ccache 缓存路径修正（此前缓存**从未保存** ⇒ 每轮冷编译）

**用户可见变更（CI 配置 · 不改任何判据）**

- `.github/workflows/ci.yml` 两处 `Cache ccache` 的 `path`：`~/.ccache` → **`~/.cache/ccache`**。
  - **根因**：`~/.ccache` 是 ccache **3.x** 的路径；runner 上是 ccache **4.x**，默认
    `~/.cache/ccache`。声明的路径不存在 ⇒ actions/cache 在 post-job 记
    `Path Validation Error: Path(s) specified in the action for caching do(es) not exist,
    hence no cache is being saved` ⇒ ⇒ **缓存从未保存** ⇒ 每轮都是冷编译。
  - **实测代价**：Release `Build` **47.8 min**（run `47278165659`）。单条
    `catch_amalgamated.cpp` 编译在本机实测 **41 s**（ccache 冷）/ **0 s**（命中），
    而它被 **247 个 test target** 各编一遍 ⇒ 冷编译 ≈ 41 s × 247 ÷ 4 核 ≈ **42 min**
    ⇒ 与实测吻合。
  - **根因是「声明与实际不一致」而非 ccache 不可用**：`CMakeLists.txt:55-58` 的
    launcher 已生效（本机 `build/` 的 388/437 个 `build.make` 带 `ccache`）。
- 新增 step **`Show ccache stats`**（`build-and-test` 与 `pr-verilator-fast`，Build 之后）：
  打印 `ccache --version` · `cache_dir` / `max_size` 配置 · 命中率
  ⇒ ⇒ 再发生「目录漂移」会在日志里**立刻可见**（这次静默失效了一整期就是因为它不可见）。

**预期效果**：第二次 run 起 `Build` 从 ~47.8 min 降到 ~10 min 量级（首次 run 仍冷 —— 缓存要
先存一次）。**不做定量承诺**：以日志里 `Show ccache stats` 的 hit rate 为准。

## 2026-12-04 — **C-D2 g5 ⑨**：C3 从 Debug leg 移出（CI 每轮省 ~3 h · 保留 Debug 的 assert 覆盖）

change `guard-ci-red-debt-2026-12` 的 **g5 批 ⑨**（**用户裁决 = A**）。

**用户可见变更（CI 配置 · 判据未放松）**

- `.github/workflows/ci.yml`：`build-and-test` 的 **`Verify example test wiring` 主 step** 加
  `if: matrix.build_type == 'Release'`。
  - **为什么**：C3 **串行**重跑 CTest 里每个 examples 条目，而同一 job 的 `Run tests` 刚刚
    **并行**（`-j`）跑过它们 ⇒ Debug 下（每条慢 ~6.4×）是**纯重复**：实测该 step **~3 h**
    （official suite 四条 1793–2248 s × 4 + `core_mmio` / `csr` / `trap_entry` …）。
  - **为什么不整 leg 移除**：Release 定义 `-O2 -DNDEBUG`（`CMakeLists.txt:160`）⇒ **55 个
    `assert()` 被编译掉**；Debug（`-g -O0`）才执行 ⇒ 仓内已记录过「被 NDEBUG 掩盖」的真实缺陷
    （`include/axi4/axi4_lite_matrix.h:250-254` ⇒ 修复 `63831536`）⇒ Debug leg 的 `Run tests`
    = **真实覆盖**，保留。
  - `Verify example test wiring (self-test)` 仍**两端都跑**（便宜 · 配置无关）；`Run tests` 两端不变。
  - **代价（已登记）**：Debug 下「日志含 error/fatal」不再由 C3 检（exit 码仍由 `Run tests` 覆盖）。
- 可达性：`verify_guard_reachability.sh` ⇒ PASS（`gate_type = none`：`self-test` 调用点无 gate
  ⇒ 脚本总体可达 ⇒ `.rddf/checks/guard-reachability.md` **无需**改）。

## 2026-12-04 — **C-D2 g5 ⑧**：第七个红 = C3 的「预算上限」比 ctest 更严 ⇒ 慢条目假超时

change `guard-ci-red-debt-2026-12` 的 **g5 批 ⑧**（AC5 · T5.2）。

**用户可见变更（登记面 · 非产品行为 · ctest 的判定一字未动）**

- `.rddf/checks/runtime-budget-registry.tsv` **新增 3 行**（`build_config=any`）：
  `test_rv32i_hier_rtl`（ctest 900）· `test_rv32i_soc_dual_parity`（ctest 1500）·
  `riscv_mini_cache_smoke`（ctest 600）⇒ ⇒ **预算 = ctest 的既有 TIMEOUT**
  （V11 要求逐字相等）⇒ **值一字未改** ⇒ ctest 的判定不变。
- `examples/riscv-mini/CMakeLists.txt` 的 `ch_apply_test_budget()` foreach **接入这 3 条**
  ⇒ 登记表的「唯一真相」对它们同样成立（重配实测：`config=any` · 值与现状逐字相同 ⇒ 零行为变化）。
- `.rddf/checks/runtime-budget-registry.md` §3 补本批实测来源（+ 机器条件）· §5.1 新增**范围例外**
  （说明这不是「回溯登记存量 TIMEOUT」）。

**根因**（与 ⑦ 同类的第二处）：C3 **直接跑二进制** ⇒ 预算 = 登记表行，**无行则回落历史默认 300 s**
⇒ 而这 3 条的 ctest `TIMEOUT` 是 900 / 1500 / 600 ⇒ ⇒ **C3 的上限比 ctest 更严** ⇒
ctest 能过（rc=0）的条目在 C3 里**超时判红**。实测：`test_rv32i_soc_dual_parity` **478 s**
（本机 ctest 单条 · build=ON/Release · verilator v5.048 暖缓存 · 4 核 / load 12.3）≫ 300 s。
⇒ 受影响集合**恰好 3 条** = 「C3 域 ∩ ctest TIMEOUT > 300 ∩ 无登记行」= 「C3 域 ∩ CI ctest 排除集」
⇒ ⇒ 与 ⑦ 的「运行前置」缺口落在**同一组条目**上。
⇒ ⚠️ 本地 ON 配置暴露；CI 的 OFF job 尚未暴露（该 job 上这些条目 34 s 内 exit 0），
但 `pr-verilator-fast`（ON · PR-only）会暴露 ⇒ **该 job 本批实际有两处红**。

**已知遗留（记录 · 本批不做）**：系统性修法（无登记行时回落 **ctest 的实际 TIMEOUT**）会把护栏对
挂死条目的保护从 300 s 放宽到 1500 s ⇒ 改的是**保护的强度**，不只是口径 ⇒ 独立 work item。

## 2026-12-04 — **C-D2 g5 ⑦**：第五个 CI 红 = 护栏 C3 在「无 verilator 的构建」里判 verilator-only 条目

change `guard-ci-red-debt-2026-12` 的 **g5 批 ⑦**（AC5 · T5.2 · **用户裁决 = A**）。

**用户可见变更（护栏口径 · 非产品行为 · 判据未放松）**

- `scripts/verify_example_test_wiring.sh` 的 C3 新增一条**显式例外**：带 `verilator_e2e` 标签的条目，
  在本构建**未提供 verilator**（`BUILD_VERILATOR:BOOL=OFF` ∧ `CPPHDL_VERILATOR_WRAPPER` 为空）时，
  若其结果**本会判违规** ⇒ **不判**，但 MUST **显式列出 + 计数 + 打印实际结果**（退出码 / 超时 / error 条数）。
  - 依据 = 主 spec `example-runtime-coverage`「既有例外 MUST 走**显式 allowlist**（带根因 + 归位条件 +
    stale 检查）」；例外集 = CTest 的 `verilator_e2e` 标签（**唯一真相** · CI 的 ctest 选择也用它
    ⇒ 不新增第二份名单）⇒ ⇒ **无 spec delta**（不改判据本身，只落既有例外条款）。
  - **判据未放松**：条目**照跑**（能 exit 0 的仍判 OK）· C0 / C1 / C2 不受影响 · 标签查询失败 / 键缺失 /
    `ON` / wrapper 非空 ⇒ 例外**不生效**（fail-closed）· `BUILD_VERILATOR=ON` 的构建 **MUST 零例外**。
- 同一批修好**第六个**红：`pr-verilator-fast`（`BUILD_VERILATOR=ON`）也跑本护栏（ci.yml:2449），
  但该 job **不把 verilator 放进 `GITHUB_PATH`** ⇒ 护栏直接跑二进制同样找不到 verilator
  （该 job 只在 PR 事件跑 ⇒ 本次 push 未暴露）⇒ 处置 = 护栏在 ON 构建里**自己注入 wrapper 目录**
  （尊重 ctest 的 per-test `ENVIRONMENT`）。
- `--self-test` 从 3 条扩到 **7 条**（15 项检查）：新增 ④ OFF⇒不判+列出+计数 · ⑤ ON⇒照判+零例外 ·
  ⑥ 无标签条目失败⇒仍判红 · ⑦ ON 但 wrapper 为空⇒照判（fail-closed）。
  变异对照（实跑）：**M1** 删例外 ⇒ ④+⑥ 红 · **M2** 例外改无条件 ⇒ ⑦ 红 ·
  **M3** 例外泄漏到无标签条目 ⇒ ②+⑥ 红。⚠️ **M2 起初恒绿**（ON + wrapper 非空时第一个 `if` 分支先命中）
  ⇒ 补 ⑥/⑦ 后才被抓住 ⇒ 如实登记。

**根因**（逐字复现）：`test_rv32i_hier_rtl` **硬依赖 `verilator` 可执行文件**（`:340` lint 块 `std::system`
+ `:451` / `:619` / `:734` 三个 `ch::hier_eq::compare`）；CI `build-and-test` 是 `BUILD_VERILATOR=OFF`
⇒ 根 CMakeLists 跳过 submodule 构建 ⇒ verilator 缺席 ⇒ `exit 4`
（`test cases: 4 / 0 passed / 4 failed` · `assertions: 96 / 92 passed / 4 failed`）。
CI 自己的 ctest 用 `-LE 'perf|verilator_e2e'` 排除了它 ⇒ 只有护栏 C3 判红。

**已知遗留（记录 · 本批不修）**：C3 直接跑二进制，绕过 ctest 的 per-test `ENVIRONMENT` / `RESOURCE_LOCK`
⇒ 本批只补 PATH 注入；「C3 改走 `ctest -R`」= 独立 work item。

## 2026-12-03 — **C-D2 g5**：两个运行时护栏补齐 `--self-test` + 新护栏进 CI + 预存红 ⑥ 收口

change `guard-ci-red-debt-2026-12` 的 **g5 批**（AC5 / AC6 / AC7 · T5.2–T5.4）。

**用户可见变更（CI 口径 · 非产品行为）**

- `run_all_ported_tests.sh` **新增 `--self-test`**：5 条断言（必超时 ⇒ **exit ≠ 0** + 报告类目
  `TIMEOUT` 而非 `FAIL` + 报出实测耗时 / 正常 ⇒ 绿 / 非超时失败 ⇒ 计入 `FAIL` / 登记表缺失 ⇒
  启动即红 / 例外过复核期 ⇒ 启动即红）⇒ ⇒ **D1 的红线从此有机械护栏**。
  ⚠️ 负向对照已实跑：把 `TIMEOUT` 从最终判红条件里去掉 ⇒ exit 0 ⇒ **自证转红**。
- `scripts/verify_example_test_wiring.sh` **新增 `--self-test`**：fixture = **最小仓根**
  （自带 `CMakeLists.txt` / `AGENTS.md` / `examples/` / 登记表）⇒ ⇒ 端到端 3 条断言
  （全快 ⇒ 绿 / 必超时 ⇒ 判红 + 报告形态是「**超时**（>Ns, elapsed Ns）」/ 登记表缺失 ⇒ 启动即红）
  ⇒ ⇒ 负向对照两条（超时不算违规 ⇒ 红 / 超时退化成普通失败 ⇒ 红）。
  ⚠️ 为此新增 `RB_REPO_ROOT`（**只给自证 fixture 用** · 正常运行不设）+ `SCRIPT_DIR` / `REPO_ROOT` 分离。
- **新护栏 `scripts/verify_runtime_budget_registry.sh` 第一次有直接门**（此前只被两个运行时护栏
  **间接**覆盖）⇒ ⇒ `build-and-test` job 加 `--check` + `--self-test` 两个 step。
- 其余新增 step：`Verify example test wiring (self-test)`（`build-and-test` + `pr-verilator-fast`）
  与 `Run examples runtime guard (self-test)`（`examples-runtime`）。
- `.rddf/checks/guard-reachability.md` **定点更新 3 行**（新增 1 个脚本 + 3 个调用入口）。
- 根 `AGENTS.md` 的护栏索引 `examples 测试` 行 **+1 条**（`verify_runtime_budget_registry`）。

**预存红 ⑥ 收口**：`verify_product_lines.sh` 的 C1（`product-lines.md` 的
`DUAL_BACKEND_PARITY_PAIRS` = 338 vs 根 `AGENTS.md` = 339）⇒ ⇒ 用
`python3 scripts/gen_product_lines.py` 重生成（**只有那 1 行**差）⇒ ⇒ 护栏绿 + `--self-test` 绿。

**③（`verify_address_map_single_truth` · 23 项违规）本批一并修**（**用户裁决 = B** ⇒ 目标是 CI 真绿）：
full / full-soc 两条**新**产品线的地址表**从未登记**进 `.rddf/checks/address-map-sites.tsv`
⇒ ⇒ 补登记 **32 行**（6 个文件 · 逐处 occurrence 一行）⇒ ⇒ 期望值**手推**自库层表
`include/cpu/riscv/rv32i_mem_map.h`（`kMmioBase = 0x80100000` + 段偏移 × `kMmioSegmentBytes = 0x1000`）
⇒ ⇒ **与 mini 线既有登记行逐字一致**（同一张库层表）⇒ ⇒ 站点枚举用
`scripts/lib/address_map_single_truth.py --list-sites`（**只列站点 · 不产期望值** ⇒ ⇒ 登记表仍手写）
⇒ ⇒ **只动登记面 · 零产品代码改动** ⇒ ⇒ 护栏绿 + `--self-test` 绿。

⚠️ **裁决背景**：上一轮 CI run（`47093895655`）的 Release job 在 `Verify product lines registry`
（第 250 行）就中止 ⇒ ⇒ `Verify address map single truth`（第 727 行）**从未跑到** ⇒ ⇒ 修好 ⑥ 之后
③ 才会露出来 ⇒ ⇒ 只登记不修的话 **push 后 CI 仍红**（红点从 3 个减到 1 个，但仍是红的）。

**第四个红（修完前四个之后露出来的）**：`verify_full_fetch_isolation.sh` 的 R3 用
`git show <基线 commit> | diff` 判内容 ⇒ ⇒ CI 浅克隆（`fetch-depth: 1`）取不到 112 个提交之前的
基线 ⇒ ⇒ 把「无法取证」误判成「内容漂移」⇒ ⇒ **CI 恒红 / 本地恒绿** ⇒ ⇒ 基线改成**内容 blob SHA**
（`git hash-object --stdin`，不查历史）+ 失败信息打印基线/实际 blob + self-test 与真实判据共用同一函数
⇒ ⇒ 浅克隆复现（`git show` rc=128 vs `hash-object` == pin）与哈希口径独立复核都已做。
详见 change `tasks.md` §5.1 ⑥。

**CI run `47122014773` 的实测结论（按 step 判，不看 job 总状态）**：
② `Run examples runtime guard` ✅ · ⑥ `Verify product lines registry` ✅ · ③ `Verify address map
single truth` ✅ · ① `Run tests`（Debug 9 条 TIMEOUT）✅ · 剩下唯一红 = 上述浅克隆假红。

**CI 全红的 ①② 两条已处置**（g4 批按构建配置登记抬预算 · 复核期 2026-12-24）⇒ ⇒ **仍需一次 CI run
验证转绿** ⇒ ⇒ 需要 push ⇒ ⇒ 等用户确认。

## 2026-12-03 — **C-D2 g4**：运行时预算口径（超时 ≠ 失败但**门内仍判红** · 预算按构建配置登记）

change `guard-ci-red-debt-2026-12` 的 **g4 批**（AC4 · ADR-085 D1–D4 · V1–V7 / V11 / V12 · 预存红 ③）。

**用户可见变更（护栏口径 · 非产品行为）**

- `run_all_ported_tests.sh`：**超时**（退出码 124/137）从「失败」里**独立出来**（`TIMEOUT` 独立计数），
  超时行 MUST 报**实测耗时**（`TIMEOUT (>Ns, elapsed Ms)`）⇒ ⇒ **但退出码仍非零**：
  「超时 ≠ 失败」**只改报告口径，不改门的通过性**（ADR-085 D1）⇒ ⇒
  **MUST NOT** 实现成「超时不计数 ⇒ exit 0」。
- `scripts/verify_example_test_wiring.sh`：C3 同口径（超时单列 + 实测耗时 + 仍判红）。
- **预算按构建配置分别定值**：新增脚本可读登记表
  `.rddf/checks/runtime-budget-registry.tsv`（`#COLUMNS` 表头 · schema R1–R4 · **复核期 fail-closed**）
  ⇒ ⇒ 根 `CMakeLists.txt` 的 `ch_apply_test_budget()` 在 configure 期读取它，按
  `Release` / `Debug` 覆盖 ctest `TIMEOUT`（`ctest --show-only=json-v1` 交叉核对两套配置均一致）。
- 两个护栏在启动时校验登记表；**表缺失 / schema 坏 / 例外过复核期 ⇒ 直接判红**（ADR-085 D4/D5）。
  `verify_example_test_wiring.sh` 还以 `--build-dir` 做 **ctest TIMEOUT 交叉核对**（V11）⇒
  「改 CMake 未改登记 / 改登记未改 CMake」都会判红。
- capability `example-runtime-coverage` 的主 spec 措辞同步：「超时**记为失败**」→
  「**独立类目 + 实测耗时 + 门内仍判红**」（delta 用 **MODIFIED 完整重述**该 Requirement）。

**超预算条目的处置（D2 第 2 步：登记抬预算 · 例外）**

- 现象⑥ 的 **9 条 ctest**（Debug 全部在旧 300 s / 600 s 处被杀）与 2 个 guard example
  （`tb_riscv_soc` / `tb_riscv_full_soc`）**全部登记**，复核期 **2026-12-24**。
- 依据 = **CI 实测**（run `46867171163` 的 ctest 逐条耗时 + 5 条用例的 Debug/Release 倍率 **6.4**），
  不是本机负载（load ≈ 20）下的数字 ⇒ 登记同时记**机器条件**（ADR-085 D4）。
- **没有优化任何用例**（V3/V4 空集）：9 条的耗时由 Debug `-O0` + 解释器决定，压回旧预算需
  **删 ISA 用例 / 换后端**（D3 禁止）；两个 TB 减拍属**产品行为变更**（本 change Out of Scope）。
- 到期未复核 ⇒ fail-closed 判红 ⇒ 例外不会悄悄变成常规路径。

**自证**：登记表 `--self-test`（1 基线 + 5 投毒 + lookup 优先级）；`run_all_ported_tests.sh` 的
fixture（必超时 ⇒ 红 + 报 elapsed；变异「超时不计入判红」⇒ 绿 ⇒ 证明红色依赖 TIMEOUT）；
`verify_example_test_wiring.sh` 的 C3 fixture（超时单列、仍违规）。`verify_openspec_delta.sh` R1–R4 全绿。

## 2026-12-03 — **C-D2 g3**：78 条未具名端口一次性登记（预存红 ① 收口 · 棘轮仍逐端口可判）

change `guard-ci-red-debt-2026-12` 的 **g3 批**（AC3 · 预存红 ① · **用户裁决 = 登记**）。

- **scope 实况**：立项写「5 条未登记端口」，实测 **78 条**（全为「**未具名**」=`__io` 里没有
  `{"name"}` 串，不是改错名）：
  `rv32i_full_pipeline.h` **34** · `axi4/peripherals/axi_dma_lite_regs.h` **29** ·
  `stages/full_if_stage.h` **13** · `stages/if_stage.h` **2**。
  ⚠️ 早期记录「全部来自 full 线流水线头」**不成立**（29 条来自另一条产品线的 `axi_dma_lite_regs.h`）。
- **处置**：按裁决**登记**（不是具名）⇒ ⇒
  `port-naming-exempt.tsv` 用机器写入口整表重生成（**+78 行 · 0 行改动/删除**）·
  `EXPECTED_EXEMPT_PORTS` **1354 → 1432**。
- **新增人读登记** `.rddf/checks/port-naming-debt.md`：判据 / 78 条的分布与**根因**（按引入批）/
  **失效条件** / **退出条件与归属**（full 线 / DMA 线 / 共享件三条线各自还）/ 复核命令。
- **为什么登记不是「把债藏起来」**：棘轮身份 = **逐端口的声明文本** ⇒ ⇒ 端口被删 / 改名 /
  改类型 / **被具名** ⇒ ⇒ 该行 stale ⇒ **反向判红** ⇒ ⇒ 债只许减不许增。
  ⇒ `--self-test` 的 **M3**（豁免文件新增未命名端口 ⇒ 正向红）+ **M4**（登记表少一行 ⇒ 反向红）
  在 78 行登记**之后**仍各自必红（还原复绿）。
- **结果**：`verify_port_naming.sh` 由「R1 红（78 条）」转为 **PASS**（R1 逐端口双向一致 · R2 锚点 1432）。
  ⚠️ 本批**不具名**：具名会改这些**子模块**在层次化产物里的端口名（顶层端口面不变），
  而它们分属三条不同变更线 ⇒ ⇒ 放到各自产品线批次做，改动面与复核面才自洽。

## 2026-12-03 — **C-D2 g2**：断言分析器修「数字分隔符 / raw string」两种词法误判（预存红 ② 收口）

change `guard-ci-red-debt-2026-12` 的 **g2 批**（AC2 · 预存红 ②）。

- **现象**：`verify_example_assertion_quality.sh` 对 `test_rv32i_soc_dual_parity.cpp`
  报「逐用例计数（**14**）≠ 字面用例数（**15**）」⇒ ⇒ 一个用例的 `C` 行**整条消失**。
- ⚠️ **实测纠正立项时的归因**：立项写的是「分析器对 **raw string** 不稳健」⇒ ⇒
  raw string **确实是**真实隐患（旧扫描器只认 `"..."` ⇒ 内容里的裸 `"` 会提前收尾），
  **但不是**本次 14≠15 的根因。真因 = **C++14 数字分隔符**：
  `{1, 0x1234'5000ull},` 的 `{` 在撇号**之前**、`}` 在**之后** ⇒ 撇号被当**字符字面量**
  开头 ⇒ 吞掉 `}` ⇒ brace 深度 **+1/行** ⇒ 末个用例（写回期望表全是该形态）的收尾 `}`
  永远等不到 ⇒ **零 `C` 行**。（`A` 不受影响 ⇒ 解释了「只有逐用例计数红」。）
- **修法**（同一份分析器 · `scripts/lib/assertion_quality.sh`）：
  ① **数字分隔符**判据 —— 撇号左侧是数字/十六进制字母**且**左侧 token 含数字 ⇒ 属数值字面量
  （反向对照：字符字面量的撇号左侧是 `(` / 空格 / `,` ⇒ 仍按字面量处理）；
  ② **raw string** —— `R"<delim>( ... )<delim>"` 用 `inrs` / `rsend` **跨行**状态机跳过内容
  （内容不计数、**所在用例照常计入**）。
- **规格（fixture）**：新增 `digit_separator.cpp` / `raw_string.cpp`（各自钉住一种误判形态）；
  判别力：旧 lib 下前者**零 `C` 行**、后者 `C 0`；新 lib 下都是 `C 2`。fixture 共 **13** 个。
- **T2.4（覆盖扩大 ⇒ 无新违规）**：32 个 examples 测试源的旧/新扫描对比 ⇒ ⇒ **只有 1 个文件**
  变化（`test_rv32i_soc_dual_parity` 的 `C` **14 → 15**，`A` 恒 208）⇒ ⇒
  `CH4_ANCHOR` 的 25 条下限**逐字不动**，35 个用例全部 ≥ 1 条断言。
- **结果**：`verify_example_assertion_quality.sh` 由「1 处违规」转为 **PASS**
  （同时收口 C-B8 c2 条目里登记的预存红 ②）；`verify_assertion_quality_fixtures.sh` PASS。

## 2026-12-03 — **C-B8 c2**：移除两族死端口（`TcmAxiSlave::tcm_ready` · `DCacheSync` 的 B 通道）

change `rv32i-tcm-slave-cache-port-cleanup-2026-12` 的 **c2 批**（AC3 / AC4 · R2 / R3）。

- **移除的公开符号**（**零行为变化** —— 两者都是「契约面上存在、语义上不存在」）：
  - `axi4::TcmAxiSlave::tcm_ready`（`include/axi4/tcm_axi_slave.h`）—— **死输入**：
    声明后**零读取点** ⇒ ⇒ 「装载期把 AXI 写背压」这个机制**本不存在**
    ⇒ ⇒ 真实语义 = 装载的地址/数据选通**赢**（SoC 侧写口 mux 表达）。
  - `chlib::DCacheSync` 的 `b_resp` / `b_valid` / `b_ready`（`include/cpu/cache/d_cache_sync.h`）
    —— **死端口**：D-L1 是 **write-through** ⇒ ⇒ 写响应**永不兑现**（`b_ready` 恒真且零读取点）。
- **迁移指引**（完整版见 `.rddf/checks/public-api-surface.md` 的「已移除 / 已改名的公开符号」）：
  ① 下游若驱动 `io().tcm_ready` ⇒ ⇒ **删掉那根线**（它从未影响行为）；
  ② 下游若等 D-L1 的写响应 ⇒ ⇒ **等不到** ⇒ ⇒ 改为「写必达下一级」；
  ⚠️ 上游从口的 `bready` MUST 由调用方 **tie 1**（消费它自己的 `bvalid`
  ⇒ ⇒ 否则该从口的写方向永久死锁 —— 本仓 mini 核的 `dslave` 即为此形态）。
- **登记面**：`public-api-surface.md` +2 行 · `public-api-removals.tsv` +4 探针
  ⇒ ⇒ 锚点 `EXPECTED_REMOVAL_ROWS` **35 → 37** · `EXPECTED_PROBES` **52 → 56**。
- **端口命名棘轮**：四个端口不必再豁免 ⇒ ⇒ `EXPECTED_EXEMPT_PORTS` **1358 → 1354**
  （⚠️ 该护栏的 R1 **仍红**：**78 条**未登记端口是本批之外的债 —— ⚠️ 早期记录写「全部来自 full 线
  流水线头」有误，实测分布 = `rv32i_full_pipeline.h` **34** · `axi4/peripherals/axi_dma_lite_regs.h`
  **29** · `stages/full_if_stage.h` **13** · `stages/if_stage.h` **2**）。
- **零回归**：核端口面 **117 逐字不变**（两族都在核内部 / 从口侧，不是核端口）；
  `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` **全部不变**。

## 2026-12-03 — **C-D2 g1**：锚点更新工具改 fail-closed（分组形态真比较 · 解析不到即判红）

change `guard-ci-red-debt-2026-12` 的 **g1 批**（AC1 · 预存红 ④）。

- **缺陷**：`scripts/update_test_count_anchors.sh` 的锚点解析只认**标量**形态
  （`grep -oE "^[-*] ${key}: [0-9]+"`）⇒ ⇒ 而锚点自 ADR-078 S4c-0 起是**分组**形态
  （`- CTEST_TOTAL: lib=289, riscv-mini=2, riscv-full=6`）⇒ ⇒ **五个锚点全报**
  「AGENTS.md 里没有该锚点 ⇒ 跳过」⇒ ⇒ `drift` 恒 0 ⇒ ⇒ **以绿退出** ⇒ ⇒ **假绿**
  ⇒ ⇒ 而它被多份验收报告当**证据**引用 ⇒ ⇒ 「证据」本身不可信。
- **修法**（**不另立第二套口径**）：可比较的量 = **各组之和**
  ⇒ ⇒ 与 `verify_test_counts.sh`（锚点「和」== 实测总数）与
  `verify_example_test_wiring.sh`（C2）**同一口径** ⇒ ⇒ 旧形态（标量）**仍兼容**。
  ⚠️ 三条 **fail-closed** 路径：① 锚点行**不存在** ② 分组串**非法** ③ **取不到实际值**
  ⇒ ⇒ `--check` 的退出码 = **2**（「判不了」≠「绿」）。
- **自证**（新增 `--self-test` · 三份投毒各自必红 + 基线绿）：① **分组**锚点的 `lib` 组 +1
  ② 锚点行**整行删掉** ③ 分组串**非法**（`lib=abc`）。
- **apply 模式**：分组锚点**保持分组结构**逐组重写（**不是**把总数塞进第一组 ⇒ 那会破坏
  `verify_test_counts.sh` 的逐组判据）⇒ ⇒ `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` 的逐组值由
  `scripts/lib/product_lines.py --counts` 派生（= 与 `verify_test_counts.sh` 同源 ⇒ ⇒ 漂移会
  **护栏红**而非静默分叉）；其余三个锚点的逐组归属**不可从工具推导** ⇒ ⇒ 差额落第一桶
  （= 仓内既有约定：`DUAL_BACKEND_PARITY_*` 的第一桶是历史遗留桶）。
- ⚠️ **该脚本不在 CI**（是**工具**不是**门**）⇒ ⇒ 它的 fail-closed 只在被调用时生效
  ⇒ ⇒ CI 侧的锚点守门由 `verify_test_counts.sh` 承担（已在 CI）⇒ ⇒ 「加进 CI」归 **g5 批**。

## 2026-12-03 — **C-B8 c1**：修 `TcmAxiSlave` 的 AR/W 并发窗口（写入被静默丢弃）

change `rv32i-tcm-slave-cache-port-cleanup-2026-12` 的 **c1 批**（AC1 / AC2 · R1）。

- **缺陷**：`TcmAxiSlave` 的 `ar_ready` 只看 `!r_active` ⇒ ⇒ 在「**AW 已握手 · W beat 未到**」
  的窗口里 AR **仍会被接受** ⇒ ⇒ `r_active` 置位 ⇒ ⇒ 随后到达的 W beat 被
  `tcm_wr_valid` 的 `!r_active` 门控**丢弃** ⇒ ⇒ **写入静默丢失**（AXI 侧照样回
  `B` = OKAY ⇒ ⇒ **零报错、零告警**）。
  ⚠️ **实测纠正立项时的因果描述**：立项文本写的是「从口**永久卡死**」⇒ ⇒ 实测
  **不死锁**（`w_fire` 仍在 AXI 层完成 ⇒ `w_active` 照常清零 ⇒ 后续事务可继续）
  ⇒ ⇒ 真实后果 = **静默丢写**（更隐蔽：连 B 响应都是 OKAY）⇒ ⇒ 判据按「写入是否生效」
  立（读回哨兵），不按「是否死锁」立。
- **修法**（design §3 候选 ① · 保单端口内存语义）：`ar_ready` 补 `!w_active`
  ⇒ ⇒ 「写数据在途」窗口内读地址**不被接受** ⇒ ⇒ W beat 不可能撞上在途读
  ⇒ ⇒ **写与读不得并发**（TCM 单口 ⇒ 读与写不得同时打上去）。
  ⚠️ 候选②（W 与 R 并行）**违反单端口语义** ⇒ 未取。
- **判据**（**库层级** · `tests/test_tcm_axi_slave.cpp` 新增 1 个 dual pair）：
  直接构造「AW 已握手 · W 未到」窗口并并发发 AR ⇒ 三个判别点（窗口内 `ar_ready` == 0 ·
  窗口读回 == 哨兵 · 写后读回 == 哨兵）⇒ ⇒ **变异必红**（还原缺陷形态 ⇒ 三个判别点
  两后端全红 ⇒ ⇒ 还原 + **重建** ⇒ 复绿）。
  ⚠️ 哨兵用 **非零** `0xDEADBEEF`（0 会让「写生效」与「未写」在读回侧不可区分 ⇒ 判据恒绿）。
- **吞吐代价（手推 + 实测双记）**：写/读交替场景（AR 在 AW/W 窗口内发起）⇒ ⇒
  **AW → 窗口读回完** = 修复前 **4 拍** / 修复后 **6 拍** ⇒ ⇒ **代价 = 2 拍**
  （读被推迟到写完成之后：AR 接受推迟 1 拍 + TCM 读的启动延迟 1 拍）。
  ⚠️ 修复前的「4 拍」是**以丢失写入为代价**的 ⇒ ⇒ 两者**不可比**（不是「修复变慢 2 拍」，
  而是「修复后多等 2 拍，换回写入不丢」）。
- **零回归**：核端口面 **117 逐字不变**（改的是从口内部就绪条件 ⇒ 不是核端口）；
  `DUAL_BACKEND_PARITY_PAIRS` **338 → 339**（文件数 73 不变）· `CTEST_TOTAL` /
  `VERILATOR_E2E_TOTAL` 不变（target 数与标签不变）。
- 端口命名棘轮：`.rddf/checks/port-naming-exempt.tsv` 补 `tcm_axi_slave.h` 的 `rst_n`
  登记（该头被本批触及 ⇒ ⇒ 登记面 MUST 与树同源）⇒ ⇒ 锚点 `EXPECTED_EXEMPT_PORTS`
  **1357 → 1358**。

## 2026-12-02 — **C-B5a a1+a2**：full 线核纯化（零 TCM）+ SoC 级 full 互连落地 + 互连路由判据

change `rv32i-full-interconnect-2026-12`（用户裁决「完整核纯化」· 拆两批的本批 = **a**）。

- **核变成「可换内存的 IP」**：`Rv32iFullCoreTop` 移出 `itcm` / `dtcm` / `islave` / `dslave`
  ⇒ ⇒ 对外引出两组 **AXI4-full 主口**（D 侧 `d_*` **22** 根 · 无 ID 无 B；I 侧 `i_*` **29** 根 · 含 ID）
  ⇒ ⇒ **端口面 69 → 117**；`prog_*` 3 根**从核移除**（装载口归 **SoC 根**，ADR-077 D3）。
- **SoC 长出 full 互连**：`Rv32iFullSocTop` 新增 `AxiInterconnect4x4`（m0 = 核 D 侧 · m1 = 核 I 侧 ·
  s0 = I-TCM · s1 = D-TCM · s2/s3 = b 批预留）+ SoC 级两个 `TcmAxiSlave` ⇒ ⇒ **根端口面仍 9**、
  构造签名不变 ⇒ ⇒ **SoC 侧零迁移**；窗口表 `FullSocInterconnectMap` 单独成头（**产品与判据同源**）。
- **MMIO 不进 full 互连**（用户裁决⑤）：MMIO 段 `0x8010_0000` **不进**窗口表 ⇒ 未映射 ⇒
  互连自应答 **DECERR**（`rresp`/`bresp` = `2'b11` + **ID 回显**）⇒ ⇒ MMIO 仍走 Lite 互联。
- **行为逐字不变**（承重判据）：三条既有核级判据（7 / 14 / 88 断言）+ `test_dma_boot`（11）+
  `tb_riscv_full_soc`（`checks=8 fails=0`，扁平 ≡ 层次化）期望值**未动且仍绿**；新增
  `test_full_interconnect`（**38 断言 / 4 用例**）判路由 / DECERR / 预留窗口 / 读后写序。
- ⚠️ **demo 固件改一处**：D 侧 store 的地址 MUST 是 **D-TCM 全局地址**（`lui x2,0x80010` +
  `sw x1,0(x2)`）—— 旧形态靠 TCM 从口 12 位局部解码**别名**命中，改路径后**不再成立**
  ⇒ ⇒ 期望值重推（写回数 1 → **2**）⇒ ⇒ 顺带**关闭**「store 与 writeback 计数相等 ⇒ 事件源接反
  不可见」这个结构性盲区。
- 符号级迁移指引见 `.rddf/checks/public-api-surface.md`（移除 / 行为变更 / 新增 三节各加条目 +
  1 个机械探针）；锚点 `CTEST_TOTAL` / `EXAMPLES_TEST_SOURCES` 的 riscv-full 桶 5 → 6。

## 2026-12-02 — **C-B4 收口**：补 AC3 的单元级回归 + 抬 `test_rv32i_soc_dual_parity` 时限

change `rv32i-full-dma-boot-2026-12` 的 **C7 批**（AC8 · AC9）。

- **补 AC3 的单元级回归**：`tests/test_axi_dma_lite_regs.cpp` 新增
  `AxiDmaLiteRegs: L6 基址无关译码（段内偏移）`（88 → **102 断言 / 12 用例**）——
  以 `0x8010'6000` 基址写/读 `+0x08` MUST 命中，`+0x20` MUST **DECERR** 且不改寄存器。
  · C3 批的「整地址比较」缺陷此前**只有端到端**覆盖（`test_dma_boot` 43 s）⇒ 现在有快的
    单元级判据；变异 **M11**（还原整地址比较）⇒ 2 用例 / 10 断言失败 ⇒ **必红**。
  · 锚点 `DUAL_BACKEND_PARITY_PAIRS` **337 → 338**（文件数 73 不变）。
- **`test_rv32i_soc_dual_parity` 的 `TIMEOUT` 900 → 1500**（`examples/riscv-mini/CMakeLists.txt`）：
  全量 `ctest -LE perf` 实测 **900.03 s 超时** ⇒ 单跑取证 **718 s**（暖缓存 · ctest 路径）·
  判据本身 `60311 assertions / 18 test cases` **全绿** ⇒ ⇒ 该用例是双后端整装配逐拍比对，
  时间由 Verilator 编译 + 逐拍解释器主导 ⇒ **只抬时限，判据未放松**。
- 全量 `ctest -LE perf`：**284 / 285**（唯一失败 = 上条的超时，取证后改时限收敛）。

## 2026-12-02 — **DMA boot 端到端闭环**（MMIO 配置 → I-TCM 装载 → 跳转执行）+ 修两个真缺陷

change `rv32i-full-dma-boot-2026-12` 的 **C6 批**（AC6 · 母 ACs4-3）。

- 新增 `examples/riscv-full-soc/tests/test_dma_boot.cpp`（进 CTest · 1 用例 / 11 断言）：
  一级固件经 **MMIO** 写 `SRC/DST/LENGTH/CTRL.start` → 轮询 `STATUS.done` → `jal` 到 `0x100`
  → 二级镜像（住在**源记忆体**、由 DMA 搬进 I-TCM）执行 1 条 `sw`。
  · **承重判据** = `store_count == 5`（一级 4 条 MMIO + 二级 1 条 ⇒ **与轮询拍数无关**）
  · `writeback_count >= 7`（只判下界：循环轮数由 DMA 完成时刻决定 ⇒ 钉死常数 = 锁死时序）
  · 变异 3 条各自必红（M8 不写 `CTRL.start` ⇒ 3；M9 `DST` 错 ⇒ 4；M10 去掉互锁 ⇒ 6）
- ⚠️ **修 C3 批的译码缺陷**：`AxiDmaLiteRegs` 原来用**整条 32 位地址**与偏移比较 ⇒ 上游互联
  **不剥离基址** ⇒ SoC 里（`0x8010_6008`）永不命中 ⇒ **MMIO 写被吞、状态读恒 0**。
  改为比「**窗口内偏移**」（`addr & (kWindowBytes-1)`）⇒ 段内 `0x20` 仍不别名到 `CTRL`
  （C3 的 anti-alias 用例保持 PASS）；SoC 加 `static_assert(kWindowBytes == riscv::kDma.size)`。
- ⚠️ **修多拍 MEM 反压的「同指令再发射」**（**取代 C4 批的修法**）：反压期间若 ID/EX 因
  IF/ID 冒泡而保持旧指令，`EX/MEM ← EX` 会在**释放拍**把它**再锁一次**（store 重放 +
  地址/数据变形）。C4 的 `mem_stall_d1` 门控会**丢掉**「反压开始时已站在 EX」那条指令
  （实测丢 `addi x8,16` ⇒ LENGTH 写成 0 ⇒ DMA 永不启动）⇒ ⇒ 改用「**已发射**」互锁
  `exmem_issued`：同一 ID/EX 内容**至多**进 EX/MEM 一次，ID/EX 真换指令时清零
  ⇒ ⇒ 不重发射、不丢指令。⚠️ `freeze` 恢复与共享件**逐字相同**，只落 full 线 fork
  （`[full-stall]` 标记 · 共享 `rv32i_pipeline.h` 零 diff；mini `tb_rv32i_soc` 24/0 零回归）。
- 登记：`CTEST_TOTAL` riscv-full **4 → 5** · `EXAMPLES_TEST_SOURCES` riscv-full **4 → 5** ·
  `include/cpu/AGENTS.md` 行数（9517 → **9526**）。

## 2026-12-02 — full-soc 的 **DMA boot 装配**（crossbar 2×7 + DMA 三件套 + 源内存 · 核端口 69）

change `rv32i-full-dma-boot-2026-12` 的 **C5 批**（AC5 · AC7 的装配面）。

- `examples/riscv-full/src/rv32i_full_core_top.h`：共口 mux 的 **`m1` 面 AW/W/B（16 根）**
  从 tie-off 改为**核端口**（核端口 **53 → 69**）⇒ DMA 的镜像能跨过核边界写进 I-TCM；
  `m1` 的 AR/R 仍核内 tie-off（DMA 的读源不在 I-TCM 内 · ADR-084 Q0）。
- `examples/riscv-full-soc/src/rv32i_full_soc_top.h`：装配 **`AxiLiteCrossbar`（2×7）** +
  **`AxiDmaLiteRegs`**（s6 面）+ **`AxiDma`** + **源内存**（`TcmAxiSlave` 从口 + SoC 内联
  `ch_mem`）；CPU 的 `axil_*` → crossbar `m0`；DMA 的 AW/W/B → 核的 `dma_*` 口；
  DMA 的 AR/R → 源从口。**根端口面 9 不变**。
  · `FullSocCrossbarMap`：8 个窗口 = 库层 8 段（`kDma` → s6，其余 7 段 → `kErr`）
    + 2 条 `static_assert` 钉死「窗口 == 库层表」。
- ⚠️ **两条实测裁决**（详见 change 的 `design.md §3h`）：
  ① `<<=` 的方向律 = **消费者（`ch_in`）<<= 生产者（`ch_out`）**（4 个重载各带 CHREQUIRE）；
  初版把 B/R 响应通道写成 `out <<= in` ⇒ 6 条 ERROR + 18 个未驱动后代输入。
  ② 未用通道的输入 MUST **逐根** tie（`srcslave` 写侧 8 根地址/数据输入只 tie valid 不够
  ⇒ 读到未定义值 + 层次化发射判红）。
- ⚠️ **源内存形态从 design 原案改判**：`DataTCM` 作 SoC 的**直接子件**会打坏层次化发射器
  （`ch_module` 子件端口父层不可驱动 · `ch_layer` + 构造实参同样失败）⇒ 改 **SoC 内联
  `ch_mem`（`sread` 1 拍）+ `ch_layer<TcmAxiSlave>`** ⇒ 层次化发射 **0 ERROR**、
  产物 **14 module**、两形态 `tb_riscv_full_soc` 各 `checks=8 fails=0`。
- 登记：`examples/riscv-full/AGENTS.md` 端口契约表（53 → **69** · 按产物顺序；语义表的
  「端口面」行 C4 漏改的 34 一并订正）· `verify_riscv_soc_core_ports.sh` per-line 期望
  （**69/67**）· `verify_no_duplicate_rv32i_headers.sh` C6 快照（+16 ⇒ 67）·
  RTL 期望源与 `examples-rtl-sim-targets.tsv` 的 module 集（**10 → 14**）·
  `include/cpu/AGENTS.md` 行数（9516 → **9517**，C4 批漏算的那一行）。
- 变异自证 2 条（各自必红）：删一根 tie-off ⇒ `undriven descendant input`；
  响应通道方向写回缺陷形态 ⇒ CHREQUIRE ERROR + `axil_bresp` 未驱动。
  原计划的「`kDma` → `kErr`」变异挪到 C6（需端到端用例才可观测）。

## 2026-12-02 — full 核的 **MMIO 通道**（核 AXI4-Lite 主口 + pre-cache 旁路）+ 一个流水线缺陷修复

change `rv32i-full-dma-boot-2026-12` 的 **C4 批**（G-9 裁决在 full 线落地 · AC4）。

- `include/axi4/axil_mmio_master.h`（**从 `examples/riscv-mini/src/` 上移**）：`AxilMmioMaster`
  成为**共享库组件**（第二处复用 ⇒ 与 `SocTraceCounter` 同一纪律）；mini 侧只改 `#include` 路径
  ⇒ 端口面 / 行为逐字不变。
- `examples/riscv-full/src/rv32i_full_core_top.h`：新增 **19 根 AXI4-Lite 主口**
  （核端口 **34 → 53**）+ **pre-cache MMIO 分流**（判据派生自库层 `kMmioBase`/`kMmioBytes`；
  MMIO 请求不进 D-L1）+ **读数据 mux 的选择线与 M2 元数据同门控锁存**（复刻 mini 2026-11-24
  critic BLOCKER 的结论，不重踩「用当拍地址 ⇒ 静默错值」的坑）。
- 新增 `examples/riscv-full/tests/test_full_mmio.cpp`（进 CTest · 1 用例 / 14 断言）：
  MMIO 写落到核主口 · MMIO 读的值经读数据 mux 回到 D-TCM · **MMIO 写不污染 D-TCM**（旁路生效）。
- ⚠️ **同批修复一个真缺陷**（本用例暴露）：`rv32i_full_pipeline.h` —— 多拍 MEM 反压
  （MMIO 事务 / cache miss）期间 ID/EX 与 EX/MEM **同时**持有同一条指令 ⇒ 释放沿照常
  `EX/MEM ← EX` 会让该指令**再执行一次**，且此时前推档位已刷成后继指令的、
  `idex_rs1_data` 是写回前旧值 ⇒ 地址变形为 **0** ⇒ **静默污染 D-TCM 字 0**。
  修法 = `mem_stall_d1` + `exmem_en` 加 `!mem_stall_d1`（释放沿让 EX/MEM 保持）。
  ⚠️ 只改 full 线 fork（共享 `rv32i_pipeline.h` 零 diff）。
- 登记：`examples/riscv-full/AGENTS.md` 端口契约表（34 → **53** · 按产物顺序）·
  `verify_riscv_soc_core_ports.sh` 的 per-line 期望（53/51）·
  `verify_no_duplicate_rv32i_headers.sh` 的 C6 快照（+19）· `include/cpu/AGENTS.md` 行数叙事 ·
  `example-only-headers.tsv`（41 → 42）。
- **遗留（已登记为独立发现）**：MMIO 读在释放沿后仍会重复一次同地址的 AR（幂等 ⇒ 不污染状态）。

## 2026-12-02 — 新增 `AxiDmaLiteRegs`（`AxiDma` 的 AXI4-Lite 寄存器窗口 · D6）

change `rv32i-full-dma-boot-2026-12` 的 **C3 批**（ADR-078 **D6**）。

- 新增 `include/axi4/peripherals/axi_dma_lite_regs.h` 的 `axi4::AxiDmaLiteRegs`：
  把 `AxiDma` 的**裸线**控制面（`reg_start` / `reg_stop` / `reg_src_addr` /
  `reg_dst_addr` / `reg_length` + `status_*` / `irq`）包装成一个 AXI4-Lite 从口窗口
  （ADR-078 事实 ⑧「CPU 无法经 MMIO 访问」的直接修补）。
  · 映射（**手推**）：`0x00 CTRL`（bit0 start / bit1 stop ⇒ **单拍脉冲**；读恒 0）·
    `0x04 STATUS`（`{27'b0, irq, error, done, busy}`，写无副作用）·
    `0x08 SRC_ADDR` · `0x0C DST_ADDR` · `0x10 LENGTH` · **其它一律 DECERR**
  · 地址解码用**全字比较**（不用「取低位」）：4 KiB 窗口内 `0x20` 若按低位比较会**别名到
    `CTRL`** ⇒ 写 `0x20` 就会意外启动 DMA（新增用例专项判它）
  · 形态 = `axi-slave-conformance` 五件套（AW/W 相位分离 · 地址锁存 · `bvalid`/`rvalid`
    保持到 `bready`/`rready` · `rst_n` 低有效 · 未映射 DECERR）
- 新增 `tests/test_axi_dma_lite_regs.cpp`（双后端 · **5 组判据 / 10 TEST_CASE / 88 断言**）：
  数据寄存器写读回（含 `wstrb` 字节写）· CTRL 单拍脉冲与 STATUS 位读回 ·
  未映射 DECERR（含 `0x20` 别名反向判据）· AW/W 相位分离 + B 保持 · 复位清零。
- 踩坑登记（写进测试文件头）：**驱动 `valid` MUST 在时钟沿之后撤销** —— 沿之前撤
  ⇒ 沿上采样到 `valid=0` ⇒ 握手不发生（实测 `aw_done` 永不置位、`wready` 恒 0）。
- 变异 2 条（均转红）：`reg_start` 由「握手 & 位」退化为「地址比较 & 位」（电平）⇒
  脉冲计数用例红；地址比较改「取低位」⇒ `0x20` 别名用例红。
- 登记：`public-api-surface.md`（新公开符号）· `input-port-required-registry.md`
  （`rst_n` 永久复位类 + 判别性用例）· `example-only-headers.tsv`（40 → 41）·
  根 `AGENTS.md` 四锚点（`CTEST_TOTAL` 288→289 · `VERILATOR_E2E` 85→86 ·
  parity 72→73 · pairs 332→337）。

## 2026-12-02 — `AxiLiteCrossbar` 扩到 **2×7**（D10 · mini 线唯一回归面）

change `rv32i-full-dma-boot-2026-12` 的 **C2 批**（ADR-078 **D10** / **N2**）。

- `include/axi4/axi_lite_crossbar.h`（**共享库组件**，不属于任何一条产品线）：
  `kNumSlaves` **6 → 7** + 新增 **19 根具名 `s6_*`** 端口（11 出 / 8 入）· B/R 平面的
  demux / mux 由 6/7 路扩到 **7/8 路** · `kErrRoute` / `kRouteW` 保持派生（`kRouteW` 仍为 3）。
- `tests/test_axi_lite_crossbar.cpp`：`CrossTestMap` 由 7 窗口扩到 **8**（`s0..s6` @ `0x0000..0x6000`，
  **ERR 迁到 `0x7000`**）· 判据由 **12 对**扩到 **14 对**（2 master × 7 slave，读 + 写各一组）
  ⇒ 20 用例 / 560 断言。
- `examples/riscv-soc/src/rv32i_soc_top.h`：**mini 侧新增 s6 面的 tie-off**
  （8 根输入 tie 0 + 11 根输出无消费者 ⇒ 按 ADR-078 D10 成本清单 ④ 不接）——
  `SocCrossbarMap` 的 `kDma` 窗口**仍指向 `kErr`**（mini 没有 DMA 设备）。
- ⚠️ **这是 ADR-078 里唯一改动 mini 线回归面的决策**：mini 的**行为**与**顶层/核 module 端口表**
  逐字不变，但 `AxiLiteCrossbar` 的**产物端口表**在两条线都增 19 根 `s6_*`
  ⇒ mini 零回归四条实测全绿（`tb_rv32i_soc` 24/0 · `rv32i_rtl_sim_env` PASS ·
  `verify_rv32i_official_rtl` PASS · `verify_full_fetch_isolation` PASS）。
- 变异：`kErrRoute` 与 s6 别名 ⇒ 4 用例红；`s5/s6` 的 `awaddr` 错接 ⇒ 14 对判据红。
- 散文漂移订正：`soc_product_face.h` / `rv32i_soc_top.h` / `soc-rtl-expectations.md` /
  `examples-rtl-sim-targets.tsv` 的「2×6」→「2×7（C-B4 起）」。

## 2026-12-02 — `AxiDma` 的**行为判据**（D12）+ 实现按契约重写（store-and-forward）

change `rv32i-full-dma-boot-2026-12` 的 **C1 批**（ADR-078 **D12** / **R4**：行为测试先行）。

- `tests/test_axi_dma.cpp`：**11 条 `name()` 断言全部删除**，重写为 **8 组行为判据**
  （单 burst 握手与数据 / 多 burst 切分与地址步进 / 读错误不写目标 / 写错误 /
  `reg_stop` / 第二次事务用新地址 / 复位后仍能完成 / `status` 与 `irq` 相位）⇒ 双后端
  （`verilator_e2e`）· **16 个 TEST_CASE / 196 断言**。
- `include/axi4/peripherals/axi_dma.h`：按 capability `axi-dma-boot` 的传输语义**重写**
  （端口面与 `reg_*` / `status_*` / `irq` 语义不变）：
  · **store-and-forward**：一个 burst 先落内部缓冲（深度 = `MAX_BURST_LEN` 字）再写
    ⇒ 读错误时**整个 burst 不写目标**（旧实现「先读后写同拍流」无法同时满足
    「多拍 burst 正确」与「出错不写目标」）· 旧实现只缓存**最后一拍** ⇒ 多拍 burst 的
    W 数据全错
  · 地址在 `start` 拍**就位**（旧实现取寄存器旧值 ⇒ 首次事务地址恒 0）
  · `arvalid` / `awvalid` 只在各自地址相位（消除「地址被驱成 0 仍 valid」的幻影请求）
  · 完成回 `IDLE`（旧实现完成态落回 `WR_RESP` ⇒ 之后永远起不来）；`status_done` /
    `status_error` 粘滞到下一次 `reg_start`；`reg_start` 在 `DONE` 态也接受
  · 删除无用寄存器（`src_addr` / `dst_addr` / `length_reg` / `irq_en`）
- 实测对照：把新判据跑在**旧实现**上 ⇒ **14/16 失败**（只有 `reg_stop` 与复位两条通过）
  ⇒ ⇒ 缺陷 **6 条**（推导只列了 4 条）⇒ 逐条记录在 change 的 `design.md §3a′`。
- 登记：`input-port-required-registry.md` 的 `AxiDma.rst_n` **缺口行 → 真实指针**
  （该表预设的触发条件）· 根 `AGENTS.md` 三个锚点（parity 71→72 · pairs 324→332 ·
  `verilator_e2e` lib 84→85）。

## 2026-12-01 — full 线核装配 + 两级顶层 + RTL 产物面（b2）

change `rv32i-full-soc-assembly-2026-12`（ADR-084 D1/D2 · ADR-078 · ADR-077 D1 两级顶层）。

- 新增 `include/axi4/tcm_axi_port_mux.h` 的 `axi4::TcmAxiPortMux`（**2:1 单事务串行 mux**）：
  m0 = 只读（AR/R）· m1 = 五通道（AW/W/B/AR/R）· grant 持到**完成握手**（读 = `r_valid & r_ready & r_last`；
  写 = `bvalid & bready`，**禁**用 `w_last`）· 未授予侧 `*_valid` / `*_ready` **双向 mask** ·
  `rst_n` 低有效（时钟沿生效）· 每 burst 轮转 · 停摆上界 ≤ 1 burst（推导见 change 的 `design.md` §2.4）。
- 新增 `examples/riscv-full/src/rv32i_full_core_top.h` 的 `riscv_full::Rv32iFullCoreTop`
  （full 线**核复合体**：I-L1 → 共口 mux → `TcmAxiSlave`(I) → `DataTCM`；D 侧 `DCacheSync` →
  `TcmAxiSlave` → `DataTCM`）⇒ ⚠️ I-TCM 用 `DataTCM`（`InstrTCM` 无 AXI 写口 ⇒ ADR-084 Q0 无落点）。
- 新增 `examples/riscv-full-soc/src/rv32i_full_soc_top.h` 的 `riscv_full_soc::Rv32iFullSocTop`
  （SoC 级根 · 端口面 **9** = 框架 2 + 根自有 7）· 新增 `examples/riscv-full/AGENTS.md`
  （**核 IP 的 34 端口契约表** · 契约表归位到核的家）。
- 新增 RTL 产物面：`tb_riscv_full_soc` 兼作**发射入口**（`--emit-rtl` 扁平 / `--emit-rtl --hierarchical`
  层次化 ⇒ 10 module）+ 独立 Verilog TB `tb_riscv_full_soc.sv`（手写 · 8 条手推判据 · 两形态共用）。
- **per-line 护栏**：`verify_no_duplicate_rv32i_headers.sh` 的 example 侧**扫描面按 marker 派生**
  （+ **C6 逐线快照** + **C1b 反向判据**）· `verify_riscv_soc_core_ports.sh` 加 **`--line <产品线>`**
  （mini 53 端口 / full 34 端口 · 各自与各自产物比对 · 未知线 exit 2）。
- ⚠️ **观测到 full 线的取指周期性停顿**（每条 I-L1 line 一次 miss ⇒ 顺序取指下该 I-L1 不命中）
  ⇒ 属 **b1 / S4c-1a 的 I-L1 设计**的**性能**后果（非缺陷）⇒ 如实登记，不改设计。

## 2026-12-01 — full 线取指 fork + I-L1 形态 ε（b1）

change `rv32i-full-fetch-bus-2026-11`（ADR-079 · ADR-080 · ADR-078 D14）。

- `include/cpu/cache/i_cache_sync.h`（**形态 ε**）：判定读口 `tag`/`valid` 改 **`aread`**（与当拍 `addr` 同快照）
  ⇒ 修「跨 line 边界首字假命中」；`line` 保持 `sread`；命中路径只寄存**控制信号**（`hit_r`/`hit_way1_r`/`lane_sel_r`）
  ⇒ `data` = `ready` + 1；AR 载荷在**断言拍**锁存（AXI 地址稳定）；删 `fill_done_r`；`miss ≡ req & ¬ready`。
- 新增 `include/cpu/pipeline/stages/full_if_stage.h` 的 `riscv::FullIfStage`（取指 fork · 真反压：
  `fetch_stall ≡ ¬ready`；5 站点改写 + `ready_d1`/`stall_d1` + 排空条件独立 + 排空拍 `valid` 直置 1）。
- 新增 `include/cpu/pipeline/rv32i_full_pipeline.h` 的 `riscv::Rv32iFullPipeline`（7 个 `ch_layer` 逐字保留，
  取指换 `ch_layer<FullIfStage>{"if_stage","IfStage"}`）。
- **共享件零 diff**：`stages/if_stage.h` / `rv32i_pipeline.h` 逐字未变 ⇒ mini 线行为与产物面不受影响。
- 新增判据：`tests/test_full_fetch_smoke.cpp`（5）· `tests/test_full_fetch_backpressure.cpp`（4 dual pair）
  · `tests/test_full_fetch_golden.cpp`（5 dual pair）。
- 新护栏 `scripts/verify_full_fetch_isolation.sh`（R1 `portset-eq` / R2 白名单 / R3 共享件零 diff + 三投毒）。
- spec：新建 capability `rv32i-full-fetch-timing`（5 条）+ `rv32i-i-l1-timing`（+1/~2）+ `cpu-cache-subsystem`（~3）。

## 2026-12-01 — `TcmAxiSlave` 的**低有效复位** `rst_n`（D-4′ 的硬前置）

change `axi-tcm-slave-rst-n-2026-12`（ADR-084 **D3 / §2.2** · Accepted 2026-11-30）。

- `include/axi4/tcm_axi_slave.h`：新增 `ch_in<ch_bool> rst_n`（低有效 · **在时钟沿生效**）；
  9 个状态寄存器（`r_active`/`r_pending`/`r_addr`/`r_left`/`r_id_reg`/`w_active`/`w_addr`/`w_id_reg`/`b_valid`）
  全部改为 `select(!io().rst_n, <init>, ...)`，**复位是最外层分支**（否则「置 1 优先」会在复位同拍压过复位）。
- ⚠️ **破坏性（端口面）**：`rst_n` 是**必需端口** —— 未接线读出 0 = **永久复位**
  （AXI 侧状态钉在初值 ⇒ 读不出、写不进 ⇒ 零编译错误的静默破坏）⇒ 实例化点 MUST 显式驱动。
  仓内已接线：`examples/riscv-mini/src/rv32i_core_top.h`（`ext_rst` 高有效 ⇒ 取反）+ 测试 wrapper 透传。
- **行为面**：AXI 侧状态从「只能被框架 `default_reset` 清除」扩到「可由上层显式驱动」
  ⇒ 满足 ADR-084 §2.2 的「mux 与下游 slave **同窗口**复位」；非复位期逐拍行为不变。
- spec：capability `axi4-full-slave-burst` **ADDED**「`TcmAxiSlave` MUST 提供低有效复位」（4 Scenario）。
- 新护栏 `scripts/verify_tcm_axi_slave_rst_n.sh`（R1 端口 / R2 复位 pattern（排除注释行）/ R3 登记表 /
  R4 全实例化点驱动 + `--self-test` 四投毒）；锚点 `DUAL_BACKEND_PARITY_PAIRS` 310 → 311。

## 2026-11-30 — `TcmAxiSlave` 的写响应**保持到 `bready`**（修 DMA 写死锁）

change `axi-tcm-slave-b-response-hold-2026-11`（ADR-084 **D3** · Accepted）。

- `include/axi4/tcm_axi_slave.h`：`bvalid` 由**组合单拍脉冲**改为 **`b_valid` 寄存器保持到 `bready`**
  （置 1 优先于清 0）⇒ ⇒ 合规 master（`AxiDma` 的 `bready` 在 `w_last` 之后一拍才拉高）**不再死锁**。
- `aw_ready` 增加 **`!b_valid`** 门控 ⇒ 写方向**单 outstanding 跨 B 握手**（否则新 AW 会插进未取走的 B
  ⇒ 响应丢失 / `bid` 中途变化）。
- **端口面零变化**；读侧零改动；`DCacheSync`（恒 `bready=1`）语义不变（B 相位后移 1 拍）。
- spec：capability `axi4-full-slave-burst` **ADDED**「`TcmAxiSlave` MUST 遵守同一相位分离与响应保持形态」。
- 新护栏 `scripts/verify_tcm_axi_slave_bvalid.sh`（组合 `bvalid` / 缺保持寄存器 / 缺 `aw_ready` 门控 ⇒ 红）。

## 2026-11-30 — AXI 互连窗口表**两两不重叠**（编译期拒收）

change `axi-interconnect-window-overlap-guard-2026-11`（ADR-081 · Accepted rev.4）。

- 库层新增 3 个**纯 constexpr** 判据（`include/axi4/interconnect_common.h`）：
  `axi_window_overlap`（**溢出安全**：小数减大数 + 比 size，禁 `base + size`）·
  `axi_windows_non_overlapping`（O(N²) 全对比较 · 泛型）·
  `axi_first_overlapping_pair`（`i*1000+j` · −1 = 无重叠 · 供二分定位）。
- 三个互连组件（`AxiInterconnect4x4` / `AxiLiteMatrix2x2` / `AxiLiteCrossbar`）
  在**类作用域**接入重叠守卫 ⇒ 重叠窗口表在**编译期拒收**（诊断含
  `axi-window-overlap-guard`；单窗口非法仍走 `axi-window-single-guard`）。
- **行为说明**：2×2 此前把「s0 优先」当作重叠的解（该解**未被任何规范性契约定义**）
  ⇒ 现在编译期失败；非重叠表的端口面与运行期行为**逐位不变**。
- 新增护栏 `scripts/verify_axi_window_overlap_guard.sh`（G1–G8 + `--self-test`，
  真编译 TU；消费者集合发现式派生 ⇒ 新增消费者未接守卫即红）。

## 2026-11-27 — S4b P4：s1–s5 五个从口的总线级回环判据（`checks` 10 → 16）

change `rv32i-soc-peripherals-interconnect-2026-11`（P4 = 判据）。

- `tb_riscv_soc` 新增 **A10–A14**：UART `CTRL(0x0C)` / TIMER `LOAD(0x00)` /
  SPI `BAUD(0x10)` / I2C `PRESCALE(0x10)` / PWM `PERIOD(0x00)` 各一段
  「写 → 读回 → 写 GPIO `DATA_OUT`」程序（7 字 · 编码走库编码器），判 `gpio_out`。
- 每段**独立 SoC 实例** ⇒ 5 个读值互不覆盖；5 个写入值**互不相同且都 ≠ 目标外设复位值**
  （SPI/I2C 复位 0x64、PWM 复位 0xFF ⇒ 否则「写没生效」会撞值而失去判别力）。
- 期望值**全部手推**（段基址派生自 `rv32i_mem_map.h`，`static_assert` 保证 4 KiB 对齐）。
- **A15（同批追加·实测缺口）**：PWM `PERIOD(0x00)` 的**复位值 0xFF**（不写）。
  A10–A14 全是「写 → 读回」⇒ ⇒ 若某窗口**单点错位**到「同偏移也可写」的外设，写和读
  都落到同一个错误外设 ⇒ 读回值一致 ⇒ 该条仍绿（**实测**：PWM 窗口指向 GPIO ⇒ 15 条全绿）。
  PWM 的 0xFF 是 word 0 中**唯一非零**的复位值 ⇒ 任何错位都 ≠ 0xFF ⇒ 必红。
- `.sv` 侧同步加 6 段同值判据（A10–A15）⇒ 两侧**等式** 16 == 16
  （tsv `interp_checks=16` / `min_checks=16` / `scenarios=12` / `spec_checks=11`）。
- 登记残留盲区：UART / TIMER / SPI / I2C 的「单点窗口错位」仍无 SoC 级判别力
  （四者 word 0 复位值都是 0；SPI/I2C 的 word 4 又同为 0x64）
  ⇒ 该形态由 P1 的逐从口单测（`test_axi_lite_crossbar`）+ `SocCrossbarMap` 的
  8 条 `static_assert` / 7 条 target 断言承担。

## 2026-11-27 — S4b P3：SoC 侧换成 **2×6 Lite 互联** + 6 个 MMIO 外设（D-3 = 本批不引物理引脚）

change `rv32i-soc-peripherals-interconnect-2026-11`（P3 = SoC 装配；D-3 已由用户裁决）。

- `SocLiteMap`（2 窗口）→ **`SocCrossbarMap`**（**8 窗口** ⇒ 库层 8 段逐段派生）
  + **8 条 `static_assert`**（逐段 == 库层表 ⇒ 手写基址字面量会**编译失败**）
  + 7 条 `target` 意图断言（CLINT/DMA → `kErr`；6 个真实外设各落一个从口）。
- `AxiLiteMatrix2x2` → **`AxiLiteCrossbar`**（2 主 × 6 从）⇒ ⇒ 6 个外设全接：
  s0 GPIO · s1 UART · s2 TIMER · s3 SPI · s4 I2C · s5 PWM。
- **D-3 = 本批不引物理引脚**：5 个新外设的物理输入 tie 常量（`uart_rx` / `spi_miso` /
  `i2c_sda_in` / `i2c_scl_in`）· 物理输出不接根 ⇒ ⇒ **根端口面保持 10 根**
  （GPIO 的 `gpio_in` / `gpio_out` 是 S4a 既有根端口 ⇒ 不动）。
- 产物形态：module 集合 **12 → 17**（12 − 1 矩阵 + 1 互联 + 5 外设）· 顶层端口仍 **10**。
- 判据：`tb_riscv_soc` **checks=10 fails=0**（A1–A9 全绿，含 A7 MMIO 写值 · A8 DECERR 不挂死 ·
  A9 MMIO 读值回路）· `--check-products` **PRODUCTS-CHECK: PASS**（module 集 / 端口面 / lint /
  双形态等价）· `verify_examples_rtl_sim.sh` 全绿。

## 2026-11-27 — S4b P2：MMIO 地址表追加 **TIMER 段**（D-1）+ `AddressDecoder` 补 `timer_cs`

change `rv32i-soc-peripherals-interconnect-2026-11`（P2 = 库层地址表；D-1 已由用户确认）。
**公开面变更**（已登记 `.rddf/checks/public-api-surface.md`）：

- `riscv::kTimer` = `0x8010_7000`（4 KB · **追加在末尾** ⇒ ⇒ **既有 7 段基址零移动**），
  全部**派生**（`kMmioBase + 7 × kMmioSegmentBytes`）⇒ ⇒ 禁手写第二份。
- `riscv::kMmioBytes`：`0x7000` → **`0x8000`**（8 段 × 4 KB · 仍**派生**）⇒ ⇒
  核内 pre-cache 分流的 MMIO 窗口随之右移一格（该段此前落进 D-L1 ⇒ 现走 MMIO 通道；
  既有程序**零影响** —— 无程序触碰该段）。
- `riscv::ADDR_TIMER_BASE` / `ADDR_TIMER_SIZE` / `ADDR_TIMER_END`（派生自库层表）。
- `riscv::AddressDecoder`：**+1 个具名输出** `timer_cs` ⇒ ⇒ **片选 10 个**（2 TCM + **8 MMIO**）+ `error_cs`
  ⇒ ⇒ **11** 个片选类输出 ⇒ ⇒ **端口命名棘轮零新增债**。
- 判据：`test_address_decoder`（10 用例 / 163 断言）—— TIMER 段首字节只命中自己、
  窗口末字节 `0x8010_7FFF` 命中 TIMER（`local = 0xFFF`）、`local_addr` 减**自己**的基址、
  第一个外字节 `0x8010_8000` 报错 ⇒ ⇒ 变异 N1（`in_timer` 恒 0）/ N2（`timer_local` 减错基址）
  **实测转红**。

## 2026-11-27 — S4b P1：新增 `AxiLiteCrossbar`（2×6 AXI4-Lite 互联，数据面用 chlib stream 组合）

change `rv32i-soc-peripherals-interconnect-2026-11`（P1 = 新 IP；SoC 装配属 P3）。
**新增公开头** `include/axi4/axi_lite_crossbar.h`（子目录头 ⇒ 不进顶层公共头活账）：

- `axi4::AxiLiteCrossbar<Map, ADDR_WIDTH = 32, DATA_WIDTH = 32>`：**2 master × 6 slave**，
  每面 19 根 Lite 通道（全部具名）+ `rst_n`；无 ID / burst / last；地址不重定基。
- `axi4::AxiLiteMapWindow{base, size, target}` + `axi4::kErr`（`interconnect_common.h`）：
  窗口目标 = slave 索引或 `kErr`；未命中也路由到同一 ERR 档（互连自应答 DECERR）。
- 数据面由 `chlib::stream_mux` / `stream_demux` / `round_robin_selector` 组合：
  AW/AR = mux 选主 → demux 选从（第 7 路 = ERR）；W = 每 master demux → 每 slave mux；
  B/R = 每 slave demux → 每 master mux（末档 = 本地 DECERR 流）。
- 语义：握手当拍锁存路由（写 / 读独立）· 每方向独立 RR（握手后推进）· 单 master 单 outstanding ·
  **同一 slave 的写/读各自串行**（第二个 `ready` 与 `valid` 一起为 0）· `bresp/rresp = DECERR`。
- 判据：`tests/test_axi_lite_crossbar.cpp`（双后端 · 20 TEST_CASE / 508 断言）+ 7 条变异自证
  （M1/M2/M3/M4a/M4b/M5/M6/M7 全部实测转红；M6 = 编译期 `static_assert`）。

## 2026-11-24 — IP 冻结：`riscv-mini` 的判据完备（MMIO 通道核级判据 + 层次化等价纳入 19 根 axil + 集成契约）

change `rv32i-ip-freeze-2026-11`（用户 2026-11-24 裁决「先把 IP 做完备并归档，再继续 SoC 批次」）
⇒ ⇒ **不改端口面 · 不改行为 · 不改公开符号**，只补「IP 自己的接口被单独验证过」这一格。

### ① 新 target `test_rv32i_core_mmio`（7 用例 / 50 断言）

DUT = `Rv32iCoreTop` + **响应式 AXI4-Lite 从设备 stub**（可编程 ready 延迟 / `rdata` / `bresp` / 反证档 `dead`）。

- **AC1 读值**：程序 `lui/lw/addi/sw/jal`（`lw` 后跟**非 MMIO 后继** ⇒ 逼出「读数据 mux 用当拍地址选路径」的缺陷）
  ⇒ ⇒ `obs_data_write_data == 0x5A`（`obs_data_addr == 0x8010_2000`） ⇒ ⇒ **不新增端口**（用「存回去」把读值变成可观测量）。
- **AC2 计数**：store 事件 **1** · 写回 **3**（x4 = 0x8010_2000 / x6 = 0x5A / x7 = 1）。
- **AC3 事务依赖（两侧夹逼）**：从设备**不应答** ⇒ 程序**永不完成**（store 不提交 · `arvalid` 保持到窗口末）
  ⇒ ⇒ 证明 AC1 的「完成」不是核自说自话。⚠️ 初稿的「事务拍数上界」已 dated 订正 —— 它会把实现时序写进判据。
- **AC4** `bresp = rresp = 3`（DECERR）⇒ 程序照常完成（`AxilMmioMaster` 忽略响应码的现状被**显式**记录下来）。
- **AC5 非 MMIO 零变化**：无 MMIO 的程序 ⇒ `axil_*` 请求线**从未拉高**（⇒ 证明分流方向正确：字节地址 0 不进 MMIO 旁路）。
- **AC6 AXI-Lite 握手协议**：VALID 保持到握手 · VALID 期间载荷稳定 · **完成事件不得早于 B 响应** · 总线地址 == 手推值。
- **AC7 慢从设备**（`ready_lat = 3`）：事务照样完成，且 VALID 窗口**真的跨多拍**（`arvalid` / `awvalid` 高位拍数 ≥ 3）。
- **判别力实测（先见红 · 全部还原复绿）**：
  - **M8** 读数据 mux 退回 S4a 缺陷形态 ⇒ **3 用例转红**
  - **M9** 分流方向反转 ⇒ **6 用例全红**
  - **M-A**（critic 指出的二阶逃逸面）master 在 `ar_fire` 就锁存 `rdata`（早于 `rvalid`）⇒ **4 用例转红**（靠 stub「`rdata` 只在响应拍有效、其余拍给逐拍变化的垃圾值」）
  - **M-B**（同）写完成在 AW∧W 握手即报 `ready`（不等 `bvalid`）⇒ **AC6f 转红**

### ② `test_rv32i_hier_rtl` 追加第 4 个用例：19 根 `axil_*` 的逐拍等价

- 8 根 axil 输入受驱动（开环「恒快从设备」）· 11 根 axil 输出被观测 + 4 根值锚 ⇒ ⇒ `compare` **equal**。
- 观测面**非常量自证**（`axil_awvalid` / `axil_araddr` 随拍变化）· 手推锚（读地址 0x8010_2004 · 写地址 0x8010_2000 · 写数据 0x5A）。
- **判别力**：篡改 `assign top_axil_awaddr = …` ⇒ 等价性**转红**。

### ③ `examples/riscv-mini/AGENTS.md` 新增「IP 集成契约」段

七条（端口面 / 复位极性 / MMIO 通道与分流判据 / 事务语义 / **错误语义现状** / `irq` 缺失 = polling-only / 已知限制）
+ 复用方的两个高频坑（核级 8 根输入 MUST tie 0 · MMIO 请求 MUST NOT 进 D-L1）。

### ④ critic 轮次 1 的处置（REJECT · 1 BLOCKER + 5 SHOULD_FIX + 3 NIT · 全部已修或已记 backlog）

- 🔴 **BLOCKER（已修）**：`proposal` AC1 与 `design` §1.1 写「**地址 0** 的 store 数据 == 0x5A」——
  实现是 `sw x6, 0(x4)`（**MMIO 写** 0x8010_2000，与 SoC 级 A9 逐字一致）⇒ ⇒ 旧措辞在本程序里
  **无对应事件**（地址 0 的 store 属 AC5 的非 MMIO 程序，数据 53）⇒ ⇒ 两处均已 dated 订正。
- **SHOULD_FIX 已采纳并实测**：① `design` §3 的变异表（AC3 行随反证档失效）⇒ 换成实测过的
  M8/M9/M-A/M-B/T2 ② `design` §4 第 4 条「事务上界 ≤ 4 拍」⇒ 改「单拍完成脉冲 + 一直等」
  ③ AGENTS.md 覆盖度 **20/39 → 21/39**（`obs_data_write_data` 也是本批新增观测）+ 补**结构性盲区**
  （恒 0 的 `awprot`/`arprot` 与 `bresp`/`rresp` 漏接判不出）④ stub 的 `ready_lat` 改为
  **每事务独立**窗口（原来只作用于首个请求 ⇒ 写通道 VALID 窗口退化成 1 拍）⑤ 新增 AC6f / AC7
  ⑥ AC3d / AC6d / AC6e 明确标注「**激励 / 模型良构性**，不是 DUT 判据」。
- **NIT 已清**：文件头 `bvalid` 规则改为「AW **与** W 都握手」· proposal T1 行的判据组数 5 → 7 ·
  CH4 锚点按实测**上调**（core_mmio 34 → 44 · hier_rtl 40 → 78；脚本规则「上调无需理由」）。
- **未修（记 backlog · `scope_exceeded`）**：`verify_example_assertion_quality.sh` 头部注释与
  AGENTS.md 端口表两个警告块里的「核自有 32 条」是 **S4a 残留**（非本 diff）。

### ⑤ 锚点与登记

- `CTEST_TOTAL` **276 → 277** · `EXAMPLES_TEST_SOURCES` **21 → 22** · `verify_example_assertion_quality` 的
  CH4 新增一行（`test_rv32i_core_mmio` 下限 34）+ hier 行描述补 19 根 axil 面。
- `examples/riscv-mini/AGENTS.md` 的 target / source 计数按实测订正（19 个 ctest target · 20 个 test source）。

## 2026-11-24 — S4a（P3–P5）：核的 MMIO 通道贯通 SoC（分流 + Lite 互联 + GPIO 回环）

change `rv32i-soc-mmio-channel-2026-11`（**S4a**）的 P3 / P4 / P5 —— 从「库层地址表 + 核侧 master」
推进到「**端到端可用的 MMIO 通道**」。

### ① 核顶层（P3）· 端口面 34 → **53**

- 新增 **19 根 `axil_*`**（11 OUT + 8 IN）作为 AXI4-Lite 主口（G-9）⇒ 核自有 32 → **51**（12 IN + 39 OUT）。
- **pre-cache 分流**（G-9.3）：判据 = 地址 ∈ **MMIO 段**（边界派生自库层 `kMmioBase` / `kMmioBytes`
  ⇒ ⇒ **禁手写字面量**）。⚠️ `riscv::in_mmio()` 是 constexpr（C++ 数值）⇒ ⇒ 不能作用于硬件值
  ⇒ ⇒ 用**同一对边界常量**构造硬件比较器（单一真相不变）。
- **两个 mux**：`data_ready` / `data_read_data`；⚠️ `data_write_en` / `data_write_data` / `data_strbe`
  **不分流**（观测事件与路径无关）。
- 🔴 **MMIO 请求 MUST NOT 进 D-L1**：`DCacheSync` 的 `aw_valid = we & req`（`d_cache_sync.h:287`）
  ⇒ ⇒ store-to-MMIO 会在 D-TCM 的 AXI 从口上发起**别名地址**的写（`TcmAxiSlave` 只看低 12 位）
  ⇒ ⇒ **静默污染 D-TCM**；读同理会白跑 burst fill（且 Lite 无 `r_last` ⇒ fill 永不完成 ⇒ 冻结）。
  ⇒ ⇒ `dcache.req = data_req & !in_mmio` · `master.preq = data_req & in_mmio`。
- 核级 TB 的 **8 根新输入显式 tie 0**（C++ + `.sv` 两侧同值）⇒ ⇒ 核级 **24 条判据零变化**。

### ② SoC 侧装配（P4）· 端口 8 → **10** · module 10 → **12**

- 新增根端口 `gpio_out` / `gpio_in`（8 bit）⇒ 根自有 6 → 8。
- 装配 `AxiLiteMatrix2x2<32,32,SocLiteMap>` + `AxiLiteGpio<8>`（均 `ch_layer` ⇒ 各成 module）。
- `SocLiteMap::windows` = `{kGpio.base, 4 KB}`（s0）+ `{0xFFFF_F000, 4 KB}`（s1 · 最高 4 KB ⇒ 核永不发）
  ⇒ ⇒ ⚠️ **禁**低位窗口（地址 0 会路由到未接的 s1 ⇒ 挂死）。
- **零未驱动**：matrix 的 m1 面 11 根 + s1 面 8 根**显式 tie 0**；`rst_n` = `!ext_rst`；
  GPIO 的 `irq` / `gpio_dir` **不落根**（G-5 / 非用户可见 IO）。

### ③ 判据（P5 + critic 追加）· SoC 级 7 → **10** · 程序 7 → **12 字**

- 程序（**手推编码 + 机器复验**）：`sw`@字节地址 0（D-L1 路径）· `lui`/`lw`/`sw` @GPIO（MMIO 旁路）
  ⇒ ⇒ `store_count == 2` · `writeback_count == 6` · **`gpio_out == 0xA5`**（新增 A7）。
- **A8（新增）**：独立 4 字程序读 `0x8010_0000`（未接的 CLINT 段）⇒ MUST 得到 **DECERR** 且程序继续
  ⇒ ⇒ `writeback_count == 3`（挂死 ⇒ 冻结在 1）。
- **A9（critic BLOCKER 后追加）**：MMIO **读值**回路 —— `gpio_in`=0x5A → `lw` → 一条**非 MMIO** 指令 → `sw` 回 DATA_OUT ⇒ MUST `gpio_out == 0x5A`。
  🔴 **为什么必需**：`data_read_data` 在 **M2 级组合消费**（`rv32i_pipeline.h:345`），而消费那拍的 `data_addr` 已是**后继**指令 ⇒ ⇒ 原实现用**当拍** `addr_in_mmio` 选路径 = **选错源**（两条路径各有**保持寄存器** ⇒ ⇒ 错源是「上一条走该路径的指令的旧值」）⇒ ⇒ 静默错值。
  ⇒ ⇒ 原 9 条判据**结构性失明**（读值不在 SoC 根端口 · `gpio_in` tie 0 ⇒ 错源与正源碰巧同值）。
  ⇒ ⇒ **修法**：选择线改为与 M2 元数据**同门控锁存**的 `rd_path_mmio`（门控 = `!data_ready` = 流水线 `mem_stall`，与 `m2_*` 的 `->next` 逐字同源）。**先红后绿**：A9 先加、不改实现 ⇒ `fails=1`；改完 ⇒ `checks=10 fails=0`（核级仍 24/24）。
- 两侧同值：C++ `RESULT: checks=10 fails=0` · `.sv` TB `checks=10 fails=0`（`interp_checks == min_checks == 10`）。
- 库层新增 `riscv::LUI`（`AUIPC` 是 `pc + imm` ⇒ 表达不了「与 PC 无关地装载基址」）。

### ④ 判别力自证（六条变异 · 全部实测转红后还原复绿）

M1 分流取反（核级 3 红 · SoC A7 红）· M2 MMIO 走 D-L1（SoC 4 红）· M3 两条边对调（3 红）·
M4 两条边同源（2 红）· M5 低位窗口 + M1（3 红）· M6 `gpio_in` 未驱动（发射 **fail-closed**）。
⚠️ **M1 在 SoC 侧只有 A7 转红**（计数仍到 (2,6)）⇒ ⇒ 这正是 A7 存在的理由。

### ⑤ 载体重算

核端口契约表 **34 → 53**（`examples/riscv-mini/AGENTS.md`）· C6 快照 **32 → 51** ·
`verify_riscv_soc_core_ports.sh` V1/V2/V3 期望 **53 / 51** · SoC 产品面表（10 → 12 module · 8 → 10 端口）·
`examples-rtl-sim-targets.tsv` 的 SoC 行（`interp_checks`/`min_checks` **9** · `spec_checks` 4）·
ADR-077 dated addendum（V1 / V2）⇒ ⇒ **决策不变**。

## 2026-11-24 — S4a（P2）：核侧 AXI4-Lite 主设备 `AxilMmioMaster`

change `rv32i-soc-mmio-channel-2026-11`（**S4a**）的 P2 —— MMIO 通道的**核内一端**。
**示例侧新增头**（`examples/riscv-mini/src/`）⇒ ⇒ **库层公开面不变**。

### ① 新组件 `AxilMmioMaster`（26 端口）

- **请求面 7 根**（核内 MEM 级驱动）：`preq` / `pwe` / `paddr` / `pwdata` / `pstrbe` →
  `ready`（**单拍完成脉冲**）/ `prdata`（**保持寄存器**）。
- **AXI4-Lite 主口 19 根**（与 `AxiLiteMatrix2x2` 的 `m0_*` 同型）。
- `bready` / `rready` 恒 1 · `awprot` / `arprot` 恒 0 · 复位 `rst` **高有效**（接核 `ext_rst`）。

### ② 三条硬约束（都有判据钉住）

1. **`ready` MUST 是单拍完成脉冲**：它进核顶层 `data_ready_calc` ⇒ ⇒ 若为电平，
   「store 提交事件」会在**整个事务期间**持续为高 ⇒ ⇒ 事件计数**灌水**（S4a-0 的同类陷阱）。
2. **`awvalid` / `wvalid` / `arvalid` MUST 保持到各自握手**，且 VALID 期间
   `awaddr` / `wdata` / `wstrb` MUST 稳定 ⇒ ⇒ 故它们由**发送当拍锁存**的寄存器驱动。
3. **`aw_done` / `w_done` 分离** ⇒ ⇒ AW 与 W **同拍发起**但**各自**等 READY（相位分离，
   不假定从设备的接受顺序）。

### ③ 判据（新 target `test_axil_mmio_master` · 5 用例 / 58 断言）

逐拍手推表（`eval_combinational` + `tick` 各一次 ⇒ 采样**本拍**组合输出）：写事务 VALID 序列 ·
`awready` 延迟时的相位分离（`wvalid` 先撤、`awvalid` 保持、地址不随 `paddr` 变）· 读事务
`rvalid` 延迟 4 拍时 `ready` **仍只有一拍** · 两事务 ⇒ 两脉冲 · 复位后全撤
+ `bready`/`rready` 恒 1 · `prot` 恒 0。

**判别力自证**：① `ready` 改电平 ⇒ 2 用例转红；② `awaddr` 直接接输入（不锁存）⇒ 1 用例转红；
两者还原后复绿。

### ④ 计数锚点

`CTEST_TOTAL` **275 → 276** · `EXAMPLES_TEST_SOURCES` **20 → 21** · non-perf **264 → 265**。

## 2026-11-24 — S4a（P1）：MMIO 地址表扩成**库层全表**（G-6）+ `AddressDecoder` 派生化

change `rv32i-soc-mmio-channel-2026-11`（**S4a**）的 P1 —— 库层地址面（G-6）。
**零行为变化**（既有片选与其取值**逐项不变**）⇒ ⇒ 核级 24 条判据**零变化**。

### ① `rv32i_mem_map.h` ⇒ **7 个 MMIO 段**（**库层全表** · G-6 裁决）

- 段序**顺延派生**（每段 **4 KB** · 自 `0x8010_0000`）：`kClint` / `kUart` / `kGpio` / `kSpi` /
  `kI2c` / `kPwm` / `kDma` ⇒ ⇒ **禁手写 `0x7000`**（`kMmioBytes` 由 `7 × kMmioSegmentBytes` 派生）。
- `in_mmio(byte_addr)` = 「地址 ∈ **MMIO 段**」⇒ ⇒ **核内 pre-cache 分流的唯一判据**
  ⇒ ⇒ ⚠️ **方向 MUST 是「∈ MMIO 段」**（取反会让字节地址 **0** 落进 MMIO 旁路 ⇒ ⇒ 核级 TB 挂死 ⇒ ⇒ G-9 订正块）。
- **10 条编译期 `static_assert`**（段序连续 · 窗口覆盖全部 7 段 · 与 D-TCM 不重叠 · 对齐）
  ⇒ ⇒ 改表 ⇒ ⇒ **编译失败** ⇒ ⇒ 零漂移。

### ② `address_decoder.h` ⇒ **改派生** + **补 4 片选**（总片选 **9**）

- 7 个 MMIO 基址 / 容量**全部派生**自库层表（原先 `ADDR_CLINT_BASE` 等是**手写** ⇒ ⇒ 两份真相）
  ⇒ ⇒ 顺带订正文件头表格「I-TCM / D-TCM **64 KB**」的**既有漂移**（真实容量 **16 KB**）。
- 新增输出 `spi_cs` / `i2c_cs` / `pwm_cs` / `dma_cs` ⇒ ⇒ **2 TCM + 7 MMIO + `error_cs` = 10 个片选类输出**
  ⇒ ⇒ **公开面变更**（已登记 `public-api-surface.md`）。

### ③ ⚠️ 修一处**既有 ODR 隐患**

`address_decoder.h` 把 `rv32i_mem_map.h` **include 在 `namespace riscv { … }` 内部** ⇒ ⇒ 该头的
`namespace riscv` 变成**嵌套** ⇒ ⇒ 符号落进 `riscv::riscv::kItcm` ⇒ ⇒ 而**直接 include 它的 TU** 里是
`riscv::kItcm` ⇒ ⇒ **两个 TU 里是两个不同实体** ⇒ ⇒ **ODR 违规**（且「谁先 include」决定符号落哪 ⇒ ⇒ 顺序依赖）。
**实测现象**：测试文件直接用 `in_mmio` ⇒ 编译报「did you mean `riscv::riscv::in_mmio`」⇒ ⇒
**include 移到 namespace 之外** ⇒ ⇒ 全仓**单一** `riscv::kItcm` / `riscv::in_mmio`。

### ④ 判据（追加到既有 `test_address_decoder`）

新增 2 个用例（**期望值全部手推**）：7 段基址 + 4 KB 容量 + **每段首字节只命中自己** +
窗口**最后一字节**（`0x8010_6FFF` ⇒ 命中 DMA）+ **第一个外字节**（`0x8010_7000` ⇒ 报错）
+ 窗口**之前**的空洞（`0x800F_FFFF` ⇒ 报错）+ `in_mmio` 的**边界闭区间**语义 +
**`local_addr` 的 7 路 mux**（`base + 0x40 ⇒ 0x40` ⇒ ⇒ 片选与 `local_addr` 是**两条独立的
mux 链** ⇒ ⇒ 只判片选时「某分支减错基址」**不可见**）。
判别力自证：把 `spi_local` 错接 `i2c_base` ⇒ ⇒ **1 用例转红** ⇒ 还原复绿。

## 2026-11-24 — S4a-0：提交事件端口脉冲化（`dbg_wb_write_en` / `obs_data_write_en`）

change `rv32i-commit-event-pulse-2026-11`（**S4a 的硬前置**）—— **观测面语义订正**，
**端口名 / 方向 / 位宽零变更** ⇒ ⇒ 核端口面仍 **34** ⇒ ⇒ C6 快照不动。

### ① 观测面：两根「提交事件」端口由**电平**改为**单拍脉冲**

- `Rv32iPipeline::dbg_wb_write_en`（`include/cpu/pipeline/rv32i_pipeline.h`）
  ⇒ ⇒ `wb_stage.write_en & !mem_stall` ⇒ ⇒ 与 `commit_count` **同口径**
  （`commit_valid = … & !mem_stall`）⇒ ⇒ 反压期间不再持续为高。
- `Rv32iCoreTop::obs_data_write_en`（`examples/riscv-mini/src/rv32i_core_top.h`）
  ⇒ ⇒ `pipeline.data_write_en & data_ready_calc`（**总线侧派生** ⇒ ⇒ 对 store 而言
  = `aw_fire` = 写地址握手拍）⇒ ⇒ 每次 store **恰好一拍**。

### ② ⚠️ 实施期实测推翻初稿的**三处前提**（判据 + 修法 + 判据形式）

| # | 初稿 | 实测 | 订正 |
|---|---|---|---|
| C1 | AC1 的程序（`addi`·`lw`·`addi`·`jal`）旧实现**必红** | 旧实现 `wb_high = 3` = 写回条数 ⇒ **零灌水** ⇒ **恒绿** | 固件改为「**3 条 `rd≠0` 写回类指令 + 1 条冷 `lw`**」⇒ 旧实现 `wb_high = 12` ⇒ **必红** |
| C2 | 两根端口都加 `& !mem_stall` | `data_write_en` 在**功能路径**上 ⇒ ⇒ **组合环** ⇒ ⇒ 仿真 **`FATAL: Cycle detected in IR graph during topological sort`** | 拆成两处：写回事件在**流水线**（纯观测面）门控；store 事件在**核顶层总线侧**派生 ⇒ ⇒ **零功能变化** |
| C3 | 判据 = 「停顿期间逐拍为 0」 | `mem_stall` **不是顶层端口** ⇒ ⇒ 核外**不可观测** | 改为可观测形式：**事件次数 == 手推条数** · **每 rd 恰好一次** · **相邻重复 == 0** |

⇒ ⇒ **灌水的充要条件**（实测确立）：反压发生时 **MEM/WB**（= EX/MEM 指令的**前 2 条**）里
恰有一条 `rd≠0` 的写回类指令 ⇒ ⇒ 故冷 load 前 MUST 有 **≥ 2 条** `rd≠0` 的写回类指令。

### ③ 判据载体 = **既有** `test_rv32i_soc_dual_parity.cpp`（**追加**一个双后端用例）

⇒ ⇒ **零新增 test target** ⇒ ⇒ `CTEST_TOTAL` / `DUAL_BACKEND_PARITY_*` /
`VERILATOR_E2E_TOTAL` **锚点零变更** ⇒ ⇒ 既有写回 golden **逐项不变**。

### ④ 判别力自证（实测转红）

- **M1**（去掉写回端口的 `& !mem_stall`）⇒ ⇒ `wb_events = 12` · `x3` 写回 **9** 次 ·
  相邻重复 **8** ⇒ ⇒ **3 条断言转红**
- **M3**（两根事件端口对调）⇒ ⇒ `wb_events = 0` ⇒ ⇒ **转红**
- ⚠️ **store 事件端口的脉冲化今日不可判别**（今日 store 路径不反压 ⇒ **恒绿**）
  ⇒ ⇒ **恒绿判据撤除** ⇒ ⇒ 判别力归 **S4a**（MMIO 事务必然多拍）⇒ ⇒ **如实登记**

## 2026-11-23 — S3 遗留的 3 项裁决收口（基线 / 护栏判据 / S1 归档）

S3 归档后交用户裁决的 3 项遗留，本 commit 全部处置（裁决记录见各项）。

### ① S3 的 `T0.1`（记录产物 sha256）⇒ **改为「记当前值作 S4 的基线」**

- **不补记 S3 的「改动前」指纹**：取历史值要 `git checkout 46810a5` + **两次全量重建**
  （「还原源码 ≠ 复原 · 二进制也是状态」）⇒ ⇒ 且 S3 是**有意**改产物的 ⇒ ⇒ 指纹对 S3
  **不是判据** ⇒ ⇒ 而它想守的「产物面」已由**结构化判据**覆盖（`verify_hierarchical_rtl`
  R1–R8 + **R8′ 顶层端口表 == 手推 34 根** · `verify_flat_rtl_emit` ·
  `rv32i_rtl_sim_env.sh` 的 `checks=24 fails=0`）。
- **改为**：新建 `.rddf/checks/rv32i-soc-product-baseline.md` ⇒ 记三份**产品级**产物的
  sha256（**核扁平** `top.v` · **核层次化** `top.v` · **SoC 层次化** `top.v` + 各自的
  `manifest.json`）+ 复算命令 + **变更规则表**（哪类改动变哪个指纹、谁判对错）+ 明确
  「**指纹不是判据**」。
- ⚠️ **顺带记下一个结构事实**：核扁平与核层次化的 `manifest.json` 指纹**相同**
  ⇒ ⇒ `manifest` 只记顶层端口表 ⇒ ⇒ **端口面变了三个 manifest 都会变**，而 `top.v` 的指纹
  对**形态**敏感。

### ② `verify_verif_migration_state.sh` ⇒ **改为逐行判自洽**

- **根因**：`scripts/lib/verif_migration_state.py` 写死「`kind=soc` 的行**恰好 1 条**」
  ⇒ ⇒ 那是「仓里只有 1 个 SoC 单元」的**过时实现假设**（不是判据语义）⇒ ⇒ S1 登记
  `tb_riscv_soc`（第 2 条）后变成 fail-closed ⇒ ⇒ **覆盖面归零**（2 个单元**一个都没判**）
  ⇒ ⇒ `--self-test` 同样崩溃（原 4 类投毒全部因异常而中断）。
- **处置**：主路径改为「**逐行**判态 A / 态 B，任一不自洽即红」⇒ ⇒ 覆盖从 **0** 扩到 **2** 个
  SoC 单元；**防「删行缩面」不另造锚点**（`REGISTERED_SOC` 已在
  `verify_examples_rtl_sim.sh` 守桶守恒）。
- **自测同步**：4 类投毒 → **5 类**（新增「只破坏**第二行**的自洽性 ⇒ 必须红」作为
  **逐行判的判别力自证** —— 若实现只判第一行，该投毒会**仍绿** ⇒ 判据力为零）。
- ⚠️ **已知边界（如实登记）**：归档门（`--require-closed`）在多单元下只判
  `generated=yes`（已宣称闭口）的单元，`generated=no` 的**跳过**⇒ ⇒ 单行时代归档门能拦的
  「停在未迁态就归档」这一格退化为**文档纪律**；而「**宣称已迁却没迁**」仍由**主路径**抓住
  （态 B 但 `.verif` 缺失 = 回潮 ⇒ 红）。

### ③ `riscv-soc-skeleton-2026-11` ⇒ **补 `.openspec.yaml` 并归档**

- 该 change **已实施并验收**（`2cab7fb` + `62337b0` + `c321848` · verifier **13/13 PASS**），
  缺 `.openspec.yaml` ⇒ ⇒ `openspec validate` 报「No deltas found」⇒ ⇒ `validate --all` 长期 1 failed。
- **处置**：按其 `proposal.md` §Capabilities **已写明**的路径（无 spec delta ⇒ `--skip-specs`，
  先例 6/6）补 `.openspec.yaml`（含 `skip_specs: true`）⇒ ⇒ 归档为
  `openspec/changes/archive/2026-11-23-riscv-soc-skeleton-2026-11/`。
- **效果**：`openspec validate --all` 由 **52 passed / 1 failed** 转 **52 passed / 0 failed**。
- 顺带同步**失效路径指针**：`ADR-077` 的「关联 change」段 + AC 映射载体行 · 母 improvement 的
  AC 载体路径 + `进度:` 字段 · S1 验收报告的判据来源路径（仓内先例：ADR-049 / 051 / 052 / 053
  的关联 change 指针在归档后同样指向 `openspec/changes/archive/…`）。
### ④ 如实登记：`perf_regression` 的顺序依赖（**pre-existing** · 本次未修）

- **现象**：本轮第一次跑全量 `ctest` 时 `perf_regression`（ctest #115）报
  `cannot open .../perf_results.json` ⇒ ⇒ 随后两次复跑（`ctest -L perf` 与全量 `ctest`）
  均 **275/275 绿**。
- **机制**（读 `tests/benchmark/CMakeLists.txt` + `tests/CMakeLists.txt` +
  `tests/benchmark/test_perf_subprocess_isolation.cpp`）：`perf_regression` 读的是**仓库根**的
  `perf_results.json`（gitignored 产物，由 `perf_tests --all --report=json` 生成）；
  该文件的生命周期由三方共同决定 —— ① `perf_results_clean`（FIXTURES_SETUP，先删）
  ② `perf_three_way` / `perf_tests`（生成）③ `perf_subprocess_isolation` 的 RAII
  `Restore`（备份到 `__saved` → 结束时 `remove` 再恢复）⇒ ⇒ **恢复依赖「开始时有文件」**。
- **判定**：**与本次改动无关**（本次零代码 / 零测试 / 零 CMake 改动 —— 只动
  `docs/` `scripts/` `openspec/` `.rddf/`）⇒ ⇒ 属**既有的顺序依赖 flaky**
  （CTest 调度顺序变化即可触发）。⇒ **本次不修**（不在 S3 遗留的 3 项裁决范围内）⇒
  ⇒ 交用户裁决是否立项（可选修法：给 `perf_regression` 加 `FIXTURES_REQUIRED perf_tests`
  式的产物前置，或让 `perf_subprocess_isolation` 的 `Restore` 在无备份时**保留**生成的文件）。


## 2026-11-23 — S3：D-L1 的 AXI4 full 主口 + 真 line + **接入核**（D-Cache 首次上生产路径）

**背景**：G-7 裁决 = **full AXI4 主干**（2026-11-23 · 用户）；S3 一次做完（不拆 S3a/S3b）。
调研同时查出 `DCacheSync` 的**真缺陷**（当前不可观测，接上就暴露）：内部 line = 128 bit（4 字），
但 `axi_rdata` 只有 32 bit ⇒ fill 是 `zext<128>(axi_rdata)`（只填低 32 位）· 读是
`bits<31,0>(cache_data)` ⇒ **`offset` 完全不参与数据选择** ⇒ ⇒ **同一 line 的 4 个地址恒读第一个字**。

**本次**（三阶段，同一 change `rv32i-dcache-burst-2026-11`）：

1. **`chlib::DCacheSync` 重写**（191 → 296 行）
   - AXI 侧：简化握手（`axi_*` · 7 根）→ **AXI4 full 5 通道**（AR/R/AW/W/B · 19 根）
   - 读 miss = **4-beat burst fill**（`ARLEN=3` / `ARSIZE=2` / `ARBURST=INCR`）；写 = write-through **单 beat**
   - **修「假 line」**：`addr[3:2]` 参与**读选择**与**写更新**；fill 的 4 beat 各落一个 lane
   - **前端新增 `strbe[4]`**（`SB`/`SH` 只写选中字节；AXI 侧 `w_strb` 同源）
   - ⚠️ **`ready` / `miss` 改为组合**（对**当拍 `addr`**）：旧 `miss` 来自 `sread` ⇒ 与
     `addr` **错位一拍** ⇒ 一接进流水线，反压就判在**错误的请求**上。⇒ ⇒ `req` 因此成为
     **真握手**（MUST 保持到 `ready=1`）
   - ⚠️ **`rdata` 改为保持寄存器**（**S2 的冻结语义强制**）：已签批 `rv32i-memory-timing` 要求
     「MEM/WB 寄存器 MUST 被冻结」⇒ ⇒ load 完成后的下一拍若被下一条访存的反压冻结，
     结果装不进 MEM/WB ⇒ ⇒ 解冻那拍 MUST 仍能读到该 load 的数据 ⇒ ⇒ 数据不能是随 `addr`
     变化的组合量。⇒ 数据数组因此走 `aread`（组合读）⇒ **hit 仍是 1 拍**
2. **新增 `axi4::TcmAxiSlave`**（`include/axi4/tcm_axi_slave.h`）：把 `DataTCM` 包成
   AXI4 full slave（`ARLEN`/`AWLEN` 递增 burst · 字节地址 → 字地址 · `w_strb` → `strbe`）
3. **核接线**（`Rv32iCoreTop`）：`pipeline ↔ DCacheSync ↔ TcmAxiSlave ↔ DataTCM`（TCM 旁路）
   - **`data_ready ← !data_req | cache.ready`**（`data_ready` 是**无条件**冻结信号 ⇒ 空闲拍被
     cache 的 `ready=0` 拖低会**永久冻死**流水线 —— 实测踩中：24 条核级判据 23 条红）
   - **`Rv32iPipeline` 新增 `data_req`**（`MEM 级有效 & (load|store)`）：cache 读**有副作用**
     （miss ⇒ AXI burst）⇒ 不能像 TCM 那样对**每条**指令都读（否则 miss 风暴）

**观测面变化（如实登记）**：多拍访存 ⇒ `data_write_en` / `wb_write_en` 呈**电平**（同一事务连续
多拍）⇒ 相关判据改为「**事务计数**」（连续相同 `(addr,data)` 折一）+ 保留序列/配对断言；
`perf_load_use_stalls` 8 → **6**（两处 load→use 的 load 都 miss ⇒ 每处只剩 1 检测拍，S2 的 `& !mem_stall` 口径；
并在固件**末尾补一条 hit 形态**的 load→use ⇒ 恢复已签批「load-use 停顿 4 拍」形态的**固件级**载体）；
核级计时预算 23 → **45** 拍（3 次 miss × 8 + 2 检测拍 + 4 拍 hit 形态保持，分段分解见测试注释）。

⚠️ **公开面变更**（已登记 `.rddf/checks/public-api-surface.md`）：`DCacheSync` 的 `axi_*` 7 根
→ AXI4 full 19 根 + 前端 `strbe`（+1）；`Rv32iPipeline` 新增 `data_req`；**新增**公开头
`include/axi4/tcm_axi_slave.h`。⇒ 下游 MUST 同步。
⚠️ **核的 34 端口面零变化**（AXI 全在核**内部** —— ADR-073 ⑫）；产物字节会变。
⚠️ **`d_cache_async.h` 的同样缺陷不修**（登记为已知边界 · async 未接入生产路径）。
⚠️ **`TcmAxiSlave` 的 AW/W 分拍** ⇒ 连续 store 各多 1 拍（真写缓冲 = 独立立项）。

**验证（实测）**：`ctest` **275/275** · `run_all_ported_tests` PASS 29 / FAIL 0 ·
`rv32i_rtl_sim_env.sh` PASS（`checks=24 fails=0`）· `verify_hierarchical_rtl` / `verify_flat_rtl_emit` /
`verify_examples_rtl_sim` / `verify_dual_backend_parity` / `verify_no_duplicate_rv32i_headers` 全绿 ·
`test_cache_sync` **24 用例 / 80 断言**（双后端）· 新 `test_tcm_axi_slave` **2 用例 / 18 断言**（双后端）。

## 2026-11-23 — S2：RV32I MEM 级反压（`data_ready` 真消费）

**背景**：已签批 spec `openspec/specs/rv32i-memory-timing/spec.md` 的
「MEM 级的反压接口 MUST 有可观测的语义」要求「上游拉低就绪信号 ⇒ MEM 级 MUST 冻结其
装载寄存器 + 向前级发 stall + 有效链保持」，并要求「MUST 存在能拉低该就绪信号的 DUT 与
用例」。实测实现里 `Rv32iPipeline.io().data_ready` 在 pipeline **内部零消费者**
（只被核从 `dtcm.io().ready ≡ 1` 接线）⇒ ⇒ 该 Requirement 的第二个 Scenario 不成立。
⇒ ⇒ S2 是**已签批 spec 的未实现条款补齐**（implementation gap · 零 spec delta）。

**本次**：
- **`IdStage` 新增 `freeze` 输入**（**冻结**语义 · 与 `stall` 的「装气泡」语义分离）
  ⇒ ⇒ 反压期间 ID/EX **保持**（含 valid）⇒ EX 级那条指令**不被丢弃**；
  若复用 `stall` 会装气泡 ⇒ 该指令既不执行也不退休（静默丢指令）。
- **`Rv32iPipeline`** 新增反压冻结链（`mem_stall = !io().data_ready`）：
  `EX/MEM` / `M2` / `MEM/WB` 三组寄存器冻结 · `IF/ID` 与 `ID/EX` 同时停 ·
  **退休计数被门控**（否则冻结的 `mem_valid_out` 会每拍 +1 ⇒ 同一条指令重复计数）。
- **同族计数器一并门控**（critic 审稿发现的**实质缺陷**）：`perf_branch_count` /
  `perf_control_stalls` / `perf_branch_mispredict` / `perf_load_use_stalls` 在反压期间
  都会因「EX 级指令多拍驻留」而每拍 +1（与 `perf_instructions` 的重复计数同族）
  ⇒ ⇒ 四处全部加 `& !mem_stall`（纯 load-use 场景 `mem_stall=0` ⇒ 行为不变）。
- **不新增 `perf_mem_stalls` 端口**：`ADR-069:176` 的「另立计数器**或**显式分档」⇒
  本 change 选**显式分档**（反压**不计入** `perf_load_use_stalls`，并用测试断言钉住）
  ⇒ ⇒ 核的 **34 端口面不变**（S3 接总线口时一次成型）。
- 新测试 `tests/test_rv32i_mem_backpressure.cpp`（**7 用例 / 89 断言**）：反压冻结 ·
  有效链自洽 · 手推 stall 拍数（`perf_instructions` 差 == N）· **覆盖自证**
  （去掉拉低驱动则判据必失败）· 口径分档 · **同族计数器不被污染**（变异自证：
  去掉门控 ⇒ 转红）。
- 4 个直连 `IdStage` 的既有测试显式驱动新输入（未驱动 ⇒ 读到未定义值）。

⚠️ **核侧产物字节会变**（`mem_stall` 是**真实端口**上的逻辑 ⇒ Verilator 不做常量折叠）：
新增的 mux / 反相器留在产物里（**当前恒 0，S3 接总线时活起来**）。
⚠️ **顶层端口表零变化**（34 根 · 名 / 方向 / 位宽 / 顺序逐字不变）。
⚠️ **行为零回归**：24 条判据全过 · `test_rv32i_soc_dual_parity` 逐拍等价（两后端）·
`perf_load_use_stalls` 口径不变（load-use 仍 4 拍 · 手推）。
⚠️ **ADR-069 V4 的口径界定**：「M2 / MEM/WB′ 装载使能恒定（不随**停顿**冻结）」的
「停顿」= **load-use 停顿**（ADR `:134` 明文把 T3 反压排除在本 ADR 范围外）⇒
本 change 的冻结是**显式例外**，load-use 期间 `mem_stall=0` ⇒ V4 意图完整保留。

## 2026-11-23 — R3e：核的 **34 端口契约表归位到核侧**（`examples/riscv-mini/AGENTS.md`）

**背景**：核的 34 端口契约表（`Rv32iCoreTop` 的产品端口面）此前住在 **SoC 侧**的
`examples/riscv-soc/AGENTS.md` ⇒ ⇒ **被描述的对象**（核）没有自己的接口契约 ⇒ ⇒
读「核 = 可独立验证的 IP」的人要去 SoC 目录找核的接口 ⇒ ⇒ 归属倒置。

**本次**：34 行表 + 其前言迁到 `examples/riscv-mini/AGENTS.md`（新章「核 IP 的 **34 端口契约表**」）
⇒ ⇒ SoC 侧该节改为**指针**（不再重复该表 ⇒ ⇒ 避免两份真相）
⇒ ⇒ 护栏 `scripts/verify_riscv_soc_core_ports.sh` 的期望表指针切到核侧（`AGENTS_MD`）。
⇒ ⇒ **顺带订正一处指错的脚本**：原前言写「期望表由 `scripts/verify_examples_rtl_sim.sh` 解析」
⇒ ⇒ 实测唯一消费者是 **`verify_riscv_soc_core_ports.sh`**（V1/V2/V3）⇒ ⇒ 已改正。

⚠️ **零行为变化 / 零端口变化**（表的内容逐字未动；护栏 V1/V2 仍绿 ⇒ ⇒ 34 根端口表不变）。
⚠️ 护栏 `--self-test` 的 7 条投毒**不受影响**（投毒流程与表所在路径无关）。

## 2026-11-23 — RV32I 核改名 R3c：头文件 `rv32i_pipeline_top.h` → `rv32i_core_top.h`

**背景**：改名批（`openspec/changes/riscv-core-rename-2026-11/`）的第三批 · **路径面**。
R3a（模块类型名 `870cda5`）+ R3b（C++ 类名 `a82eda1`）已完成 ⇒ ⇒ 本批把**文件名**统一。

**本次**：`git mv examples/riscv-mini/src/rv32i_pipeline_top.h → rv32i_core_top.h`
⇒ ⇒ 连带更新 = 5 处 `#include`（核 TB · 2 个 Catch2 测试 · SoC 根 · 探针脚本）·
`verify_no_duplicate_rv32i_headers.sh` 的 `SOC_TOP_HEADER` 与 **33 处自检 fixture**
· `verify_examples_rtl_sim.sh` 的自检 fixture 行 · `verify_hierarchical_rtl.sh` 的推导源注释
· 登记面（`examples-rtl-expectations.md` · `port-naming-registry.md` 的**当前态描述**）·
8 处活文档（两个 `AGENTS.md` · `include/cpu/AGENTS.md` · `include/cpu/riscv/rv32i_mem_map.h`
· `rv32i-microarchitecture.md` · `rv32i-rtl-delivery-and-sim.md` · `02-component-design.md` ·
`examples/riscv-mini/CMakeLists.txt`）。

⚠️ **公开面登记**：头文件改名记入 `.rddf/checks/public-api-surface.md` 的
「已移除 / 已改名的公开符号」节（移除/改名表行数锚点 **31 → 32**）⇒ ⇒ 下游若
`#include "rv32i_pipeline_top.h"` ⇒ ⇒ **MUST 改 include 路径**。
⚠️ **端口面零变化 / 行为零变化**（34 根顶层端口逐字不变；核侧三份产物逐字节不变）。
⚠️ **存量不追溯**：`port-naming-registry.md` §4.1「消化留痕」的**历史行保留旧路径**
（该表是**具名消化**的活账 ⇒ ⇒ **改名不是消化 ⇒ MUST NOT 追加行**）；ADR / 旧 review /
旧 plans / 教学样例（`COMPONENT-LIFECYCLE-GUIDE` 的示意代码仍带已删除的 `ext_clk`）本批不动。

## 2026-11-23 — RV32I 核改名 R3b：C++ 类 `Rv32iPipelineTop` → `Rv32iCoreTop`

**背景**：改名批（`openspec/changes/riscv-core-rename-2026-11/`）的 **R3b** —— C++ 侧类名。
R3a 已把 SoC 产物里的模块类型名统一为 `Rv32iCoreTop`（`870cda5`）。

**本次**：C++ 类 `Rv32iPipelineTop` → **`Rv32iCoreTop`**（含构造默认实例名
`rv32i_pipeline_top` → `rv32i_core_top`）⇒ ⇒ 改动点 = 核的头 + 激励驱动 TB + 2 个
Catch2 测试 + SoC 根的 `ch_layer` + 探针脚本 + `verify_examples_rtl_sim.sh` 的自检
fixture + tsv / 期望源 / 两个用户文档。

⚠️ **行为零变化**：类名**不进**端口名（端口名来自 C++ **成员名**）也不进 module 名
⇒ ⇒ `examples/riscv-mini` 的 **flat / 层次化 / 带固件初值**三份产物**逐字节不变**。
⚠️ **端口面零变化**（34 根顶层端口逐字不变）。
⚠️ **模拟日志的节点名前缀随之变**（`rv32i_pipeline_top.*` → `rv32i_core_top.*`）
⇒ ⇒ 判据 = `scripts/verify_node_names_single_source.sh` 绿。
⚠️ **公开面登记**（符号级改名 ⇒ 跨仓下游须迁移）：
`.rddf/checks/public-api-surface.md` 的「已移除 / 已改名的公开符号」节已登记。

## 2026-11-23 — RV32I 核改名 R3a：SoC 产物里的模块类型名 `Rv32iCoreComplex` → `Rv32iCoreTop`

**背景**：同一个核在仓内有三个名字且互不一致（C++ 类 `Rv32iPipelineTop` · 产物模块类型名
`Rv32iCoreComplex` · 头文件 `rv32i_pipeline_top.h`）⇒ ⇒ 与 `Rv32iSocTop` 不对称。
改名批拆三批（`openspec/changes/riscv-core-rename-2026-11/`）：**R3a** 模块类型名 ·
**R3b** C++ 类名 · **R3c** 文件名。

**本次（R3a）**：SoC 层次化产物里的核 module 名 `Rv32iCoreComplex` → `Rv32iCoreTop`
⇒ ⇒ 改动点 = `examples/riscv-soc/src/rv32i_soc_top.h` 的 `ch_layer` 类型名 ·
`tb_riscv_soc.cpp` 的冻结期望集 · `scripts/verify_riscv_soc_core_ports.sh` 的
`CORE_MODULE` · `.rddf/checks/soc-rtl-expectations.md` · 两个 `AGENTS.md` ·
`docs/usage_guide/02-component-design.md` 的样例。

⚠️ **模块类型名 = 当前产品名 · 非契约**（ADR-077 D2）⇒ ⇒ 改名**不需要** architect
⇒ ⇒ **已签批 spec `rtl-hierarchical-output` 零 delta**（它钉的是**成层集合 7** +
**交付粒度 8 module** ⇒ 本批两者都不碰）。
⚠️ **端口面零变化**（34 根顶层端口的名字/方向/位宽/顺序逐字不变 —— `top_core_*` 前缀由
**实例名** `core` 决定 ⇒ 不受模块名影响）。
⚠️ **核侧产物逐字节不变**（模块类型名**只**出现在 SoC 侧 ⇒ `examples/riscv-mini` 的
flat / 层次化 / 带初值三份产物 sha256 不变）。

## 2026-11-23 — ELF → init_data 端到端装载链路（方案 a · `rv32i-firmware-loading` 收口）

**背景**：`firmware-load-chain`（2026-11-14）已裁决**路线 A**（初值经 `ch_mem::init_data`
⇒ 产物自带 `initial` ⇒ 零端口变更），但它与「ELF 装载」之间的**接缝从未构建**：
`tools/rv32i-fw-dump` 的三种产物在仓内**零消费方** ⇒ ⇒ 真 ELF **跑不起来**。
2026-11-23 用**真工具链**（`riscv64-unknown-elf-gcc`）实测，在
`scripts/verify_rv32i_fw_dump.sh`（D0–D6）**全绿**的情况下挖出 **4 个真缺陷**
⇒ ⇒ 根因是「对从未演练过消费者的接口，单测护栏结构性失明」（fixture 是**单段** ELF）。

**本次交付**：

| 项 | 内容 |
|---|---|
| 工具 4 修 | ① `manifest` 的 `regions[]` 丢 D-TCM（`covered` 判据错）② `mem`/`vh` 遇**多区域**从「静默拼接」改为 **exit 3** ③ **入口 MUST == `kPcReset`**（否则装出来必砖）⇒ exit 3 ④ **重定位检查**从**空循环**改为读 **section header**（非空 `SHT_RELA`/`SHT_REL` ⇒ exit 3） |
| 工具新增 | **`--format mem-split --out <dir>`** ⇒ `<dir>/itcm.mem` + `<dir>/dtcm.mem` · **行号 = 区域字索引**（空洞补零）· 字节→字索引换算**只在一处** |
| 核级 TB | `tb_rv32i_soc --firmware <dir>`（**零 `prog_*` 写** · ITCM 尾部填 NOP · 协议行 `FIRMWARE-TRACE:`）· `--emit-rtl --firmware <dir>`（镜像进产物 `initial`） |
| SoC 级 | `Rv32iSocTop` 新增 `itcm_init`/`dtcm_init` **构造参数**（**零端口变更** ⇒ 根端口仍 8）· `tb_riscv_soc --firmware <dir>`（协议行 `SOC-FIRMWARE-TRACE:`） |
| 判据 | `verify_rv32i_fw_dump.sh` 扩 **D7–D12** + `--self-test`（投毒自证）· **新** `verify_rv32i_elf_e2e.sh`（**E0–E6**：端到端 + 3 条投毒 + **env-gated** 真工具链 leg） |
| CI | `.github/workflows/ci.yml` 加 3 个 step · `.rddf/checks/guard-reachability.md` 双向 1:1 同步 |

⚠️ **行为收紧（非破坏性）**：`mem`/`vh` 多区域、入口不符、非空重定位表三条从
「静默接受/静默拼接」改为 **exit 3 + 诊断**。仓内**零消费方** ⇒ ⇒ 无下游迁移。

⚠️ **期望值一律手推**：`.text` 的 4 个编码（`0x10002083` / `0x00108113` / `0x10202223` /
`0x0000006f`）与仓库编码器 `riscv::LW/ADDI/SW/JAL` **交叉校验一致**；`.data` = `0x5A` @
D-TCM 字索引 **64**。E2 断言 `lw ⇒ x1=0x5A` · `addi ⇒ x2=0x5B` · `sw ⇒ 0x104/0x5B`
⇒ ⇒ **`.data` 真的经真实读通路读回**（不是「loader 返回成功」）。

⚠️ **SoC 级观测面只有两个计数**（ADR-072 D1）⇒ ⇒ `.data` 读回的承重判据在**核级**；
SoC 级只判「固件真的在跑」（`store_count=1` / `writeback_count=2` 手推）。


**背景**：RV32I 此前「一个组件既是核又是 SoC」（`Rv32iPipelineTop` 同时持有 pipeline + ITCM/DTCM）
⇒ 想换缓存化的核就必须连存储器、TB、登记一起换。ADR-077（`Accepted` · 2026-11-23）裁定
**两级顶层**：核复合体（IP 级 · 住 `examples/riscv-mini`）+ SoC 根（`Rv32iSocTop` · 住本新目录）。

**本次交付（S1 = 纯结构骨架 · 核零改动）**：

| 项 | 内容 |
|---|---|
| 新目录 | `examples/riscv-soc/`（`src/rv32i_soc_top.h` · `src/soc_trace_counter.h` · `tb_riscv_soc.cpp` · `tb_riscv_soc.sv` · CMake · AGENTS.md） |
| 产物形态 | **10 module**（`top` / `Rv32iCoreComplex` / `SocTraceCounter` / 7 个 stage/hazard/mux）· 顶层端口 **8**（框架 2 + 根自有 6） |
| 观测面 | 两个**根自有**计数器（`store_count` / `writeback_count`）⇒ 满足签批 spec `rtl-soc-output` 的「≥2 个随激励变化的量」 |
| 判据 | 两侧各 **7** 条（`interp_checks == min_checks == 7`）· 三条变异自证（移出观测 / 两源对调 / 两源同源 ⇒ 各自必红） |
| 新护栏 | `scripts/verify_riscv_soc_core_ports.sh`（34 端口契约 + 无微架构副本 + 两条兄弟边 · **7** 条投毒各自必红 · 已挂 CI） |
| 核零改动 | `examples/riscv-mini/**` 与 `include/**` 一字不动（24 条核级判据仍 `checks=24 fails=0`） |

⚠️ **手推值为何是 1 与 3**：7 字程序（与核级**同源**）⇒ 1 条 `sw` · 3 次写回（x1/x2/x3）⇒
两值**不同** ⇒ 两个事件源接反 / 同源时观测值变化 ⇒ 判据可抓（同值则恒绿）。

⚠️ **`rtl-soc-output` 的措辞歧义已登记**（不改 spec）：其「module 数 == 成层 IP 实例数 + 1」
在**嵌套成层**时字面读法（顶层直接实例化 = 2 ⇒ 3）与产物（10）不符；机械判据
（`check_products` CHECK 1 比对**产物 module 集**）无歧义 ⇒ 按**全树**读法（9 + 根 = 10）。
修订点登记为「第三次装配时」。

---

## 2026-11-22 — 收口「层次化 + 固件初值」组合变体（原登记为「独立排期」）

**背景**：该组合变体在两份验收报告里被显式递延 ——
`.rddf/reviews/hier-rtl-product-surface-verify-2026-11.md`（「另一维（固件链路）⇒ **独立排期**」）
与 `.rddf/reviews/rv32i-rtl-delivery-sim-verify-2026-11.md`（「`--hierarchical` 与 `init_data`
正交 ⇒ 需要时按同一模式加一个即可」）。`docs/developer_guide/rv32i-rtl-delivery-and-sim.md`
§3.4 也一直写着「**层次化形态暂无 fw_init 变体**（本次不做）」。

**本次结论：零新增发射代码即已可用** —— 发射入口并入 TB 自身后，
`--hierarchical`（库层 CLI 的既有选项）与 `--firmware-init`（选设计工厂）**走两条独立路径**
⇒ ⇒ 同时给两个标记就得到组合变体：

```bash
tb_rv32i_soc --emit-rtl --hierarchical --firmware-init --out <dir> --emit-hygiene
```

**判据补齐（把「文档声称」变成「机械判定」）**：`scripts/verify_rv32i_fw_init_rtl.sh` 新增 **F7**：

| 条目 | 判据 |
|---|---|
| **F7a** 形态成立 | 产物 MUST 含 **≥ 2** 个 module 且含根 `top`（否则「层次化」已静默退化成扁平）|
| **F7b** 初值仍落盘 | 与 F3 **同一组**手推固件字（I-TCM[0..3] + D-TCM[64]）|
| **F7c** 端口面同源 | 顶层端口表 == 扁平带初值产物的（**逐字逐序**）|
| 自检 | 新增一条投毒：把层次化产物**压成单 module**（复用 `scripts/lib/flat_rtl_emit_check.py`）⇒ ⇒ **F7a 必红** |

⇒ ⇒ **为什么三条缺一不可**：只判 F7b ⇒ 「初值在」与「形态对」是两件事；
只判 F7a ⇒ 「多 module」也兼容「初值被 codegen 吞掉」（两个标记的实现路径不同）。

**文档同步**：`docs/developer_guide/rv32i-rtl-delivery-and-sim.md` §3.4 的「本次不做」改为
「已可用 + 判据指针」· `examples/riscv-mini/AGENTS.md` 的 RUN 段新增第 ④' 条 ·
`examples/riscv-mini/tb_rv32i_soc.cpp` 头注释标注两标记正交。

**验证**：`scripts/verify_rv32i_fw_init_rtl.sh` PASS（F0/F1/F2/F3/F4/F5/F7）·
`--self-test` PASS（3 条负向对照各自转红，含新增的压平投毒）·
实测组合产物 = **8 module** · 顶层端口 **34** 根（与扁平带初值**逐字逐序相同**）·
手推固件字**全部落盘**。

## 2026-11-22 — RV32I SoC 示例的**三角色分离**（发射入口并入 TB 自身 · 薄壳清零）

**改了什么**：

- **形态对齐**：RV32I SoC 此前是「**三个发射薄壳** + 一份手写 `.sv` TB」的形态 ⇒ ⇒
  与 `examples/axi4` / `examples/stream` 的**三角色分离**（设计头 `*_top.h` → 激励驱动
  `tb_*.cpp` → 激励源 `tb_*.{verif,sv}`）**不同型** ⇒ ⇒ 本次收敛为同型。
- **新增**：`examples/riscv-mini/tb_rv32i_soc.cpp`（**激励驱动**）⇒ ⇒
  · **默认模式** = **验证模式**（解释器路径 · 装载 7 字小程序 ⇒ **24 条手推判据**
    ⇒ `RESULT: checks=24 fails=0` ⇒ ⇒ 与 `.sv` TB **同 24 条**、**实现独立**
    ⇒ ⇒ 两侧**互为跨后端佐证**（期望值**同一份登记**
    `.rddf/checks/examples-rtl-expectations.md#riscv-mini-rv32i-soc`）；
  · `--emit-rtl` = **扁平** RTL 产物 · `--emit-rtl --hierarchical` = **层次化**产物
    （`--hierarchical` 是**库层 CLI 的既有选项** ⇒ 位置无关）·
    `--emit-rtl --firmware-init` = **带固件初值**的扁平产物。
- **删除**三个发射薄壳：`emit_rtl.cpp` / `emit_rtl_fw_init.cpp` / `emit_rtl_hier.cpp`
  ⇒ ⇒ **产物逐字节不变**（`top.v` + `manifest.json` 在**卫生产物**（`--emit-hygiene`）
  与**默认产物**两侧均 `cmp` 一致 ⇒ ⇒ 产品面**零漂移**）。
  ⇒ ⇒ 这是 change `emit-cli-into-example-2026-11` 的「**RV32I 侧 3 个样板薄壳 ⇒
  独立立项**」那一项的落地。
- **登记面**：`.rddf/checks/examples-rtl-sim-targets.tsv` 的 RV32I 行
  `kind=dut` → **`kind=target`**（`target=tb_rv32i_soc` · `emitter=tb_rv32i_soc` ·
  `emitter_args=--emit-rtl` · `interp_checks=24`）⇒ ⇒ **自发行** ⇒ ⇒ 护栏的
  **⑨**（C++ 侧条数等式）+ **⑨'**（自发行 MUST 登记 `interp_checks > 0`）**首次覆盖**
  RV32I ⇒ ⇒ `examples/CMakeLists.txt` 的 `CH_TRACKED_EXAMPLE_TARGETS` **27 → 28**
  ⇒ ⇒ 覆盖守恒等式 `28 == 16 ∪ 12`。
- **fail-closed**（与 `examples/axi4` 同型）：默认模式收到**任何**未知参数 ⇒ exit **2**；
  发射模式缺 `--out` ⇒ exit **2**（MUST NOT 回落到库层默认 `rtl_out/`）。

**护栏与消费者同步**（旧名归零）：

| 位置 | 处置 |
|---|---|
| `scripts/verify_examples_rtl_sim.sh` | `kind=hier` 自检 fixture 的 `emitter` → `tb_rv32i_soc` + `emitter_args=--emit-rtl --hierarchical` |
| `scripts/verify_hierarchical_rtl.sh` | `RV32I_HIER_EMITTER` → `build/examples/riscv-mini/tb_rv32i_soc`（调用加 `--emit-rtl --hierarchical`）|
| `scripts/verify_dtcm_read_timing.sh` | 发射器 → `tb_rv32i_soc`（调用加 `--emit-rtl`）|
| `scripts/verify_rv32i_fw_init_rtl.sh` | **两个**发射器 → **同一个** `tb_rv32i_soc`（基线 = 无参 / 带初值 = `--firmware-init`）⇒ ⇒ F0–F5 五项判据 + `--self-test` **全部保留** |
| `scripts/rv32i_rtl_sim_env.sh` | 扁平 / 层次化**共用**同一个二进制（靠模式标记区分）|
| `.github/workflows/ci.yml` | 构建目标 → `tb_rv32i_soc` |
| `examples/disabled_examples.txt` | 移除 `emit_rtl_rv32i_soc_fw_init` 的归属登记（**判据面零丢失** ⇒ 见上表）|
| `examples/removed_examples.txt` | 新增三条**删除留痕**（理由 + 归位条件 + 「产物逐字节不变」证据）|

⚠️ **`.sv` TB 仍 MUST 保持手写**（`generated=no` = **终态**，不是欠账）：`.verif` 的
**封闭原语集**表达不了 4 个形态（首事件捕获 / 窗口内集合成员 / 序列相邻差 / 跨拍单调不减）
⇒ ⇒ ADR-076 复核（2026-11-21）结论不变 ⇒ ⇒ 本次**不动**该结论，只新增**独立**的
C++ 侧实现（普通 C++ **无**封闭原语集 ⇒ 那 4 个形态**全部可表达** ⇒ ⇒ 判据面**零缺口**）。

## 2026-11-21 — 改进提案索引的**状态列**从 frontmatter 生成（+ 一致性护栏）

**改了什么**：

- **缺口**：`improvement-suggestions.md` 的状态列**人工维护** ⇒ ⇒ 必然漂
  （`.rddf/roadmap/phase-6-rtl-productization.md` §4 登记：「本轮三处漂移里 **2 处**出在索引表」）
  ⇒ ⇒ 根本修法 = 从 frontmatter `状态:` 生成 + 一致性护栏。
- **载体**：`scripts/lib/improvement_index.py`（**生成器 + 判据**）+
  `scripts/verify_improvement_index.sh`（薄壳 + **8** 条 fixture）⇒ ⇒ **已进 CI**
  （`build-and-test` · 无 gate ⇒ 排除类型 `none`）+ 护栏可达性登记表（`--render` 重新派生 ⇒ 双向 1:1）。
- **口径**：状态列 = **状态词 + 大量人工附注** ⇒ ⇒ **不能整表派生**（会丢附注）
  ⇒ ⇒ 只**刷新状态词**（`**word**`）⇒ ⇒ **emoji 与附注逐字保留**（fixture F7 钉死）。
- **判据**：索引表的词 == frontmatter `状态:` 的词 ⇒ ⇒ **两个漂移方向**都转红
  （frontmatter 改了没跟上 / 索引表手改了没跟上）；且 fail-closed
  （行形态异常 / 目标文件缺失 / frontmatter 缺 `状态:` / 状态列无 `**word**` 形态 ⇒ ⇒ 红）。
- ⚠️ **边界（明确不做）**：**不**判「每个 `.rddf/improvements/*.md` 都在表里」⇒ ⇒ 索引表是
  **提案池**（实施 / 归档后**从表移除**）⇒ ⇒ 那样判必假红（仓内 70+ 份 · 表里 **16** 份）
  ⇒ ⇒ 反向覆盖由「表内每行都必须有对应文件」承担。

**护栏首跑即抓到 3 处真实漂移** ⇒ ⇒ 全部对齐：

| 提案 | 索引表原值 | frontmatter | 处置 |
|---|---|---|---|
| `rv32i-isa-gap-closure-2026-11` | `draft` | `partial` | 索引表刷新 |
| `rv32i-hierarchical-example-2026-11` | `draft` | `approved` | 索引表刷新 |
| `openspec-purpose-placeholders-2026-11` | `implemented` | **缺 `状态:`** | frontmatter 补（对齐正文 + change 已归档）|

**实现期抓到的两个自身缺陷**（fixture 抓的 ⇒ ⇒ 证明 fixture 有判别力）：
① frontmatter 键正则只认 ASCII ⇒ ⇒ **`状态:` 是中文键** ⇒ ⇒ 永远解析不到 ⇒ ⇒ 护栏对每一行
都误判红；② 报错用 `%` 格式化时**占位符与参数个数不匹配**（Python 编译器不报错 ⇒ ⇒ 只有
fixture 能抓到）；③ `--render` MUST 用 `write`（`print` 追加尾部换行 ⇒ ⇒ 渲染结果多一个空行）。

## 2026-11-21 — 端口重名 `CHERROR` 的**触发**判别力补齐（假绿缺口闭合）

**改了什么**：

- **缺口**：`tests/test_port_name_parity.cpp` 的 `Ratchet 3` 只断言**名字**
  （`top_dup_prog_addr` / `top_dup_prog_addr_1`）⇒ ⇒ **删掉 `include/codegen_naming.h` 里的
  `CHERROR` 也全绿** ⇒ ⇒ 「`CHERROR` 的**触发**」从未被任何测试断言（假绿缺口）。
- **新增 2 个用例**（**同一 target** ⇒ ⇒ **`CTEST_TOTAL` 锚点不变**）：
  ① **正向**：显式端口名冲突 ⇒ 断言 `CHERROR` **被点名**（含 base `top_dup_prog_addr`
  + 节点 `top.dup.prog_addr`）**且**两个名字仍唯一（点名报告 ≠ 丢名）；
  ② **反向**：不重名 ⇒ 断言**该条消息不出现**（⚠️ **不是**断言「stderr 为空」⇒ 不受
  其它日志噪声影响）。
- **观测手段**：`CHERROR` ⇒ `log_level::error` ⇒ `std::cerr` ⇒ ⇒ 仓内**无**「最近一条
  error」的编程接口 ⇒ ⇒ 用 `tmpfile` + `dup2` 捕获（⚠️ **不用 pipe** ⇒ 缓冲区写满会
  **死锁**）⇒ ⇒ **RAII 还原**（`REQUIRE` 抛异常时 MUST 还原 ⇒ 否则后续用例诊断全丢）。
  ⚠️ **POSIX-only** ⇒ CI 平台 = 仅 Ubuntu（2026-11-03 裁决）⇒ macOS/Windows 无 CI 证据。

**判别力自证（两条变异，各自只打自己那一格）**：

| 变异 | 实测 |
|---|---|
| **M1**：删 `CHERROR`（保留变量使用 ⇒ 编译干净） | ✅ **仅正向红**（`:393`）|
| **M2**：报错**无条件**化（**保留** `reserved.insert` 占位副作用 ⇒ 名字行为零变化） | ✅ **仅反向红**（`:435`）|
| 还原 + **重建** | ✅ 复绿（40 断言 / 7 用例）|

⚠️ **M2 的第一次实现不纯**（用 `if (true)` 顶掉了 `reserved.insert` ⇒ ⇒ 连占位副作用一起改
⇒ ⇒ `Ratchet 3` 跟着红 ⇒ ⇒ 证据不纯）⇒ ⇒ **已重做为干净变异** ⇒ ⇒ 如实登记在
`.rddf/roadmap/phase-6-rtl-productization.md` §4（该行追加 dated 注记 · **不改写**原登记）。

## 2026-11-21 — `.verif` 的 `RESET` 指向框架复位端口 ⇒ **两端同源 fail-closed**（静默空操作硬化）

**改了什么**：

- **实测发现**（gpio **真实产品 DUT** + **真 verilator**）：`.verif` 的
  `RESET default_reset high N`（N = 1 / 2 / 4 / 5）⇒ ⇒ **两个后端都**不复位**：
  · **解释器**：`build_register` 给寄存器的 `rst_val` 是 **nullptr**
    ⇒ 复位期间 `instr_reg::eval` **只 return、不赋值** ⇒ 寄存器保持原值；
  · **渲染 TB**：`RESET` 的释放动作与**最后一个**时钟沿**同拍** ⇒ 该沿走 `else` 分支
    ⇒ 刚写下的复位值被**同拍覆盖**。
  ⇒ ⇒ 两端**一致地**什么都不做 ⇒ ⇒ 与「两端结论相反」不同，但同样危险
  （作者以为复位发生了 ⇒ 可能把期望值改成「不复位的值」⇒ **假绿**）。
- **硬化**：`.verif` 的 `RESET` 指向 manifest `role == "reset"` 的端口 ⇒ ⇒
  **两端同源 fail-closed**（`src/rtl_emit/verif_internal.h::verif_reset_port_violation`
  = 两端**同一个函数** ⇒ ⇒ 错误消息**逐字相同** ⇒ ⇒ 「两端同结论」不被破坏）。
  既有 `.verif` **零处**用 `RESET`（实测 grep）⇒ ⇒ 零破坏。
- **判据载体**：`tests/test_verif_wait_level.cpp` 新增「两端同源 fail-closed」用例
  （解释器拒绝 + 渲染器拒绝 + **消息逐字相等**）⇒ ⇒ **两条变异自证**：
  移除解释器侧检查 ⇒ 红 · 移除渲染侧检查 ⇒ 红 ⇒ ⇒ 还原复绿。
- **未闭合的相邻项**（**诚实登记**）：`RESET` 的**去断言与最后一个时钟沿同拍**这条
  **通用竞态**（数据端口也受影响）**仍开放** ⇒ ⇒ 登记 = 归档 change
  `2026-11-20-verif-wait-level-2026-11` 的 **B0 ②**（**待 architect 裁决**：修任一侧都会
  影响另一侧的同结论）⇒ ⇒ 本次只在 usage guide 里写明，**未**改渲染文本。
- **同步登记**：`docs/usage_guide/04-testbench-guide.md`（`RESET` 的已知边界）·
  `.rddf/checks/examples-rtl-expectations.md`（phase3a 节新增「⛔ 为什么该 TB MUST 保持手写」
  · SoC 节新增「✅ 2026-11-21 · ADR-076 后复核」）· `.rddf/checks/examples-rtl-sim-targets.tsv`
  （两行 `generated=no` 的 note 改成**结论性**表述 + **收窄后的**复核条件）。

**顺带闭掉的两件「重复开项」**（登记的复核条件已触发 ⇒ ⇒ 逐条评过 ⇒ ⇒ 结论写进文档）：

- **RV32I SoC TB**（`generated=no`）：原复核条件 =「封闭集新增『历史 / 集合 / 序列』原语 ⇒ 重开」
  ⇒ ⇒ **ADR-076 已新增 4 条** ⇒ ⇒ 复核条件**已触发** ⇒ ⇒ 逐形态重评：
  **5 个形态仍不可表达** + **1 个（S2 窗口内集合成员）只能降级表达** ⇒ ⇒ 结论不变
  ⇒ ⇒ 复核条件**收窄**为「能表达『条件捕获』/『跨端口合取』/『差 == 常量』/『单调不减』」。
- **phase3a TB**（`generated=no`）：原 note 写「迁移属 ADR-074 §7 的实施范围」⇒ ⇒ **像欠账**
  ⇒ ⇒ 改成**终态**表述 + 理由（6 条断言里 **1 条**（⑤ 运行期中框架复位）不可表达
  ⇒ ⇒ 迁 `.verif` 会**丢掉 ⑤** ⇒ ⇒ **判据面降级** ⇒ ⇒ 禁止迁移）。

## 2026-11-21 — 台账证据补齐（M-b 批）+ 双后端 parity 登记漏项闭合

**改了什么**：

- **`verify_ledger_evidence` 由红转绿**：`.rddf/improvements/uart-tx-fsm-live-logic-2026-10.md`
  的 `evidence:` 指向 `examples/spinalhdl-ported/uart/uart_tx.cpp` ⇒ 该文件在 uart_tx 迁移时
  已删除 ⇒ ⇒ 假证据 ⇒ ⇒ 改指 `examples/spinalhdl-ported/uart/uart_top.h`（FSM 的现居所）。
- **台账 `evidence:` 待补项 16 → 0**：16 份 `.rddf/checks/*.md` 补 `evidence:`（指向**机械核验
  该台账的护栏**）⇒ ⇒ `verify_ledger_evidence` 报「110 个台账 · **0 项待补**」。
  ⚠️ `docs-link-scope.md` 是**派生**文件 ⇒ ⇒ 改的是**派生器**
  （`scripts/lib/docs_link_scope.py --render` 现在输出 `evidence:` 头）⇒ ⇒ 派生与登记同源。
- **悬空指针清扫**（本次迁移删掉的文件在台账/文档/CI 注释里的残留引用 → 逐处加「已删除 ⇒ 现位于
  `<新路径>`」注记，**保留历史陈述**）：`uart_tx.cpp`（4 处）· `uart_rx.cpp`（2 处）·
  `stream_fifo_example.cpp`（3 处）· `counter.cpp`（1 处）。
- **`verify_dual_backend_parity` 由红转绿**：`tests/test_verif_history_primitives.cpp`
  （ADR-076 套件）带 `verilator_e2e` 标签却**不在** capability 的契约锁定清单里 ⇒ ⇒
  判 `unclassified-labeled-entry` ⇒ ⇒ 经 openspec change
  `dual-backend-single-backend-registration-2026-11`（**MODIFIED delta · 正常合并通道**）
  登记进 `dual-backend-test-coverage` 的「现有 9 个 verilator 测试 MUST 保留原状」Requirement
  ⇒ ⇒ **三个锚点不变**（66 / 286 / 80）⇒ ⇒ 修的是**分类**，不是覆盖面。
  ⚠️ 与已登记的 `tests/test_verif_wait_level.cpp` **同型**（同一份 `.verif` ⇒ IR 解释器 vs
  渲染 TB 真 verilator 实跑）⇒ ⇒ 前者已登记、后者漏登记 ⇒ ⇒ 本次补的是**登记面漏项**。

## 2026-11-21 — `fifo` / `gpio` / `quadrature_encoder` 迁移（8 个产品面 target 收官）

**改了什么**：

- `fifo`：`fifo_top.h`（具名 6 端口）+ `tb_fifo_stream_example.cpp/.verif`；4 scenario / **20** 断言
  = 复位空 · 顺序保持 · 5 元素序列恒等（metamorphic）· **容量边界 16**（D5 回归承重）。
- `gpio`：`gpio_top.h`（具名 5 端口）+ `tb_gpio_example.cpp/.verif`；6 scenario / **11** 断言
  = 复位 · 输出 1 拍寄存 · 输出使能 · 上升沿中断 · 中断使能 · metamorphic 恒定输入无中断。
- `quadrature_encoder`：`quadrature_encoder_top.h`（具名 7 端口）+ `tb_*` 套件；
  5 scenario / **15** 断言 = Z 清零初态 · 正向 4 倍频 · **往返回 0**（metamorphic）· 方向 · Z 清零。
- 删除三份 `*.cpp` 与 `emit_rtl.cpp`（发射入口 = TB 自身）；target 改名为
  `tb_fifo_stream_example` / `tb_gpio_example` / `tb_quadrature_encoder_example`。
- **顺带修正**：`tests/CMakeLists.txt` 的 `add_spinalhdl_ported_test(fifo fifo_example)`
  一直指向 **samples** 的 `fifo_example`（不是 spinalhdl-ported 的 FIFO）⇒ ⇒ 改为
  `tb_fifo_stream_example`。
- 棘轮登记表同步：删掉三份已删文件的未具名端口豁免（12 + 10 + 14 = **36** 条）⇒ 锚点 `1347 → 1311`。

**判据面的三个要点**：

- **D5 回归**：`full` 重新注入旧公式 ⇒ `capacity_16#1` 红（门限 31 ⇒ 永不置位）。
- **gpio 的 `spec_checks` 保持 0**（D1 裁决「移植简化」），判据全部是 impl-contract。
- **quadrature 的确定性起点**：框架复位把 A/B tie-off 为 0 ⇒ 同步器跟着走 ⇒ 位置不为 0
  ⇒ ⇒ 每个场景先用 **Z 上升沿**清零（两侧同源）。
- 变异自证：fifo `full` 恒 0 → 1 · 旧公式 → 1 · pop 不推进 → 11 · push 不推进 → 14；
  gpio 中断恒 0 → 1 · 忽略使能 → 1 · 输出不寄存 → 2；quadrature 无加法 → 3 ·
  Z 清零失效 → 10 · 方向取反 → 3。

## 2026-11-21 — `uart_tx` / `uart_rx` 迁移（三角色分离 + `.verif` 单一真相源）

**改了什么**：

- `uart_tx`：`uart_top.h`（具名 `frame_start`/`data`/`uart_tx`/`busy`）+ `tb_uart_tx_example.cpp/.verif`；
  3 scenario / **49** 断言 = 空闲恒高（含 16 采样计数）· 两帧（0x55 / 0x5A）逐位窗**首/尾两拍**断言。
- `uart_rx`：`uart_rx_top.h`（具名 `rx`/`prescale`/`data`/`valid`）+ `tb_uart_rx_example.cpp/.verif`；
  6 个 `@scenario` / **32** 断言 = 排空的复位态 · 两字节（0x96 / 0x69）· **metamorphic** 四字节序列
  + `valid` 单拍性 · **采样相位夹逼**（prescale=99 + 1/3 / 2/3 翻转点的 3 个探针）。
- 删除两份 `*.cpp` 与 `emit_rtl.cpp`（发射入口 = TB 自身）；target 改名为
  `tb_uart_tx_example` / `tb_uart_rx_example`（CTest 条目名不变）。
- 棘轮登记表同步：删掉两份已删文件的 **16** 条未具名端口豁免 ⇒ 锚点 `1363 → 1347`。

**方法变更（已登记，不降判别力）**：旧 TB 用**边沿时间戳**「测出」UART TX 的位宽再断言
「9 段等宽」；`.verif` 原语集**没有时间戳** ⇒ ⇒ 改为用 impl-contract **434** 锚定位窗 +
每窗**首/尾两拍**各断言一次（每位被钉在恰好 434；任何一位多/少一拍都会让某窗首或尾错）。
代价 = 434 成为必须与实现同步的常量（`docs` 与清单 `note` 都写明）。

**变异自证**：uart_tx —— MSB first `fails=16` · 起始位高 `fails=25` · 位宽减半 `fails=16` ·
停止位低 `fails=2`；uart_rx —— 重新注入 D7 位反转 `fails=7` · 重新注入 D6 硬编码采样点
`fails=2`（**只有相位探针红** —— 正是探针存在的理由）· `valid` 恒 1 `fails=16`。

**两条实施期发现**（都是「两侧同源」，不是分叉）：

1. **复位释放那一拍会误触发一帧**（数据输入被 tie-off 为 0 ⇒ `rx=0` ⇒ 下降沿检测真的启动一帧）
   ⇒ ⇒ `uart_rx` 的 `reset_state` 用 `prescale=0`（1 拍/位）+ 12 拍把它**排空**再断言。
2. **解释器必须落回寄存器 INIT**（框架修复见上一条 CHANGELOG 条目）—— `uart_rx` 是第一个
   `INIT != 0` 的 DUT。

## 2026-11-21 — `.verif` 解释器的框架复位 MUST 落回寄存器 INIT（与渲染式 TB 同终态）

**是什么**：`run_verif` 的 `apply_frame_reset` 之前只调 `Simulator::reset()`（实现是
「把**所有**节点清 0」）⇒ ⇒ `INIT != 0` 的寄存器会起在**错误初态** ⇒ ⇒ 与 RTL 路径
（`if (default_reset) reg <= <INIT>`）**分叉**。

**怎么发现的**：`uart_rx` 迁移（第一个 `INIT != 0` 的 DUT：`idle` / `rx_d` INIT=true）
⇒ ⇒ 解释器里接收器起在「非空闲」⇒ 整条帧解错、`valid` 提前。

**改了什么**：

- `src/rtl_emit/verif_run.cpp`：框架复位后按 `regimpl::get_init_val()` **回填**每个寄存器
  （`INIT` 是渲染侧复位分支的同源终态）。
- ⚠️ **不是**「驱动 reset 节点」：`build_register` 给寄存器的 `rst_val` 是 **nullptr**
  （`include/core/node_builder.h`）⇒ ⇒ 解释器的 `instr_reg::eval` 在复位期间**只 return、
  不赋值**（`src/ast/instr_reg.cpp`）⇒ ⇒ 驱动 reset 节点只**白白消耗 4 拍**，不产生
  「回到 INIT」的效果（实测）。真正的 INIT 语义在 `init_val` 上。
- `tests/test_verif_wait_level.cpp`：新增用例「寄存器 INIT 在框架复位后生效（不是清零）」
  —— `INIT=5` + 每拍 +1 ⇒ 框架复位后 `cnt == 6`（**手推**）。
  判别力：去掉回填 ⇒ 用例转红（`cnt got 5` 或 `1`，取决于是否保留释放拍）。

**回归面**：既有已迁移产品的 `interp_checks` **不变**（pwm 29 · counter_simple 258 ·
counter 9 · uart_tx 49），`verify_examples_rtl_sim.sh` PASS（17 项）。

## 2026-11-21 — `examples/spinalhdl-ported/counter/` 两份迁移（三角色分离 + `.verif` 单一真相源）

**改了什么**：

- `counter_simple`：`CounterSimpleTop`（具名 `value`）+ `tb_counter_simple_example.cpp/.verif`；
  2 scenario / **258** 断言 = `absolute_count`（先 `WAIT value low` 锚回绕点，再 255 拍绝对计数）
  + `period_256`（512 采样 / 256 对 `EXPECT_SEQ_SELF`）。
- `counter`：`CounterTop`（具名 `enable` / `clear` / `value`）+ `tb_counter_example.cpp/.verif`；
  5 scenario / **9** 断言 = reset 初值 · **clear 优先** · 溢出回绕 · metamorphic 静止性
  （63 对）· metamorphic `Δ == enable`（40 对 · 确定性伪随机使能）。
- 删除 `counter.cpp` / `counter_simple.cpp` / `emit_rtl_counter*.cpp`（发射入口 = TB 自身）。
- 棘轮登记表同步：`.rddf/checks/port-naming-exempt.tsv` 删掉三个已删文件的 **14** 条
  未具名端口豁免 ⇒ 计数锚点 `1377 → 1363`（这两份的**新**端口全部具名 ⇒ 零新增豁免）。

**判据面的两个教学点**：

- **`WAIT` 是电平不是边沿**：`counter_simple` 没有输入可锚，而框架复位末尾那一拍
  已让自由运行计数器走了一拍（入口 `value == 1`）⇒ 绝对判据 MUST 先锚回绕点，
  否则两侧都「红得一致」但红的原因不是判据。
- **周期 256 抓不到步长 2**（128 整除 256）：该性质只能由**绝对判据**承担
  ⇒ 已登记为已知局限（原手写 TB 同局限 ⇒ 未降级）。
- 变异自证：`counter_simple` 卡住 / +2 ⇒ `fails=255`；`counter` 去 clear 优先级 ⇒ 6 ·
  去 enable 门控 ⇒ 4 · 步长 +2 ⇒ 5（含**相对**判据 `step_equals_enable`）。

## 2026-11-21 — 渲染侧窄端口写入 64 位载体 MUST 零扩展（`WIDTHEXPAND` ⇒ TB 编译失败）

**是什么**：`EXPECT_STABLE` / `RECORD` 的渲染把端口值写进 `logic [63:0]` 的 `hold_val` /
历史数组 ⇒ ⇒ **窄端口**（如 1 位）直接赋 ⇒ Verilator `WIDTHEXPAND` ⇒ ⇒ 产品护栏 ④
**禁 `-Wno-fatal`** ⇒ ⇒ 整个 TB **编译失败**（不是 warning 警告，是红）。

**为什么到 2026-11-21 才暴露**：`EXPECT_STABLE` 此前**零单元消费者**
（已迁移产物只在 `.verif` 的封闭集注释里提到它）⇒ ⇒ 渲染路径从未被窄端口走过；
两处单元 harness 又带 `-Wno-fatal` ⇒ ⇒ 结构性失明。

**改了什么**：

- `src/rtl_emit/verif_render.cpp`：新增 `u64_rhs()` —— width < 64 ⇒ `{{N{1'b0}}, port}`；
  width ≥ 64 ⇒ 直接赋。用于 `hold_val` 与历史数组**两处**。
- `tests/test_verif_wait_level.cpp`：新增用例「两端逐条结论相等（窄 / 宽端口 · 稳定 /
  不稳定）」（**手推**期望序列 = `PASS FAIL PASS PASS` / `FAIL ×3` / `PASS ×2`）。
- 两处单元 harness（wait-level · history）**删掉 `-Wno-fatal`** ⇒ 与护栏 ④ 同一纪律。

**判别力**：把 `u64_rhs()` 改回直接 `return info.name` ⇒ 新用例转红（render error:
verilator 编译失败）⇒ 还原复绿。

## 2026-11-21 — `examples/spinalhdl-ported/` 迁移开工：pwm 首个（三角色分离 + `.verif` 单一真相源）

**是什么**：`examples/spinalhdl-ported/` 的 8 个已登记产品面 target 仍走「手写 TB +
`emit_rtl*.cpp` 薄壳」⇒ ⇒ 期望值散落在 C++ / Verilog 两份手写件里 ⇒ ⇒ 两侧可漂移。
本次按 `examples/stream/` 的形态迁移（**三角色分离**）：设计定义 `pwm_top.h` +
激励驱动 `tb_pwm_example.cpp`（验证模式 / `--emit-rtl` 双模式）+ 验证源
`tb_pwm_example.verif`（**唯一语义来源** ⇒ 解释器与渲染 TB 由同一份 IR 派生）。

**改了什么**（`pwm/`）：

- 删除 `pwm.cpp` 与 `emit_rtl.cpp`（发射入口 = TB 自身的 `--emit-rtl`）。
- 根组件端口**具名**（`enable` / `duty_cycle[7:0]` / `pwm_out`）⇒ 产物端口 5 根。
- `.verif` 5 个 scenario / **29** 条断言：段长（相位无关锚定：先 `WAIT low` 再
  `WAIT high`）· enable 支配 · duty=0 恒低 · 2 条 metamorphic（任意连续 256 拍高电平数
  == duty）。
- 期望源登记 `.rddf/checks/examples-rtl-expectations.md#pwm-example`（`VERIF-CHECKS: 29`
  + 5 个 `#### scenario:`）· 清单 `.rddf/checks/examples-rtl-sim-targets.tsv` 行改为
  `target=tb_pwm_example` / `generated=yes` / `interp_checks=min_checks=29`。

**判据面没有降级**：3 条变异实测全红 —— M1（去掉占空比比较）`fails=4` ·
M2（enable 直通）`fails=6` · M3（`<` 改 `<=`）`fails=4`。
⚠️ M3 的教学点：场景 3 初版只有「连续 8 拍恒 0」⇒ **漏网**（8 拍窗口未覆盖
`counter == 0` 那一拍）⇒ ⇒ 已补「整周期 256 拍计数 == 0」⇒ ⇒ M3 现在抓在 `duty_zero#2`。

## 2026-11-21 — `.verif` 原语集扩展：历史/序列判据（`RECORD` + 3 条 `EXPECT_SEQ_*`）

**是什么**：`.verif` 的封闭原语集（ADR-074 D2）只能表达「**当前采样点**的观测」
⇒ ⇒ **表达不了**「对过去若干采样点的关系」的观测 ⇒ ⇒ `examples/spinalhdl-ported/` 的
3 条 **metamorphic 判据**（counter_simple「周期 256」· counter「Δ == enable」·
pwm「256 拍内高电平数 == duty」）在迁往 `.verif` 单一真相源时会被**降级成绝对判据**
⇒ ⇒ **判据面实质收窄**。

⇒ ⇒ 架构裁决（`ADR-076` · 新独立 ADR · **不改** ADR-074 的任何决策）= **扩展原语集 4 条**
⇒ ⇒ 用户 **2026-11-21** 裁决「先扩展 `.verif` 原语集」⇒ ⇒ 本条 = 该裁决的实施。

**改了什么**

- **新原语**（ADR-076 D1）：`RECORD <port>`（把当前采样点的值追加到该端口的历史序列·
  **不**产生断言）· `EXPECT_SEQ_SELF <port> <n> <lag>`（最近 n 项 vs 再往前 lag 项逐项恒等）·
  `EXPECT_SEQ_STEP <portV> <portE> <n>`（V 的相邻差 vs E 的同位项逐项恒等）·
  `EXPECT_SEQ_COUNT <port> <value> <n> <count>`（窗口内等于某值的项数）。
- **扫描期静态良构性**（D4）：参数个数 · 取值域（`n≥1` / `lag≥1` / `count≤n`）·
  **32 位上溢** · 历史深度上限（1024）· **历史充足性**（`EXPECT_SEQ_STEP` **两端口各判**）·
  **端口 width > 64 ⇒ fail-closed**（两端同源于 manifest）⇒ ⇒
  「历史不足 / 深度超限 / 宽端口截断」三类**执行后端分叉**在**扫描期**被消灭。
- **静态计数器生命周期**（D3）：**一份** · **跨 scenario 不清空** · 按展开后程序顺序累计
  ⇒ ⇒ 运行期历史长度恒等于静态计数 ⇒ ⇒ 超限与不足**都不可达**。
- **IR / 扫描 / 解释 / 渲染**四处同批改（`include/rtl_emit/verif.h` · `src/rtl_emit/verif_{scan,run,render}.cpp`）
  ⇒ ⇒ 解释器遇未知 kind ⇒ `default: error`（fail-closed）。
- **判别力装置**：`tests/test_verif_history_primitives.cpp`（**运行期**两后端逐对
  `(check_id, PASS/FAIL)` 比对 + 静态负向 + **5 条变异**自证）。
- **文档**：`docs/usage_guide/04-testbench-guide.md`（原语表 + 已知边界 + 第 5 条纪律）·
  `docs/adr/ADR-076-verif-history-primitives.md` · `.rddf/reviews/ADR-076-…md`。

**行为不变**：既有原语的语义与**渲染文本 MUST NOT 改** ⇒ ⇒ `examples/axi4/` 与
`examples/stream/` 的 checked-in `.sv` TB **逐字节不变**（护栏 ⑥' 新鲜度 ✓）。

**⚠️ 实施期抓到一处「两端一致地错」**：`EXPECT_SEQ_STEP` 的公式初版**差一错位**
（V 侧越界读 `hV[LV]` · E 侧取**晚一拍**的值）⇒ ⇒ 两个后端**一致地错**
⇒ ⇒ 正是「**两端一致不能当作正确性证据**」的活标本 ⇒ ⇒ 由**手推期望**抓出
⇒ ⇒ 已修正（解释器 / 渲染器 / 扫描期充足性三处同批）⇒ ⇒ ADR-076 D5 加了**反向锚点**
（「不是 `hV[LV-n+i+1]`」「不是 `hE[LE-n+i]`」）防复发。

## 2026-11-21 — SoC 顶层删掉零消费的 `timer_irq` 占位端口（台账 id=27 落地）

**是什么**：`examples/axi4/axi_soc_example_top.h` 的根 `__io` 里有一个 `timer_irq` 输入端口
⇒ ⇒ **DUT 从不读它**（全仓 grep：声明 1 命中 · 消费者 0 命中）⇒ ⇒ 它**在顶层端口面里但没有
语义** ⇒ ⇒ 下游会误以为「接上就能收中断」⇒ ⇒ 且 TB 还被迫为它接一个常量
（否则 verilator 严格 flags 下 `%Warning-PINMISSING` 致命）⇒ ⇒ **端口存在**被误当成
**端口有义务**。

⇒ ⇒ 架构裁决（`ADR-074` §7.7 · 台账 **id=27** · `ext_clk` 同型先例 · 用户 **2026-11-20**
追认）= **删除该占位端口** ⇒ ⇒ 本条 = 该裁决的实施。

**改了什么**

- **设计**：`examples/axi4/axi_soc_example_top.h` 删 `ch_in<ch_bool> timer_irq` ⇒ ⇒
  根自有 `__io` **12 → 11**（8 in + 4 out → **7 in + 4 out**）⇒ ⇒ 顶层端口 **14 → 13**。
- **验证面**：`.verif` 删 `SET timer_irq 0` · TB 的 `make_inputs()` 删该输入项（根 `ch_in`
  全集 8 → 7）· `make_stimulus()` 每行删最后一列（14 行）· `kExpectedTopPorts` 14 → 13 ·
  `tb_axi_soc_example.sv` **由 `.verif` 重新渲染**（单一真相源 ⇒ 禁手改生成物）。
- **期望源 / 清单**：`.rddf/checks/soc-rtl-expectations.md`（端口表删行 10 + 重编号 +
  输入常量 + 场景出处 + 盲区段）· `.rddf/checks/examples-rtl-sim-targets.tsv`（SoC 行 note）。
- **残留登记**：台账 **id=27** 与残留登记表**两侧同批**转「已收口」（闭口证据 = 归档 change）。

**行为不变**：删的是**零消费**端口 ⇒ ⇒ 四个场景的期望值**逐字不变**
（`VERIF-CHECKS: 15` / `RESULT: checks=15 fails=0` 不变）⇒ ⇒ 产物形态判据
（module 集 5 · lint · 双形态逐拍等价）全绿。

**⚠️ 不动库层 `AxiLiteUart::irq`**（台账 **id=26** 的裁决 = **不删**：它是 in-force spec
`dual-backend-test-coverage` 强制的行为覆盖载体）⇒ ⇒ 两者语义**不可混用**。

## 2026-11-20 — stream_arbiter 示例进 RTL 产品面（stream 目录 4/4 · 并修掉一处 codegen 宽度缺陷）

**是什么**：`examples/stream/` 的 arbiter demo 此前是「`main()` + 内联激励 + `std::cout`
比对」⇒ ⇒ 没有设计定义、没有 RTL 产物、期望值散在代码里。现在按同型形态产品化：
设计定义 `stream_arbiter_top.h`（16 根具名端口）→ 激励驱动 `tb_stream_arbiter_demo.cpp`
（默认 `.verif` 驱动 / `--emit-rtl` 发射）→ 验证源 `tb_stream_arbiter_demo.verif`
（5 scenario / **38** 断言）→ 生成的独立 TB `tb_stream_arbiter_demo.sv`。

**⚠️ 与前三个示例的本质差异**：arbiter 是**时序**的（内部 `last_grant_reg` 轮转反馈寄存器）
⇒ ⇒ 判据 MUST 用 `TICK` / `WAIT` 推进拍 ⇒ ⇒ 且**相位**（首拍授予谁）取决于实现的状态初值。

**改了什么**

- **新增** `examples/stream/stream_arbiter_top.h`：`chlib::stream_arbiter_round_robin<ch_uint<8>, 4>`
  的具名端口包装（4 路输入流 + 输出流 + `selected[1:0]`）。
- **改名 + 双模式** `stream_arbiter_demo.cpp` → `tb_stream_arbiter_demo.cpp`；默认模式只跑
  `.verif`（`RESULT: checks=38 fails=0`），`--emit-rtl <dir>` 产出 `top.v` + `manifest.json`。
- **清单登记**：`.rddf/checks/examples-rtl-sim-targets.tsv` 新增行（自发行 · `generated=yes` ·
  `interp_checks=38` == `min_checks=38`）⇒ ⇒ `REGISTERED_TARGETS` **14 → 15**；
  落选表删 `stream_arbiter_demo` 行 ⇒ ⇒ 守恒 `27 == 15 ∪ 12`。
- **期望源**：`.rddf/checks/examples-rtl-expectations.md#stream-arbiter-demo`
  （module 集 `{top}` · 顶层端口 **18** = 框架 2 + 根自有 16 · `VERIF-CHECKS: 38` + 5 个 scenario 锚点）。

**🔴 顺带修掉一处 codegen 宽度缺陷（`src/codegen_verilog.cpp`）**

arbiter 是**第一个被发射**的轮转组合子 ⇒ ⇒ 它的 RTL 产物**编译不过**（Verilator
`WIDTHTRUNC` × 5）⇒ ⇒ 根因 = hygiene 模式只把**操作数**宽度写成显式 cast，
**结果宽度没对齐** ⇒ ⇒ `mod` 节点的声明宽（框架按「模字面量 ⇒ 结果宽 = `bit_width(N-1)`」
定宽 = 2 bit）小于运算自然宽（`max(两侧)` = 3 bit）⇒ ⇒ 赋值处**隐式截断** ⇒ ⇒ 告警。

⇒ ⇒ 修法 = **把截断写成显式 cast**（与既有卫生口径同型）⇒ ⇒ **语义逐位不变**
（显式截断 ≡ 隐式截断）⇒ ⇒ 产物从 `assign x = a % 3'h4;` 变成
`assign x = 2'(a % 3'h4);` ⇒ ⇒ Verilator 零告警。

⚠️ **卫生产物刻意不带 blanket `lint_off`**（护栏设计如此 ⇒ 宽度错位 MUST 真的被看见）
⇒ ⇒ 这类缺陷**只能**在产品化过程中暴露 ⇒ ⇒ 也说明「9 个 example 卫生产物零告警」
那条旧结论**只覆盖当时那 9 个**。

**说明**

- `spec_checks = 37`（场景 1–5）；`no_valid_no_grant` 里的 `selected == 0` 属
  impl-contract（= `priority_encoder(0)` 的取值，**非**契约条款）。
- ⚠️ **本产品面【不锁相位】**：capability `chlib-stream-arbitration` 明文
  「MUST NOT 要求某一具体相位」⇒ ⇒ 判据一律写成**效果属性**（每路在有限拍内被服务，
  用 `WAIT` + 紧界表达）⇒ ⇒ 逐拍金标已在 `tests/chlib/test_stream.cpp` 的 `[rotation]`
  判别力用例里 ⇒ ⇒ 产品面**不重复**锁它。
- **判别力自证**：M1 `out_valid` 恒 0 → 3 条红；M2 `selected` 恒 0 → 3 条红；
  M3 `last_grant` 反馈恒 0（= capability 记载的**历史缺陷形态**：轮转从不发生）
  → **9 条红**（含 **5 条 `WAIT` 超时**）⇒ ⇒ 证明「相位无关」的判据**照样**抓得住轮转失效。

## 2026-11-20 — stream_fork 示例进 RTL 产品面（stream 目录第 3 个产品单元）

**是什么**：`examples/stream/` 的 fork demo 此前是「`main()` + 内联激励 + `std::cout`
比对」⇒ ⇒ 没有设计定义、没有 RTL 产物、期望值散在代码里。现在按 mux 的同型形态
产品化：设计定义 `stream_fork_top.h`（12 根具名端口）→ 激励驱动 `tb_stream_fork_demo.cpp`
（默认 `.verif` 驱动 / `--emit-rtl` 发射）→ 验证源 `tb_stream_fork_demo.verif`
（4 scenario / **26** 断言）→ 生成的独立 TB `tb_stream_fork_demo.sv`。

**改了什么**

- **新增** `examples/stream/stream_fork_top.h`：`chlib::stream_fork<ch_uint<8>, 3>` 的
  具名端口包装（输入流 + 3 路输出流）⇒ ⇒ 调用方先 `as_master()` 建字段节点，ready 链用
  `<<=`，消费端用 `<<=` **覆盖**输出 ready 的默认驱动（形态 E · 单阶段）。
- **改名 + 双模式** `stream_fork_demo.cpp` → `tb_stream_fork_demo.cpp`；默认模式只跑
  `.verif`（`RESULT: checks=26 fails=0`），`--emit-rtl <dir>` 产出 `top.v` + `manifest.json`。
- **清单登记**：`.rddf/checks/examples-rtl-sim-targets.tsv` 新增行（自发行 · `generated=yes` ·
  `interp_checks=26` == `min_checks=26`）⇒ ⇒ `REGISTERED_TARGETS` **13 → 14**；
  落选表删 `stream_fork_demo` 行 ⇒ ⇒ 守恒 `27 == 14 ∪ 13`。
- **期望源**：`.rddf/checks/examples-rtl-expectations.md#stream-fork-demo`
  （module 集 `{top}` · 顶层端口 **14** = 框架 2 + 根自有 12 · `VERIF-CHECKS: 26` + 4 个 scenario 锚点）。

**说明**

- `spec_checks = 19`（场景 2–4：广播语义 / ready 的 AND 语义 / valid 只依赖 `in.valid`）；
  场景 1 的「复位后默认态」属 impl-contract（框架复位置 0）。
- ⚠️ **AND 语义 MUST 覆盖两面**（capability 明文要求）：场景 2 判「全部为高 ⇒ 1」，
  场景 3 把**中间那一路**拉低判「任一为低 ⇒ 0」⇒ ⇒ 可区分「OR」与「只看第一路」。
- ⚠️ **只覆盖同步语义**：`synchronous = false` 在建图期**响亮拒绝**（ADR-057 D2）
  ⇒ ⇒ 异步 fork **不在判据面内**（**如实登记**，不假装覆盖）。
- arbiter **本次未做**（独立 change）⇒ ⇒ 仍留在落选表并带归位条件。

## 2026-11-20 — stream_demux 示例进 RTL 产品面（stream 目录第 2 个产品单元）

**是什么**：`examples/stream/` 的 demux demo 此前是「`main()` + 内联激励 + `std::cout`
比对」⇒ ⇒ 没有设计定义、没有 RTL 产物、期望值散在代码里。现在按 mux 的同型形态
产品化：设计定义 `stream_demux_top.h`（16 根具名端口）→ 激励驱动 `tb_stream_demux_demo.cpp`
（默认 `.verif` 驱动 / `--emit-rtl` 发射）→ 验证源 `tb_stream_demux_demo.verif`
（4 scenario / **38** 断言）→ 生成的独立 TB `tb_stream_demux_demo.sv`。

**改了什么**

- **新增** `examples/stream/stream_demux_top.h`：`chlib::stream_demux<ch_uint<8>, 4>` 的
  具名端口包装（输入流 + `select[1:0]` + 4 路输出流）⇒ ⇒ 调用方先 `as_master()` 建字段
  节点，ready 链用 `<<=`，消费端用 `<<=` **覆盖**输出 ready 的默认驱动（形态 E · 单阶段）。
- **改名 + 双模式** `stream_demux_demo.cpp` → `tb_stream_demux_demo.cpp`；默认模式只跑
  `.verif`（`RESULT: checks=38 fails=0`），`--emit-rtl <dir>` 产出 `top.v` + `manifest.json`。
- **清单登记**：`.rddf/checks/examples-rtl-sim-targets.tsv` 新增行（自发行 · `generated=yes` ·
  `interp_checks=38` == `min_checks=38`）⇒ ⇒ `REGISTERED_TARGETS` **12 → 13**；
  落选表删 `stream_demux_demo` 行 ⇒ ⇒ 守恒 `27 == 13 ∪ 14`。
- **期望源**：`.rddf/checks/examples-rtl-expectations.md#stream-demux-demo`
  （module 集 `{top}` · 顶层端口 **18** = 框架 2 + 根自有 16 · `VERIF-CHECKS: 38` + 4 个 scenario 锚点）。

**说明**

- `spec_checks = 32`（场景 2–4：分发语义 / ready 方向与隔离 / valid 只依赖 `in.valid`）；
  场景 1 的「复位后默认态」属 impl-contract（框架复位置 0）。
- ⚠️ **「越界 ⇒ 挡住上游」条在本设计不可达**（`select` 2 bit 且 `N = 4` ⇒ 恒在范围内）
  ⇒ ⇒ **如实登记**在期望源段（不假装覆盖）。
- demux 与 mux 的 **ready 方向相反**（demux = 消费端 ⇒ 上游；mux = 上游侧扇出）
  ⇒ ⇒ 判据面不重叠 ⇒ ⇒ 不是重复覆盖。
- arbiter / fork **本次未做**（各自独立 change）⇒ ⇒ 仍留在落选表并带归位条件。

## 2026-11-20 — stream_mux 示例进 RTL 产品面（stream 目录的首个产品单元）

**是什么**：`examples/stream/` 的 mux demo 此前是「`main()` + 内联激励 + `std::cout`
比对」⇒ ⇒ 没有设计定义、没有 RTL 产物、期望值散在代码里。现在按 axi4 的同型形态
产品化：设计定义 `stream_mux_top.h`（16 根具名端口）→ 激励驱动 `tb_stream_mux_demo.cpp`
（默认 `.verif` 驱动 / `--emit-rtl` 发射）→ 验证源 `tb_stream_mux_demo.verif`
（4 scenario / **24** 断言）→ 生成的独立 TB `tb_stream_mux_demo.sv`。

**改了什么**

- **新增** `examples/stream/stream_mux_top.h`：`chlib::stream_mux<4, ch_uint<8>>` 的
  具名端口包装（4 路 × {payload, valid, ready} + `select[1:0]` + 输出流）⇒ ⇒
  调用方先 `as_master()` 建字段节点，ready 链用 `<<=`（capability 契约）。
- **改名 + 双模式** `stream_mux_demo.cpp` → `tb_stream_mux_demo.cpp`；默认模式只跑
  `.verif`（`RESULT: checks=24 fails=0`），`--emit-rtl <dir>` 产出 `top.v` + `manifest.json`。
- **清单登记**：`.rddf/checks/examples-rtl-sim-targets.tsv` 新增行（自发行 · `generated=yes` ·
  `interp_checks=24` == `min_checks=24`）⇒ ⇒ `REGISTERED_TARGETS` **11 → 12**；
  落选表删 `stream_mux_demo` 行 ⇒ ⇒ 守恒 `27 == 12 ∪ 15`。
- **期望源**：`.rddf/checks/examples-rtl-expectations.md#stream-mux-demo`
  （module 集 `{top}` · 顶层端口 **18** = 框架 2 + 根自有 16 · `VERIF-CHECKS: 24` + 4 个 scenario 锚点）。

**说明**

- `spec_checks = 18`（场景 2–4：选择语义 / ready 扇出 / valid 不外泄）；场景 1 的
  「复位后默认态」属 impl-contract（框架复位置 0）。
- demux / arbiter / fork **本次未做**（用户选定 mux 试点）⇒ ⇒ 仍留在落选表并带归位条件。

## 2026-11-20 — SoC 迁 `.verif`（R13 闭口 · 双载体消灭）

**是什么**：`tb_axi_soc_example` 的验证语义此前有**两个物理载体** —— C++ 侧 2 条（写 `0xAB`）
+ **手写** `.sv` 14 条（写 `0xA5`）⇒ ⇒ 连期望值都不同，任何一侧改了另一侧不会红。
现在收敛为**一份** `.verif`（4 scenario / **15** 条断言）⇒ ⇒ 解释器侧与生成的 Verilog TB
由同一份源驱动。

**改了什么**

- **新增** `examples/axi4/tb_axi_soc_example.verif`：帧起点用 `WAIT uart_tx low 240`
  （ADR-074 §7.3 D3′ 受裁用法 —— 入口电平**未成立** ⇒ 等跃迁沿）⇒ ⇒ 起点锚定后各位中点
  = **字面量偏移**（bit 周期 16 拍）⇒ ⇒ **不需要**数组 / 变长偏移（那正是 ADR-074 §7.4
  选项 E 被否决的机制）。
- **`tb_axi_soc_example.cpp`**：默认模式改调库层 `run_verif_file`（Lite 之后的**第二个**
  消费者 ⇒ 验证「同一份实现」不是口号）· `--emit-rtl` / `--check-products` 路径不动。
- **`tb_axi_soc_example.sv`**：由验证源**重新生成**（替换手写版）⇒ ⇒ ⑥' 逐字节新鲜度 /
  ⑥‴ 无 TODO / ⑧'' 无 `unnamed` 字面量 **首次对 SoC 有可判对象**。
- **tsv SoC 行原子翻转**：`generated no→yes` · `interp_checks 2→15` · `min_checks 14→15`
  ⇒ ⇒ `verify_verif_migration_state.sh --require-closed`（R13 归档门）**PASS**。
- **期望源** `.rddf/checks/soc-rtl-expectations.md` 增 `VERIF-CHECKS: 15`（**人写**）+
  4 个 `#### scenario:` 锚点（与验证源双向 1:1）。

**判别力自证**（手推期望值 · 非抄输出）

| 变异 | 结果 |
|---|---|
| 数据位 bit1 期望 `1→0` | `uart_tx_frame_8n1#3` 转红（id 映射正确） |
| `WAIT` 的 `max=0` | `#0` 转红（证明它**至少推进 1 拍**、不是 no-op） |
| `WAIT` **前**插 `TICK 8` | 4 条数据位判据转红（证明**锚点**决定后续偏移，不是碰巧对上） |

⚠️ 如实登记：`WAIT` 的 `max` 改 **1** **不**转红 —— 帧起点在写握手后 **1 拍内**就出现
（matrix m0→s1 是**组合**路由，期望源已登记）⇒ 该写法**不**作为判据。

**断言数变化**：C++ 侧 2 → **15** · TB 侧 14 → **15** ⇒ ⇒ 两侧相等（⑨ 等式）。
旧 C++ 的 `done` 断言**移除**：`done` 是**粘滞**信号（首笔后恒 1 ⇒ 上升沿不可判，期望源已登记）
⇒ 值正确已蕴含事务完成。逐条映射表见 change 的 `tasks.md`。

**遗留（交 architect）**：蓝图 `docs/architecture/2026-11-17-rtl-verification-single-source.md`
的 **R13 行**与 §「手写过渡态」段仍写「未闭」⇒ ⇒ 该文件属 architect 写集，本次未改。

## 2026-11-20 — `.verif` 的 `WAIT` 增补电平形参（ADR-074 §7.2 D2′）

**是什么**：`WAIT` 从「只等**非零**」扩展为 `WAIT <port> [<high|low>] <max>` ⇒ ⇒ 可表达
「等目标电平的**跃迁沿**」（帧起点等待）⇒ ⇒ 为 SoC 迁 `.verif` 铺路（蓝图 §7 R13 的闭口前提）。

**改了什么**

- **三处同步**（缺一即两端各理解一次 ⇒ 静默差 1 拍）：`verif.h` 加 `WaitLevel`（**不复用**
  `Reset` 的 0/1 电平 —— 默认 0 会被读成 `low` ⇒ 语义翻转）· 扫描器 2/3 实参 + `level` 关键字
  校验（数字 / `HIGH` ⇒ 非零退出且**点名 `level`**）· 解释器与渲染器**逐字同语义**。
- **`high` ≡ 非零 ≡ 缺省**（ADR-074 §7.2 的 2026-11-20 dated 订正）⇒ **不是**「N 位全 1」
  （二者仅 N=1 时等价）⇒ 判定是**零值测试** ⇒ 不需要端口位宽。
- **向后兼容**：缺省写法语义逐字不变 ⇒ Lite 的 checked-in `.sv` **逐字节不变**
  （`cmp` + sha256 双证）。
- **运行期同结论**判据（`tests/test_verif_wait_level.cpp`）：同一份 `.verif` 在 IR 解释器与
  **真 verilator 渲染 TB** 各跑一次 ⇒ 逐条 `(check_id, PASS|FAIL)` 比对 + 6 条时序构例
  （含「恰在 max 拍命中 / max−1 必红」的变异自证）。⚠️ 这是对既有「静态 `check_id` 集合比对」
  的补强 —— 后者对**时序敏感**原语**结构性失明**。

**顺带登记（**不修**）**：实施中发现两条**前置序列**差异（非 `WAIT` 引入）——
① 渲染式 TB 的复位脉冲末尾多一个时钟沿（解释器无）② `RESET` 原语的去断言与最后一个
`@(posedge)` 同拍（与 DUT 的 `always_ff` 竞态）⇒ 两者都会让「依赖复位后绝对拍数」的场景
两端差 1 拍 ⇒ 修哪一侧属**语义决策** ⇒ 交 architect（改渲染器文本会破「Lite 产物逐字节不变」）。

**文档**：`docs/usage_guide/04-testbench-guide.md` 的 `WAIT` 行 + 新增「`WAIT` 的已知边界」
（非零语义 · X 态两端不对称 · >64 位端口只覆盖低 64 位 · `max=0` 恒 FAIL）。

## 2026-11-20 — phase3a 进 RTL 产品面（端口具名 + `--emit-rtl` + 冻结手推期望）

**是什么**：`examples/axi4/phase3a`（4×4 Interconnect + AXI-to-Lite Converter + AXI4-Lite
Slave）从「只有 C++ 侧验证」变成**登记在册的 RTL 产品面** ⇒ ⇒ 它的 **Verilog 产物首次被
独立验证**（此前只有解释器路径的 2 条断言）。

**改了什么**

- **端口具名**（ADR-075 E1 · 硬前置）：`phase3a_top.h` 的 7 个顶层端口全部具名 ⇒ ⇒ 产物端口名
  = `top_<C++ 成员名>` ⇒ ⇒ 独立 TB 能**按名连线**（未具名 ⇒ `top_unnamed_input_N` ⇒ 不可能）。
  连带：豁免表删 7 行 ⇒ 棘轮 `EXPECTED_EXEMPT_PORTS` **1384 → 1377**。
- **`--emit-rtl` 模式**（照 Lite / SoC 同型 ⇒ 复用库层 `strip_mode_flags` / `require_out_dir` /
  `run_emit_cli`）⇒ ⇒ 默认模式行为**逐字不变**。
- **可发射性前置**（ADR-073 D2 的同型）：interconnect 的后代 `ch_in`（m1–m3 各 14 根 +
  s1–s3 各 11 根 = **75 根**）此前**悬空** ⇒ ⇒ 发射 fail-closed（实测 75 条
  `dangling_input` 诊断）⇒ ⇒ 补 tie-off 到常量 0（**与「未接线读出 0」行为等价** ⇒ C++ 侧
  2 条断言仍绿 ⇒ 可复算）；另补 `m0_wid`（**此前漏接**，同属悬空）。
- **独立 TB**（**手写** · `examples/axi4/tb_phase3a_example.sv`）：9 根连线（框架 2 + 根自有 7）
  + **6 条断言** ⇒ `RESULT: checks=6 fails=0`。
- **期望源**（`.rddf/checks/examples-rtl-expectations.md#phase3a-example` · **手推**）：
  module 集 = **{top}**（1 个）· 顶层端口表 = **9** 行 · 6 条断言的逐条推导 · 变异自证登记。
- **清单**：新增 `tb_phase3a_example` 行 ⇒ `REGISTERED_TARGETS` **10 → 11**；**落选表删该行**
  （原理由「阶段汇总回归 · 非独立产品单元」已被本 change 取代 ⇒ 理由留痕在 proposal）⇒ ⇒
  守恒式 `27 == 11 ∪ 16`（两处陈旧值 `28 == 10 ∪ 18` 同批订正）。

**用户可见变更**

| 项 | 前 | 后 |
|---|---|---|
| `phase3a` 的 RTL 产物 | **不可发射**（75 条 `dangling_input` ⇒ exit 1） | **可发射**（exit 0 · 1 module · 9 端口） |
| 产物端口名 | `top_unnamed_input_N` 形态 | `top_start` / `top_addr` / `top_rdata` / … （**具名**） |
| `tb_phase3a_example --emit-rtl --out <dir>` | 不支持 | **支持**（与 Lite / SoC 同型） |
| 独立 TB | 无 | `tb_phase3a_example.sv`（6 条断言 · `checks=6 fails=0`） |
| 端口命名棘轮 | 1384 | **1377**（7 根具名 ⇒ 债减少） |

**手推期望的两处订正（实测暴露 · 已如实登记在期望源）**

1. 初稿把断言 ⑤ 写成「`rst_n` 拉低 ⇒ `done == 0`」⇒ ⇒ **错** —— `done_reg` 的复位源是**框架**
   `default_reset`（`ch_reg` 共享 default_reset），**不是**根 `rst_n`。
2. 二次订正写成「`rst_n` 拉低 ⇒ 再读同址 ⇒ `rdata == 0`」⇒ ⇒ **也错** —— 实测读回**仍是 0xAB**
   ⇒ ⇒ 根因 = 拉低 `rst_n` 后 **master 的 FSM 仍在等 R 响应**（不受 `rst_n` 影响）⇒ ⇒ 而 slave
   已被复位 ⇒ ⇒ **响应永不到来** ⇒ ⇒ 读事务**根本不完成** ⇒ ⇒ 「读回 0」**不可达** ⇒ ⇒ 已订正为
   断言 ⑥「读事务**不完成** ⇒ `done` 仍 == 0」（可观测且有判别力）。

**变异自证（打在临时产物上 ⇒ 仓内产物零改动）**：M1（`rdata` 恒 0）⇒ **断言 ④ 转红** ·
M2（`done` 恒 0）⇒ **断言 ②③ 同时转红** · 还原复跑 `checks=6 fails=0` ✅

## 2026-11-20 — C++ 侧断言纳入判据守护 + `phase3a` 拆三角色（`axi4-convergence-tail`）

**问题一（判据面）**：`tb_axi_soc_example` 的 **C++ 侧 2 条断言无任何守护** —— ⑥ 读的是
`tb` 列指向的 `.sv`（checks=14），⑨ 只作用于 note 含 `interp-entry` 的行（SoC 行没有）
⇒ ⇒ 实测把 C++ 侧换成输出 `RESULT: checks=0 fails=0` 的 stub ⇒ **exit 0 且护栏无反应**。
蓝图 §7 R13 允许「C++ 侧条数 ≠ `.sv` 侧」是过渡态的必然，但「条数无人守护」不是。

**问题二（结构面）**：`phase3a_complete.cpp`（463 行）是该目录最后一个「设计定义 + `main`
一体」的 example，且结论是**散文**（「Phase 3A AXI-Lite 链路仿真通过」）而非协议行
⇒ ⇒ 护栏无法对账条数 ⇒ ⇒ 与已退役的 `axi4_full_example` 是同一族缺陷（只打印不判定）。

**改了什么**

- **清单新增 `interp_checks` 列**（13 → **14 列** · `.rddf/checks/examples-rtl-sim-targets.tsv`）：
  C++ 侧入口的**等式值**；自发行（`emitter == target`）MUST 登记且 > 0，其余写 `-` 哨兵。
  值：Lite = **113** · SoC = **2**（≠ `.sv` 侧的 14 ⇒ 两侧语义不同，MUST 各自登记）。
- **⑨ 作用域从 note 的自由文本标记迁到列**：`interp-entry` 约定**退役**（自由文本承载
  判据 = 脆弱）；等式改为 `checks == interp_checks`（**不是** `min_checks`）。
- **新增反向判据 ⑨'**：`emitter == target` ⇒ MUST 有 `interp_checks` 且 > 0；非自发行
  写了数字 ⇒ 也红。⇒ ⇒ 未来任何自发射产品单元**自动**纳入守护（不依赖谁记得改护栏）。
- **`phase3a_complete.cpp` 拆三角色**：`phase3a_top.h`（设计定义 · **无 `main`**）+
  `tb_phase3a_example.cpp`（`main` + **2 条断言** + `RESULT: checks=2 fails=0`）·
  原文件删除 · target 改名 `phase3a_complete` → `tb_phase3a_example`。
- 顺带删掉 `phase3a` 输出里的**假陈述**「Verilog generation ready」（本 example 从不产出
  RTL 产物 —— 无 emitter target · 无清单登记行）。

**用户可见变更**

| 项 | 前 | 后 |
|---|---|---|
| `examples/axi4/phase3a_complete.cpp` | 存在（463 行 · 设计 + main 一体） | 拆为 `phase3a_top.h` + `tb_phase3a_example.cpp` |
| example 二进制名 | `phase3a_complete` | `tb_phase3a_example` |
| CTest 条目 `spinalhdl_axi4_phase3a` | 存在 | **存在（名字不变 ⇒ 非缩面）** |
| `phase3a` 的结论输出 | 散文「…链路仿真通过」 | `RESULT: checks=2 fails=0`（协议行） |
| `phase3a --bogus` | exit 0 | **exit 2**（默认模式不接受参数） |
| SoC 的 C++ 侧断言（2 条） | **无守护**（全删也绿） | 由 ⑨ 按 `interp_checks=2` 对账 |

**判据面自证**（`--self-test` 19 → **21 条**投毒）：新增 ⑨'（自发行缺登记 ⇒ 红）与
⑨ 对 SoC 行的等式（登记值改 ≠ 2 ⇒ 红）各一条投毒，**各自转红**；2 条必绿用例仍绿。

锚点：`CTEST_TOTAL` / non-perf / `tests/test_*.cpp` / `EXAMPLES_TEST_SOURCES` /
`EXPECTED_EXEMPT_PORTS`（1384 · 豁免表 7 行仅路径改名）**全部不变**。

## 2026-11-19 — 发射入口的模式标记与 `--out` 校验下沉库层（修 Lite 侧 fail-open）

**问题**：`examples/axi4/` 的两个 tb（`tb_axi4_lite_example` · `tb_axi_soc_example`）**各写一份**
「剥离模式标记 + 校验 `--out` + 调 `run_emit_cli`」的逻辑 ⇒ ⇒ 两份拷贝必然漂移 —— 实测：
SoC 侧 2026-11-18 查实并修了「`--out --emit-hygiene` 会把 flag 当目录名」，**Lite 侧漏修**
⇒ ⇒ `tb_axi4_lite_example --emit-rtl --out --emit-hygiene` **exit 0 且静默建出名为
`--emit-hygiene` 的目录**（fail-open）。

**改了什么**

- **新增公开 API**（`include/rtl_emit/cli.h` + `src/rtl_emit/cli.cpp`）：
  - `rtl_emit::strip_mode_flags(args, flags, hit)` —— 位置无关地剥离模式标记，
    其余 argv **原序保留**
  - `rtl_emit::require_out_dir(args, out_dir, error)` —— 取 `--out` 并**校验形态**
    （必须出现 / 必须紧跟取值 / 取值不得为空、不得以 `-` 开头）⇒ 失败 ⇒ 调用方退出码 **2**
- 两个 tb 改用这两个共用实现 ⇒ 重复代码消除 ⇒ **Lite 侧的 fail-open 同时修复**
- `tb_axi_soc_example` 的 `make_inputs` **补齐根的全部 8 个 `ch_in`**（原缺 `uart_rx` ·
  `timer_irq`）⇒ 「双形态逐拍等价」的输入面不再缺项；`make_stimulus` 同步补 2 列
- `phase3a_complete.cpp`：删掉**假动作**输出（打印「Generating Verilog…」但 `toVerilog`
  早已被注释 ⇒ 实际什么都没生成 ⇒ 会向用户谎报）
- `examples/axi4/AGENTS.md`：PATTERNS 首句订正为三角色分离（原句对无 `main` 的
  `*_top.h` 不成立）

**用户可见变更**

| 项 | 前 | 后 |
|---|---|---|
| `tb_axi4_lite_example --emit-rtl --out --emit-hygiene` | **exit 0** + 建出 `--emit-hygiene/` | **exit 2** + 零落盘 |
| `tb_axi_soc_example --check-products --out --emit-hygiene` | exit 2 | exit 2（不变） |
| Lite 的 RTL 产物 | `top.v` / `manifest.json` | **逐字节相同**（sha256 `20e0f88e…` / `cf7b40f6…`） |
| SoC 的 `CHECK 1..4`（产品级自检） | PASS | PASS（输入面补齐后仍 PASS） |

**新增测试**：`tests/test_emit_cli_modes.cpp`（9 用例 / 22 断言）—— 把「`--out` 的取值不能是
另一个 flag」钉成必红判据。锚点回填：`CTEST_TOTAL` 269 → **270** · non-perf 258 → **259** ·
`tests/test_*.cpp` 159 → **160**。

## 2026-11-18 — `axi4_full_example` 退役（显式缩面 · `example-file-boundary-2026-11` AC27）

**为什么**：它与 `tests/test_axi4_full_burst.cpp` 是**同一行为的两个载体**（一个是可运行的
example 程序，一个是 dual-backend 测试）⇒ ⇒ 保留 example 只是多养一个入口。

**删了什么**（一次删干净，避免半截状态）：`examples/axi4/axi4_full_example.cpp` 退役；
连带 target · CTest 条目 `spinalhdl_axi4_full` · `CH_TRACKED_EXAMPLE_TARGETS`（**28 → 27**）·
`install(TARGETS)` 该项；`.rddf/checks/examples-rtl-sim-exclusions.tsv` 的该行；
`.rddf/checks/port-naming-exempt.tsv` 的 **31 行**（`EXPECTED_EXEMPT_PORTS` **1415 → 1384**）。

**这是显式登记的缩面**（不是静默消失）。

**一行摘要**：`examples/axi4/axi4_full_example.cpp` 退役（`example-file-boundary-2026-11` AC27）⇒ 行为覆盖迁至 `tests/test_axi4_full_burst.cpp`（dual-backend · 仍绿 · 实测 15.26 s）。

## 2026-11-18 — e2e 用例名随 DUT 改名（`example-file-boundary-2026-11` B1 · AC5）

`tests/test_axi_lite_verilator_e2e.cpp` 的 DUT 由 example 专属的 `AxiLiteTop` 换成库组件
`AxiLiteSlave<32, 32, 4>` ⇒ ⇒ 用例名 MUST 同步 —— 否则名字里留着一个**已退役的类**，
后人按名检索会指向不存在的 DUT。

| 项 | 前 | 后 |
|---|---|---|
| TEST_CASE 名 | `AXI4-Lite VerilatorBackend E2E AxiLiteTopPortAccessSnapshot` | `AXI4-Lite VerilatorBackend E2E AxiLiteSlavePortAccessSnapshot` |

断言数 14 → 14（零变化）· 无 SECTION 增删 · 路径不变 · 该用例仍绿
（`ctest -R test_axi_lite_verilator_e2e` ⇒ Passed）。

## 2026-11-18 — 产物级自检的规则下沉到库层（`ch::rtl_emit` · F2）

**问题**：SoC 的产品级自检（4 项判据 + 编排）此前住在 example 里 ⇒ ⇒ 判定逻辑是
**产品无关**的（module 集相等 / 端口面 / lint 退出码 / 双形态逐拍等价）⇒ ⇒ 想给第二个
产品复用就只能**复制一份**（那正是本 change 立项要消的「同一语义多个物理载体」）。

**改了什么**

- **新增公开 API**（`include/rtl_emit/product_check.h` + `src/rtl_emit/product_check.cpp`）：
  - `product_modules(verilog_path)` —— 产物里的 module 名集合
  - `tamper_hier(...)` —— 变异自证（把某条被观测信号的顶层连接取反 ⇒ 产出篡改副本）
  - `ProductCheckSpec` / `ProductCheckHooks` / `check_products(...)` —— 4 项判据 + **编排**
    （顺序 / `failures` 累加 / `eq/` 产出 / 结论行 / 退出码 0-1 全在库层）
- **值留在 example**：期望 module 集 · 期望顶层端口数 · 激励面 · 观测面 · 变异目标 ·
  `--top-module` 名 · 最小变化观测量阈值 ⇒ ⇒ 库层**不内置**字面根名 / 阈值
- **owner 基准由建出来的根组件派生**（`Component::name()`）⇒ ⇒ 根名可配，不再依赖
  「三处字面量恰好一致」；两份设计头新增 `kSocRootName` / `kLiteRootName` 作**单一真相源**
- `examples/axi4/tb_axi_soc_example.cpp` 543 → **388 行**（规则移出；只剩值 + 三模式 main）

**顺带**（同一批自查修掉的 fail-open · 上游已单独提交）

| 缺陷 | 前 | 后 |
|---|---|---|
| `--check-products` 的 lint 发现 | CWD 相对路径 ⇒ 从 `build/` 跑静默 `SKIP` | `CPPHDL_SOURCE_DIR` 搜索根 + **SKIP 升格 FAIL** |
| lint 执行 | `std::system` 拼串（空格路径断裂 + 注入面） | `fork` + `execl`（argv 式） |
| `--out` 取值 | `--out --emit-hygiene` 把 flag 当目录名 | 取值以 `-` 开头 ⇒ exit 2 |

**用户可见变更 / 新增公开面**

| 项 | 说明 |
|---|---|
| 新公开头 | `include/rtl_emit/product_check.h`（登记于 `.rddf/checks/example-only-headers.tsv` 豁免通道） |
| 新库 TU | `src/rtl_emit/product_check.cpp` |
| `check_products` 的退出码 | **只 0/1**（用法错误按失败计 ⇒ fail-closed）⇒ ⇒ 与搬移前**一致** |
| 产物 | **逐字节不变**（`top.v` / `manifest.json` / `eq/{flat,hier}/top.v` 四件 sha256 相同 ⇒ `.rddf/checks/product-check-equivalence-2026-11-18.md`） |

## 2026-11-18 — AXI4-SoC 示例去 main + 产品自检内联（`example-file-boundary-2026-11` B6）

**问题**：SoC 侧有**两个**可执行入口（`axi_soc_example` 的激励 + `emit_rtl_soc` 的发射/自检），
而设计定义（`AxiSocTop` + `AxiLiteTestMaster`）早已独立在 `axi_soc_example_top.h` ⇒ ⇒ 文件名里
的 `axi_soc_example` 名不副实（它只剩 `main`），且 `toVerilog("axi_soc_example.v")` 把产物写进 CWD。

**改了什么**

- `axi_soc_example.cpp` → **`tb_axi_soc_example.cpp`**（与 `tb_axi4_lite_example.cpp` 对称）
- **三模式**：默认（激励 + `RESULT: checks=2 fails=0`）· `--emit-rtl <dir>`（恒 `--hierarchical`）·
  `--check-products`（= 发射 + 4 项自检）
- **删除** `examples/axi4/emit_rtl_soc.cpp` + target `emit_rtl_axi_soc`；其 checker 内联进 tb
  （用户裁决：值侧 MUST 留在 example ⇒ 不新设中间头）
- 删 `toVerilog("axi_soc_example.v")` ⇒ **零 CWD 落盘**
- 清单 tsv 的 SoC 行 → `tb_axi_soc_example` + `emitter_args=--emit-rtl`（④″ 自检改指同一二进制）
- CMake target 改名（**CTest 条目名 `spinalhdl_axi4_soc` 不变**）· tracked · install ·
  `input-port-required-registry.md` · 两份 `AGENTS.md`

**顺带修掉三个 fail-open 缺陷**（自查发现，均在同一 checker 里）

| 缺陷 | 前 | 后 |
|---|---|---|
| `find_verilator` 用 CWD 相对路径 | 从 `build/` 跑 ⇒ CHECK 3 静默 `SKIP`（lint **从未**被验） | 改用 `CPPHDL_SOURCE_DIR` 搜索根；**SKIP 升格为 FAIL** |
| `std::system` 拼串跑 lint | 路径含空格 ⇒ 静默 `SKIP`；且**有 shell 注入面** | 改 `fork` + `execl`（argv 式，参数与注入面同时消除） |
| `--out` 取下一个 argv | `--out --emit-hygiene` ⇒ 把 `--emit-hygiene` 当目录名 | 取值以 `-` 开头 ⇒ **exit 2** |

**用户可见变更**

| 项 | 前 | 后 |
|---|---|---|
| SoC 的 RTL 发射 | `build/examples/axi4/emit_rtl_axi_soc --hierarchical --out <dir>` | `build/examples/axi4/tb_axi_soc_example --emit-rtl --out <dir>` |
| SoC 的产品级自检 | `emit_rtl_axi_soc ... --check-products` | `tb_axi_soc_example --check-products --out <dir>` |
| SoC 激励 | `build/examples/axi4/axi_soc_example`（无结论行） | `build/examples/axi4/tb_axi_soc_example`（`RESULT: checks=2 fails=0`） |
| 产物 | — | 形态与 module 集**逐字不变**（5 module · 顶层 14 端口） |

## 2026-11-18 — RTL 发射入口并入 example（`--emit-rtl` 模式 · `emit-cli-into-example`）

**问题**：AXI4-Lite 的 RTL 发射入口是**独立可执行文件** `emit_rtl_axi4_lite`（32 行薄壳：注册
`AxiLiteTop` + 调库层 `run_emit_cli`）⇒ ⇒ 与 `tb_axi4_lite_example` **重复同一个 factory**
⇒ ⇒ 同一设计有两个 main、两份根组件声明。

**改了什么**

- **`tb_axi4_lite_example` 新增 `--emit-rtl` 模式**：位置无关剥离该标记 ⇒ 其余 argv 透传库层
  `run_emit_cli`；默认模式**仍是验证模式**（`.verif` 驱动）
- **删除** `examples/axi4/emit_rtl.cpp` + target `emit_rtl_axi4_lite`
- **fail-closed 两条**：默认模式收到任何未知参数 ⇒ **exit 2**；`--emit-rtl` 缺 `--out` ⇒ **exit 2**
  （**不回落**库层默认 `rtl_out/` ⇒ 不写 CWD）
- 清单 `.rddf/checks/examples-rtl-sim-targets.tsv` **增 `emitter_args` 列**（12 → 13 列；无参写 `-` 哨兵）
  ⇒ 该行 `emitter` → `tb_axi4_lite_example`、`emitter_args` → `--emit-rtl`
- 护栏 `verify_examples_rtl_sim.sh`：按**列名**取 `emitter_args`（③ 发射 / ⑥' 重新生成两处）；
  新增**字段数守恒**具名 fail（空单元 ⇒ 提示写 `-`）；`--self-test` 增至 **17 条投毒**
  （新增「`emitter_args` 置 `-` ⇒ ③ 必红」）+ **1 条必绿用例**（中间插列 ⇒ 按名字取列 ⇒ 仍绿）

**用户可见变更**

| 项 | 前 | 后 |
|---|---|---|
| AXI4-Lite 的 RTL 发射 | `build/examples/axi4/emit_rtl_axi4_lite --out <dir>` | `build/examples/axi4/tb_axi4_lite_example --emit-rtl --out <dir>` |
| 产物 | — | **逐字节相同**（`top.v` · `manifest.json` · TB 三者的 sha256 对照通过） |

## 2026-11-18 — AXI4-Lite 示例改由 `.verif` 驱动（C++ 侧）

**问题**：`.verif` 已经是**唯一语义来源**，但接着它的只有**渲染式 TB**；C++ 侧
（`examples/axi4/axi4_lite_example.cpp`）仍是**手写激励 + 只打印不判定**的检查器
（`Axi4TimingChecker` 的 5 个 `check_*` 只 `std::cout`，**不影响退出码**）⇒ ⇒
「同一语义两个载体」在 C++ 侧仍然存在，且 `VcdRecorder` 喂的是**硬编码常量**
（不是真实波形）⇒ ⇒ 产物**误导**。

**改了什么**

- **`examples/axi4/axi4_lite_example.cpp` → `tb_axi4_lite_example.cpp`**（CMake target 同步；
  **CTest 条目名 `spinalhdl_axi4_lite` 不变**）⇒ ⇒ 219 行 → **88 行**，**零**激励/断言/期望值
- `main()` 改为 **`parse_verif` → `build_rtl_manifest` → `run_verif`** ⇒ ⇒ C++ 侧与渲染式 TB
  由**同一份 IR** 驱动 ⇒ ⇒ 断言不可能漂移
- 验证源路径 = **编译期绝对路径**（`CPPHDL_SOURCE_DIR`）⇒ ⇒ 与 CWD 无关
  （仓根 / `build/` / `build/tests/` / 任意空目录 ⇒ 均 exit 0）
- **fail-closed**：验证源打不开 / 解析失败 / manifest 有诊断 / 执行失败 ⇒ **非零退出**且
  **不打印** `RESULT:` 行；失败明细（`CHECK <id> FAIL`）进 stderr
- **自洽退出码**：仅当 `res.ok && res.checks == verif_check_count(prog) && res.fails == 0` 才 `return 0`
- **删除** `VcdRecorder`（喂常量的假波形）· `Axi4TimingChecker`（只打印）· 手写激励 ·
  `toVerilog("axi4_lite_example.v")`（在 CWD 落游离产物）

**用户可见变更**

| 项 | 前 | 后 |
|---|---|---|
| 二进制名 | `axi4_lite_example` | **`tb_axi4_lite_example`**（CTest 名不变） |
| 产物 | `axi4_lite_waveform.vcd`（**手喂常量 · 非忠实波形**）+ `axi4_lite_example.v`（CWD 落盘） | **零落盘**（波形改由渲染式 TB 的 `VcdRecorder`/TB 生成；Verilog 由 `emit_rtl_axi4_lite` 发射） |
| 结论行 | 无（只打印散文） | `RESULT: checks=113 fails=0`（十进制 · 单行 · 无 ANSI） |
| 断言可判定性 | 5 个检查**只打印** ⇒ 不影响退出码 | **113 条**全部参与退出码 |

**护栏**：`scripts/verify_examples_rtl_sim.sh` 新增 **⑨**（C++ 侧条数 == 清单 `min_checks` ·
按 note 列 `interp-entry` 约定取作用域 · 找不到二进制 ⇒ fail-closed）+ `source` 列路径存在性判据；
`--self-test` 增至 **16 条投毒**（新增「解释器条数不等」与「source 路径不存在」两条，各自必红）。

## 2026-11-17 — **RTL 验证的单一真相源**（`.verif` → IR → 两个执行后端 · AXI4 示例改造）

**问题**：examples 的 RTL 验证有**三组重复载体** —— ① 期望值（`.rddf/checks/*.md` 的散文 +
TB 里的字面量 + C++ 侧的断言各写一遍）② 端口身份（TB 里**手写**端口映射表，靠「按编号反推」
才能连对 —— 实测踩过「awaddr/wdata 互换 ⇒ 15 条判据误红」）③ 发射实现（`emit_rtl_soc.cpp`
自解析命令行 + 自发射，**483 行**里约 380 行重复库层已有能力）⇒ ⇒ 需求「希望项目代码不要
过于碎片化」直接落在这三组上。

**改了什么**

- **新增「验证源」`.verif`**（`include/rtl_emit/verif.h` + `src/rtl_emit/verif_{scan,run,render}.cpp`）：
  扫描器在**生成期**把表达式全部求值成字面量（`REPEAT` 在扫描期展开、`_i` 在扫描期绑定）
  ⇒ ⇒ **IR 里没有表达式** ⇒ ⇒ 两个执行后端**不需要各自解释表达式** ⇒ ⇒ **语义真的只有一份**
  （① IR 解释器驱动 `Simulator`；② Verilog 渲染器生成 `.sv` TB）
  ⚠️ 时序锚点：驱动在「沿后采样窗」内（不消耗拍），观测在「最近一次结算之后」
  ⇒ ⇒ Verilog 侧统一 `@(posedge clk); #1;`（**禁 `#0`**）
  ⇒ ⇒ `SET → EXPECT` **MUST** 先 `SETTLE`（扫描器**静态**强制 ⇒ 不靠人记得写）
  ⇒ ⇒ 集合外构造 / 文法外 token / 嵌套 `REPEAT` 一律 **fail-closed**
- `src/rtl_emit/tb_stub.cpp`：拆出 `write_tb_prelude` / `write_tb_reset_pulse` /
  `write_tb_epilogue` ⇒ ⇒ **骨架**与**渲染式 TB** 共用同一份端口连线/时钟/复位实现
  （防两份副本漂移）
- `src/rtl_emit/cli.cpp`：`--emit-tb-verif <path.verif>` / `--tb-verif-out <path>`，
  并打印机器可读的 `VERIF-CHECKS: <N>`（供护栏做三方等式）
- `include/simulator.h` + `src/simulator.cpp`：新增 `set_value_by_node_id()` /
  `get_value_by_node_id()`（**未命中返回 `false`/`nullopt`，绝不静默读 0**）
- **顶层组件上提**（消「双权威」）：`AxiLiteTop` → `include/axi4/axi4_lite_example_top.h`，
  `AxiLiteTestMaster` / `AxiSocTop` → `include/axi4/axi_soc_example_top.h`
  ⇒ ⇒ `tests/test_axi_lite_verilator_e2e.cpp` 不再**复制**一份 `AxiLiteTop`
- **32 个顶层端口具名**（ADR-075）：`AxiLiteTop` 20 个 + `AxiSocTop` 12 个
  ⇒ ⇒ 产物端口名由 `top_unnamed_input_N` 改为 `top_<C++ 成员名>`
  ⇒ ⇒ 豁免表 `1447 → 1415`（`AxiLiteTestMaster` 的 23 个成层端口**不在**本次范围）
- `examples/axi4/tb_axi4_lite_example.sv` 改为**由 `.verif` 生成**（`generated=yes`）
  ⇒ ⇒ 端口连线来自 `manifest.port_table[]` ⇒ ⇒ **无手写映射表**
  ⇒ ⇒ 实测 `RESULT: checks=113 fails=0`（Verilator）· 解释器侧 `fails=0`（同一份 IR）
- `examples/axi4/emit_rtl_soc.cpp` 483 → 330 行：公共发射路径（解析 / 发射 / manifest /
  诊断 fail-closed）全部走**库层 `run_emit_cli`**（`--hierarchical`）⇒ ⇒ 只保留
  **SoC 专属**的 `--check-products`（冻结 module 集 / 顶层端口数 / 双形态逐拍等价 —— 都是
  **设计专属**期望值，按 ADR-074「不覆盖」条不下沉库层）
- `scripts/verify_examples_rtl_sim.sh`：① 列号**从 `#COLUMNS:` 推导**（禁位置绑定 ——
  中间插列会静默错列）② ⑥ 由**下界**改为**等式**（`.md` 登记 == `.verif` 静态展开 == 运行期）
  ③ 新增 **⑥'** 生成物新鲜度（逐字节重生成比对）**⑥''** 期望源锚点 ↔ 验证源 scenario
  **双向 1:1** **⑥‴** TB 无 TODO 残留 + 每行断言带 `check_id` **⑥⁗** 生成覆盖度三方一致
  **⑧''** TB 可判定为生成物 ④ `--self-test` 8 → **13 条投毒**（新增 5 条各自必红）
- `.rddf/checks/examples-rtl-sim-targets.tsv`：新增 `generated` 列；`min_checks` 语义改为等式
- `.rddf/checks/examples-rtl-expectations.md`：`axi4-lite-example` 段新增 7 个
  `#### scenario:` 锚点（与 `.verif` 的 `@scenario` 双向 1:1）
- 新增 `tests/test_verif_single_source.cpp`（7 用例 / 33 断言）：扫描器 fail-closed +
  `REPEAT` 扫描期展开 + **IR 解释器**跑通仓内真实验证源

**⚠️ 已知未覆盖**：`examples/axi4/tb_axi_soc_example.sv` 仍是**手写** TB
（清单 `generated=no` + 具体原因）—— UART 8N1 帧解码需要「逐拍采样成数组 + 首个低电平
定位 + 变长位偏移」，**封闭原语集无此构造** ⇒ ⇒ 不硬塞进 DSL。

## 2026-11-17 — **RV32I 核的 RTL 交付 + Verilator 仿真环境**（一条命令跑通）

**背景**：层次化进产品面后，用户侧仍缺两件东西 —— ① 一份说清「RV32I 核的 RTL 产物长什么样」
的交付文档；② 一个**开箱即用**的 Verilator 仿真环境（此前只在护栏内部跑，用户要用得自己拼命令）。

**改了什么**
- 新增 `scripts/rv32i_rtl_sim_env.sh`：**一条命令**跑通四种形态的完整流程 ——
  生成产物 → `verilator --lint-only` → `verilator --binary --timing` 编译独立 TB → 运行 ⇒
  打印 `RESULT: checks=<N> fails=0` ⇒ ⇒ **扁平与层次化跑出同一组判据**
  ⇒ ⇒ 「层次化 ≡ 扁平」在**产品路径**上得到证据（不只在用例路径上）
  ⇒ ⇒ fail-closed（缺 verilator / 缺发射器 / lint 非零 / 编译失败 / 断言失败 ⇒ 非零退出）
- 新增 `docs/developer_guide/rv32i-rtl-delivery-and-sim.md`：交付物清单 · **产物形态**
  （顶层端口面 **34** = 框架 2 + 根自有 32 · 模块树 **8** module · 存储映射
  I-TCM `0x8000_0000` / D-TCM `0x8001_0000`（各 16 KB · PC 复位 = I-TCM base）·
  时钟复位（**真时钟源 = `default_clock`**）· ISA 边界（**未覆盖 = 特权级**））
  + **Verilator 仿真环境**（一条命令 / 手动四步 / 判据与期望源 / **8 条常见陷阱**）
  + 「换成你自己的设计」的模板
- `examples/riscv-mini/src/rv32i_pipeline_top.h`：**订正一处过时注释**（事实订正 · 无行为变更）
  —— 原写「固件 MUST 无数据冒险：lib 版 `HazardUnit` 不接数据前推」⇒ ⇒ **与实际装配矛盾**
  （ADR-047 D2 的前推 mux = `chlib::ForwardingMux<32>`，装在**流水线装配层**
  `rv32i_pipeline.h::build_forwarding_paths()` ⇒ ⇒ 层次化产物里可见 `ForwardingMux_32_` module）
  ⇒ ⇒ 订正为「前推已接入」并指向 ADR-047 §5.5 + ADR-069（**不复制**其判据）
- 根 `AGENTS.md`：「WHERE TO LOOK」+「COMMANDS」各加一行（交付入口 + 一条命令）

**实测**：脚本 PASS —— 扁平（1 module · 34 端口 · lint 干净 · `checks=24 fails=0`）·
层次化（8 module · 34 端口 · lint 干净 · `checks=24 fails=0`）· 产物端口表 ==
manifest `port_table[]`（34 == 34）。

## 2026-11-17 — **层次化 RTL 进入产品面**（诉求 ⑤「层次化输出示例」：CLI + 独立 TB + 覆盖登记）

**问题**：层次化输出此前只有**测试级**载体（`examples/riscv-mini/tests/test_rv32i_hier_rtl.cpp`
在用例内发射）⇒ ⇒ **用户拿不到产物**（无 CLI ⇒ 拿不到 `.v`；且没有独立 Verilog TB 能跑它）
⇒ ⇒ 「层次化输出」停在**特性**层，没到**产品**层 ⇒ ⇒ 与「RTL 生成能力产品化」的目标不符。

**改了什么**
- `include/rtl_emit/cli.h` + `src/rtl_emit/cli.cpp`：`CliOptions` 新增 `hierarchical`
  （`--hierarchical`）⇒ ⇒ **通用生成器**层面支持层次化：用户在自己的可执行文件里登记设计
  + 加一个 flag 即可（复用「库 + 薄 CLI」形态）；层次化分支走 `toVerilogHierarchical`
  并**显式判 `ok`**（该入口不抛异常 ⇒ 不加判定会让发射失败静默通过）
- 新增 `examples/riscv-mini/emit_rtl_hier.cpp` + CMake target `emit_rtl_rv32i_soc_hier`
  ⇒ ⇒ RV32I SoC 的**层次化形态**产品级交付（薄壳：强制 `--hierarchical`）
- **复用同一份独立 TB**（`examples/riscv-mini/tb_rv32i_soc.sv`）⇒ ⇒ 依据 = 两种形态的
  **顶层端口表同源**（都走 `make_flat_module_view` ⇒ 34 端口逐字逐序相同）⇒ ⇒ 同一套判据
  跑两种形态 ⇒ 实测 `RESULT: checks=24 fails=0`（与扁平**完全相同**）
- `.rddf/checks/examples-rtl-sim-targets.tsv`：新增 `kind=hier` 桶（`REGISTERED_HIER: 1`）
  ⇒ ⇒ 独立计数（不改「首批 10」的口径）
- `scripts/verify_examples_rtl_sim.sh`：⓪ 升为**三桶守恒**；新增 **⑧' 层次化形态判据**
  （`kind=hier` 的产物 MUST 含 ≥ 2 个 module 且含根 `top`）⇒ ⇒ ⚠️ ⑧（端口表）对
  「层次化静默退化成扁平」**结构性失明**（退化后端口表照样相同）⇒ ⇒ ⑧' 补上该盲区
- `scripts/lib/flat_rtl_emit_check.py`：新增 `--modules` / `--strip-modules-except`
  （后者供投毒用；裁剪复用**同一个**分析器 ⇒ 不自研第二套解析器）
- **判别力自证**：`--self-test` 新增投毒 8（`RTL_SIM_TAMPER=flatten_hier`：把层次化产物
  压成单 module）⇒ ⇒ ⑧' MUST 转红
- 文档：`.rddf/checks/examples-rtl-expectations.md` 补「层次化形态」段（**不新增期望源** ——
  层次化不引入新语义，另写一份必然漂移）· `examples/riscv-mini/AGENTS.md` 结构表 ·
  `docs/usage_guide/05-component-design.md` 新增 **§5.3.0**（两个入口 + TB 复用前提）

**实测**：层次化产物 = **单文件 8 module**（7 stage + `top`）· 顶层端口 **34**（6 in + 28 out）·
`verilator --lint-only --top-module top` **exit 0** · 同一 TB `checks=24 fails=0` ·
主护栏 `verify_examples_rtl_sim` **PASS（12 项）** · 守恒护栏 `28 == 10 ∪ 18` 不变。

## 2026-11-17 — **vendored Verilator 的 PCH 工具链修复**（自动 split 的模型可编译了）

**问题**：vendored Verilator 走 **CMake** 构建 ⇒ 上游 autoconf 的 PCH 选项探测
（`third_party/verilator/configure.ac:704-712`）**没有变量源** ⇒ ⇒ 生成的 `verilated.mk`
里 `CFG_CXXFLAGS_PCH_I` 为**空** ⇒ ⇒ GCC 拿不到 PCH ⇒ ⇒ **任何「自动 output-split」的模型
（> 20000 statements）C++ 构建必失败**（实测：`g++: error: Vtb_xxx__pch.h.fast:
linker input file not found`）⇒ ⇒ 影响 `verify_examples_rtl_sim.sh`（rv32i_soc）与
`VerilatorBackend` 的 `verilator --cc`（**潜伏 CI 红**：模型一大就炸）。

**改了什么**（`verilator-pch-toolchain-fix-2026-11`）
- `CMakeLists.txt`：给 verilator 的 `ExternalProject` **注入** `CFG_CXXFLAGS_PCH_I` /
  `CFG_GCH_IF_CLANG`（镜像上游 autoconf 判定：GCC ⇒ `-include`；Clang ⇒ `-include-pch` + `.gch`）
  ⇒ ⇒ **零 submodule 改动**（升级不丢补丁）
- `scripts/verify_examples_rtl_sim.sh`：**删掉** `--output-split 0` 绕行 ⇒ ⇒ 护栏**真实覆盖**
  「自动 split ⇒ PCH」路径（此前绕行把缺陷藏成了潜伏 CI 红）
- 新增护栏 `scripts/verify_verilator_pch.sh`（构建期指纹 + 强制 split 编译 + **负向对照**：
  安装根**副本**清空 flag ⇒ 必红 ⇒ ⇒ 真实安装产物零风险）+ CI 一步 + 可达性登记表一行
- 文档：`docs/developer_guide/verilator-integration.md` 新增「PCH 与自动 output-split」小节

**实测**：rv32i_soc（3066 行 Verilog · **不加任何 flag** ⇒ 自动 split ⇒ 真的走 PCH）编译 rc=0；
强制 split 的最小设计 rc=0 且产出 `.gch`；flag 清空的副本 ⇒ 必红（`linker input file not found`）。

## 2026-11-17 — **产品面声明 + 四件套判据（护栏新增判据⑧）**（ADR-072 D2 / D3 / D4）

**背景**：「产品化完成」不能只是「有个发射器」—— 一个**产品单元** = manifest + Verilog 产物 +
**独立可跑的 TB** + 覆盖登记（四件套）；且 RV32I 的 ISA 边界与「冻结是终态」这类**运行时可观测**
的限制 MUST 显式声明（不声明 = 误导性宣传）。

**改了什么**（`rtl-productization-surface-2026-11` **T13**）
- `scripts/verify_examples_rtl_sim.sh` 新增**判据⑧**：逐个产品单元断言 manifest 的
  `port_table[]` **==** 该单元产物端口表（**逐字逐序**）⇒ ⇒ 其余三件由 ③ / ⑤⑥ / ⓪ 承担
- **判别力自证是正/负成对**（`--self-test` 投毒 6/7）：篡改 `port_table` 里**一个端口名** ⇒ 必红 ·
  产物里**多插一个下沉端口** ⇒ 必红（「删掉 manifest」只证明会打开文件，不证明区分对错）
- 层次化产物（`kind=soc`）按**根 module 名**取端口表（产物是单文件多 module 且子模块在前）
- `docs/usage_guide/05-component-design.md` 新增 **§5.9 产品面声明**：四件套 · ISA 边界
  （含 `FENCE`=NOP · 非法指令 4 态 · **不含特权级** · **冻结是终态**）· 独立 TB 的收尾骨架

## 2026-11-17 — **CLI 默认交付卫生产物**（`--emit-hygiene` 默认 on）

**改了什么**（`rtl-productization-surface-2026-11` **T12** · ADR-072 **D7**）
- `ch::rtl_emit::CliOptions::emit_hygiene` 默认 `false → true` ⇒ ⇒ `cpphdl-emit-rtl` 不带 flag
  时产出**自身 lint 干净**的产物（无 blanket `lint_off`）
- 逃生口 `--no-emit-hygiene`（与旧产物形态做对照）
- ⚠️ **只改 CLI 层**：库层 `EmitOptions{}` / `verilogwriter(ctx)` **不动**
  ⇒ ⇒ 49 处 ctx-only 调用点产物**逐字节不变**（`STATIC_REQUIRE(ch::EmitOptions{}.emit_hygiene == false)` 仍绿）
- 护栏里的显式 `--emit-hygiene` **保留**（护栏 MUST 显式打卫生产物，不靠默认值）

## 2026-11-17 — **顶层端口面收敛 + 冒泡机制退役**（ADR-072 D1-f / D1-h）

**问题**：manifest 声称的顶层端口表与产物**不自洽**（`is_top_io: true` = 32，产物顶层 = 130
⇒ ⇒ 98 个顶层端口是后代信号）；且「悬空后代输入冒泡成顶层 input」把**漏接线**变成看起来
合法的新顶层端口（编号随 eval-list 序漂移、无语义）。

**改了什么**（`rtl-productization-surface-2026-11` **T15 + T6**）
- **后代 `ch_out` 不再上任何 module 的端口表**（含根）⇒ 一律体内 `logic`
- **悬空后代输入 MUST 被响亮拒绝**：`ok = false` + `error` 点名（端口名 + module + 层级），
  `files` 为空；**根自己**的悬空 `ch_in` 不受影响（它就是顶层 `input`）
  ⇒ ⇒ ⚠️ **迁移指引（下游 MUST 照此改，否则发射直接失败）**：被拒的输入只有**两条**合法出路 ——
  **① 接上驱动源**（父层 `u.io().din <<= io().din;`）或 **② 父层显式 tie-off 常量**
  （`u.io().din <<= ch_bool(false);` / `<<= ch_uint<8>(0_d);`）⇒ ⇒ **tie-off 的输入有 driver**
  ⇒ ⇒ 不触发拒绝（两条各有**机械**判据：`tests/test_hierarchy_verilog.cpp` 的
  「WITH a driver is accepted」与「tied off by the parent is accepted」两条**配对正向**用例）
  ⇒ ⇒ ⚠️ **注意**：`inline` 折叠进根的后代输入**同样被拒**（它不在根自有 `__io` 里 ⇒
  不是合法的顶层 `input`）⇒ ⇒ 旧行为（把它冒泡成顶层 `input`）**不再存在**
- 物理删除：`UndrivenPolicy::Bubble`（只剩 `Reject`）· `HierarchyPortOrigin::Bubbled/InlineFolded` ·
  `PortProvenanceOrigin::Bubbled/InlineFolded` · `BubbledInput` / `bubbled_inputs` ·
  `ensure_bubbled_port` · `dangling` 向量（公开面登记见 `.rddf/checks/public-api-surface.md`）
- 用户可见：**RV32I 分层产物顶层 34 端口**（= `default_clock` / `default_reset` + 4 `ch_in` +
  28 `ch_out`，与 `AGENTS.md` 手推锚一致）；ctx-only 遗留扁平产物**逐字节不变**（130）
- 护栏同步：`flat_rtl_emit_check.py` 的 F3 改为**只消费** manifest 的 `port_table[]`（逐字逐序）·
  `verify_hierarchical_rtl.sh` R6/R8 期望集重算（冒泡靶子换成「同层两兄弟」正向设计）

## 2026-11-17 — **manifest schema v1 → v2**（新增产品端口表 `port_table[]`）

**背景**：v1 只有 `is_top_io`（语义 = 根组件自有 IO）⇒ ⇒ 消费方**无法**据此复原产物端口面。

**改了什么**（`rtl-productization-surface-2026-11` **T4**）
- manifest 新增**顶层数组** `port_table: [{name, dir, width, role}]`（**按产物顺序**）
- `schema` → `rtl-emit-manifest-v2`；`ports[]` **仍是全量**（10 字段不变）
- **端口面的唯一权威 = `port_table[]`**；`is_top_io` 退为**消费方筛选信号**
- 产物卫生头里的元数据同步为 `schema=rtl-emit-manifest-v2`

## 2026-11-17 — **新增带根扁平发射入口**（`toVerilog(path, Component&, EmitOptions)`）

**背景**：RTL 生成能力的**产品面**要求「**manifest 声称的端口表 == 产物的端口表**」。
既有扁平入口只收 `ctx` ⇒ ⇒ 拿不到「根组件」⇒ ⇒ 端口面无法收敛到**根组件自有 `__io`**
（`VerilatorBackend` 同理拿不到 root ⇒ ⇒ 它继续走遗留路径）。

**改了什么**（`rtl-productization-surface-2026-11` **T2**）
- 新增 `ch::toVerilog(const std::string &, Component &, const EmitOptions &)` —— **带根**产品入口
- 新增 `ch::make_flat_module_view(Component &, bool)` —— 端口选择 = `default_clock` →
  `default_reset` → **根组件自有**（`node->get_parent() == &root`）的无 driver `ch_in` / 全部 `ch_out`
- `verilogwriter` 新增带根构造

⚠️ **只增不改**：既有 `toVerilog(path, ctx)` / `toVerilog(path, ctx, options)` 的**签名与产物
逐字节不变**（49 处调用点零改动）⇒ ⇒ 下游既有代码**零动作**；需要产品端口面时改用带根重载。

**实测（手推对照）**：`root{a,q} ⊃ leaf{din,dout}` ⇒ ⇒ ctx-only = **5** 端口
（含后代 `top_leaf_dout`）· 带根 = **4** 端口（`default_clock` / `default_reset` / `top_a` /
`top_q`）⇒ ⇒ 后代 `ch_out` 降为体内 `logic`；`verilator --lint-only --top-module top` **exit 0**。

## 2026-11-16 — **ADR-073 v1.1 dated 订正**（SoC 产物形态 · **无行为变更 · 纯文档**）

**背景**：`soc-rtl-product-and-tb-2026-11` 立项时跑的 **metis 第 1 轮** gap 分析查出 ADR-073
（Accepted · 2026-11-16）有 **7 处事实错误** ⇒ ⇒ 按 dated 订正落库（**D1–D10 方向不变**）。

**订正 7 处**（全部由工具复算确认，见 `.rddf/reviews/ADR-073-...md` §6）：
- 未驱动后代 `ch_in` **30 → 31**（补 `master.rst_n` —— `describe()` 不消费但**节点仍创建**）
- 扁平顶层端口 **44 → 45**（+ 31 冒泡）
- D1「`AxiSocTop` = 5」⇒「根 module 名 `top`（默认，非组件类名）+ 4 成层 = 5」
- `done` 是**粘滞**（非单拍脉冲）⇒ ⇒ J-4 观测集去 `done`、激励 **≥4 → ≥10 拍**
- s1↔uart 接线 **「19 根双向」→「19 根单向」**（11 正 + 8 反）
- V6 删「未映射地址 DECERR」场景（顶层无 `bresp` + matrix 默认映射铺满 ⇒ ⇒ 不可观测）
- `master.rst_n` 补驱动 **无行为影响**（`describe()` 零引用 `rst_n`）

**oracle 第 2 轮复核**：7 处事实全成立；抓到 1 BLOCKER（§5 V5 漏改）+ 2 SHOULD_FIX
⇒ ⇒ 全闭。**不改决策、不需取代流程**。⚠️ 连带：`proposal.md` 的「用户可见变更」第 3 条 +
**G-2 门**把 `master.rst_n` 记为「行为变更」⇒ ⇒ 该登记不成立 ⇒ ⇒ 移交 planner 改「无行为影响的发射前置」+ 关 G-2。

## 2026-11-16 — **`funct3` / `funct7` 保留组合检测**（B4 · G1 扩展 · ADR-071 v1.2）

**问题**：G1 当初**只覆盖 opcode** ⇒ ⇒ `funct3` / `funct7` 的 **ISA 保留组合**
（例：`LOAD` 的 `funct3=011` · `OP` 的 `funct7=0x40`）被当作**合法指令执行**
⇒ ⇒ 与「未知 opcode 被当 NOP」**同型**的静默缺陷族。

**改了什么**：
- `riscv::Rv32iDecoder` 新增 **保留组合判定** + 输出 `illegal_reason`（2 bit · **4 态**：
  `0` 合法 · `1` 已知未实现 · `2` 未知 opcode · **`3` 保留组合**）⇒ ⇒ **单一来源**
- `riscv::IdStage` **改为转发**库组件的 reason（删 4 个本地局部量 ⇒ 零死代码）
- 判定表 = **ADR-071 §2.6.1**（`OP`/`OP-IMM`/`LOAD`/`STORE`/`BRANCH`/`JALR` 逐个写死合法组合）

⚠️ **关键事实（手推 · 实测踩过）**：**U 型（`LUI`/`AUIPC`）与 J 型（`JAL`）没有 `funct3` 字段**
—— bits 14:12 是**立即数位** ⇒ ⇒ 把「`funct3` MUST 为 `000`」套到它们上会**误判合法指令**
（`lui x10, 0x1` = `0x00001537` 的 bits 14:12 = `001` = 合法）⇒ ⇒ 已写成**负向对照** Scenario。

**行为影响（实测）**：仓内固件**未踩**保留组合 ⇒ ⇒ **金标零变化**
（`ctest -LE perf` 255/255 · 独立 Verilog TB `checks=24 fails=0`）。
⚠️ 产物顶层端口 **+1**（decoder 的新输出占了 `_0` ⇒ ⇒ 既有 8 根 decoder 端口**整体 +1 位移**）。

**顺带挖出两处缺陷（都靠「手推」抓到）**：
1. 差分表的 `sub x1,x2,x3` 编码 `0x803100B3` 的 **`funct7=0x40`** = **保留组合**
   ⇒ ⇒ 已修正为 `0x403100B3`（`funct7=0x20`）
2. 我为新用例手推的编码**第一版写错**（`0x00001083` = `funct3=001` = `LH` ⇒ 合法）
   ⇒ ⇒ 被**同一条判据当场抓住** ⇒ ⇒ 修正为 `0x00003083`

spec：`rv32i-isa-semantics` 的 reason 码 **3 态 → 4 态** + 判定表指针 + **单一来源**规则。

## 2026-11-16 — **陷阱入口的 `mcause` 现在真的写得进去**（B4 · G5）

**缺陷（2026-11-10 登记 · 今天修）**：`riscv::ExceptionUnit` 的 CSR 写是
`write_mepc = write_mcause = do_trap_entry` ⇒ ⇒ 两者**同时**为真 ⇒ ⇒
`csr_addr = select(write_mepc, CSR_MEPC, …)` ⇒ ⇒ **MEPC 恒命中** ⇒ ⇒
**`mcause` 分支永远不可达** ⇒ ⇒ **`mcause` 永远写不到**（读回恒 0）。
⚠️ 它能活到今天的原因：**既有测试只查写口的值**，**从不查 `CsrBank` 的读回** ⇒ 零信号。

**修法 = 跨两拍**（`CsrBank` **零改动** ⇒ 不触发「新增输入端口 ⇒ 全部实例化点 MUST 显式驱动」）：
- **拍 1** 写 `mepc`（= `current_pc`）并**锁存** `exception_cause`
- **拍 2** 写 `mcause`（= **锁存的**原因码 ⇒ ⇒ 与 `mepc` **同配对**）

**判别力**：新增**复合 DUT**（`ExceptionUnit` → `CsrBank`）⇒ ⇒ 断言落在 **`CsrBank` 的读回值**上
（写口是组合输出 ⇒ 沿后读到的是**下一拍**的写 ⇒ ⇒ 观察不到「陷阱当拍」）⇒ ⇒ 这正是原缺陷缺的那一维。
**变异自证**：还原旧形态 ⇒ ⇒ 复合 DUT 用例**转红**；还原 + **重建** ⇒ 复绿。

⚠️ **下游注意**：依赖「陷阱当拍 `csr_write_addr == CSR_MEPC`」的断言 **MUST 改** —— 沿后读到的是
**下一拍**的写（= `CSR_MCAUSE`）⇒ ⇒ 「陷阱当拍写 mepc」MUST 改用 `CsrBank.mepc` 的读回值观察。
**端口面零变更**（`ExceptionUnit.__io` 未动 · `CsrBank` 未动）。

spec：新增 capability **`rv32i-privilege`**（种子 Requirement：陷阱入口 MUST 把 `mepc` 与 `mcause`
都写进去且可读回）⇒ ⇒ `mtval` 仍**恒 0**（无数据源 ⇒ 属特权级立项）。

## 2026-11-15 — **新增：RV32I 的层次化 RTL 交付物**（诉求 ④）+ 发射器「双类消费者」修复（ADR-070 D1/D2）

**交付物**：`Rv32iPipeline` 的 **7 个 stage 成员**声明为**实例级成层**
（`ch::ch_layer` + 显式模块类型名）⇒ ⇒ 默认粒度（`RespectDeclarations`）下层次化产物
= **8 个 module**（`IfStage` / `IdStage` / `ExStage` / `MemStage` / `WbStage` / `HazardUnit` /
`ForwardingMux_32_` + `top`）⇒ ⇒ **扁平产物逐字节不变**（成层声明只写两个标志位）。

**⚠️ 模块类型名 = 明文非契约**（**用户裁决 · 2026-11-15** · ADR-070 §6 ⑦ 的待裁决项）：
`IfStage` · `IdStage` · `ExStage` · `MemStage` · `WbStage` · `HazardUnit` ·
`ForwardingMux<32>`（经 `sanitize_verilog_name` ⇒ 产物中为 `ForwardingMux_32_`）
⇒ ⇒ 它们是产物里的**名字**，改名 **不**构成破坏性变更（唯一义务 = 产物重新 lint 干净）。
⇒ ⇒ 稳定性来源是**成层粒度**（`ch_layer` 7 处），**不是**名字。
`load_lane`（B3 新增）**不**在该集合内 ⇒ 保持 inline。

**缺陷修复（ADR-070 D1 · H-A / H-B）**：同一子模块输出被「兄弟子模块的输入」与
「父体表达式 / 父 `output` 端口」**同时**消费时，发射器把分析层记录的**消费点名字**当成
pin 的实参 ⇒ ⇒ 判为双驱动 ⇒ ⇒ RV32I 层次化发射 **20 条边** fail-closed。
现：跨 module 边按「中转网 / 父侧落点网」发射，父 `output` 端口由显式 `assign` 取值。
⚠️ **反向不变式**：`into_child == true`（父驱动子 **input**）的双驱动**仍** fail-closed
—— IR 的源赋值是 last-wins ⇒ 放行等于**静默丢掉一个驱动**。

**公开面（追加）**：`HierarchyEmitResult::rewired_pins`（`<module>:<instance>.<port> -> <net>`）
⇒ ⇒ 「哪些 pin 被改接」从**日志**（`CHWARN`）升级为**结构化字段**。

**判据**：`test_rv32i_hier_rtl`（层次化产物：静态检查零 `%Error` / 零 `%Warning` ·
确定性 · 单连接不变式 · 顶层端口表 · 扁平 ≡ 层次化 **198 拍 × 9 观测** ·
**手推**写回序列 `{(x1,10),(x2,3),(x3,13),(x4,13),(x5,23)}` · 篡改一条 `assign` ⇒ **转红**）。

**承载文档**：`docs/adr/ADR-070-rv32i-hierarchical-layering-granularity.md`（D1/D2/D3）·
`openspec/changes/archive/2026-11-15-rv32i-hierarchical-example-2026-11`（ADDED ×2 + MODIFIED ×1）

## 2026-11-15 — **修复：`flush` 与「未知 opcode 冻结」同拍时重定向被丢掉**（ADR-071 审稿发现）

**缺陷（oracle 对抗式复核发现 · 同一批内自查出）**：上一批落地的「未知 opcode ⇒ 冻结」
引入本仓**第二个** stall 来源 ⇒ ⇒ 它与 `flush`（分支/跳转重定向）**可以同拍**；
而 `if_stage` 的 PC 更新门是 `!rst & !stall` ⇒ ⇒ **stall 无条件压过 redirect** ⇒ ⇒

1. **重定向被丢掉**（PC 被冻住 ⇒ 分支目标被跳过）
2. 下一拍 `valid = 0` ⇒ **冻结只活 1 拍**（不是终态）
3. 非法字被**静默**跳过 + `illegal_reason` 回落到 0

⇒ ⇒ **「跑飞零信号」被 G1 自己造出来**（且两后端同构 ⇒ parity 结构性失明）。

**修法**：`pc_update_en = !rst & !(stall & !(flush & branch_valid))`
⇒ ⇒ **`flush`（重定向）优先于冻结 stall**，但**仅当确有重定向**。

- **与 ID 级对齐**：`id_stage` 的 `idex_bubble = flush | stall` 本来就优先造气泡。
- **语义正确性**：`flush` 只来自 EX 级分支/跳转 ⇒ 同拍 ID 级持的是其 **fall-through**
  （= **错误路径**）⇒ 杀掉错误路径上的非法字**正确**；正确路径上的非法字**不可能**与
  `flush` 同拍 ⇒ 冻结在正确路径上仍是**终态**。
- **既有契约零改动**：「`flush` 但无重定向」在流水线内不可达 ⇒ `tests/test_rv32i_pipeline_behavior.cpp`
  Batch 4-a 的「`stall=1 ∧ flush=1 ∧ branch_valid=0` ⇒ PC 冻结」**原样通过**。

**判别力证据（变异自证）**：新增用例
`test_rv32i_soc_dual_parity` 的 `Rv32iSoc - flush wins over illegal-freeze stall`
（taken 分支 + fall-through 非法字 `0xFFFFFFFF` · `rd=31`）⇒ ⇒ 断言「分支目标的 `addi x5`
写回出现」+「x31 **未**被写回」+「`illegal_reason == 2` 恰在碰撞拍」
⇒ ⇒ **反转 `flush_redirect`（回退到 stall 优先）⇒ `REQUIRE(saw_x5)` 转红**（实测）⇒ 还原重建复绿。

**承载文档**：`docs/adr/ADR-071-fence-and-illegal-opcode-semantics.md`（D3-b 优先级 / D3-c 缺陷史 /
D1 假设登记与重开触发器）· `openspec/changes/illegal-freeze-flush-priority-2026-11`（1 Requirement / 4 Scenario）

**不在本项**：真 trap 语义（`mtvec` 接入）= 特权级独立立项 · `funct3`/`funct7` 非法组合 = residual

## 2026-11-15 — **RV32I 未知 opcode 可观测 + 冻结 · `FENCE` 显式化**（B4 · G3 → G1+G4）

**问题（实测 · 2026-11-10 登记）**：未识别的 opcode 被**静默当 NOP 逐条退休**
⇒ ⇒ 程序跑飞到非法指令时**零报错 / 零计数器 / 零波形信号**（只能二分固件定位）；
`FENCE`（`0x0F`）根本不在译码表里 ⇒ ⇒ 与「未知」混为一谈；
I-TCM 在程序末尾之后读到 `ch_mem` 初值 **0**（本身是未知 opcode）
⇒ ⇒ 「跑出程序尾部」完全不可见（既有 176 条退休里约 76 条来自这些 0 字）。

**顺序（critic 第 2 轮改向 · `git log` 可验）**：
1. **G3**：装载器把程序尾部填成 **NOP**（`0x00000013`）⇒ ⇒ 尾部不再产生未知 opcode
2. **G1 + G4**：未知 opcode 检测 + `FENCE` 显式化（同批）

**新增 / 变更**：
- `stages/id_stage.h` 新增输出 `illegal_reason`（2 bit：`0` 合法 · `1` **已知未实现**
  = `OP_SYSTEM`（ECALL/EBREAK/CSR/MRET）· `2` **未知 opcode**）
  ⇒ ⇒ 判据含 `io().valid`（否则 flush 后的残留旧指令会在**错误路径**上冻结流水线）
- `rv32i_pipeline.h`：**行为策略 = 冻结** —— `if_stage.stall` 与 `id_stage.stall`
  均 OR 上 `illegal_reason != 0`（PC 不前进 · ID/EX 装气泡 ⇒ 该指令**永不退休**）；
  新增输出 `dbg_illegal_reason`
- `rv32i_decoder.h`：新增 `OP_FENCE = 0x0F` ⇒ ⇒ **FENCE / FENCE.I 本版 = NOP**
  （单核无 cache ⇒ 无排序语义）⇒ ⇒ 属**已知**指令，**不**产生 `illegal_reason`
- SoC 顶层新增 `dbg_illegal_reason`（2 bit）⇒ ⇒ 顶层端口 **31 → 32** ·
  产物端口 **126 → 129**

**行为影响（实测支撑）**：
- **既有 golden 退休数不变**（`non_retired == 23` · `retire == kCycles - 24`）
  ⇒ ⇒ 因为 G3 先把尾部填成 NOP（NOP ≡ 0 字的时序/写回语义）
- 独立 Verilog TB `checks=24 fails=0`
- ⚠️ **G1 顺带挖出一个真缺陷**：`tests/test_verilator_complex_e2e.cpp` 的 imem 数组
  只有 **15** 个初值（第 16 字被 value-init 成 `0` = 未知 opcode），
  而注释一直写「6..15: NOP」⇒ ⇒ 修法 = 补第 16 个 NOP
- spec：新增 capability delta `rv32i-isa-semantics`（2 Requirement / 7 Scenario）

**不在本批**：`funct3`/`funct7` 非法组合 · G5（`mcause` 写缺陷）·
CSR / `ECALL` / `EBREAK` / `MRET` / 中断 / trap 入口（独立立项）

# CppHDL Changelog

User-visible changes to the CppHDL HDL library. Entries are grouped by
the change that introduced them (see `openspec/changes/` and
`openspec/specs/`).

---

## 2026-11-14 — **EX 级的算术核心改由库组件 `Rv32iAlu` 承担**（B4 · C3）

### Changed

- **`riscv::ExStage` 的算术核心**（`include/cpu/pipeline/stages/ex_stage.h`）
  ⇒ ⇒ 内联的 **10 个 ALU 分支**（ADD/SUB/AND/OR/XOR/SLL/SRL/SRA/SLT/SLTU）
  **已删** ⇒ ⇒ 改由**库组件** `riscv::Rv32iAlu` 承担
  ⇒ ⇒ 「RV32I 重复实现」收口（此前**两份** ALU 语义并存 ⇒ ⇒ 漂移风险）
  ⇒ ⇒ ⚠️ **「第二操作数选择」仍留在 EX 级**（`select(is_i_type, imm, rs2_data)`）
  —— 它**不是** ALU 的一部分 ⇒ ⇒ 组件只拿到算好的 `operand_b`
  ⇒ ⇒ **行为零变化**（既有 golden + 时序金标全绿为证）
  ⇒ ⇒ ⚠️ **产物顶层端口面 114 → 118**（+5 = ALU 组件内部节点冒泡）
  ⇒ ⇒ **根组件自有端口仍是 31**（不变）⇒ ⇒ 原 113 个端口**名一字未改**（只有新增）

### Removed

- **`riscv::Rv32iAlu` 的 `mem_size` / `mem_signed`（输出）**
  ⇒ ⇒ **全仓零消费者** ⇒ ⇒ ZERO-DEBT ⇒ ⇒ 且接入后会**冒泡成顶层端口**（无用端口面）
  ⇒ ⇒ ⚠️ `funct3` 输入**保留**（组件独立使用时仍有意义）

### Verification

- 「**未知 opcode 行为零变化**」有**显式断言**（`ExStage - unknown opcode keeps its
  ALU semantics`）⇒ ⇒ 未知 opcode ⇒ ⇒ 第二操作数 = `rs2_data` ⇒ ⇒ 结果 = `rs1 + rs2`
  ⇒ ⇒ 组件化若悄悄改了它 ⇒ ⇒ 断言**转红**

---

## 2026-11-14 — **ALU 操作码编码归一**（B4 · C2）

### Removed

- **`riscv::ALU_OP_*`（10 个常量）**（`include/cpu/pipeline/stages/ex_stage.h`）
  ⇒ ⇒ 该头原**自带**一套 ALU op 编码（ADD 0 · SUB **1** · AND **2** · OR **3** · XOR 4
  · SLL **5** · SRL **6** · SRA **7** · SLT **8** · SLTU **9**）
  ⇒ ⇒ 与库组件 `riscv::Rv32iAlu` 的 `riscv::ALU_*`（ADD 0 · SLL **1** · SLT **2** · SLTU **3**
  · XOR 4 · SRL **5** · OR **6** · AND **7** · SUB **10** · SRA **11**）**8 / 10 项不同**
  ⇒ ⇒ `alu_op = 3` 在旧侧 = **OR**、新侧 = **SLTU** ⇒ ⇒ 不归一就接入 = **零报错的行为漂移**
  ⇒ ⇒ **唯一权威 = `riscv::ALU_*`**（`include/cpu/pipeline/rv32i_alu.h`）

### Changed

- ⚠️ **「未定义 `alu_op` 值」集合随之变化**（C2 归一的**连带后果** ⇒ ⇒ **如实登记**）：
  | | 已定义 | 未定义 |
  |---|---|---|
  | 旧（`ALU_OP_*`） | 0–9 | 10–15 |
  | 新（`ALU_*`） | 0–7 · 10 · 11 | **8 · 9** · 12–15 |
  ⇒ ⇒ 下游若喂 `alu_op ∈ {8, 9}`（旧 = SLT / SLTU）⇒ ⇒ 新语义 = **结果 0**
  ⇒ ⇒ ⚠️ **仓内流水线不会产出 8/9**（`alu_op_calc` 按 `funct3` 派生 ⇒ 落点全在已定义域）⇒ ⇒ **行为零变化** ✓
- ⚠️ **迁移指引**：下游若按**旧** `ALU_OP_*` 编码喂 `alu_op` ⇒ ⇒ **MUST 改用 `riscv::ALU_*`**
  （**旧编码不是「另一个等价编码」** ⇒ ⇒ 它会**算出别的操作**）
  ⇒ ⇒ 新编码表：`ADD 0 · SLL 1 · SLT 2 · SLTU 3 · XOR 4 · SRL 5 · OR 6 · AND 7 · SUB 10 · SRA 11`
- **行为零变化**：归一只改**表示**，两侧的 select 链引用**同一套常量** ⇒ ⇒ 指令行为不变
  ⇒ ⇒ 既有 golden（20 项）+ 时序金标（`load_use_stalls` 8 · `non_retired` 23 · 退休数 176）**零漂移**
- ⚠️ **本批的「归一正确性」判据自带**：既有手推表 `kExCases` 的 `alu_op` **输入列**按新编码
  重映射（28 行 · 9 行实际变化）⇒ ⇒ **期望值一字未动** ⇒ ⇒ 映射错一条 ⇒ ⇒ 那条**必红**

---

## 2026-11-14 — **删掉 RV32I SoC 的 `ext_clk` 死端口**（R8 改判 · 用户裁决 A2）

### Removed

- **`Rv32iPipelineTop::ext_clk`（输入）**（`examples/riscv-mini/src/rv32i_pipeline_top.h`）
  ⇒ ⇒ 顶层端口面 **32 → 31**（产物 **114 → 113** 端口 · 6 输入 + 107 输出）
  ⇒ ⇒ **理由**：它是**死端口** —— 被赋值但**零消费者**（产物里**所有**流水线寄存器都锁在
  框架 `default_clock`：`always_ff @(posedge default_clock …)`）⇒ ⇒ 对行为**零影响**
  ⇒ ⇒ 却让「SoC 由 `ext_clk` 驱动」这个**错的**直觉留在端口面上 ⇒ ⇒ 用户按名字接线时
  踩的第一个坑，且**无任何报错**
  ⇒ ⇒ ⚠️ **迁移指引**：TB 里**删掉** `top_ext_clk` 那根线（不删 ⇒ verilator `PINMISSING` **致命**）
  ⇒ ⇒ **真时钟源 = 框架 `default_clock`**（TB 里接 `clk` 即可）
- **`riscv::Rv32iPipeline::clk`（输入）**（`include/cpu/pipeline/rv32i_pipeline.h`）
  ⇒ ⇒ **零消费者** ⇒ ⇒ ZERO-DEBT：零消费者端口不得留存
  ⇒ ⇒ 连带删（否则它会变成**悬空输入** ⇒ ⇒ 产物里 undriven wire ⇒ ⇒ verilator 严格模式下
  **UNDRIVEN 致命**）

### 行为影响

- **零行为变化**（**实测**支撑，非推断）：删前做针对性实测 ⇒ ⇒ `ext_clk` **0/1 交替翻转**
  ⇒ ⇒ **60 拍 × 27 个输出观测逐拍全等**（1351 断言）⇒ ⇒ 零影响
  ⇒ ⇒ 删后既有 golden（手推期望值）**全绿** ⇒ ⇒ 行为等价
- ⚠️ 「真让 `ext_clk` 生效」（改 codegen 的时钟选择 ⇒ 全仓影响）= **另独立立项**

---

## 2026-11-14 — B3 批 · **固件装载走内存初值**（`firmware-load-chain` L2 路线 A / L6）

### Added

- **`InstrTCM` / `DataTCM` 新增**可选**构造参数 `init_words`**
  （`include/cpu/pipeline/rv32i_tcm.h`）⇒ ⇒ 传**字镜像**（下标 = 字索引）
  ⇒ ⇒ 内部 `ch_mem(init_words, …)` 带 `init_data`
  ⇒ ⇒ 发射产物里自动出现 `initial begin mem[i] = … end`（既有 `print_mem_init`）
  ⇒ ⇒ **TB 零装载动作** · **顶层端口面一字不变**
  ⇒ ⇒ ⚠️ **默认空 ⇒ 与基线逐字节等价**（同一条 `init_memory(…, {})` 路径）
  ⇒ ⇒ 迁移指引：无（**非破坏性**；只在显式传参时改变产物内容）
- **`Rv32iPipelineTop` 新增 `itcm_init` / `dtcm_init` 构造参数**
  （`examples/riscv-mini/src/rv32i_pipeline_top.h`）⇒ ⇒ 透传到 TCM 构造
  ⇒ ⇒ 🔴 **`dtcm_init` 是 `.data` 段的落点** —— 此前 `prog_*` **只**接 I-TCM
  ⇒ ⇒ 有初始化 `.data` 的程序**装不进去**（本项修掉这一点）
- **`examples/riscv-mini/src/rv32i_fw_demo.h`** ⇒ ⇒ 带 `.data` 的示例固件（4 条指令，编码**手推**）
- **`examples/riscv-mini/emit_rtl_fw_init.cpp`** ⇒ ⇒ 「带固件初值」的发射器
  （`emit_rtl_rv32i_soc_fw_init`）⇒ ⇒ 产物自带 `initial` 初值块

### Changed

- **装载路线变更（方案层，非行为回退）**：原设计的「统一加载端口
  `(we, addr[字节], data[size])`」**移出本 change** ⇒ ⇒ 装载改为**发射期**完成
  ⇒ ⇒ 理由：路线 B 需付三项代价（D-TCM 写端口 **MULTIDRIVEN** · 装载期读地址共用 ·
  端口契约变更）⇒ ⇒ 运行期装载口 = 「**可装载性接口**」⇒ ⇒ 独立立项

---

## 2026-11-14 — B3 批 · **新增固件装载地基 + 编码器库**（`firmware-load-chain` L1/L3/L4/L5）

### Added

- **`include/cpu/riscv/rv32i_mem_map.h`**（**L1**）⇒ ⇒ RV32I 的**地址映射单一真相**：
  `kTcmAddrWidth`（12 · 字索引位宽）→ `kTcmBytes = 1<<(kTcmAddrWidth+2)`（**16 KB** ·
  **派生**）→ `kItcm{0x8000_0000, 16KB}` / `kDtcm{0x8001_0000, 16KB}` → `kPcReset = kItcm.base`
  ⇒ ⇒ ⚠️ **修掉一处声明-实现不一致**：`address_decoder.h` 此前声明 TCM 为 **64 KB**
  而硬件只有 **16 KB** ⇒ ⇒ `[0x8000_4000, 0x8001_0000)` 的访问会被**静默截断**
  ⇒ ⇒ 现由同一份派生 ⇒ ⇒ 那段落进「区域外」⇒ ⇒ **可诊断**（不再静默丢高位）
  ⇒ ⇒ 迁移指引：下游若硬编码 `ADDR_ITCM_SIZE == 0x10000` ⇒ ⇒ **MUST 改为 16384**
- **`include/cpu/riscv/rv32i_asm_encode.h`**（**L3**）⇒ ⇒ RV32I **指令编码器**
  （header-only · `constexpr`）：`NOP` · `enc_{r,i,s,b,j,u}` · 17 个便捷别名
  ⇒ ⇒ 固件与转储器**共用同一份** ⇒ ⇒ 两份编码器漂移的风险归零
  ⇒ ⇒ ⚠️ **手算交叉校验**（`FirmwareEncoderCrossCheck`）**保留**并且现在校验的是库
- **`tools/rv32i-fw-dump`**（**L4+L5**）⇒ ⇒ RV32I 固件**转储器 / ELF 装载器**：
  `--in <fw.elf|fw.json> --format mem|vh|manifest --out <path>`
  ⇒ ⇒ `manifest`（schema `rv32i-fw-manifest-v1`）携带**入口** + **基址/尺寸** + 逐字的**字节地址**
  ⇒ ⇒ ELF32 + `PT_LOAD` · `.bss`（`p_memsz > p_filesz`）**补零** · **越界 ⇒ exit 3**（禁静默截断）
  ⇒ ⇒ ⚠️ **不解析符号表**（已知边界：`.rela` 在 section 里 ⇒ 静态重定位检查**不完整**）
  ⇒ ⇒ ⚠️ 本二进制 **不链 `examples/**`**（沿用 `rtl-emit-product-tooling` C1 纪律）
- **`include/cpu/pipeline/load_lane_selector.h`** ⇒ ⇒ load 的**字节道（4）/ 半字道（2）选择 +
  符号 / 零扩展**（语义**逐字**迁自 `MemStage`）⇒ ⇒ 因为 `sread` 让 load 数据**晚 1 拍**可用
  ⇒ ⇒ 车道选择 MUST 在 **M2 的下游**做（ADR-069 **V5**）
- **`tests/chlib/test_hazard_unit_stall.cpp`** ⇒ ⇒ `HazardUnit` 的**组件级停顿链真值表**
  （ADR-069 **V12** · 36 断言 / 3 用例）⇒ ⇒ 钉住「检测条件持续 N 拍 ⇒ 停顿 **N+2** 拍」

---

---

## 2026-11-14 — B3 批 · **D-TCM 寄存读 + MEM 数据对齐（A0）**（`memory-timing-contract-2026-11`）

### Changed

- **`riscv::DataTCM` 的读口**（`include/cpu/pipeline/rv32i_tcm.h`）⇒ ⇒ 读口由
  **全组合读**（`aread` · 0 拍）改为**寄存读**（`sread` · **1 拍**）
  ⇒ ⇒ 字节写的「读-改-写」仍用 `aread`（**零改动** ⇒ ⇒ `ch_mem` 无字节使能写 API）
  ⇒ ⇒ 依据：ADR-068（Accepted · V7）· ADR-069（Accepted · 决策 **A0**）
  ⇒ ⇒ **迁移指引**：下游若按「**同拍**读回数据」写的 TB ⇒ ⇒ **MUST 改成「下一拍」**
  ⇒ ⇒ ⚠️ **沿级 read-old 不变**（同址 store→load 的**指令级**语义是 **read-new** ⇒ ⇒ ISA 不变）
- **`Rv32iPipeline` 的 `data_ready`**（`include/cpu/pipeline/rv32i_pipeline.h`）⇒ ⇒ 语义**登记**为
  「**固定 1 拍延迟**（**不是握手**）」⇒ ⇒ **driver 仍恒 1**
  ⇒ ⇒ ⚠️ **本批不实现真反压**（「驱动 0 ⇒ MEM 冻结」属「接 cache」独立立项 ⇒ ⇒ ADR-068 V7 胜出）
- **RV32I 的 load-use 停顿拍数：3 → 4 拍**（每处紧邻 load→use）⇒ ⇒ 固件的
  `load_use_stalls` 基线 **6 → 8** · `non_retired` **21 → 23** · 退休数 **178 → 176**
  ⇒ ⇒ 依据：ADR-069 §2.1（**EX→WB 级数 2 → 3**）· §7.1.1（拍级表）
  ⇒ ⇒ **迁移指引**：下游若锁死这三个数 ⇒ ⇒ MUST 同步更新（**手推值**，非仿真抄值）

### Removed

- **`riscv::MemStage` 的 `mem_read_data`（输入）/ `mem_data`（输出）**
  （`include/cpu/pipeline/stages/mem_stage.h`）⇒ ⇒ 因为 `sread` 让 load 数据**晚 1 拍**可用
  ⇒ ⇒ MEM 级（拍 N+1）**已无**正确数据 ⇒ ⇒ 若仍在那里做车道选择 ⇒ ⇒ 选的是**上一拍**的数据
  ⇒ ⇒ **静默错车道** ⇒ ⇒ load 的**车道选择 / 符号扩展** MUST 迁到 **M2 的下游**
  ⇒ ⇒ 依据：ADR-069 **A0** · §7.2 · **V5**
  ⇒ ⇒ **迁移指引**：下游若驱动 `mem_read_data` 或消费 `mem_data` ⇒ ⇒ **改用**
  `riscv::LoadLaneSelector`（新组件 · `include/cpu/pipeline/load_lane_selector.h` · 语义**逐字**不变）
  ⇒ ⇒ ⚠️ **`MemStage::is_load` 保留**（公开契约，虽已无内部消费者）

### Added

- **`riscv::LoadLaneSelector`**（`include/cpu/pipeline/load_lane_selector.h`）⇒ ⇒ load 的
  **字节道（4）/ 半字道（2）选择 + 符号扩展 / 零扩展**（`LB`/`LH` 符号 · `LBU`/`LHU` 零 · `LW` 整字）
  ⇒ ⇒ 语义**逐字**迁自原 `MemStage` ⇒ ⇒ 组件级双后端覆盖**不缩面**

---

## 2026-11-13 — P8 批 · **运行期 A/B 验证（interpreter vs JIT）移除**

### Removed

- **`Simulator::set_ab_verification()` / `is_ab_verification()` / `ab_verification_`**（`include/simulator.h`）⇒ ⇒
  自 dual-function JIT 重构（`tick_comb` + `tick_seq`）之后，A/B 比对逻辑**从未**重新设计
  ⇒ ⇒ 开启该 flag 只会在每个 `tick()` 打一条 `CHWARN`，**不改变任何行为**
  ⇒ ⇒ 按 Zero-Debt「No dead code」**已删除**（含 `tick()` 里那段 WARN 与两个只为它存在的局部量
  `ab_result_a` / `run_ab_verify`）
  ⇒ ⇒ 依据：ADR-035 **v2.2 · R9** · phase-6 **P8**
  ⇒ ⇒ **迁移指引**：下游若调用 `set_ab_verification(true)` ⇒ ⇒ **直接删掉该调用**
  （它本来就不做任何事）⇒ ⇒ 若依赖 `is_ab_verification()` 返回真值 ⇒ ⇒ 该真值**从来不代表任何比对结果**
  ⇒ ⇒ **残余风险**：运行期**无** interpreter-vs-JIT 双跑校验
  ⇒ ⇒ 缓解 = **golden 测试**（`tests/jit/test_jit_golden.cpp` · 以**手推期望值**逐值断言）+ JIT 默认 ON

---

## 2026-11-13 — R17.2 批 · **RV32I SoC 顶层端口具名**（用户 ⑤ 的原始诉求 · 首个真实消费）

### Changed

- **`Rv32iPipelineTop` 的 32 个顶层端口**（`examples/riscv-mini/src/rv32i_pipeline_top.h`）⇒ ⇒
  产物端口名由 `top_unnamed_input*` / `top_unnamed_output*` 改为 **`top_<C++ 成员名>`**
  （例：`top_ext_clk` · `top_prog_we` · `top_obs_data_addr` · `top_dbg_id_pc`）
  ⇒ ⇒ ⚠️ **端口数量 / 方向 / 宽度 / 顺序全部不变**（顶层 **114** 个端口一一对应）
  ⇒ ⇒ **只改名字** ⇒ ⇒ **行为零变化**（TB 期望值只依赖信号语义）
  ⇒ ⇒ 依据：`port-naming-ratchet` **N2 补遗「首批消化 32 端口」**（R17.2 ·
  architect 裁量闭 R17.1 =「现在做」）
  ⇒ ⇒ **迁移指引**：下游若按 `top_unnamed_*` **序号**硬编码顶层端口 ⇒ ⇒ **MUST 改为按名取**
  （这正是本项的立意 —— 此前写 TB 必须查 port map）
  ⇒ ⇒ ⚠️ **后代冒泡端口仍无名字**（`top_pipeline_*` / `top_itcm_*` / `top_dtcm_*`，**80** 个）
  ⇒ ⇒ **不在本项范围** ⇒ ⇒ 归属后续批次
- **端口命名棘轮基线** ⇒ ⇒ `scripts/verify_port_naming.sh` 的 `EXPECTED_EXEMPT_PORTS`
  **1484 → 1452**（存量未具名端口减 32）⇒ ⇒ `.rddf/checks/port-naming-exempt.tsv` 同步减 32 行

---

## 2026-11-12 — B3 批 · **公开面前置登记**（D-TCM 内存时序 + 固件加载链路 · **未实施**）

### Changed

> ⚠️ **本段是「前置登记」，不是「已发布变更」** ⇒ ⇒ 对应的两个 change **尚未立项**
> ⇒ ⇒ 行为**尚未改变** ⇒ ⇒ 登记的目的是让**下游 TB 提前知道**「什么会变、怎么迁」。

- **`riscv::DataTCM` 读口 + `Rv32iPipeline::data_ready`** ⇒ ⇒ D-TCM 由**全组合读**
  （`aread` · 0 拍）改为**寄存读**（`sread` · 1 拍）⇒ ⇒ MEM 级数据采样相位整体后移
  ⇒ ⇒ `data_ready` 由「恒 `true`」重定义为**反压输入**
  ⇒ ⇒ 依据：`memory-timing-contract` **T1 / T3**（**ADR-069**（**Accepted** · 2026-11-12 ·
  决策 = **候选 ②（A0）**）· **ADR-068**（Accepted））
- **`Rv32iPipelineTop` 的加载端口族** ⇒ ⇒ `prog_addr` 语义由「**字索引**」改为「**字节地址**」
  ⇒ ⇒ 且新增 D-TCM 加载通路（现 `prog_*` **只**接 I-TCM ⇒ ⇒ 有初始化 `.data` 的程序
  **装不进去**）⇒ ⇒ 依据：`firmware-load-chain` **L1–L6**（**未立项**）

⇒ ⇒ **两个 change 立项前**，本段即为下游的**迁移依据**（按旧语义写的 TB / TB 骨架 **会断**）。

## 2026-11-12 — B2 批 · **修 UART RX demo 的两个缺陷**（位反转 + 采样点不缩放）

### Fixed

- **`examples/spinalhdl-ported/uart_rx/uart_rx.cpp`**
  ⇒ ⇒ **D7：解出的字节被位反转**（旧：左移累加 ⇒ 首个采样位被推到 bit7）
  ⇒ ⇒ 线上 LSB first ⇒ 线上 `0x10` ⇒ **解出 `0x08`** · `0x11` ⇒ `0x88` ⇒ ⇒ 改为
  **右移累加 + 新位进 MSB** ⇒ ⇒ 首个采样位落在 bit0
  ⇒ ⇒ **D6：采样点硬编码 `div == 4`**（⇒ 只对 `prescale == 9` 成立 ⇒ 别的 `prescale`
  在**位的前沿**采样 ⇒ 抖动即采错）⇒ ⇒ 改为 `div == (prescale >> 1)`
  ⇒ ⇒ `prescale == 9` 时**行为完全不变**（9/2 = 4）⇒ ⇒ 零回归

### ⚠️ **D7 为什么藏了这么久**（值得记住的一条）

example 自带的 C++ demo 用 **0x5A** 做测试值 ⇒ ⇒ **0x5A 是位回文**
⇒ ⇒ **恰好掩盖**了位反转缺陷 ⇒ ⇒ demo 一直报 PASS。
⇒ ⇒ demo 的测试值已改为 **0x4B**（非回文）⇒ ⇒ 实测：重新注入缺陷后 demo
**FAILURE（Expected 0x4B, got 0xd2）** ⇒ ⇒ **C++ 侧断言现在真有判别力**。
⇒ ⇒ **纪律**：**测试值必须避开对称值**（位回文 / 字节回文），否则实现级的
**位序 / 端序**缺陷会被**恰好**掩盖。

### 顺带修的既有告警

`uart_rx.cpp` demo `main()` 里 10 处 C++ 条件把 `&&` 写成 `&` ⇒ ⇒ 本文件本次被改动
⇒ ⇒ 按 Zero-Debt「改动文件 MUST 零告警」⇒ ⇒ 改为 `&&`（语义等价）。

### 行为变更（非符号移除）

`uart_rx` demo 的 `data` 输出不再位反转、采样点随 `prescale` 缩放。
登记：`.rddf/checks/public-api-surface.md`「行为变更」节 +
`.rddf/checks/decision-request-uart-rx-defects-2026-11.md`。

---

## 2026-11-12 — B2 批 · **修 FIFO demo 的 `full` 门限**（D5 · 两处同改 · 行为变更）

### Fixed

- **`samples/fifo_example.cpp`** + **`examples/spinalhdl-ported/fifo/stream_fifo_example.cpp`**
  ⇒ ⇒ **同型缺陷两处同改**（Zero-Debt）
  ⇒ ⇒ 旧写法 `full = (wr+1 == rd)` 在**完整指针**空间里比较 ⇒ 门限 = `2^(addr_width+1)-1`
  （N=16 ⇒ **31**）⇒ ⇒ **`full` 永不置位** ⇒ ⇒ **第 N+1 次写入起地址混叠**
  （实测：push 20 个后 pop，最老的 4 个已被覆盖丢失）
  ⇒ ⇒ 改为经典方案：**地址位相等 + wrap 位不同** ⇒ **容量 = N**
  ⇒ ⇒ 与 `empty`（`rd == wr`，全部位相等）自洽
  ⚠️ **库组件 `chlib::sync_fifo` 未变**（它一直是对的 —— `tests/chlib/test_fifo.cpp` 断言满态）
  ⇒ ⇒ 缺陷只在**手写 demo** ⇒ ⇒ **不涉及库 API 契约变更**

### 行为变更（非符号移除）

手写 FIFO demo 的 `full` 端口现在会在**真正满时**置位（之前恒 0）。
若曾依赖「`full` 恒 0」，那个依赖本就不成立。
登记：`.rddf/checks/public-api-surface.md`「行为变更」节 +
`.rddf/checks/decision-request-fifo-full-threshold-2026-11.md`（已结案 · 选项 A 落地）。

### 判别力（TB 判据随之**正面放开**）

`tb_fifo_stream_example.sv` 现在正面判 `full` 门限（在途 15 ⇒ 0 · 16 ⇒ 1）
⇒ ⇒ **变异 M5 = 把 `full` 回退成旧公式 ⇒ TB 转红** ⇒ ⇒ **修复承重**（可被判出）。

---

## 2026-11-12 — B2 批 · 第 6 个 TB（fifo_stream）+ **一个实测的实现缺陷**（D5 · 待裁决）

### Added

- **`examples/spinalhdl-ported/fifo/tb_fifo_stream_example.sv`**
  ⇒ **4 场景 / 58 断言 / 27 条 spec-derived** · `RESULT: checks=58 fails=0`
  ⇒ 判据：**顺序保持**（3 元素）· **容量边界**（**15 在途全取回、不丢数据**）·
    **metamorphic R1 置换性**（逐项恒等）+ **R2 `empty` 不变量**（TB 侧在途计数）
- **`.rddf/checks/decision-request-fifo-full-threshold-2026-11.md`**（新）
  ⇒ D5 的**可裁决决策请求单**（三选项 + 建议 + 裁决点）

### ⚠️ 一个**实测**的实现缺陷（D5 · 不在 TB 里固化）

`fifo_stream_example` 的 `full` 用**完整 5 位指针**比较
（`full = (wr+1 == rd)`）⇒ **门限 = 31 个在途**，而内存只有 **16 槽**
⇒ ⇒ **第 16 次写入起地址混叠** —— 实测 push 20 个后 pop，
最老的 4 个（`10 11 12 13`）**已被覆盖丢失**，`full` 从不置位。

⇒ ⇒ **TB 的处置（刻意）**：**不判** `full` 在 15/16 在途处的取值
（16 槽 FIFO 的正确语义可以是 15 或 16 在途 ⇒ **两种正确实现此处也不一致**
⇒ ⇒ 判它 = 固化偶然选择）· 数据完整性断言**限定 ≤ 15 在途** · `full` 只判「≤ 14 在途时为 0」。

⇒ ⇒ **变异自证**（对 DUT 变异）：把 `full` 改成 **4 位地址比较**（= 更正确的实现）
⇒ ⇒ TB **仍然全绿** ⇒ ⇒ 证明 TB **不锁死**当前实现的门限；
另 3 条变异（读地址偏移 / `empty` 粘住 / 写地址偏移）**各自转红**。

### 期望源口径订正（原清单写错了接口）

原清单写「缺 **ready/valid** 握手」⇒ ⇒ **实测接口是
`din/push/pop/dout/empty/full`**（`stream_fifo_example.cpp:28-34`）⇒ ⇒ **没有 ready/valid**
⇒ ⇒ 判据对象改为 **push/pop + empty/full**。

---

## 2026-11-11 — B2 批 · 自查纠偏：metamorphic 判据的「标注不实」

> 用户要求「检查已完成的示例是否都通过测试、是否符合预期目标」⇒ 做了全量自查（清缓存强制重编译）。

### 通过性（清缓存 · 全量重编译）

5 个 verified **全部通过**：`counter`(54) · `counter_simple`(768) · `pwm`(13) ·
`gpio`(9) · `quadrature`(7) ⇒ **无「命中旧缓存」的假绿**。

### ❌ 自查发现的实质问题：**metamorphic 判据 3/5 标注不实**

| TB | 原宣称 | 实际 | 处置 |
|---|---|---|---|
| `counter_simple` | 「周期 256」 | 第二轮**又断言绝对值** `== n`（依赖第一轮期望） | ✅ **改为记录第一轮实测值**再比 ⇒ 真相对（768 checks） |
| `counter` | 「静止性 / clear 后重建」 | 两者都是**绝对判据**（期望写死） | ✅ 新增**场景 7：逐拍相对判据** `enable=1⇒+1 / =0⇒不变`（40 拍确定性伪随机）⇒ 54 checks |
| `gpio` | （无） | **缺** | ✅ 新增**场景 G：自反性「输入恒定 8 拍 ⇒ 中断恒 0」**（无状态依赖）⇒ 9 checks |
| `pwm` | 「256 拍高电平数 == duty」 | 真相对 | ✅ 无需改 |
| `quadrature` | 「正转 N 后反转 N 回原点」 | 真相对 | ✅ 无需改 |

### 两次「写错的判据」及其否决理由（都写进登记文档留档）

1. **`counter` 的「区间 Δ == enable 拍数」**：实测 `delta=20 beats=19` ⇒ **边界差 1**
   （`base` 采样与第一个 `posedge` 的先后无法稳定约定）⇒ 改为**逐拍比较相邻值**
   （无基准值依赖）。
2. **`gpio` 的「一次跳变 ⇒ 恰好 1 拍脉冲」**：实测 `pulse_count=0` ⇒
   与本 TB 前面的场景状态**强耦合**（同步链相位不确定）⇒ 改为**自反性判据**。

### 严格 flags 继续抓 TB 自身缺陷（已修）

`%Warning-IMPLICITSTATIC`（`integer` / `logic` 在 `begin/end` 块里声明）·
`%Warning-WIDTHEXPAND`（`integer` vs 8/16 位）—— 共 3 处。

### 验证

清缓存全量：5 verified 全绿（54 / 768 / 13 / 9 / 7）· `--self-test` 5 投毒各自红 +
还原复绿 · 5 pending（`--budget=5`）

---

## 2026-11-11 — B2 批 · 第 5 个 TB（quadrature_encoder）+ 一条期望源边界裁决

### Added
- **`examples/spinalhdl-ported/quadrature_encoder/tb_quadrature_encoder_example.sv`**
  ⇒ **语义级**判据（不逐拍抄中间值）· `RESULT: checks=7 fails=0`
  ⇒ 复位=0 · 正转 2 周期 ⇒ 幅值 8 · **metamorphic：反转 2 周期回原点** ·
    正转 1 周期 ⇒ 幅值 4 · **Z 上升 ⇒ 清零** · `a_sync/b_sync` = 2 拍延迟

### 一条期望源边界裁决（**重要**）
首版按 `count_up`/`count_down` 的**公式**推出「`11→10` 是 +1」，**实测是 -1**。
⇒ ⇒ 判定：正交编码器的规范只保证**幅值**（一周期 = 4 计数）与**方向名**（CW/CCW），
**「CW 对应 +1 还是 -1」是计数器的符号约定 ⇒ 属 `impl-contract`**
⇒ ⇒ TB 改为**符号无关**的判据（`(pos - base) mod 65536 ∈ {+m, -m}`）+ metamorphic
（正转 N 后反转 N 回原点 —— 与符号无关）⇒ ⇒ **不硬判符号**，理由写进登记文档。
⇒ ⇒ 这是「期望源分级」的一次**真实应用**：不是所有能从实现推出来的量都该硬判。

### 严格 flags 再抓两条 TB 自身缺陷（已修）
- `%Warning-PINMISSING`：**inline 后代的 4 个输出也是顶层端口** ⇒ TB 未连
  （`top_enc_unnamed_output*`）⇒ 已补。
- `%Warning-WIDTHEXPAND`：`integer`（32 位）与 16 位 `position` 混用
  ⇒ task 参数改 `[15:0]`，`pos0` 改 `logic [15:0]`。

### 验证
- E5：**5 项 verified**（counter 14 · counter_simple 512 · pwm 13 · gpio 8 ·
  quadrature 7）+ **5 项 pending**（`--budget=5`）· `--self-test` 全绿

---

## 2026-11-11 — B2 批 · P1 期望源独立性（消除循环论证）

> 来源：`@metis` 审查指出「**期望表用实现表达式书写 = 转录不是推导** ⇒ 循环论证」。

### Added
- **`.rddf/checks/examples-rtl-expectations.md`** —— **可审阅的期望登记**：
  每个 DUT 一节 = 上游参考（**SpinalHDL Scala 原文**，逐字转录）· 「输入序列 → 期望输出」表 ·
  推导前提（impl-contract）· **metamorphic 判据** · **首次跑红记录**。
  ⇒ ⇒ TB 只写 `EXPECT-SRC: .rddf/checks/examples-rtl-expectations.md#<anchor>`，
  **不再**把被测 `.cpp` 当出处。
- **期望分两级**（TSV 的 `spec_checks` 列）：
  **spec-derived（强）** = 上游 Scala / 外部规范；**impl-contract（弱）** = 延迟/拍数/tie-off。
- **护栏新判据**（`verify_examples_rtl_sim.sh`）：
  - `EXPECT-SRC:` 缺失 ⇒ 红
  - `EXPECT-SRC:` **指向 `.cpp`** ⇒ 红（转录实现 = 循环论证）—— 判别力实测 ✓
  - `status=verified` 但 `spec_checks < 3` ⇒ **软告警**（impl-contract only：只能防漂移，
    不能证明符合规范）⇒ 不硬判是因为 `gpio_example` 的上游偏离**待裁决**。

### metamorphic 判据（相对判据 · 不依赖绝对值）
- `counter_simple`：**周期 256**（`v[n] == v[n+256]`）⇒ 512 拍（前半绝对 · 后半相对）
- `pwm`：**256 拍内高电平数 == duty**（只依赖「counter 跑满 0..255」+ `pwm = en ∧ (counter < duty)`）
- `counter`：**静止性**（`enable=0 ∧ clear=0` 区间内值恒定）+ **clear 后重建**
- `gpio`：**静止性** + **屏蔽性**（`interrupt_enable=0` ⇒ 恒 0）

### ⚠️ 一条实质发现（已登记，待裁决）
**`gpio_example` 的 C++ 实现与上游 Scala 语义不同**：

| 维度 | 上游 Scala | 被测 C++ |
|---|---|---|
| 同步级数 | **1 级** | **2 级** |
| 边沿判定 | **单 bit**（`io.pin` 是 `Bool`） | **8 位逐位**（非零即中断） |
| 端口 | `pin` / `interrupt` / `value` | 多出 `output_enable` / `interrupt_enable` + `output_reg` 锁存 |

⇒ ⇒ 该 TB 的期望源只能标 `impl-contract`（`spec_checks=0`）⇒ ⇒
**待裁决**：是有意扩展还是移植缺陷？在裁决前 TB 的作用是**防静默漂移**。

### 严格 flags 的即时收益（实测）
去掉 `-Wno-fatal` 后立刻抓到 TB 自己的 `%Warning-IMPLICITSTATIC`
（`integer` 在 `begin/end` 块里声明）⇒ ⇒ 已改到 module 级。
**这就是「无 `-Wno-fatal`」的判别力证明**。

### 验证
- E5：4 项 verified 全绿（counter 14 · counter_simple **512** · pwm **13** · gpio 8）+ 6 项 pending 放行
- `--self-test`：基线绿 + 5 投毒各自红 + 还原复绿
- `EXPECT-SRC → .cpp` 投毒 ⇒ 红 ✓
- 4 条其它护栏全绿

---

## 2026-11-11 — B2 批 · 护栏判别力加固（metis 审查后的 P0/P2 项）

> 来源：`@metis` 审查「B2 剩余 6 项该继续还是调整」⇒ 结论**先调整**（护栏目前没有判别力）。

### Fixed（P0 · 护栏本身）
- **`--self-test` 之前根本没实现**：脚本接受该参数但**没有分支** ⇒ 会静默跑完整 check
  ⇒ ⇒ Acceptance「投毒必红」**悄悄满足不了**。现实现 **5 条投毒**，各自可判红：
  ① 删 TB 的 `RESULT` 行 ② `checks=0` ③ `REGISTERED_TARGETS` 与实际行数不符
  ④ `status=verified` 但 TB 缺失 ⑤ `status=pending` 未放行 ⇒ 基线绿 + 5 投毒全红 + 还原复绿。
- **护栏从不读 `status`**（`pending` 行只要 TB 能打 `RESULT` 就转绿 = 「缺失=失败」的静默旁路）
  ⇒ ⇒ 现在 `pending` **必红**；`--allow-pending --budget=<N>` 是**唯一**的过渡放行形态
  （**真跳过**，标注「已放行但未验证」；预算 MUST 单调下降，缺 `--budget` 直接红）。
- **`checks > 0` 太弱**（删到 1 条断言仍绿）⇒ ⇒ 清单新增 `min_checks`（运行时下界）
  + `scenarios`（语义场景数，`counter_simple` 是 **1 场景 × 256 拍**，不是 256 个语义）
  + `spec_checks`（外部规范支撑的断言数，`>=3` 才算真正 verified —— **当前全为 0，待 P1**）
  + `kind`（`target` / `dut`）。
- **无 TIMEOUT** ⇒ ⇒ 加 `timeout ${TB_TIMEOUT:-120}`（挂死 TB 会拖死 `pr-verilator-fast`）。
- **登记数锚点**：清单加 `# REGISTERED_TARGETS: 10` ⇒ ⇒ 删一行即红（防静默缩面）；
  数据行为 0 ⇒ **exit 2**（fail-closed）。
- **`-Wno-fatal` 让宽度错位只 warning ⇒ 绿** ⇒ ⇒ 去掉它（仓内 `verify_hierarchical_rtl.sh`
  的 R1 早有「禁 `-Wno-fatal`」纪律）。
- **产用卫生产物**（`--emit-hygiene`）：它**不带** blanket `lint_off` ⇒ ⇒ 宽度问题真的报出来
  （实测：**9 个 example 的卫生产物 `--lint-only` 全部零告警零错误**）。
- **CI 缓存补 `~/.cache/cpphdl/rtl_sim`**：之前只缓存 `verilator` ⇒ ⇒ **E7 在 CI 完全失效**
  ⇒ ⇒ 每个 PR 冷编译 10 个 TB（metis：「按本地判会悄悄满足」）。
- **E8 的 `--check` 在 `BUILD_DIR` 缺失时静默 exit 0** ⇒ ⇒ 改为 **exit 2**（fail-closed）；
  `apply` / `dry-run` 仍允许缺 build。

### Removed（P2 · AI slop 清理）
- **删「同线相等」断言**（`tb_counter_example` / `tb_counter_simple_example` /
  `tb_gpio_example`）：两者在产物里是 `assign A = B;` 的**同一条线** ⇒ ⇒ 断言**恒真**
  ⇒ 零信息量，且把「inline 后代复制出同名端口」这个**实现产物**固化成契约。
  ⇒ ⇒ 端口存在性由「编译通过」保证。
- **注明 `$isunknown` 的局限**：本 runner 下 Verilator 把 X 优化成已知值
  ⇒ ⇒ 它对「未驱动」**无判别力**（真正的 X 判据在 E1 ⑤ 的内容判据）⇒
  保留它是为对齐 E3 的「TB MUST 断言 `!==x`」约定，并在 TB 注释里写明。

### 验证
- E5：严格模式 **6 红 4 绿**（pending 必红）· `--allow-pending --budget=6` **绿** ·
  预算收紧到 5 ⇒ 红 · 缺 `--budget` ⇒ 红
- `--self-test`：基线绿 + **5 条投毒各自转红** + 还原复绿（仓内 TB 完好）
- 3 个 examples 护栏全绿

---

## 2026-11-11 — B2 批（E1 契约判据 + E4 名单 + E5 护栏 + E7 缓存 + 首个手写 TB）

### Added
- **`tests/test_rtl_emit_contract.cpp`**（**E1** · 28 断言 / 5 用例）：只保留 C5 的 F1–F8
  **没有**的部分 —— 跨进程确定性 · 产物结构（`module`/`endmodule` 配平 · **端口数 ==
  manifest 的顶层端口数**）· **「按名驱动」的机械证据**（改 manifest 端口名 ⇒ TB
  **编译失败**）· **产物变异 ⇒ TB 必红** · **X 检查**。
  ⚠️ **端口口径**按 2026-11-11 用户裁决 **A**（`ports[]` = 全部节点端口）⇒ 比的是
  「顶层端口数」⇒ ⇒ 判别力**只**能来自**含子组件**的设计（单组件设计里两者恰好相等
  ⇒ ⇒ 变异恒绿 ⇒ 实测踩中）。
- **`.rddf/checks/examples-rtl-sim-targets.tsv`**（**E4**）：首批 10 项逐条登记
  （target · source · component · **emitter** · tb · status · **「缺什么」**）。
- **`scripts/verify_examples_rtl_sim.sh`**（**E5**）：TB 存在 → 编译通过 → 跑过 →
  断言**非空**（以**运行时证据** `RESULT: checks=<N> fails=0` 且 N>0 判定 ⇒ ⇒
  **禁**自研 Verilog 静态分析器）⇒ ⇒ **缺失 = 失败**（不跳过）。
- **E7 缓存**：key = SHA-1(产物 + TB + flags + verilator 版本 + **TB 名**）⇒ ⇒
  落在 `~/.cache/cpphdl/rtl_sim/<key>/`（**独立目录** ⇒ 不与既有后端缓存冲突）
  ⇒ ⇒ 实测 **6.2s → 0.23s**（命中）⇒ ⇒ 命中仍**验证产物存在**（缺失 ⇒ 重编译）。
- **10 个 `emit_rtl_*` target**（方案 3，用户裁决）：每 example 一个 ⇒ ⇒ 护栏有
  「产物从哪来」的**唯一**答案 ⇒ ⇒ example 源码**零改动**。
- **首个手写 TB** `examples/spinalhdl-ported/counter/tb_counter_simple_example.sv`
  ⇒ ⇒ **256 拍逐拍检查**（自由运行 +1 计数器，含 8 位回绕）
  ⇒ ⇒ `RESULT: checks=256 fails=0`。

### Fixed
- **E7 的缓存 key 用错了**：key 用了**路径**而不是**内容** ⇒ ⇒ 改了 TB 的**内容**
  但路径不变 ⇒ ⇒ key 不变 ⇒ ⇒ **命中旧缓存** ⇒ ⇒ 跑的是**旧 TB**
  （实测：改 gpio 的手推表后仍「命中缓存」⇒ ⇒ 护栏说绿、其实验的是旧版本）
  ⇒ ⇒ 改为**内容哈希**（产物 + TB 各自 sha1）⇒ ⇒ 判别力实测：
  改 TB 内容 ⇒ **不**命中（重新编译）✓

### Fixed / 口径（实测踩出来的）
- **Verilator 把 X 优化成已知值** ⇒ 「制造 X 看断言转红」**不可能成立**
  （`8'bx` 在 `--x-assign unique` / `--x-initial unique|fast|0` 的**全部**组合下
  `$isunknown` 都是 false；未驱动的 output 也当 0）⇒ ⇒ E1 ⑤ 改为**内容判据**。
- **复位释放必须避开 posedge 采样竞态**：在 `@(posedge clk)` 之后**同一时刻**拉低
  `rst` ⇒ 该沿的 `always_ff` 看到**新值** ⇒ ⇒ 复位拍被吃掉 ⇒ ⇒ 计数从 2 开始
  （手推 1、实测 2）⇒ ⇒ 改在 **`negedge`** 释放。
- **「跳到第 N 拍再查一次」的 task 是错法**：期望值按「第 n 拍」写、task 内却只等
  **1** 拍 ⇒ ⇒ 期望值与拍数**错位**（实测 `fails=6`）⇒ ⇒ 改**逐拍检查**。

### 验证
- ctest **263/263 PASS** · 12 条护栏全绿 · examples **28/28**
- E5 护栏：首批 10 项中 **1 项 verified**（`counter_simple_example`）· 其余 9 项
  **红**（TB 缺失 = 失败）⇒ ⇒ **因此 E6（CI 接线）还不能做**

---

## 2026-11-11 — B2 批（E2 测试台骨架 + E8 锚点单一更新入口）

### Added
- **`--emit-tb-stub`**（`examples-rtl-sim-coverage` **E2**）：`tools/cpphdl-emit-rtl`
  额外产出 `<out>/tb_<module>_stub.sv` —— **只发骨架**：
  端口清单注释块（来自 manifest）· 端口信号（输入 tie-off）· DUT 实例化 ·
  时钟/复位驱动 · VCD 开关 · **留空的激励/断言位**（`// TODO:`）。
  ⚠️ **为什么只发骨架**：激励与期望值是**领域知识**（UART 波特率 / AXI 握手 /
  PWM 占空比表）⇒ ⇒ 自动生成只能产出「编译通过但什么都没验」的 TB。
  新增 `include/rtl_emit/tb_stub.h` + `src/rtl_emit/tb_stub.cpp`（库侧，可复用）。
- **收尾约定**：补完的 TB MUST 打印 `RESULT: checks=<N> fails=0`
  —— 运行护栏（E5）按该行判红绿（**不靠退出码**：`$finish` 恒返回 0）。
- `scripts/update_test_count_anchors.sh`（**E8**）：**一次命令同步 5 个计数锚点**
  （`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` /
  `DUAL_BACKEND_PARITY_PAIRS` / `EXAMPLES_TEST_SOURCES`）· `--check`（CI 用）·
  `--dry-run`。⚠️ **只同步、不推导** —— 锚点本身是「静默缩面」的防线，必须留在
  文件里可 review；计数一律**复用既有脚本的口径**（不重算，避免第二套实现）。

### 口径（实测发现，已在代码注释登记）
- **manifest 的 `ports[]` ⊋ 产物的顶层端口表**：manifest 收全部
  `type_input`/`type_output`（含**子组件的有 driver input**）⇒ ⇒ 后者在扁平化后是
  **内部 wire**。TB 骨架因此需要过滤：
  `role ∈ {clock,reset}` ∪ `dir == output` ∪ `is_top_io`
  （与 F3 的端口契约对齐）。⚠️ 不过滤 ⇒ Verilator 报
  `Instance attempts to connect to 'X', but it is a variable`（实测踩中）。
  ⚠️ `openspec/specs/rtl-emit-portability/spec.md` **未规定** `ports[]` 的范围
  ⇒ ⇒ 「manifest == 产物端口表」这条判据**当前不成立**（B2 的 E1 需据此调整）。

### 测试
- `tests/test_rtl_tb_stub.cpp`（**22 断言 / 5 用例**）：只连顶层端口（内部 wire
  不得连线）· 骨架不含实际断言 · 收尾 `RESULT` 行 · 时钟/VCD 骨架 · 确定性（无时间戳）
- **判别力自证**：去掉顶层端口过滤 ⇒ 判据 1 转红 ✓（还原后重建复绿）

---

## 2026-11-11 — C6 返工（B1 验收 BLOCKER-1 + 4 项判据子项）

> 来源：`.rddf/reviews/b1-batch-verify-2026-11.md`（B1 验收 **不通过**）⇒ 修完再复审。

### Fixed
- **BLOCKER-1：剪枝误剪「仍被引用」的字面量 ⇒ 卫生产物无法编译**
  （实测：RV32I **扁平 + 层次化双双** `Can't find definition of variable`，exit=1；
  最小复现 = **一句 `select()`**）。
  **根因**：剪枝曾按「使用者**类型**」一刀切（假设 `op`/`mux`/`bitsupdate` 都内联常量）
  ⇒ ⇒ 实际 `print_mux` **按名字引用**、`print_binary_op` **只内联 RHS**
  ⇒ ⇒ 前提是假的。
  **修法**：新增 `is_literal_referenced_by(user, lit)` —— **逐使用者、逐位置**
  判定「文本里会不会出现这个名字」，与各 `print_*` 的实现对齐
  （`binary` 的 rhs · `concat` 两侧 · `rotate`/`bit_sel`/`bits_extract` 的 rhs ·
  `mux`/`bitsupdate` 不内联 · 不发射的 `op` 路径）。
- **剪枝的三条「非图边引用」保护**（每一条都是实测踩出来的）：
  ① 模块端口；② `body_epilogue`（跨 module 实例连接）+ **`port_drives_node` 的目标名**
  （驱动重定向）；③ **端口 `assign` 的终点 driver**（`print_logic` 的 walk 终点）。
- **walk 逻辑统一**：`print_logic` 的 output / input 分支与剪枝原先**各写一份**
  ⇒ ⇒ 三处**不一致**（input 只穿透未命名 proxy · output 穿透全部 · 重定向 proxy 停在自身）
  ⇒ ⇒ 抽出 `port_driver_endpoint()`，**三处共用** ⇒ 从此不会漂移。
- **子组件输入端口可剪**：扁平化后它是**内部 wire**（不是模块端口）⇒ ⇒ 无消费者时
  其声明与驱动 `assign` 都是死代码（实测 RV32I 最后 6 个零引用全是这一类）。

### Changed（判据补齐 · 全部仅在 `emit_hygiene` 开启时生效）
- **C6-③ 复位写法规范化**：`if (!reset) q <= next; else q <= INIT;`
  ⇒ ⇒ `if (reset) q <= INIT; else q <= next;`（逐拍语义等价，分支互换）
  · 两处：`emit_always_ff` 与 `print_reg` 的「无 next」分支。
- **C6-④ `lint_off` 收窄**：卫生模式下**不发**任何 blanket `lint_off`
  ⇒ ⇒ 用**显式 size cast**（`N'(expr)`）把隐式的宽度扩展/截断写成意图
  （新增 `hygiene_cast()`，接入 `print_binary_op` / `print_proxy` /
  `print_logic` 的 output+input 分支 / mem 读口复位值）
  ⇒ ⇒ **RV32I 的 23 条宽度告警归零**（19 `WIDTHEXPAND` + 4 `WIDTHTRUNC`）。
- **C6-① 补 `default_nettype wire`**：`` `default_nettype `` 是**编译指令**
  ⇒ ⇒ 宏状态**跨文件延续** ⇒ ⇒ 不恢复会让后续 include 的文件里所有隐式线网报错
  ⇒ ⇒ 文件末尾恢复（**每文件一次**，与头部 `none` 配对）。

### 护栏（C5）
- **F1 改为「两段式基线」且靶改为卫生产物**：段① 原样 lint（基线）· 段② 剥掉
  `lint_off` 后仍绿。⚠️ 原 F1 跑**默认产物**，其隐含前提「工具设计恰好无宽度告警」
  已破 —— 而**默认产物在真实设计上必然有 23 条宽度告警**（那正是 blanket 要盖的东西）
  ⇒ ⇒ 「剥掉 blanket 后干净」对默认产物是**不可满足**的判据。
- **F7 的 M4 从空操作改为真判定**（旧实现 `if 绿; then : # 只记录; fi` ⇒ 两条分支都不失败）
  ⇒ ⇒ 投毒 = 用 `lint_off` **盖住一条真实宽度告警** ⇒ 剥掉后 F1-b **必红**。
- **F8 新增「无未声明引用」**（`--undeclared-refs` · **不依赖 verilator**）
  ⇒ ⇒ BLOCKER-1 的**直接**判据，与 lint 门互为兜底。
- 工具自带设计加入 **mux 选字面量**形态 ⇒ ⇒ F8 成为 BLOCKER-1 的**常驻回归靶**。

### 验证
- **RV32I 卫生产物（扁平 + 层次化）**：零引用 **0** · 恒等直通 **0** ·
  **未声明引用 0** · verilator 告警 **0** · `--lint-only` **exit=0**
  （返工前：扁平/层次化均 `exit=1`，≥12 处 `Can't find definition`）
- **默认路径逐字节不变**（扁平 + 层次化的 RV32I 产物与 B1 前基线 `diff` 为空）
- **行为等价**：同一 testbench 驱动 `flat_std.v` 与 `flat_hyg.v`
  ⇒ ⇒ **200 拍 × 107 个输出端口逐拍完全一致**
- **判别力自证（3 条变异各自转红，还原后重建复绿）**：
  M1 恢复「mux 内联」⇒ 用例 5 红 · M2 去掉链上 proxy 种子 ⇒ 用例 6 红 ·
  M3 不发 `default_nettype wire` ⇒ 用例 7 红
- `tests/test_rtl_emit_hygiene.cpp` **38 断言 / 7 用例**

---

## 2026-11-11 — C6 产物卫生（`emit_hygiene` 开关）

### Added
- **`EmitOptions::emit_hygiene` / `HierarchyEmitOptions::emit_hygiene`** —— 产物卫生开关
  （`rtl-emit-product-tooling` **C6**）⇒ ⇒ **默认 `false`** ⇒ ⇒ **默认路径产物逐字节不变**
  （实测：RV32I SoC 的层次化产物与改动前**逐字节相同**）。
  ⚠️ **为什么 MUST 默认 off**：「层次化产物逐字节不变」这条 AC **只在**该开关默认 off 时成立。
  CLI 侧：`tools/cpphdl-emit-rtl --emit-hygiene`。
- 开启后做四件事（**全部可判别**，C5 的 **F8** 判据）：
  1. **`` `default_nettype none ``** + **确定性**元数据头
     （⚠️ **时间只进 manifest** ⇒ ⇒ 产物**不含时间戳** ⇒ ⇒ 仍然确定性）；
  2. **不发 blanket `lint_off`** ⇒ ⇒ 产物必须**自身** lint 干净
     （那两条 `WIDTHEXPAND` / `WIDTHTRUNC` 豁免不再靠一条全局注释盖住）；
  3. **剪零引用信号**（**不动点**：`dead(N) ⟺ 纯组合类型 ∧ N 的全部使用者也 dead`）
     ⇒ ⇒ 一趟做不到（实测：层次化路径一趟剩 **156** 个）⇒ ⇒ 不动点后扁平产物**归零**；
     ⚠️ 含**字面量内联**特例（`print_op` 把常量内联成 `5'h0` ⇒ 图里「有使用者」
     但**文本里是死的** ⇒ ⇒ 用「users 全死」规则永远剪不掉这类）；
  4. **proxy 恒等直通**（只被转发的 proxy 与零引用信号一并剪掉）。
  ⚠️ **两条保护 MUST NOT 剪**：① **模块端口**（外部可观测面）；
  ② 出现在**实例连接文本**（`.port(net)`）里的名字 —— 那是**跨 module** 的连接
  ⇒ ⇒ 图里**看不到这条边** ⇒ ⇒ 剪掉会**静默断线**（本项有专门的判别性用例）。

### Changed
- **无**（默认路径零变化 ⇒ ⇒ 既有 golden / 快照 / Verilator 缓存全部不受影响）。

### 已知残留
- ~~层次化产物仍有 12 个零引用 `ch_in`~~ ⇒ ⇒ **已于同日返工中消除**（见上方
  「C6 返工」条目：子组件输入端口在扁平化后是内部 wire ⇒ 无消费者即可剪；
  模块端口由 `view_.ports` 保护，不受影响）。

---

## 2026-11-11 — B1 批（端口命名地基 · N1 / N2 / N3 / P1 / C4 / C1 / C3 / C5）

### Added
- **`tools/cpphdl-emit-rtl`** —— **库 + 薄 CLI** 的 RTL 发射器（C1）。
  ⚠️ **形态**：`ch::rtl_emit::run_emit_cli()` 是**库**（`include/rtl_emit/cli.h`）⇒ ⇒
  用户在自己的可执行文件里**登记**自己的设计 ⇒ ⇒ 退出码 / 失败语义**全仓一致**；
  本仓的二进制只是**一个使用者**（+ 自测载体）⇒ ⇒ **MUST NOT** 链 `examples/**`。
  ⚠️ **退出码（fail-closed）**：**0** 成功 · **1** 运行失败或**存在诊断** · **2** 用法错误
  ⇒ ⇒ **任何异常都不得返回 0**。
- **`include/rtl_emit/manifest.h`** —— 端口清单（manifest）的**参考实现**
  （capability `rtl-emit-portability` 的 schema `rtl-emit-manifest-v1`）：
  10 个字段 + `diagnostics[]` + JSON 序列化 ⇒ ⇒ **端口按名字排序** ⇒ ⇒ **确定性**。
- **`scripts/verify_port_naming.sh`** —— 端口命名的**棘轮**护栏（N2）：
  product 侧（`include/**` + `examples/**`）逐端口判定 · 存量 **1484** 条登记在
  `.rddf/checks/port-naming-exempt.tsv` ⇒ ⇒ **债只许减不许增**。
  ⚠️ P1 额外判「**标识符 == 显式名字串**」⇒ ⇒ 框架**无反射** ⇒ ⇒ 运行期唯一存活的
  是**显式命名串** ⇒ ⇒ manifest 的 `cpp_member` 只能是它。
- **`scripts/verify_flat_rtl_emit.sh`** —— 扁平产物的**产物级**护栏（C5）：
  F1 剥掉 blanket `lint_off` 后重 lint · F2 确定性 · F3 顶层端口集 == 清单 ·
  F4 无悬空顶层输入 · F5 无自赋值死逻辑 · F6 backend 产物 == 产品产物（**当前不适用**）。

### Changed
- **显式命名的端口**的 Verilog 名**绕开** eval-list 序计数器（N3）⇒ ⇒ 端口名
  **对图的无关改动稳定** ⇒ ⇒ 「按名引用」的外部资产（TB / wrapper / 文档）不再**静默失配**。
  ⚠️ **零 churn**：现有端口**全部未具名** ⇒ ⇒ 产物**逐字节不变**（实测）。
  ⚠️ 冲突判定是**端口作用域**的局部判定（点名报告 + 退回计数器拿唯一名）⇒ ⇒
  **不**拒绝整份设计。

### Fixed
- ⚠️ **端口名冲突的误报**（N3 实施期实测）：输出端口的框架默认名是
  **`unnamed_output`**（不是 `unnamed_input`）⇒ ⇒ 第一版判据漏了它 ⇒ ⇒ 多个
  `unnamed_output` 被误判成「显式名」⇒ ⇒ 日志刷出假 ERROR ⇒ ⇒ 被
  `verify_example_test_wiring.sh` 的「跑但报错 ≠ 通过」判据抓到 ⇒ ⇒ 已修。

---

## 2026-11-11 — `rtl-emit-manifest-schema-2026-11`（B1 批 · C4 · 纯规格）

### Added
- **端口清单（manifest）schema `rtl-emit-manifest-v1`** —— 新 capability `rtl-emit-portability`
  的第一条 Requirement（change `rtl-emit-manifest-schema-2026-11`）。
  字段（10 个，零缺失）：`name` / `dir` / `width` / `role`（`clock`·`reset`·`data`）/
  `driven` / `effective` / `owner` / `is_top_io` / `cpp_member` / `semantic`（v1 恒 `null`）。
  - ⚠️ **`driven`（**节点级**「是否被消费」）与 `effective`（**功能级**「是否产生可观测行为」）
    是两个独立字段** —— 「有连线但无功能」（标准样例 = `ext_clk`：接到 `pipeline.io().clk`，
    而流水线内对 `io().clk` 零消费者）这一类**单布尔表达不了**。
  - ⚠️ `is_top_io` 的筛选是**消费方的选择**，MUST NOT 成为发射器的**默认行为**。
  - **库代码零改动** ⇒ ⇒ **端口面、端口顺序、命名规则一字未改**。

### Changed
- **无**（本 change 只新增规范，不改任何既有 Requirement）。

---

## 2026-11-11 — `rv32i-dead-component-consolidation`（B0 批）

### Removed
- **`riscv::ForwardingUnit`**（`include/cpu/pipeline/rv32i_forwarding.h`）——
  零交付路径消费者 + 独有语义为空集（WB 档无覆盖 · `id_reg_read` 死输入）。
  改用仓内权威的 `riscv::HazardUnit`（已接入真实流水线）+ `chlib::ForwardingMux`。
- **`riscv::HazardDetectionUnit`**（`include/cpu/pipeline/hazard_detection_unit.h`）——
  零交付路径消费者 + 其 MEM 级 load-use 检测点在流水线里**永不触发**。改用 `riscv::HazardUnit`。
- **`riscv::HazardUnitComplete`**（`include/cpu/pipeline/rv32i_hazard_complete.h`）——
  零交付路径消费者 + 2 个死输入 + 3 档语义；唯一存在理由是 parity 夹具。改用 `riscv::HazardUnit`。

> ⚠️ **这是显式批准的覆盖缩面**（用户 2026-11-11 批准）：
> `DUAL_BACKEND_PARITY_PAIRS` 290→284 · `DUAL_BACKEND_PARITY_TOTAL` 66→65 ·
> `VERILATOR_E2E_TOTAL` 77→76 · `CTEST_TOTAL` 257（增删相抵）。

### Changed
- **`ch::build_hierarchical_name()` / `ch::Component::name()` 的子路径拼接不再按父路径
  的「字面值」剥离路径段**（`node-name-prefix-consistency` P1）。唯一受影响的情形：
  根组件的 name 为空（归一成 `"unnamed"`）⇒ ⇒ 其子组件的 `name()` 从裸局部名
  （`"kid"`）变为带父前缀（`"unnamed.kid"`）⇒ ⇒ **按 `name()` 精确匹配裸局部名的下游
  代码 MUST 更新**；常规路径（父名非空）**逐字节不变**。
  ⚠️ **已登记代价**：空名与用户真名 `"unnamed"` 在 `name()` 上**永久不可区分**
  ⇒ ⇒ 彻底解决须另立 item。
- **顶层 RTL 端口表（RV32I SoC）：顶层 input 8 → 7**（`rv32i-dead-component-consolidation` C8）。
  `mem_is_load` 的装配点补上 driver ⇒ ⇒ 它不再是「**无 driver 的** input」⇒ ⇒ 按契约
  不再出现在顶层端口面。**行为零变化**（该路在流水线里永不触发）。
  下游若按端口**数量/序号**硬编码 ⇒ ⇒ MUST 改为**按名**取。

### Fixed
- **`riscv::Rv32iAlu` 的 SLTU 是无符号比较**（此前 `bits<31,31>(sub_result)` 取的是
  **结果位**而非**借位位**）⇒ ⇒ `0 <u 0xFFFFFFFF` 曾得 **0**（期望 1）。
- **`sanitize_verilog_name` 的关键字表补全为 IEEE 1800-2017 保留字全集（246 词 ·
  verilator 实测）**（`port-naming-ratchet` N3）。此前 `bit` / `time` / `event` / `table`
  等**合法 C++ 成员名会产出非法 Verilog**（`logic bit;` ⇒ 语法错误）。
  **实测对现网产物零影响**（8585 个标识符中 0 个与关键字完全相等）。

---

## 2026-10-15 — `verilator-hier-input-flattening-fix`

### Fixed
- **`VerilatorBackend` now propagates driven submodule `ch_in` ports
  end-to-end.** `codegen_verilog.cpp::print_header` previously flattened
  driven submodule `ch_in`s (anything with `inputimpl::driver() != nullptr`,
  e.g. `sub.io().x <<= some_wire`) to top-level Verilog `input` ports that
  nothing drove. The matching `print_logic` switch had no `type_input`
  branch, so there was no `assign` to feed the driver value into the
  Vtop field. Verilator initialised those ports to X (=0 after the
  `initialize()` reset pulse), silently disabling every `ch_in` below
  the top component. After the fix:
  - `print_header` filters out driven inputs from the top-port list.
  - `print_decl` declares them as internal `logic` (via `emit_signal_decl`).
  - `print_logic` adds a `type_input` branch that walks the unnamed-proxy
    chain and emits `assign <in> = <driver>;` (mirroring the `type_output`
    branch).
  - `VerilatorBackend::emit_sim_main_postlude` skips them in
    `set_input_Vtop` / `get_field_ptr_Vtop` (the Vtop field does not
    exist), and `build_port_access_table` does not add them to
    `port_access_` so `sync_inputs_to_vtop` will not try to write them.
  JIT already handled this correctly (`src/jit/jit_ir_gen_lnode_io.cpp:31-46`).
  This brings the Verilog codegen path into parity with JIT semantics.

### Resolved (was a known limitation of `verilator-issue-25-fix`)
- The `verilator-issue-25-fix` entry below mentioned that
  "RVALID / RDATA readback via `data_map_` returns 0" and was tracked
  under issue #25 / option A in the Oracle audit. That symptom was
  actually the same hierarchical-input bug, not a separate issue #25
  register-propagation problem: in `test_axi_lite_verilator_e2e.cpp`,
  `slave.io().awaddr <<= io().awaddr` etc. flatten `slave.io().awaddr`
  to a top-level `input` port the testbench never drives, which then
  propagates through to `rvalid`/`rdata` via the `always_ff` busy
  latch. With the codegen fix, the AXI4-Lite WriteReadReg0ThroughBackend
  fixture now asserts `rvalid == 1 && rdata == 0xDEADBEEF` as a real
  REQUIRE, and the RV32I 3-instruction parity fixture runs
  `perf_instructions == 12` on both interpreter and verilator (was 0).

### AGENTS.md
- New VERILATOR BACKEND RULE: hierarchical input driver MUST be emitted
  by codegen. The four-site contract is now enforced (filter, declare,
  assign, backend skip). Reflects the actual root cause of the
  previously-tracked symptom.

---

## 2026-09-23 — `verilator-issue-25-fix`

### Fixed
- **`VerilatorBackend::eval_sequential` performs a 2-step clock toggle** so
  Verilator's `VlClockSig`/`__Vclklast__` edge detection fires
  `always_ff @(posedge clk)` blocks. The clock Vtop field is written
  directly via the new `clock_field_ptr_` (NOT round-tripped through
  `data_map_`); `sync_inputs_to_vtop(exclude_clock=true)` skips clock/reset
  on the input pass, and `sync_outputs_from_vtop()` skips clock/reset on
  the output pass (they are infrastructure, never user-visible). Before
  the fix, `always_ff` blocks never fired — counter-style regressions
  read 0 even though `eval()` was called, AXI4-Lite `awready`/`wready`/
  `bvalid` combinational handshakes did not propagate to `data_map_`, and
  sequential `rdata` reads returned 0. After the fix, the e2e tier
  (`test_verilator_e2e_harness`, `test_axi_lite_verilator_e2e`) passes with
  `REQUIRE` assertions, and TC-07 depth=1000 verilator runs at
  ~580 ticks/sec (was ~34 ticks/sec in the broken baseline). Also fixed
  `emit_sim_main_postlude` (`src/core/verilator_backend.cpp`) to use the
  codegen's `get_verilog_name(node)` instead of `cpp_safe_name(node->name())`
  — the codegen applies a `_N` uniqueness suffix that `lnode->name()`
  does not carry, and without the fix the generated accessor code had
  `&v->top.slave.unnamed_input` (with literal dots) which verilator
  rejected as a hard compile error.

---

## 2026-09-22 — `verilator-perf-three-way`

### Fixed
- **`get_literal_str` masks literal value to target width.**
  `src/codegen_verilog.cpp::verilogwriter::get_literal_str` (single-arg
  overload, `src/codegen_verilog.cpp:142-166`) now masks `value` to
  `width` bits before emitting the SystemVerilog `<width>'h<hex>` literal.
  Previously, the function trusted `lit.bv_.size()` (the reported width)
  but emitted the raw `lit.bv_.words_[0]`, which `bitvector::operator=`
  does not mask (`include/bv/bv_assign.h:60-70`). Constructs like
  `ch_uint<8>(999)` therefore reported `width=8` while carrying 999, and
  the codegen emitted `8'h3e7` — a hard SystemVerilog syntax error
  (`Too many digits for N bit number`). Affected the three-way perf
  benchmark TC-07 (XOR chain) at `depth=1000`, where hundreds of
  intermediate `ch_uint<8>` literals produced 744 verilator errors and
  broke the Verilator compile. After the fix, TC-07 depth=1000 compiles
  cleanly and the Verilator row reports `34.54 ticks/sec` (was 0.00).
  `width >= 64` path is preserved (`ADR-035` wide-signal rejection
  caps port widths at 64; any wider literal would have been rejected
  upstream).

### Added
- **`perf_three_way` ctest entry** for CI-friendly three-way perf
  smoke tests. Runs TC-07 (XOR chain depth=10/100/1000) and TC-08
  (register chain) via `perf_tests --tc=07 --tc=08 --report=json` in a
  subprocess-isolated execution context (F2 perf subprocess isolation).
  TIMEOUT 360s, LABELS `perf;verilator`. The full `--all` perf suite
  remains available via the `perf_tests` ctest entry (TIMEOUT 1800).
  See `tests/benchmark/CMakeLists.txt:103-128`.

### Test coverage
- **`tests/test_verilator_three_way.cpp`** (391 lines, 12 test cases
  / 28 assertions, all PASS) covers:
  - Boundary values: `ch_uint<8>(1)` → `8'h1`, `ch_uint<8>(0)` → `8'h0`,
    `ch_uint<8>(255)` → `8'hff`, `ch_uint<8>(256)` → `8'h0` (mask drops
    high bit), `ch_uint<8>(999)` → `8'he7` (the regression case).
  - Multiple widths: 8, 16, 32, 64.
  - `print_concat` path (concatenation RHS literal).
  - `zext<32>` path (zero-extend output literal).
  - Random fuzz: 100 trials of random `(width, value)` pairs asserting
    no `'<width>'h<overflow-hex>` literal is emitted.
  - TC-07 end-to-end codegen for depth=10/100/1000.
  - Real `verilator --lint-only` integration (skipped if verilator not
    on PATH).

---

## 2026-09-21 — `adr-035-phase-3-complete`

See `openspec/specs/verilator-backend-e2e/spec.md` and
`openspec/specs/jit-llvm-compat-tests/spec.md` for the archived
specifications.

---

## 2026-09-22 — `axi4lite-verilator-e2e` (Gap F2 closure)

### Added
- **`tests/test_axi_lite_verilator_e2e.cpp`** (268 lines, 2 test cases /
  9 assertions) closes Gap F2 from the `verilator-perf-three-way`
  review: `examples/axi4/axi4_lite_example.cpp` runs only through the
  interpreter — no VerilatorBackend e2e coverage existed for any AXI
  class. Two test cases:
  - `AxiLiteTopPortAccessSnapshot`: VerilatorBackend compiles an
    `AxiLiteTop` fixture (wraps `AxiLiteSlave<32,32,4>` via
    `ch::ch_module`), dlopens `libVtop.so`, and verifies
    `port_access_` is populated with all 17 AXI4-Lite IO signals
    (10 inputs + 7 outputs + clock + reset).
  - `WriteReadReg0ThroughBackend`: dispatches through Simulator +
    VerilatorBackend, performs a write transaction (AW + W →
    `reg0 = 0xDEADBEEF`) and a read transaction (AR → R), and logs
    `RVALID` / `RDATA` for nightly inspection.

### Known limitations carried forward (issue #25)
- ~~**`RVALID` / `RDATA` readback via `data_map_` returns 0 even though
  the generated Verilog has pure `assign top_slave_unnamed_output =
  top_slave_mux_select_1;` (combinational).** Originally Oracle
  audit (C12) suggested this would propagate; in practice it does
  not, indicating issue #25 extends beyond `always_ff` reg updates to
  the **entire `sync_outputs_from_vtop` path**. Strong evidence that
  the VerilatorBackend eval-after-input-sync sequence does not
  refresh wire outputs. Resolution tracked under
  `verilator-issue-25-fix` (proposed next change, option A in the
  Oracle audit).~~ **Resolved 2026-10-15 by
  `verilator-hier-input-flattening-fix`**: the symptom was actually the
  hierarchical-input flattening bug (driven submodule `ch_in` ports
  became top-level input ports that nothing drove). Once the codegen
  emits `assign` for those ports, `RVALID` / `RDATA` propagate normally
  through the existing `sync_outputs_from_vtop` path. No changes to
  the sync machinery were needed.
- ~~Test case 2 uses `INFO(...)` only for the readback values; no
  `CHECK` is asserted on `RVALID` / `RDATA` until the underlying
  Verilator eval-eval-sync issue is fixed.~~ **Resolved 2026-10-15**:
  `test_axi_lite_verilator_e2e.cpp::WriteReadReg0ThroughBackend` now
  asserts `REQUIRE(rvalid == 1)` + `REQUIRE(rdata == 0xDEADBEEF)`.

### Test invocation
- Tagged `[verilator][e2e][axi4lite][m5]`. PR matrix (no verilator
  binary) SKIPs both cases via the standard `tool_available("verilator")`
  gate. Nightly Verilator CI (`.github/workflows/ci.yml`) runs them
  for real.

### Files
- `tests/test_axi_lite_verilator_e2e.cpp` (new)
- `tests/CMakeLists.txt` (+5)

---

## 2026-11-09 — 用户可见变更载体上线（`public-api-remove-visibility`）+ `chlib-dtor-composability-2026-11`（含 2026-10-15 以来的一次性回填）

> ⚠️ **本条是「载体机制」上线**（issue #28 的处置）：本仓的用户可见变更此前**只**
> 记录到 **2026-10-15** ⇒ ⇒ 而此后 **122** 个 change 已归档（截至 2026-11-09 实测 ⇒
> `ls openspec/changes/archive | awk 'substr($0,1,10)>="2026-10-16"' | wc -l`）⇒ ⇒ **破坏性变更对
> 下游不可见**（真实后果：下游 ChipForge 在 2026-11-08 才发现
> `ch_state_machine::is_built()` 已被移除 ⇒ ⇒ 编译失败 ⇒ ⇒ 上游 issue #28）。
> ⇒ ⇒ **机制**（R1）：**每个归档 change MUST 携带一行「用户可见变更」**
> ⇒ ⇒ 载体 = 归档件的 `## 用户可见变更` 段 + 本文件（变更级摘要）
> ⇒ ⇒ **符号级**明细 = `.rddf/checks/public-api-surface.md` 的
> 「已移除 / 已改名的公开符号」一节。

### Removed（**破坏性** · 跨仓下游 MUST 迁移）

- **`chlib::ch_state_machine` 的 15 个死 / 误导 API**（ADR-050 D2/D3 · `c7b0b28`）：
  `is_built()` · `on_exit` / `exit_action` · `on_entry` / `entry_action` ·
  `then()` / `next_state_on_exit()` / `has_exit_transition()` · `state_changed` ·
  `tick_state()` · `CH_STATE_MACHINE` / `CH_STATE` / `CH_STATE_MACHINE_BUILD` 宏 ·
  `state_def::parent`（+ `friend`）。
  ⇒ ⇒ **改名**：`current_state()` → **`entry_state()`**（旧名返回**编译期** entry
  ⇒ ⇒ 运行时状态用 `current_state_uint()` / `is_in()`）。
  ⇒ ⇒ **符号级迁移指引** = `.rddf/checks/public-api-surface.md` 的移除登记表。
- **`get_lnode` 的「无约束通用入口」②**（ADR-053 决策 C）：改用 bundle 自带的
  `impl()`（约束偏序下**恒胜** ⇒ ⇒ 爆炸半径 0）。
- **`include/cpu/cache/*_stub.h`**（pass-through stub 族 · ADR-037 · 2026-10-20）：
  改用 `i_cache_{sync,async}.h` / `d_cache_{sync,async}.h`。
- **`bundle_concat` / `bundle_slice_view`**（ADR-043 · 2026-10-22）：两者当时均为
  **静默失效**（前者字段不在位布局里、后者根本不切片）⇒ 改用 bundle **字段直连**
  （ADR-042 之后字段是一等节点）。迁移指引见 `.rddf/checks/public-api-surface.md`。
- **`conditional_reg_assign`** → **改名** `conditional_assign`（ADR-051 · 2026-10-30）：
  旧名暗示「只对寄存器」，而输出端口同样需要条件化。
- **cache wrapper 的死数据 / 死配置面**（ZERO-DEBT · phase-6 **P9** · 2026-11-09）：
  `include/cpu/cache/d_cache_write_buffer.h` 的 `WriteBufferEntry` / `WriteBufferConfig`，
  `include/cpu/cache/i_cache_prefetch.h` 的 `prefetch_data` / `prefetch_addr` /
  `prefetch_valid` / `PrefetchConfig` ⇒ ⇒ **零消费者**的死数据 ⇒ ⇒ 下游若引用 MUST **自建**；
  ⇒ ⇒ 两个 wrapper 的 `__io` 签名与**可观测行为不变** ⇒ ⇒ **真 FIFO 写缓冲 / 真预取 = 独立立项**。
  迁移指引见 `.rddf/checks/public-api-surface.md`。

### Added

- **`chlib::ch_state_machine` 的「可组合形态」**（ADR-067 · `chlib-dtor-composability-2026-11`）：
  新增第三模板实参 `chlib::dtor_detection`（默认 `automatic` ⇒ **既有用户零改动**）
  ⇒ ⇒ `dtor_detection::explicit_only` 的析构为 `noexcept` ⇒ ⇒ **该类型可作
  「有虚析构的类」的按值成员**（修掉下游的编译失败）⇒ ⇒ 检出改走
  **显式 `check_unresolved()`（可捕获）+ 析构期终止兜底（fail-closed）**。
- **`chlib::ch_state_machine::contrib()` / `resolve_hold()` / `resolve_or()`**
  （ADR-050 D4）：状态守卫贡献 API（`include/chlib/state_machine.h`）。

### Deprecated（**尚未移除**）

- `ch_bool` / `port<ch_bool>` 上的 `&&` / `||`（ADR-036）⇒ ⇒ 改用 `&` / `|`；
  ⚠️ **移除窗口 = 日历锁：最早 2027-04-17**。

### Changed（契约层）

- `chlib::conditional_block` 的析构 MUST 为 `noexcept(false)`
  （ADR-051 · `chlib-conditional-semantics`）⇒ ⇒ **「析构非 `noexcept` 的类型」
  MUST NOT 作为「有虚析构的类」的按值成员或基类**（ADR-067 决策 ④）。
- `chlib::ch_state_machine` 的析构期检出 MUST 可捕获（ADR-050 D5）⇒ ⇒ **默认形态
  逐字保留**；「可组合形态」的检出 MUST 是 **fail-closed** 的（ADR-067 决策 ②）。
- **stream 组合子的 ready 语义**（下游若依赖旧行为 MUST 复核）：`stream_demux` 的 ready
  方向改为**消费端 ⇒ 上游**（ADR-056 · 2026-11-01，与 `stream_mux` 对称）· `stream_fork`
  同步语义为 `input.ready = AND(各输出 ready)`（ADR-057 · 2026-11-01；
  ⚠️ 2026-12-16 ADR-091 D3.6 dated 订正：`synchronous=false` 已改为真异步，
  不再是建图期响亮拒绝）· 组合子的 ready **所有权**形态 = ADR-054（2026-10-31 修订）。
- **`stream_width_adapter` 重写**（ADR-064 · 2026-11-03）：三族 adapter 的语义与
  命名对齐（详见 `.rddf/checks/chlib-naming-honesty-registry.md`）。
- **节点命名 / 归属策略**（ADR-059 · 2026-11-02）：生成的 Verilog 中**子模块端口名**
  与节点归属按「构造作用域」修正 ⇒ ⇒ 依赖**旧生成名**的下游脚本需要复核。

---

## Format

Entries are reverse-chronological. Each entry may have sections:
**Added**, **Changed**, **Deprecated**, **Removed**, **Fixed**,
**Security**. The opening line of each entry is the date and the
OpenSpec change name (or external release tag if no change is in
flight).
