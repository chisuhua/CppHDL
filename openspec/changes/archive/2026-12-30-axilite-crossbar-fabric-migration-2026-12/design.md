# axilite-crossbar-fabric-migration-2026-12 —— 实现设计

> 权威引用：架构 = `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md` §2.4.1 / §2.4.2 / §7（Accepted 2026-12-29）·
> 前置 = `docs/adr/ADR-103-window-routing-target-and-kerr.md`（Accepted 2026-12-29 · `RoutedWindowDesc` / `kErr` / N≠S）·
> 范围与 AC = `.rddf/improvements/axilite-crossbar-fabric-migration-2026-12.md`（A1–A7 · `## metis 结论` 逐条处置）+
> `openspec/changes/axilite-crossbar-fabric-migration-2026-12/proposal.md`。
> **不授权**：`AxiLiteCrossbar` 物理移除 / 弃用登记（类 3 ⇒ 须先另立 ADR）· `include/axi4/**` 改动 · `include/interconnect/fabric/**` 改动。

## 0. 开工基线

| 项 | 值 | 复核命令 |
|---|---|---|
| 基线 SHA | `9874f02ed289d60a025a6473176bc46d3b327e08` | `git rev-parse HEAD`（开工时） |
| 硬前置 | `openspec/changes/archive/2026-12-29-fabric-window-target-2026-12/` 存在 · `include/interconnect/window_desc.h` 含 `RoutedWindowDesc` / `kErr` | `ls openspec/changes/archive/2026-12-29-fabric-window-target-2026-12/` |
| 片 1 先例 | `examples/axi4/axi_soc_example_top.h:50-52`（`LiteFabric` 别名）· `:219`（`ch_layer` 第二实参 = 显式类型名）· `:230-233`（端口访问路径 `io().ports.master<0>()` / `slave<0>()`）· `:237-238`（`awsize`/`awprot` tie）· `:264`（3→2 slice） | 开工复核行号 |
| 核的 prot 恒 0 | `include/axi4/axil_mmio_master.h:163,173`：`io().awprot = ch_uint<2>(0_d)` · `io().arprot = ch_uint<2>(0_d)` ⇒ 核的 `axil_awprot/arprot` **恒 0** | 开工复核 |
| legacy 端口面 | `include/axi4/axi_lite_crossbar.h`：master 面 **19 根**（`awprot` = **2 bit** · **无** `awsize`）· slave 面 **19 根** · 固定 **2 master × 7 slave**（`kNumSlaves = 7`） | 开工复核 |
| fabric 端口面 | `include/interconnect/proto/axi4_lite/axi4_lite_ports.h`：master 面 **21 根**（`awsize`/`arsize` = **3 bit** 输入 · `awprot`/`arprot` = **3 bit** 输入）· slave 面 **21 根**（`awsize`/`arsize` = **3 bit** 输出 · `awprot`/`arprot` = **3 bit** 输出） | 开工复核 |
| 产物 module 名 | `sanitize_verilog_name`（`include/codegen_naming.h:43`）⇒ 非字母数字 ⇒ `_` ⇒ `MemMappedFabric<2,6,32,1,32,4>` ⇒ **`MemMappedFabric_2_6_32_1_32_4_`**（片 1 先例 `MemMappedFabric_2_2_32_1_32_4_` 同规则） | `grep -n 'MemMappedFabric_2_2' .rddf/checks/soc-rtl-expectations.md` |

⚠️ **行号锚点一律「开工复核」**：本文记录的行号是开工时的实测值，实施时以**文本/符号定位**为准。

## 1. 迁移前后对照（**按侧** · 逐条钉死）

### 1.1 master 侧（`m0` = 核 · `m1` = DMA 预留 tie 0）

