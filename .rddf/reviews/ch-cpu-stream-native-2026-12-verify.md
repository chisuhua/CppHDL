# 验收报告：ch-cpu-stream-native-2026-12

- **验收日期**: 2026-12-20
- **实现分支 / commit**: `openspec/ch-cpu-stream-native-2026-12` → `86faeed3bd06f01a939399df2d0289357672ad4c`
- **判据来源**: `openspec/changes/archive/2026-12-20-ch-cpu-stream-native-2026-12/proposal.md` `## Acceptance`（A1–A8，单一真相 = ADR-096 §5 V1–V8）
- **verdict cache**: `.rddf/state/verifier/.ac-verdict-ch-cpu-stream-native-2026-12.json`
- **已用轮次**: 1 / 3

## 逐条判定

| AC | 判定 | 置信度 | 证据摘要 |
|---|---|---|---|
| A1 边界 / 零 include/cpu / 旧线零改动 / spec delta | pass | 0.92 | `verify_ch_cpu_no_cpu_dep.sh` OK + self-test PASS；`git diff --stat 83380118..86faeed3 -- include/cpu include/axi4 include/interconnect src include/{chlib,core,bundle,utils} examples/riscv-mini/tests/riscv-tests` 为空；`examples/ch-riscv-full` 与 `examples/ch-riscv-mini/src` 已删；无 `interconnect/proto` include；`verify_openspec_delta.sh` 绿 |
| A2 通道模型 / profile 与字段契约登记 | pass | 0.90 | canonical-fields 22 行 ChCpu profile；adapter-field-contracts 14 行（绑定真实 TEST_CASE）；`verify_interconnect_field_contracts.sh` / `verify_interconnect_protocol_isolation.sh`（含 `core:ch_cpu` 类别 + self-test）PASS；`parse_test_case_names` 扩 `tests/test_ch_cpu*.cpp` + self-test；模板参数编译负例 ×4 + 正例对照；adapter 用例 47+16 断言；`ChCpuTbTop` = Core+Adapter+标量端口+TB slave 端到端路径 |
| A3 stream 契约与组件级判据 | **partial** | 0.62 | 5 stage + 级间流 + 显式控制口 + `valid` 不依赖 `ready`（代码）· 无 `stream_*_pipe`/`stream_fifo` · tag/fetch_err/data_err/load 错/仲裁/trap/branch/CSR/未对齐微程序用例通过；**缺口**：半笔写复位、early-DW 孤儿 DW（slave 模型未实现暂存槽）、`len!=0`/`last!=1` 运行期闭集拒收、`valid` 不依赖 `ready` 的 IR 静态判据缺测试 |
| A4 ISA 语义验收 | pass | 0.86 | 官方 `rv32ui-p-*` 40/40 PASS（`/tmp/opencode/official_results.txt`，tohost=1，总 67407 拍；g1 含 tohost=3 负向对照）；当前 `test_ch_cpu` 21 cases / 295 assertions 全过（含 R4 静默对齐与 SH 怪癖/R8 未实现 CSR） |
| A5 示例 / 登记守恒 | pass | 0.90 | `tb_ch_riscv_mini` 默认 `RESULT: checks=16 fails=0`；emit smoke OK（缺 `--out` exit 2）+ self-test PASS；tracked target + `.non-product-lines` + exclusions.tsv；`verify_examples_rtl_sim_coverage.sh` PASS；`examples/CMakeLists.txt` 计数 47→48；runtime budget g1–g8 登记且与 ctest TIMEOUT 一致 |
| A6 实例化点驱动完整 / 护栏登记 | pass | 0.82 | 10 个 ch-cpu 组件 `rst_n` 登记并各有判别性实例化用例；`verify_input_port_required_registry.sh` / `verify_rst_n_wiring.sh` / `verify_port_naming.sh` / `verify_no_duplicate_rv32i_headers.sh` PASS；address-map definition 行已登记；`stream_ready_ownership` R6 自动覆盖 tests/examples、R8b 显式不纳入（理由落 `include/ch-cpu/AGENTS.md`）|
| A7 首期边界登记可见 | **partial** | 0.66 | 单后端 `add_catch_test`（无 `verilator_e2e` / dual pair），`VERILATOR_E2E_TOTAL`/`DUAL_BACKEND_PARITY*` 锚点不变；KNOWN LIMITATIONS L1–L7 与 D5 同文；9 CSR 复位/WARL 表与测试对应；**缺口**：L1 的 `len!=0`/`last!=1` 拒收与半笔写复位负例测试缺失（与 A3 同源）|
| A8 文档 / 簿记与护栏 | pass | 0.88 | `verify_test_counts.sh`（BUILD_DIR 下）CTEST_TOTAL 371 == lib=355 + mini=3 + full=13；non-perf 360 / tests/test_*.cpp 196 / main() 54 一致；`verify_guard_reachability.sh` / `verify_docs_links.sh` / `verify_agents_size.sh` / `verify_product_lines.sh` / `verify_header_self_contained.sh` / `verify_port_naming.sh` PASS；`include/ch-cpu/AGENTS.md` / `examples/ch-riscv-mini/AGENTS.md` 存在互引；ADR-096 元数据回填；`verify_openspec_delta.sh` / `verify_openspec_purpose.sh` PASS |

