# Design — ch-cpu-isa-independent-core-2026-12

决策权威 = `docs/adr/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md`（**Accepted** · 2026-12-20 用户签批；
oracle 两轮 + critic 一轮通过；审稿报告 `.rddf/reviews/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md`）。
本文件只记录实现落点、完整接口契约、逐文件映射与验证链，不重新裁定 ADR 已定事项。
ADR-096（Accepted）仍是 `include/ch-cpu/**` 的总线面 / stream 语义 / 首期能力边界权威，且本 change
**不修改 ADR-096 正文**。

## 0. 目标与非目标（映射 ADR-097 D1–D5）

- 目标：`include/ch-cpu/core/` = ISA 无关通用微架构（模板 + 通道契约），`include/ch-cpu/riscv/` =
  RV32I 适配器（traits/hooks/payload/decoder/ALU/CSR/exception/mem_map/兼容门面）；旧 14 个
  `include/ch-cpu/*.h` 根头文件保留为纯转发头；现有 `ChCpu*` 类名/端口/行为/常量/诊断 token 兼容。
- 非目标：不落第二 ISA；不改行为/拍数/功能；不改保护面与 ADR-096 正文；不增 ctest target/锚点；
  不清理旧线 `include/cpu/**`。

## 1. 目录与文件映射（现状 → 目标）

| 现状 (`include/ch-cpu/`) | 目标位置 | 说明 |
|---|---|---|
| `ch_cpu_ports.h` | `core/channel_profile.h` | A/DW/R fields + payload 别名 + `ChCpuMasterPorts`/`ChCpuSlavePorts` + `ChCpuChannelProfile` 静态通道常量（`kOpGet/kOpPutFull/kOpPutPartial`）+ 宽度守卫；旧 `ch_cpu_ports.h` 转发（全局 `kChCpuOp*` 经 include `ch_cpu_mem_map.h` 可见） |
| `ch_cpu_adapter.h` | `core/channel_adapter.h` | `ChCpuAdapter` 无状态字段映射，签名不变；旧头转发（全局 `kChCpuOp*` 经 `ch_cpu_ports.h`→`ch_cpu_mem_map.h` 可见） |
| `ch_cpu_pack.h` | `core/payload_codec.h` | `ch_cpu_zero`/`ch_cpu_pack`/`ch_cpu_unpack`，签名不变；旧头转发 |
| `ch_cpu_payloads.h` | `core/stream_ports.h` + `riscv/rv32i_payloads.h` | 通用流端口包装拆出；RV32I `IfId/IdEx/ExMem/MemWbPayload` 归 `riscv/rv32i_payloads.h`（字段序/总宽不变）；旧头转发两者 |
| `ch_cpu_mem_map.h` | `riscv/rv32i_mem_map.h`（RV32I 常量）+ `core/channel_profile.h`（profile opcode） | 地址/CSR/原因码归 `rv32i_mem_map.h`；**全局 `kChCpuOp*` 唯一定义点 = 旧根头 `ch_cpu_mem_map.h`**（`inline constexpr ... = ChCpuChannelProfile::kOp*`），其余转发头 include 它、不得各自定义；该头同时 re-export 全部旧常量；`riscv/rv32i_mem_map.h` 不含 `kChCpuOp*` |
| `ch_cpu_decoder.h` | `riscv/rv32i_decoder.h` | `ChCpuDecoder` 端口/行为不动 + `rv32i_decode` 共享 helper（单源）；旧头转发，`kAlu*` 仍可见 |
| `ch_cpu_alu.h` | `riscv/rv32i_alu.h` | `kAlu*` 常量 + 组合 helper + `ChCpuAlu` 端口/行为不动；旧头转发 |
| `ch_cpu_regfile.h` | `core/regfile.h`（模板）+ `riscv/rv32i_compat.h`（别名） | `ChRegfileT<Isa>`；`ChCpuRegfile` 别名保持端口一致 |
| `ch_cpu_csr.h` | `riscv/rv32i_csr.h` | `ChCpuCsr` 端口/行为不动 + `Rv32iSystemState` 通用口适配 |
| `ch_cpu_pc.h` | `core/pc_reg.h` + `riscv/rv32i_compat.h`（别名） | `ChPcRegT<Isa>`；`ChCpuPc` 别名保持端口一致（`ChCpuPc` 仅 mux+步进；分支/JAL/JALR 目标解析在 EX hook） |
| `ch_cpu_stages.h` | `core/stages.h` + `riscv/rv32i_compat.h` | 5 个通用 stage 模板 + RV32I 门面（旧端口面） |
| `ch_fetch_unit.h` | `core/fetch_unit.h` + `riscv/rv32i_compat.h` | `ChFetchUnitT<Isa,AW,IDW,DW,SW>`；`ChFetchUnit<...>` 别名保持签名 |
| `ch_data_unit.h` | `core/data_unit.h` + `riscv/rv32i_compat.h` | `ChDataUnitT<Isa,AW,IDW,DW,SW>`；`ChDataUnit<...>` 别名保持签名 |
| `ch_cpu_core.h` | `core/pipeline_core.h` + `core/hazard_unit.h` + `riscv/rv32i_compat.h` | `ChCpuCoreT<Isa,...>` + `ChHazardT<Isa>`；`ChCpuCore` 别名保持端口一致；`ChCpuHazard` 门面保持旧端口 |
| （新增） | `core/isa_contract.h` | 契约定义 + 编译期检查（`Isa` traits/payload/hook/组件端口约束） |
| （新增） | `riscv/rv32i_isa.h` | `Rv32iIsa`：traits + 全部 hook 实现；`IfIdPayload` 别名 |
| （新增） | `riscv/rv32i_payloads.h` | RV32I `IfId/IdEx/ExMem/MemWbPayload` 定义 |
| （新增） | `riscv/rv32i_exception.h` | `Rv32iExceptionUnit`（原 WB 内 trap 写序列状态机独立组件） |
| （新增） | `riscv/rv32i_compat.h` | 旧 `ChCpu*` 别名与 RV32I 门面组件 |

