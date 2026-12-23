# 验收报告 —— `ch-riscv-soc-product-shape-2026-12`

> **落点**：`.rddf/reviews/`（产品落点 · 由 verifier 角色层撰写）；**记账落点**：`.rddf/state/verifier/`（verdict cache + audit log）。

- **判定**：全部 AC **pass**（8/8 · AC-5 带 caveat）· `verification_state = passed` · `failed_acs = []`
- **实现锚点**：`openspec/ch-riscv-soc-product-shape-2026-12` @ `e36182bd32cf4a1acd19390e3dc13b2f64b7fb29`（worktree `.rddf/wt/ch-riscv-soc-product-shape-2026-12`）
- **运行时间**：2026-12-23T15:59:18Z（by `rdd-verifier`）
- **已用轮次**：1 轮（无失败 ⇒ 无回环）

## 判据来源

1. `openspec/changes/ch-riscv-soc-product-shape-2026-12/proposal.md` 的 `## Acceptance` 段（**8 条** A1–A8，逐字提取）
2. `docs/adr/ADR-099-ch-riscv-soc-product-shape-and-onchip-devices.md` D4/D7（Accepted）
3. `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md` Amends ①⑦（dated 修订）
4. `openspec/changes/ch-riscv-soc-product-shape-2026-12/specs/**`（ch-memmapped-device delta）

## 逐条判定

### AC-1 —— pass（confidence 0.95）

**AC 原文**：**A1 库边界与依赖方向**

**证据**：

- `Bash` — `ls include/ch-dev/` + `grep -rn 'namespace ch::ch_dev' include/ch-dev/` ⇒ 4 文件（`AGENTS.md` / `ch_dev_common.h` / `ch_mem_mapped_ram_slave.h` / `ch_mem_mapped_reg_block.h`）；三个头均 `namespace ch::ch_dev`
- `Bash` — `grep -hn '#include' include/ch-dev/*.h | sort -u` ⇒ 仅 `ch.hpp` / `core/*` / `interconnect/canonical/{fields,mem_mapped}.h` / `interconnect/window_desc.h` / `ch-dev/ch_dev_common.h`（无 `cpu/` `ch-cpu/` `ch-cache/` `axi4/` `interconnect/proto/`）
- `Bash` — `bash scripts/verify_ch_dev_no_forbidden_dep.sh`（RC=0）· `--self-test`（PASS）
- `Bash` — `grep -n verify_ch_dev_no_forbidden_dep .github/workflows/ci.yml .rddf/checks/guard-reachability.md AGENTS.md` ⇒ `ci.yml:1628/1635` · `guard-reachability.md:60` · `AGENTS.md:419`
- `Bash` — `git diff 8f16e81b e36182bd --stat -- include/{cpu,axi4,interconnect,ch-cpu,ch-cache,chlib,core,bundle,utils} src` ⇒ 空（保护面零 diff）；`grep -rn 'ch-dev/' include/ch-cpu include/ch-cache` ⇒ 无命中（反向对称规则成立）

### AC-2 —— pass（confidence 0.93）

**AC 原文**：**A2 `ChMemMappedRamSlave` 组件级判据**

**证据**：

- `Bash` — `./build/tests/test_ch_dev` ⇒ `All tests passed (1258 assertions in 38 test cases)`（双后端）
- `Bash` — `grep -n 'DUAL_BACKEND_TEST_PAIR(' tests/test_ch_dev.cpp` ⇒ 19 个 pair；ram 用例名覆盖：read 1 beat latency / write commits on edge / id echo · wstrb partial write preserves neighbor bytes · wstrb==0 keeps data, responds Okay, still produces wr_obs · direct write visible to bus and produces no wr_obs · direct write works during reset; out-of-window/unaligned · wr_obs on commit; illegal write produces no wr_obs · normal response holds valid+payload under backpressure · single outstanding blocks other direction and second … · illegal read produces len+1 SlaveErr beats with last · illegal write drains wr_beat to last then held SlaveErr · out-of-window alias request fails explicitly · reset clears control state and keeps byte banks
- `Bash` — 全量 ctest 日志 ⇒ `test_ch_dev Passed 12.52s`；4 个编译负例 + 正例对照 5/5 Passed

