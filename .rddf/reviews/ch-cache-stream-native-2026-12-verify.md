# 验收报告 —— `ch-cache-stream-native-2026-12`

> **落点**：`.rddf/reviews/`（产品落点 · 由 verifier 角色层撰写）；**记账落点**：`.rddf/state/verifier/`（verdict cache + audit log）。

- **判定**：全部 AC **pass**（8/8）· `verification_state = passed` · `failed_acs = []`
- **实现锚点**：`openspec/ch-cache-stream-native-2026-12` @ `305ae99c2dca8afcd6d7a4b590c8b1b6b8399df0`
- **运行时间**：2026-12-22T07:31:51Z（by `rdd-verifier`）
- **已用轮次**：1 轮（无失败 ⇒ 无回环）

## 判据来源

1. `openspec/changes/ch-cache-stream-native-2026-12/proposal.md` 的 `## Acceptance` 段（**8 条** A1–A8，逐字提取）
2. `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md` D1/D5/V1/V3（Accepted）
3. `openspec/changes/ch-cache-stream-native-2026-12/design.md`（端口面 / 状态机 / 策略表 / 原子性手推表 / fanin 节点清单）

## 逐条判定

### AC-1 —— pass（confidence 0.9）

**AC 原文**：**A1 目录/依赖/护栏**：`include/ch-cache/**` 存在，只依赖 canonical / `window_desc.h` / core / chlib / bundle /

**证据**：

- `Bash` — `find include/ch-cache -maxdepth 1 -type f` ⇒ `AGENTS.md` / `ch_cache_config.h` / `ch_stream_d_cache.h` / `ch_stream_i_cache.h`
- `Bash` — `bash scripts/verify_ch_cache_no_cpu_dep.sh` + `--self-test` ⇒ 主判据 OK（C1/C2/C3 双向 + `.d` 闭包）· `--self-test` PASS
- `Bash` — `grep -n verify_ch_cache_no_cpu_dep .github/workflows/ci.yml .rddf/checks/guard-reachability.md AGENTS.md` ⇒ `ci.yml:1614/1621` · `guard-reachability.md:58` · `AGENTS.md:418`
- `Bash` — `git diff --name-only 918a887e..HEAD -- <保护面>` ⇒ 0 行（保护面零 diff）
- `Read` — `include/ch-cache/AGENTS.md` ⇒ 含边界 / 端口方向表 / 位段公式 / 支持集 / 策略表 / 复位排空表 / R8b 豁免结论

### AC-2 —— pass（confidence 0.9）

**AC 原文**：**A2 组件与端口面**：I/D 两组件（`ch_stream_i_cache.h` / `ch_stream_d_cache.h`；公共配置 `ch_cache_config.h`）；

**证据**：

- `Bash` — `grep -nE 'ChStream[DI]Cache|MemMappedMasterPorts|MemMappedSlavePorts|rst_n|ReadOnly' include/ch-cache/ch_stream_d_cache.h include/ch-cache/ch_stream_i_cache.h` ⇒ `up=MemMappedMasterPorts` / `down=MemMappedSlavePorts` / 根级 `rst_n` / `ReadOnly=true` I-cache 别名
- `Bash` — `grep -nE 'test_ch_cache|ch_cache_.*compile' tests/CMakeLists.txt` ⇒ 6 个编译负例 TU + positive_control + `add_dual_backend_test(test_ch_cache)` 注册
- `Bash` — `ctest --test-dir build -R '^test_ch_cache' --output-on-failure` ⇒ **8/8 通过**；`test_ch_cache` **1119 assertions / 19 test cases** 全绿
- `Bash` — `grep -nE 'rd_req_id\) == 0|wr_addr_id\) == 0|rd_beat_id\) ==|wr_resp_id\) ==' tests/test_ch_cache.cpp` ⇒ 下游 id 恒 0 断言 (:281/:424)、上游 id 锁存回填断言
- `Read` — replacement 用例 (:820-878) ⇒ invalid way 优先 + 1-bit 指针初值 0 / 每次提交翻转，手推驱逐目标
- `Bash` — `bash scripts/verify_rst_n_wiring.sh && bash scripts/verify_input_port_required_registry.sh --self-test` ⇒ 均通过

### AC-3 —— pass（confidence 0.9）