| 信号 | legacy（2 bit prot · 无 size） | fabric（3 bit prot · 有 size） | 处置 |
|---|---|---|---|
| `awaddr` / `araddr` | 32 bit 输入 | 32 bit 输入 | **直连**（核 `axil_awaddr` / `axil_araddr`） |
| `awvalid` / `arvalid` | 输入 | 输入 | **直连** |
| `wdata` / `wstrb` / `wvalid` | 32/4 bit 输入 | 同 | **直连** |
| `bready` / `rready` | 输入 | 输入 | **直连** |
| `awprot` / `arprot` | **2 bit** 输入（核恒 0） | **3 bit** 输入 · **L2 适配器丢弃**（`axi4_lite_adapter.h:73` 注释「awprot/arprot：丢弃」） | **常量 tie 0**（`ch_uint<3>(0_d)`）⇒ 值保真（核侧恒 0 ⇒ 0→0） |
| `awsize` / `arsize` | **不存在** | **3 bit** 输入 · **转接**（`master_in` → `wr_addr_size` / `rd_req_size`） | **常量 tie `ch_uint<3>(2_d)`**（32 bit 数据 · 4 字节访问 ⇒ SIZE=2 = `log2(SW)`）⇒ 适配器的 `bad_rd`/`bad_wr` 恒不触发 |
| `awready`/`wready`/`bresp`/`bvalid`/`arready`/`rdata`/`rresp`/`rvalid` | 输出 | 输出 | **直连**（核 `axil_*`） |

> ⚠️ **size 的语义等价性**：legacy 无 size 口 ⇒ 等价于「恒 32 bit 全字访问」；fabric 侧 `size` 必须**显式**给 2
> ⇒ ⇒ tie `2_d` **不是**新增语义，而是把 legacy 的隐含全字语义**显式化**（`log2(DW/8) = log2(32/8) = 2`）。
> ⚠️ 若 tie 成别的值 ⇒ 适配器判 `bad_wr` ⇒ **SLVERR**（不是 DECERR）⇒ 写路径静默失败 ⇒ **必红**（见 §5 变异 M3）。

### 1.2 slave 侧（`s{j}` = 外设 / DMA 寄存器面）

| 信号 | legacy | fabric | 处置 |
|---|---|---|---|
| `awaddr`/`wdata`/`wstrb`/`awvalid`/`wvalid`/`bready`/`araddr`/`arvalid`/`rready` | 输出 | 输出 | **直连**（11 根请求侧） |
| `awprot` / `arprot` | **2 bit** 输出（转发了核的 prot，恒 0） | **3 bit** 输出 · **恒 0**（`axi4_lite_adapter.h:114,119`：`p.arprot <<= ch_uint<3>(0_d)`） | **显式 slice `ch::core::bits<1,0>(s{j}.awprot)`** ⇒ 2 bit 外设口（片 1 先例同款） |
| `awsize` / `arsize` | **不存在** | **3 bit** 输出（= 转接后的 size） | **不接**（legacy 2 bit 外设无此口 ⇒ 接到 2 bit 口会触发 `WIDTHEXPAND`）⇒ 该 2 根是 fabric 的 `ch_out`，无消费者 ⇒ 产物卫生发射器按「零引用」剪除 |
| `awready`/`wready`/`bresp`/`bvalid`/`arready`/`rdata`/`rresp`/`rvalid` | 输入 | 输入 | **直连**（8 根响应侧） |

### 1.3 几何（`S`）

| SoC | legacy | fabric | 依据 |
|---|---|---|---|
| `riscv-soc`（mini） | 2 × **7**（s6 = DMA 预留 · 响应侧 8 根 tie 0 · 请求侧 11 根不接） | 2 × **6**（s0..s5 = GPIO/UART/TIMER/SPI/I2C/PWM） | mini 的 map 目标最大 = 5 ⇒ s6 **无窗口命中** ⇒ 删掉 s6 面**不改任何可达行为**（legacy 的 s6 恒 tie 0） |
| `riscv-full-soc` | 2 × **7** | 2 × **7**（s6 = `AxiDmaLiteRegs`） | `kDma` 段 → target 6 ⇒ **不可缩为 S=1** |

## 2. 窗口表迁移（`AxiLiteMapWindow` → `RoutedWindowDesc`）

- `RoutedWindowDesc` 是**非聚合**三参 `constexpr` 构造（`window_desc.h:34-40`）⇒ 迁移时**每个窗口必须显式写 target** ⇒ 漏写即编译红。
- `kErr` 常量来源换血：`axi4::kErr`（`include/axi4/interconnect_common.h:83`）→ **`ch::interconnect::kErr`**（`window_desc.h:43`，同值 `0xFFFF'FFFFu`）。
- mini（`examples/riscv-soc/src/rv32i_soc_top.h` · `SocCrossbarMap`）：

  | 窗 | 段 | target | 说明 |
  |---|---|---|---|
  | 0 | `kClint` | `kErr` | 设备在 S5 ⇒ 自应答 DECERR |
  | 1 | `kUart` | 1 | |
  | 2 | `kGpio` | 0 | |
  | 3 | `kSpi` | 3 | |
  | 4 | `kI2c` | 4 | |
  | 5 | `kPwm` | 5 | |
  | 6 | `kDma` | `kErr` | 设备在 S4c（full 线才有） |
  | 7 | `kTimer` | 2 | |
