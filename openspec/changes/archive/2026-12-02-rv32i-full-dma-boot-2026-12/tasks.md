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

- [x] T4.1 `git mv examples/riscv-mini/src/axil_mmio_master.h include/axi4/axil_mmio_master.h`
      + mini 侧 `#include` 路径同步（**只改 include**）· `.rddf/checks/example-only-headers.tsv` 同步 + `EXPECTED` 计数
- [x] T4.2 full 核：`addr_in_mmio`（派生自 `riscv::kMmioBase` / `kMmioBytes`）+ `dcache.req & !addr_in_mmio`
      + `data_ready` 的两路 mux（单节点）+ **读数据 mux 的选择线 = 与 M2 同门控锁存的寄存器**（§3d）
- [x] T4.3 新增 19 根 `axil_*` 端口并按 mini 同型接线（核端口 34 → **53**）
- [x] T4.4 full 核级测试 `examples/riscv-full/tests/test_full_mmio.cpp`（新增 · **1 用例 / 14 断言** · 进 CTest）：
      固件 8 字（`lui` MMIO 基址 → `sw` MMIO → `lw` MMIO → 把读值写 D-TCM → 读 D-TCM 字 0 → 再写 → 自旋）
      · 判据：① 核主口上 `awaddr=0x8010_0000` / `wdata=0xA5` 各 1 次 ② **store 事件恰好 3 次**且
      `(0x8010_0000,0xA5) (0x0000_0100,0x5A) (0x0000_0104,0x00)`（第 3 条 data=0 即「旁路生效」）
      ③ 每一笔 AR 的地址 = `0x8010_0004` ④ 无非法指令
      ⇒ ⚠️ 本用例**暴露了一个真缺陷**（见 §9 ①）⇒ 已在同批修复
- [x] T4.5 登记：`examples/riscv-full/AGENTS.md` 端口契约表（34 → 53）· `verify_no_duplicate_rv32i_headers.sh` 的 C6 快照 ·
      `public-api-surface.md` · `input-port-required-registry.md`
- [x] T4.6 变异：M5「`dcache.req` 去掉 `& !addr_in_mmio`」⇒ MX2 必红；M6「读数据 mux 用当拍 `addr_in_mmio`」⇒ MX1 必红

## 5. C5 —— 装配（AC5 · AC7）· **已完成（2026-12-02）**

- [x] T5.1 full 核：mux `m1` 的 AW/W/B（**16 根**）从 tie-off 改为**核端口**（核端口 53 → **69**）；
      `m1_ar_*` / `m1_r_*` 保持核内 tie-off（注释写明 ADR-084 Q0）
- [x] T5.2 `examples/riscv-full-soc/src/rv32i_full_soc_top.h`：
      · `AxiLiteCrossbar`（2×7 · `FullSocCrossbarMap`：`kDma` 段 target = **6**，其余 7 段 ⇒ `kErr`）
      · s0..s5 **tie-off**（8 根输入/面）· s6 → `AxiDmaLiteRegs`（19 根直连）
      · `AxiDma`（AW/W/B → 核的 DMA 口；AR/R → 源内存）
      · **源内存** = `TcmAxiSlave` 从口 + **SoC 内联 `ch_mem`**（⚠️ 从 design 原案的 `DataTCM`
        **子组件**改判 ⇒ 理由见 `design.md §3h` 裁决 ③）· `src_init` 构造参数透传
      · CPU 的 `axil_*` → crossbar `m0`；`m1` tie-off
- [x] T5.3 端口面 / 产物面登记：`kFullSocTopPorts`（**9 不变**）· RTL 期望源（module 集 **10 → 14**）·
      `examples-rtl-sim-targets.tsv` 的 hier 行 note（10 → 14 module）· `examples/riscv-full/AGENTS.md`
      （53 → **69** 端口表 + 语义表的「端口面」行，C4 漏改的 34 一并订正）·
      `verify_riscv_soc_core_ports.sh` per-line 期望（53/51 → **69/67**）·
      `verify_no_duplicate_rv32i_headers.sh` C6 快照（67 个核自有端口）·
      `include/cpu/AGENTS.md` 行数（9516 → **9517**，C4 批漏算 `[full-stall]` 那一行）
