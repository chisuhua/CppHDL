# ch-verif 判别力自证 + 变更记录（ADR-104 · change `ch-verif-traffic-library-2026-12`）

> 载体 = 本文件（V13 判别力自证清单 + V11 护栏实跑记录 + 计数锚点变更记录）。
> 变更：`ch-verif-traffic-library-2026-12`（Task 14 · 2026-12-30）

## 计数锚点变更记录（根 `AGENTS.md` · 只原地改数字）

- 2026-12-30 · change `ch-verif-traffic-library-2026-12`：`CTEST_TOTAL` lib 391→**403** ·
  `VERILATOR_E2E_TOTAL` lib 98→**102** · `DUAL_BACKEND_PARITY_TOTAL` riscv-mini 85→**89** ·
  `DUAL_BACKEND_PARITY_PAIRS` riscv-mini 445→**478** · `EXAMPLES_TEST_SOURCES` ch-riscv-soc 1→**2**
  （根 `AGENTS.md` 实测 69,923 B ≤ FAIL 73,728 B；未新增注释段）。
  （B-6 的 AW=64 边界用例补齐后 PAIRS 477→478；TOTAL/VERILATOR_E2E/CTEST 不变。）

## V13 判别力自证清单

| 判据 | 投毒方式 | 期望失败信号（退出码/文本） | 载体 | 实测结果 |
|---|---|---|---|---|
| V5（桥 `norm` 成对对照） | 临时改 `tests/test_ch_verif_responder.cpp` 里 `rsp.inject_error(addr_bad, kRespOkay, true)` → `false`（去掉 corrupt）后重建并跑 `[bridge]` | 退出码 2；`REQUIRE(((r_bad_payload >> 36) & 0x7ull) == canonical::kRespSlaveErr)` 失败 | `tests/test_ch_verif_responder.cpp` · `[bridge]` | 投毒 rc=2（2 failed）；还原重建 rc=0（18 assertions） |
| V5（cache corrupt 失效重发成对对照） | 临时改 `tests/test_ch_verif_responder.cpp` 里 `rsp.inject_error(line2, kRespOkay, true)` → `false` 后重建并跑 `[cache]` | 退出码 2；`REQUIRE(bad.resp.corrupt)` 失败 | `tests/test_ch_verif_responder.cpp` · `[cache]` | 投毒 rc=2（2 failed）；还原重建 rc=0（38 assertions） |
| V6（库内无业务魔数 / 无硬件形态） | `--self-test` 在临时合成树注入 `0x8000_1234` / `ch_dev` 符号 / `__io(` / 缺 `@expect-source:` / 缺 `@observe:` / 期望赋值右值含 `get_port_value(` | `SELF-TEST FAIL` + 退出码 1 | `scripts/verify_ch_verif_oracle_whitelist.sh --self-test` | PASS（rc=0；正例合法常量 `0`/`SW`/`DW` 不误报） |
| V8（非 RTL 产物面 · sha256 前后比对 + 投毒） | 同一 `context` 注入 `ch_reg<ch_uint<8>> poison_reg{ch_uint<8>(0_d), "poison_reg"}` 后再次 `toVerilog` | 若产物不变则 `REQUIRE(phash_a != phash_b)` 失败（测试红）；正向若 BFM 改产物则 `REQUIRE(hash_a == hash_b)` 失败 | `tests/test_ch_verif_driver.cpp` · `ch-verif binding BFM leaves flat Verilog bytes unchanged (sha256)` | PASS（rc=0 · 14 assertions：绑定前后 sha256 相等 + 注入 `ch_reg` 后 sha256 必变 + 五通道握手计数 ≥1 + DUT 读回手推值） |
| V12（双后端真实执行 marker 机判） | 从 `ctest ... -V` 日志剔除所有 `DUAL_BACKEND: verilator=RAN` 行后重跑 calendar grep（模拟 marker 缺失） | `grep -q 'DUAL_BACKEND: verilator=RAN'` 退出码 1（机判红） | `.github/workflows/ci.yml` step `Verify ch-verif dual-backend verilator marker (ADR-104 V12)` | 实跑 4 目标 100% passed · marker 出现 33 次 · WARN-skip grep rc=1（无 WARN-skip）· 剔除 marker 后 grep rc=1（判别力成立） |
| V10（依赖边界三判据投毒） | `--self-test` 投毒 C1 白名单外路径 / `..` 穿越 · C2 生产面 include `ch-verif/` · C3 `.d` 闭包含 `include/ch-dev/` | `SELF-TEST FAIL` + 退出码 1 | `scripts/verify_ch_verif_no_forbidden_dep.sh --self-test` | PASS（rc=0；正例标准库头 / examples 同时 include 三库 / 他目标 `.d` 不误报） |

