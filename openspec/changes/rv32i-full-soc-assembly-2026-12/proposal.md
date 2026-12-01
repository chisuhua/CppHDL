# Proposal: RV32I **full 线 SoC 装配**（b2 = C-B3）

> **架构依据**：`docs/adr/ADR-084-d4prime-i-tcm-port-sharing.md`（**Accepted** 2026-11-30 · D1 = **B** 共口 + 单事务串行 mux · **D2 = mux 合同**）·
> `docs/adr/ADR-078-dual-product-lines-and-full-line-scope.md`（**D8** 的 b2 表 · D5「不经 full 互连」）·
> `docs/adr/ADR-079-full-line-fetch-bus-and-stall-semantics.md`（取指接口）
> **母 improvement**：`.rddf/improvements/rv32i-full-fetch-bus-2026-11.md` 的 **b2** 段（7–12 项）
> **前置（全部满足）**：C-B1 裁决（ADR-084 Accepted）· **C-B1′** 归档（`TcmAxiSlave` 的 B 保持 + `rst_n`）· **C-B2** 归档（b1 取指 fork）
> **性质**：新产品线装配（新增组件 + 新增核/SoC 顶层 + 构建面 + per-line 护栏化）

## Why

full 线目前只有**取指 fork**（b1 已归档），核与 SoC **尚未装配**：

- `examples/riscv-full/src/` 是**空目录**（零消费者 ⇒ 任何新头都会是死代码面）；
- `examples/riscv-full/` **没有 `CMakeLists.txt`** ⇒ 不进构建、零护栏覆盖；
- I-L1（`ICacheSync`）的 **AXI4-full 读通道 11 根**没有任何消费者装配；
- D-4′ 的裁决（**B**：I-TCM 共口 + 2:1 单事务串行 mux）**尚未落地** —— 而 `TcmAxiSlave` 的 B 保持与 `rst_n` 已由前置两批修好，**顺序前提已满足**（ADR-084 §2.4 明写顺序不可颠倒）。

⇒ ⇒ b2 的 KPI 与 b1 相同：**「第二条产品线可独立演进」的证据**，且**mini 线零回归**（产物级等式 + 全量 ctest）。

## What Changes

1. **`include/axi4/tcm_axi_port_mux.h`（新增）**：`TcmAxiPortMux` —— **2:1 单事务串行 mux**（AW/W/B/AR/R 五通道），
   合同逐条按 ADR-084 §2.3（见 `design.md` §2）。
2. **`examples/riscv-full/src/rv32i_full_core_top.h`（新增）**：full 线核 IP 顶层 ——
   `Rv32iFullPipeline`（b1 产物）+ `ICacheSync`（I-L1）+ `TcmAxiPortMux` + `TcmAxiSlave`(I) + `InstrTCM`
   + `DCacheSync` + `TcmAxiSlave`(D) + `DataTCM`，**DMA 侧 5 通道引出**（真实接入归 C-B4）。
3. **`examples/riscv-full-soc/src/rv32i_full_soc_top.h`（改）**：接核 + 端口表常量 `kFullSocTopPorts`。
4. **构建面**：新建 `examples/riscv-full/CMakeLists.txt` + `examples/CMakeLists.txt` 增 `add_subdirectory(riscv-full)`。
5. **per-line 护栏参数化**：`verify_no_duplicate_rv32i_headers.sh` 的 C1/C4/C6 扫描面按 marker 分组；
   `verify_riscv_soc_core_ports.sh` 加 `--line` + per-line 端口表。
6. **产物面**：full 线 `--emit-rtl`（扁平 + 层次化）+ 独立 Verilog TB + `examples-rtl-sim-targets.tsv` / `exclusions.tsv` 登记 + 锚点重算。
7. **判据**：mux 的**串行性探针**（同一时刻 ≤ 1 master 有 outstanding）+ 每 burst 轮转 + 停摆 ≤ 1 burst
   + `rst_n` 同窗口（ADR-084 §6 的 V2/V6）。

## Out of Scope