**AC 原文**：**A3 判别性语义（事务计数 + 顺序）**：冷 miss 恰好 `BEATS_PER_LINE` 笔 `rd_req`（参数全对）；温命中 0 笔下游读；

**证据**：

- `Bash` — `grep -nE 'TEST_CASE\(|DUAL_BACKEND_TEST_PAIR\(' tests/test_ch_cache.cpp` ⇒ 覆盖冷 miss / 温命中 / write-through / 写命中合并 / 写 miss / 旁路 / 替换驱逐等 19 个用例（5 个 dual pair）
- `Read` — 测试助手与用例 ⇒ `cold_fill_line` 断言每拍 `rd_req` 参数（地址 = line base + k×4 · Get · size=2 · len=0 · INCR · id=0）；`expect_warm_hit` 断言 0 笔下游读；`write_through` 断言 1 笔 `wr_addr` + 1 笔 `wr_beat` + 等 `wr_resp`；旁路逐字段断言不改写
- `Bash` — `ctest --test-dir build -R '^test_ch_cache' --output-on-failure` ⇒ 8/8 通过（1119 断言）

### AC-4 —— pass（confidence 0.9）

**AC 原文**：**A4 错误/原子性/边界**：写命中非 Okay/corrupt ⇒ 失效命中行（错误后重读不得温命中旧值，产生新 fill）；

**证据**：

- `Read` — `tests/test_ch_cache.cpp` 写错误失效用例 ⇒ 覆盖 `SlaveErr` / `corrupt` / `ExOkay` / `Retry` / `Denied`，错误后同址重读强制产生新 fill
- `Read` — `tests/test_ch_cache.cpp` 原子性/非法请求/合并/旁路用例 ⇒ fill 任一拍错误中止后续 + 不提交 + 重填；窗口内非法读写显式 `SlaveErr`；`wstrb` 合并与未选道保持；窗口外 `DecErr` 原样
- `Bash` — `cat tests/compile_fail/ch_cache_positive_control.cpp tests/compile_fail/ch_cache_window_violation.cpp` ⇒ 6 个编译 token 负例 TU + 正例对照；positive control 含 `ExactWindow`（`size==LINE_SIZE` 接受）与 `!subset` 可失败负例
- `Read` — `include/ch-cache/ch_stream_d_cache.h` + `ch_cache_config.h` ⇒ 错误判定 `(resp==Okay && !corrupt)`；`ch_cache_window_ok` / `ch_cache_window_subset_of_fabric` 实现
- `Bash` — `ctest --test-dir build -R '^test_ch_cache' --output-on-failure` ⇒ 8/8 通过；bypass 用例使用窗口最后一字（`kWinBase+kWinSize-4`）验证不越窗

### AC-5 —— pass（confidence 0.9）

**AC 原文**：**A5 复位/流纪律**：`rst_n=0` 期间上游响应 `valid=0`；中途复位（fill/旁路/写/半笔）清空；空闲 stray 响应

**证据**：

- `Bash` — 复位用例 ⇒ 覆盖 fill 中途 / 写中途 / 旁路在途复位；复位期间上游 `rd_beat_valid`/`wr_resp_valid` = 0；valid 位向量清零后重读走新 fill
- `Bash` — stray 用例 ⇒ 空闲 `rd_beat` / `wr_resp` 按 `ready` 排空不上送；反压 payload 稳定；单 outstanding
- `Bash` — `valid` fanin 用例 ⇒ 非空遍历证明 + 5 个 valid 输出不含任一 ready fanin + `BadValidDut` 负例必红
- `Read` — `openspec/changes/ch-cache-stream-native-2026-12/design.md` §9 ⇒ 新增 `valid` fanin 节点清单（5 被测 valid / 5 ready 输入）与遍历规则
- `Read` — `include/ch-cache/ch_stream_d_cache.h` ⇒ `valid_r` 为 `ch_reg<ch_uint<VALID_BITS>>`（可复位），`ch_mem` 仅存 data/tag

### AC-6 —— pass（confidence 0.9）

**AC 原文**：**A6 字段契约表 / 扫描面**：`.rddf/checks/interconnect-adapter-field-contracts.md` 增 `core:ch_cache` 行

**证据**：

