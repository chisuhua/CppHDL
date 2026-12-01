# Tasks: full 线 DMA boot 闭环（C-B4）

> **禁令（越界即返工）**：不做 full 互连（C-B5）/ 不改 `include/cpu/**` 共享件（`rv32i_pipeline.h` / 各 stage / cache）/
> 不改 mini 的**行为**与顶层·核 module 端口表（D10 的 crossbar 从口面是唯一例外）/ 不加 watchdog。
> **顺序**：C1 `AxiDma` 行为 → C2 crossbar 2×7 → C3 `AxiDmaLiteRegs` → C4 核 MMIO → C5 装配 → C6 端到端 → C7 收口。
> ⚠️ **ADR-078 R4**：`AxiDma` 的行为在 **C1 的判据就位之前** MUST NOT 写进任何 AC（本文件的 AC 已按此排序）。

## 0. 基线

```
BASELINE = c6964806  # C-B3 归档提交（本 change 的父）
```

- AC7（mini 零回归）的取证一律以本 `BASELINE` 为参照，**不随 HEAD 漂移**。

## 1. C1 —— `AxiDma` 行为判据（AC1 · D12）

- [x] T1.1 先读实现、按 §3a 的推导写出**手推期望表**（每类判据的握手序列与寄存器终值），落 `design.md §3a` 的实测登记段
- [x] T1.2 重写 `tests/test_axi_dma.cpp`：**删除全部 11 条 `name()` 断言**（不是注释掉），改为行为判据
      · B1 单 burst：`araddr/arlen/arsize/arburst` 的值 + `awaddr/awlen/awsize/awburst` 的值（**手推**）
      · B2 多 burst：`LENGTH > MAX_BURST_BYTES` ⇒ burst 数、每 burst 的 `len`、`curr_raddr/curr_waddr` 步进
      · B3 尾 burst：`LENGTH` 非整数倍 ⇒ 尾 burst 的 `len` 与 `wlast/rlast`
      · B4 读错误（`rresp != OKAY`）⇒ `status_error == 1` 且 `dst` **未被写**
      · B5 写错误（`bresp != OKAY`）⇒ `status_error == 1`
      · B6 `reg_stop` ⇒ 事务终止（`status_busy == 0`）
      · B7 复位 + **同一实例第二次事务**（地址取 `reg_*` 的新值，不是上一条的）
      · B8 `status_busy/done/error` 与 `irq` 的相位与粘滞语义
- [x] T1.3 把判据暴露的缺陷修在 `include/axi4/peripherals/axi_dma.h`（逐条登记「实测 vs §3a 推导」）
- [x] T1.4 变异自证 ≥ 2 条（先确认编译 0 error → 跑判据 → 还原 → **重建** → 复绿）
      · M1「burst 切分恒等于总长度」⇒ B2/B3 必红 · M2「出错时仍推进 `curr_waddr` / 仍写目标」⇒ B4 必红
      · 无效变异如实登记
      ⇒ **实测**：M1（`more_data` 恒 false）⇒ B2 红 · M2（`rd_err_now` 恒 false）⇒ B3 红 ·
      M3（读地址取旧值 = 还原原始缺陷）⇒ B1/B2/B6/B8 红 ⇒ ⇒ **三条全部转红 · 无无效变异**；
      还原后**重建** + 复跑 = 16/16 全绿
      ⇒ **旧实现对照**（`git show HEAD:…` 换回旧头跑同一组判据）：**14/16 失败**
      （仅 B5 `reg_stop` / B7 复位 通过）⇒ ⇒ 见 `design.md §3a′` 的逐条实测表
      ⇒ ⇒ **结论：缺陷 6 条（不是推导的 4 条），采用 store-and-forward 重写**
