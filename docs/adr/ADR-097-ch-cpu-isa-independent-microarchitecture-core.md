# ADR-097 —— ch-cpu ISA 无关微架构内核与 RV32I 适配器契约

- **Status**: **Accepted**（2026-12-20 用户签批）
- **Date**: 2026-12-20
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-096（ch-cpu stream-native 独立权威与 PacketChannel 契约）· ADR-091 D3.1（Bundle 物理表示）· ADR-042 D5（顶层端口平铺）· ADR-093 D2（字段契约）· ADR-094 D3（编译负例范式）
- **关联 change**: `openspec/changes/archive/2026-12-21-ch-cpu-isa-independent-core-2026-12/`（**已归档**）
- **AC 映射**: V1→A1 · V2→A2 · V3→A3 · V4→A4 · V5→A5 · V6→A6
- **审稿指针**: `.rddf/reviews/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md`（oracle 两轮 + critic 一轮 + 收口记录）
- **与既有 ADR 关系**: 不修改 ADR-096 正文；在其 D1（`include/ch-cpu/**` 独立第二条权威）与 D7 R2（namespace `ch::ch_cpu`）之下，细化目录分层与 ISA 接口边界。不改 `include/cpu/**` 旧产品线，不改 ADR-092/093/094/095；`include/ch-cpu/**` 的零 `include/cpu` 依赖、全链路 `ch_stream`、canonical PacketChannel 总线面、首期能力边界均沿用 ADR-096。
- **用户裁决记录（2026-12-20）**：选择「指令集无关可复用微架构」（Option B）；先出设计契约再实施；保持现有 `ChCpu*` 公开头与 API 兼容；ISA 接口化 + 仅 RV32I 适配器（不新增第二 ISA）。

---

## 1. 背景与问题

- `include/ch-cpu/**`（ADR-096，Accepted）当前是单层目录的 RV32I stream-native 微架构：14 个根头文件（`ch_cpu_*.h` ×12 + `ch_fetch_unit.h` + `ch_data_unit.h`）混放 ISA 语义（RV32I decoder / CSR / mem-map / trap cause）与微架构结构（stream stage 骨架、fetch/data FSM、PC、regfile、hazard、顶层装配）。
- 微架构层对 ISA 的耦合已经散落在多处：`ch_cpu_payloads.h` 的 payload 字段就是 RV32I 解码输出；ID/EX/MEM/WB stage 内嵌 `ChCpuDecoder` / `ChCpuAlu` / RV32I 分支与 load/store 语义 / trap cause 11·3·2 / CSR 读写；`ChCpuRegfile` 的 x0 硬零、`ChCpuPc` 的 `+4` 与复位值、`ChFetchUnit`/`ChDataUnit` 的 `SW==4`/`DW==32` 与 mask 常量均是 ISA 形状；`ch_cpu_mem_map.h` 还把地址映射、CSR 常量与通道 profile opcode 混装在一起。
  - 注：分支/JAL/JALR 目标解析现状在 `ChExStage`（`execute` hook），`ChCpuPc` 仅做优先级 mux 与步进；`include/ch-cpu/AGENTS.md` 里把目标解析记在 `ChCpuPc` 下的旧表述在批 3 一并订正（不改代码行为）。
- 用户裁决（2026-12-20）：希望把 `include/ch-cpu` 整理成「**指令集无关可复用微架构**」；先出设计契约再实施；现有 `ChCpu*` 公开头与 API 保持兼容；仅实现 RV32I 适配器（不新增第二 ISA 验证）。
- 既有 `include/cpu` 的 `pipeline/` + `riscv/` 目录拆分的经验是：目录分层可行，但 `pipeline/` 仍全是 RV32I 形状；若只搬文件，得不到「ISA 无关」的性质。需要先把 ISA 接口契约显式化，通用层才能不依赖 RV32I。
- 首轮 oracle 审查要求：区分「`Isa` 契约标识符」与「RV32I 专有符号/常量定义」的机判口径；钉死 hazard 双 valid、WB/ExceptionUnit/MEM 响应逐拍方程、批 1 依赖顺序、输入端口登记表处置；并补全微架构族前提、兼容符号清单、可复核证据与归档后 Purpose 同步（均已吸收，详见 §2–§5）。

## 2. 决策

### 2.1 **D1** —— 目录分层：`core/`（ISA 无关）与 `riscv/`（RV32I 适配器），旧根头仅转发