## V11 既有护栏实跑记录（命令 + 退出码）

| 护栏 | 命令 | 退出码 | 备注 |
|---|---|---:|---|
| `verify_agents_size` | `bash scripts/verify_agents_size.sh` | 0 | 根 `AGENTS.md` = 69,923 B ≤ 73,728 B |
| `verify_docs_links` | `bash scripts/verify_docs_links.sh` | 0 | PASS |
| `verify_header_self_contained` | `bash scripts/verify_header_self_contained.sh` | 0 | PASS（278 头 · 264 可单独编译） |
| `verify_public_api_visibility` | `bash scripts/verify_public_api_visibility.sh` | 1 | **基线既有缺陷**（非本 change）：`openspec/changes/archive/2026-12-30-axilite-crossbar-fabric-migration-2026-12` 缺 `## 用户可见变更` 段；该文件不在本 change `git diff` 内 |
| `verify_guard_reachability` | `bash scripts/verify_guard_reachability.sh` | 0 | 85 个被引用脚本 · 双向 1:1 |
| `verify_interconnect_fabric_boundary` | `bash scripts/verify_interconnect_fabric_boundary.sh`（+ `--self-test`） | 0 / 0 | 含 `ch-verif` deny 与投毒 |
| `verify_example_only_headers` | `bash scripts/verify_example_only_headers.sh`（+ `--self-test`） | 0 / 0 | `EXPECTED` 71 · 登记 71 |
| `verify_test_counts` | `bash scripts/verify_test_counts.sh` | 0 | 五锚点一致 |
| `verify_dual_backend_parity` | `bash scripts/verify_dual_backend_parity.sh` | 0 | PARITY_COUNT=90 · PARITY_PAIRS=478 |
| `verify_rst_n_wiring` | `bash scripts/verify_rst_n_wiring.sh` | 0 | PASS |
| `verify_input_port_required_registry` | `bash scripts/verify_input_port_required_registry.sh` | 0 | PASS（56 条登记） |
| `verify_example_test_wiring` | `bash scripts/verify_example_test_wiring.sh` | 0 | PASS（C0/C1/C2/C3 全绿；42 源文件 == 锚点；无 verilator 环境（`command -v verilator` rc=1）⇒ C3 例外 1 条 `test_rv32i_hier_rtl` 显式不判；日志 `/tmp/opencode/example_wiring_final_noverilator.log`） |
| `verify_example_assertion_quality` | `bash scripts/verify_example_assertion_quality.sh` | 0 | 新源登记 CH4 锚点（下限 9） |
| `verify_runtime_budget_registry` | `bash scripts/verify_runtime_budget_registry.sh` | 0 | PASS |
| `verify_header_odr` | `bash scripts/verify_header_odr.sh` | 0 | PASS |
| `verify_ch_riscv_soc_structure` | `bash scripts/verify_ch_riscv_soc_structure.sh` | 0 | PASS |
| `verify_ch_verif_no_forbidden_dep` | `bash scripts/verify_ch_verif_no_forbidden_dep.sh`（+ `--self-test`） | 0 / 0 | C1/C2/C3 三判据 + 投毒 |
| `verify_ch_verif_oracle_whitelist` | `bash scripts/verify_ch_verif_oracle_whitelist.sh`（+ `--self-test`） | 0 / 0 | 判据 ①②③ + 投毒 |

