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

- [x] T2.1 载体 = **hand-crafted dual**（同一 `TEST_CASE` 内 2×`ch_device` + 2×`Simulator`）⇒ ⇒ 比对根端口
      **可变量**（`store_count` / `writeback_count`；`line_id` 常量）逐拍一致
      ⚠️ `DUAL_BACKEND_TEST_PAIR` 宏**不能**做跨后端逐拍 diff（mini 先例 `test_rv32i_soc_dual_parity.cpp:20-23`）
      ⇒ ⇒ MUST 进 `scripts/lib/dual_backend_parity.py` 的 `HANDCRAFTED_DUAL` 白名单（见 T2.6）
- [x] T2.2 **手推绝对期望**：① 命中侧 = 非零哨兵 write → `lw` → **控制流判别**（两条路径的计数差手推）；
      ② 未映射侧 = DECERR 活性（`writeback_count` 手推终值）；码值/ID 不在产物面（引用互连层用例）
- [x] T2.3 覆盖 **≥ 2 个场景**（一命中 / 一未映射）⇒ ⇒ 地址约束：命中用 **D-TCM**（s1）；未映射用
      **非 MMIO 且不在任何窗口**的地址（如 `0x9000_0000`；或 `0x8010_8000` 以钉 MMIO 边界）
      ⇒ ⇒ **MUST NOT** 用 `0x8010_0000`（full 核把 MMIO 段改道 `axil` · `rv32i_full_core_top.h:366-370` ⇒ 判据打空）
      ⇒ ⇒ **MUST NOT** 用 `0xF000_0000` / `0xF001_0000`（C-B6 的 w2/w3；ADR-086 后 w3 = L2）
- [x] T2.4 变异自证（窗口表 base 错开 / 段序错位）⇒ ⇒ MUST 转红 ⇒ ⇒ 还原 + 重建 ⇒ 复绿
- [x] T2.5 层次化产物形态**同样覆盖**（`--emit-rtl --hierarchical` + 同一份手写 `.sv` TB 的断言；不声称逐拍）
- [x] T2.6 **白名单与锚点**：`HANDCRAFTED_DUAL` 加本用例（`dual_backend_parity.py` 自检 fixture MUST 同批过）；
      `DUAL_BACKEND_PARITY_TOTAL` 73 → **74** · `..._PAIRS` **339 不变**；
      `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` 按 T2.1 的 ctest 载体决定（新增 target ⇒ 同批重算）
- [x] T2.7 扁平/层次化产物面：`examples-rtl-sim-targets.tsv` 两行的 checks 计数 + `examples-rtl-expectations.md#riscv-full-rv32i-soc` 同批更新

## 2.1 p2 批进度记录（2026-12-05 · builder 自查）

**载体**：
- `examples/riscv-full-soc/tests/full_soc_program.h`（固件 + 手推期望的**单一份** C++ 侧真相）
- `examples/riscv-full-soc/tests/test_full_soc_dual_parity.cpp`（hand-crafted dual · 新 ctest target）
- `examples/riscv-full-soc/tb_riscv_full_soc.cpp` / `.sv`（产品级 TB 换成同一条 13 字固件）

**判据形状（Q1 = ① 的边界）**：

| 判据 | 内容 | 失败时的终值（手推） |
|---|---|---|
| **C4 / 活性** | `store_count == 2`：第二条 `sw`（字 11）只能由「跨过 DECERR 读后继续执行」产生 | 挂死 / trap ⇒ **1** |
| **C5 / 命中侧闭环** | `writeback_count == 9`：读回 == 哨兵 `0xDEADB5A5` ⇒ `bne` 不跳 ⇒ 字 7 执行 | 读回错 ⇒ **8** |
| **P1（dual）** | 两后端逐拍 `store_count` / `writeback_count` / `line_id` 全等 | 任一分歧 ⇒ 逐拍 INFO 定位 |

