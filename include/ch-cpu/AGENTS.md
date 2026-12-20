# include/ch-cpu — stream-native RV32I 微架构（ADR-096）

独立第二条 RV32I 微架构权威（与旧 `include/cpu/**` 并行，ADR-096 D1）：
**零 `#include` / 零链接符号依赖 `include/cpu/**`**（含传递闭包），全链路 `ch_stream`，
首期只做核逻辑（无 forwarding / 分支预测 / cache / 中断）。

- 设计权威：`docs/adr/ADR-096-ch-cpu-stream-native-packet-channel.md`
- 关联 change：`openspec/changes/ch-cpu-stream-native-2026-12/`
- 常驻护栏：`scripts/verify_ch_cpu_no_cpu_dep.sh`（零 `include/cpu`）· `scripts/verify_examples_ch_cpu_emit.sh`（示例 emit smoke）

## STRUCTURE

| 文件 | 职责 |
|---|---|
| `ch_cpu_mem_map.h` | 自有常量：复位 PC `0x8000_0000` · `mtvec` 复位 `0x8000_0100` · CSR 地址 · `tohost` `0x8001_0000` · `kChCpuOp*` |
| `ch_cpu_ports.h` | `ChCpuAddrFields` / `ChCpuDataFields` / `ChCpuRspFields` + payload 别名 + `ChCpuMasterPorts` / `ChCpuSlavePorts` + 模板参数编译期守卫（`ch_cpu_*_violation`） |
| `ch_cpu_adapter.h` | 无状态字段映射 + opcode 合法性判定（`master_forward_in/ready` · `master_reverse_out` · `master_stream_out/in` · `slave_*`） |
| `ch_cpu_decoder.h` | RV32I 解码（`illegal_reason` 4 态 + `sys_trap_kind` + 控制信号） |
| `ch_cpu_alu.h` | 组合 ALU（12 种运算 + 比较） |
| `ch_cpu_regfile.h` | 32×32 regfile（x0 硬零 + WB→ID 写透） |
| `ch_cpu_csr.h` | 9 CSR + WARL + 2 拍 trap 写序列（`mepc`→`mcause`） |
| `ch_cpu_pc.h` | PC / next-PC mux / 分支与 JAL·JALR 目标解析（EX） |
| `ch_cpu_payloads.h` / `ch_cpu_pack.h` | 级间 `StagePayload` bundles + 宽 payload 打包/解包 |
| `ch_cpu_stages.h` | IF / ID / EX / MEM / WB 5 个 stream stage + `ChCpuHazard`（纯 stall） |
| `ch_fetch_unit.h` | stream 版取指单元（I 腿 A/R；`fetch_err` 单拍脉冲） |
| `ch_data_unit.h` | stream 版访存单元（D 腿 A/DW/R；`data_err` 单拍脉冲；字节道/符号扩展/store 对齐） |
| `ch_cpu_core.h` | Core 顶层（5 stage + 前端 + hazard + 控制面 + 共享状态口 + 观测口） |

namespace 统一 `ch::ch_cpu`；头文件内禁 `using namespace`（ADR-096 D7 R2）。

## 地址布局

| 区 | 基址 | 说明 |
|---|---|---|
| I（取指） | `0x8000_0000` | 复位 PC = `kPcReset`；`mtvec` 复位 = `0x8000_0100` |
| D + `tohost` | `0x8001_0000` | 官方 riscv-tests `tohost` 在 D 区首字 |

常量独立定义于 `ch_cpu_mem_map.h`（不 include `include/cpu/riscv/rv32i_mem_map.h`），
登记 `.rddf/checks/address-map-sites.tsv`（`kind=definition`）。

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
- 只读 CSR 写同被忽略（不 trap），读回硬件值。非法 `funct3` / `OP_SYSTEM` 细分见 `ch_cpu_decoder.h` 与 ADR-096 D7 R8。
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

> 以下为 ADR-096 V3/V4/V6/V7 中**尚未闭合**的子项（已在本 change 验收报告
> `.rddf/reviews/ch-cpu-stream-native-2026-12-verify.md` 记为 partial）；后继批次逐项处理：

- **slave 模型 1 深 early-DW 暂存槽 + 孤儿 DW 观测脉冲**（D7 R6）：`tests/ch_cpu_tb.h` 与
  `examples/ch-riscv-mini/tb_ch_riscv_mini.cpp` 的共享 RAM slave 尚未实现「DW 先于 A 锁存
  / 异 tag A 或复位丢弃 + 单拍脉冲」。
- **`len!=0` / `last!=1` 运行期闭集拒收**（D5 L1）：当前 A/DW 生成侧恒 `len=0,last=1`，
  slave 侧端口面（`ChCpuSlavePorts`）未暴露 `last` 也不做该拒收；无负例测试。
- **半笔写 + 复位 / 多次未排空中途复位 tag 回绕上界用例**（D4/R3）缺测试。
- **`valid` 不组合依赖 `ready`**：已由 stage 结构保证（`out.valid` 只由 `v` / 状态决定），
  但缺 IR 拓扑/静态判据用例。
- **R7 共享 RAM 单拍 R 仲裁**：`tests/ch_cpu_tb.h` 两腿 R 通道可同拍各返回一笔（未实现
  「R 每拍至多一笔、跨腿按接受顺序」）；逐拍仲裁测试已覆盖 I 优先 + 同腿 R 顺序。
- **`ChCpuException` 组件**（D3 交付清单列出）：trap entry（`mepc`/`mcause`/`mtvec` 2 拍写序列）
  当前并入 `ChWbStage` 实现，未独立成组件。
- **`ChCpuRegfile` 无 `rst_n`**（D4「含状态单元必填 rst_n」）：架构寄存器不随复位清零（ISA 可接受），
  但未登记 `input-port-required-registry.md`。
- **`ChCpuCore::opcode_err` 首期恒 0**：核内部只生成合法 CPU profile opcode；master 表外
  opcode 本地消费/脉冲路径仅在 adapter 测试 DUT 中验证；封装层 `i_m/d_m.opcode_err` tie 0。

## 相关文档

- `docs/adr/ADR-096-ch-cpu-stream-native-packet-channel.md`（D1–D7 / V1–V8）
- `docs/usage_guide/`（通用 stream / PacketChannel 用法）
- `include/interconnect/canonical/packet_channel.h`（canonical PacketChannel 母版）
- `examples/ch-riscv-mini/AGENTS.md`（最小示例）