- [x] T1.5 登记同步：`input-port-required-registry.md` 的 `AxiDma.rst_n` **缺口行 → 真实指针**（R3 双向核验；
      这正是该表预设的「补上行为用例 ⇒ 行 MUST 改」的触发）· `tests/CMakeLists.txt` 的
      `add_catch_test` → `add_dual_backend_test`（`verilator_e2e` 标签 + RESOURCE_LOCK）·
      根 `AGENTS.md` 三个锚点（`DUAL_BACKEND_PARITY_TOTAL` 71→72 · `_PAIRS` 324→332 ·
      `VERILATOR_E2E_TOTAL` lib 84→85）；`public-api-surface.md` **无需改**（端口面 / 签名逐字不变）

## 2. C2 —— `AxiLiteCrossbar` 2×7（AC2 · AC7 · D10）

- [x] T2.1 `kNumSlaves` 6 → 7；`kErrRoute` / `kRouteW` / 内部数组与循环逐个核对（§3c 的 7 点）
- [x] T2.2 追加 **19 根** `s6_*` 具名端口（11 输出 + 8 输入，与 s0..s5 逐字同型）
- [x] T2.3 `tests/test_axi_lite_crossbar.cpp`：`set7/get7` + 全部 `slv_*/o_s_*` 助手扩到 7；
      `CrossTestMap` → **8 窗口**（s0..s6 @ `0x0000..0x6000` · ERR @ `0x7000`）；判据 12 → **14 对**（读 + 写各一组）
- [x] T2.4 `examples/riscv-soc/src/rv32i_soc_top.h`：crossbar 实例化点补 s6 的 **19 根 tie-off**
      （11 输出无消费者 + 8 输入 tie 常量）· 注释写明「mini 无 DMA 设备 ⇒ s6 不接消费者」
- [x] T2.5 capability `axi-interconnect-routing` 的「2 × 6」→「2 × 7」（delta 已写）
- [x] T2.6 变异自证（2 条，均实测转红 · 无无效变异）：
      · **M3** `kErrRoute = kNumSlaves - 1`（ERR 与 s6 别名）⇒ **4 个用例红**（526 断言里 4 条失败）
      · **M4** 把 `s5_awaddr` / `s6_awaddr` 在端口指针表里对调 ⇒ **14 对判据红**（地址串到错从口）
      ⇒ 先确认编译 0 error → 跑判据 → 还原 → **重建** → 复绿（20 用例 / 560 断言）
      ⚠️ 原计划的 M4（端口名与其他 s 面重复）降级为**不可用**：`verify_port_naming` 在基线已红
      （见 §8 ①）⇒ ⇒ 该判据的判别力无法从「红 ⇒ 更红」中读出 ⇒ 改用地址错接，判别力更直接
- [x] T2.7 **mini 零回归证据**（AC7）—— 四条 + 一条全绿：：`tb_rv32i_soc` 24/0 · `rv32i_rtl_sim_env.sh` PASS ·
      `verify_rv32i_official_rtl.sh` PASS · `verify_full_fetch_isolation.sh` PASS ·
      `verify_riscv_soc_core_ports.sh --line riscv-mini` 全绿 · 全量 `ctest -LE perf` 绿
      ⇒ **实测**：`tb_rv32i_soc` **24/0** · `rv32i_rtl_sim_env.sh` **PASS** ·
      `verify_rv32i_official_rtl.sh` **PASS** · `verify_full_fetch_isolation.sh` **PASS** ·
      `verify_riscv_soc_core_ports.sh --line riscv-mini` **PASS（53 端口契约）** ·
      全量 `ctest -LE perf` **282/282**（86 项 `verilator_e2e`）· `tb_riscv_soc`（SoC 级）**16/16**

## 3. C3 —— `AxiDmaLiteRegs`（AC3 · D6）

- [x] T3.1 `include/axi4/peripherals/axi_dma_lite_regs.h`：AXI4-Lite 从口（19 根 · `rst_n` 低有效）
      · 寄存器 `CTRL` / `STATUS` / `SRC_ADDR` / `DST_ADDR` / `LENGTH`（映射 = `design.md §3b` 的手推表）
      · `CTRL` 的 start/stop = **单拍脉冲**；未映射偏移 ⇒ **DECERR**
      · 状态寄存器 MUST 单处 `->next` 赋值（`axi-slave-conformance` 的既有要求）