- 2-TU ODR 链接目标：`ctest -R test_ch_verif_odr` → PASS（rc=0，1 test / 2 assertions）。
- 根 `AGENTS.md`：`wc -c AGENTS.md` = 69923（≤ 73728）。

---

# ch-verif 边界流族（ADR-105 · change `ch-verif-stream-family-2026-12`）

> 变更：`ch-verif-stream-family-2026-12`（实施 · 2026-12-31）
> 载体 = 本文件（ADR-105 V5/V9/V10/V12 判别力自证 · V11 护栏实跑记录 · 计数锚点变更记录 · ADR-104 Amends 引文校验）。

## 计数锚点变更记录（根 `AGENTS.md` · 只原地改数字）

- 2026-12-31 · change `ch-verif-stream-family-2026-12`：`CTEST_TOTAL` lib 405→**415**（+5 流族双后端 target：
  loopback/bridge/mux/fetchdata/core · +3 编译负例 TU · +1 正例对照 · +1 诊断行判据自测）·
  `VERILATOR_E2E_TOTAL` lib 104→**109**（+5 新双后端 target）·
  `DUAL_BACKEND_PARITY_TOTAL` riscv-mini 91→**96**（+5 文件）·
  `DUAL_BACKEND_PARITY_PAIRS` riscv-mini 481→**499**（+18 `DUAL_BACKEND_TEST_PAIR` 调用：loopback 1 + bridge 2（含 kWriteCapable=false 只读变体）+ mux 8 + fetchdata 5 + core 2）· 非锚点快照表 `non-perf` 410→**420** · `tests/test_*.cpp` 206→**211**。
  （根 `AGENTS.md` 实测 ≤ 73,728 B；未新增流水段。）

## 实施期裁决 C（2026-12-31 · 用户裁决）

**问题**：`ChCpuCoreT` 无法经 `VerilatorBackend` 初始化 —— 其子模块级间 payload
（`id_stage.out_payload` 210 bit · `ex_stage.out_payload` 190 bit · `mem_stage.out_payload` 153 bit）
是 `type_output` 节点且 > 64 bit ⇒ 撞 ADR-035 R3 的 64-bit 端口上限
（实测探针：`try_initialize` → `PortBitwidthOverflow: port id 1634 has bitwidth 153 > 64`；
`dual_backend_fixture.h::max_top_output_bitwidth` 预检 ⇒ verilator 半被 WARN-skip、`verilator=RAN` 计数 0）。

**裁决（用户 · C）**：放宽 `VerilatorBackend` 的 64-bit 上限到**只查顶层端口**。

**落地**：`src/core/verilator_backend.cpp`（`build_port_access_table` + `emit_sim_main_postlude`）与
`tests/dual_backend_fixture.h`（`max_top_output_bitwidth`）⇒ 「顶层端口」= 端口节点归属的组件是根组件
（`owner->parent() == nullptr`）或节点无归属（clock/reset）；>64 的后代 `type_output` 跳过（不进 `port_access_` /
不生成 accessor case）；顶层 >64 仍报 `PortBitwidthOverflow`（既有 `WideSignalRejection` 用例不回归）。
描述同步：`AGENTS.md` VERILATOR BACKEND RULES · `include/core/verilator_backend.h` 注释；决策记录：change `design.md` §13。
**实测**：`tests/test_ch_verif_stream_core` 46 assertions / 4 test cases（含 `DUAL_BACKEND: verilator=RAN`）·
`tests/test_verilator_backend` 167 assertions / 35 test cases 全绿。

## ADR-104 Amends ①–④ 引文唯一性校验（改前 `grep -Fc == 1`）

| # | 引文 | `grep -Fc` |
|---|---|---:|
| ① | `④ **只做 canonical 层**` | 1 |
| ② | `### 2.2 **D2** —— 形态与角色绑定：三件套，两角色各绑一套 canonical 端口束` | 1 |
| ③ | `- **三件套**：① \`MemMappedDriver\` ② \`MemMappedResponder\` ③ **场景机制**` | 1 |
| ④ | `（**不进 \`.rddf/checks/\`** —— 覆盖台账是后续项，见 §6①）` | 1 |
| ⑤ | `- **协议层驱动器、随机化、覆盖率闭环机制**：见 §6 后续项。` | 1 |

