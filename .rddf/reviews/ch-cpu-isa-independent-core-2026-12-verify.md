# 验收报告 — ch-cpu-isa-independent-core-2026-12

- 日期：2026-12-20
- 验收人：build/general 会话（角色内建 verifier 环节；本 change 无 subagent 审查者依赖）
- 判据来源（优先级序）：
  1. 用户 2026-12-20 裁决（`include/ch-cpu` 分层重构 · 行为零变化 · 兼容优先 · 仅 RV32I 适配器）
  2. `openspec/changes/ch-cpu-isa-independent-core-2026-12/proposal.md` §Acceptance A1–A6
  3. `docs/adr/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md` §5 V1–V6（**单一真相**）
  4. 本 change 自身承诺（`design.md` / `tasks.md`）
- 基线：`.rddf/reviews/ch-cpu-isa-independent-core-2026-12-baseline.md`（HEAD `ddf2aea1`）
- 已用轮次：第 1 轮

## 逐条判定

### A1 目录与依赖边界（V1）— PASS

| 判据 | 证据 |
|---|---|
| `core/` 12 个头 / `riscv/` 8 个头分层存在 | `ls include/ch-cpu/core include/ch-cpu/riscv`（12 + 8 个 `.h`） |
| `core/**` 不 include `ch-cpu/riscv/**`、不 include `include/cpu/**` | `grep -rn 'ch-cpu/riscv\|include/cpu' include/ch-cpu/core` → 无命中；`verify_ch_cpu_no_cpu_dep.sh` C4 绿 |
| `core/**` 无 RV32I 专有标识/全局常量定义（含正反例） | `bash scripts/verify_ch_cpu_no_cpu_dep.sh` PASS；`--self-test` PASS（正例 `Isa::kPcReset`/`kCauseW`/`trap_cause`/`ChCpuChannelProfile::kOp*` 不误报；负例 `Rv32iIsa`/`ChCpuDecoder`/`kCsrMepc`/全局 `kPcReset`/`kChCpuOp*`/include riscv 必红） |
| `core/**` 的 `static_assert` 文案不含 `RV32I` | `grep -rn RV32I include/ch-cpu/core` → 无命中 |
| 4 个诊断 token 保留 | `ch_cpu_sw_pow2_violation` / `ch_cpu_dw_width_violation` / `ch_cpu_idw_violation` / `ch_cpu_core_sw4_violation` 命中于 `core/channel_profile.h`、`core/channel_adapter.h`、`core/data_unit.h`、`core/fetch_unit.h` |
| 全局 `kChCpuOp*` 唯一定义点 = `ch_cpu_mem_map.h` | `grep -rn 'constexpr.*kChCpuOp' include/ch-cpu` → 仅 `include/ch-cpu/ch_cpu_mem_map.h`（3 个常量 = kOpGet/kOpPutFull/kOpPutPartial） |
| 旧 14 个根头仅转发且可单独 include | `wc -l include/ch-cpu/*.h` → 3–16 行；`verify_header_self_contained.sh` PASS（256 头中 242 可单独编译，14 分片头按设计豁免） |
| 保护面零 diff + ADR-096 零 diff | `git diff --name-only HEAD -- include/cpu include/axi4 include/interconnect src include/chlib include/core include/bundle include/utils examples/riscv-mini/tests/riscv-tests docs/adr/ADR-096-ch-cpu-stream-native-packet-channel.md` → 空 |

### A2 ISA 契约完备（V2）— PASS

| 判据 | 证据 |
|---|---|
| `core/isa_contract.h` 定义 traits/payload/hook/有状态组件契约 + 编译期检查 | 文件存在（`Isa` traits：`kXlen`/`kRegIdxW`/`kNumRegs`/`kHasZeroReg`/`kZeroRegIdx`/`kInstrW`/`kPcW`/`kPcStep`/`kPcReset`/`kDataBytes`/`kSysAddrW`/`kSysDataW`/`kHazardKeyW`/`kCauseW`）；`IfIdPayloadT<Isa>` 与契约结构体在 `ch::ch_cpu` |
| `Rv32iIsa` 实现全部 hook | `riscv/rv32i_isa.h`：`decode`/`dec_src`/`dec_sys_read`/`dec_key`/`make_idex`/`dest_*`/`key_*`/`execute`/`mem_req`/`mem_capture`/`mem_rsp_update`/`wb_decode`/`make_if_id` 均在（`grep` 定位） |
| `ChCpuCoreT<Rv32iIsa>` 可实例化；缺 hook 编译失败 | 正例 TU `tests/compile_fail/ch_cpu_positive_control_compile_ok` PASS（ctest 368） |
| 核心层 stage 端口无 `csr_*`/`tr_mepc_*`/`tr_mcause_*` | `grep -rn 'csr_addr\|csr_we\|csr_wdata\|tr_mepc\|tr_mcause' include/ch-cpu/core` → 无命中（通用口为 `sys_*`） |
| hazard 双 valid 分离 | `core/hazard_unit.h:42` `mem_pending`（GPR RAW）/ `:45` `mem_key_valid`（依赖键 RAW），注释与 `design.md` §2.3/§2.5 一致 |
| 逐拍方程（`busy` 纯寄存器 / `trap_redirect` 0 拍组合 / `consume` 门控 / 寄存的 `is_load`） | `riscv/rv32i_exception.h` + `core/stages.h` + `riscv/rv32i_isa.h::mem_rsp_update(cur,rdata,err,is_load)`；行为判据见 A4（1130 断言 + 官方 40 镜像） |
| 单源结构证据 | `ChCpuDecoder::describe()` 与 `Rv32iIsa::decode` 同调 `rv32i_decode`（`rv32i_decoder.h:52/302`、`rv32i_isa.h:84`）；`ChCpuAlu` 与 `execute` 同调 `rv32i_alu_comb`（`rv32i_alu.h:43`、`rv32i_isa.h:154`）；`Rv32iSystemState` 内嵌 `ch_module<ChCpuCsr>` 仅口适配（`rv32i_csr.h:104/125`）；`ChWbStage` 门面端口直连 + `tr_waddr == kCsrMepc/kCsrMcause` 译码（`rv32i_compat.h:198+`） |
| `SystemState`/`ExceptionUnit` 接入 `ChCpuCoreT` | `core/pipeline_core.h` 装配（`Isa::SystemState` / `Isa::ExceptionUnit`） |