- [x] T3.2 `tests/test_axi_dma_lite_regs.cpp`：逐寄存器（写副作用 / 读回 / DECERR）+ AW-W 相位分离 +
      `bvalid`/`rvalid` 保持到 `bready`/`rready` + `rst_n` 复位值
- [x] T3.3 登记：`public-api-surface.md` · `input-port-required-registry.md`（`rst_n` + 判别性用例）
- [x] T3.4 变异 ≥ 1 条（如「`STATUS` 读回把 `busy/error` 位置反」⇒ 对应判据必红）
      ⇒ **实测 2 条**：M5「`reg_start` 退化成电平」⇒ 脉冲计数红 ·
      M6「地址比较改取低位（0x20 别名到 CTRL）」⇒ 未映射判据红 ⇒ 均先确认编译 0 error、
      还原后**重建**复绿（10 用例 / 88 断言）

## 4. C4 —— full 核的 MMIO 通道（AC4）

- [ ] T4.1 `git mv examples/riscv-mini/src/axil_mmio_master.h include/axi4/axil_mmio_master.h`
      + mini 侧 `#include` 路径同步（**只改 include**）· `.rddf/checks/example-only-headers.tsv` 同步 + `EXPECTED` 计数
- [ ] T4.2 full 核：`addr_in_mmio`（派生自 `riscv::kMmioBase` / `kMmioBytes`）+ `dcache.req & !addr_in_mmio`
      + `data_ready` 的两路 mux（单节点）+ **读数据 mux 的选择线 = 与 M2 同门控锁存的寄存器**（§3d）
- [ ] T4.3 新增 19 根 `axil_*` 端口并按 mini 同型接线（核端口 34 → **53**）
- [ ] T4.4 full 核级测试（`examples/riscv-full/tests/`）：MX1 MMIO store 经核主口完成握手 + `prdata` 回路读回；
      MX2 **MMIO store 后 D-TCM 同偏移未被写**（旁路生效）；MX3 非 MMIO 访问不受影响
- [ ] T4.5 登记：`examples/riscv-full/AGENTS.md` 端口契约表（34 → 53）· `verify_no_duplicate_rv32i_headers.sh` 的 C6 快照 ·
      `public-api-surface.md` · `input-port-required-registry.md`
- [ ] T4.6 变异：M5「`dcache.req` 去掉 `& !addr_in_mmio`」⇒ MX2 必红；M6「读数据 mux 用当拍 `addr_in_mmio`」⇒ MX1 必红

## 5. C5 —— 装配（AC5 · AC7）

- [ ] T5.1 full 核：mux `m1` 的 AW/W/B（**16 根**）从 tie-off 改为**核端口**（核端口 53 → **69**）；
      `m1_ar_*` / `m1_r_*` 保持核内 tie-off（注释写明 ADR-084 Q0）
- [ ] T5.2 `examples/riscv-full-soc/src/rv32i_full_soc_top.h`：
      · `AxiLiteCrossbar`（2×7 · `FullSocCrossbarMap`：`kDma` 段 target = **6**，其余段 ⇒ `kErr`/tie 按本批范围）
      · s0..s5 **tie-off**（19 根 × 6）· s6 → `AxiDmaLiteRegs`
      · `AxiDma`（AW/W/B → 核的 DMA 口；AR/R → 源内存）
      · **源内存** = `TcmAxiSlave` + `DataTCM`（`init_data` = 源镜像 · 构造参数透传）
      · CPU 的 `axil_*` → crossbar `m0`；`m1` tie-off
- [ ] T5.3 端口面 / 产物面登记：`kFullSocTopPorts`（**9 不变**）· RTL 期望源（module 集 + 端口表）·
      `examples-rtl-sim-targets.tsv` 的 note / 判据数 · `examples/riscv-full/AGENTS.md`（69 端口表）·
      `verify_no_duplicate_rv32i_headers.sh` C6 快照（69）
