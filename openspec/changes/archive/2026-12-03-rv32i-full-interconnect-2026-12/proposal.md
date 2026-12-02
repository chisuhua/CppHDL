# Proposal: full 线 **full 互连落地 + 核纯化**（C-B5a = S4c-3a）

> **架构依据**：`docs/adr/ADR-078-dual-product-lines-and-full-line-scope.md`
> （**D5** 多级缓存（L2 / DRAM）归 **S4c-3** 且 **L2 置于 SoC 层** · **D11**「DMA 数据面直连 I-TCM
> 从口（不经 full 互连）」—— 其**理由**是「本批 1 master × 1 slave ⇒ 无需互连 IP ⇒ full 互连留到
> S4c-3」⇒ ⇒ **在互连落地批该理由自动失效** ⇒ 本批需给 D11 补 **dated addendum**）
> · `docs/adr/ADR-077-two-level-tops-and-soc-composition.md`（**D1** 两级顶层 · **D3** `prog_*`
> 长期保留为 **SoC 根**端口）
> · `docs/adr/ADR-084-d4prime-i-tcm-port-sharing.md`（**D1 = B** 共口 mux · **Q0** DMA 写目标 = I-TCM）
> **决策请求与事实**：`.rddf/checks/decision-request-c-b5-s4c3-scope-2026-12.md`
> **用户裁决（2026-12-02）**：① **范围 = 拆两批**（本 change = **a 批 = 互连落地** · b 批 = L2 + DRAM）
> ② **a 批形态 = 完整核纯化**（**I-TCM 与 D-TCM 都外移到 SoC 级**）③ **D11 改口径**（DMA 数据面
> 改经互连）④ mini 线**不跟着动**（保零回归面 · ADR-078 P1）⑤ MMIO **继续挂 Lite 互联**
> **母 improvement**：`.rddf/improvements/rv32i-soc-platform-2026-11.md`（**S4c-3** = ADR-078 D5）
> **前置（已闭）**：**C-B4 归档**（S4c-2 · DMA boot 闭环 · `2026-12-02-rv32i-full-dma-boot-2026-12`）
> **性质**：改**核的组成**（TCM 外移）+ 改**核端口面**（69 → **117**）+ 新增 SoC 级 **AXI4-full 互连**
> ⇒ ⇒ **本 change 不含** L2 / DRAM（= b 批）

## Why

full 线现在**能取指、能访存、能用 DMA 装载**（C-B4 闭环），但**它的访存路径是「核内直连」**：

- 核的 **I-TCM 与 D-TCM 都在核复合体内部**（`examples/riscv-full/src/rv32i_full_core_top.h:196-206`
  · mini 线同形：`examples/riscv-mini/src/rv32i_core_top.h:176-186`）⇒ ⇒ **核对外没有一条可替换的
  内存总线**：接 DRAM / L2 / 别的存储，只能**改核的内部装配** ⇒ ⇒ 「核 = 可替换 IP」
  （ADR-077 的用户目标）**只做到「可换 SoC 装配」，做不到「可换内存」**；
- SoC 里**没有任何 AXI4-full 互连**（`AxiInterconnect4x4` 仓内只被 `examples/axi4/phase3a_top.h` 用，
  ADR-078 事实 ⑪）⇒ ⇒ ADR-078 **D5** 的 S4c-3（full 互连 + L2 / DRAM）**无起点**；
- 库层已有 `AxiInterconnect4x4`（4×4 · 1104 行）· `AxiToAxiLiteConverter` · `AxiAddrWindow` +
  `axi_windows_non_overlapping` 编译期护栏（ADR-081）⇒ ⇒ **互连件本身不缺** ⇒ 缺的是**接线**与
  **窗口表**；
- D-L1 是 **write-through**（`include/cpu/cache/d_cache_sync.h:268`）⇒ ⇒ **无 dirty line** ⇒ ⇒
  外移 TCM / 引入互连**不引入一致性负担**（这是本批能「只改路径不改行为」的**前提**）。

⇒ ⇒ 本 change 的目标 = **把核的内存路径从「核内直连」改成「核对外的 AXI4-full 主口 + SoC 级互连」**，
且**行为逐字不变** ⇒ ⇒ 为 b 批（L2 + DRAM）把「挂 DRAM 的地方」准备好。

## What Changes

1. **核纯化**（`examples/riscv-full/src/rv32i_full_core_top.h`）：**移出** `itcm` / `dtcm` /
   `islave` / `dslave` 四个子件 ⇒ ⇒ 核变成「流水线 + I-L1 + 共口 mux + D-L1 + MMIO master」。
   ⇒ ⇒ **核端口面 69 → 117**（见下「端口面账」）。
