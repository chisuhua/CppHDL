# Capability: ch-cpu-isa-contract

## Purpose

规定 ch-cpu 微架构的 ISA 无关内核与 ISA 适配器分层契约：`include/ch-cpu/core/`
为通用微架构模板与通道契约层，`include/ch-cpu/riscv/` 为 RV32I 适配器层，
旧 `include/ch-cpu/` 根头仅作兼容转发。契约以 `Isa` 模板参数的编译期 traits、
不透明 payload、组合逻辑 hook、有状态 `SystemState`/`ExceptionUnit` 组件契约，
以及「寄存器 RAW + 通用依赖键 RAW」的 hazard 抽象界定 ISA 边界；分层的存在理由
是让通用微架构可换 ISA 复用，同时保持既有 `ChCpu*` 公开头、端口、常量与行为兼容。

## ADDED Requirements

### Requirement: ch-cpu 目录 MUST 分为 ISA 无关内核与 RV32I 适配器两层

`include/ch-cpu/core/` MUST 只包含 ISA 无关的通用微架构与通道契约；剥除注释（及字符串
字面量）后 MUST NOT 出现 RV32I 专有标识或全局常量定义，MUST NOT `#include`
`include/ch-cpu/riscv/**`。`include/ch-cpu/riscv/` MUST 承载 RV32I 适配器（traits/hook
实现、payload、decoder、ALU、CSR、exception、mem-map 常量、兼容门面）。旧
`include/ch-cpu/` 根头 MUST 仅作转发与旧常量再导出。所有公开头 MUST 保持统一
`ch::ch_cpu` 命名空间、头内禁 `using namespace`，且 MUST 零 `#include` / 零链接依赖
`include/cpu/**`。

#### Scenario: ISA 内核 MUST 不含 RV32I 专有符号与全局常量定义

- **WHEN** 剥除注释（及字符串字面量）后扫描 `include/ch-cpu/core/**` 头文件
- **THEN** MUST NOT 命中 RV32I 专有标识/全局常量定义：`Rv32i*`/`rv32i_*`、`ChCpuDecoder`、
  `ChCpuAlu`、`ChCpuCsr`、`kAlu*`、`kCsr*`、`kCauseIllegal`、`kCauseBreakpoint`、`kCauseEcallM`、
  `kMtvecReset*`、`kToHostAddr`、`kMstatusReset`，以及全局常量定义形式的 `kPcReset` 与 `kChCpuOp*`
- **AND** 允许并 MUST NOT 误报 `Isa` 契约成员与通用字段（`Isa::kPcReset`、`Isa::kCauseW`、
  `trap_cause`）及通道 profile 静态成员（`ChCpuChannelProfile::kOp*`）
- **AND** 判据 MUST 带正反例（正例不误报 / 负例必红），其机判载体 MUST 含独立自检投毒
  （`verify_ch_cpu_no_cpu_dep` 的 C4）；`core/**` 的 `static_assert` 文案 MUST NOT 含 `RV32I` 字样
  （固定诊断 token 保留）；全局 `kChCpuOp*` 唯一定义点 MUST 在旧根头内且其余转发头仅 include 它

#### Scenario: 依赖方向 MUST 单向且保持零 include/cpu 依赖

- **WHEN** 检查 `include/ch-cpu/core/**` 与 `include/ch-cpu/riscv/**` 的 include 闭包
- **THEN** `core/**` MUST NOT 依赖 `riscv/**`（`riscv/**` 可依赖 `core/**`）
- **AND** 两者 MUST NOT 命中 `include/cpu/**`，`verify_ch_cpu_no_cpu_dep` 护栏（含自检）MUST 绿
- **AND** `include/cpu/**` 等保护面 MUST 零 diff

### Requirement: ISA 契约 MUST 由 traits、组合 hook 与有状态组件三部分组成

`core/isa_contract.h` MUST 定义 ISA 契约与编译期检查：编译期 traits（`kXlen`、`kRegIdxW`、
`kNumRegs`、`kHasZeroReg`、`kZeroRegIdx`、`kInstrW`、`kPcW`、`kPcStep`、`kPcReset`、`kDataBytes`、
`kSysAddrW`、`kSysDataW`、`kHazardKeyW`、`kCauseW`；后四者 MUST >= 1）；不透明 ISA payload 类型
（`IdExPayload`、`ExMemPayload`、`MemWbPayload`）；组合 hook（`decode`、`dec_src`、
`dec_sys_read`、`dec_key`、`make_idex`、`dest_*`、`key_*`、`execute`、`mem_req`、`mem_capture`、
`mem_rsp_update`、`wb_decode`、`make_if_id`）；有状态组件 `Isa::SystemState`（读口、
普通写口、trap 写口、`commit`、`trap_target`）与 `Isa::ExceptionUnit`（`trap_start`/`trap_pc`/
`trap_cause`/`trap_vec`/`busy`/trap 写口/`trap_redirect`/`trap_target`）。通用 hazard MUST 只用
寄存器 RAW 与通用依赖键 RAW 表达依赖（RV32I 以依赖键表达 CSR RAW），且 MEM 侧 MUST 分开
`mem_pending`（仅门控 GPR RAW）与 `mem_key_valid`（仅门控依赖键 RAW）；核心层端口 MUST NOT
出现 `csr_*`、`tr_mepc_*`、`tr_mcause_*` 字段。

#### Scenario: RV32I 适配器 MUST 实现全部契约

- **WHEN** 实例化 `ChCpuCoreT<Rv32iIsa>`
- **THEN** 缺少 traits、hook 或组件契约的 `Isa` MUST 在编译期失败
- **AND** `Rv32iIsa` MUST 实现全部 traits 与 hook，且 `Rv32iSystemState`、`Rv32iExceptionUnit`
  MUST 满足约定的端口契约

