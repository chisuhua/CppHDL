# interconnect-real-protocol-adapters-and-examples — 验收报告（verifier）

- 日期：2026-12-19（UTC 2026-12-18T23:02Z）
- 角色：verifier
- 判据来源：`openspec/changes/interconnect-real-protocol-adapters-and-examples/proposal.md` 的 `## Acceptance`（AC-1..AC-11，共 11 条；verbatim 见 verdict cache）
- 实现分支 tip：`openspec/interconnect-real-protocol-adapters-and-examples` = `a14b425823927a3334a91990fe26d1e0a5c2a373`
- verdict cache：`.rddf/state/verifier/.ac-verdict-interconnect-real-protocol-adapters-and-examples.json`
- 结论：**全部 11 条 AC pass** · `verification_state: passed` · `failed_acs: []` · 已用轮次 1/3

## 逐条判定与证据

| AC | 判定 | 关键证据 |
|---|---|---|
| AC-1 | pass (0.95) | 11 协议各 `Ports+Adapter`（2 文件/协议）；字段契约表各协议 6–14 行；APB 行主题文档 §4「已实施」；`WSkid(MP&, ch_bool rst_n)` 必填；变异证据 52 行（M1–M3 flush 红→还原复绿；M4/M6/M8 缺口已补强重跑 M4b/M6b/M8b 转红）；`ctest -R "^test_interconnect"` 44/44 通过 |
| AC-2 | pass (0.93) | `tests/compile_fail/interconnect_*.cpp` 26 个 TU（本 change 14 个：11 负例+3 正例）含固定 `static_assert` token；`l2_err_gate.h` 有 Master/SlaveErrGate、`wlast` 排空、ID 回显、读 `len+1` 拍；运行期 WRAP/narrow/`len!=0`/TL Denied 测试名均已查；ctest 44/44 |
| AC-3 | pass (0.98) | `git diff --stat 68de7fe8..HEAD -- <保护路径>` 空（0 files）；`68de7fe8..e357156a` 保护路径无提交；`verify_product_lines/docs_links/guard_reachability/test_counts` 全 PASS |
| AC-4 | pass (0.93) | axi4_full 7 用例 + axi4_lite 5 用例覆盖 single/INCR/FIXED/W-before-AW/ID echo/runtime WRAP/narrow/slave len!=0/reset flush；旧 include/axi4 引用仅注释说明，R4 隔离护栏 PASS；M1/M2/M3 去 flush 变异红→复绿；dual/wide 通过 |
| AC-5 | pass (0.90) | 字段表 TL-UL/UH/TL-C/CHI 行齐全（TL-C E tie 0/dst 常量/last；CHI opcode/dst=TgtID/last）；canonical-fields 末尾 PacketChannel opcode 命名空间表；TL-C/CHI 闭集拒收 + 通道独立性测试与示例「正向阻塞时反向推进」断言；`ExtraHeader` 用例存在；proto 目录无 snoop/coherency/credit/retry/CRC 实现；窄 config payload ≤64（CHI REQ 58b / TL-C A 54b） |
| AC-6 | pass (0.93) | 4 个护栏脚本存在；ci.yml 含 protocol_isolation/field_contracts/window_guard/emit 及 self-test；guard-reachability 双向登记（行 71）；field_contracts/protocol_isolation `--self-test` rc=0；AGENTS 护栏索引 61 个、`CTEST_TOTAL lib=341`、`PARITY_PAIRS 372`、main()=53；`verify_agents_size` 66158B ≤72KiB PASS |
| AC-7 | pass (0.95) | 主题文档 §4 全部协议已实施 + §9 P1 交付；ADR-094/095 关联 change/AC 映射在位；CHANGELOG 2026-12-18 条目；`include/interconnect/AGENTS.md`「四象限」「显式通道模型」；ADR-092/093 dated addendum 回指 ADR-094；`verify_openspec_delta` R1–R4 全绿、`verify_docs_links` PASS |
| AC-8 | pass (0.98) | 12 个 `*_example_top.h` + 12 个 `tb_*_example.cpp`；`AGENTS.md` + `CMakeLists.txt` 存在；无 `TEST_CASE`（仅 AGENTS 文本提及）；无 `examples/interconnect/tests/`；`^int main` 仅命中 12 个 tb |
| AC-9 | pass (0.82) | tracked 含 12 个 `tb_ic_*`；`verify_examples_rtl_sim_coverage` PASS（47 == 23 ∪ 24）；`.non-product-lines` 已登记；12 个示例日志全部 `RESULT: checks=N fails=0`；`verify_example_test_wiring` PASS、`verify_example_assertion_quality` PASS、docs_links/runtime_budget PASS。默认 `run_all_ported_tests.sh` 有 3 项**存量**超时（`tb_riscv_soc`/`tb_stream_riscv_mini`/`tb_stream_full_core`，用户裁决接受交 CI 单独处理）；`EXAMPLE_TIMEOUT_SECONDS=120` 下 47 PASS/0 FAIL/0 TIMEOUT；`tb_stream_full_soc` 已按登记预算 180s 通过 |
| AC-10 | pass (0.97) | `verify_examples_interconnect_emit.sh` 正常模式 PASS（遍历示例、未知参数 exit 2、`--out` 语义）；`--self-test` PASS（投毒转红→还原复绿）；ci.yml 两步 + guard-reachability 双向登记 |
| AC-11 | pass (0.93) | `git diff --name-status e357156a..HEAD -- examples tests | grep ^M` 仅 `examples/CMakeLists.txt`、`examples/.non-product-lines`、`tests/CMakeLists.txt`、`tests/test_interconnect_dual.cpp`、`tests/test_interconnect_mem_mapped.cpp`；AGENTS/CMake/tsv 锚点与 47/24 计数同步；`verify_agents_size` PASS；examples 无 router/arbiter/coherence 引擎；TL-C/CHI 示例/top 显式标注「点对点独立通道链路」「仅协议层接口」 |

## 失败项与路由建议

无失败项（`failed_acs: []`）。无需路由（不触发 builder/planner 回环）。

## 遗留清扫复核

- 范围：`include/interconnect/proto/**`、`include/interconnect/l2_err_gate.h`、`examples/interconnect/**`、`tests/test_interconnect_*.cpp`、`tests/compile_fail/interconnect_*.cpp`、`scripts/verify_examples_interconnect_emit.sh`、`scripts/lib/interconnect_*.py`。
- TODO/FIXME/XXX/HACK：0 命中。
- `SKIP(` / `#if 0` / 注释掉的禁用用例：0 命中。
- 临时调试日志：无（`std::cerr` 仅示例 TB 的 FAIL/FATAL 诊断输出）。
- 未替换 mock / 临时 fallback：无。
- 已知边界（非本轮遗留，已由 critic 记录并由用户裁决）：① `.rddf/checks/interconnect-mutation-evidence.md` 明示「未穷举全部 tie 逐字段变异」（已有 17 条实测闭环 + M4b/M6b/M8b 补强）；② TL-C/CHI 因 stream_fifo >64 位 payload 已知限制采用窄配置；③ 默认预算 3 项存量超时交 CI 单独处理。

## 已用轮次

- 本 change verifier 轮次：**1/3**（`retry_count=0`；本次为首次验收，全部 pass）。