2. **核引出两组 AXI4-full 主口**：
   · **D 侧 22 根**（`d_*`：AR 6 + R 5 + AW 6 + W 5 · **无 ID** · **无 B 通道** · D-L1 write-through
     ⇒ 不等写响应）⇒ 接互连 **m0**；
   · **I 侧 29 根**（`i_*`：AR 7 + R 6 + AW 7 + W 5 + B 4 · **含 ID**）= 共口 mux 的 **s 面**
     ⇒ 接互连 **m1**（取指与 DMA 写**共用**这一路 · 由核内 mux 单事务串行化 ⇒ ADR-084 D1 = B）。
3. **核失去 `prog_we` / `prog_addr` / `prog_data`**（TCM 移走后核内无装载目标）⇒ ⇒ **SoC 根端口面
   仍 9**（ADR-077 D3：`prog_*` 长期是 SoC 根端口）⇒ ⇒ 装载改由 **SoC 根**驱动 **SoC 级 I-TCM**。
4. **SoC 级新增 full 互连**（`examples/riscv-full-soc/src/rv32i_full_soc_top.h`）：
   `AxiInterconnect4x4`（**m0** = 核 D 侧 · **m1** = 核 I 侧 · **s0** = I-TCM 从口 · **s1** = D-TCM 从口
   · s2/s3 预留给 b 批的 DRAM / L2）+ **自绘窗口表**（`FullSocInterconnectMap` · 逐段 `static_assert`）。
5. **SoC 级新增 I-TCM / D-TCM**（`ch_layer<TcmAxiSlave>` + 内联 `ch_mem` · 与现有 `srcslave` +
   `src_mem` 同型）⇒ ⇒ `Rv32iFullSocTop` 的 `itcm_init` / `dtcm_init` **透传改道**（**签名不变** ⇒
   既有测试与 TB **零改动**）。
6. **ADR-078 D11 的 dated addendum = 待 architect**（**本 change 不改 ADR**）：口径变更是「DMA
   数据面自本批起**经**互连 m1 → s0」（DMA 的**目标仍是 I-TCM** ⇒ 决策面不变）⇒ ⇒ 但「把 D11 的
   「不经 full 互连」限定为 S4c-2 批内」这一步**属 ADR 面** ⇒ 登记于 `tasks.md §5` **A1** +
   `design.md §9`（先例 = C-B3/C-B4 的「口径偏差如实登记」）⇒ ⇒ 本批交付面 = **代码 + spec delta +
   判据 + 登记**，**不含** ADR 改写。
7. **capability 同步**：新增 `rv32i-full-memory-bus`（核的对外内存总线面 + 等价性判据）·
   `axi-interconnect-routing`（MODIFIED：full 互连在 SoC 的窗口表与路由契约）·
   `rv32i-mmio-channel`（MODIFIED：核端口面累计口径）。
8. **登记面**：核端口契约表（69 → 117）· `verify_no_duplicate_rv32i_headers.sh` 的 C6 逐线快照 ·
   `verify_riscv_soc_core_ports.sh` 的期望表 · RTL 期望源（module 集 + 根端口面）·
   `examples/riscv-full/AGENTS.md` + `examples/riscv-full/README.md` · 5 个全局锚点。

## Out of Scope

- **L2 / DRAM**（= **b 批** · ADR-078 D5「L2 置于 SoC 层」）：本批的互连**只为它们预留 slave 面**
  （s2 / s3 tie 0）⇒ ⇒ **不实现** L2 的写策略 / 容量 / 相联度 ⇒ ⇒ **不实现** DRAM 模型；
- **MMIO 改挂 full 互连**（用户裁决⑤：继续挂 Lite 互联）⇒ ⇒ 核的 `axil_*` 19 根**不动**；
- **mini 线不动**（裁决④）：mini 的 TCM 仍在核内 · 端口面与行为**逐字不变**；
- 不改 `include/cpu/**` 的共享件（`rv32i_pipeline.h` / 各 stage / cache）⇒ ⇒ 共享件**零 diff**；
- 不改 `include/axi4/**` 的库层组件（`AxiInterconnect4x4` / `AxiToAxiLiteConverter` /
  `TcmAxiSlave` 都**直接用**）⇒ ⇒ **零新库层组件**；
- 不实施 IRQ（`irq` 仍只到核边界外 · S5 另立）。

## 验收标准

- [ ] **AC1（核纯化 · 组成）** full 核**不再持有任何 TCM**：核的 `__io` 与 `describe()` 中 MUST NOT
      出现 `itcm` / `dtcm` / `islave` / `dslave` 子件 ⇒ ⇒ 且核**仍须**保留
      `pipeline` / `icache` / `imux` / `dcache` / `mmio_master` 五个子件（**零功能删减**）。