- `include/ch-cpu/core/` = **ISA 无关通用微架构**（模板 + 通用组件/通道契约）：
  - `stream_ports.h`（`StreamInPorts`/`StreamOutPorts` + `wire_stream`）
  - `payload_codec.h`（`ch_cpu_zero`/`ch_cpu_pack`/`ch_cpu_unpack`）
  - `channel_profile.h`（`ChCpuAddr/Data/RspFields` + payload 别名 + `ChCpuMasterPorts`/`ChCpuSlavePorts` + 宽度守卫 + `ChCpuChannelProfile` 静态通道常量 `kOpGet/kOpPutFull/kOpPutPartial`）
  - `channel_adapter.h`（`ChCpuAdapter`）
  - `isa_contract.h`（契约说明 + 编译期检查）
  - `fetch_unit.h` / `data_unit.h` / `pc_reg.h` / `regfile.h` / `hazard_unit.h`
  - `stages.h`（IF/ID/EX/MEM/WB 通用 stage 模板）与 `pipeline_core.h`
- `include/ch-cpu/riscv/` = **RV32I 适配器**（文件名定稿为 `rv32i_*.h`，不与旧线同名冲突——C1 护栏只扫 `include/cpu/**` 与 examples）：
  - `rv32i_isa.h`（`Rv32iIsa` traits + 全部 hook 实现；完整签名见 change `design.md` §2）
  - `rv32i_payloads.h`（RV32I `IfId/IdEx/ExMem/MemWbPayload` 定义；字段序与总宽不变）
  - `rv32i_mem_map.h`（RV32I 地址/CSR/复位/异常原因码常量）
  - `rv32i_decoder.h`（共享 `rv32i_decode` helper + 兼容 `ChCpuDecoder` 组件）
  - `rv32i_alu.h`（`kAlu*` + 组合 helper + 兼容 `ChCpuAlu` 组件）
  - `rv32i_csr.h`（兼容 `ChCpuCsr` 组件 + `Rv32iSystemState` 通用口适配组件）
  - `rv32i_exception.h`（`Rv32iExceptionUnit`：从原 WB 抽出的 trap 写序列状态机）
  - `rv32i_compat.h`（旧 `ChCpu*` 别名/门面，见 D3）
- 旧路径 `include/ch-cpu/*.h`（14 个根头文件）**保留为纯转发头**（只 `#include` 新位置并 re-export 旧常量/别名），保证既有 `#include` 路径与独立 include 能力不变。
- **依赖方向**：`core/**` MUST NOT `#include "ch-cpu/riscv/**"`；`riscv/**` 可 include `core/**`；`core/**` 仍零 `#include` / 零链接依赖 `include/cpu/**`（ADR-096 D1 不变）。
- **「`core/` 无 RV32I」判据（可机判、消除自指）**：剥注释（及字符串字面量）后扫描 `include/ch-cpu/core/**`：
  - **允许**：`Isa` 契约成员（`Isa::kPcReset`、`Isa::kCauseW`、`trap_cause` 等参数化 traits/字段）、通道 profile struct 成员（`ChCpuChannelProfile::kOp*`）、通用符号。
  - **禁止**：RV32I 专有标识/全局常量定义 —— `Rv32i*`/`rv32i_*` 标识、`ChCpuDecoder`/`ChCpuAlu`/`ChCpuCsr`、`kAlu*`、`kCsr*`、`kCauseIllegal`/`kCauseBreakpoint`/`kCauseEcallM`、`kMtvecReset*`、`kToHostAddr`、`kMstatusReset`，以及**全局常量定义**形式的 `kPcReset` / `kChCpuOp*`。
  - 因此：`core/**` 的 `static_assert` 文案不含 `RV32I` 字样（只保留固定 token，如 `ch_cpu_core_sw4_violation`）；`core/channel_profile.h` 只定义 `ChCpuChannelProfile::kOp*` 静态成员，**不定义**全局 `kChCpuOp*`；旧全局名 `kChCpuOp*` 的**唯一定义点 = 旧根头 `include/ch-cpu/ch_cpu_mem_map.h`**（`inline constexpr ... = ChCpuChannelProfile::kOp*`，其余转发头 include 它），`kPcReset` 等 RV32I 常量定义在 `riscv/rv32i_mem_map.h` 并由旧根头 re-export。
  - 判据须带正反例：正例（`Isa::kPcReset`/`kCauseW`/`trap_cause` 不误报）与负例（`kCsrMepc`/`Rv32iIsa`/`ChCpuDecoder` 混入必红）；机判载体 = `scripts/verify_ch_cpu_no_cpu_dep.sh` 新增 C4（含 `--self-test` 正反例投毒）。
- RV32I 地址/CSR/原因码常量归 `riscv/rv32i_mem_map.h`；`address-map-sites.tsv` 中 definition 行**人工**改指 `include/ch-cpu/riscv/rv32i_mem_map.h`（否则旧转发头仍在 ⇒ 该护栏会假绿）。
- 公开 namespace 保持统一的 `ch::ch_cpu`（ADR-096 D7 R2），不新增公开嵌套 namespace；头文件内禁 `using namespace`。