文件名定稿：`riscv/` 下为 `rv32i_*.h`（不与旧线冲突：`verify_no_duplicate_rv32i_headers.sh`
C1 只扫 `include/cpu/**` 与 examples；`ch-cpu/` 自身路径约束由 `verify_ch_cpu_no_cpu_dep.sh` 覆盖）。

依赖方向（必须）：`core/**` 不 include `riscv/**`、不出现 RV32I 专有标识/全局常量定义
（精确判据见 §6）；`riscv/**` 可 include `core/**`；旧根转发头可 include 两者；一切仍在
`namespace ch::ch_cpu` 且零 `include/cpu/**` 依赖。

## 2. ISA 契约（`Isa` 模板参数）

### 2.1 编译期 traits

| trait | 含义 | RV32I 值 |
|---|---|---|
| `kXlen` | GPR / 数据宽度 | 32 |
| `kRegIdxW` | 寄存器索引宽度 | 5 |
| `kNumRegs` | 寄存器数 | 32 |
| `kHasZeroReg` / `kZeroRegIdx` | 硬零寄存器 | true / 0 |
| `kInstrW` | 指令字宽 | 32 |
| `kPcW` | PC 宽度 | 32 |
| `kPcStep` | 顺序 PC 步进 | 4 |
| `kPcReset` | 复位 PC（成员 trait，**不是** core 全局常量） | `0x8000_0000` |
| `kDataBytes` | 总线一字字节数（= SW 约束） | 4 |
| `kSysAddrW` / `kSysDataW` | 系统状态 Bank 地址/数据宽度 | 12 / 32 |
| `kHazardKeyW` | 额外依赖键宽度 | 12 |
| `kCauseW` | trap cause 宽度 | 32 |

下界：`kSysAddrW` / `kSysDataW` / `kCauseW` / `kHazardKeyW` MUST `>= 1`（`ch_uint<0>` 非法）。
无 CSR / trap 的 ISA 提供 tie-off 的 null `SystemState` / `ExceptionUnit`（读 0、写忽略、
`busy=0`、`trap_redirect=0`、`trap_target=0`）。

**微架构族前提（`core/` 固化的假设，显式登记）**：顺序单发射 5 级流水；分支在 EX 同拍解析
且无延迟槽；ID 组合读 GPR/系统状态 + WB 写且 GPR 同拍写透；D 腿单拍且
`DW == Isa::kXlen` / `SW == Isa::kDataBytes`；单 `trap_vec` 且无中断入口。
换 ISA 复用是在该微架构族内的复用，不承诺多发射/乱序/延迟槽/中断入口 ISA。

### 2.2 payload 类型与小结构体

- 通用 IF/ID payload：`IfIdPayloadT<Isa>`（核心层定义，`template <typename Isa>`）字段
  `pc`（`ch_uint<Isa::kPcW>`）、`instr`（`ch_uint<Isa::kInstrW>`）；RV32I 别名
  `using IfIdPayload = IfIdPayloadT<Rv32iIsa>` 在 `riscv/rv32i_payloads.h`。
- `Isa::IdExPayload` / `Isa::ExMemPayload` / `Isa::MemWbPayload`：ISA 自定义 `bundle_base`
  （`CH_BUNDLE_FIELDS_T`），核心层作为不透明 bundle 打包/解包，不直接读字段。
- 契约结构体（定义在 `core/isa_contract.h`，模板化，字段都是 HDL 信号值）：

```cpp
template <typename Isa> struct SrcIndices {
    ch_uint<Isa::kRegIdxW> rs1, rs2;
};
template <typename Isa> struct SysReadReq {
    ch_bool en; ch_uint<Isa::kSysAddrW> addr;
};
template <typename Isa> struct DepKey {
    ch_bool valid; ch_uint<Isa::kHazardKeyW> key;
};
template <typename Isa> struct HazardDst {
    ch_bool we; ch_uint<Isa::kRegIdxW> rd;
};
template <typename Isa> struct ExResult {
    typename Isa::ExMemPayload em; ch_bool taken; ch_uint<Isa::kPcW> target;
};
template <unsigned AW, unsigned DW, unsigned SW> struct MemReq {
    ch_bool is_mem, write, is_load;
    ch_uint<AW> addr; ch_uint<DW> wdata; ch_uint<SW> mask;
};
template <typename Isa> struct WbAction {
    ch_bool is_freeze, is_trap, reg_we, commit;
    ch_uint<Isa::kRegIdxW> reg_rd; ch_uint<Isa::kXlen> reg_wdata;
    ch_bool sys_we; ch_uint<Isa::kSysAddrW> sys_waddr; ch_uint<Isa::kSysDataW> sys_wdata;
    ch_uint<Isa::kPcW> trap_pc; ch_uint<Isa::kCauseW> trap_cause;
};
```

### 2.3 组合逻辑 hook（`Isa` 静态成员；纯建图，无状态）