### A3 兼容面（V3）— PASS

| 判据 | 证据 |
|---|---|
| 旧 include 路径可用 | 14 个根头转发；`verify_header_self_contained.sh` 单独编译通过 |
| 旧类名/默认实例名/端口面/旧符号 | `riscv/rv32i_compat.h:37-43` 别名（`ChFetchUnit`/`ChDataUnit`/`ChCpuPc`/`ChCpuRegfile`/`ChIfStage`/`ChCpuCore`）+ `:52-248` 门面（`ChIdStage`/`ChExStage`/`ChMemStage`/`ChWbStage`/`ChCpuHazard`）；`ch_cpu_mem_map.h` re-export 旧常量 |
| 编译负例 ×4 + 正例 | ctest 364–368 全 PASS（`test_ch_cpu_adapter_sw_non_pow2_compile_fail` / `..._dw_mismatch_...` / `..._idw_zero_...` / `test_ch_cpu_frontend_sw_not4_compile_fail` / `test_ch_cpu_positive_control_compile_ok`） |
| `tests/test_ch_cpu.cpp` 零修改编译通过 | `git status` 未列 `tests/**`；`test_ch_cpu` 全绿 |

### A4 行为不变（V4）— PASS

| 判据 | 证据 |
|---|---|
| 全量构建绿 | `nice -n 10 cmake --build build -j"$(build-budget.sh)"` → 见下方「全量回归」 |
| `test_ch_cpu` 24 用例 | `All tests passed (1130 assertions in 24 test cases)` — 与基线逐值一致 |
| 官方 riscv-tests 40 镜像 | 8 片二进制全 rc=0；41 条 `cycles`/`retired` 记录与基线**逐值相等（diffs=0）**（`.rddf/reviews/...-baseline.md` §重构后比对） |
| `tb_ch_riscv_mini` | `RESULT: checks=16 fails=0` — 与基线一致 |
| 无新增 ctest target / 锚点漂移 | `verify_test_counts.sh` PASS（lib=355 / riscv-mini=3 / riscv-full=13 / verilator_e2e / parity / examples 源文件计数均一致） |

### A5 ISA 无关性验证（V5）— PASS

- `core/**` 自包含：`verify_header_self_contained.sh` PASS。
- `core/**` 无 RV32I 专有标识：A1 的 C4 机判 + 自检投毒（正反例）PASS。
- 唯一 `Isa` 实例 = `Rv32iIsa`：`grep -rn 'struct .*Isa\|class .*Isa' include/ch-cpu` 仅 `Rv32iIsa`（无第二 ISA 实现；Out of Scope 明示）。
- 微架构族前提（顺序单发射 5 级 / EX 同拍解析 / 同拍 GPR 写透 / 单拍 D 腿 / 单 `trap_vec`）已登记于 `design.md` 与 spec 的 Requirement 4。

### A6 文档 / 登记 / 护栏（V6）— PASS（归档后 Purpose 项单列）