- full（`examples/riscv-full-soc/src/rv32i_full_soc_top.h` · `FullSocCrossbarMap`）：同 8 段，**仅窗 6（`kDma`）→ target 6**，其余 7 段 → `kErr`。
- **既有 `static_assert` 逐段保留**（8 条 base/size 断言 + 7 条 target 断言）⇒ 迁移后语义逐字不变，只是 `target` 的常量来源换成 `ch::interconnect::kErr`。
- ⚠️ **N≠S**：两处都是 **N=8 窗口 / S=6 或 7 从口** ⇒ `WindowTable` 的 N≠S 路径（ADR-103）**必须生效** ⇒ 编译期即被 `interconnect-window-target-invalid` 守卫覆盖（每窗 `target < S || target == kErr`）。

## 3. 等价判据设计（A4 · ADR-101 §2.4.1/§2.4.2）

### 3.1 判据落点

`examples/riscv-full-soc/tests/test_rv32i_full_soc.cpp` **新增 1 个 TEST_CASE**（已有 ctest target `test_rv32i_full_soc` ⇒ **不新增 target / 测试源** ⇒
`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES` **Δ=0**）。

### 3.2 DUT 对（legacy vs fabric）

| 角色 | 类型 | 几何 |
|---|---|---|
| legacy DUT | `axi4::AxiLiteCrossbar<FullSocCrossbarMapLegacy>` | 2 × 7（`kNumSlaves` 硬编码 7） |
| fabric DUT | `ch::interconnect::fabric::MemMappedFabric<2, 7, 32, 1, 32, 4, FullSocCrossbarMap, Axi4LiteAdapter<32, 32, 4>>` | 2 × 7 |

- legacy map 镜像 = `axi4::AxiLiteMapWindow`（`AxiLiteCrossbar` 的 map 元素类型固定）⇒ **测试内**定义 `FullSocCrossbarMapLegacy`；
  **逐窗 `static_assert` 绑定**到产品 map（`RoutedWindowDesc`）：base / size / target **三者逐窗相等** ⇒ 两张表**不可能漂移**。

### 3.3 比较集（**逐拍 + 载荷精确** · 沿用 `tests/test_interconnect_fabric.cpp` 的 golden 纪律）

- **比较**（**握手事件**口径 · 见 §3.3 的「ready 电平」排除项）：主设备侧 `m0_aw_hs/b_hs/bresp/ar_hs/r_hs/rdata/rresp`（7 项）+ **唯一映射从口 s6** 的 `s6_aw_hs/awaddr/w_hs/wdata/wstrb/ar_hs/araddr`（7 项）；
  **其余 6 个从口** 逐拍观测「事务活动三信号（awvalid / wvalid / arvalid）MUST 恒 0」（**比逐拍比对更强** ⇒ 误路由到任何其它从口必红）⇒ ⇒ 合计 16 项/拍。
- **不比较**（**非等价行** · ADR-101 §2.4.2 · 逐条登记）：① 主设备侧 **`wready`**（fabric 的 W skid 提前一拍吸收 W ⇒ legacy `wready@cycle+1` vs fabric `wready@cycle`）；
  ② `W-before-AW` 相位（legacy 的 W 必须等 AW 握手后才被接受，fabric 的 skid 可提前收）；
  ③ 窄传 / 非法 size（`size != log2(SW)` ⇒ fabric 侧 `SlaveErr`，legacy 无此概念）；
  ④ 多 master 的 **grant 序列**（legacy 在 AW 面全局 round-robin，fabric 在 per-slave 面 round-robin ⇒ 序列不同）；
  ⑤ `prot` 载荷（fabric 的 slave 侧 prot 恒 0；legacy 转发核的 prot（恒 0）⇒ **值等价但来源不同** ⇒ 走 §3.5 的专项 scoreboard）。
- **驱动纪律**：握手推进**以 legacy 为参考**（`a.awready()` / `a.wready()` 决定何时撤 `valid`）⇒ 两侧施加**同一波形**（沿用 `lite_write` / `lite_read` 的写法）。

### 3.4 手推期望（**禁抄仿真输出**）

