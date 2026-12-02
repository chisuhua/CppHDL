# 验收报告：`rv32i-full-interconnect-2026-12`（C-B5a · full 互连落地 + 核纯化）

- **日期**：2026-12-03
- **角色**：builder（本报告 = 该 change 的**验收取证**，逐条 AC 给工具证据）
- **判据来源**（按优先级）：① `proposal.md` 的 `## 验收标准`（AC1–AC7）② `tasks.md` 的 T 项（a1–a4）
  ③ 三批 commit 的承诺 ④ `design.md` §3.4 / §8.2 / §9.1 的口径
  —— 用户口头裁决（2026-12-02 五条）**优先于 ①**，已逐条落在 proposal 头部
- **批次**：a1 接线批 `bc98c44f` · a2 判据批 `b1f4d423` · a3 产物面 + 登记面 `d608bd4c`
- **验收入口 = 本地验收（未走 `rdd-verifier` skill）**：分流三条件实测 —— ① proposal 有
  `## 验收标准` ✅ ② `rdd-verifier` 在 `available[]`（`installed_count=26`）✅
  ③ **P3 archive gate 未触发** ❌：`rddf rdd-verify --dry-run` 原文
  `No eligible changes to verify (empty queue). ↳ no change has all tasks checked
  (1 change(s) incomplete: rv32i-full-interconnect-2026-12)`；`.rddf/state/verifier/` 为空
  （本仓尚无 verdict 缓存）⇒ ⇒ 按 §verifier 产出契约 走 1–5 步本地验收，**不另写重复 verdict**

## 1. 逐条判定

| AC | 判定 | 证据（全部工具取证，不按 AC 文本推断） |
|---|---|---|
| **AC1** 核纯化（零 TCM） | ✅ | 核头内 `itcm` / `dtcm` / `islave` / `dslave` 四个标识符命中数 = **0**；四个子件的装配上移到 `rv32i_full_soc_top.h`（`AxiInterconnect4x4` / `TcmAxiSlave` / `FullSocInterconnectMap` 命中 **14** 处） |
| **AC2** 核端口面 = 117 | ✅ | `verify_riscv_soc_core_ports.sh --line riscv-full` ⇒ **PASS（117 端口契约 + 无微架构副本 + 两条兄弟边）**；117 = 框架 2 + 核自有 **115**（38 IN + 77 OUT）；D 侧 `d_*` **22**（无 ID · 无 B）· I 侧 `i_*` **29**（含 ID）；C6 逐线快照同批改 **115**（`verify_no_duplicate_rv32i_headers.sh` PASS）；核侧契约表 117 行落 `examples/riscv-full/AGENTS.md` |
| **AC3** SoC 互连落地 | ✅ | `rv32i_full_soc_top.h` 实例化 `AxiInterconnect4x4<32,32,4,FullSocInterconnectMap>`（m0 = 核 D 侧 · m1 = 核 I 侧 · s0 = I-TCM · s1 = D-TCM · s2/s3 = b 批预留 tie 0）；窗口表独立成头（**产品与判据同源**）；判据 = `test_full_interconnect` **38 断言 / 4 用例全绿**（U1 kItcm→s0 · U2/U3 kDtcm→s1 · U4/U5 未映射 ⇒ DECERR `2'b11` + **ID 回显** + `rlast` · U6 预留窗口 ⇒ 路由 s2 且**无响应**） |
| **AC4** 行为等价（承重） | ✅ | **相对**：改路径前后**既有判据的期望值逐字未动且仍绿** —— `test_rv32i_full_core` **7** · `test_full_mmio` **14** · `test_full_line_fetch_divergence` **88** · `test_dma_boot` **11** · `test_rv32i_full_soc` **10**（本轮逐个直跑取数）· `tb_riscv_full_soc` `checks=8 fails=0` 两侧。**绝对**：新增 U1–U7 期望值**全部手推**（窗口下标 = 表下标；`DECERR = 2'b11` 取自 `include/axi4/axi_resp.h`；ID 固定 `0x5`/`0x7`；读回值 42）⇒ **无一处抄仿真输出**。**唯一实质行为差** = demo 固件的 store 地址（旧形态靠 TCM 从口 12 位局部解码**别名**命中，改路径后别名不成立 ⇒ 未映射 ⇒ DECERR ⇒ store 落空）⇒ 按裁决②改用 D-TCM 全局地址，C++ TB / `.sv` TB / `test_rv32i_full_soc` **三处同改**，期望值重推（写回 1 → 2） |
| **AC5** 装载路径迁移 · 零回归 | ✅ | `prog_*` 仍是 **SoC 根**的 3 根端口（**根端口面仍 9**）⇒ 护栏 ⑧「四件套：manifest `port_table[]` == 产物端口表（逐字逐序）」+ ⑧⁗「顶层端口身份 1:1」双绿；`test_dma_boot` **11 断言全绿**（`store_count == 5` 手推值未动）+ `test_rv32i_full_soc` 的 C1/C2/C3（装载期两计数恒 0） |
| **AC6** mini 零回归 | ✅ | `tb_rv32i_soc` **24/0** · `tb_riscv_soc` **16/0**（直跑）· `verify_riscv_soc_core_ports --line riscv-mini` **PASS**（53 端口契约）· `verify_full_fetch_isolation` **PASS（R3 共享件零 diff** = `stages/if_stage.h` + `rv32i_pipeline.h`）· `rv32i_rtl_sim_env` **PASS** · `verify_rv32i_official_rtl --subset 8` **PASS=10 FAIL=0** · `verify_flat_rtl_emit` PASS · `verify_hierarchical_rtl` PASS（R1–R8 + R8′ + R9） |
| **AC7** 治理面 + 遗留清扫 | ✅ | 锚点守恒：`CTEST_TOTAL` 之和 == `ctest -N` **297** · `VERILATOR_E2E_TOTAL` 之和 == `ctest -N -L verilator_e2e` **87** · `EXAMPLES_TEST_SOURCES` riscv-full=6 == `verify_example_test_wiring` C2 · `DUAL_BACKEND_PARITY_*` 未变（本批 0 新 dual pair）；`verify_test_counts` **PASS**（改锚点前先报红 ⇒ 棘轮有效）；`product-lines.md` **重生成**（改锚点后 `gen_product_lines.py --check` 曾 FATAL ⇒ `verify_product_lines` PASS）；公开面：`public-api-surface.md` 移除 1 + 行为变更 1 + 新增 2 行 + `re` 探针 1 ⇒ `EXPECTED_PROBES` 51→52 · `EXPECTED_REMOVAL_ROWS` 34→35（护栏自行转红一次 ⇒ 登记面有判别力）+ `--self-test` M1–M5 各自转红 + `docs/CHANGELOG.md` 置顶本批条目；**遗留清扫见 §3** |