### AC-3 —— pass（confidence 0.93）

**AC 原文**：**A3 `ChMemMappedRegBlock` 组件级判据**

**证据**：

- `Bash` — `./build/tests/test_ch_dev` ⇒ 38 用例 / 1258 断言全通过
- `Bash` — `grep -n '"ch-dev regblock:' tests/test_ch_dev.cpp` ⇒ 6 个 pair：offset mapping, reset values, RW/RO/W1C and reserved bits · illegal offset / out-of-window / unaligned -> SlaveErr · read side effect triggers at handshake, repeats · write side effect at commit; wstrb==0 does not trigger · basic spec src_addr/dst_addr/length/status · response backpressure hold and single outstanding

### AC-4 —— pass（confidence 0.95）

**AC 原文**：**A4 编译期守卫（token ↔ 约束映射 · 每类至少 1 负例 TU + 1 正例对照）**

**证据**：

- `Bash` — `grep -rn 'ch_dev_width_violation|ch_dev_capacity_violation|ch_dev_window_violation|ch_dev_regspec_violation' include/ch-dev/*.h` ⇒ 4 个 token 均在实现头存在
- `Bash` — `ls tests/compile_fail/ | grep ch_dev` ⇒ 4 负例 TU + 正例对照 `ch_dev_positive_control.cpp`
- `Bash` — 全量 ctest 日志 ⇒ `#387`–`#391` 共 5/5 Passed

### AC-5 —— pass（confidence 0.82 · caveat）

**AC 原文**：**A5 登记与豁免**

**证据**：

- `Bash` — `grep -n 'ch-dev' .rddf/checks/example-only-headers.tsv` ⇒ 行 59-60 登记两叶子头；行 61-83 同时补登记 23 个既有漏登头
- `Bash` — `grep -n 'EXPECTED=' scripts/verify_example_only_headers.sh` ⇒ `EXPECTED=69`（AC 字面 46）
- `Bash` — `bash scripts/verify_example_only_headers.sh`（PASS，RC=0）· `--self-test`（PASS，6 条投毒各自成立）
- `Bash` — `python3 scripts/lib/interconnect_field_contracts.py --self-test`（全绿，含 R3 覆盖 `tests/test_ch_dev*.cpp` 与解析 `DUAL_BACKEND_TEST_PAIR` NAME）· `--check .` PASS
- `Bash` — `.rddf/checks/interconnect-adapter-field-contracts.md` 9 行 `core:ch_dev`（10 列非空）；捕获测试名逐一命中 `tests/test_ch_dev.cpp`
- `Bash` — `.rddf/checks/input-port-required-registry.md` 77-78 行两设备行；测试以 `sim.set_input_value(io.rst_n, …)` 驱动（86/118/120/451）；`bash scripts/verify_rst_n_wiring.sh` 主+self-test OK

**Caveat（如实披露）**：`EXPECTED` 实际为 **69** 而非 AC 字面 46 —— 基线主仓上 `verify_example_only_headers.sh` 原本 **FAIL**（67 违规 / 登记 44 ⇒ 23 个既有漏登头），补登记 23 个为让「主检查绿」所必需；proposal 的「用户可见变更」段已写明（`EXPECTED 44→69`）。提交说明（commit message）仅有单行标题，未写该数。

### AC-6 —— pass（confidence 0.94）

**AC 原文**：**A6 文档与已签批 ADR 的同步**

**证据**：