| 验证 | 命令 | 结果 |
|---|---|---|
| C++ 产品 TB（解释器路径） | `./build/examples/riscv-full-soc/tb_riscv_full_soc` | `store=2 wb=9` · `RESULT: checks=8 fails=0` |
| hand-crafted dual | `ctest -R '^test_full_soc_dual_parity$'` | **Passed（33 s · 暖缓存）** · 310 断言全过 |
| 逐拍一致性 | `FULL_SOC_DUAL_DEBUG=400` | 两后端**逐拍全等**；程序在**第 61 拍**达终值（窗口 300 ⇒ 余量 > 4x）|
| 产物面（扁平 + 层次化） | `scripts/verify_examples_rtl_sim.sh` | **PASS（20 项）** · 两形态 `checks=8 fails=0` |
| 变异 R1（窗口表 base 错开 +0x4000） | 改 map ⇒ 重建 ⇒ 跑 | `store=2 wb=8` ⇒ `fails=1`（**只** C5 红）· dual 同红（2 断言）|
| 变异 R2（段序错位 w0↔w1） | 同上 | `store=0 wb=0` ⇒ `fails=2`（C4 + C5 红）|
| 还原 + 重建 | 同上 | **复绿**（`fails=0` · dual 310 断言全过）|
| 锚点重算 | `verify_test_counts` / `verify_dual_backend_parity` | `CTEST_TOTAL` riscv-full **7** · `VERILATOR_E2E_TOTAL` riscv-full **1** · `DUAL_BACKEND_PARITY_TOTAL` **74** · `PAIRS` **339** |
| 预算登记 | `verify_runtime_budget_registry --check --build-dir build` | PASS（`test_full_soc_dual_parity` · any · 900 s == ctest TIMEOUT）|
| 全量零回归（T3.3） | `ctest -LE perf --output-on-failure` | **287 / 287 通过**（2556 s · exit 0；`verilator_e2e` **88** 条）|
| examples 运行护栏 | `run_all_ported_tests.sh` | **PASS 30 / FAIL 0 / TIMEOUT 0** |

⚠️ **本记录是 builder 的自查证据，不是验收判定**（T3.4 交 verifier）。

## 3. p3 —— 收口

- [x] T3.1 锚点重算（`DUAL_BACKEND_PARITY_TOTAL` 73 → **74** · `..._PAIRS` **339 不变** · `CTEST_TOTAL` /
      `VERILATOR_E2E_TOTAL` 按 T2.1 的载体同批重算）
- [x] T3.2 期望源 / 登记面 / 受影响护栏全绿 ⇒ ⇒ `verify_examples_rtl_sim` **PASS（20 项）**（两形态
      `checks=8 fails=0`）· `verify_example_test_wiring` **PASS**（0 违规）· `verify_port_naming` PASS(1432) ·
      `verify_example_assertion_quality` PASS · `verify_dual_backend_parity` PASS（含 self-test 12/12）·
      `verify_test_counts` / `verify_product_lines` / `verify_runtime_budget_registry` / `verify_docs_links` /
      `verify_agents_size` / `verify_public_api_visibility` / `verify_openspec_delta` 全绿（2026-12-05）
- [x] T3.3 mini 零回归 + 既有 full 判据逐字仍绿 ⇒ ⇒ **全量 `ctest -LE perf` 287/287 通过**（2556 s ·
      exit 0 · `verilator_e2e` 88 条全过 · 含 mini 的 `test_rv32i_soc_dual_parity`）+ `run_all_ported_tests`
      **PASS 30 / FAIL 0 / TIMEOUT 0**（2026-12-05）
- [x] T3.4 验收报告 + 归档 + 回填母 improvement + roadmap 行
      ⇒ ⇒ **PASS（轮次 2 / 3）** · 报告 = `.rddf/reviews/rv32i-full-interconnect-parity-2026-12-verify.md`
      （轮次 1 = FAIL · 唯一未闭项 F1 = 缺 CHANGELOG 条目 ⇒ builder 补 ⇒ 轮次 2 PASS）

## 4. 预存红

| # | 护栏 | 立项时（2026-12-03）| **2026-12-05 复测** | 结论 |
|---|---|---|---|---|
| ① | `verify_port_naming.sh` | 5 条未登记端口 | **PASS（1432）**（C-D2 g3 已登记）| **已收口** |
| ② | `verify_example_assertion_quality.sh` | `test_rv32i_soc_dual_parity` 14 ≠ 15 | **PASS**（C-D2 g2 已修；本批新增源已登记锚点（`CH4_ANCHOR` 下限 11））| **已收口** |
| ③ | `verify_example_test_wiring.sh` / `run_all_ported_tests.sh` | 退出码 124（机器速度）| `run_all_ported_tests` **PASS 30/0**（G1 批）；wiring 首轮**唯一红** = C2 锚点陈旧（`EXAMPLES_TEST_SOURCES` 32 → **33**，本批新增源）⇒ **已同步**、复跑见 p3 记录 | **已收口**（本机预算注记）|
| ④ | `update_test_count_anchors.sh --check` | 空转（分组锚点下假绿）| 已 fail-closed（C-D2 g1）；⚠️ 该工具内部调用 wiring ⇒ 本机无法在合理时间跑完；**CI 门 = `verify_test_counts` PASS** | **已收口**（工具非门）|