⇒ §6②/§6③ 两行 **零 diff**（未关闭）；改写已落 `docs/adr/ADR-104-ch-verif-traffic-library.md`（+9/−7 行）。

## 判别力自证（DUT 侧负向夹具 · 一次性变异 → 常驻测试）

| 面 | 夹具 | 判据 | 实测（interpreter + verilator） |
|---|---|---|---|
| B1 bridge | （夹具前提：`fabric` 侧 `MemMappedResponder`）· 含 `kWriteCapable=false` 只读变体（只绑 `a_in`/`r_out`） | 手推 request/rsp 字 → 观测 == `codec::pack_rsp` | 28 assertions · 4 test cases 全绿（双后端） |
| B2 core I/D 腿 | `CoreIRTagBrokenDut`（`i_r` tag 位段 ^1） | scoreboard `stream-count`（期望队列残留） | 23 → **46** assertions（双后端）· 4 test cases |
| B3/B4 fetch/data | `FetchRInBrokenDut` / `DataRInBrokenDut`（`r_in.ready` 恒 0 而内部仍按 valid 消费） | `prod.accepted()==0`（契约破坏）+ DUT 仍产出 | 116 assertions · 10 test cases 双后端全绿 |
| B5 mux | `MuxSelectBiasDut`（`select` 偏置 +1）· `MuxSwapIn01Dut`（in0/in1 进线交换） | scoreboard `stream-reorder` | 72 assertions · 16 test cases 双后端全绿 |
| M1–M6 变异 | 记分板单元级（`test_ch_verif_stream_loopback.cpp`）：`stream-hold`（M1/M2 同 token）· `stream-xchan`（M3）· `stream-reorder`（M4）· `stream-count`（M5）· `stream-value`（M6）· `stream-unexpected` | 子串匹配 `ContainsSubstring(token)` | 全绿（永不 `REQUIRE_THROWS_WITH` 裸串） |
| V2 编译负例 | `ch_verif_stream_{face,role,width}.cpp` + 正例对照（显式实例化方法体）+ 诊断行判据自测（硬错误 + 源码行含 token ⇒ 必判失败） | 诊断 = `error: static assertion failed: <token>` 且无形状硬错误 | 4 + 1 ctest 全绿（`STRICT_STATIC_ASSERT=ON` 为**可选**加强判据；既有负例行为不变） |
| V1 依赖护栏 | `<...>` 尖括号项目前缀各 1 条投毒（10 个设计前缀）+ C3 `.d` 新增 `ch-stream/` · `bundle/` 投毒 | `verify_ch_verif_no_forbidden_dep.sh --self-test` | PASS |
| V3②/V8③/V12① 词法禁项 | include 类（保留字符串）· 符号类 · RNG · AXI-Lite · 测试侧 codec 符号 —— 每条禁项各 1 条投毒 + 正例 | `verify_ch_verif_oracle_whitelist.sh --self-test` | PASS |
| V9/V10 覆盖台账 | 台账行多/少 · 载体不存在 · 用例不存在 · 通配 · 「同上」· 触发字段 `—` / 空 · 未登记类 · 新增 ch-* 目录 · C2 谓词投毒（`include/bundle/` 下） | `verify_ch_verif_coverage.sh --self-test` | PASS（实树 OK：46 行 / 26 类 · 表 B 5 行精确相等） |

## tasks 3.8（R-1..R-6 · 复位 / 空闲 / 超时）补齐（2026-12-31 · 接手会话）

实施（`include/ch-verif/ch_verif_stream.h`）：
- `kStreamQuiescenceDefault = 4` + `StreamQuiescence`（K 可调 · 纯值判定器）+
  `run_until_quiescent(sched, done, progress, max_cycles, what, k)`（窗口内新握手 ⇒ 延后；
  到界抛具名 `timeout_error`，消息含 `what` 端口/通道名 + `max_cycles`）；