```cpp
// 解码侧
Isa::Decoded decode(const ch_uint<Isa::kInstrW> &instr);
typename Isa::SrcIndices  dec_src(const Decoded &d);
typename Isa::SysReadReq  dec_sys_read(const Decoded &d);      // 无系统读 ⇒ en=false
typename Isa::DepKey      dec_key(const Decoded &d);
Isa::IdExPayload make_idex(const Decoded &d, ch_uint<Isa::kPcW> pc,
                           ch_uint<Isa::kXlen> rs1_val, ch_uint<Isa::kXlen> rs2_val,
                           ch_uint<Isa::kSysDataW> sys_rdata);
// hazard 元数据（核心层不读 payload 字段）
HazardDst<Isa> dest_idex(const IdExPayload&);   DepKey<Isa> key_idex(const IdExPayload&);
HazardDst<Isa> dest_exmem(const ExMemPayload&); DepKey<Isa> key_exmem(const ExMemPayload&);
HazardDst<Isa> dest_memwb(const MemWbPayload&); DepKey<Isa> key_memwb(const MemWbPayload&);
// 执行 / 访存 / 写回
ExResult<Isa> execute(const IdExPayload &p);
template <unsigned AW, unsigned DW, unsigned SW>
MemReq<AW,DW,SW> mem_req(const ExMemPayload &p);
MemWbPayload mem_capture(const ExMemPayload &p);
MemWbPayload mem_rsp_update(const MemWbPayload &cur, ch_uint<DW> rdata, ch_bool err,
                            ch_bool is_load);
WbAction<Isa> wb_decode(const MemWbPayload &p);
// 取指 → IF/ID payload
IfIdPayloadT<Isa> make_if_id(ch_uint<Isa::kPcW> pc, ch_uint<DW> rdata);
```

语义：
- `mem_capture` 等价旧 MEM 捕获（mem 指令 `result` 置 0 等）；`mem_rsp_update` 等价旧响应更新
  （load 数据/符号扩展、错误清写回）；**`is_load` 来自随请求寄存的 `MemReq.is_load`**，
  签名必须带 `is_load`（`MemWbPayload` 不加字段/不改位宽）。
- `wb_decode.is_freeze` 对应旧 `illegal_reason==1`（MRET 冻结 ⇒ WB 不接受输入）；`is_trap` 对应旧 trap 条件；
  `reg_we/reg_rd/reg_wdata/commit/sys_*` 对应旧 WB 写口与 CSR 指令写；`trap_pc` = `b.pc`；`trap_cause` = 旧 11/3/2 选择。
  `wb_decode` **是纯 payload 解码**：不接收 `valid/ready`，写使能与 `commit` 由 `ChWbStageT` 用
  `consume & !is_trap` 统一门控（见 §2.5）。
- `dec_key/key_*` 是「额外架构资源依赖」通用抽象：RV32I = `is_csr` / `csr_addr`；其他 ISA 用 `valid=false`。
- RV32I 侧：`ChCpuDecoder` / `ChCpuAlu` / `ChCpuCsr` 组件与 `Rv32iIsa` hook 共用同一 helper 实现
  （`rv32i_decode` / ALU helper），不复制判据。

### 2.4 有状态 ISA 组件契约（端口名固定）

**`Isa::SystemState`**（RV32I：`Rv32iSystemState`，内部包装/适配 `ChCpuCsr`）

| 端口 | 方向 | 宽 | 语义 |
|---|---|---|---|
| `rst_n` | in | 1 | 复位 |
| `raddr` / `rdata` | in / out | `kSysAddrW` / `kSysDataW` | 系统状态读口（ID 级） |
| `we` / `waddr` / `wdata` | in | 1 / `kSysAddrW` / `kSysDataW` | 普通指令写口（WB 级） |
| `tr_we` / `tr_waddr` / `tr_wdata` | in | 1 / `kSysAddrW` / `kSysDataW` | trap entry 写口（ExceptionUnit 驱动，优先级高于普通写） |
| `commit` | in | 1 | 退休计数（`minstret`） |
| `trap_target` | out | `kPcW` | trap 向量观测（RV32I = `mtvec`） |

**`Isa::ExceptionUnit`**（RV32I：`Rv32iExceptionUnit`）

| 端口 | 方向 | 宽 | 语义 |
|---|---|---|---|
| `rst_n` | in | 1 | 复位 |
| `trap_start` | in | 1 | WB 消费 trap token 的单拍脉冲 |
| `trap_pc` / `trap_cause` | in | `kPcW` / `kCauseW` | trap 上下文 |
| `trap_vec` | in | `kPcW` | 来自 SystemState `trap_target` |
| `busy` | out | 1 | 写序列进行中 ⇒ WB 拉低 `in.ready`（**纯寄存器输出**） |
| `tr_we` / `tr_waddr` / `tr_wdata` | out | 1 / `kSysAddrW` / `kSysDataW` | 逐拍 trap 写（RV32I 2 拍：`mepc`→`mcause`） |
| `trap_redirect` / `trap_target` | out | 1 / `kPcW` | 重定向脉冲（**0 拍组合**）与目标（`= trap_vec`） |

**`Rv32iExceptionUnit` 逐拍方程（钉死，等价旧 WB 内 trap 状态）**：