- `Bash` — `grep -cE 'direct 写并发禁止|复位边界|wr_obs|4 字节银行|字节序|字段契约表' include/ch-dev/AGENTS.md` ⇒ 命中 11 处（6 关键字全覆盖）
- `Bash` — `grep -n 'ch-dev' include/AGENTS.md` ⇒ 行 28 目录说明
- `Bash` — `grep -n 'ch-dev|ADR-099' docs/architecture/generic-interconnect-architecture.md` ⇒ Primary ADRs 行 5 + §2 分层图行 30
- `Bash` — `grep -n 'Amends' docs/adr/ADR-098-*.md` ⇒ 行 79（①）与行 119（⑦）dated 2026-12-23 修订
- `Bash` — `git diff 8f16e81b e36182bd --stat -- docs/adr/ADR-092*..ADR-097*` ⇒ 空（零 diff）

### AC-7 —— pass（confidence 0.95）

**AC 原文**：**A7 双后端与计数锚点**

**证据**：

- `Bash` — `grep -n 'test_ch_dev' tests/CMakeLists.txt` ⇒ `add_dual_backend_test(test_ch_dev SOURCES test_ch_dev.cpp)`（行 2008-2009）
- `Bash` — `grep -nE '^- (CTEST_TOTAL|VERILATOR_E2E_TOTAL|DUAL_BACKEND_PARITY_TOTAL|DUAL_BACKEND_PARITY_PAIRS)' AGENTS.md` ⇒ `lib=379` / `lib=94` / `riscv-mini=81` / `riscv-mini=417`
- `Bash` — `bash scripts/verify_test_counts.sh`（主+self-test RC=0）· `bash scripts/verify_dual_backend_parity.sh`（主+self-test RC=0）

### AC-8 —— pass（confidence 0.92）

**AC 原文**：**A8 回归与构建**

**证据**：

- `Bash` — `nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"`（worktree）⇒ RC=0 · 0 error · 19 warning 全部来自既有头（`lnodeimpl.h` 12、`logger.h` 7），新文件 0 warning
- `Bash` — `ctest --output-on-failure -LE perf -j"$(build-budget)"`（worktree/build，日志 `/tmp/opencode/ctest-full.log`）⇒ **100% tests passed, 0 tests failed out of 384**（Total 3430.67s）；`test_ch_dev` Passed 12.52s · `test_ch_cache` Passed 12.88s · `test_ch_cpu_mem_bridge` Passed 18.04s（零回归）
- `Bash` — 改动护栏主+self-test：`verify_ch_dev_no_forbidden_dep` / `verify_example_only_headers` / `verify_rst_n_wiring` / `verify_guard_reachability` / `verify_test_counts` / `verify_dual_backend_parity` / `verify_docs_links` 全 RC=0；`interconnect_field_contracts.py --self-test` RC=0；`verify_openspec_delta.sh` main RC=0（该脚本无 `--self-test` 参数）

## 失败项与路由建议

- **失败项**：无（8/8 pass · `failed_acs = []`）。
- **路由**：无（`route = archive-ready`）⇒ 可进入 P3 归档门（merge 与 `git push` 需用户确认）。

## 遗留清扫（本次范围内）

| 项 | 结果 | 证据 |
|---|---|---|
| TODO / FIXME / XXX / HACK | 0 | 新增文件 grep = 0 |
| 临时调试输出（printf / std::cout / std::cerr / CHINFO / CHWARN / CHERROR） | 0 | 新增文件 grep = 0 |
| 被 skip 的测试（SKIP） | 0 | `tests/test_ch_dev.cpp` grep = 0 |
| 注释掉的代码 | 0 | 新增文件 grep = 0 |
| 半截实现 | 0 | `tasks.md` 8/8 勾选 |
| 保护面零 diff | 成立 | `git diff` 0 行 |
| 范围外历史遗留 | 仅记录不改 | ① `verify_public_api_visibility.sh` R1 报 2 个既有归档 change 缺「## 用户可见变更」（`ch-cache-test-gap-closure-2026-12` / `ch-cpu-test-gap-closure`，基线一致）；② `verify_example_only_headers.sh` 基线 23 个漏登头本次已补登记（EXPECTED 44→69，见 AC-5 caveat） |

## 已用轮次

- 本轮 = **第 1 轮**（无 fail ⇒ 无回环）。历史：0 轮。