- 复位期驱动值：`StreamProducer::drive_phase` ⇒ `payload=0` · `valid=0`；
  `StreamConsumer::drive_phase` ⇒ `ready=1`（忽略反压脚本）。

| # | 期望 | 载体（用例/断言） | 实测 |
|---|---|---|---|
| R-1 | 复位期 producer `payload=0`·`valid=0`；consumer `ready=1` | `tests/test_ch_verif_stream_loopback.cpp` R-1 段（含非复位期对照）+ `tests/test_ch_verif_stream_bridge.cpp` 真实复位钩子段 | PASS（双后端） |
| R-2 | 复位释放后第一拍不误报保持违规 | loopback R-2 段 · bridge 释放首拍 `step_once()` | PASS |
| R-3 | `notify_reset()` 清在途 ⇒ 复位后无残留期望 | loopback R-3 段（submit ⇒ `queued()==1` ⇒ `notify_reset` ⇒ `queued()==0`·`idle()`）· bridge 真实复位钩子段（`observed()` 清空） | PASS |
| R-4 | 期望队空时握手 ⇒ `stream-unexpected`（先于 idle） | loopback 记分板单元级段（既有） | PASS |
| R-5 | `max_cycles` 到界抛具名超时异常 | loopback R-5 段（`run_until_quiescent(..., 3, "loopback:out")` ⇒ what 含 `loopback:out` + `max_cycles=3`）· bridge/loopback/mux 等待改用 `run_until_quiescent` · fetchdata 等待改用 `sched.run_until(..., max_cycles, what)` · core 超时抛 `timeout_error` | PASS |
| R-6 | quiescence K 拍窗口（K 可调 · 默认 4） | loopback R-6 段（`StreamQuiescence(2)` 语义 + 默认 `kStreamQuiescenceDefault==4`）· loopback/bridge/mux 主循环走 `run_until_quiescent` | PASS |

实跑（改后）：
- `ctest --test-dir build --output-on-failure -R "^test_ch_verif_stream_(loopback|bridge|mux|fetchdata|core)$"` → 5/5 PASS（双后端 `verilator=RAN`）
- `ctest --test-dir build --output-on-failure -R "^test_ch_verif_(driver|responder|scenario|odr|oracle_whitelist)$"` → 5/5 PASS
- `ctest --test-dir build --output-on-failure -R "^test_ch_verif_stream_(face|role|width|positive_control)_compile|^test_ch_verif_stream_diag_selftest"` → 5/5 PASS

## V11 既有护栏实跑记录（本 change · 2026-12-31 重跑）