## 2. 验证顺序（1–5 步）结果

1. **编译**：全量 `cmake --build build` ⇒ **0 error**；改过 `src/**`/`include/**` 的批次均**全量重建后**才跑 ctest（避免旧二进制假绿）
2. **单元测试**：`ctest -LE perf` ⇒ **286/286 全绿**（a1 时 285 ⇒ +1 = `test_full_interconnect`）
3. **集成 / 端到端**（真跑）：`verify_examples_rtl_sim` PASS（**20 项** · 扁平与层次化两形态各自
   生成 + lint + 编译 + 运行 · `checks=8 fails=0` 两侧 · module 数 **17**）；mini 线
   `rv32i_rtl_sim_env` + `verify_rv32i_official_rtl --subset 8`（PASS=10 · 官方 riscv-tests 真跑在 RTL 产物上）
4. **边界与错误路径**：未映射 ⇒ DECERR + ID 回显 + `rlast`（U4/U5）· 预留窗口 ⇒ **有路由无响应**，
   与 DECERR 显式区分（U6）· 读后写序（U7 ⇒ `design.md §9.1` 的 **R1 在本负载下不可达**）·
   tie-off 位宽（a1 由 Verilator `WIDTHEXPAND` 在**产物面**抓到 10 处真缺陷并修）·
   死输入 `i_rid` / `b_resp` / `b_valid` 三处已显式驱动或核内 tie
5. **遗留清扫**：见 §3

## 3. 遗留清扫结果（本次范围内 · 逐条闭合）

