# include/ch-cpu — stream-native RV32I 微架构（ADR-096 + ADR-097）

独立第二条 RV32I 微架构权威（与旧 `include/cpu/**` 并行，ADR-096 D1）：
**零 `#include` / 零链接符号依赖 `include/cpu/**`**（含传递闭包），全链路 `ch_stream`，
首期只做核逻辑（无 forwarding / 分支预测 / cache / 中断）。
ADR-097 起分层为 `core/`（ISA 无关通用微架构）+ `riscv/`（RV32I 适配器 + 兼容门面）；
旧 `include/ch-cpu/*.h` 根头保留为转发/兼容层。

- 设计权威：`docs/adr/ADR-096-ch-cpu-stream-native-packet-channel.md` · `docs/adr/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md`
- 关联 change：`openspec/changes/ch-cpu-stream-native-2026-12/`（已归档）· `openspec/changes/ch-cpu-isa-independent-core-2026-12/`
- 常驻护栏：`scripts/verify_ch_cpu_no_cpu_dep.sh`（零 `include/cpu` + C4 `core/` 无 RV32I 标识）· `scripts/verify_examples_ch_cpu_emit.sh`（示例 emit smoke）
- 审稿报告：`.rddf/reviews/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md`

## STRUCTURE（`core/` + `riscv/` + 根转发头）

### `core/` — ISA 无关通用微架构（模板；不得 include `riscv/**`）

| 文件 | 职责 |
|---|---|
| `core/stream_ports.h` | `StreamInPorts` / `StreamOutPorts` + `wire_stream` |
| `core/payload_codec.h` | `ch_cpu_zero` / `ch_cpu_pack` / `ch_cpu_unpack`（宽 payload） |
| `core/channel_profile.h` | `ChCpuAddrFields` / `ChCpuDataFields` / `ChCpuRspFields` + payload 别名 + `ChCpuMasterPorts` / `ChCpuSlavePorts` + `ChCpuChannelProfile::kOp*` + 宽度守卫（`ch_cpu_*_violation`） |
| `core/channel_adapter.h` | `ChCpuAdapter` 无状态字段映射 + opcode 合法性判定 |
| `core/mem_bridge.h` | `ChCpuMemBridge<AW,IDW,DW,SW,kWriteCapable>`：CPU-profile ↔ canonical MemMapped 单拍桥（映射真值表 · `norm`/`bad` · tag 回填 · 从端契约 · 响应合流 · 共享复位前提）|
| `core/isa_contract.h` | `Isa` 契约：`IfIdPayloadT<Isa>`、契约结构体、编译期下界检查 |
| `core/pc_reg.h` | `ChPcRegT<Isa>`：PC / next-PC mux（优先级 trap > branch > seq > hold） |
| `core/regfile.h` | `ChRegfileT<Isa>`：通用寄存器堆（x0 硬零 + WB→ID 写透，按 traits 配置） |
| `core/fetch_unit.h` | `ChFetchUnitT<Isa,AW,IDW,DW,SW>`：取指 FSM（I 腿 A/R；`fetch_err` 单拍脉冲） |
| `core/data_unit.h` | `ChDataUnitT<Isa,AW,IDW,DW,SW>`：访存 FSM（D 腿 A/DW/R；`data_err` 单拍脉冲） |
| `core/hazard_unit.h` | `ChHazardT<Isa>`：寄存器 RAW + 依赖键 RAW（MEM 侧 `mem_pending`/`mem_key_valid` 双 valid） |
| `core/stages.h` | `ChIfStageT`/`ChIdStageT`/`ChExStageT`/`ChMemStageT`/`ChWbStageT`（通用 stage 骨架 + ISA hook 接线） |
| `core/pipeline_core.h` | `ChCpuCoreT<Isa,AW,IDW,DW,SW>`：5 stage + 前端 + hazard + `Isa::SystemState` + `Isa::ExceptionUnit` 装配 |

### `riscv/` — RV32I 适配器与兼容门面

