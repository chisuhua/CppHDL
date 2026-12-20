# ch-cpu-isa-independent-core-2026-12

<!-- touched-components: -->
**ac_sharing**: full
**source_improvement**: ch-cpu-isa-independent-core-2026-12
**siblings**: []
**decision_authority**: ADR-097（**Accepted** · 2026-12-20 用户签批；oracle 两轮 + critic 一轮通过）
**decision_ref**: `docs/adr/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md`

## Why

- 用户 2026-12-20 裁决：把 `include/ch-cpu` 整理成「**指令集无关可复用微架构**」——
  `core/`（ISA 无关通用微架构）+ `riscv/`（RV32I 适配器）；保持现有 `ChCpu*` 公开头与 API 兼容；
  仅实现 RV32I 适配器（不新增第二 ISA）。
- 现状是 `include/ch-cpu/**` 单层 14 个根头文件混放 ISA 语义与微架构结构：payload 字段是 RV32I 解码输出；
  ID/EX/MEM/WB stage 内嵌 `ChCpuDecoder`/`ChCpuAlu`/RV32I 分支与 load/store 语义/trap cause 11·3·2/CSR；
  `ChCpuRegfile` 的 x0 硬零、`ChCpuPc` 的 `+4`/复位值、`ChFetchUnit`/`ChDataUnit` 的 `SW==4`/`DW==32`/mask
  与 `ch_cpu_mem_map.h` 混装的地址/CSR/通道 opcode 常量，均把微架构层与 RV32I 绑死。
  （注：分支/JAL/JALR 目标解析现状在 `ChExStage`，`ChCpuPc` 仅做优先级 mux 与步进；旧 `AGENTS.md`
  误记在 `ChCpuPc` 下的表述将在批 3 订正。）
- 只搬文件（Option A）得不到「ISA 无关」：需要显式 ISA 契约（traits + payload + 组合 hook +
  有状态组件 `SystemState`/`ExceptionUnit` + 通用依赖键），通用微架构才能换 `Isa` 复用。
- 这是新增架构契约（公开模板类型/端口契约/兼容门面），不是纯执行重构 ⇒ 先落 ADR-097 草案 +
  本 change 的 proposal/design/tasks，经 oracle → critic 审查与用户签批后再实施（ADR-096 正文不动）。
- oracle 首轮审查已识别并闭合的要点：core 无 RV32I 判据的自指矛盾（区分「`Isa` 契约标识符」与
  「RV32I 专有符号/全局常量定义」）、hazard 双 valid（GPR pending vs 依赖键有效）、
  WB/ExceptionUnit/MEM 响应逐拍方程、批 1 需前移 traits/payload/`make_if_id`、
  `input-port-required-registry.md` 与 `input_port_registry.py` 别名处置。

## What Changes

**In Scope**（分批、行为零变化、兼容优先；每批结束可独立全量构建 + 跑绿既有回归）：

- **批 1 — 抽 core 基础设施 + 前移最小契约**：`include/ch-cpu/core/` 下抽出
  `stream_ports.h`（`StreamInPorts`/`StreamOutPorts` + `wire_stream`）、`payload_codec.h`
  （`ch_cpu_zero`/`ch_cpu_pack`/`ch_cpu_unpack`）、`channel_profile.h`
  （A/DW/R fields + payload 别名 + `ChCpuMasterPorts`/`ChCpuSlavePorts` + `ChCpuChannelProfile`
  静态通道常量 `kOpGet/kOpPutFull/kOpPutPartial` + 宽度守卫）、`channel_adapter.h`（`ChCpuAdapter`）；
  **前移** `core/isa_contract.h`（traits/payload 契约结构体/`IfIdPayloadT<Isa>`/编译期检查）与
  `riscv/rv32i_isa.h` 的 traits、`riscv/rv32i_payloads.h`、`make_if_id`；
  泛化 `ChPcRegT<Isa>` / `ChRegfileT<Isa>` / `ChFetchUnitT<Isa,AW,IDW,DW,SW>` /
  `ChDataUnitT<Isa,AW,IDW,DW,SW>`；旧根头改为转发 + 旧别名/旧常量 re-export（全局 `kChCpuOp*` 由旧根头 re-export）。