### 2.2 **D2** —— ISA 接口契约：traits + payload + 组合 hook + 两个有状态组件

`Isa` 模板参数由以下部分组成（完整表/签名落 change `design.md` §2，不在 ADR 重复）：

1. **编译期 traits**：`kXlen` / `kRegIdxW` / `kNumRegs` / `kHasZeroReg` / `kZeroRegIdx` / `kInstrW` / `kPcW` / `kPcStep` / `kPcReset` / `kDataBytes` / `kSysAddrW` / `kSysDataW` / `kHazardKeyW` / `kCauseW`。`kSysAddrW`/`kSysDataW`/`kCauseW`/`kHazardKeyW` MUST `>= 1`（`ch_uint<0>` 非法）；无 CSR / trap 的 ISA 提供 tie-off 的 null `SystemState` / `ExceptionUnit`（读 0、写忽略、`busy=0`、`trap_redirect=0`、`trap_target=0`）。
2. **payload 类型**：`IfIdPayloadT<Isa>` 由核心层定义（`pc`/`instr`）；`Isa::IdExPayload` / `Isa::ExMemPayload` / `Isa::MemWbPayload` 由 ISA 定义（`bundle_base`）；核心层把它们当作不透明载荷（只 `ch_cpu_pack`/`ch_cpu_unpack`），不读字段。
3. **组合逻辑 hook**（`Isa` 静态成员，纯建图）：解码侧 `decode` / `dec_src` / `dec_sys_read` / `dec_key` / `make_idex`；hazard 元数据 `dest_idex` / `key_idex` / `dest_exmem` / `key_exmem` / `dest_memwb` / `key_memwb`；执行/访存/写回 `execute` / `mem_req` / `mem_capture` / `mem_rsp_update` / `wb_decode`；取指 `make_if_id`。
4. **有状态组件契约**（端口名固定，核心层按契约接线）：
   - `Isa::SystemState`：`rst_n` · 读口 `raddr`/`rdata` · 普通写口 `we`/`waddr`/`wdata` · trap 写口 `tr_we`/`tr_waddr`/`tr_wdata` · `commit` · `trap_target`。
   - `Isa::ExceptionUnit`：`rst_n` · `trap_start` · `trap_pc` · `trap_cause` · `trap_vec` · `busy` · `tr_we`/`tr_waddr`/`tr_wdata` · `trap_redirect`/`trap_target`。
   - **逐拍方程钉死**（详 `design.md` §2.4/§2.5）：`busy` 是**纯寄存器**（`in_trap_wr_mcause`，禁止组合依赖 `trap_start`，避免 `in.ready` 组合环）；`trap_redirect = trap_start`（0 拍组合，同旧 WB 同拍 flush/redirect）；`trap_target = trap_vec`；`tr_we = trap_start | in_trap_wr_mcause`，`tr_waddr = trap_start ? kCsrMepc : kCsrMcause`，`tr_wdata = trap_start ? trap_pc : trap_cause_r`。WB stage 显式 `consume = in.valid & !busy & !is_freeze`，`rf_we/sys_we/commit` 均由 `consume & !is_trap` 门控（`wb_decode` 本身不看 `valid/ready`）；`mem_rsp_update(cur, rdata, err, is_load)` 的 `is_load` 来自随请求寄存的 `MemReq.is_load`（不改 `MemWbPayload` 字段/位宽）。
5. **通用 hazard 抽象**：核心层做「寄存器 RAW + 通用**依赖键** RAW（`DepKey{valid, key<kHazardKeyW>}`）」，但 **MEM 侧两个 valid 分开**：`mem_pending` 仅门控 GPR `rd` RAW（load 响应等待拍），`mem_key_valid` 仅门控依赖键 RAW（CSR 指令 `is_mem=0`、`phase` 恒 0 仍有效）；ID/EX 侧仍用 `id_valid`/`ex_valid` 门控。Core 接线：`mem_pending ← haz_token_pending`、`mem_key_valid ← haz_token_valid & haz_token_key_valid`；`ChCpuHazard` 门面把旧 `mem_csr` 接 `mem_key_valid`、旧 `mem_pending` 接 `mem_pending`。核心层端口不出现 `csr`/`tr_mepc`/`tr_mcause` 字段。
6. **单源纪律**：RV32I 的 `ChCpuDecoder` / `ChCpuAlu` / `ChCpuCsr` 兼容组件与 `Rv32iIsa` hook 共用同一份 helper（`rv32i_decode` / ALU helper / CSR 组件）；门面不得复制判据（`Rv32iSystemState` 内嵌 `ChCpuCsr` 仅做口适配；`ChWbStage` 门面仅端口直连 + `tr_waddr == kCsrMepc/kCsrMcause` 译码）。
7. **微架构族前提（显式登记，避免过度承诺 ISA 通用性）**：`core/` 固化顺序单发射 5 级流水、分支在 EX 同拍解析且无延迟槽、ID 组合读 GPR/系统状态 + WB 写且 GPR 同拍写透、D 腿单拍且 `DW == Isa::kXlen` / `SW == Isa::kDataBytes`、单 `trap_vec` 且无中断入口。换 ISA 复用是在该微架构族内的复用。