- `Bash` — `grep -c '| core:ch_cache |' .rddf/checks/interconnect-adapter-field-contracts.md` ⇒ **15 行**（tie / 转接 / 生成 / 拒收 + 捕获测试名）
- `Bash` — `bash scripts/verify_interconnect_field_contracts.sh` + `--self-test` ⇒ 主判据 PASS；self-test 含 R3 覆盖 `tests/test_ch_cache*.cpp` 与 R3 解析 `DUAL_BACKEND_TEST_PAIR` NAME
- `Bash` — `bash scripts/verify_interconnect_protocol_isolation.sh` + `--self-test` ⇒ 主判据 PASS；self-test 全绿（`core:ch_cache` 走 `core:*` 类别、无 `proto/ch_cache/`）
- 注：协议隔离护栏在基线存在 3 条 R2 误报（canonical `DW` / `rd_beat_ready` / `wr_resp_ready`），已在 `scripts/lib/interconnect_protocol_isolation.py` 修正派生规则（规范 width 与 `<stream>_valid/_ready` 流控名豁免）并加 self-test 正例（commit `8d79d07c`）

### AC-7 —— pass（confidence 0.9）

**AC 原文**：**A7 双后端与锚点**：组件测试双后端 parity（interpreter + verilator，`verilator_e2e` 标签）；`CTEST_TOTAL` /

**证据**：

- `Bash` — `verify_test_counts.sh` ⇒ CTEST_TOTAL `lib=368, riscv-mini=3, riscv-full=13`（=384）匹配 `ctest -N` ✓；VERILATOR_E2E_TOTAL 匹配 ✓
- `Bash` — `grep -c 'DUAL_BACKEND_TEST_PAIR(' tests/test_ch_cache.cpp` + `--list-tests` ⇒ 5 个 pair；interpreter/verilator 成对用例
- `Bash` — `ctest --test-dir build -R '^test_ch_cache'` + `verify_dual_backend_parity.sh` ⇒ 8/8 通过（含 `verilator_e2e` 标签）· parity 护栏 PASS

### AC-8 —— pass（confidence 0.86）

**AC 原文**：**A8 文档/登记/全绿**：`include/AGENTS.md`、`include/ch-cache/AGENTS.md`、`input-port-required-registry.md`

**证据**：

- `Bash` — 登记检查 ⇒ `include/AGENTS.md:27`、`input-port-required-registry.md:75/76`、`example-only-headers.tsv:36`、根 `AGENTS.md` 计数锚点
- `Bash` — 护栏批量运行 ⇒ `verify_header_self_contained` / `verify_rst_n_wiring` / `verify_input_port_required_registry`（主 + `--self-test`）/ `verify_port_naming` / `verify_component_naming` / `verify_test_counts` / `verify_docs_links` / `verify_guard_reachability` 全 RC=0
- `Bash` — `nice -n 10 cmake --build build --target cpphdl all-examples all-samples test_ch_cache -j"$(build-budget)"` ⇒ RC=0，0 个 error
- 注：默认 `all` 目标触发的 vendored verilator ExternalProject 失败于宿主 bison 找不到 `m4sugar.m4`（与基线/主仓同因，非本 change 引入）；项目代码目标构建 0 error
- `Bash` — `verify_example_only_headers.sh` worktree vs 主仓基线 ⇒ FAIL 23/23 条逐条一致（存量违规，ch-cache 无新增违规）

## 失败项与路由建议

- **失败项**：无（8/8 pass · `failed_acs = []`）。
- **路由**：无（`route = archive-ready`）⇒ 可进入 P3 归档门。

## 遗留清扫（本次范围内）

| 项 | 结果 | 证据 |
|---|---|---|
| TODO / FIXME / XXX / HACK | 0 | 新增代码 grep = 0 |
| 临时调试输出（printf / std::cout / CHINFO / CHWARN / CHERROR） | 0 | 新增代码 grep = 0 |
| 被 skip 的测试（SKIP） | 0 | `tests/test_ch_cache.cpp` / compile_fail grep = 0 |
| 半截实现 / 未替换 mock | 0 | tasks.md 8/8 勾选；plan 40/40 步骤勾选 |
| 注释掉的代码 | 0 | 新增代码 grep = 0 |
| 保护面零 diff | 成立 | 0 行（D6 清单） |
| 范围外历史遗留 | 仅记录不改 | `verify_example_only_headers.sh` 存量 23 条 FAIL（基线一致）；verilator ExternalProject 宿主 bison 路径限制（基线一致） |