```
busy           = in_trap_wr_mcause            // 纯寄存器输出，禁止组合依赖 trap_start
trap_redirect  = trap_start                   // 0 拍组合（与旧 WB trap_start 同拍）
trap_target    = trap_vec                     // 0 拍组合（旧 WB: csr_mtvec）
tr_we          = trap_start | in_trap_wr_mcause
tr_waddr       = select(trap_start, kCsrMepc, kCsrMcause)
tr_wdata       = select(trap_start, trap_pc, trap_cause_r)
in_trap_wr_mcause.next = select(!rst_n, ch_bool(false),
                                select(trap_start, ch_bool(true),
                                       select(in_trap_wr_mcause, ch_bool(false), in_trap_wr_mcause)))
trap_cause_r.next      = select(!rst_n, ch_uint<32>(0_d),
                                select(trap_start, trap_cause, trap_cause_r))
```

（`busy` 不含 `trap_start` ⇒ 与 `ChWbStageT` 的 `in.ready = !busy & !is_freeze` 不形成组合环；
`trap_redirect = trap_start` 保证同拍 flush/redirect 语义不晚 1 拍。）

### 2.5 逐阶段数据流

- **ID**：`unpack<IfIdPayloadT<Isa>>` → `decode(instr)` → `dec_src` 驱动 `rf_rs1`/`rf_rs2` →
  `dec_sys_read` 驱动 `sys_raddr` → `make_idex(...)` 打包进 `out.payload` →
  `dec_key` / `dest_idex` / `key_idex` 驱动窄口 hazard 元数据。
- **EX**：`execute(unpack<IdExPayload>)` → `ExResult{em,taken,target}` 寄存输出；
  `dest_exmem`/`key_exmem` 暴露窄口 hazard 元数据。
- **MEM**：`mem_req<AW,DW,SW>(ExMemPayload)` 得 `is_mem/write/is_load/addr/wdata/mask` 并寄存
  （含 `is_load`）；捕获时 `mem_capture` 生成 `MemWbPayload`；响应拍
  `mem_rsp_update(cur, rdata, err, is_load_reg)`；`haz_token_valid = v`、
  `haz_token_pending = v & (phase != 0)`、`haz_token_key_valid`/`haz_token_key` 与旧一致；
  `dest_memwb`/`key_memwb` 暴露元数据。
- **WB**（显式逐拍方程）：
  - `in.ready = !busy & !is_freeze`（旧：`idle & !is_freeze`，`idle = !in_trap_wr_mcause`）
  - `consume = in.valid & in.ready`
  - `trap_start = consume & is_trap`
  - `normal = consume & !is_trap`
  - `rf_we = normal & act.reg_we`；`sys_we = normal & act.sys_we`；`commit = normal & act.commit`
    （**三者 MUST 经 `consume & !is_trap` 门控**，杜绝气泡/忙拍误写回、误增 `minstret`）
  - `trap_redirect = ExceptionUnit.trap_redirect = trap_start`；`trap_target = ExceptionUnit.trap_target = trap_vec`
  - `ExceptionUnit.trap_start = trap_start`；`trap_pc = act.trap_pc`；`trap_cause = act.trap_cause`
  - `sys_tr_we/waddr/wdata ← ExceptionUnit.tr_*`
- **Core hazard 接线**：
  - `hazard.in_valid = if_stage.out.valid`；`hazard.rs1/rs2 ← id_stage.cur_rs1/cur_rs2`；
    `hazard.in_key_valid/in_key ← id_stage.cur_key_valid/cur_key`
  - ID/EX 侧：`hazard.id_valid = id_stage.out.valid`、`id_we/id_rd ← id_stage.tok_dest_*`、
    `id_key_valid/id_key ← id_stage.tok_key_*`；EX 同理（`ex_valid = ex_stage.out.valid`）
  - MEM 侧：**`hazard.mem_pending = mem_stage.haz_token_pending`**（仅门控 GPR RAW）；
    **`hazard.mem_key_valid = mem_stage.haz_token_valid & mem_stage.haz_token_key_valid`**
    （仅门控依赖键 RAW；CSR 指令 `is_mem=0`、`phase` 恒 0 仍有效）；`mem_we/rd/key ← haz_token_*`
  - `ChHazardT` 内部：GPR RAW 对 ID/EX 用 `id_valid`/`ex_valid` 门控、对 MEM 用 `mem_pending`
    门控；key RAW 对 ID/EX 用 `id_valid & id_key_valid` / `ex_valid & ex_key_valid` 门控、对 MEM 用
    `mem_key_valid` 门控。
- **Core**：实例化 `Isa::SystemState`，接线 `sys_raddr/sys_rdata`（ID）、`sys_we/waddr/wdata`（WB 普通写）、
  `sys_tr_*`（WB trap 写）、`commit`；`SystemState.trap_target` → WB/ExceptionUnit `trap_vec`。

## 3. 通用微架构层（`core/`）契约