`verification_state = passed`（无 `fail`；A3/A7 记 `partial` 并列出缺口）。

## 未闭合项（如实记录，非本批修复）

1. `len!=0` / `last!=1` 运行期闭集拒收（D5 L1）未实现/未测。
2. slave 模型 1 深 early-DW 暂存槽 + 孤儿 DW 观测脉冲（D7 R6）未在 `tests/ch_cpu_tb.h` / 示例 TB 实现。
3. 半笔写 + 复位用例、多次未排空中途复位 tag 回绕上界用例缺失。
4. `valid` 不组合依赖 `ready` 缺 IR 拓扑/静态判据用例。

## 失败项与路由建议

无 `fail` 项。以上 4 项建议在后续批次（或 `STRICT_AC_GATE=yes` 前）补齐测试/实现。

## 遗留清扫复核

- 新增范围内无 TODO/FIXME/注释掉的代码/被 skip 测试/临时调试日志/未替换 mock。
- `include/ch-cpu/AGENTS.md` 显式结论：R8b 不纳入 ch-cpu（理由 + 替代覆盖）。
- 既有基线债（非本 change 引入，未顺手修）：`verify_address_map_single_truth.sh`、`verify_chlib_naming_honesty.sh` 在 `main` 同样红。

## 复现命令

```bash
/tmp/opencode/test_ch_cpu                       # 21 cases / 295 assertions
/tmp/opencode/tb_ch_riscv_mini                  # RESULT: checks=16 fails=0
bash scripts/verify_ch_cpu_no_cpu_dep.sh --self-test
bash scripts/verify_examples_ch_cpu_emit.sh --self-test
bash scripts/verify_interconnect_field_contracts.sh
bash scripts/verify_interconnect_protocol_isolation.sh
BUILD_DIR=/tmp/opencode/wt-build bash scripts/verify_test_counts.sh
```

## 后续清扫（2026-12-20 · archive 后复查）

已清理：
- 死字段 `IdExPayload.rs1_idx` / `rs2_idx`（10 bit 无效载荷）· 死 lambda `next_simple`（CSR）·
  死端口 `ChCpuPc.pc_plus4` · 重复注释。
- `-Wparentheses` 警告清零（decoder / stages 混合 `!`/`|`/比较）；`handler_pc` 未用参数移除。
- 新增判据：`ChCpuHazard` 纯 stall 单测（RAW / load-use / CSR RAW / x0）· store 错误不 trap
  且照常退休（TB 写错误注入）· 仲裁逐拍不冲突（I 优先）+ 同腿 R 顺序 · Core 无裸露标量 `a_*`
  端口静态判据。
- `verify_ch_cpu_no_cpu_dep.sh` 增 C3：`include/ch-cpu/**` 禁止 `using namespace` + self-test 投毒。
- 清掉主仓 `build/` 里 pre-rewrite 旧对象依赖（重建 `tb_ch_riscv_mini` 后 `.d` 闭包干净）。

未闭合（已登记 `include/ch-cpu/AGENTS.md` § 已知缺口）：early-DW 暂存槽/孤儿 DW、`len!=0`/
`last!=1` 闭集拒收、半笔写+复位用例、`valid∉ready` 静态判据、R7 单拍 R 仲裁、独立
`ChCpuException` 组件、`ChCpuRegfile` 无 `rst_n`、`Core.opcode_err` 首期恒 0。