- [ ] **AC2（核端口面 = 117）** 核的产品端口面 MUST 从 **69** 变为 **117**
      （框架 2 + 核自有 115）⇒ ⇒ **D 侧 22 根 `d_*`**（AR 6 + R 5 + AW 6 + W 5 · 无 ID · 无 B）+
      **I 侧 29 根 `i_*`**（AR 7 + R 6 + AW 7 + W 5 + B 4 · 含 ID）⇒ ⇒ 且
      `prog_we` / `prog_addr` / `prog_data` MUST **不再**是核端口（装载口在 SoC 根）。
      ⇒ 判据载体 = 核端口契约表 + `verify_riscv_soc_core_ports.sh --line riscv-full` 的 V1/V2/V3
      + C6 的 per-line 快照（**三方闭环**）。
- [ ] **AC3（SoC 互连落地）** SoC MUST 实例化 `AxiInterconnect4x4`（**m0** = 核 D 侧 · **m1** = 核 I 侧
      · **s0** = I-TCM · **s1** = D-TCM · s2/s3 tie 0）⇒ ⇒ 窗口表 MUST **自绘**
      （`FullSocInterconnectMap`）且逐段 `static_assert` 派生（禁手写第二份）⇒ ⇒
      窗口表 MUST 两两不重叠（ADR-081 的 `axi_windows_non_overlapping` 编译期护栏）。
- [ ] **AC4（行为等价 · 承重）** 把核的 D 侧 / I 侧访问从「核内直连」改成「经互连」**不得改变**任何
      可观测行为 ⇒ ⇒ 判据 = **逐拍等价**（同一固件在改路径前后：store / 写回事件次数 · 取指地址序列
      · `line_id` · 命中/未命中计数 **逐项相等**）⇒ ⇒ 期望值 MUST **手推**（禁抄仿真输出）。
- [ ] **AC5（装载路径迁移 · 零回归）** `prog_*` MUST 仍是 **SoC 根**的 3 根端口（**根端口面仍 9** ·
      ADR-077 D3）⇒ ⇒ 装载 MUST 写 **SoC 级 I-TCM** 且**优先**于 AXI 写（装载期 DMA 的写被背压）
      ⇒ ⇒ C-B4 的 `test_dma_boot`（11 断言）**逐字仍绿**（判据与接线**零改动**）。
- [ ] **AC6（mini 零回归）** mini 线的**顶层端口表** + `Rv32iCoreTop` module 端口表 + 行为**逐字不变**
      ⇒ ⇒ 判据 = `tb_rv32i_soc` 24/0 · `tb_riscv_soc` 16/0 · `verify_riscv_soc_core_ports.sh --line
      riscv-mini` PASS · `verify_full_fetch_isolation.sh` PASS（R1/R2/R3 · 共享件零 diff）。
- [ ] **AC7（治理面 + 遗留清扫）** 5 个全局锚点 + 全部受影响护栏重算且全绿 · 本 change 范围内
      **零** TODO / 半截实现 / 临时日志 / 被 skip 的测试 · 核的 `__io` 新端口 MUST **全部具名**
      （`ident{"name"}` 且 `ident == name` ⇒ `verify_port_naming.sh` 的棘轮**零新增债**）。

## 用户可见变更

**新增公开符号**：**无**（本批**不新增**任何库层组件；`AxiInterconnect4x4` / `TcmAxiSlave` /
`DataTCM` 均已存在）⇒ ⇒ 迁移 = **无**。

**行为变更（符号已在，改的是语义 / 组成）**：

| 符号 | 变更 |
|---|---|
| `riscv_full::Rv32iFullCoreTop`（`examples/riscv-full/src/rv32i_full_core_top.h`） | ⚠️ **组成变更**：不再持有 I-TCM / D-TCM（`itcm` / `dtcm` / `islave` / `dslave` 四个子件移出）⇒ ⇒ **端口面 69 → 117**（`d_*` 22 根 + `i_*` 29 根新增 · `prog_*` 3 根移除）⇒ ⇒ 迁移 = 下游 MUST 重新接线 D 侧 / I 侧主口；装载改由 SoC 根驱动 |
| `riscv::Rv32iFullSocTop`（`examples/riscv-full-soc/src/rv32i_full_soc_top.h`） | ⚠️ **组成变更**：新增 `AxiInterconnect4x4` + SoC 级 I-TCM / D-TCM ⇒ ⇒ 但**构造函数签名不变**（`itcm_init` / `dtcm_init` / `src_init` 仍透传）⇒ ⇒ **根端口面仍 9** ⇒ 迁移 = **无** |
| `axi4::AxiDma` 的**数据面拓扑** | ⚠️ 由「直连 I-TCM 从口」改为「经 SoC 级 full 互连 m1 → s0」⇒ ⇒ **目标仍是 I-TCM**（ADR-078 D11 的决策面不变，仅其「不经 full 互连」被 dated addendum 限定为 S4c-2 批内） |