| 通用类型 | 模板参数 | 通用端口面 | 兼容别名/门面 |
|---|---|---|---|
| `ChFetchUnitT` | `<Isa,AW,IDW,DW,SW>` | 同旧 `ChFetchUnit`（`pc_in<kPcW>`/`a_out`/`r_in`/`out<IfIdPayloadT<Isa>>`/`fetch_err`/`opcode_err`）；`size=log2(SW)`、`mask=(1<<SW)-1` 由 SW 推导；`make_if_id` 组装；`static_assert(SW==Isa::kDataBytes, "ch_cpu_core_sw4_violation: core front-end requires SW == kDataBytes")`（诊断 token 原文保留，文案不含 RV32I 字样） | `template<...> using ChFetchUnit = ChFetchUnitT<Rv32iIsa,...>` |
| `ChDataUnitT` | `<Isa,AW,IDW,DW,SW>` | 同旧 `ChDataUnit`（`req_*`/`rsp_*`/`a_out`/`dw_out`/`r_in`/`data_err`/`opcode_err`）；req/resp 宽度 `AW/DW/SW`；保留 `DW==kXlen`/`SW==kDataBytes` 守卫与 token（文案不含 RV32I） | `template<...> using ChDataUnit = ChDataUnitT<Rv32iIsa,...>` |
| `ChPcRegT` | `<Isa>` | 端口同旧 `ChCpuPc`；`kPcReset`/`kPcStep` 来自 traits；默认实例名 `"ch_cpu_pc"` | `using ChCpuPc = ChPcRegT<Rv32iIsa>` |
| `ChRegfileT` | `<Isa>` | 端口同旧 `ChCpuRegfile`；`kNumRegs/kRegIdxW/kXlen/kHasZeroReg` 来自 traits；默认实例名 `"ch_cpu_regfile"` | `using ChCpuRegfile = ChRegfileT<Rv32iIsa>` |
| `ChHazardT` | `<Isa>` | `in_valid/rs1/rs2/in_key_valid/in_key` + `id_valid/id_we/id_rd/id_key_valid/id_key` + `ex_valid/ex_we/ex_rd/ex_key_valid/ex_key` + **`mem_pending/mem_we/mem_rd/mem_key_valid/mem_key`**（双 valid 分开） + `stall` | `ChCpuHazard` RV32I 门面（旧端口：`mem_csr`→`mem_key_valid`、`mem_pending`→`mem_pending`、`id_csr`→`id_key_valid` 等） |
| `ChIfStageT` | `<Isa>` | 端口同旧（`rst_n/flush/in/out`）；默认实例名 `"ch_if_stage"` | `using ChIfStage = ChIfStageT<Rv32iIsa>` |
| `ChIdStageT` | `<Isa>` | `rst_n/flush/stall/in/out` + `rf_rs1/rf_rs2/rf_rs1_data/rf_rs2_data` + `sys_raddr/sys_rdata` + `cur_rs1/cur_rs2/cur_key_valid/cur_key` + `tok_dest_we/tok_dest_idx/tok_key_valid/tok_key`；默认实例名 `"ch_id_stage"` | `ChIdStage` 门面（旧端口：`csr_raddr/csr_rdata/cur_is_csr/tok_is_csr/tok_csr_addr` → 通用口） |
| `ChExStageT` | `<Isa>` | `rst_n/flush/in/out` + `taken/target<kPcW>` + `tok_dest_we/tok_dest_idx/tok_key_valid/tok_key`；默认实例名 `"ch_ex_stage"` | `ChExStage` 门面（旧 `tok_is_csr/tok_csr_addr`） |
| `ChMemStageT` | `<Isa,AW,DW,SW>` | `rst_n/flush/in/out` + `mem_req_*`/`mem_rsp_*`（宽度参数化）+ `haz_token_valid/pending/we/rd/key_valid/key`；默认实例名 `"ch_mem_stage"` | `ChMemStage` 门面（旧端口含 `haz_token_is_csr/haz_token_csr_addr`） |
| `ChWbStageT` | `<Isa>` | `rst_n/in` + `rf_we/rf_rd/rf_wdata` + `sys_we/sys_waddr/sys_wdata` + `sys_tr_we/sys_tr_waddr/sys_tr_wdata` + `sys_trap_target` + `commit` + `trap_redirect/trap_target`；内部实例化 `Isa::ExceptionUnit`；逐拍方程见 §2.5；默认实例名 `"ch_wb_stage"` | `ChWbStage` 门面（旧端口 `csr_*` / `tr_mepc_*` / `tr_mcause_*` / `csr_mtvec`；旧 `tr_*` 由 `tr_waddr` 分解） |
| `ChCpuCoreT` | `<Isa,AW=32,IDW=4,DW=32,SW=4>` | 外部端口面逐字同旧 `ChCpuCore`（`rst_n`、`i_a/i_r`、`d_a/d_dw/d_r`、`fetch_err/data_err/opcode_err`、`obs_pc<kPcW>`、`obs_instret` 32）；内部装配通用 stage/fetch/data/regfile/pc/hazard + `Isa::SystemState` + `Isa::ExceptionUnit`；默认实例名 `"ch_cpu_core"` | `using ChCpuCore = ChCpuCoreT<Rv32iIsa>` |

旧通用通道件（`StreamInPorts`/`StreamOutPorts`/`ch_cpu_pack`/`ch_cpu_unpack`/`ChCpuAdapter`/
`ChCpuMasterPorts`/`ChCpuSlavePorts`/`ChCpuAddrPayload` 等）迁入 `core/`，类名/函数名/模板参数不变。

## 4. RV32I 适配器层（`riscv/`）落点

