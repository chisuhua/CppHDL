# Tasks: full 线 **L2 + DRAM**（C-B5b）

> **立项**：2026-12-03 · 母 improvement = `.rddf/improvements/rv32i-soc-platform-2026-11.md`
> （**S4c-3**）· roadmap = `.rddf/roadmap/soc-bus-changes-2026-11.md` **C-B5b**
> **前置**：C-B5a ✅ 已归档（2026-12-03）· A1 / A2（architect 的 dated addendum）**不阻塞实施**
> 但**阻塞归档**（见 proposal §前置）

## 0. 开工前（**未完成 ⇒ 不得进 b1**）

- [ ] T0.1 **Q1（DRAM 初值装载通道）= architect 裁决项** ⇒ ⇒ ⚠️ **候选③（DMA 写 DRAM）已被 A1 排除**
      （`docs/adr/ADR-078-...md` §7.5 · 「DMA 目标 = I-TCM」锁死）⇒ ⇒ 候选只剩 **①②**
      ⇒ ⇒ 两条都触碰 **ADR-077 D3**（根端口面 9）⇒ ⇒ **MUST NOT 由 builder 自选**
      ⇒ ⇒ **未闭不得进 b1**
- [ ] T0.2 **Q2 / Q3（L2 形态与参数）定案** ⇒ ⇒ 结论 MUST 写进 `design.md` §3（**留痕**）
- [ ] T0.3 确认 `AxiInterconnect4x4` 的 **s2 / s3** 预留口径与窗口表段序一致
      （`AxiAddrWindow` **无 `target`** ⇒ ⇒ 段序 == 从口下标 ⇒ ⇒ 段序不可乱）

## 1. b1 —— 地址表 + 窗口表扩段（**零行为变化**）

- [ ] T1.1 `include/cpu/riscv/rv32i_mem_map.h` 加 L2 段与 DRAM 段（两两不重叠 + 编译期断言）
      ⇒ ⇒ ⚠️ **必答项（architect 建议书 §7）**：`openspec/specs/verilator-rv32i-e2e/spec.md:185` 的
      `prog_*` 条款归属 —— **已核实为 mini 线专属**（上下文 = `Rv32iPipelineTop` 装配 `InstrTCM`/`DataTCM`）
      ⇒ ⇒ 与 full 线的 `prog_*` 语义变更**无碰撞** ⇒ ⇒ 但**实施时 MUST 复核该行未被泛化**
      （若已被改成两线通用 ⇒ ⇒ spec delta 面再加一条）
      ⇒ ⇒ ⚠️ **设备与窗口的绑定 MUST 在本批定**（s2 = L2 · s3 = DRAM —— 与 roadmap / design §2 一致；
      **结构性事实** = 窗口下标 == 从口下标 ⇒ ⇒ w2 ↔ s2 · w3 ↔ s3）
- [ ] T1.2 `FullSocInterconnectMap` 加两段（逐段 `static_assert` + MMIO 非重叠断言仍在）
- [ ] T1.3 既有段的地址与大小**逐字未变** ⇒ ⇒ 既有判据逐字仍绿
- [ ] T1.4 ⚠️ **中间态登记**：s2 / s3 已在表里但**仍 tie 0** ⇒ ⇒ 访问这两段 = **路由但无响应**
      （**不是** DECERR）⇒ ⇒ 该形态 MUST 在判据里被钉住（承 C-B5a 的 U6 先例）

## 2. b2 —— SoC 级 DRAM（可编程数组）

- [ ] T2.1 DRAM 从设备（`ch_mem` + 装载 API · 形态按 T0.1 结论）
- [ ] T2.2 判据：装载值 ⇒ 读回同值；未装载处读回**确定值**
- [ ] T2.3 判据：DRAM 段访问 ⇒ 路由到 **s3**（其余从口 MUST NOT 被选中）
- [ ] T2.4 变异自证 ≥ 2 条（各自必红 ⇒ 还原 ⇒ 重建 ⇒ 复绿）

## 3. b3 —— SoC 级 L2（write-through）

- [ ] T3.1 L2 从设备（形态按 T0.2 / T0.3 结论 · **不持 dirty line**）
- [ ] T3.2 判据：经 L2 的写 ⇒ **下一级（DRAM）可见** ⇒ ⇒ L2 **无 dirty 位**
- [ ] T3.3 判据：L2 段访问 ⇒ 路由到 **s2**（其余从口 MUST NOT 被选中）
- [ ] T3.4 变异自证 ≥ 2 条（把 L2 改成 write-back ⇒ 「下一级可见」红）

## 4. b4 —— 收口

- [ ] T4.1 全部受影响锚点 / 护栏 / 期望源 / 登记面同批重算且全绿
- [ ] T4.2 mini 零回归（八条 mini 护栏 + `tb_rv32i_soc` / `tb_riscv_soc` 逐字仍绿）
- [ ] T4.3 验收报告（逐条 AC + 工具证据 + 遗留清扫 + 已用轮次）
- [ ] T4.4 归档（`openspec archive` + `rddf archive-sync`）+ 回填母 improvement + roadmap C-B5b 行
- [ ] T4.5 ⚠️ **归档前**：A1 / A2 两条 dated addendum MUST 有结论（否则主 spec 与 ADR 的拓扑口径继续分叉）

## 5. 预存红（**非本批引入 · 如实登记**）

| # | 护栏 | 现象 |
|---|---|---|
| ① | `verify_port_naming.sh` | 5 条未登记的非合规端口（`tcm_axi_slave.h` 的 `rst_n` · `rv32i_full_pipeline.h` 的 4 根）|
| ② | `verify_example_assertion_quality.sh` | `test_rv32i_soc_dual_parity` 逐用例计数 14 ≠ 分析器 15 |
| ③ | `verify_example_test_wiring.sh` / `run_all_ported_tests.sh` | `test_rv32i_soc_dual_parity` / `tb_riscv_soc` / `tb_riscv_full_soc` 退出码 124（机器速度）|
| ④ | `update_test_count_anchors.sh --check` | **空转**（只认标量锚点 ⇒ 分组形态下「跳过」而绿）|