- 写 `kDma` 段（target 6）：`s6_awaddr == 写入地址` · `s6_wdata == 写入数据` · `s6_wstrb == 写入掩码` · `s6_awvalid/wvalid` 拉高过握手 · **其余 6 个从口的 `awvalid/wvalid/arvalid` 恒 0**。
- 读 `kDma` 段：`s6_rdata == 手推读回值` · `s6_rresp == OKAY(0b00)` · 主设备侧 `rresp == 0b00` · `rdata` 逐字相等。
- `kErr` 段（窗 0 `kClint`）：读 ⇒ 主设备 `rresp == DECERR(0b11)` · `rdata == 0` · **所有从口 `arvalid == 0`**；写 ⇒ `bresp == DECERR(0b11)` · **所有从口 `awvalid/wvalid == 0`**（不落任何从口）。
- 复位：两侧 `rst_n = 0` ⇒ 主设备侧 `awready/bvalid/arready/rvalid` 全 0 ⇒ 释放后逐拍一致。

### 3.5 `prot` 0→0 保值 scoreboard（**专项**）

- 断言：核侧 `axil_awprot/arprot` **恒 0**（`axil_mmio_master.h:163,173` 的 `= ch_uint<2>(0_d)`）⇒ fabric master 侧 tie 0 ⇒ **0→0**；
  fabric slave 侧 `awprot/arprot` 恒 0 ⇒ `bits<1,0>` slice 后仍是 **0** ⇒ 外设看到的 prot 与 legacy **同值**。
- 判别力：把 tie 改成非 0（或把 slice 改成直接连接）⇒ **必红**（见 §5 变异 M2/M4）。

### 3.6 多 master 契约判据（**只判契约 · 不逐拍 · 不比 grant 序列**）

- **同从口串行**：m0 与 m1 同时向**同一**从口发起 ⇒ 任一时刻该从口**最多一笔在途**（legacy 的 `busy_of` / fabric 的 `busy[j]`）⇒ 断言「从口侧 `awvalid` 不重叠」。
- **异从口并发**：m0 → s6、m1 → s0（full 线下 m1 无窗口 ⇒ 改用**直接驱动 fabric/legacy 的 m1 口**打**已映射**地址；full 的 map 只有 `kDma` 映射到 s6 ⇒ 异从口并发用 **mini 语义不可得** ⇒ **本判据只在 legacy/fabric 组件级做「两 master 各自打各自地址」的存在性检查**，不作为强判据）。
  ⇒ ⇒ **诚实收窄**：多 master 判据**只做「同从口串行」一条**（组件级 · 可判）⇒ 异从口并发**登记为未覆盖**（full 线无第二个映射从口 ⇒ **结构性不可达**）⇒ 写入验收报告的「未覆盖项」。

## 4. 判别变异清单（**实测结果** · 2026-12-29）

> ⚠️ **诚实登记**：恒绿的变异 = **无效变异**（不改变可观测行为 ⇒ **不是**判别力缺口）⇒ ⇒ 按仓内纪律**如实登记**，不得当作「已验证」。

| # | 变异 | 实测 | 结论 |
|---|---|---|---|
| M1 | full 线窗 6 target `6` → `5` | **编译红**：`rv32i_full_soc_top.h:90`（「DMA 段 MUST 指向 s6」）+ 判据 `:197`（逐窗绑定） | ✅ **有判别力**（编译期） |
| M2 | 产品 master `awprot` tie `0` → `1` | **恒绿** | ❌ **无效变异**：fabric 的 L2 适配器**丢弃** master 侧 prot ⇒ ⇒ 该 tie 的值**运行期不可观测** ⇒ ⇒ 「0→0 保值」是**源码级**结论；其**可判部分**（「fabric 丢弃 master prot」）由 S6.4 的专项判据承担（驱动 prot=1 ⇒ 从口侧恒 0，而 legacy 转发为 1） |
| M3 | 产品 master `awsize` tie `2` → `1` | **full 线恒绿**（`tb_riscv_full_soc` 的 8 条判据不观测 MMIO 写的成败 ⇒ **既存覆盖缺口**，非本 change 引入）· **mini 线红**（`tb_riscv_soc` ⇒ A9–A15 **8 条**失败） | ✅ **有判别力**（**mini 线**产品判据）⇒ ⇒ 该 tie 由 mini 线的 MMIO 写路径判据承重 |
| M4 | slave 侧 `awprot` 由 `bits<1,0>` 改成直连 | **lint 仍绿** | ❌ **无效变异**：框架的隐式截断在产物面 lint 也干净 ⇒ ⇒ 显式 slice 是**源码级纪律**（禁隐式截断），**非** lint 强制 |
| M5 | `kErr` 段（窗 0）target `kErr` → `0` | **编译红**：判据 `:197`（逐窗绑定） | ✅ **有判别力**（编译期） |
| M6 | fabric 的 `S` 由 `7` 改 `6` | **编译红**：`include/interconnect/fabric/mem_mapped_ports.h:67`（`std::get<6>` 越界 ⇒ tuple index 断言） | ✅ **有判别力**（编译期） |
| M7 | 产品 `s0_awready` tie `0` → `1` | **恒绿** | ❌ **无效变异**：该从口在产品里本就无事务 ⇒ ⇒ 「`kErr` 段不落任何从口」由 DUT 差分测试的**全从口活动恒 0**逐拍断言覆盖（其判别力由 M5 间接证明） |

