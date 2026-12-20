# Tasks — ch-cpu-isa-independent-core-2026-12

> 前置：`docs/adr/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md` 已 **Accepted**
> （2026-12-20 用户签批；oracle 两轮 + critic 一轮通过）。Task 0 已闭合，批 1 可启动。
> 行为/兼容判据的唯一真相 = ADR-097 §5 V1–V6 与本 change `proposal.md` A1–A6。
> 本 change 不改行为、不改 ADR-096 正文、不改保护面、不新增 ctest target/锚点。

## Tasks

- [x] ### Task 0 (前置): ADR-097 复核/审稿与签批
  - [x] oracle 首轮审稿 REJECT（B1–B5 + S1–S4 / N1–N3）→ 已修订 → oracle 增量复核 **APPROVE**（B1–B5 全部闭合，S1–S4 / N1–N3 已吸收）
  - [x] critic 第 1 轮审稿 **APPROVE_WITH_CONDITIONS**（`mergeable: yes`、`scope_exceeded: false`、无 BLOCKER；2 SHOULD_FIX + 1 NIT 已修入 design/proposal/tasks/spec，按规则不需第 2 轮复审）
  - [x] 用户签批：ADR-097 Status **Accepted**（2026-12-20）；审稿报告已落 `.rddf/reviews/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md`
  - [x] 本 change 获准进入实施
  - [x] 批 1 动手前**留存拍数基线**：当前 HEAD 的 `test_ch_cpu`、官方 8 片 `cycles`/`retired`
    （`test_ch_cpu_official_g1..g8 -s` 的 `INFO` 输出）、`tb_ch_riscv_mini` 的 `RESULT: checks=N`
    ⇒ 已落 `.rddf/reviews/ch-cpu-isa-independent-core-2026-12-baseline.md`

- [x] ### Task 1 (批 1): core 基础设施 + 前移最小契约 + 通用 PC/Regfile/Fetch/Data 模板（行为零变化）
  - [x] 新建 `include/ch-cpu/core/stream_ports.h`（`StreamInPorts`/`StreamOutPorts` + `wire_stream`）
  - [x] 新建 `include/ch-cpu/core/payload_codec.h`（`ch_cpu_zero`/`ch_cpu_pack`/`ch_cpu_unpack`，签名不变）
  - [x] 新建 `include/ch-cpu/core/channel_profile.h`（A/DW/R fields + payload 别名 + `ChCpuMasterPorts`/`ChCpuSlavePorts` + `ChCpuChannelProfile` 静态通道常量 `kOpGet/kOpPutFull/kOpPutPartial` + 宽度守卫；**不定义**全局 `kChCpuOp*`）与 `core/channel_adapter.h`（`ChCpuAdapter`）
  - [x] **前移** `core/isa_contract.h`（traits/payload 契约结构体/`IfIdPayloadT<Isa>`/编译期检查）与 `riscv/rv32i_isa.h` 的 traits、`riscv/rv32i_payloads.h`（RV32I 4 个 payload 字段序/总宽不变）、`make_if_id`
  - [x] 泛化 `core/pc_reg.h`（`ChPcRegT<Isa>`）、`core/regfile.h`（`ChRegfileT<Isa>`）、`core/fetch_unit.h`（`ChFetchUnitT<Isa,AW,IDW,DW,SW>`）、`core/data_unit.h`（`ChDataUnitT<Isa,AW,IDW,DW,SW>`）；默认实例名保持旧值（`"ch_cpu_pc"`/`"ch_cpu_regfile"` 等）
  - [x] 旧根头（`ch_cpu_ports.h`/`ch_cpu_adapter.h`/`ch_cpu_pack.h`/`ch_cpu_pc.h`/`ch_cpu_regfile.h`/`ch_fetch_unit.h`/`ch_data_unit.h`/`ch_cpu_mem_map.h`）改为纯转发 + 旧别名/旧常量 re-export；**全局 `kChCpuOp*` 唯一定义点 = `ch_cpu_mem_map.h`**（`= ChCpuChannelProfile::kOp*`），其余转发头 include 它、不得各自定义；保留 4 个诊断 token（`ch_cpu_sw_pow2_violation` / `ch_cpu_dw_width_violation` / `ch_cpu_idw_violation` / `ch_cpu_core_sw4_violation`），`static_assert` 文案不含 `RV32I` 字样
  - [x] 验证（批 1 基线）：`scripts/verify_ch_cpu_no_cpu_dep.sh`（主路径 + `--self-test`）、`verify_header_self_contained.sh`、构建（预算 token）、`test_ch_cpu`、编译负例 ×4 + 正例、`tb_ch_riscv_mini`，并与留存拍数基线一致