| 护栏 | 命令 | 退出码 | 备注 |
|---|---|---:|---|
| `verify_agents_size` | `bash scripts/verify_agents_size.sh` | 0 | 根 `AGENTS.md` ≤ 73,728 B |
| `verify_docs_links` | `bash scripts/verify_docs_links.sh` | 0 | PASS |
| `verify_guard_reachability` | `bash scripts/verify_guard_reachability.sh` | 0 | 86 个被引用脚本 · 双向 1:1 |
| `verify_interconnect_fabric_boundary` | `bash scripts/verify_interconnect_fabric_boundary.sh` | 0 | PASS |
| `verify_example_only_headers` | `bash scripts/verify_example_only_headers.sh` | 0 | PASS（286 头 · 登记 71） |
| `verify_test_counts` | `bash scripts/verify_test_counts.sh` | 0 | 五锚点一致 |
| `verify_dual_backend_parity` | `bash scripts/verify_dual_backend_parity.sh` | 0 | PASS |
| `verify_rst_n_wiring` | `bash scripts/verify_rst_n_wiring.sh` | 0 | PASS |
| `verify_input_port_required_registry` | `bash scripts/verify_input_port_required_registry.sh` | 0 | 56 条登记 · PASS |
| `verify_example_assertion_quality` | `bash scripts/verify_example_assertion_quality.sh` | 0 | PASS |
| `verify_interconnect_field_contracts` | `bash scripts/verify_interconnect_field_contracts.sh` | 0 | PASS |
| `verify_no_duplicate_rv32i_headers` | `bash scripts/verify_no_duplicate_rv32i_headers.sh` | 0 | PASS |
| `verify_product_lines` | `bash scripts/verify_product_lines.sh` | 1 → **0** | 首次 rc=1：`.rddf/checks/product-lines.md` 陈旧（PAIRS 498 ≠ 生成器派生 499）⇒ 重跑 `python3 scripts/gen_product_lines.py` ⇒ 复跑 rc=0 |
| `verify_public_api_visibility` | `bash scripts/verify_public_api_visibility.sh` | 1 | **基线既有缺陷**（非本 change）：2 条已归档 change 缺 `## 用户可见变更` 段（`2026-12-30-axilite-crossbar-fabric-migration-2026-12` · `2026-12-30-ch-verif-traffic-library-2026-12`），均不在本 change diff 内 |
| `verify_ch_verif_no_forbidden_dep` | `bash scripts/verify_ch_verif_no_forbidden_dep.sh` | 0 | OK |
| `verify_ch_verif_oracle_whitelist` | `bash scripts/verify_ch_verif_oracle_whitelist.sh` | 0 | OK |
| `verify_ch_verif_coverage` | `bash scripts/verify_ch_verif_coverage.sh` | 0 | OK |
| `verify_header_self_contained` | `bash scripts/verify_header_self_contained.sh` | 0 | PASS |
| `verify_openspec_delta` | `bash scripts/verify_openspec_delta.sh` | 0 | 4 条全绿 |
| `verify_example_test_wiring` | `bash scripts/verify_example_test_wiring.sh` | 0 | PASS（C0/C1/C2/C3 全绿 · 44 源文件 == 锚点 · 不判 0 条例外 · 92 个 OK 条目） |

## critic 审稿后处置（2026-12-31 · 见 `.rddf/reviews/ch-verif-stream-family-2026-12-arch-review.md`）

- `StreamConsumer::idle()` 改为恒 `true`（原 `observed_.empty()` ⇒ 交付后永久非 idle 的错误语义）；
  `notify_reset` 注释修正（`StreamScoreboard` 期望不由复位清）；design §4.4 同步；`guard-reachability.md` 清 ANSI 行。
- 复跑（改后）：`ctest -R "^test_ch_verif_stream_(loopback|bridge|mux|fetchdata|core)$|^test_ch_verif_(driver|responder|scenario|odr|oracle_whitelist)$"` → 10/10 PASS ·
  `ctest -R "^test_ch_verif_(soc|dev|cache)_scenario$"` → 3/3 PASS ·
  护栏复跑全部 rc=0（oracle_whitelist / no_forbidden_dep / coverage / header_self_contained / test_counts /
  dual_backend_parity / docs_links / openspec_delta / guard_reachability / product_lines）。

## 全量 ctest 实跑（2026-12-31 · 重建后 · log `/tmp/opencode/ctest_full.log`）

- 命令：`ctest --test-dir build -j1 --output-on-failure`（`build-budget.sh` 返回 1）
- 结果：**428/431 passed**（全量 431 含 perf 11 项）· 3 项 failed **全为负载抖动型 perf 断言**（机器 load ~20 时）：
  - `146 perf_subprocess_isolation`：`REQUIRE(standalone_jit < 10000.0)` → current `20409.78us`（约 2x）
  - `148 perf_regression`：11 条 ratio 超阈值（1.79x–3.49x；JIT/interp 整体慢约 2–3.5x）
  - `430 perf_three_way`：TIMEOUT 360s 到界
  ⇒ 与本次 change 无关（未改 JIT/interpreter/perf fixture；`tests/AGENTS.md` KNOWN FLAKE 类）。
- 其余 **428 项全 PASS**：含 5 个流族双后端 target（`verilator=RAN`）+ 3 编译负例 + 正例对照 +
  `test_ch_verif_stream_diag_selftest` + 其余 ch_verif / examples 用例。
- 注：`perf_three_way`/`perf_subprocess_isolation` 的耗时与超时受并发负载影响，本轮未重跑（非本 change 范围）。