| 文件 | 职责 |
|---|---|
| `riscv/rv32i_isa.h` | `Rv32iIsa`：traits + 全部 hook 实现（decode/execute/mem/wb/hazard 元数据/make_if_id）；`IfIdPayload` 别名 |
| `riscv/rv32i_payloads.h` | RV32I 级间 `IdExPayload` / `ExMemPayload` / `MemWbPayload`（字段序/总宽不变） |
| `riscv/rv32i_mem_map.h` | RV32I 常量：复位 PC `0x8000_0000` · `mtvec` 复位 `0x8000_0100` · CSR 地址 · `tohost` `0x8001_0000` · 异常原因码 |
| `riscv/rv32i_decoder.h` | `rv32i_decode` 共享 helper + `ChCpuDecoder` 兼容组件（`illegal_reason` 4 态 + `sys_trap_kind`） |
| `riscv/rv32i_alu.h` | `kAlu*` + 组合 ALU helper（12 种运算 + 比较）+ `ChCpuAlu` 兼容组件 |
| `riscv/rv32i_csr.h` | `ChCpuCsr`（9 CSR + WARL + 2 拍 trap 写序列）+ `Rv32iSystemState` 通用口适配 |
| `riscv/rv32i_exception.h` | `Rv32iExceptionUnit`：trap entry 2 拍写序列状态机（`busy` 纯寄存器、`trap_redirect` 0 拍组合） |
| `riscv/rv32i_compat.h` | 旧 `ChCpu*` 别名（`ChCpuPc`/`ChCpuRegfile`/`ChIfStage`/`ChFetchUnit`/`ChDataUnit`/`ChCpuCore`）与旧端口门面（`ChIdStage`/`ChExStage`/`ChMemStage`/`ChWbStage`/`ChCpuHazard`） |

### 根转发头（旧 include 路径兼容，仅转发/再导出）

`ch_cpu_ports.h` · `ch_cpu_adapter.h` · `ch_cpu_pack.h` · `ch_cpu_payloads.h` · `ch_cpu_mem_map.h`
（`kChCpuOp*` 全局名唯一定义点，re-export 自 `ChCpuChannelProfile::kOp*`）· `ch_cpu_decoder.h` ·
`ch_cpu_alu.h` · `ch_cpu_regfile.h` · `ch_cpu_csr.h` · `ch_cpu_pc.h` · `ch_cpu_stages.h` ·
`ch_cpu_core.h` · `ch_fetch_unit.h` · `ch_data_unit.h`。

namespace 统一 `ch::ch_cpu`；头文件内禁 `using namespace`（ADR-096 D7 R2）。

## 内存桥 `ChCpuMemBridge`（ADR-098 D2 · 唯一跨族放开点）

> 设计权威 = `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md` D2 + V2；
> 实施形态 = `openspec/changes/ch-cpu-mem-bridge-2026-12/design.md`（端口面 / 状态机 / 手推表）。

- **落点**：`include/ch-cpu/core/mem_bridge.h` · namespace `ch::ch_cpu` ·
  `ChCpuMemBridge<AW, IDW, DW, SW, kWriteCapable>`（`kWriteCapable=false` = I 腿只读特化）。
- **端口面**：CPU 侧 = flat stream 端口（`a_in` / `dw.dw_in` / `r_out`，与 `ChCpuCoreT` 的
  `d_a` / `d_dw` / `d_r` 同形）；fabric 侧 = `canonical::MemMappedSlavePorts`（宿主 `__io` 内）。
  ⚠️ **I 腿不暴露 DW 输入**（`ChCpuBridgeDwPort<false, PDW>` 为空 ⇒ 端口面无 DW）。
- **映射真值表**（显式映射 · 禁按值透传 · 逐条登记于
  `.rddf/checks/interconnect-adapter-field-contracts.md` 的 `core:ch_cpu` 行）：
  `Get → rd_req` · `PutFull/PutPartial → wr_addr`（**先地址后数据**）· `DW → wr_beat` ·
  `rd_beat / wr_resp → R`。`rd_req.len = 0` · `burst = INCR` · `wr_beat.last = 1` 恒定。
- **`norm(resp, corrupt)`**：`resp == Okay && corrupt ⇒ SlaveErr`；其余原样；
  恒有 `bad == (status != Okay)`。
- **tag 回填**：`R.tag` = **桥锁存的 CPU 请求 tag** ⇒ **不得**透传下游 id
  （无 ID 协议恒回 0 ⇒ 透传即失配死锁）。
