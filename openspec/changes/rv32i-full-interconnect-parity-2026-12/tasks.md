# Tasks: full 互连的**产物面路由等价判据**

> **立项**：2026-12-03 · 母 improvement = `.rddf/improvements/rv32i-soc-platform-2026-11.md`
> （残余项③）· roadmap = `.rddf/roadmap/soc-bus-changes-2026-11.md`（**C-B5b 之外的独立行**）
> **前置**：C-B5a ✅ 已归档

## 0. 开工前

- [x] T0.1 **Q1 = 已裁决（2026-12-03 · 用户采纳 ①）** ⇒ ⇒ 根端口面 **9 不变** · 命中侧哨兵闭环 +
      **DECERR 活性侧 liveness** · 码值面归互连层 ⇒ ⇒ **读法 = 「产物面判据的边界」**（用户明确确认）
      ⇒ ⇒ 载体 = `.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md` §2 + 末尾 dated
      ⇒ ⇒ ⇒ **Q1 已从 architect 裁决项降级为 builder 的判据设计项** ⇒ ⇒ **未闭不得进 p2** 的闸门**已闭**
- [x] T0.2 Q2 / Q3 定案（扁平 vs 层次化 · 是否加 `verilator_e2e` 标签）⇒ ⇒ **两者都要** / **是**
      ⇒ ⇒ 理由与载体 = `design.md` §3.2（2026-12-03 · builder · 判据设计项）
- [x] T0.3 **缺口盘点**（库层 / 装配层 / 产物级）落盘 ⇒ ⇒ 明确「库层已覆盖」并**引用**既有用例
      ⇒ ⇒ 盘点表 = `design.md` §2（p1 批 · 2026-12-03）⇒ ⇒ ⚠️ **ADR-077 残余项**（`kind` 归属 ⇒
      roadmap **C-D3**）对判据**无影响**（判据只依赖**窗口表语义**）⇒ ⇒ 已登记在 §2 的分层表里

## 1. p1 —— 盘点与定案

- [x] T1.1 三层覆盖盘点表（落 `.rddf/checks/` 或本 change 的 `design.md` §2）⇒ ⇒ 落 `design.md` §2
      ⇒ ⇒ ⚠️ **三个必答项**（architect 建议书 §2.5 第 3 条 · **MUST 先答再动判据**）**已答**
      ⇒ ⇒ 载体 = `design.md` §3.1（2026-12-03）：
      ① **full 核 D 侧吃 DECERR 后 = 「继续」**（不是 trap）⇒ ⇒ 证据 = `DCacheSync` 的 `r_resp` /
      `b_resp` **零读取点**（声明在 :108/:129 · 全仓零消费）⇒ ⇒ DECERR 码值对核不可见 ⇒ ⇒
      ⇒ ⇒ **liveness 判据的手推终值 = 「后续指令全部退休 ⇒ `writeback_count` 到达手推终值」**
      （mini **A8** 同型：移植的是**形状**，不是数字）；
      ② **`tb_riscv_full_soc` 对未知 flag = fail-closed**（exit 2 + FATAL · `tb_riscv_full_soc.cpp:234-238`）
      ⇒ ⇒ ⇒ **不是**建议书 §3.2 担心的「静默吞掉 ⇒ 假绿」⇒ ⇒ **C-D3 的实现层** MUST 先让 full TB
      实现 `--check-products`（mini 的 `tb_riscv_soc` 已实现）⇒ ⇒ 否则改 ④″ 的口径；
      ③ **哨兵 MUST 非零**（`0xDEADBEEF` 之类）· 且 `store_count` / `writeback_count` **只能作辅助**
      （事件源 = 核提交脉冲 + D-L1 write-through 不等写响应 ⇒ ⇒ **对路由盲**）
- [x] T1.2 引用既有 `test_axi_interconnect_4x4` 双后端用例（**MUST NOT** 新建同型库层用例）
      ⇒ ⇒ 盘点表已点名其覆盖面（23 对 = 46 TEST_CASE / 474 断言 · 含 DECERR + ID 回显）⇒ ⇒ **引用，不新建**
- [x] T1.3 观测方案落 `design.md` §3（**留痕** + 根端口面 9 不变的自证）⇒ ⇒ §2 的分层表 + §3.1 + §3.2

### 1.1 p1 批进度记录（2026-12-03 · builder）

**本批是「盘点 + 定案」批（**零代码改动**）** ⇒ ⇒ 产物 = `design.md` 的三层盘点表 + 三个必答项的答案
+ Q2/Q3 的定案 + 本记录。