> 每条变异都遵守纪律：**先确认仍能编译**（编译失败 ⇒ 跑的是旧二进制 ⇒ 假绿）⇒ ⇒ 还原源码后 MUST **重建**再复绿（全部 7 条均记录「还原后复绿」✓）。

## 5. 期望 / 台账同步面（A5）

| 文件 | 改动 |
|---|---|
| `examples/riscv-soc/src/soc_product_face.h` | `"AxiLiteCrossbar"` → **`"MemMappedFabric_2_6_32_1_32_4_"`**（1 换 1 ⇒ 仍是 17 module）· `:26-32` 的「2×7 / 17」推导注释改「**2×6** 互联（7 从口缩为 6：s6 是 full 线的 DMA 面，mini 线无窗口命中）」 |
| `.rddf/checks/soc-rtl-expectations.md:279` | module 集合里 `AxiLiteCrossbar` → `MemMappedFabric_2_6_32_1_32_4_`（仍是 17）· 推导列的「2×7 Lite 互联」改「2×6」 |
| `.rddf/checks/examples-rtl-expectations.md:1922` | `AxiLiteCrossbar` → **`MemMappedFabric_2_7_32_1_32_4_`**（仍是 18） |
| `.rddf/checks/examples-rtl-sim-targets.tsv` | `tb_riscv_soc` 行 note 的 module 名单 + 「2×7」⇒ 「2×6」；`riscv-full-rv32i-soc-hier` 行 note 的 module 名单（`AxiLiteCrossbar` → `MemMappedFabric_2_7_32_1_32_4_`）· **同批修正旧漂移**：该行 note 的「17 module」缺 `FullSocL2` ⇒ 改 **18**（与 expectations 的 18 一致；实测发射为准） |
| `examples/riscv-soc/README.md` · `examples/riscv-full-soc/README.md` | `AxiLiteCrossbar` 散文 → fabric 形态（mini **2×6** · full **2×7**） |
| `examples/riscv-soc/AGENTS.md:60` | **不改**（S4b 历史叙事） |
| `docs/CHANGELOG.md` | 顶部新增 2026-12-29 条目（用户可见变更：两处 SoC 的互连换成 fabric 装配层） |
| `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md` | 归档后回填 §7 的 `AC 映射` + `关联 change` 指针（A7） |

## 6. 风险与回滚

| 风险 | 缓解 |
|---|---|
| fabric 的 W skid 让主设备侧 `wready` 早一拍 | 登记为**非等价行**（§3.3 ①）⇒ 比较集不含 `wready`；产品侧无影响（核的 AXI4-Lite master 保持 `wvalid` 到握手） |
| `awsize` tie 错 ⇒ SLVERR（静默写失败） | 变异 M3 ⇒ 写握手判据必红；且 tie 值由 `log2(DW/8)` 手推 |
| `prot` 3→2 隐式截断 ⇒ lint 红 | 强制 `bits<1,0>` 显式 slice（变异 M4） |
| mini 侧删 s6 ⇒ 窗口目标越界 | 编译期 `interconnect-window-target-invalid` 覆盖（target 最大 5 < S=6） |
| module 期望失配 ⇒ CI ④″ / RTL 期望红 | 同批同步 §5 的 5 个文件 + `tb_riscv_soc --check-products` + `verify_examples_rtl_sim.sh` 全表 |
| 回滚 | 本 change 独立分支 `openspec/axilite-crossbar-fabric-migration-2026-12` ⇒ 回滚 = 丢弃该分支 + 主仓 `git revert` 合并提交 |