- [x] T5.4 `tb_riscv_full_soc.cpp/.sv`：**零改动**（判据数不变 = 8）⇒ DMA 未启动 ⇒ 基线行为保持；
      两形态（扁平 / 层次化）各自 `checks=8 fails=0`
- [x] T5.5 变异（**本批可判的两条**）：
      · **M7a**「删掉 `srcslave.w_last` 的 tie-off」⇒ 层次化发射 `1 undriven descendant input` + exit 1 ✅
      · **M7b**「`axil_bresp` 的接线写回缺陷形态（`out <<= in`）」⇒ 1 条 CHREQUIRE ERROR +
        `top_core_axil_bresp` 未驱动 + exit 1 ✅
      ⚠️ 原计划的 **M7**（`kDma` target → `kErr`）**挪到 C6**：需一级固件经 MMIO 配置 DMA 才可观测
      ⇒ 本批无判据 ⇒ 现在做就是无效变异

**本批实测（取证）**：

- 全量重建 **0 error**；`test_rv32i_full_core` 7 / `test_full_line_fetch_divergence` 88 /
  `test_full_mmio` 14 断言全绿；`tb_riscv_full_soc` 两形态 `checks=8 fails=0`
- 层次化产物：**14 module**（`top` · `Rv32iFullCoreTop` · `SocTraceCounter` · `AxiLiteCrossbar` ·
  `AxiDmaLiteRegs` · `AxiDma` · `TcmAxiSlave` · 5 stage + `HazardUnit` + `ForwardingMux_32_`）·
  发射 **0 ERROR** · 顶层端口 **9**
- 护栏：`verify_riscv_soc_core_ports --line {riscv-full,riscv-mini}` 双绿（69/67 与 53/51）+
  `--self-test` **10 投毒各自必红** · `verify_no_duplicate_rv32i_headers` PASS（C6 双线 51/67）·
  `verify_examples_rtl_sim`（本产品两行：`target` + `hier`·受 `RTL_SIM_LIST` 过滤）
  **全绿**（⑧ 四件套 · ⑧⁗ 端口身份 1:1 · ⑧' module 数 14）·
  `verify_examples_rtl_sim_coverage` / `verify_example_only_headers` / `verify_test_counts` /
  `verify_hierarchical_port_naming` 全绿

## 6. C6 —— 端到端「DMA 装载后核能取指」（AC6 · 母 ACs4-3）· **已完成（2026-12-02）**

- [x] T6.1 新增 `examples/riscv-full-soc/tests/test_dma_boot.cpp`（进 CTest · **1 用例 / 11 断言**）：
      一级固件经 **MMIO** 写 `SRC/DST/LENGTH/CTRL.start` → 轮询 `STATUS.done` → `jal` 到 `0x100`
      → 二级镜像（在**源记忆体**里，由 DMA 搬进 I-TCM）执行 1 条 `sw`
- [x] T6.2 期望值**手推**（**禁抄仿真输出**）：
      · `store_count == **5**` = 一级 4 条 MMIO `sw`（i=2/4/6/8）+ 二级 1 条
        ⇒ ⇒ **与 DMA / 轮询的拍数无关**（循环体里没有 store）⇒ 这是**承重**判据
        （`==4` ⇒ 二级没跑；`>5` ⇒ 有 store 被重放）
      · `writeback_count >= **7**`（**只判下界**：循环轮数由 DMA 完成时刻决定 ⇒ 钉死常数
        = 把时序写死，仓内 `examples-rtl-sim-targets.tsv` 的 note 明确反对）
      · 两计数单调不减 + 尾段不再增长 + `line_id == 2`
- [x] T6.3 变异 **3 条**（**各自必红** · 实测）：
      · **M8**「一级固件不写 `CTRL.start`」⇒ `store_count=3` ⇒ 红
      · **M9**「`DST` 写 `0x104`」⇒ 镜像落错位置、`0x100` 取到 0 ⇒ 非法指令 ⇒ `store_count=4` ⇒ 红
      · **M10**「去掉 `exmem_issued` 互锁」⇒ store 事件被重放 ⇒ `store_count=6` ⇒ 红