| 文件 | 内容 |
|---|---|
| `rv32i_isa.h` | `struct Rv32iIsa`：traits + §2.3 全部 hook（调用共享 helper）；`using IfIdPayload = IfIdPayloadT<Rv32iIsa>` |
| `rv32i_payloads.h` | `IfIdPayload`/`IdExPayload`/`ExMemPayload`/`MemWbPayload`（字段序/总宽不变） |
| `rv32i_decoder.h` | 原 `ChCpuDecoder`（端口/行为不变）+ `rv32i_decode(instr)` 纯函数（hook 与组件共用） |
| `rv32i_alu.h` | `kAlu*` 常量 + 组合 ALU helper（`ChCpuAlu` 与 hook `execute` 共用）+ 原 `ChCpuAlu` |
| `rv32i_csr.h` | 原 `ChCpuCsr`（端口/行为不变）+ `Rv32iSystemState`（把 `tr_mepc_we/val` + `tr_mcause_we/val` 合成为通用单 trap 写口 `tr_we/tr_waddr/tr_wdata`，导出 `trap_target ← mtvec_value`；内嵌 `ChCpuCsr` 仅做口适配） |
| `rv32i_exception.h` | `Rv32iExceptionUnit`：原 WB 内 `in_trap_wr_mcause`/`trap_cause_r` 状态机 + 2 拍 `mepc→mcause` 写口 + §2.4 逐拍方程 + `busy`/`trap_redirect`/`trap_target` |
| `rv32i_mem_map.h` | 原 `ch_cpu_mem_map.h` 的 RV32I 常量（`kPcReset`/`kMtvecResetBase`/`kMtvecResetValue`/`kToHostAddr`/`kCsr*`/`kCause*`/`kMstatusReset`）；`kChCpuOp*` 不在此（通道 profile struct 在 `core/channel_profile.h`），旧 `ch_cpu_mem_map.h` re-export 两者 |
| `rv32i_compat.h` | 旧 `ChCpu*` 别名与门面：`ChCpuPc`/`ChCpuRegfile`/`ChIfStage`/`ChFetchUnit`/`ChDataUnit`/`ChCpuCore` 别名；`ChIdStage`/`ChExStage`/`ChMemStage`/`ChWbStage`/`ChCpuHazard` 旧端口门面；旧常量 re-export（含全局 `kChCpuOp*`） |

## 5. 兼容契约清单（实现必须逐条满足）

1. 旧 include 路径：`include/ch-cpu/ch_cpu_{ports,adapter,pack,payloads,mem_map,decoder,alu,regfile,csr,pc,stages,core}.h` + `ch_fetch_unit.h` + `ch_data_unit.h`（共 14 个根头文件；旧 `AGENTS.md` STRUCTURE 表另含 `AGENTS.md` 行，不计入）均可单独 include 且为纯转发/再导出。
2. 旧类型/函数名与默认实例名不变：`ChCpuDecoder/Alu/Regfile/Csr/Pc/Hazard`、5 stage 组件名、`ChFetchUnit<AW,IDW,DW,SW>`、`ChDataUnit<AW,IDW,DW,SW>`、`ChCpuCore`、`ChCpuAdapter/MasterPorts/SlavePorts`、`ChCpu{Addr,Data,Rsp}Fields`、`ChCpu{Addr,Data,Rsp}Payload`、`ChCpuDecoderInst`/`ChCpuAluInst`、`chcpu_opcode_supported`、`kChCpuDstWidth`、`ch_cpu_size_log2`、`ChCpu*Guard`、`ch_cpu_pack/unpack/zero`、`StreamInPorts/StreamOutPorts`、4 个 payload 类型（字段序/总宽不变）、`kChCpuOp*`、`kAlu*`、`kCsr*`、`kPcReset`、`kMtvecResetBase`/`kMtvecResetValue`/`kToHostAddr`/`kMstatusReset`/`kCause*`；默认实例名保持（`"ch_cpu_core"`/`"ch_cpu_pc"`/`"ch_cpu_regfile"`/`"ch_if_stage"`/`"ch_id_stage"`/`"ch_ex_stage"`/`"ch_mem_stage"`/`"ch_wb_stage"` 等）。
3. 旧端口面：旧组件端口名/方向/位宽逐字一致（见 §3 门面列）；`ChCpuCore` 外部端口逐字一致。
4. 诊断 token 不变：`ch_cpu_sw_pow2_violation`、`ch_cpu_dw_width_violation`、`ch_cpu_idw_violation`、`ch_cpu_core_sw4_violation`；`tests/compile_fail/ch_cpu_*.cpp` 4 负例 + 正例通过；`static_assert` 文案去掉 `RV32I` 字样（只留 token）。
5. 行为不变：`tests/test_ch_cpu.cpp`、官方 riscv-tests 8 片、`examples/ch-riscv-mini/tb_ch_riscv_mini` 全绿，无额外寄存器/拍数。
6. 命名空间 `ch::ch_cpu` 不变；无 `using namespace in headers`；零 `include/cpu` 依赖。
7. 门面不复制判据（结构证据）：decoder 逻辑只在 `rv32i_decode`；ALU 逻辑只在 ALU helper；`Rv32iSystemState` 内嵌 `ChCpuCsr` 仅做口适配；`ChCpuDecoder::describe()` 与 `Rv32iIsa::decode` 同调 `rv32i_decode`；`ChCpuAlu` 与 `execute` 同调 ALU helper；`ChWbStage` 门面仅端口直连 + `tr_mepc_we = tr_we & (tr_waddr == kCsrMepc)` / `tr_mcause_we = tr_we & (tr_waddr == kCsrMcause)`，`val = tr_wdata`。
8. `core/` 无 RV32I 判据（精确口径见 §6）：允许 `Isa::kPcReset`/`Isa::kCauseW`/`trap_cause`/`ChCpuChannelProfile::kOp*`；禁止 RV32I 专有标识/全局常量定义（`Rv32i*`/`rv32i_*`、`ChCpuDecoder`/`ChCpuAlu`/`ChCpuCsr`、`kAlu*`、`kCsr*`、`kCauseIllegal`/`kCauseBreakpoint`/`kCauseEcallM`、`kMtvecReset*`、`kToHostAddr`、`kMstatusReset`、全局常量定义形式的 `kPcReset`/`kChCpuOp*`）。