- [x] ### Task 2 (批 2): ISA 全量 hook + RV32I 适配器 + 通用 stage/Core + 兼容门面（行为零变化）
  - [x] 新建/补全 `riscv/rv32i_isa.h`（`Rv32iIsa` 全部 hook：decode/dec_src/dec_sys_read/dec_key/make_idex/dest_*/key_*/execute/mem_req/mem_capture/mem_rsp_update/wb_decode）；`mem_rsp_update(cur,rdata,err,is_load)` 的 `is_load` 来自寄存的 `MemReq.is_load`
  - [x] 新建 `riscv/rv32i_mem_map.h`（RV32I 地址/CSR/复位/原因码常量）；旧 `ch_cpu_mem_map.h` re-export 全部旧常量 + 全局 `kChCpuOp*`
  - [x] 新建 `riscv/rv32i_decoder.h`（`rv32i_decode` 共享 helper + 兼容 `ChCpuDecoder`）、`riscv/rv32i_alu.h`（`kAlu*` + ALU helper + 兼容 `ChCpuAlu`）、`riscv/rv32i_csr.h`（兼容 `ChCpuCsr` + `Rv32iSystemState`）、`riscv/rv32i_exception.h`（`Rv32iExceptionUnit`，按 `design.md` §2.4 逐拍方程：`busy` 纯寄存器、`trap_redirect` 0 拍组合、`trap_target=trap_vec`、`tr_we/tr_waddr/tr_wdata` 合成）
  - [x] 新建 `core/hazard_unit.h`（`ChHazardT<Isa>`：寄存器 RAW + 依赖键 RAW，MEM 侧 `mem_pending` 与 `mem_key_valid` 双 valid 分开）、`core/stages.h`（5 个通用 stage 模板，WB 写使能与 `commit` 由 `consume & !is_trap` 门控）、`core/pipeline_core.h`（`ChCpuCoreT<Isa,AW,IDW,DW,SW>`，内部接入 `Isa::SystemState` / `ExceptionUnit`，hazard 按 `design.md` §2.5 接线）
  - [x] 新建 `riscv/rv32i_compat.h`：旧 `ChCpu*` 别名（`ChCpuPc`/`ChCpuRegfile`/`ChIfStage`/`ChFetchUnit`/`ChDataUnit`/`ChCpuCore`）与旧端口门面（`ChIdStage`/`ChExStage`/`ChMemStage`/`ChWbStage`/`ChCpuHazard`；`ChCpuHazard` 的 `mem_csr`→`mem_key_valid`、`mem_pending`→`mem_pending`）；旧根头改为纯转发
  - [x] 确认无非预期层次/行为依赖：EX ALU 子组件（若改用共享 helper）、`ChWbStage` 门面 `tr_mepc_val`/`tr_mcause_val` 非写拍值（CSR 仅 `we=1` 消费）；必要时补门面映射而非改行为
  - [x] 验证：`scripts/verify_ch_cpu_no_cpu_dep.sh`（主路径 + `--self-test`）、`verify_header_self_contained.sh`、`verify_rst_n_wiring.sh`、`verify_input_port_required_registry.sh`、`verify_port_naming.sh`；`./build/tests/test_ch_cpu`；编译负例 ×4 + 正例；`./build/examples/ch-riscv-mini/tb_ch_riscv_mini`；官方 riscv-tests 8 片（按预算，逐镜像 `cycles`/`retired` 与基线相等）