- [x] T6.4 锚点：`CTEST_TOTAL` riscv-full **4 → 5** · `EXAMPLES_TEST_SOURCES` riscv-full **4 → 5**
      · `include/cpu/AGENTS.md` 行数（9517 → **9526**）

**本批实测（取证）**：`test_dma_boot` **11/11** · `test_rv32i_full_core` 7 · `test_full_line_fetch_divergence` 88 ·
`test_full_mmio` 14 · `test_rv32i_full_soc` 10 · `tb_riscv_full_soc` checks=8 ·
mini 零回归 `tb_rv32i_soc` 24/0 · `tb_riscv_soc` 16/0 ·
`verify_full_fetch_isolation` PASS（R1/R2/R3 · 修复落在 `[full-stall]` 白名单内）·
`verify_rst_n_wiring` / `verify_input_port_required_registry` / `verify_no_duplicate_rv32i_headers` /
`verify_test_counts` 全绿

⚠️ **本批发现并修复两个真缺陷**（②是 C4 批修法的**纠错**）：见 `§11`。

**同批补登记**：`verify_example_assertion_quality.sh` 的 `CH4_ANCHOR` 加两行 ——
`test_dma_boot.cpp|…|11`（本批新增）与 `test_full_mmio.cpp|…|14`（**C4 批漏登记**）
⇒ ⇒ 该护栏的违规数 **3 → 1**（剩下那条 `test_rv32i_soc_dual_parity` 14≠15 是 §8 ② 的**预存红**）。

## 7. C7 —— 收口（AC8 · AC9）· **已完成（2026-12-02）**

- [x] T7.1 全量 `cmake --build`（**0 error**）+ 全量 `ctest -LE perf`（**284 / 285**）+
      `rv32i_rtl_sim_env.sh` / `verify_rv32i_official_rtl.sh` / `verify_examples_rtl_sim.sh`
      ⇒ ⇒ 唯一失败 = `test_rv32i_soc_dual_parity` **Timeout 900 s**（实测单跑 **718 s** 暖缓存）
      ⇒ 判据本身全绿 ⇒ `TIMEOUT 900 → 1500`（**只改时限**，注释写明依据；
      取证见验收报告 §2.1）
- [x] T7.2 护栏：`verify_product_lines` / `verify_guard_reachability` / `verify_public_api_visibility` /
      `verify_input_port_required_registry` / `verify_no_duplicate_rv32i_headers` / `verify_test_counts` /
      `verify_docs_links` / `verify_openspec_delta` / `verify_openspec_purpose` /
      `verify_example_only_headers` / `verify_dual_backend_parity` / `verify_hierarchical_port_naming` /
      `verify_agents_size` / `verify_full_fetch_isolation`（R1/R2/R3 + `--self-test`）
      ⇒ ⇒ 全绿（**两条已登记预存红除外**：`verify_port_naming` 5 条 · `verify_example_assertion_quality` 14≠15 ·
      `verify_example_test_wiring` 的 `test_rv32i_soc_dual_parity` 退出码 124 ⇒ 与 T7.1 同一台机器慢）
- [x] T7.3 文档：根 `AGENTS.md`（3 个锚点 + 历史注记）· `docs/CHANGELOG.md`（C6 一条 + C7 一条）·
      `include/cpu/AGENTS.md`（行数 + `[full-stall]` 叙事）· `examples/riscv-full/AGENTS.md`（C5 已改）·
      `.rddf/checks/product-lines.md`（重生成）
- [x] T7.4 验收报告 `.rddf/reviews/rv32i-full-dma-boot-2026-12-verify.md`
      （逐条 AC + 工具证据 + 遗留清扫 + 已用轮次 1/3）
- [x] **T7.6 补做 AC3 的单元级回归**（C3 批缺陷此前只有端到端覆盖）：
      `tests/test_axi_dma_lite_regs.cpp` 新增 **L6 基址无关译码**（88 → **102 断言 / 12 用例**）
      + 变异 **M11**（还原整地址比较 ⇒ 2 用例 / 10 断言失败 ⇒ 必红）
      ⇒ ⇒ 锚点 `DUAL_BACKEND_PARITY_PAIRS` **337 → 338**
