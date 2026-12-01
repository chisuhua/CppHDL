# 验收报告：`rv32i-full-soc-assembly-2026-12`（b2 · C-B3）

> **角色**：builder 的固定审查者 = verifier（角色内建，按「verifier 产出契约」**本地验收**）
> **轮次**：**1 / 3**
> **判据来源（按优先级）**：① 用户 2026-12-01 口令「继续推进」；
> ② `proposal.md` 的 `## 验收标准`（**AC1–AC9**）；
> ③ 母 improvement `.rddf/improvements/rv32i-full-fetch-bus-2026-11.md` 的 **b2 段**
> （**AC-S4c1b-6 / 7 / 8 / 9 / 10 / 11 / 13 / 15** —— 与 C-B2 验收报告的「b1 段」判据同型）；
> ④ 各批 commit 承诺的行为 + `design.md` §2.2b / §3b / §3c / §3d / §5b。
> **未走 `rdd-verifier` skill 的原因**：分流条件 ②（P3 archive gate）要求
> `tasks_done == tasks_total` ⇒ `rddf rdd-verify --dry-run` 实测输出
> 「no change has all tasks checked (1 change(s) incomplete: rv32i-full-soc-assembly-2026-12)」
> ⇒ ⇒ 按契约走**本地验收**（与 C-B2 的 T6.5 同一口径）。
> **BASELINE** = `866aac7`（C-B2 归档提交 · change 起点父提交 · `tasks.md §0`）。

---

## 1. 逐条判定（`proposal.md` 的 AC1–AC9）