## 6. 不变式与护栏联动

- **`core/` 无 RV32I 判据（机判，含正反例）**：**载体 = `scripts/verify_ch_cpu_no_cpu_dep.sh` 新增 C4**（不用一次性 grep），
  剥注释（及字符串字面量）后扫描 `include/ch-cpu/core/**`：
  - 允许：`Isa::kPcReset`、`Isa::kCauseW`、`trap_cause`、`ChCpuChannelProfile::kOp*`、通用标识。
  - 禁止：上列 §5.8 的 RV32I 专有标识 / 全局常量定义；`core/**` 不得出现 `#include "ch-cpu/riscv/**"`。
  - 正例（不误报）：core 头内出现 `Isa::kPcReset`、`Isa::kCauseW`、`trap_cause`；负例（必红）：core 头内混入 `kCsrMepc`、`Rv32iIsa`、`ChCpuDecoder`；这两类投毒 MUST 进该脚本的 `--self-test`。
- `verify_ch_cpu_no_cpu_dep.sh`：扫描 `include/ch-cpu/**`（`rglob` 已递归覆盖 `core/`/`riscv/`）；核心层仍零 `include/cpu`；C3 禁 `using namespace` 仍覆盖新头。
- `verify_header_self_contained.sh`：新增头须自包含（`core/**` 头不 include `riscv/**`）。
- `verify_no_duplicate_rv32i_headers.sh`：C1 只扫 `include/cpu/**` 与 examples 扫描面（不影响 `include/ch-cpu/**`）；`riscv/` 内文件名定稿为 `rv32i_*.h`。
- `verify_address_map_single_truth.sh` / `.rddf/checks/address-map-sites.tsv`：definition 行**人工**改为 `include/ch-cpu/riscv/rv32i_mem_map.h`（注意：该护栏只查文件存在，旧转发头仍在 ⇒ 不改 tsv 会假绿，必须人工改）。
- `verify_rst_n_wiring.sh` / `verify_input_port_required_registry.sh`：`scripts/lib/input_port_registry.py` 扩展**别名识别覆盖 R1/R2/R3 三处**：① `header_of`/`port_owners` 识别 `using Old = NewT<...>;`（旧名登记行落到新 `*T` 定义，R1/R2）；② `instantiation_names`/`instantiates` 按仓内 `using` 别名索引解析（旧名实例化视为实例化新模板，解决 R3 对新增 `*T` 登记行必红的问题）（配 `check` + `selftest-exemption` + `verify_input_port_required_registry.sh --self-test` 正反例投毒）。登记表保留 10 个旧名（供 `verify_rst_n_wiring.sh` 匹配未改测试）并新增 `ChPcRegT`/`ChFetchUnitT`/`ChDataUnitT`/5 个 `Ch*StageT`/`ChCpuCoreT`/`Rv32iSystemState`/`Rv32iExceptionUnit`；`verify_input_port_additions.sh` 的 PR 列出项留意 `core/`/`riscv/` 新 `ch_in`。
- `verify_port_naming.sh` / `verify_examples_ch_cpu_emit.sh`：新组件/端口命名与 `rst_n` 登记关系不变。
- `verify_interconnect_field_contracts.sh` / `verify_interconnect_protocol_isolation.sh`：adapter/profile 类移入 `core/` 后字段契约表与协议隔离扫描仍绿（必要时按其规则同步路径）。
- 无新 ctest target / 无测试计数锚点变化；旧测试/示例的 include 路径不改（兼容头保证）。
- 归档后：新 capability `ch-cpu-isa-contract` 的 `## Purpose` 手工同步（CLI archive 会写占位骨架），跑非 strict `openspec validate --specs` + `verify_openspec_purpose.sh`。

## 7. 迁移批次与验证（每批可独立全量构建 + 跑绿既有回归）

### 批 1（机械抽离 + 前移最小契约，行为零变化）

- 建 `core/stream_ports.h`、`core/payload_codec.h`、`core/channel_profile.h`（含 `ChCpuChannelProfile` 静态 `kOp*`）、`core/channel_adapter.h`；
  将旧头改为转发；旧根头 re-export 全局 `kChCpuOp*`。
- **前移** `core/isa_contract.h`（traits/payload 契约结构体/`IfIdPayloadT<Isa>`/编译期检查）与
  `riscv/rv32i_isa.h` 的 **traits、`riscv/rv32i_payloads.h`、`make_if_id`**（供批 1 的通用模板与别名编译）；
  泛化 `ChPcRegT`/`ChRegfileT`/`ChFetchUnitT`/`ChDataUnitT`；旧名保留为别名/转发；诊断 token 保留（文案不含 RV32I）。
- 验证：`verify_ch_cpu_no_cpu_dep.sh`（主路径 + `--self-test`）；构建（预算 token）+ `test_ch_cpu` + 编译负例/正例 + 示例 `tb_ch_riscv_mini`。
- 批 1 动手前留存当前 HEAD 的 **拍数基线**：`test_ch_cpu`、官方 8 片 `cycles`/`retired`（`test_ch_cpu_official_g1..g8 -s` 的 `INFO` 输出）、`tb_ch_riscv_mini` 的 `RESULT: checks=N`。

### 批 2（ISA 全量 hook + 通用 stage/Core + 兼容门面）