- [x] T7.5 归档（`openspec archive` + `rddf archive-sync`）+ 回填母 improvement 的 ACs4-3 + roadmap C-B4
      ⇒ 归档目录 = `openspec/changes/archive/2026-12-02-rv32i-full-dma-boot-2026-12/` ·
      spec 合并 = `axi-dma-boot` **新建（+6）** · `axi-interconnect-routing` **~1 修改** ·
      `rddf archive-sync` ⇒ `iteration.json` 已对账

## 8. 预存红（**非本批引入 · 如实登记**）

| # | 护栏 | 现象 | 判定 |
|---|---|---|---|
| ② | `verify_example_assertion_quality.sh` | `examples/riscv-mini/tests/test_rv32i_soc_dual_parity.cpp` 的逐用例计数（**14**）与分析器报告的字面用例数（**15**）不符 | **pre-existing**：C-B3 的验收报告 §6 ③ 已取证归类为「分析器限制（raw string 破坏 brace-matching）」⇒ 与本 change 零因果 ⇒ 本 change 不修 |
| ① | `verify_port_naming.sh` | 5 条「未登记的非合规端口」：`include/axi4/tcm_axi_slave.h` 的 `rst_n` · `include/cpu/pipeline/rv32i_full_pipeline.h` 的 `instr_ready` / `data_ready` / `rst` / `data_read_data`（均**未具名**） | **pre-existing（基线取证）**：在 `HEAD` 的临时 worktree 上跑同一脚本 ⇒ ⇒ **同样 5 条** ⇒ ⇒ 与本 change 零因果（这些端口由 **C-B1′ / C-B2** 引入，当时未同步 `port-naming-exempt.tsv`）⇒ ⇒ **本 change 不修**（属另一 change 的范围：要么给它们具名（会改 full 线内部 module 的产物端口名），要么登记为存量债）|

## 9. C4 批**新发现的缺陷**（full 线流水线 · ① 已修复 · ② 已登记待另立）

**现象**（实测 trace · `examples/riscv-full/tests/test_full_mmio.cpp` 的临时打印）：

```
c14..c16  EM: valid=1 alu=0x80100000 (存 store · 数据 0xA5)      ← MMIO 写事务在途
c17      data_ready=1（MMIO 完成脉冲）⇒ store 事件 (0x80100000, 0xA5)  ✅
c18      EM: valid=1 alu=0x0      (仍是 store · 数据 0xA5)  ⇒ store 事件 (0x0, 0xA5)  ❌
c19..c21 EM: alu=0x80100004（下一条 lw）
```

**后果**：`addr=0` 不落在 MMIO 段 ⇒ `dcache.req=1` ⇒ **D-TCM 字 0 被写成 0xA5**
（后续 `lw x4,0(x0)` 读回 0xA5 ⇒ 可观测）。⇒ ⇒ AC4 的「MMIO store 后 D-TCM 同偏移未被写」**不成立**。

**关键对照**：**mini 线没有这个问题** —— `examples/riscv-mini/tests/test_rv32i_core_mmio.cpp`
的同一类程序断言 `stores == 1`（且 `store_addr == kMmioWriteAddr`）⇒ ⇒ 差异只能来自
**full 线的取指 fork / stall-flush 时序**（C-B3 的 `FullIfStage`），不是共享的 MMIO 旁路公式
（本批的 `dcache.req = data_req & !addr_in_mmio` 在 c17 那拍是**正确**的）。

**形态**：重放的那条 store 的 `alu_result = 0`、`rs2_data = 0xA5` ⇒ 等价于「`sw x2, 0(x0)`」
（rs1 被读成 x0）⇒ 指向 **ID 级在停顿释放拍的重读/译码 glitch**（或 EM 装载了一个
`valid=1` 但载荷为零的假条目）。

**处置**：见 `design.md §6`（待裁决）。

### ① 已修复（AC4 的污染判据靠它才成立）· ⚠️ **修法已于 C6 批被取代（见 §9 ③）**