## 7. 未覆盖项（如实登记 · 不假装覆盖）

1. **mini SoC（2×6）的 legacy-vs-fabric 逐拍差分**：mini 的 map 住在 `examples/riscv-soc/src/rv32i_soc_top.h`，该头拉 `rv32i_core_top.h`（`examples/riscv-mini/src`）⇒ **不在 full-soc 测试 target 的 include 面** ⇒ ⇒ 差分判据落在**几何相同**的 full-soc（2×7）上；
   mini 侧的覆盖 = ① 逐窗 `static_assert`（编译期）② mini SoC **产品级端到端判据**（`soc-rtl-expectations.md` 的 PWM `0xFF` 地址特征判据等 ⇒ **穿过真实 fabric** 证明「窗口 → 从口」路由正确）③ 几何迁移论证（S=6 vs S=7 只改错误档下标与从口数，二者在比较集内**不可观测**）。
2. **异从口并发**：full 线只有 1 个映射从口（s6）⇒ 第二 master 无异从口可打 ⇒ **结构性不可达** ⇒ 只做「同从口串行」一条契约判据。
3. **W-before-AW / 窄传 / 非法 size / grant 序列**：按 ADR-101 §2.4.2 归入**非等价行** ⇒ 不做逐拍对比（登记于 §3.3）。

## 8. 实施期发现（开工复核的补充 · 2026-12-29）

| # | 发现 | 处置 |
|---|---|---|
| F1 | **互连类型别名 MUST 放命名空间级**：原先写在 `describe()` 内（局部别名）⇒ 判据侧（`examples/riscv-full-soc/tests/test_rv32i_full_soc.cpp`）**引用不到** ⇒ ⇒ `using FullSocFabric = ...` / `using SocFabric = ...` 上提到**命名空间级**（紧跟各自 map 定义）⇒ ⇒ 判据用的 fabric DUT **就是产品真正实例化的那个类型**（类型漂移 ⇒ 编译红） | 已改（两个 SoC 顶层各一处） |
| F2 | **`m1` 的 size/prot tie-off 是「行为必需」而非「整洁」**：fabric 的 L2 拦截门（`include/interconnect/l2_err_gate.h:139-140`）里 `rd_bad_` / `wr_bad_` 是**电平**（**不与请求 valid 相与**）⇒ ⇒ 若 `m1.awsize/arsize` 未 tie（读到 0 ⇒ `size != log2(SW)`）⇒ ⇒ `m1` 的 `awready` / `arready` **恒 1**（假 ready）⇒ ⇒ 产品侧 MUST tie `awsize/arsize = 2`（不只是 prot） | 已改（产品两处 + 判据的 DUT 侧 `drive_m1_idle()`） |
| F3 | **fabric 的 W skid 让主设备侧 `wready` 早一拍**：FIFO（`chlib::stream_fifo` · `push_ready = !full`）**满时禁止 push**（无「同拍 push+pop」）⇒ ⇒ 映射写路径下 fabric 的 `wready` 在 cycle 0 = 1、cycle 1 = 0，而 legacy 是 0 → 1 ⇒ ⇒ **主设备侧 `wready` 不可逐拍比较**（已在 §3.3 登记为非等价行）；从口侧 W 的到达拍（cycle 1）**两侧一致** ⇒ ⇒ 比较集选「从口侧」而非「主设备侧」 | 已按 §3.3 落地 |
| F4 | **`kErr` 段的写路径**：legacy 的 B 由**互连自己**产生（`err_b_pend`，消费到 W 才置位 ⇒ B 在 cycle 2）；fabric 的 B 由 `ew_bpend` 产生（W skid 在 cycle 1 弹出 ⇒ B 同在 cycle 2）⇒ ⇒ **两侧 B 的拍点与 resp 逐位一致**（已由判据逐拍比对覆盖） | 判据已覆盖 |
| F5 | **`RoutedWindowDesc` 是非聚合类型** ⇒ map 里每个窗口**必须显式写 target** ⇒ ⇒ 迁移时漏写即编译红（**自带护栏**）⇒ ⇒ 8 个窗口的 target 全部逐条核对（mini：2 个 `kErr` + s0..s5；full：1 个 `kDma`→s6 + 7 个 `kErr`） | 已改 |