| AC | 判定 | 工具证据 |
|---|---|---|
| **AC1** mux 合同（ADR-084 §2.3 五条） | ✅ PASS | `tests/test_tcm_axi_port_mux` **8 用例 / 88 断言**（4 个 dual pair）⇒ ① grant 持到完成握手（P3）② 未授予侧 `valid`/`ready` **双向** mask（P1/P2）③ `rst_n` 复位 pattern（P4）④ 每 burst 轮转（P1 t4 / P2 t5）⑤ 停摆 ≤ 1 burst（**语义实测 + `design.md` §2.4 推导** ⇒ 如实登记为「非独立计时探针」）· **M1**（`w_last` 当完成条件）⇒ 2 用例红 · **M2**（去反向 mask）⇒ 4 用例红 ⇒ **无无效变异** |
| **AC2** 核装配 | ✅ PASS | `examples/riscv-full/src/rv32i_full_core_top.h`（I-L1 → `TcmAxiPortMux`(m0) → `TcmAxiSlave`(I) → `DataTCM`；D 侧 `DCacheSync` → `TcmAxiSlave` → `DataTCM`）· `test_rv32i_full_core` **1 用例 / 7 断言**（端到端取指：每个 `dbg_id_valid=1` 的拍 `dbg_id_instr == NOP` · 装载期计数器为 0 · `dbg_illegal_reason == 0`）· **全部 `ch_in` 显式驱动**（`verify_rst_n_wiring` PASS · `verify_input_port_required_registry` PASS） |
| **AC3** SoC 顶层 | ✅ PASS | `examples/riscv-full-soc/src/rv32i_full_soc_top.h`（`ch_layer<Rv32iFullCoreTop>` + `ch_layer<SocTraceCounter>`）· 根端口面 **9** = 框架 2 + 根自有 7（`kFullSocTopPorts`）· `test_rv32i_full_soc` **4 用例 / 10 断言**（端口面 9 · `line_id == 2` · 端到端 `store_count == 1` 且 `writeback_count == 1`（装载期两者仍为 0）· 端口具名）· 端口表判据 = `verify_riscv_soc_core_ports.sh --line riscv-full` **V1 逐字逐序**（34 行）PASS |
| **AC4** 构建面 | ✅ PASS | `examples/riscv-full/CMakeLists.txt`（两个 Catch2 target · 进 CTest）+ `examples/CMakeLists.txt` 增 `add_subdirectory(riscv-full)` · `verify_product_lines` C3 覆盖完备性 **PASS**（两 target 均归 `riscv-full`）· `verify_test_counts` 锚点分组 `riscv-full=3` 与 `ctest -N` 一致 |
| **AC5** per-line 护栏 | ✅ PASS | ① `verify_no_duplicate_rv32i_headers.sh`：**扫描面按 marker 派生**（实测 example 侧头文件数 **3 → 8** ⇒ full 线的 5 个头从「结构性不可见」变为在扫描面内）· **C6 逐线快照**（mini **51** / full **32** ⇒ 两条互不串扰）· **C1b 反向判据**（未登记目录 ⇒ 判红 + 点名）② `verify_riscv_soc_core_ports.sh --line`：mini **53** / full **34** 各自与各自产物比对（**互不串扰**）· 未知线 ⇒ **exit 2**（fail-closed）③ **口径订正**（`design.md` §5b）：立项稿 AC5 的「C1 按线分组」与 **ADR-078 D8/N1 + scope 表**不符 ⇒ ⇒ **按 ADR-078 执行**（登记面 `product_line_scope.tsv` 两行 class-B 已改为「已落实」· `gen_product_lines.py --check` PASS） |
| **AC6** 产物面 | ✅ PASS | `tb_riscv_full_soc` 兼作**发射入口 = TB 自身**（`--emit-rtl` 扁平 · `--emit-rtl --hierarchical` 层次化 ⇒ **10 module**）· 独立 TB `examples/riscv-full-soc/tb_riscv_full_soc.sv`（手写 · **8 条**手推判据 · 两形态**共用**）· tsv 登记 **+2 行**（`kind=target` + `kind=hier`）· `exclusions.tsv` **−1 行** ⇒ 守恒 **30 == 18 ∪ 12** · **四个锚点均无变化**（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES` ⇒ 本批未新增 CTest 条目 / 标签 / dual pair / 测试源 ⇒ RTL 产物面不进 CTest，与 mini 线同型）· `verify_examples_rtl_sim.sh` **20 项全绿**（含 ⑧ 端口表逐字逐序 + ⑧' 层次化 ≥ 2 module + ⑧⁗ 顶层端口身份 1:1 + ⑥ 断言等式 + ⑨ 解释器条数等式） |
| **AC7** 串行性判据 | ✅ PASS | ① 同一时刻**至多一个** master 有 outstanding（P1）② 每 burst **轮转**（P1 t4 / P2 t5）③ 停摆 ≤ 1 burst（P3 的 grant 持到完成握手 **+** `design.md` §2.4 的推导 ⇒ **如实登记**：仓内无「停摆拍数 ≤ N」的直接计时判据）④ 复位语义（P4）· **M1**（`w_last` 当完成条件）⇒ **2 用例红** · **M2**（去未授予侧 mask）⇒ **4 用例红** ⇒ **无无效变异**（详见 `design.md` §6b / §6c） |
| **AC8** mini 零回归 | ✅ PASS | 全量 `ctest -LE perf` **282 项全绿**（含 85 项 `verilator_e2e`；`ctest -N` 总条数 = **293**）· `tb_rv32i_soc` `RESULT: checks=24 fails=0` · `rv32i_rtl_sim_env.sh` **PASS**（flat + hier）· `verify_rv32i_official_rtl.sh` **PASS=10 FAIL=0**（flat 8 + hier 2）· `verify_full_fetch_isolation.sh` **PASS**（R1/R2/R3）· **源码级取证**：`git diff --name-only 866aac7 HEAD` 触及 `include/cpu/**` 的只有 `AGENTS.md`（文档）与 `stages/full_if_stage.h`（**full 线专属**的 fork；mini 用的是 `stages/if_stage.h` ⇒ 由 `grep` 确认）⇒ ⇒ mini 线的核 / SoC 顶层 / `src/**` / 共享件**零改动** |
| **AC9** 诚实边界 | ✅ PASS | ① DMA 侧**核内 tie-off**（恒无请求 ⇒ **未引成核端口** ⇒ 零死端口）⇒ 真实接入 = **C-B4**（`design.md` §3b ②）② **不经 full 互连**（ADR-078 D5 在本批仍成立 ⇒ full 互连 = C-B5）③ mux 与 slave 的 `rst_n` **同源**（同一表达式 `!ext_rst` ⇒ 不可能错位 · ADR-084 §2.2）④ 产物端口面变化 ⇒ **同批**更新 `examples-rtl-expectations.md#riscv-full-rv32i-soc`（新增小节）与独立 TB（`tb_riscv_full_soc.sv`） |

## 2. 逐条判定（母 improvement 的 **b2 段** AC-S4c1b-*）

| AC | 判定 | 工具证据 |
|---|---|---|
| **AC-S4c1b-6** 核的 AXI4-full 取指主口 | ✅ PASS（**口径订正**） | full 核的 **11 根**只读通道（`ar_*` 6 + `r_*` 5）**逐字**接进 `TcmAxiPortMux` 的 m0 侧（`ar_id` 显式 tie 0 · `ar_len = 3` / `ar_size = 2` / `ar_burst = INCR`）⇒ ⚠️ **与 AC 字面「引出」的差异**：按 **ADR-084 D1 = B（共口）**，它们**不引出成核端口**（引出则 SoC 级须驱动 ⇒ 而 SoC 级本批无 DMA ⇒ 未驱动输入读到未定义值 ⇒ 零死端口优先）⇒ 登记在 `design.md` §3b ② |
| **AC-S4c1b-7** 新增输入端口全驱动 | ✅ PASS | full 核的 5 根 AXI 输入（`ar_ready` + `r_data`/`r_resp`/`r_last`/`r_valid`）**全部**由 mux / 从口链驱动（无一为根输入）⇒ ⇒ 未驱动输入 = **0** ⇒ `verify_rst_n_wiring` PASS · `verify_input_port_required_registry` PASS（`TcmAxiPortMux` 已登记） |
| **AC-S4c1b-8** mini 线零回归（产物级等式） | ✅ PASS | `verify_riscv_soc_core_ports.sh --line riscv-mini` **V1/V2 PASS**（53 端口逐字逐序）· mini 层次化 **R1–R8 全绿**（`verify_hierarchical_rtl.sh`）· 全量 `ctest -LE perf` **282/282 全绿** ⇒ ⚠️ 产物**字节级**等式按 AC 自身的豁免**未做**（仓内无基线 ⇒ 同一次构建比两次 ⇒ 恒绿 ⇒ 零判别力 ⇒ 如实登记为未覆盖） |
| **AC-S4c1b-9** 双后端 + 期望值单一真相源 | ✅ PASS | full 线 `--emit-rtl`（扁平 + 层次化）+ **独立 Verilog TB**（`tb_riscv_full_soc.sv`）+ 两个 tsv 增删 + 锚点重算 ⇒ 期望值落 `.rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc`（**TB 的 `EXPECT-SRC:` 指向它** ⇒ 护栏 ②' 校验锚点存在）· 两侧**各自手推**同一组字面量（**8 条**）⇒ 「两后端一致」**不**作正确性证据 |
| **AC-S4c1b-10** 两线行为分叉可观测 | ✅ PASS | **C6 批补做**：`examples/riscv-full/tests/test_full_line_fetch_divergence.cpp`（**4 用例 / 88 断言**）⇒ D1 存在「mini 已取到而 full 仍在 miss」的拍 · D2 full 的首个 valid **严格晚于** mini（停顿拍数不同）· D3 mini **零停顿**而 full **每个 line 边界必有 miss**（周期性间隙 ≥ 2）· D4 同一固件 ⇒ 同一指令流 ⇒ ⚠️ **期望值经一次订正**：初稿写「full 一旦开始就连续」⇒ 实测红 ⇒ ⇒ 逐条**从源码重推**（line = 16 B = 4 条指令 · set index = `addr[10:4]` ⇒ 顺序取指每条 line 落在**不同 set** ⇒ **必然 miss**）⇒ 订正后与实测一致 ⇒ 详见 `design.md` §3d / §3e · **M1**（I-L1 地址接常量 ⇒ 停顿消失）⇒ D3 红 · **M2**（`icache.req` 接常量 0）⇒ D1/D3/D4 红 ⇒ **无无效变异** |
| **AC-S4c1b-11** 护栏可达性 + 产品线登记 | ✅ PASS | `verify_guard_reachability.sh` PASS（引用 **65** · 双向 1:1 · 排除类型逐字派生一致）· `verify_product_lines.sh` C1/C2/C3 全绿 · `scripts/product_line_scope.tsv` **15 行 = 13 sh + 2 py**（两行 class-B 的 `action`/`grouped_when` 改为「已落实」）· 派生登记面 `.rddf/checks/product-lines.md` 已重生成（`gen_product_lines.py --check` PASS）· `ci.yml` 的两条 step 改为**逐线**（`--line riscv-mini` + `--line riscv-full`） |
| **AC-S4c1b-13** 变异纪律 | ✅ PASS | mux：**M1**（2 用例红）· **M2**（4 用例红）· 产物面：**M1/M2/M3**（3 / 1 / 1 条红）· 两线分叉：**M1/M2**（D3 红 / D1+D3+D4 红）⇒ ⇒ **6 条变异全部有判别力** ⇒ ⇒ **无无效变异**；每条均**先确认编译 0 error** ⇒ ⇒ 还原后**全量重建**再跑 ⇒ ⇒ 复绿 |
| **AC-S4c1b-15** full 线进入构建面 | ✅ PASS | `examples/riscv-full/CMakeLists.txt` 存在（**两个** Catch2 target · 均进 CTest）+ `examples/CMakeLists.txt` 增 `add_subdirectory(riscv-full)` ⇒ ⇒ full 线**不是**零护栏覆盖的死代码面 |

## 3. 回归与零影响（mini 线）

| 判据 | 结果 |
|---|---|
| 全量重建 | **0 error**；本 change 新增/改动的头与测试 **0 warning**（既有的 24 条 warning 来自**未改动的**共享头 `include/core/lnodeimpl.h` / `include/cpu/cache/{d,i}_cache_sync.h` ⇒ 对照组：强制重建既有 target `tb_rv32i_soc` 同样 24 条） |
| `ctest -LE perf`（**282** 项） | **282/282 全绿**（含 **85** 项 `verilator_e2e`） |
| `tb_rv32i_soc` | `RESULT: checks=24 fails=0` |
| `rv32i_rtl_sim_env.sh` | **PASS**（flat + hier 各 24/0） |
| `verify_rv32i_official_rtl.sh` | **PASS=10 FAIL=0**（flat 8 + hier 2） |
| `verify_full_fetch_isolation.sh` | **PASS**（R1/R2/R3） |
| 锚点 | `CTEST_TOTAL lib=288, riscv-mini=2, riscv-full=3`（= 293）· `VERILATOR_E2E_TOTAL lib=84, riscv-mini=1, riscv-full=0`（= 85）· `PARITY_TOTAL riscv-mini=71, riscv-full=0` · `PARITY_PAIRS riscv-mini=324, riscv-full=0` —— 全部与 analyzer 匹配（`verify_test_counts.sh` PASS） |

## 4. 实现口径偏差（**如实登记 · 不改 ADR**）

1. **AC5 的「按 marker 分组」口径** ⇒ ⇒ **与 ADR-078 D8/N1 + `scripts/product_line_scope.tsv` 不符** ⇒ ⇒ **按 ADR-078 执行**（C1 **不**按线分组；改的是**扫描面**与 **C6 快照**）⇒ ⇒ 逐条论证见 `design.md` §5b。
2. **AC-S4c1b-6 的「引出 11 根」字面** ⇒ ⇒ 按 **ADR-084 D1 = B（共口 + 单事务串行 mux）**，11 根通道**不引出成核端口**（改为接进 mux 的 m0 侧）⇒ ⇒ 理由与取舍见 `design.md` §3b ②。
3. **AC-S4c1b-8 的「产物字节级等式」** ⇒ ⇒ 按 AC 自身的豁免**未做**（仓内无基线 ⇒ 同一次构建比两次 ⇒ **恒绿 ⇒ 零判别力**）⇒ ⇒ 如实登记为未覆盖。
4. **AC-S4c1b-10 的期望值初稿错误** ⇒ ⇒ 「full 一旦开始取指就连续有效」**实测红** ⇒ ⇒ 逐条从源码重推后订正为「**每个 line 边界必有 miss**」⇒ ⇒ 订正后的形态与实测一致 ⇒ ⇒ 推导五步见 `design.md` §3d ⇒ ⇒ **未改任何 ADR / capability**。

## 5. 遗留清扫（本 change 范围内 6 类）

| 类 | 清点结果 |
|---|---|
| **TODO / FIXME** | 本 change 新增/改动的 **10** 个源文件内 **0** 处（`grep -nE 'TODO|FFIXME'`） |
| **半截实现** | 0 处（mux 5 条合同逐条落地；两线分叉用例 4 条判据全部有手推依据） |
| **注释掉的代码** | 0 处 |
| **临时调试日志** | 0 处（变异注入的 `// MUTATION-*` 标记**全部已还原** ⇒ `grep -n MUTATION` 命中 **0**；临时 INFO 模式打印保留为**失败诊断信息**（非调试残留）） |
| **被 skip 的测试** | 0 处（新增两个 Catch2 target 均有真实断言 ⇒ `CHECK` 计数非 0） |
| **未替换的 mock / 临时 fallback** | 0 处（`tb_riscv_full_soc.cpp` 的「默认模式 = 验证模式」是**协议**，不是 fallback；`examples/riscv-full-soc/src/rv32i_full_soc_top.h` 的 `SocTraceCounter` 跨线复用是**相对路径显式复用**，非 mock） |

## 6. 预存红（**与本 change 零因果** · 取证见 `tasks.md` §5b）

| # | 条目 | 现象 | 判定 |
|---|---|---|---|
| ① | `verify_example_test_wiring` C3 · `test_rv32i_official_suite_g3` | 退出码 **124**（护栏内置 `timeout 300` 到点被杀） | **机器速度**（该条目在 `ctest` 下的 TIMEOUT 已是 600；直跑可过） |
| ② | `verify_example_test_wiring` C3 · `test_rv32i_soc_dual_parity` | 同上（124） | 同上（直跑 = `All tests passed (60311 assertions in 18 test cases)`） |
| ③ | `verify_example_assertion_quality` · `test_rv32i_soc_dual_parity.cpp` | 「逐用例计数（14）≠ 字面用例数（15）」 | **pre-existing 分析器限制**（该文件最后改动在 **93 个提交之前**） |
| ④ | `run_all_ported_tests.sh` · `tb_riscv_soc` | `TIMEOUT (>30s)` | **机器速度**（实测本机耗时 **94.6 s**；该文件最后改动在 2026-11-27 ⇒ 与本 change 零因果） |
| ⑤ | `verify_example_only_headers.sh` | 4 处红 | **pre-existing（基线取证）**：在 `866aac7` 的临时 worktree 上跑同一脚本 ⇒ **同样 4 处红** ⇒ ⇒ **已由 C4 批收口**（3 处补登记 + 2 处移除 stale ⇒ `EXPECTED_EXEMPT_HEADERS` 39 → 40 ⇒ 该护栏恢复全绿） |
| ⑥ | `verify_openspec_purpose.sh` | `openspec/specs/rv32i-full-fetch-timing/spec.md` 的 Purpose 仍是占位符 ⇒ 漏登记 ⇒ 红 | **pre-existing**：该 spec 由 **C-B2 的归档**（`866aac7`）创建 ⇒ ⇒ `git show 866aac7:…` 实测其 Purpose 已是 `TBD - created by archiving change …` ⇒ ⇒ 与本 change 零因果。⚠️ **已由 C6 批收口**（补写该 capability 的 Purpose ⇒ **只描述其已有的 5 条 Requirement** + 两线取指时序不等价（ADR-078 R3）⇒ ⇒ **不新增任何断言** ⇒ ⇒ 该护栏恢复「占位符 **0** 个 ⟷ 登记表一致 · 登记债 27 条完整性全绿」） |

⇒ ⇒ ①②④ = **环境（机器慢）**，③ = **pre-existing 分析器限制**，⑤⑥ = **pre-existing 且已由本 change 收口**；
六者都**不掩盖**本 change 自己的判据（mux 8 用例 / 核 smoke / SoC 4 用例 / 分叉 4 用例 /
产物面 20 项 / 逐线护栏 2 个 `--self-test` 全绿）。

## 7. 结论

**PASS（轮次 1 / 3）** —— `proposal.md` 的 **AC1–AC9** 与母 improvement 的 **b2 段
AC-S4c1b-6 / 7 / 8 / 9 / 10 / 11 / 13 / 15** **全部满足**；
§4 的 4 条口径偏差**已逐条登记**（**均未改 ADR / capability** ⇒ 交 architect 裁决是否补 dated addendum）；
§5 的遗留清扫**全清**；§6 的 6 条预存红**已取证并归类**（其中 ⑤⑥ 由本 change 收口）。