**根因**（探针实测）：多拍 MEM 反压（MMIO 事务 / cache miss）期间 `id_stage.freeze = mem_stall`
把 ID/EX 冻在**那条访存指令**上，而该指令**同时**也在 EX/MEM 里 ⇒ ⇒ **释放沿**若照常
`EX/MEM ← EX`，同一条指令会被 MEM 级**再执行一次**；且此时前推档位已刷成**后继指令**的、
`idex_rs1_data` 是**写回前**的旧值 ⇒ ⇒ 重放那条的 `alu_result = 0` ⇒ 地址变形成 0 ⇒
**静默污染 D-TCM 字 0**。

**修法**：`include/cpu/pipeline/rv32i_full_pipeline.h` 加 `mem_stall_d1`（上一拍 `mem_stall`），
并把 `exmem_en` 改成 `valid_out & !mem_stall & !mem_stall_d1` ⇒ ⇒ **释放沿让 EX/MEM 保持**。
⚠️ **只改 full 线的 fork**（共享 `pipeline/rv32i_pipeline.h` **零 diff**）—— 因为该缺陷只在
full 线可观测（mini 的同型程序 `stores == 1` 通过）。
**验证**：修前 store 事件 4 条（含 `(0x0, 0xA5)`）、D-TCM 字 0 被污染；修后 **3 条精确**、
字 0 未被写、`test_full_mmio` 14 断言全绿；full 线既有判据（`test_rv32i_full_core` /
`test_full_line_fetch_divergence` / `tb_riscv_full_soc checks=8`）同批复绿。

### ② 已登记待另立（**不污染状态** · 但浪费一次总线事务）

**现象**：MMIO **读**（`lw`）在反压释放沿之后会**再发一次同地址、同数据**的 AR
（实测 `ar_count = 2`，两笔地址都是 `0x8010_0004`，读回值都正确）。
**性质**：读是幂等的 ⇒ 不改状态、不污染内存；但多一笔总线事务（带宽浪费），
且对「读有副作用」的下游（本仓当前没有）会是缺陷。
**为什么本批不修**：它与 ① 同源（释放沿的相位），但修 ① 的 `exmem_en` 门控不足以覆盖它
—— 本批试过「释放拍给 ID/EX 装气泡」，结果**把真正的 `lw` 吃掉**（`ar_count = 0`）⇒
说明 ID/IF 的相位关系比 ① 复杂，需要单独的波形分析（不属「顺手修」的范围）。
**判据现状**：`test_full_mmio` 对 AR 断言 `>= 1` **且地址正确**（不是 `== 1`），并在用例里
写明原因 ⇒ ⇒ 不掩盖、也不假绿。

## 10. C5 批发现的**护栏缺陷 / 记账漏项**（已处置 · 1 条待根治）

**① `verify_rst_n_wiring.sh` 的 `has_comp` 只做裸子串匹配，不剥块注释** ⇒ ⇒ 测试文件里
**注释中提及**组件名（本次 = `test_full_mmio.cpp` 里 `TcmAxiSlave` 的一句注释）就会被判成
「该文件模拟了一个 mandatory-`rst_n` 的 DUT」⇒ ⇒ 要求 `sim.set_input_value(io().rst_n, 1)`
⇒ ⇒ **假阳性**（该用例模拟的是 `Rv32iFullCoreTop`，它没有 `rst_n`，只有 `ext_rst`）。

- **本次处置**：改写那行注释（`TcmAxiSlave` → 「TCM 从口」）⇒ ⇒ 零语义损失、零判据放松。
- **待根治（另立）**：`has_comp` 的匹配前 MUST 剥掉 `//` 与 `/* … */`（剥注释只会让判据
  **更准**，不会放松）⇒ ⇒ 属**共享护栏**改动，不并入本 change（需自带投毒自证）。

**② `include/cpu/AGENTS.md` 的行数自述 C4 批漏算 1 行**（9516 vs 实测 9517）⇒ 根因是
`[full-stall]` 标记那一行在「算行数 → 写 AGENTS」之后才加 ⇒ ⇒ 本轮已订正（含叙事里的
`9504 → 9517`）。⚠️ 这正是 `verify_no_duplicate_rv32i_headers.sh` C5 的判据 ⇒ C4 批**没跑**
该护栏才漏过 ⇒ ⇒ 教训：**行数叙事与源码行 MUST 同批同验证**。

