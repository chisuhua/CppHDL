# Tasks: full 互连的**产物面路由等价判据**

> **立项**：2026-12-03 · 母 improvement = `.rddf/improvements/rv32i-soc-platform-2026-11.md`
> （残余项③）· roadmap = `.rddf/roadmap/soc-bus-changes-2026-11.md`（**C-B5b 之外的独立行**）
> **前置**：C-B5a ✅ 已归档

## 0. 开工前

- [ ] T0.1 **Q1 = architect 裁决项**（可观测手段）⇒ ⇒ ⚠️ **A2 已闭** ⇒ ⇒ ③（加根端口观测口）的代价
      **已明确**（触碰 **ADR-077 D3**）⇒ ⇒ ①② 仍是可走的两条 ⇒ ⇒ **MUST NOT 由 builder 自选**
      ⇒ ⇒ **未闭不得进 p2**
- [ ] T0.2 Q2 / Q3 定案（扁平 vs 层次化 · 是否加 `verilator_e2e` 标签）
- [ ] T0.3 **缺口盘点**（库层 / 装配层 / 产物级）落盘 ⇒ ⇒ 明确「库层已覆盖」并**引用**既有用例
      ⇒ ⇒ ⚠️ 盘点 MUST 记录**ADR-077 残余项**（`kind` 归属待裁决 ⇒ roadmap **C-D3**）对判据的**无影响**
      （判据只依赖**窗口表语义**）

## 1. p1 —— 盘点与定案

- [ ] T1.1 三层覆盖盘点表（落 `.rddf/checks/` 或本 change 的 `design.md` §2）
      ⇒ ⇒ ⚠️ **三个必答项**（architect 建议书 §2.5 第 3 条 · **MUST 先答再动判据**）：
      ① **full 核 D 侧吃 DECERR 后是「继续」还是「trap」**（mini 先例 = 继续）⇒ ⇒ 决定 liveness 判据的
      **手推终值**；② `tb_riscv_full_soc` 对**未知 CLI flag** 的解析行为（决定护栏 ④″ 是 fail-open 还是
      fail-closed）⇒ ⇒ 与 C-D3 的盘点联动；③ **哨兵值 MUST 非零**（0 时「正确值」与「DECERR 应答数据」
      不可区分）⇒ ⇒ 且 `store_count` / `writeback_count` **只能作辅助**（对路由盲）
- [ ] T1.2 引用既有 `test_axi_interconnect_4x4` 双后端用例（**MUST NOT** 新建同型库层用例）
- [ ] T1.3 观测方案落 `design.md` §3（**留痕** + 根端口面 9 不变的自证）

## 2. p2 —— 产物面判据

- [ ] T2.1 双后端用例（解释器 vs Verilog 产物 · 逐拍可观测面全等）
- [ ] T2.2 **手推绝对期望**（命中段的可观测效应 · 未映射段的 DECERR + ID 回显）
- [ ] T2.3 覆盖**至少两个窗口**（一命中 / 一未映射）
- [ ] T2.4 变异自证（窗口表 base 错开 / 段序错位）⇒ ⇒ MUST 转红 ⇒ ⇒ 还原 + 重建 ⇒ 复绿
- [ ] T2.5 层次化产物形态**同样覆盖**（若 Q2 选「两者都要」）

## 3. p3 —— 收口

- [ ] T3.1 锚点重算（`VERILATOR_E2E_TOTAL` · `DUAL_BACKEND_PARITY_TOTAL` · `..._PAIRS`）
- [ ] T3.2 期望源 / 登记面 / 受影响护栏全绿
- [ ] T3.3 mini 零回归 + 既有 full 判据逐字仍绿
- [ ] T3.4 验收报告 + 归档 + 回填母 improvement + roadmap 行

## 4. 预存红

| # | 护栏 | 现象 |
|---|---|---|
| ① | `verify_port_naming.sh` | 5 条未登记端口（`tcm_axi_slave.h` · `rv32i_full_pipeline.h`）|
| ② | `verify_example_assertion_quality.sh` | `test_rv32i_soc_dual_parity` 逐用例 14 ≠ 15 |
| ③ | `verify_example_test_wiring.sh` / `run_all_ported_tests.sh` | 退出码 124（机器速度）|
| ④ | `update_test_count_anchors.sh --check` | **空转**（分组锚点下「跳过」而绿）|
