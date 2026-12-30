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