- **CPU-profile 从端契约**：A/DW 可同拍或先后（**early-DW 1 深槽**）；孤儿 DW
  （异 tag / 槽占又来 / 读在途 / 复位后）⇒ **丢弃 + `opcode_err` 单拍脉冲**；
  A 与 DW 同 tag 齐备**才**发下游写；`A.mask` 读须全 1、写须与 `DW.mask` 一致；
  `PutFull` 须 `DW.mask` 全 1（`PutPartial` 任意 mask）。
- **违例本地消费**（ADR-096 D7 R5）：表外 opcode / `len!=0` / `last!=1` / mask 违例 ⇒
  **不发起事务 · 不等 R · 不合成错误应答包** + `opcode_err` 寄存单拍脉冲（`& rst_n`）⇒
  空闲拍不误报。
- **响应合流**：读 / 写响应合流为单一 R；**固定优先级 `rd_beat` 优先**，`wr_resp` 进 1 深保持
  （读响应交付后的下一拍交付写响应）；空闲期 stray 响应被 `ready` 排空但**不误上送**。
- **响应 ready 的捕获窗口（对下游的显式前提）**：`rd_beat_ready` / `wr_resp_ready` **只在
  「可捕获（`kWaitR`）」或「空闲排空（`kIdle`）」时为 1**，其余拍恒 0 ⇒ fabric 保持 `valid`
  ⇒ 响应不被销毁 ⇒ ⚠️ **组合应答从端**（例：wishbone_classic 的 typ=0 ack）在**末拍
  `wr_beat` 握手同拍**给出的写响应 MUST 被 fabric **保持**（否则桥在 `kWaitR` 无超时死等）；
  读方向因 `MemMappedCore` 用寄存器 `act` 门控 `rd_beat_valid` ⇒ 结构上免疫。
- **失败形态**：`rd_beat.last != 1` ⇒ **显式失败应答**（`SlaveErr` · `bad=1` · `data=0` ·
  锁存 tag）+ `opcode_err`；**不静默拼接**。
- **复位**（ADR-098 D7）：与 SoC 共享**系统级同步 `rst_n`** ⇒ `rst_n=0` 期间 R `valid=0` +
  内部暂存清除；**不承诺**跨复位在途事务的区分。
- **非承诺**：多拍 / burst（`len != 0` 一律拒收）· 多 outstanding · 除本桥以外的跨族桥接 ·
  `ch-cache/**` · 不改 `ChCpuCore` / `ChCpuAdapter` 端口面。
- **判据**：`tests/test_ch_cpu_mem_bridge.cpp`（含双后端 parity）·
  字段契约 = `.rddf/checks/interconnect-adapter-field-contracts.md` ·
  `rst_n` 登记 = `.rddf/checks/input-port-required-registry.md`。

## 兼容契约（ADR-097 D3）

- 旧 14 个根头路径、旧类名、默认实例名、旧端口面/行为、旧常量（`kChCpuOp*`/`kAlu*`/`kCsr*`/`kPcReset`/
  `kMtvecReset*`/`kToHostAddr`/`kMstatusReset`/`kCause*`/`ChCpu{Addr,Data,Rsp}Fields`/`kChCpuDstWidth`/
  `ch_cpu_size_log2`/`ChCpu*Guard`/`ChCpuDecoderInst`/`ChCpuAluInst`/`chcpu_opcode_supported`/payload 类型）
  保持可用。
- 诊断 token 不变：`ch_cpu_sw_pow2_violation` · `ch_cpu_dw_width_violation` · `ch_cpu_idw_violation` ·
  `ch_cpu_core_sw4_violation`。
- 单源：`ChCpuDecoder`/`ChCpuAlu`/`ChCpuCsr` 与 `Rv32iIsa` hook 共用同一 helper；`ChWbStage` 门面把
  通用 trap 写口按 `tr_waddr` 分解回旧 `tr_mepc_*`/`tr_mcause_*`。
- `core/**` 判据（`verify_ch_cpu_no_cpu_dep.sh` C4）：禁止 RV32I 专有标识/全局常量定义（`Rv32i*`/
  `rv32i_*`、`ChCpuDecoder/Alu/Csr`、`kAlu*`、`kCsr*`、`kCauseIllegal/Breakpoint/EcallM`、`kMtvecReset*`、
  `kToHostAddr`、`kMstatusReset`、全局 `kPcReset`/`kChCpuOp*`）；允许 `Isa::kPcReset`/`Isa::kCauseW`/
  `trap_cause`/`ChCpuChannelProfile::kOp*`。