## 11. C6 批**发现并修复**的缺陷（② 是**对 C4 修法的纠错**）

### ① C3 批的 `AxiDmaLiteRegs` **地址译码用整条 32 位地址** ⇒ 在 SoC 里全部静默失效

**现象**（C6 端到端首跑）：`store_count == 4`（4 条 MMIO 写**都完成**了）但 `STATUS` 读回恒 0、
DMA 从不启动（`srcslave.r_active` 恒 0）。

**根因**：`sel_of(a, off) = (a == off)` ⇒ 只有**基址为 0** 时命中。上游 `AxiLiteCrossbar`
**不剥离基址**（与 `axi_gpio.h` 的 `(addr >> 2) & 3` 同一约定）⇒ SoC 里看到的是 `0x8010_6008`
⇒ 与 `0x08` 永不相等 ⇒ 写被吞（DECERR）、读恒 0。C3 的单测只驱动**局部偏移**（0x00..0x40）
⇒ 结构性覆盖不到。

**修法**：改比「**窗口内偏移**」（`addr & (kWindowBytes-1)`，4 KiB）⇒ 段内 `0x20` 仍**不**别名到
`CTRL`（C3 的 anti-alias 用例保持 PASS）；SoC 加 `static_assert(kWindowBytes == riscv::kDma.size)`。

### ② 多拍 MEM 反压期间同一条指令被**再锁进 EX/MEM**（C4 的修法是错的）

**现象**（C6 逐拍 trace）：MMIO store 之后，`store_count` 出现**多余事件**且地址/数据变形
（`sw x8,16(x5)` 的 `wdata` 变成上一条 store 的**地址**）。

**根因**：反压期间若 ID/EX 因 **IF/ID 冒泡**（`io().valid = 0`）而**保持**旧指令，
`exmem_en = valid_out & !mem_stall` 会在**释放拍**把 ID/EX 里那条**已经进过 EX/MEM** 的指令
**再锁一次** ⇒ 重发射；此时前推档位已刷成后继指令、`idex_rs1_data` 是写回前旧值 ⇒ 变形。

**C4 的修法为什么错**：它把 `exmem_en` 加了 `!mem_stall_d1`（释放拍**不**锁）⇒ ⇒ 当反压开始时
指令**已站在 EX**（未进 EX/MEM）时，释放拍不锁就把那条指令**丢掉**（实测：丢 `addi x8,16`
⇒ 后继 store 的 `wdata = 0` ⇒ LENGTH 写成 0 ⇒ DMA 永不启动）。

**修法（取代 C4）**：「**已发射**」互锁
```cpp
auto exmem_issued = ch_reg<ch_bool>(ch_bool(false), "exmem_issued");
auto idex_takes_new = id_stage.io().valid & !mem_stall;      // 与 id_stage 内部 idex_update_en 同构
auto exmem_en = id_stage.io().valid_out & !mem_stall & !exmem_issued;
exmem_issued->next = select(!id_stage.io().valid_out, ch_bool(false),
                            select(idex_takes_new, ch_bool(false),
                                   select(exmem_en, ch_bool(true), exmem_issued)));
```
⇒ 同一 ID/EX 内容**至多**进 EX/MEM 一次；ID/EX 真换指令时清零 ⇒ **不重发射、也不丢指令**。
⚠️ `freeze` **恢复与共享件逐字相同**（`= mem_stall`）；`mem_stall_d1` 已删（ZERO-DEBT）。
⚠️ 只落 full 线 fork（`[full-stall]` 标记 · 共享 `rv32i_pipeline.h` **零 diff**）。
⚠️ **共享件有同一处写法**（mini 线因 `data_ready` 时序不触发）⇒ 登记为**共享侧残留**，
  由 `include/cpu/AGENTS.md` 的叙事指回本节（不在本 change 修：改共享件会破 AC-1 的零 diff）。