### 2.3 **D3** —— 通用微架构组件与 RV32I 兼容门面

- 通用模板：`ChFetchUnitT<Isa,AW,IDW,DW,SW>` · `ChDataUnitT<Isa,AW,IDW,DW,SW>` · `ChPcRegT<Isa>` · `ChRegfileT<Isa>` · `ChHazardT<Isa>` · `ChIfStageT<Isa>` / `ChIdStageT<Isa>` / `ChExStageT<Isa>` / `ChMemStageT<Isa,AW,DW,SW>` / `ChWbStageT<Isa>` · `ChCpuCoreT<Isa,AW=32,IDW=4,DW=32,SW=4>`。
- 通用端口的 ISA 扩展通过通用命名表达：ID/WB 的「系统状态读/写口」用 `sys_raddr`/`sys_rdata`/`sys_we`/`sys_waddr`/`sys_wdata`（RV32I = CSR 口）；hazard 元数据用 `*_key_valid`/`*_key`（RV32I = `is_csr`/`csr_addr`）；trap entry 写口用通用 `sys_tr_we`/`sys_tr_waddr`/`sys_tr_wdata`。核心层不出现 `csr_*` / `tr_mepc_*` / `tr_mcause_*` 字段。
- 兼容面（必须逐条保持）：
  - 旧 include 路径、类名、默认实例名（`"ch_cpu_core"`/`"ch_cpu_pc"` 等）、端口名/方向/位宽、行为不变；`ChIfStage`/`ChCpuPc`/`ChCpuRegfile`/`ChFetchUnit<...>`/`ChDataUnit<...>`/`ChCpuCore` 可用别名直接保持；`ChIdStage`/`ChExStage`/`ChMemStage`/`ChWbStage`/`ChCpuHazard` 用 RV32I 门面组件保持旧端口列表并映射到通用模板。
  - `ChWbStage` 门面的旧 `tr_mepc_we`/`tr_mepc_val`/`tr_mcause_we`/`tr_mcause_val` 由通用 trap 写口的 `tr_waddr` 分解（CSR 只在 `we=1` 拍消费 `val`，行为等价）。
  - 旧符号导出不变：`kChCpuOp*`（旧根头 re-export）、`kAlu*`（旧 `ch_cpu_decoder.h`/`ch_cpu_alu.h`）、`kCsr*`/`kPcReset`/`kMtvecResetBase`/`kMtvecResetValue`/`kToHostAddr`/`kMstatusReset`/`kCause*`（旧 `ch_cpu_mem_map.h`），以及 `ChCpu{Addr,Data,Rsp}Fields`、`kChCpuDstWidth`、`ch_cpu_size_log2`、`ChCpu*Guard`、`ChCpuDecoderInst`/`ChCpuAluInst`、`chcpu_opcode_supported`、4 个 payload 类型。
  - 模板参数编译期诊断 token 不变：`ch_cpu_sw_pow2_violation`、`ch_cpu_dw_width_violation`、`ch_cpu_idw_violation`、`ch_cpu_core_sw4_violation`；4 个编译负例 TU 与正例对照继续成立。
- 通用 `ChWbStageT` 内部实例化 `Isa::ExceptionUnit`；通用 `ChCpuCoreT` 内部实例化 `Isa::SystemState` 并按契约接线，外部端口面与旧 `ChCpuCore` 逐字一致。
- **层次化命名后果（登记）**：类改模板别名会改变 `typeid(*this).name()` 的回落值（`src/component.cpp`），若未来对 ch-cpu 开层次化 RTL，模块名可能变；当前无 ch-cpu 层次化验收，不阻断。

### 2.4 **D4** —— 迁移策略：分批、行为零变化、范围受控