- **DMA 真实接入**（`AxiDmaLiteRegs` 寄存器面 + boot 闭环）= **C-B4**；本批 mux 的 DMA 侧只**引出端口**并 tie 成「永无请求」。
- **full 互连**（`AxiInterconnect4x4` + `AxiToAxiLite` + L2/DRAM）= **C-B5**（ADR-078 D5「不经 full 互连」在本批**仍然成立**）。
- 不改 `include/cpu/**` 的共享件（`IfStage` / `rv32i_pipeline.h` / 各 stage）；
- 不改 mini 线的核/SoC 顶层与产物（mini 零回归是判据，不是取舍）。

## 验收标准

- [ ] **AC1（mux 合同）** `TcmAxiPortMux` 落齐 ADR-084 §2.3 五条：① grant 从**首个有效握手**持到**完成握手**
      （读 = `r_valid & r_ready & r_last`；写 = `bvalid & bready`，**禁**用 `w_last`）；② 未授予侧 `*_valid` / `*_ready`
      **双向 mask**；③ `rst_n`（低有效 · 时钟沿生效 · 全部状态寄存器复位 pattern）；④ **每 burst 轮转**；
      ⑤ **停摆上界 ≤ 1 burst**（无 watchdog ⇒ 由 burst 长度保证，须在 `design.md` 写清推导）。
- [ ] **AC2（核装配）** `rv32i_full_core_top.h`：`ICacheSync` 的 11 根读通道 → mux 的 fetch 侧；
      mux 的共享侧 → `TcmAxiSlave`(I) → `InstrTCM`；D 侧沿用 `DCacheSync → TcmAxiSlave → DataTCM`；
      **全部 `ch_in` 显式驱动**（`verify_rst_n_wiring` / 端口新增核对）。
- [ ] **AC3（SoC 顶层）** `rv32i_full_soc_top.h` 接核并更新 `kFullSocTopPorts`；端口表判据绿。
- [ ] **AC4（构建面）** `examples/riscv-full/` 进 `add_subdirectory`；其 target 归 `riscv-full` 产品线
      （`verify_product_lines` C3 覆盖完备性绿）。
- [ ] **AC5（per-line 护栏）** `verify_no_duplicate_rv32i_headers.sh` 按 marker 分组（C1/C4/C6 不再把 two 线的同名头当重复）；
      `verify_riscv_soc_core_ports.sh --line` 起作用（两线端口表分别判）。
- [ ] **AC6（产物面）** full 线可 `--emit-rtl`（扁平 + 层次化）+ 独立 Verilog TB；tsv 登记与锚点
      （`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES`）同步。
- [ ] **AC7（串行性判据）** 探针证明「同一时刻至多一个 master 有 outstanding」+ 每 burst 轮转 + 停摆 ≤ 1 burst；
      **变异**：① 用 `w_last` 当完成条件 ⇒ 必红 ② 去掉未授予侧 mask ⇒ 必红（双 master 幻影握手）。
- [ ] **AC8（mini 零回归）** 全量 `ctest -LE perf` 绿 · `tb_rv32i_soc` `checks=24 fails=0` ·
      `rv32i_rtl_sim_env.sh` PASS · `verify_rv32i_official_rtl.sh` PASS · `verify_full_fetch_isolation.sh` PASS。
- [ ] **AC9（诚实边界）** ① DMA 侧本批只引出端口且 tie 成无请求（**真实接入 = C-B4**）；
      ② 不经 full 互连（ADR-078 D5 在本批仍成立）；③ mux 的 `rst_n` 与 slave 同窗口（≥1 拍）由装配保证；
      ④ 若产物端口表变化 ⇒ 同批更新 `examples-rtl-expectations.md` 与独立 TB。

## 用户可见变更

**新增公开符号**：`axi4::TcmAxiPortMux`（`include/axi4/tcm_axi_port_mux.h`）·
`riscv::Rv32iFullCoreTop`（`examples/riscv-full/src/rv32i_full_core_top.h`，example-only 头）。

**mini 线行为不变**：核/SoC 顶层与全部产物逐字不变（判据 = AC8 的四条 + 全量 ctest）。