#### Scenario: WB/ExceptionUnit/MEM 响应的逐拍方程 MUST 被钉死

- **WHEN** 实现或验证 `ChWbStageT`、`Isa::ExceptionUnit` 与 `ChMemStageT`
- **THEN** `ExceptionUnit.busy` MUST 为纯寄存器输出（禁止组合依赖 `trap_start`），
  `trap_redirect` MUST 为 0 拍组合的 `trap_start`，`trap_target` MUST 等于 `trap_vec`，
  trap 写口 MUST 按 `tr_we = trap_start | in_trap_wr_mcause`、`tr_waddr = trap_start ? kCsrMepc : kCsrMcause`、
  `tr_wdata = trap_start ? trap_pc : trap_cause_r` 合成
- **AND** WB stage MUST 以 `in.ready = !busy & !is_freeze`、`consume = in.valid & in.ready` 门控
  `rf_we`、`sys_we`、`commit`（`wb_decode` 本身不看 `valid/ready`）
- **AND** `mem_rsp_update` MUST 接收随请求寄存的 `is_load`（`MemReq.is_load`），不得依赖
  `MemWbPayload` 增加字段或改变位宽

### Requirement: 通用微架构 MUST 模板化且 RV32I 门面 MUST 保持兼容

通用微架构组件 MUST 以 `Isa` 模板参数实例化（`ChFetchUnitT`、`ChDataUnitT`、`ChPcRegT`、
`ChRegfileT`、`ChHazardT`、`ChIfStageT`、`ChIdStageT`、`ChExStageT`、`ChMemStageT`、`ChWbStageT`、
`ChCpuCoreT`）。旧 `include/ch-cpu/` 头文件路径、旧类名、默认实例名、旧端口名/方向/位宽、旧符号
（`kChCpuOp*`、`kAlu*`、`kCsr*`、`kPcReset`、`kMtvecResetBase`、`kMtvecResetValue`、`kToHostAddr`、
`kMstatusReset`、`kCause*`、`ChCpuAddrFields`/`ChCpuDataFields`/`ChCpuRspFields`、`kChCpuDstWidth`、
`ch_cpu_size_log2`、`ChCpu*Guard`、`ChCpuDecoderInst`、`ChCpuAluInst`、`chcpu_opcode_supported`、
4 个 payload 类型及字段序/总宽）与既有行为 MUST 保持可用。模板参数编译期诊断 token
（`ch_cpu_sw_pow2_violation`、`ch_cpu_dw_width_violation`、`ch_cpu_idw_violation`、
`ch_cpu_core_sw4_violation`）MUST 保持不变；RV32I 兼容组件与适配器 hook MUST 共用同一份
解码/ALU/CSR 实现，门面 MUST NOT 复制判据。

#### Scenario: 旧 include 路径与端口面 MUST 保持兼容

- **WHEN** 用旧路径 include 旧头文件并实例化旧组件
- **THEN** include 路径、类名、默认实例名、端口名/方向/位宽 MUST 与重构前一致
- **AND** 既有测试源文件 MUST 无需修改即可编译通过

#### Scenario: 门面 MUST 委托同一份实现

- **WHEN** 检查 `ChCpuDecoder`、`ChCpuAlu`、`ChCpuCsr` 与 `Rv32iIsa` hook 的实现
- **THEN** 它们 MUST 共用同一 helper/组件实现，MUST NOT 存在两份口径的判据
- **AND** 编译负例测试 MUST 继续命中固定诊断 token，正例对照 MUST 通过

### Requirement: 重构 MUST 保持行为不变且仅落地 RV32I 适配器

本重构 MUST 不改变任何既有架构行为、时间拍数或测试计数锚点；既有单元测试、官方 riscv-tests
分片、最小示例与编译负例 MUST 全绿。本 change MUST 只落地 RV32I 适配器，MUST NOT 新增第二
ISA 实现，MUST NOT 新增功能（forwarding/cache/分支预测/中断等），MUST NOT 修改 ADR-096 正文与
保护面（`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`src/**`、
`include/{chlib,core,bundle,utils}/**`）。`core/` 固化的微架构族前提（顺序单发射 5 级、EX 同拍解析
无延迟槽、GPR 同拍写透、单拍 D 腿、单 `trap_vec` 无中断）MUST 显式登记。

#### Scenario: 行为与兼容回归 MUST 全绿

- **WHEN** 执行构建、`tests/test_ch_cpu`、官方 riscv-tests 分片与示例
- **THEN** 测试与示例 MUST 全绿且示例输出 `RESULT: checks=N fails=0`（N > 0）
- **AND** 官方 40 镜像的 `cycles`/`retired` MUST 与重构前基线逐值相等
- **AND** 既有 ctest target 与测试计数锚点 MUST 不变

#### Scenario: 范围边界与登记 MUST 可核对

- **WHEN** 对保护路径与 ADR-096 计算 diff，并核对登记/护栏
- **THEN** diff MUST 为空
- **AND** `include/ch-cpu/riscv/` 中 MUST 只有 RV32I 适配器，无第二 ISA 实现
- **AND** `.rddf/checks/address-map-sites.tsv` MUST 人工改指 `include/ch-cpu/riscv/rv32i_mem_map.h`；
  `.rddf/checks/input-port-required-registry.md` MUST 保留旧组件名并新增新组件名，
  `input_port_registry.py` 别名识别 MUST 覆盖 R1/R2/R3 三处并跑 `check`/`selftest-exemption` 与
  `verify_input_port_required_registry --self-test`；归档后新 capability
  的 `## Purpose` MUST 手工同步并跑 `verify_openspec_purpose.sh`