⚠️ **p1 ⇒ p2 的交界（判据设计已定 ⇒ p2 可开工）**：
① **命中侧** = 哨兵 write → `lw` readback == 哨兵（**非零**）⇒ ⇒ 主判据；
② **DECERR 活性侧** = 独立小程序（未映射地址的 `lw`）⇒ ⇒ `writeback_count` == 手推终值
⇒ ⇒ 与 mini A8 同型；
③ **码值 / ID 回显 / `rlast`** = **互连层已覆盖**（U4/U5 + 库层双后端）⇒ ⇒ **本批 MUST NOT** 新建同型库层用例
⇒ ⇒ **MUST 如实登记该分层**（不得写成「DECERR 不可观测」）；
④ 两种产物形态（扁平 / 层次化）**都要**（Q2）⇒ ⇒ 顶层端口表同源 ⇒ ⇒ 复用同一组期望值；
⑤ 同批加 `verilator_e2e` 标签（Q3）⇒ ⇒ T3.1 MUST 重算 `VERILATOR_E2E_TOTAL`。

⚠️ **仍未闭的项（p2 的前置）**：**根端口面用什么做「命中侧」的代理**（9 根里哪些可观测）
⇒ ⇒ 属 p2 的判据设计 ⇒ ⇒ 本批只钉**约束**（非零哨兵 + 闭环 + 计数只作辅助）。


## 2. p2 —— 产物面判据

- [ ] T2.1 载体 = **hand-crafted dual**（同一 `TEST_CASE` 内 2×`ch_device` + 2×`Simulator`）⇒ ⇒ 比对根端口
      **可变量**（`store_count` / `writeback_count`；`line_id` 常量）逐拍一致
      ⚠️ `DUAL_BACKEND_TEST_PAIR` 宏**不能**做跨后端逐拍 diff（mini 先例 `test_rv32i_soc_dual_parity.cpp:20-23`）
      ⇒ ⇒ MUST 进 `scripts/lib/dual_backend_parity.py` 的 `HANDCRAFTED_DUAL` 白名单（见 T2.6）
- [ ] T2.2 **手推绝对期望**：① 命中侧 = 非零哨兵 write → `lw` → **控制流判别**（两条路径的计数差手推）；
      ② 未映射侧 = DECERR 活性（`writeback_count` 手推终值）；码值/ID 不在产物面（引用互连层用例）
- [ ] T2.3 覆盖 **≥ 2 个场景**（一命中 / 一未映射）⇒ ⇒ 地址约束：命中用 **D-TCM**（s1）；未映射用
      **非 MMIO 且不在任何窗口**的地址（如 `0x9000_0000`；或 `0x8010_8000` 以钉 MMIO 边界）
      ⇒ ⇒ **MUST NOT** 用 `0x8010_0000`（full 核把 MMIO 段改道 `axil` · `rv32i_full_core_top.h:366-370` ⇒ 判据打空）
      ⇒ ⇒ **MUST NOT** 用 `0xF000_0000` / `0xF001_0000`（C-B6 的 w2/w3；ADR-086 后 w3 = L2）
- [ ] T2.4 变异自证（窗口表 base 错开 / 段序错位）⇒ ⇒ MUST 转红 ⇒ ⇒ 还原 + 重建 ⇒ 复绿
- [ ] T2.5 层次化产物形态**同样覆盖**（`--emit-rtl --hierarchical` + 同一份手写 `.sv` TB 的断言；不声称逐拍）
- [ ] T2.6 **白名单与锚点**：`HANDCRAFTED_DUAL` 加本用例（`dual_backend_parity.py` 自检 fixture MUST 同批过）；
      `DUAL_BACKEND_PARITY_TOTAL` 73 → **74** · `..._PAIRS` **339 不变**；
      `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` 按 T2.1 的 ctest 载体决定（新增 target ⇒ 同批重算）
- [ ] T2.7 扁平/层次化产物面：`examples-rtl-sim-targets.tsv` 两行的 checks 计数 + `examples-rtl-expectations.md#riscv-full-rv32i-soc` 同批更新

## 3. p3 —— 收口

- [ ] T3.1 锚点重算（`DUAL_BACKEND_PARITY_TOTAL` 73 → **74** · `..._PAIRS` **339 不变** · `CTEST_TOTAL` /
      `VERILATOR_E2E_TOTAL` 按 T2.1 的载体同批重算）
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