## 地址布局

| 区 | 基址 | 说明 |
|---|---|---|
| I（取指） | `0x8000_0000` | 复位 PC = `kPcReset`；`mtvec` 复位 = `0x8000_0100` |
| D + `tohost` | `0x8001_0000` | 官方 riscv-tests `tohost` 在 D 区首字 |

常量独立定义于 `riscv/rv32i_mem_map.h`（不 include `include/cpu/riscv/rv32i_mem_map.h`），
旧 `ch_cpu_mem_map.h` 转发并 re-export（含全局 `kChCpuOp*` 唯一定义点），
登记 `.rddf/checks/address-map-sites.tsv`（`kind=definition`，路径指向 `include/ch-cpu/riscv/rv32i_mem_map.h`）。

## 9 CSR 复位值 / WARL（手推期望 · 与 `tests/test_ch_cpu.cpp` 逐条对应）

| CSR | 地址 | 复位值 | 写语义 / WARL | 只读？ |
|---|---|---|---|---|
| `mstatus` | `0x300` | `0x0000_0080` | 可写（首期 trap 不更新 MIE/MPIE —— 延后，同旧线） | 否 |
| `mtvec` | `0x305` | `0x8000_0100` | 写掩 `0xFFFF_FFFC`（LOW 2 位恒 0；MODE={0}） | 否 |
| `mscratch` | `0x340` | `0` | 可写 | 否 |
| `mepc` | `0x341` | `0` | 写掩 `0xFFFF_FFFC`（低 2 位恒 0） | 否 |
| `mcause` | `0x342` | `0` | 可写 | 否 |
| `mtval` | `0x343` | `0` | 可写；**trap entry 不改写 `mtval`**（trap 写序列 = 2 拍：`mepc` → `mcause`） | 否 |
| `mhartid` | `0xF14` | `0` | 写忽略（不 trap） | 是 |
| `mcycle` | `0xB00` | `0` | 低 32 位每拍递增；写忽略（不 trap） | 是 |
| `minstret` | `0xB02` | `0` | 低 32 位 commit/退休拍递增；写忽略（不 trap） | 是 |

- 未实现 CSR 地址（不在上表 9 项内）：读回 0、写忽略、**不 trap**。
- 只读 CSR 写同被忽略（不 trap），读回硬件值。非法 `funct3` / `OP_SYSTEM` 细分见 `riscv/rv32i_decoder.h` 与 ADR-096 D7 R8。
- `MRET` 冻结（`illegal_reason=1`，不 trap）；`ECALL` `mcause=11` · `EBREAK` `mcause=3` · 其余非法 `mcause=2`。

## 未对齐访存（ADR-096 D7 R4 · 沿用旧线 ISA 语义）

- load：`LB`/`LBU` 用 `addr[1:0]` 选字节道；`LH`/`LHU` 用 `addr[1]` 选半字道（忽略 `addr[0]`）；`LW` 忽略 `addr[1:0]`；不 trap。
- store：`SB` 把 rs2 低 8 位左移 `8*addr[1:0]`；`SH` 数据左移 `8*addr[1:0]`（mask 按 `addr[1]` 取 `0011`/`1100`）；`SW` 整字；mask = `1<<offset` / `0011`/`1100` / `1111`。
- ⚠ **已知怪癖（逐字继承旧线）**：`SH @ addr[1:0]=1` 时 mask=`0011` 而数据左移 8 位 ⇒ 覆盖道与数据落道不一致（不修正；`tests/test_ch_cpu.cpp` 有判别性用例）。
- `A.addr` 发 ALU 字节地址原样（不强制低位置 0）；从端按 `addr[AW-1:2]` 索引字、按 `mask` 选道。
- 参数边界：RV32I 核与 `ChFetchUnit`/`ChDataUnit` 的 `static_assert(SW == 4)`；通用 `ChCpuAdapter` 保持参数化。

## 相邻访存无下降沿（语义定义）