- [ ] T5.4 `tb_riscv_full_soc.cpp/.sv`：新 module 与新端口的接线（**判据数不变**；DMA 未启动 ⇒ 保持基线行为）
- [ ] T5.5 变异：M7「crossbar 的 `kDma` 段 target 写回 `kErr`」⇒ C6 的端到端必红（C6 批观测）

## 6. C6 —— 端到端「DMA 装载后核能取指」（AC6 · 母 ACs4-3）

- [ ] T6.1 `examples/riscv-full-soc/tests/test_dma_boot.cpp`：一级固件（`itcm_init`）写 `SRC/DST/LENGTH` →
      写 `CTRL.start` → 轮询 `STATUS.done` → `jal` 到二级镜像 → 二级固件执行一次 `sw`
- [ ] T6.2 期望值**手推**（事件次数口径）：`store_count` / `writeback_count` 的具体值 + `STATUS` 终值
- [ ] T6.3 变异 ≥ 2 条：M8「一级固件不写 `CTRL.start`」⇒ 超时/计数不到 ⇒ 必红；
      M9「`LENGTH` 只搬一半」⇒ 二级固件取到错指令 ⇒ 必红（或断言不满足）
- [ ] T6.4 锚点：`CTEST_TOTAL` / `EXAMPLES_TEST_SOURCES` / 派生表同步

## 7. C7 —— 收口（AC8 · AC9）

- [ ] T7.1 全量 `cmake --build`（0 error）+ `ctest -LE perf`（全绿）+ `verify_examples_rtl_sim.sh`
- [ ] T7.2 护栏：`verify_product_lines` / `guard_reachability` / `public_api_visibility` /
      `input_port_required_registry` / `no_duplicate_rv32i_headers` / `test_counts` / `docs_links` /
      `openspec_delta` / `openspec_purpose` / `example_only_headers` / `dual_backend_parity`
- [ ] T7.3 文档：`AGENTS.md`（两处端口表 + `WHERE TO LOOK`）· `docs/CHANGELOG.md` · 两线 `AGENTS.md`
- [ ] T7.4 验收报告 `.rddf/reviews/rv32i-full-dma-boot-2026-12-verify.md`（逐条 AC + 工具证据 + 遗留清扫）
- [ ] T7.5 归档（`openspec archive` + `rddf archive-sync`）+ 回填母 improvement 的 ACs4-3 + roadmap C-B4

## 8. 预存红（**非本批引入 · 如实登记**）

| # | 护栏 | 现象 | 判定 |
|---|---|---|---|
| ② | `verify_example_assertion_quality.sh` | `examples/riscv-mini/tests/test_rv32i_soc_dual_parity.cpp` 的逐用例计数（**14**）与分析器报告的字面用例数（**15**）不符 | **pre-existing**：C-B3 的验收报告 §6 ③ 已取证归类为「分析器限制（raw string 破坏 brace-matching）」⇒ 与本 change 零因果 ⇒ 本 change 不修 |
| ① | `verify_port_naming.sh` | 5 条「未登记的非合规端口」：`include/axi4/tcm_axi_slave.h` 的 `rst_n` · `include/cpu/pipeline/rv32i_full_pipeline.h` 的 `instr_ready` / `data_ready` / `rst` / `data_read_data`（均**未具名**） | **pre-existing（基线取证）**：在 `HEAD` 的临时 worktree 上跑同一脚本 ⇒ ⇒ **同样 5 条** ⇒ ⇒ 与本 change 零因果（这些端口由 **C-B1′ / C-B2** 引入，当时未同步 `port-naming-exempt.tsv`）⇒ ⇒ **本 change 不修**（属另一 change 的范围：要么给它们具名（会改 full 线内部 module 的产物端口名），要么登记为存量债）|