- 补全 `riscv/rv32i_isa.h` 其余 hook（execute/mem_req/mem_capture/mem_rsp_update/wb_decode/dest_*/key_*）、
  `riscv/rv32i_decoder.h`、`riscv/rv32i_alu.h`、`riscv/rv32i_csr.h`、`riscv/rv32i_exception.h`、`riscv/rv32i_mem_map.h`。
- 落 `core/hazard_unit.h`（双 valid）、`core/stages.h`、`core/pipeline_core.h`；落 `riscv/rv32i_compat.h` 门面；
  旧根头改为纯转发。验证同批 1 全量回归。

### 批 3（文档 / 登记 / 收口）

- 更新 `include/ch-cpu/AGENTS.md`：结构/职责/兼容契约 + 订正 `ChCpuPc` 职责表述（分支/JAL/JALR 目标解析在
  `ChExStage`）+ 关闭/改写「`ChCpuException` 未独立成组件」已知缺口（对应 `Rv32iExceptionUnit` ↔
  ADR-096 D3 `ChCpuException`，不改 ADR-096 正文）。
- 落 `scripts/verify_ch_cpu_no_cpu_dep.sh` 的 **C4**（`core/` 无 RV32I 专有标识/全局常量定义 + 正反例 `--self-test` 投毒）。
- 更新 `include/AGENTS.md`（目录说明）、`.rddf/checks/address-map-sites.tsv`（人工改指 `riscv/rv32i_mem_map.h`）、
  `.rddf/checks/input-port-required-registry.md`（旧名 + 新名）与 `scripts/lib/input_port_registry.py`
  别名识别（R1/R2/R3 三处：`header_of`/`port_owners` + `instantiation_names`/`instantiates`；
  自检入口 = `input_port_registry.py selftest-exemption` + `verify_input_port_required_registry.sh --self-test`）。
- 更新 ADR-097 审稿指针（审稿报告落 `.rddf/reviews/`）；**不修改 ADR-096 正文**。
- 归档后手工写 `ch-cpu-isa-contract` 的 `## Purpose`；跑非 strict `openspec validate --specs` + `verify_openspec_purpose.sh`。

## 8. 风险与待核对项（实施时逐条确认）

1. **EX ALU 子层次**：通用 `execute` 若用共享组合 helper（不再实例化 `ChCpuAlu` 子组件），需核对无测试/护栏/层次断言依赖 ALU 子 module 名；若需要，`Isa` 契约可增补 ALU 子组件类型契约（`Isa::Alu`）。
2. **抽 `Rv32iExceptionUnit`**：WB 内部层次改变；按 §2.4/§2.5 逐拍方程实现，`busy` 纯寄存器、`trap_redirect` 0 拍组合、写口 `consume` 门控；`ChWbStage` 门面非写拍 `tr_mepc_val`/`tr_mcause_val` 可能与旧实现不同（CSR 仅 `we=1` 消费，需确认无断言/行为依赖）。
3. **宽 payload 成本**：保留旧窄口 hazard 元数据路径（Core 不解包宽 payload）；不得因包装多出解包/重打包节点导致仿真明显变慢或行为拍数变化（V4 逐镜像 `cycles`/`retired` 对照）。
4. **`kChCpuOp*` / `mem_map` 移动**：旧 `ch_cpu_mem_map.h` / `ch_cpu_ports.h` / `ch_cpu_adapter.h` 仍须导出全部旧常量/全局名；`address-map-sites.tsv` 路径同步（人工，旧转发头存在会假绿）。
5. **`core/` RV32I 标识判据**：正则须区分 `Isa::kPcReset` 与全局 `kPcReset` 定义、`kCauseW` 与 `kCauseIllegal`；剥注释（+字符串）后判据 + 正反例作为 A1/A5 证据。
6. **输入端口登记表**：扩展 `input_port_registry.py` 别名识别（R1/R2 的 `header_of`/`port_owners` + R3 的 `instantiation_names`/`instantiates`）后先跑 `python3 scripts/lib/input_port_registry.py check` 与 `selftest-exemption`，再跑 `verify_input_port_required_registry.sh --self-test` 与 `verify_rst_n_wiring.sh`；确认未改测试的 per-TEST-CASE 匹配仍生效、新增 `*T` 行的 R3 指针有效。
7. **类改模板别名**：`typeid(*this).name()` 回落值变化；当前无 ch-cpu 层次化验收，若未来开层次化 RTL，模块名可能变（已登记）。

## 9. 验证命令（供实施批 1–3 执行；按仓规并发预算）

```bash
# 审计构建预算并发（不写死 -j；token 原文）
nice -n 10 cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"
```

```bash
# 既有行为判据（无需改用例）
./build/tests/test_ch_cpu
./build/examples/ch-riscv-mini/tb_ch_riscv_mini
# 官方 riscv-tests 8 片（按预算）；-s 输出 INFO 中的 cycles/retired 用于基线比对
./build/tests/test_ch_cpu_official_g1 -s
```

```bash
# 输入端口登记表判据（别名扩展后先单跑；按实施批 3）
python3 scripts/lib/input_port_registry.py check
python3 scripts/lib/input_port_registry.py selftest-exemption
bash scripts/verify_input_port_required_registry.sh --self-test
```

```bash
# 护栏（主路径 + 自检；按实施批 3）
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

> `test_ch_cpu_official_g1..g8` 为官方 riscv-tests 分片（40 个镜像）判据，按 `.rddf/checks/runtime-budget-registry.tsv`
> 的预算执行；本 change 不改变其拍数期望。拍数基线（V4 证据）在批 1 动手前记录，重构后逐镜像比对 `cycles`/`retired` 相等。
