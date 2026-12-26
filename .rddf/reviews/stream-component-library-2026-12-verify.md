# stream-component-library-2026-12 — 验收报告（rdd-verifier）

- 判据来源：`openspec/changes/stream-component-library-2026-12/proposal.md` §Acceptance（A1–A10）
- 实现分支 tip：`9b7e53fd`（worktree `.rddf/wt/stream-component-library-2026-12`）
- 已用轮次：1（首次验收即通过）
- 判决缓存：`.rddf/state/verifier/.ac-verdict-stream-component-library-2026-12.json`（verification_state = passed · failed_acs = []）

## 逐条判定（A1–A10：全部 pass）

| AC | 判定 | 证据摘要 |
|---|---|---|
| A1 库/边界/白名单 | pass | `include/ch-stream/`（`AGENTS.md` 两张依赖表 + 命名判据 · `ch_stream_mux.h`）+ `include/ch-stream.h` 存在；`verify_ch_stream_no_forbidden_dep.sh` OK · `--self-test` PASS |
| A2 组件形态 + 公开几何 | pass | `class ChStreamMux : public ch::Component`（:178）· `__io(ChStreamMuxPorts<N,T> ports;)`（:188）· ctor 签名（:190）· 测试用 `ch::ch_device<Mux4>`（:63）；`ctest -R "ch_stream.*compile"` 4/4 |
| A3 端口面 | pass | `ctest -R test_ch_stream_mux` 1/1；用例断言 `top_in0_payload..top_out_ready` 具名端口、无 `unnamed_`、data_ports==16 |
| A4 行为等价 + 越界 | pass | `ctest -L verilator_e2e -R ch_stream_mux` 1/1（双后端）；N=3 select=3 ⇒ `out_valid == 0` 且全 `in[i]_ready == 0`（手推期望） |
| A5 select 稳定性义务 | pass | `docs/usage_guide/07-stream-components.md:681` 写明调用方 MUST 保持 `select` 与被选中上游稳定；判别用例「stall 期改 select ⇒ 按组合语义改选」在 `test_ch_stream_mux.cpp` |
| A6 边界与守卫 | pass | 4 个 `DUAL_BACKEND_TEST_PAIR`（N=2/3/4/8 各 1）；3 负例 TU（`N=1` / `N=5` / `T=int`）+ 1 正例对照；`ctest -R "ch_stream.*compile"` 4/4 |
| A7 chlib / 既有面零改动 | pass | `git diff 5076d7f2 -- include/chlib examples/stream` 0 文件；全量 ctest（非 perf）400/401 |
| A8 仓外可消费 | pass | 安装树含 `ch-stream.h` + `ch-stream/ch_stream_mux.h`；consumer TU（父 `describe()` 内 `ch_module<ChStreamMux<4,ch_uint<8>>>` 嵌套装配）运行 `RESULT: PASS` |
| A9 登记面与计数 | pass | 活账「登记清单」+「新增公开符号」（2 命中）· `CHANGELOG ## 2026-12-25` · `example-only-headers.tsv` 登记（EXPECTED 70）· `ctest -N` = 401（385+3+13）· `-L verilator_e2e` = 98（96+1+1）；`verify_test_counts` / `verify_example_only_headers` / `verify_hierarchical_p8` / `verify_rst_n_wiring` 绿 |
| A10 capability | pass | `openspec/changes/.../specs/ch-stream-component-contract/spec.md` 存在（Requirement/Scenario 11 行），经 archive 合并入主 spec |

## 失败项与基线红（非本 change 引入，同 main 复现）

- `perf_regression`：verilator/jit 微基准慢于基线（环境漂移；main 既有 verifier 报告同定性）。禁止单独 `-R perf_regression` 判红。
- `verify_public_api_visibility.sh` R1：既有归档 change `2026-12-24-ch-riscv-mini-soc-2026-12` 缺 `## 用户可见变更` 段（main 同样红）。
- `verify_example_test_wiring.sh`、`run_all_ported_tests.sh`：`.rddf/checks/runtime-budget-registry.tsv` 17 行 `review_by=2026-12-24 < today`（同 main 红 · 日期过期）。
- `tb_ch_riscv_mini_soc`（example）：登记表预算 4800s（实测 3839s），未在本轮跑完；examples 改动为零。

## 遗留清扫

- TODO/FIXME/临时日志/被 skip 测试：diff 扫描 0 命中；探针 fixture（`tests/fixtures/ch_stream_ports/` 以外的 Task 1 探针）已删除，结论记入 `design.md`。
- 计数锚点：4 个锚点已同步（385 / 96 / 83 / 429）并生成 `.rddf/checks/product-lines.md` 派生面。