「相邻访存无下降沿」= 连续两笔被接受的访存事务之间，`a_valid` 不得因为「等待第一笔 R」
而在接受第二笔之前出现不必要的 0 拍（单 outstanding 下第二笔仍须等第一笔完成，
但 `a_valid` 的撤销必须由「已握手」驱动，不得由 combo 依赖 `ready` 产生毛刺）。
组件级判据见 `tests/test_ch_cpu.cpp` 的共享 RAM 仲裁用例。

## 打包 / 运行

```bash
# 单元判据（lib 桶 · 单后端 interpreter）
./build/tests/test_ch_cpu
# 官方 riscv-tests 分片（8 片 · 每片独立二进制）
./build/tests/test_ch_cpu_official_g1
# 最小示例（默认 = 解释器路径 + RESULT: checks=N fails=0）
./build/examples/ch-riscv-mini/tb_ch_riscv_mini
# emit smoke（--emit-rtl --out <dir>；缺 --out exit 2）
./build/examples/ch-riscv-mini/tb_ch_riscv_mini --emit-rtl --out /tmp/ch_riscv_mini_rtl
```

## KNOWN LIMITATIONS（与 ADR-096 D5 L1–L7 同文）

| # | 首期边界 | 口径 |
|---|---|---|
| L1 | 单拍事务（`len = 0`，`last` 恒 1） | 无突发；运行期输入 `len!=0` / `last!=1` 闭集拒收（不发起事务 + 观测口），不静默截断；模板参数编译期 fail-closed |
| L2 | 无预取 | 性能非目标（不写拍数期望）；逐拍行为以测试为准 |
| L3 | 单 outstanding（I / D 两腿各自） | 不排队；`tag` = 每事务唯一递增值 + R 侧匹配（D4） |
| L4 | 响应错误仅观测口（`data_err` / `fetch_err`） | 即使核已有 trap，bus error 也不进 ISA（显式非承诺） |
| L5 | 组件/示例判据首期**单后端**（interpreter） | 显式偏离 ADR-093 D3 默认双后端门槛；残余风险：`--emit-rtl` smoke 不跑 Verilator lint ⇒ 位宽/产物缺陷（`WIDTHEXPAND` 类）首期无机器拦截；归位条件 = 后续批次以 `add_dual_backend_test` + `verilator_e2e` 标签补齐（前置 = `third_party/verilator` 子模块构建），归位时优先补 `ChCpuAdapter` 纯组合 parity + lint |
| L6 | 重定向无取消 | 已发出的旧请求会完成，响应按 tag / 地址匹配丢弃（依赖 fabric 必回响应） |
| L7 | 首期无 forwarding / 无分支预测 / 无 cache / 无中断 | 性能非目标；纯 hazard stall 保证语义；缺的部件归延后批次 |

其余显式非承诺：多 outstanding / 突发 / 预取 / 乱序 / 一致性 / CLINT / MMIO 外设 /
`MRET` / 与旧核逐拍或周期等价 / 双后端 parity / 顶层 A/DW/R 端口产品单元 /
直连 MemMapped L2 适配器（跨族桥接另立 ADR）/ 复用 `include/cpu` 任何头或常量。

## 调试 / 常见错误

- **硬件值不得参与 C++ 控制流**：`describe()` 在建图期执行；条件必须落在表达式里（`select` / `&` / `|`）。
- **`ch_in` 必须 `sim.set_input_value(port, 纯整数)`**；`io().X = value` 不会驱动输入端口。
- **`ch_cpu_pack`/`ch_cpu_unpack`** 用 `zext<W>(ch_uint<64>(0))` 避开 `ch_uint<W>(0)` 的 64 位夹取；
  递归 impl 避开 GCC ICE。