- 实施分三批，**每批结束都能独立全量构建 + 跑绿既有回归**：
  - **批 1**：`core/stream_ports.h`、`core/payload_codec.h`、`core/channel_profile.h`、`core/channel_adapter.h`；**前移** `core/isa_contract.h`（traits/payload 契约结构体/`IfIdPayloadT<Isa>`）与 `riscv/rv32i_isa.h` 的 **traits / RV32I payload / `make_if_id`**；泛化 `ChPcRegT<Isa>` / `ChRegfileT<Isa>` / `ChFetchUnitT<Isa,...>` / `ChDataUnitT<Isa,...>`，旧名以别名保持（依赖批 1 已前移的 `Rv32iIsa` 定义）；旧根头转发。
  - **批 2**：补全 `Rv32iIsa` 其余 hook（执行/访存/写回/元数据）与 `riscv/rv32i_decoder.h` / `rv32i_alu.h` / `rv32i_csr.h` / `rv32i_exception.h` / `rv32i_mem_map.h`；新增 `core/hazard_unit.h`（双 valid）、`core/stages.h`、`core/pipeline_core.h`；`riscv/rv32i_compat.h` 门面；旧根头全改纯转发。
  - **批 3**：文档/登记/护栏/收口（含 `input-port-required-registry.md` 与 `scripts/lib/input_port_registry.py` 别名支持）。