- **批 2 — ISA 全量 hook + 通用 stage/Core + RV32I 适配器/门面**：补全 `riscv/rv32i_isa.h` 其余 hook；
  `riscv/rv32i_decoder.h`（共享 `rv32i_decode` helper + 兼容 `ChCpuDecoder`）；
  `riscv/rv32i_alu.h`（`kAlu*` + 共享 ALU helper + 兼容 `ChCpuAlu`）；
  `riscv/rv32i_csr.h`（兼容 `ChCpuCsr` + `Rv32iSystemState`）；
  `riscv/rv32i_exception.h`（`Rv32iExceptionUnit`，从 WB 抽出的 trap 写序列，逐拍方程见 `design.md` §2.4）；
  `riscv/rv32i_mem_map.h`（RV32I 地址/CSR/复位/原因码常量）；
  `riscv/rv32i_compat.h`（旧 `ChCpu*` 别名/门面）。
  `core/hazard_unit.h`（`ChHazardT<Isa>`：寄存器 RAW + 依赖键 RAW，MEM 侧 `mem_pending` 与
  `mem_key_valid` 双 valid 分开）、`core/stages.h`（`ChIfStageT`/`ChIdStageT`/`ChExStageT`/
  `ChMemStageT`/`ChWbStageT`）、`core/pipeline_core.h`（`ChCpuCoreT<Isa,AW,IDW,DW,SW>`，内部接入
  `Isa::SystemState` / `ExceptionUnit`，逐拍方程见 `design.md` §2.4/§2.5）；旧阶段/组件名与端口面由
  RV32I 门面保持兼容。
- **批 3 — 文档/登记/护栏**：`include/ch-cpu/AGENTS.md` 结构表 + 兼容契约 + 订正 `ChCpuPc` 职责表述 +
  关闭/改写「`ChCpuException` 未独立成组件」已知缺口（对应 `Rv32iExceptionUnit` ↔ ADR-096 D3 `ChCpuException`）；
  `include/AGENTS.md` 目录说明；`.rddf/checks/address-map-sites.tsv` 人工改指
  `include/ch-cpu/riscv/rv32i_mem_map.h`；`.rddf/checks/input-port-required-registry.md` 保留 10 个旧名 +
  新增 `ChPcRegT`/`ChFetchUnitT`/`ChDataUnitT`/5 个 `Ch*StageT`/`ChCpuCoreT`/`Rv32iSystemState`/`Rv32iExceptionUnit`，
  `scripts/lib/input_port_registry.py` 增加 `using Old = NewT<...>;` 别名识别 + `--self-test`；
  按仓规跑既有测试/编译负例/示例/护栏并留验证记录；归档后手工同步新 capability 的 `## Purpose`。
- **spec delta**：新增 capability `ch-cpu-isa-contract`（经本 change 的 ADDED delta 产生，
  归档时合并入主 spec；`## Purpose` 归档后手工同步）。

**Out of Scope**（本 change 不做）：

- 不落地第二个 ISA、不以「第二 ISA 真跑通」作为验收；只验证 `core/**` 无 RV32I 依赖 + `Rv32iIsa`
  实现完整契约 + 行为/兼容不变。
