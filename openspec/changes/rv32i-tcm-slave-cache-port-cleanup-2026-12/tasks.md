# Tasks: TCM 从口与 D-L1 的死端口 / 并发窗口收口

> **立项**：2026-12-03 · 母 improvement = `.rddf/improvements/rv32i-soc-platform-2026-11.md`
> （C-B5a 的 `design.md §9.1` R1–R3）· roadmap = `.rddf/roadmap/soc-bus-changes-2026-11.md`
> **前置**：C-B5a ✅ 已归档

## 0. 开工前

- [ ] T0.1 **R1 修法定案**（候选 ①/②/③，见 `design.md` §3）⇒ ⇒ 选 ② ⇒ ⇒ **停下**（违反单端口语义）
- [ ] T0.2 **R2 / R3 处置定案**（甲 移除 / 乙 扶正 ⇒ ⇒ 选乙 ⇒ ⇒ **停下**（本批定位改变 ⇒ 需决策））
- [ ] T0.3 影响面核对（`design.md` §5 的表）⇒ ⇒ 确认**核端口面 117 不变**

## 1. c1 —— R1（AR/W 并发窗口 ⇒ 丢 W beat ⇒ 从口死锁）

- [ ] T1.1 修 `include/axi4/tcm_axi_slave.h`（按 T0.1 的结论）
- [ ] T1.2 `tests/test_tcm_axi_slave.cpp` 新增：构造「AW 已握手 · W beat 未到」窗口并发 AR
      ⇒ ⇒ 断言 W beat **不丢**（写生效）⇒ ⇒ 且从口**不死锁**（后续事务可继续）
- [ ] T1.3 期望值**手推**（禁抄仿真输出）
- [ ] T1.4 变异：还原缺陷形态 ⇒ ⇒ MUST 转红 ⇒ ⇒ 还原 + **重建** ⇒ 复绿
- [ ] T1.5 吞吐影响量化（写/读交替的拍数变化）⇒ ⇒ 记进验收报告

## 2. c2 —— R2 / R3（死输入 / 死端口 ⇒ 移除）

- [ ] T2.1 移除 `TcmAxiSlave::tcm_ready` + 同步所有实例化点与测试
- [ ] T2.2 移除 `DCacheSync` 的 `b_resp` / `b_valid` / `b_ready` + 同步实例化点与测试
- [ ] T2.3 `.rddf/checks/public-api-surface.md` 的「已移除 / 已改名的公开符号」MUST 加两行
- [ ] T2.4 `.rddf/checks/public-api-removals.tsv` MUST 加对应**机械探针**
- [ ] T2.5 `scripts/verify_public_api_visibility.sh` 的锚点（`EXPECTED_PROBES` /
      `EXPECTED_REMOVAL_ROWS`）MUST 同批重算 ⇒ ⇒ 护栏 MUST 自行转红过一次（棘轮）
- [ ] T2.6 `docs/CHANGELOG.md` MUST 加「用户可见变更」条目（下游迁移指引）
- [ ] T2.7 零消费者核对（仓内 grep + **判据**：`verify_public_api_visibility` 的 `removed` 探针）
- [ ] T2.8 ⚠️ **核端口面 MUST 逐字不变（117）** ⇒ ⇒ `verify_riscv_soc_core_ports --line riscv-full` 绿

## 3. c3 —— 收口

- [ ] T3.1 零回归：`test_cache_sync` · `test_cache_pipeline_integration` · `riscv_mini_cache_smoke`
      · 核级三条 · `test_dma_boot` · 双后端覆盖锚点**逐字不变**
- [ ] T3.2 受影响锚点 / 期望源 / 护栏全绿
- [ ] T3.3 验收报告（逐条 AC + 工具证据 + 遗留清扫 + 已用轮次）
- [ ] T3.4 归档 + 回填母 improvement + roadmap 行

## 4. 预存红

| # | 护栏 | 现象 |
|---|---|---|
| ① | `verify_port_naming.sh` | 5 条未登记端口（`tcm_axi_slave.h` 的 `rst_n` · `rv32i_full_pipeline.h` 的 4 根）⇒ ⚠️ **本批动 `tcm_axi_slave.h`** ⇒ ⇒ MUST 一并登记 |
| ② | `verify_example_assertion_quality.sh` | `test_rv32i_soc_dual_parity` 逐用例 14 ≠ 15 |
| ③ | `verify_example_test_wiring.sh` / `run_all_ported_tests.sh` | 退出码 124（机器速度）|
| ④ | `update_test_count_anchors.sh --check` | **空转**（分组锚点下「跳过」而绿）|