- [ ] ### Task 3 (批 3): 文档 / 登记 / 护栏 / 收口
  - [x] 更新 `include/ch-cpu/AGENTS.md`：`core/`/`riscv/` 结构表、职责、兼容契约（旧路径转发/门面/常量/诊断 token）；**订正 `ChCpuPc` 职责表述**（分支/JAL/JALR 目标解析在 `ChExStage`，`ChCpuPc` 仅 mux+步进）；关闭/改写「`ChCpuException` 未独立成组件」已知缺口（对应 `Rv32iExceptionUnit` ↔ ADR-096 D3 `ChCpuException`）
  - [x] 落 `scripts/verify_ch_cpu_no_cpu_dep.sh` 的 **C4**（`core/` 无 RV32I 专有标识/全局常量定义）及 `--self-test` 正反例投毒（`Isa::kPcReset`/`kCauseW`/`trap_cause` 不误报；`kCsrMepc`/`Rv32iIsa`/`ChCpuDecoder` 必红）
  - [x] 更新 `include/AGENTS.md` 目录树说明（若需）；**人工**把 `.rddf/checks/address-map-sites.tsv` 的 definition 行改指 `include/ch-cpu/riscv/rv32i_mem_map.h`（旧转发头仍在会使该护栏假绿）
  - [x] 更新 `.rddf/checks/input-port-required-registry.md`：保留 10 个旧名 + 新增 `ChPcRegT`/`ChFetchUnitT`/`ChDataUnitT`/5 个 `Ch*StageT`/`ChCpuCoreT`/`Rv32iSystemState`/`Rv32iExceptionUnit`；扩展 `scripts/lib/input_port_registry.py` 的别名识别覆盖 **R1/R2/R3 三处**（`header_of`/`port_owners` + `instantiation_names`/`instantiates` 按仓内 `using Old = NewT<...>;` 索引解析）并补 `check`/`selftest-exemption`/`verify_input_port_required_registry.sh --self-test` 正反例投毒
  - [x] 更新 ADR-097 审稿指针（审稿完成后落 `.rddf/reviews/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md`）；**不修改 ADR-096 正文**
  - [ ] 归档后**手工**写入/同步 `ch-cpu-isa-contract` 的 `## Purpose`；跑非 strict `openspec validate --specs` + `verify_openspec_purpose.sh`
  - [x] 跑全套护栏：`scripts/verify_ch_cpu_no_cpu_dep.sh`（主路径 + `--self-test`）、`verify_examples_ch_cpu_emit.sh`、`verify_header_self_contained.sh`、`verify_no_duplicate_rv32i_headers.sh`、`verify_rst_n_wiring.sh`、`verify_input_port_required_registry.sh`（主路径 + `--self-test`）、`verify_port_naming.sh`、`verify_test_counts.sh`、`verify_docs_links.sh`、`verify_openspec_delta.sh`、`verify_interconnect_field_contracts.sh`、`verify_interconnect_protocol_isolation.sh` 全绿；`verify_address_map_single_truth.sh` 为**既有** examples 侧遗留（`kDma`/`kUart`/`kMmio*` 陈旧/未登记，本 change 未触及那些文件）⇒ 记录于验收报告「既有遗留」，不修
  - [x] 保护面零 diff 复核：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`src/**`、`include/{chlib,core,bundle,utils}/**`、`examples/riscv-mini/tests/riscv-tests/**`；ADR-096 零 diff（`git diff --name-only HEAD -- ...` 为空）
  - [x] 无测试计数锚点漂移（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY*` / `EXAMPLES_TEST_SOURCES`；`verify_test_counts.sh` 已绿）；最终全量回归与验收报告（A1–A6 / V1–V6）落 `.rddf/reviews/`（全量 `ctest -LE perf` 360/360 passed），进入归档（待 verifier 角色验收）

## 验证命令（批 1/2/3 共用；按仓规并发预算）

```bash
# 构建（并发按预算 token，不写死 -j；重构建 nice -n 10）
nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"
```

```bash
# 既有行为判据（无需修改用例）
./build/tests/test_ch_cpu
./build/examples/ch-riscv-mini/tb_ch_riscv_mini
# 官方 riscv-tests 8 片（按预算）；-s 输出 INFO 的 cycles/retired 用于基线比对
./build/tests/test_ch_cpu_official_g1 -s
```

```bash
# 输入端口登记表判据（别名扩展后先单跑；按实施批 3）
python3 scripts/lib/input_port_registry.py check
python3 scripts/lib/input_port_registry.py selftest-exemption
bash scripts/verify_input_port_required_registry.sh --self-test
```

```bash
# 护栏（主路径 + 自检）
bash scripts/verify_ch_cpu_no_cpu_dep.sh
bash scripts/verify_ch_cpu_no_cpu_dep.sh --self-test
bash scripts/verify_header_self_contained.sh
bash scripts/verify_no_duplicate_rv32i_headers.sh
bash scripts/verify_rst_n_wiring.sh
bash scripts/verify_input_port_required_registry.sh
bash scripts/verify_port_naming.sh
bash scripts/verify_examples_ch_cpu_emit.sh
bash scripts/verify_test_counts.sh
bash scripts/verify_docs_links.sh
bash scripts/verify_openspec_delta.sh
bash scripts/verify_address_map_single_truth.sh
bash scripts/verify_interconnect_field_contracts.sh
bash scripts/verify_interconnect_protocol_isolation.sh
```