- 不改 `include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`src/**`、
  `include/{chlib,core,bundle,utils}/**`（保护面零 diff）、`examples/riscv-mini/tests/riscv-tests/**`（只读复用）。
- 不改 ADR-096 正文（不修改已签批决策）；不新增功能（不引入 forwarding/cache/分支预测/中断等
  ADR-096 D5 延后项）；不改既有拍数/时序契约；不新增 ctest target / 测试计数锚点。
- 不顺手清理 `include/cpu/**` 或旧产品线。

## Capabilities

- **新增**：`ch-cpu-isa-contract` —— ch-cpu 的 ISA 无关微架构内核 / RV32I 适配器分层契约、
  兼容面契约与验证判据（见 `design.md` 与 `specs/ch-cpu-isa-contract/spec.md`）。
- 既有 capability：`rv32i-canonical-home` 的 ch-cpu 权威/零依赖条款保持不变（新目录仍在
  `include/ch-cpu/**` 之下，零 `include/cpu` 依赖）；`rv32i-privilege` 等行为契约不变。

## Impact

- **改动面**：`include/ch-cpu/**`（新 `core/`、`riscv/` 子目录；旧 14 个根头文件改转发）+
  `docs/adr/ADR-097-*.md`（Draft）+ 本 change 文档 + 收口时的文档/登记行
  （`include/ch-cpu/AGENTS.md`、`include/AGENTS.md`、`.rddf/checks/address-map-sites.tsv`、
  `.rddf/checks/input-port-required-registry.md`、`scripts/lib/input_port_registry.py`）。
- **消费侧零改动**：`tests/test_ch_cpu*.cpp`、`tests/ch_cpu_tb.h`、`tests/compile_fail/ch_cpu_*.cpp`、
  `examples/ch-riscv-mini/**` 的 include 路径与调用面保持不变（经旧根头转发/别名或门面）。
- **零新增行为/零锚点漂移**：`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` /
  `EXAMPLES_TEST_SOURCES` 不变；既有回归命令全部应保持绿；官方 40 镜像 `cycles`/`retired`
  重构前后逐值相等。
- **风险**：兼容门面多一层（须防门面复制判据，V2 给结构证据）；hook 签名是新稳定面（契约检查 + design 文档约束）；
  抽 `Rv32iExceptionUnit`/EX ALU helper 时需确认无护栏/测试依赖旧子层次名；`busy` 纯寄存器、`trap_redirect`
  0 拍组合、写口 `consume` 门控是防组合环与防误退休的硬方程；`ChWbStage` 门面非写拍 `tr_*_val` 与旧实现可能不同
  （仅在 `we=1` 被 CSR 消费，行为等价）；类改模板别名会改变 `typeid(*this).name()` 回落值（`src/component.cpp`），
  若未来开 ch-cpu 层次化 RTL 模块名可能变（当前无层次化验收）；若 careless 增加宽 payload 解包会回退性能
  （Core 仍走窄口 hazard 元数据）；`input_port_registry.py` 别名识别需 `--self-test` 保证无假绿/假红。

## 用户可见变更

- 新增公开头 `include/ch-cpu/core/**`（ISA 无关通用微架构模板：`ChPcRegT`/`ChRegfileT`/
  `ChFetchUnitT`/`ChDataUnitT`/`ChHazardT`/5 个 `Ch*StageT`/`ChCpuCoreT` 与通道契约）
  与 `include/ch-cpu/riscv/**`（RV32I 适配器：`Rv32iIsa`/payload/decoder/ALU/CSR/exception/mem-map/兼容门面）。
- 无破坏性变更：旧 14 个 `include/ch-cpu/*.h` 路径、旧类名/默认实例名/端口面/旧常量
  （`kChCpuOp*`/`kAlu*`/`kCsr*`/`kPcReset`/`kCause*` 等）与既有行为保持可用；`tests/**`、
  `examples/ch-riscv-mini/**` 零改动即可编译运行。
- 无行为/时序/计数变化：官方 40 镜像 `cycles`/`retired` 与重构前逐值相等，ctest target 与测试计数锚点不变。

## Review record

- **oracle 第 1 轮**：REJECT（BLOCKER B1–B5 + 建议 S1–S4 / N1–N3）→ 已按建议全部修订 → **oracle 增量复核：APPROVE**（B1–B5 全部闭合，S1–S4 / N1–N3 已吸收）。
- **critic 第 1 轮**：**APPROVE_WITH_CONDITIONS**（`mergeable: yes`、`scope_exceeded: false`、无 BLOCKER；2 SHOULD_FIX + 1 NIT 已修入 design/proposal/tasks/spec：input-port 别名识别扩到 R1/R2/R3、`in_trap_wr_mcause.next` 方程统一 `!rst_n` 形式、全局 `kChCpuOp*` 唯一定义点钉在 `ch_cpu_mem_map.h`；按规则无 BLOCKER 无需复审）。
- **2026-12-20 用户签批**：ADR-097 `Draft` → **Accepted**；审稿报告已誊写至 `.rddf/reviews/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md`。

## Acceptance

> **单一真相 = ADR-097 §5 的 V1–V6**；以下 A1–A6 与 V1–V6 一一对应，两者不一致时以 ADR-097 为准并回修本稿。
> **实施前置**：ADR-097 已 **Accepted**（2026-12-20 用户签批）；批 1 启动前按 Task 0 留存当前 HEAD 拍数基线。

- [ ] **A1 目录与依赖边界**（V1）：`include/ch-cpu/core/**` 与 `include/ch-cpu/riscv/**` 分层存在；
  `core/**` 剥注释（及字符串）后无 `#include "ch-cpu/riscv/**"`；按「允许 / 禁止」清单机判：
  **禁止** RV32I 专有标识/全局常量定义（`Rv32i*`/`rv32i_*`、`ChCpuDecoder`/`ChCpuAlu`/`ChCpuCsr`、`kAlu*`、
  `kCsr*`、`kCauseIllegal`/`kCauseBreakpoint`/`kCauseEcallM`、`kMtvecReset*`、`kToHostAddr`、`kMstatusReset`、
  全局常量定义的 `kPcReset`/`kChCpuOp*`），**允许** `Isa::kPcReset`/`Isa::kCauseW`/`trap_cause`/
  `ChCpuChannelProfile::kOp*`；判据带正反例（正例不误报 / 负例必红）；`core/**` 的 `static_assert` 文案不含
  `RV32I` 字样且 4 个 token 保留；全局 `kChCpuOp*` 唯一定义点 = `include/ch-cpu/ch_cpu_mem_map.h`（其余转发头 include 它）；
  `riscv/**` 含 RV32I 适配器与兼容门面（文件名 `rv32i_*.h` 定稿）；
  旧 14 个根头文件仅转发且可单独 include；`core/**` 零 `include/cpu` 依赖；
  `scripts/verify_ch_cpu_no_cpu_dep.sh`（主路径 + `--self-test`；含 **C4** 机判 `core/` 无 RV32I 专有标识/全局常量定义，正反例投毒自检）绿；
  保护面（`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`src/**`、
  `include/{chlib,core,bundle,utils}/**`、`examples/riscv-mini/tests/riscv-tests/**`）零 diff；
  **ADR-096 正文零 diff**。
- [ ] **A2 ISA 契约完备**（V2）：`core/isa_contract.h` 定义 traits/payload/hook/有状态组件契约与编译期检查
  （结构体模板化 `template <typename Isa>`）；`Rv32iIsa` 实现全部 traits 与 hook；`ChCpuCoreT<Rv32iIsa>`
  可实例化（缺 hook/签名不符编译失败）；核心层 stage 端口不含 `csr_*`/`tr_mepc_*`/`tr_mcause_*` 字段
  （改用 `sys_*` 与通用依赖键）；通用 hazard 双 valid 语义（`mem_pending` 仅门控 GPR RAW、
  `mem_key_valid` 门控依赖键 RAW；ID/EX 用 valid 门控）与 `design.md` §2.3/§2.5 一致；逐拍方程按
  `design.md` §2.4/§2.5（`busy` 纯寄存器无组合环、`trap_redirect` 0 拍组合、`consume` 门控
  `rf_we/sys_we/commit`、`mem_rsp_update` 带寄存的 `is_load`）；单源结构证据：`Rv32iSystemState` 内嵌
  `ChCpuCsr` 仅做口适配、`ChCpuDecoder::describe()` 与 `Rv32iIsa::decode` 同调 `rv32i_decode`、
  `ChCpuAlu` 与 `execute` 同调 ALU helper、`ChWbStage` 门面仅端口直连 + `tr_waddr == kCsrMepc/kCsrMcause`
  译码；`SystemState`/`ExceptionUnit` 端口与 `design.md` §2.4 一致且 `Rv32iSystemState`/`Rv32iExceptionUnit`
  已落地并接入 `ChCpuCoreT`。
- [ ] **A3 兼容面**（V3）：旧 include 路径（14 个 `ch-cpu/*.h` 根头文件）、旧类名、默认实例名
  （`"ch_cpu_core"`/`"ch_cpu_pc"` 等）、旧端口名/方向/位宽、旧符号（`kChCpuOp*`/`kAlu*`/`kCsr*`/`kPcReset`/
  `kMtvecReset*`/`kToHostAddr`/`kMstatusReset`/`kCause*`/`ChCpu{Addr,Data,Rsp}Fields`/`kChCpuDstWidth`/
  `ch_cpu_size_log2`/`ChCpu*Guard`/`ChCpuDecoderInst`/`ChCpuAluInst`/`chcpu_opcode_supported`/4 个 payload
  类型及字段序/总宽）可用；`ChCpuDecoder`/`ChCpuAlu`/`ChCpuRegfile`/`ChCpuCsr`/`ChCpuPc`/`ChCpuHazard`/
  `ChIfStage`/`ChIdStage`/`ChExStage`/`ChMemStage`/`ChWbStage`/`ChFetchUnit`/`ChDataUnit`/`ChCpuCore` 行为不变；
  编译负例 TU ×4（`SW` 非 2 幂 / `DW != 8*SW` / `IDW < 1` / 前端 `SW != 4`）固定诊断 token + 正例对照绿；
  `tests/test_ch_cpu.cpp` 无需修改即可编译通过。
- [ ] **A4 行为不变**（V4）：全量构建绿 + `./build/tests/test_ch_cpu` 24 TEST_CASE 全绿；
  官方 riscv-tests 40 个（8 片二进制）全过，且重构前记录的 40 镜像 `cycles`/`retired` 基线
  （`test_ch_cpu_official_g1..g8` 的 `INFO` 输出 / `-s`）与重构后逐值相等，对照
  `.rddf/checks/runtime-budget-registry.tsv` 无回退；`./build/examples/ch-riscv-mini/tb_ch_riscv_mini`
  输出 `RESULT: checks=N fails=0`（N > 0，与重构前一致）；编译负例/正例绿；无新增 ctest target /
  测试锚点不变；无额外寄存器/拍数变化。
- [ ] **A5 ISA 无关性验证（不含第二 ISA 落地）**（V5）：`core/**` 自包含编译
  （`scripts/verify_header_self_contained.sh` 绿）；`core/**` 无 RV32I 专有标识/全局常量定义
  （A1 的精确判据 + 正反例，机判载体 = `verify_ch_cpu_no_cpu_dep.sh` C4 自检投毒）；`Rv32iIsa` 是本 change 唯一 `Isa` 实例（不新增第二 ISA 实现；
  Out of Scope 明示）；换 `Isa` 仅需提供契约要求的 traits/hook/两组件，不改 `core/**`
  （`isa_contract.h` 检查 + `design.md` §2 契约文档）；微架构族前提（顺序单发射 5 级 / EX 同拍解析无延迟槽 /
  同拍 GPR 写透 / 单拍 D 腿 `DW==kXlen`·`SW==kDataBytes` / 单 `trap_vec` 无中断）已登记。
- [ ] **A6 文档 / 登记 / 护栏**（V6）：`include/ch-cpu/AGENTS.md` 更新 STRUCTURE/职责表 + 兼容契约 +
  指向 `core/`/`riscv/` 分层；订正 `ChCpuPc` 职责表述（分支/JAL/JALR 目标解析在 `ChExStage`）；
  关闭/改写「`ChCpuException` 未独立成组件」已知缺口（对应 `Rv32iExceptionUnit` ↔ ADR-096 D3 `ChCpuException`，
  不改 ADR-096 正文）；`include/AGENTS.md` 目录说明同步；`.rddf/checks/address-map-sites.tsv` 人工改指
  `include/ch-cpu/riscv/rv32i_mem_map.h`（该护栏只查文件存在，旧转发头仍在会假绿）；
  `.rddf/checks/input-port-required-registry.md` 同步（保留 10 个旧名 + 新增新 `*T`/`Rv32iSystemState`/
  `Rv32iExceptionUnit`），`scripts/lib/input_port_registry.py` 别名识别覆盖 R1/R2/R3（`header_of`/`port_owners` +
  `instantiation_names`/`instantiates`）+ `check`/`self-test` 全绿；
  归档后手工写/同步 `ch-cpu-isa-contract` 的 `## Purpose` 并跑非 strict `openspec validate --specs` +
  `verify_openspec_purpose.sh`；`verify_ch_cpu_no_cpu_dep.sh` / `verify_examples_ch_cpu_emit.sh` /
  `verify_header_self_contained.sh` / `verify_no_duplicate_rv32i_headers.sh` / `verify_rst_n_wiring.sh` /
  `verify_input_port_required_registry.sh` / `verify_port_naming.sh` / `verify_test_counts.sh` /
  `verify_docs_links.sh` / `verify_openspec_delta.sh` / `verify_address_map_single_truth.sh` /
  `verify_interconnect_field_contracts.sh` / `verify_interconnect_protocol_isolation.sh` 全绿
  （改动护栏跑其 `--self-test`）；无测试计数锚点漂移；构建并发按预算 token + `nice -n 10`；
  批 1 动手前留存当前 HEAD 拍数基线（`test_ch_cpu`、官方 8 片 `cycles`/`retired`、
  `tb_ch_riscv_mini` 的 `RESULT: checks=N`）。