- **行为零变化**：不改任何既有架构行为与时间拍数契约；不新增功能（不引入 forwarding/cache/预测/第二 ISA）；不新增 ctest target / 测试锚点计数（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES` 不变）；**拍数不变证据** = 重构前记录官方 40 镜像 `cycles`/`retired` 基线，重构后同口径逐值相等 + `runtime-budget-registry.tsv` 无回退。
- **保护面零改动**：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`src/**`、`include/{chlib,core,bundle,utils}/**`、`examples/riscv-mini/tests/riscv-tests/**` 零 diff；**ADR-096 正文零改动**。
- **输入端口登记表处置（方案 a · 兼容面最稳）**：扩展 `scripts/lib/input_port_registry.py` 的别名识别覆盖 **R1/R2/R3 三处**——`header_of`/`port_owners` 识别 `using Old = NewT<...>;`（旧名登记行落到新 `*T` 定义），且 `instantiation_names`/`instantiates` 按仓内 `using` 别名索引解析（旧名实例化视为实例化新模板，避免新增 `*T` 登记行在 R3 必红）（配 `--self-test` 正反例投毒）。登记表**同时保留** 10 个旧组件名（供 `verify_rst_n_wiring.sh` 匹配未改测试）并新增 `ChPcRegT`/`ChFetchUnitT`/`ChDataUnitT`/5 个 `Ch*StageT`/`ChCpuCoreT`/`Rv32iSystemState`/`Rv32iExceptionUnit`；PR 期留意 `verify_input_port_additions.sh` 对 `core/`/`riscv/` 新 `ch_in` 的列出项。
- **不变式沿用**：header-only 自包含；`ch_reg<Bundle>` 禁止（宽 payload 走 pack/unpack）；`valid` 不组合依赖 `ready`；flush/rst 语义（含 `out_valid_eff` 不得 `& !flush` 的组合环陷阱）不变；`ChCpuRegfile` 无 `rst_n` 的既有已知缺口不变；窄口 hazard 元数据路径不因包装增加宽 payload 解包。
- **构建纪律**：并发度按仓规（`build-budget.sh` token，不写死 `-j$(nproc)`），重构建给 `nice -n 10`。

### 2.5 **D5** —— 非承诺 / 边界

- 不落地第二 ISA，不以「第二 ISA 真跑通」作为本 ADR 验收；本 change 验证的是 `core/**` 无 RV32I 依赖 + `Rv32iIsa` 实现完整契约 + 行为/兼容不变。
- 不改变 ADR-096 已签批决策（独立权威、PacketChannel 总线面、stream 语义、首期能力边界 L1–L7、零 `include/cpu`）。
- 不为复用而新增功能/性能优化；不顺手清理 `include/cpu/**` 或旧产品线。

## 3. 选项对比表

| 决策点 | 选项 | 结论 | 理由 |
|---|---|---|---|
| 拆分目标 | A 只做目录移动（`pipeline/` + `riscv/` 风格） | ❌ 拒 | 移动后微架构目录仍全是 RV32I 形状，得不到「ISA 无关」，与用户目标不符 |
| 拆分目标 | B 接口化 + RV32I 适配器（本 ADR） | ✅ 采纳 | 显式化 ISA 契约 → `core/` 可模板复用；仅 RV32I 适配器控制范围；兼容门面保持旧 API |
| 拆分目标 | C 接口化 + 同步落地第二 ISA | ❌ 拒（延后） | 范围大增、需新 ISA 验证资产；用户明确只要 RV32I 适配器；留作后续独立 change |
| 拆分目标 | D 维持单目录现状 | ❌ 拒 | ISA 语义继续散落 stage/regfile/PC/fetch/data/mem_map，复用与演进边界不清 |
| 兼容方式 | A 破坏性改名 + 改 include 路径 | ❌ 拒 | 破坏既有 tests/examples/下游消费者，违反用户「保持兼容」选择 |
| 兼容方式 | B 旧路径转发头 + 类名/端口兼容门面 | ✅ 采纳 | 零消费侧改动；行为由既有测试直接回归；代价是薄门面层 |
| 兼容方式 | C 只保留符号导出、端口面可变 | ❌ 拒 | 现有 `test_ch_cpu.cpp` 直接驱动旧组件端口面；端口变即破坏兼容 |
| 治理载体 | A 不落 ADR/change，只改代码 | ❌ 拒 | 属于新架构契约而不是纯执行改动；无 ADR/change 会缺审查与归档凭据 |
| 治理载体 | B 新建 ADR-097 引用 ADR-096，不动 ADR-096 正文 | ✅ 采纳 | 保留 Accepted 决策历史出处；新决策独立可审；change 带 AC 与 spec delta |
| 治理载体 | C 直接改写 ADR-096 正文 | ❌ 拒 | 污染已签批/已归档决策记录；ADR-097 与本 ADR 无决策冲突 |
| ISA 契约载体 | A 把 CSR/trap/字段留在通用层，仅做重命名 | ❌ 拒 | 通用层仍含 RV32I 语义，换 ISA 必须改写微架构 |
| ISA 契约载体 | B traits + 组合 hook + `SystemState`/`ExceptionUnit` + 通用双 valid 依赖键 | ✅ 采纳 | 通用层只见通用概念；RV32I 细节收敛到适配器；核心层不读 ISA payload 字段；保留既有 pending/valid 区分 |
| ISA 契约载体 | C 只抽 traits 常量，hook 继续内嵌 stage | ❌ 拒 | stage 逻辑仍与 RV32I 解码/执行/访存/写回耦合，无法复用 |
| core 判据口径 | A 粗暴禁 `kPcReset`/`kCause*`/`kChCpuOp*` 全词 | ❌ 拒 | 与 `Isa::kPcReset`/`Isa::kCauseW` 契约自指矛盾，按 D2 实现必红 |
| core 判据口径 | B 区分契约标识符（允许）与 RV32I 专有符号/全局常量定义（禁止）+ 正反例 | ✅ 采纳 | 可机判且不自指；`static_assert` 文案去 RV32I 字样；profile opcode 走 struct 静态成员 |

## 4. 后果 / 代价

**正面**
- ISA 边界显式：`core/**` 可被未来 ISA 复用（换 `Isa` 模板参数）；RV32I 适配器一处承接 ISA 语义；`mem_map` 三类常量分开。
- 既有 `ChCpu*` 公开头/路径/端口/行为兼容，tests/examples 无需修改；既有回归即兼容证据。
- 与 ADR-096 不冲突（不改变总线面/stream 语义/首期边界）。

**负面 / 风险**
- 兼容门面增加一层（`ChIdStage`/`ChExStage`/`ChMemStage`/`ChWbStage`/`ChCpuHazard` 及 wb trap 口分解）；需防门面复制判据（统一 helper，V2 给结构证据）。
- 通用层 hook 签名是新的稳定面：签名漂移会波及 `core/**` + `riscv/**` + 门面；用 `core/isa_contract.h` 的编译期检查 + 契约文档约束。
- 抽取 `Rv32iExceptionUnit` 改变 WB 内部层次（原 trap 写状态并入 WB；现独立子组件），需确认无测试/护栏依赖旧子层次名；`busy` 必须纯寄存器输出、`trap_redirect` 必须 0 拍组合、写口必须由 `consume` 门控（逐拍方程见 design §2.4/§2.5）；`ChWbStage` 门面 `tr_mepc_val`/`tr_mcause_val` 非写拍的值可能不同（CSR 只在 `we=1` 消费 `val`，行为等价）。
- 若通用 EX 改用共享组合 helper（不再实例化 `ChCpuAlu` 子组件），需确认无护栏依赖 ALU 子层次名；如依赖则保留 ISA 提供的 ALU 子组件类型契约。
- 类改模板别名会改变 `typeid(*this).name()` 回落值（`src/component.cpp`）：当前无 ch-cpu 层次化验收；若未来开层次化 RTL，模块名可能变化（已登记）。
- 宽 payload 的 pack/unpack 成本不能因包装层增加（继续用窄口搬运 hazard 元数据，Core 侧不解包宽 payload）。
- 输入端口登记表需同步（10 个旧名保留 + 新 `*T`/`SystemState`/`ExceptionUnit` 新增；`input_port_registry.py` 别名识别 + self-test）；护栏/登记面（`include/ch-cpu/AGENTS.md`、`include/AGENTS.md`、`address-map-sites.tsv`、`input-port-required-registry.md`）同步成本。
- `core/` 无 RV32I 判据若用粗暴全词 grep 会自指误报（已改为「允许契约标识符 / 禁止 RV32I 专有符号与全局常量定义」+ 去 RV32I 的 `static_assert` 文案 + 正反例）。

**回滚路径**：本重构仅涉及 `include/ch-cpu/**` 与文档/登记（旧线保护面零改动）；回滚 = revert 对应 change 的 commits（恢复旧单层目录头文件）；公开 API 未变 ⇒ 下游无需迁移。ADR-097 若未签批可直接撤回草案；若签批后回滚则 Status 标 Rejected/Superseded。

## 5. Verification（前瞻可勾选验收判据）

- [x] **V1 目录与依赖边界**：`include/ch-cpu/core/**` 与 `include/ch-cpu/riscv/**` 分层存在；`core/**` 剥注释（及字符串）后无 `#include "ch-cpu/riscv/**"`；按 D1 的「允许 / 禁止」清单判据（**禁止** RV32I 专有标识/全局常量定义：`Rv32i*`/`rv32i_*`、`ChCpuDecoder`/`ChCpuAlu`/`ChCpuCsr`、`kAlu*`、`kCsr*`、`kCauseIllegal`/`kCauseBreakpoint`/`kCauseEcallM`、`kMtvecReset*`、`kToHostAddr`、`kMstatusReset`、全局常量定义的 `kPcReset`/`kChCpuOp*`；**允许** `Isa::kPcReset`/`Isa::kCauseW`/`trap_cause`/`ChCpuChannelProfile::kOp*`），带正反例（正例不误报 / 负例必红）；`core/**` 的 `static_assert` 文案不含 `RV32I` 字样且 4 个 token 保留；`riscv/**` 含 RV32I 适配器与兼容门面（文件名 `rv32i_*.h` 定稿）；旧 14 个根头文件仅转发且可单独 include；`core/**` 零 `include/cpu` 依赖；`scripts/verify_ch_cpu_no_cpu_dep.sh`（主路径 + `--self-test`；含 **C4** 机判 `core/` 无 RV32I 专有标识/全局常量定义，正反例投毒自检）绿；保护面（`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`src/**`、`include/{chlib,core,bundle,utils}/**`、`examples/riscv-mini/tests/riscv-tests/**`）零 diff；ADR-096 正文零 diff。
- [x] **V2 ISA 契约完备**：`core/isa_contract.h` 定义 traits/payload/hook/有状态组件的契约与编译期检查（结构体模板化为 `template <typename Isa>`）；`Rv32iIsa` 实现全部 traits 与 hook；`ChCpuCoreT<Rv32iIsa>` 可实例化（缺 hook/签名不符编译失败）；核心层 stage 端口不含 `csr_*`/`tr_mepc_*`/`tr_mcause_*` 字段（改用 `sys_*` 与通用依赖键）；通用 hazard 双 valid 语义（`mem_pending` 仅门控 GPR RAW，`mem_key_valid` 门控依赖键 RAW；ID/EX 用 valid 门控）与 `design.md` §2.3/§2.5 一致；逐拍方程按 `design.md` §2.4/§2.5（`busy` 纯寄存器无组合环、`trap_redirect` 0 拍组合、`consume` 门控三个写口、`mem_rsp_update` 带寄存的 `is_load`）；单源结构证据：`Rv32iSystemState` 内嵌 `ChCpuCsr` 仅做口适配、`ChCpuDecoder::describe()` 与 `Rv32iIsa::decode` 同调 `rv32i_decode`、`ChCpuAlu` 与 `execute` 同调 ALU helper、`ChWbStage` 门面仅端口直连 + `tr_waddr == kCsrMepc/kCsrMcause` 译码；`SystemState`/`ExceptionUnit` 端口与 `design.md` §2.4 一致且 `Rv32iSystemState`/`Rv32iExceptionUnit` 已落地并接入 `ChCpuCoreT`。
- [x] **V3 兼容面**：旧 include 路径（14 个 `ch-cpu/*.h` 根头文件）、旧类名、默认实例名（`"ch_cpu_core"`/`"ch_cpu_pc"` 等）、旧端口名/方向/位宽、旧符号（`kChCpuOp*`/`kAlu*`/`kCsr*`/`kPcReset`/`kMtvecReset*`/`kToHostAddr`/`kMstatusReset`/`kCause*`/`ChCpu{Addr,Data,Rsp}Fields`/`kChCpuDstWidth`/`ch_cpu_size_log2`/`ChCpu*Guard`/`ChCpuDecoderInst`/`ChCpuAluInst`/`chcpu_opcode_supported`/4 个 payload 类型及字段序/总宽）可用；`ChCpuDecoder`/`ChCpuAlu`/`ChCpuRegfile`/`ChCpuCsr`/`ChCpuPc`/`ChCpuHazard`/`ChIfStage`/`ChIdStage`/`ChExStage`/`ChMemStage`/`ChWbStage`/`ChFetchUnit`/`ChDataUnit`/`ChCpuCore` 行为不变；编译负例 TU ×4（`SW` 非 2 幂 / `DW != 8*SW` / `IDW < 1` / 前端 `SW != 4`）固定诊断 token + 正例对照绿；`tests/test_ch_cpu.cpp` 无需修改即可编译通过。
- [x] **V4 行为不变**：全量构建绿 + `./build/tests/test_ch_cpu` 24 TEST_CASE 全绿；官方 riscv-tests 40 个（8 片二进制）全过，且重构前记录 40 镜像 `cycles`/`retired` 基线（`test_ch_cpu_official_g1..g8` 的 `INFO` 输出 / `-s`）与重构后逐值相等，对照 `.rddf/checks/runtime-budget-registry.tsv` 无回退；`./build/examples/ch-riscv-mini/tb_ch_riscv_mini` 输出 `RESULT: checks=N fails=0`（N > 0，与重构前一致）；编译负例/正例绿；无新增 ctest target / 测试锚点不变；无额外寄存器/拍数变化（宽 payload 包装不增解包热点）。
- [x] **V5 ISA 无关性验证（不含第二 ISA 落地）**：`core/**` 可单独被自包含编译（`scripts/verify_header_self_contained.sh` 绿）；`core/**` 无 RV32I 专有标识/全局常量定义（V1 的精确判据 + 正反例，机判载体 = `verify_ch_cpu_no_cpu_dep.sh` C4 自检投毒）；`Rv32iIsa` 是本 change 唯一 `Isa` 实例（不新增第二 ISA 实现；`openspec` change 的 Out of Scope 明示）；换 `Isa` 仅需提供契约要求的 traits/hook/两组件，不改 `core/**`（`isa_contract.h` 检查 + `design.md` §2 契约文档）；微架构族前提（顺序单发射 5 级 / EX 同拍解析无延迟槽 / 同拍 GPR 写透 / 单拍 D 腿 `DW==kXlen`·`SW==kDataBytes` / 单 `trap_vec` 无中断）已登记。
- [x] **V6 文档 / 登记 / 护栏**：`include/ch-cpu/AGENTS.md` 更新 STRUCTURE/职责表 + 兼容契约 + 指向 `core/`/`riscv/` 分层；订正 `ChCpuPc` 职责表述（分支/JAL/JALR 目标解析在 `ChExStage`）；关闭/改写「`ChCpuException` 未独立成组件」已知缺口（对应 `Rv32iExceptionUnit` ↔ ADR-096 D3 `ChCpuException`，不改 ADR-096 正文）；`include/AGENTS.md` 目录说明同步；`.rddf/checks/address-map-sites.tsv` **人工**改指 `include/ch-cpu/riscv/rv32i_mem_map.h`（`verify_address_map_single_truth.sh` 仅查文件存在，旧转发头仍在会假绿）；`.rddf/checks/input-port-required-registry.md` 同步（保留 10 个旧名 + 新增新 `*T`/`Rv32iSystemState`/`Rv32iExceptionUnit`），`scripts/lib/input_port_registry.py` 别名识别覆盖 R1/R2/R3（`header_of`/`port_owners` + `instantiation_names`/`instantiates`）+ `check`/`self-test` 全绿；归档后**手工**写入/同步新 capability 的 `## Purpose`（`ch-cpu-isa-contract`）并跑非 strict `openspec validate --specs` + `verify_openspec_purpose.sh`；`verify_ch_cpu_no_cpu_dep.sh` / `verify_examples_ch_cpu_emit.sh` / `verify_header_self_contained.sh` / `verify_no_duplicate_rv32i_headers.sh` / `verify_rst_n_wiring.sh` / `verify_input_port_required_registry.sh` / `verify_port_naming.sh` / `verify_test_counts.sh` / `verify_docs_links.sh` / `verify_openspec_delta.sh` / `verify_address_map_single_truth.sh` / `verify_interconnect_field_contracts.sh` / `verify_interconnect_protocol_isolation.sh` 全绿（改动护栏跑其 `--self-test`）；无测试计数锚点漂移；构建并发按预算 token + `nice -n 10`；批 1 动手前留存当前 HEAD 的拍数基线（`test_ch_cpu`、官方 8 片 `cycles`/`retired`、`tb_ch_riscv_mini` 的 `RESULT: checks=N`）。