- **`out_valid_eff` 不得 & !flush**（否则 WB trap_flush → MEM out.valid → trap_start 组合环）。
- **`rst_n`** 必须由全部实例化点驱动（登记 `.rddf/checks/input-port-required-registry.md`）。
- **根 tests 不得 include examples/**（C3）⇒ 测试自带头 `tests/ch_cpu_tb.h`。

## stream_ready_ownership 覆盖结论（ADR-096 A6 · 显式）

- **R6（调用点判据）**：`SCAN_ROOTS = [samples, tests, examples]` 自动覆盖
  `examples/ch-riscv-mini/**` 与 `tests/test_ch_cpu*.cpp` / `tests/ch_cpu_tb.h`
  （ch-cpu 未使用 `stream_fifo` / `stream_queue` ⇒ R6 无命中项，不是遗漏）。
- **R8b（发现器面）**：**不纳入** `include/ch-cpu/**`。理由：R8b 的发现器
  （`scripts/lib/stream_ready_ownership.py::_iter_interconnect_stream_functions`）
  scope 锁定 `include/interconnect/**`（ADR-092 D3 的 L1/L2 协议适配器面）；
  ch-cpu 是独立 core 级 master、不是 interconnect 协议层（ADR-096 D1）。
  ⇒ 强制扩大到 ch-cpu 需另开 change 改发现器 + `--self-test`（本次显式不做）。
- **替代覆盖**：`include/ch-cpu/**` 的 ready 所有权由 V3 用例（`valid` 不组合依赖
  `ready`、反压保持、`rst_n=0` 期间 `a_valid=0`、R 丢弃陈旧 tag）+ 本 change 人工
  review 承担。⚠ 本结论不表示 R8b 对 ch-cpu 做了机判。

## 已知缺口（后继批次 · 显式登记）

> **2026-12-21 已收口**（change `ch-cpu-stream-native-gap-closure-2026-12`）：
> 下列 ADR-096 V3/V4/V6/V7 未闭合子项逐条闭合（指向可运行判据）。

- ✅ **slave 模型 early-DW 暂存槽 + 孤儿 DW 观测脉冲**（D7 R6）⇒ `tests/ch_cpu_tb.h`
  `SlaveState::on_dw_accept` / `on_a_accept` + `tests/test_ch_cpu.cpp`「V3 slave 模型」用例；
  示例 TB 同改（`examples/ch-riscv-mini/tb_ch_riscv_mini.cpp`）。
- ✅ **`len!=0` / `last!=1` 运行期闭集拒收**（D5 L1）⇒ `ChCpuAdapter::slave_forward_out`
  返回 `ch_bool` 拒收 + `s.a_valid`/`s.dw_valid` 门控（`tests/test_ch_cpu.cpp`「adapter 闭集拒收」；
  不扩端口面字段集）。
- ✅ **半笔写复位 / 多次未排空中途复位 tag 上界**（D4/R3）⇒ `ChCpuTb::reset()` 清 slave 状态
  （`pending`/`rsp`/`early`）+ 用例（`tests/test_ch_cpu.cpp`「半笔写复位」「复位后陈旧 R」）。
- ✅ **`valid` 不组合依赖 `ready`**（D3）⇒ `tests/test_ch_cpu.cpp`「valid 不组合依赖 ready」的
  lnode 组合 fanin 判据（正例节点清单 + 负例投毒 DUT）。
- ✅ **R7 共享 RAM 单拍 R 仲裁**（D7 R7）⇒ `tests/ch_cpu_tb.h` 跨腿全局 accept 序 + 每拍 ≤1 腿
  驱动 `r_valid`（`tests/test_ch_cpu.cpp` 仲裁直驱用例 + 示例 TB `RESULT` 判据）。
- ~~**`ChCpuException` 组件**~~ **已闭合（ADR-097）**：trap entry（`mepc`/`mcause`/`mtvec` 2 拍写序列）
  已由 `Rv32iExceptionUnit`（`riscv/rv32i_exception.h`）独立组件承载（对应 ADR-096 D3 的 `ChCpuException`），
  `ChWbStageT<Isa>` 经 `Isa::ExceptionUnit` 契约接入（不改 ADR-096 正文）。
- ✅ **`ChCpuRegfile` 无 `rst_n`** ⇒ 设计豁免（架构寄存器不随复位清零，ISA 可接受）登记于
  `.rddf/checks/input-port-required-registry.md` §「设计豁免（无 `rst_n` 端口）」。
- ✅ **`ChCpuCore::opcode_err` 首期恒 0** ⇒ 归下方 §「首期补充边界（非 D5）」登记。

## 首期补充边界（非 D5）

> 以下为**已登记的设计边界 / 豁免**（非 ADR-096 D5 L1–L7 原文；**不改** D5 表）。

- **`ChCpuRegfile`（`ChRegfileT<Isa>`）无 `rst_n`**：架构寄存器不随复位清零（ISA 可接受）⇒
  设计豁免，登记于 `.rddf/checks/input-port-required-registry.md` §「设计豁免（无 `rst_n` 端口）」；
  现状测试指针 = `tests/test_ch_cpu.cpp` 的 `ch-cpu V2 regfile` 用例。
- **`ChCpuCore::opcode_err` 首期恒 0**：核内部只生成合法 CPU profile opcode；master 表外
  opcode 本地消费/脉冲路径仅在 adapter 测试 DUT 中验证；封装层 `i_m/d_m.opcode_err` tie 0。
- **tag 实际值域**：`next_tag` / `inflight_tag` 为 `ch_uint<IDW>`（`IDW=4`，初值 1，4-bit 递增）
  ⇒ 实际序列 `1..15, 0, 1..`（= ADR-096 R3 公式值 mod 16）；值 0 为合法 tag 值（「无在途」
  由 `active` / `valid` 区分，不靠 tag 值）。详见 change `ch-cpu-stream-native-gap-closure-2026-12`
  的 `design.md` §4。

## 测试充分性收口（2026-12-22 · change `ch-cpu-test-gap-closure`）

> 纯补测 change（不新增功能、不改契约语义）；生产代码仅 1 处缺陷最小修复（D1，见下）。

- **P1 契约判据**（`tests/test_ch_cpu.cpp` / `tests/test_ch_cpu_mem_bridge.cpp`）：反压/握手保持（I/D A、
  D DW、`rsp_delay` 变体）· branch/trap 杀年轻 store/CSR 写 + trap 不退休（minstret 精确值 + MRET 冻结
  `obs_instret`）· 同拍 trap vs 年轻 taken branch（慢 load 排队构造）· `Rv32iExceptionUnit`/
  `Rv32iSystemState` 逐拍/映射直测 · CSR `mcycle`/`minstret` 递增/只读 + `csrrc`/`csrrwi/csrrsi/csrrci`
  微程序 · JALR 微程序做实（修正旧标题/常量自洽断言）· MemBridge +3 `DUAL_BACKEND_TEST_PAIR`
  （响应反压/单 outstanding、fabric 请求反压、各阶段 reset + stray 排空）。
- **P2 边界判据**：decoder 立即数/非法表 · ALU shamt/比较边界 · SB 四偏移 / LB·LBU 跨偏移 / LH·LHU /
  SH@3 / SH@1 怪癖 / SW 对齐 · Fetch/Data 组件直测 · IF/ID/EX/MEM/WB stage 直测（MEM phase0/1/2 + flush
  phase2 排空、WB consume 门控 + 兼容门面 `tr_*` 分解）· adapter helper / `ch_cpu_size_log2` ·
  非 Okay 错误状态全集 + 运行中复位 / 多次中途复位陈旧响应。
- **编译负例**：`tests/compile_fail/ch_cpu_isa_missing_{trait,hook,system_state}.cpp`（token `kXlen` /
  `wb_decode` / `SystemState`）+ 正例 `ChCpuCoreT<Rv32iIsa>` `describe()` 强制实例化。
- **缺陷修复（D1）**：`riscv/rv32i_decoder.h::csr_zimm` 原 `bits<4,0>(ins)` → `bits<19,15>(ins)`
  （CSR 立即数形式 zimm = `instr[19:15]`；依据 ADR-096 D3/D7 R8 + RV32I Zicsr）；回归 = decoder 表用例 +
  `V4 CSR 6 指令` 用例；设计记录 = `openspec/changes/ch-cpu-test-gap-closure/design.md` §8.1。
- **可达性记录**：trap 可观测点/「两场景」结构折叠、`ChMemStageT` phase 表、`tok_*` flush 现状、
  `trap_start` 单拍协议见 change `design.md` §1（不改 ADR-096/097 正文）。

## 相关文档

- `docs/adr/ADR-096-ch-cpu-stream-native-packet-channel.md`（D1–D7 / V1–V8）
- `docs/adr/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md`（D1–D5 / V1–V6 · ISA 无关内核与 RV32I 适配器）
- `.rddf/reviews/ADR-097-ch-cpu-isa-independent-microarchitecture-core.md`（审稿报告）
- `docs/usage_guide/`（通用 stream / PacketChannel 用法）
- `include/interconnect/canonical/packet_channel.h`（canonical PacketChannel 母版）
- `examples/ch-riscv-mini/AGENTS.md`（最小示例）