| 判据 | 证据 |
|---|---|
| `include/ch-cpu/AGENTS.md` 结构表 + 兼容契约 + 分层指向 | `git diff include/ch-cpu/AGENTS.md`（`core/`/`riscv/` 两表 + 根转发头表 + 兼容契约段） |
| `ChCpuPc` 职责订正 | 结构表：`ChPcRegT<Isa>` = PC / next-PC mux（优先级 trap > branch > seq > hold），分支/JAL/JALR 目标解析在 EX |
| `ChCpuException` 缺口关闭 | 已知限制段改为「已闭合（ADR-097）：`Rv32iExceptionUnit` 承载」 |
| `include/AGENTS.md` 目录说明 | 1 行更新（`core/` ISA 无关 + `riscv/` 适配 + 根转发头） |
| `address-map-sites.tsv` 改指新定义点 | definition 行 = `include/ch-cpu/riscv/rv32i_mem_map.h` |
| 登记表 10 旧名 + 11 新名 | `.rddf/checks/input-port-required-registry.md`（45 条登记） |
| 别名识别 R1/R2/R3 + 自检 | `python3 scripts/lib/input_port_registry.py check` 45 条全绿；`selftest-exemption` 10/10 PASS；`verify_input_port_required_registry.sh --self-test` PASS（5 投毒 + 豁免/别名口径） |
| 护栏清单 | `verify_ch_cpu_no_cpu_dep`（主 + self-test）、`verify_examples_ch_cpu_emit`、`verify_header_self_contained`、`verify_no_duplicate_rv32i_headers`、`verify_rst_n_wiring`、`verify_input_port_required_registry`（主 + self-test）、`verify_port_naming`、`verify_test_counts`、`verify_docs_links`、`verify_openspec_delta`、`verify_interconnect_field_contracts`、`verify_interconnect_protocol_isolation` 全绿；`verify_address_map_single_truth` 见「既有遗留」 |
| 归档后 `## Purpose` | 已归档 `2026-12-21-ch-cpu-isa-independent-core-2026-12`；`openspec/specs/ch-cpu-isa-contract/spec.md` 的 `## Purpose` 由 delta 合并（非占位符）；`openspec validate --specs` 62 passed / 0 failed；`verify_openspec_purpose.sh` PASS（占位符 0 ⟷ 登记表一致） |

## 全量回归

- 全量构建：`nice -n 10 cmake --build build -j"$(build-budget.sh)"` → 0 errors（全部 target rebuilt / 100%）。
- `./build/tests/test_ch_cpu`：`All tests passed (1130 assertions in 24 test cases)`。
- `./build/examples/ch-riscv-mini/tb_ch_riscv_mini`：`RESULT: checks=16 fails=0`。
- 官方 riscv-tests 8 片（`./build/tests/test_ch_cpu_official_g1..g8 -s`）：全部 rc=0，
  断言计数 g1–g6/g8 = 10 assertions / 5 cases、g7 = 12 / 6（与基线一致）；
  逐镜像 `cycles`/`retired` 比对见 `.rddf/reviews/ch-cpu-isa-independent-core-2026-12-baseline.md`
  「重构后比对」（41 条记录 diffs=0）。
- 全量 `ctest --test-dir build --output-on-failure -LE perf -j2`（nice -n 10，预算并发）：
  **360/360 passed，0 failed**；`Total Test time (real) = 3518.75 sec`；
  label 汇总 base=6900.91 / chlib=1.17 / spinalhdl-ported=23.56 / verilator_e2e=2022.71 sec*proc。
- 提交：`46be41dd`（refactor(ch-cpu): ISA-independent core/ + RV32I riscv/ adapter with compat facades (ADR-097)）。

## 遗留清扫

| 项 | 结果 |
|---|---|
| TODO / FIXME / XXX / HACK | `grep -rn` `include/ch-cpu/core` + `include/ch-cpu/riscv` → 无 |
| 临时调试日志 / `printf` / `std::cout` / `std::cerr` | 无 |
| 注释掉的代码 | 无（命中的 3 处为设计说明注释） |
| 被 skip / disabled 的测试 | `tests/test_ch_cpu*.cpp` / `tests/ch_cpu_tb.h` / `examples/ch-riscv-mini` 零改动、无 skip |
| 未替换的 mock / 临时 fallback | 无（本 change 不引入 mock） |
| 半截实现 | 无：`core/` 12 + `riscv/` 8 个头均被引用（`verify_header_self_contained` 逐头编译、`test_ch_cpu` 实例化链覆盖） |

## 既有遗留（非本 change 引入，记录不修）

- `scripts/verify_address_map_single_truth.sh` FAIL（14 项）：全部落在 `examples/riscv-full-soc/**`、
  `examples/stream-full-soc/**`、`examples/stream-full-core/**`、`examples/stream-riscv-mini/**` 的
  `kDma.base`/`kDma.size`/`kUart.base`/`kMmio*` 陈旧或未登记行；本 change 未改这些文件
  （`git diff --name-only HEAD -- examples/...` 为空），且 ch-cpu 侧条目未被点名。
- `scripts/verify_public_api_visibility.sh` FAIL（2 项 R1）：归档 change
  `2026-12-19-interconnect-real-protocol-adapters-and-examples` 与 `2026-12-20-ch-cpu-stream-native-2026-12`
  缺 `## 用户可见变更` 段。两者在 HEAD 上即缺该段（`grep -L` 命中），本 change 未改其文件；
  本 change 自身已在 `proposal.md` 补 `## 用户可见变更`，归档后不会新增违例。

## 路由建议

- A1–A6 全部满足（Purpose 项随归档执行）⇒ 无 `implementation_gap` / `proposal_drift`；
  可进入归档。