| 项 | 结果 |
|---|---|
| `TODO` / `FIXME` / `XXX` / `HACK` / `SKIP(` / 临时 `cerr` / `fprintf(stderr` | 本批六个源文件（`full_soc_interconnect_map.h` · `full_interconnect_probe.h` · `test_full_interconnect.cpp` · `rv32i_full_soc_top.h` · `rv32i_full_core_top.h` · `full_core_harness.h`）⇒ 命中数**各 0** |
| `#if 0` / `#if 1` 死块 | **0** |
| 被注释掉的实现 | 无（a1 审计发现 `design.md §3.4` 装载伪码方向不可实现 ⇒ 已按实际实现**订正文档**，不留死码） |
| 临时代码残留 | a2 清掉探针头里一段**空转循环**（`for (mi=2;mi<=3;++mi) { (void)mi; }` —— `mi` 是运行期变量不能索引端口 ⇒ 改回逐口显式 tie） |
| 未替换的 mock | 探针的从口响应全 tie 0 = **刻意**（U1–U6 判「选中/未选中」与「互连自应答」，不需真从口）⇒ 已在文件头声明判据层次 |
| 被 skip 的测试 | **0**（新增 4 用例全执行；`ctest -N` 297 与锚点守恒） |
| 本批不做、已登记的尾巴 | `design.md §9.1` **R1/R2/R3**（库层 `TcmAxiSlave` AR/W 并发窗口 · `tcm_ready` 死输入 · `DCacheSync` B 通道死端口）⇒ 清理属**库层公开 API 变更**，须另立 change；`tasks.md §5` **A1/A2**（ADR-078 D11 / ADR-077 D1 的 dated addendum）⇒ **builder 不单方面改 ADR**，交 architect；`tasks.md §6` 预存红 ①–⑥ |

## 4. 失败项与路由建议

**无 `implementation_gap`、无 `proposal_drift`**（AC1–AC7 全通过 · 0 条判据取证不可用 ⇒ 无 `blocked`）。

四条**非本批引入**的红/缺口，按既有形态处置（不路由回本 change）：

| 项 | 分类 | 依据 |
|---|---|---|
| `verify_port_naming`（5 条未登记端口） | 预存 | `tasks.md §6 ①`；本批新端口 **117 根全具名** ⇒ 零新增债 |
| `verify_example_assertion_quality`（`test_rv32i_soc_dual_parity` 逐用例 14 ≠ 15） | 预存 | `tasks.md §6 ②`（raw string 破坏 brace-matching · mini 线文件） |
| `verify_example_test_wiring` / `run_all_ported_tests` 的 124 | 预存（机器速度） | `tasks.md §6 ③④⑤`；CI run `46867171163` = `PASS 29 / FAIL 1`（仅 `tb_riscv_soc`）；`tb_riscv_full_soc` 与 a0（`dafea15c` 的 TB 单独编译）同机交替计时对照 = 48/34s vs 57/27s ⇒ **无系统性变慢**，本机数受负载污染（4 核 · load 19）⇒ **未抬 30 s 默认值**（不放松判据） |
| `update_test_count_anchors.sh --check` 空转 | **护栏缺陷 · 新发现（范围外）** | `tasks.md §6 ⑥`：解析式 `^[-*] KEY: [0-9]+` 只认**标量**锚点，S4c-0 起是分组形态 ⇒ 五锚点全「跳过」且**以绿退出**，却被既有验收报告当证据引用 ⇒ 建议**另立 change**；本 change 不顺手改（真门 `verify_test_counts` 有效） |

## 5. 判据的层次边界（诚实声明 · 不得当已解决）

- **U1–U6 只在解释器后端**：互连内部不进产物、探针是 test-only ⇒ **full 线的 `VERILATOR_E2E` /
  `DUAL_BACKEND_PARITY` 仍为 0**。行为面在产物级的对照 = 独立 `.sv` TB 的两形态 `checks=8`
  （覆盖 store/writeback 事件，**不覆盖**「哪一路被选中」）⇒ ⇒ **「互连路由在 Verilog 侧是否等价」目前无判据**
  ⇒ 归 b 批（接 DRAM/L2 后互连必然进产品面）或独立 parity 扩展。
- **U7 的被测对象是核级装配**（`full_core_harness.h` · TCM 从口**直连**，无互连）⇒ 它是 R1 的
  **保守探针**，**不是** SoC 等价物。
- **双后端 parity 对本族缺陷结构性失明**（两份产物同源 C++）⇒ 承重仍是**手推期望值**，本批已落实。

## 6. 已用轮次

**1 / 3**（与 `RDDF_VERIFIER_MAX_LOOPS=3` 对齐）。本轮无失败项 ⇒ 不触发打回。
