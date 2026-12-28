# ADR-096 —— stream-native CPU 族（`include/ch-cpu`）：独立 stream-native RV32I 微架构 + canonical PacketChannel 对外总线面（首期）

- **Status**: **Accepted**（用户 2026-12-19 签批）
- **Date**: 2026-12-19
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-092 D2c（PacketChannel 母版）· ADR-093 D1/D2（适配器四象限 / 字段契约表）· ADR-094 §6.1（表外 opcode 闭集拒收）与 D3（`rst_n` 纪律 / 编译负例范式）· ADR-091 D3.1（Bundle 物理表示）· ADR-095 D1（示例轻量形态）· ADR-078（双产品线）· ADR-087/088（旧 stream-bus 并行轨）· ADR-042 D5（顶层端口平铺）
- **关联 change**: `openspec/changes/archive/2026-12-20-ch-cpu-stream-native-2026-12/`（**已归档**）· **补测/收口** = `openspec/changes/archive/2026-12-21-ch-cpu-stream-native-gap-closure-2026-12/`（**已归档**）
- **AC 映射**: change `ch-cpu-stream-native-2026-12` 的 A1–A8 ↔ 本 ADR §5 V1–V8 一一对应（见 proposal.md `## Acceptance`）
- **审稿指针**: `.rddf/reviews/ADR-096-ch-cpu-stream-native-packet-channel.md`
- **与既有 ADR / spec 关系**: 不修订 ADR-087/088/091/092/093/094；CPU profile 经 ADR-092 D2 的规范字段表机制**新增登记**（不扩展 ADR-094 §6.1 的协议 opcode 命名空间表）；与旧 stream-bus 产品线、既有 riscv-mini / riscv-full 产品线**并行**（冻结不动）。⚠ 与 `openspec/specs/rv32i-canonical-home/spec.md`（RV32I 微架构唯一权威在 `include/cpu/`）**冲突** —— 其 `## Purpose` 段与 Requirements 段**两处**都写了「唯一权威」⇒ 关联 change MUST 提 spec delta（收窄为旧产品线权威 + 新增 ch-cpu 独立 stream-native 权威条款；`## Purpose` 不随 delta 合并，须在归档后按 `docs/developer_guide/openspec-specs-guide.md` 手工同步），`verify_openspec_delta.sh` 绿。
- **用户裁决记录（2026-12-19）**: ① 第一次：CPU 对外总线面原生说 canonical PacketChannel（ADR-092 D2c）+ 新写核 + 与旧 stream-bus 并行。② 第二次（**本 ADR 当前方向，反转原 D1/D3/D4**）：`include/ch-cpu/**` **不得调用 `include/cpu/**` 任何设计**（零 include + 零类型/常量复用），重新基于 **Stream 接口**开发核逻辑；**范围 = 核逻辑优先**；**深度 = 全链路 stream**（级间 `ch_stream` 握手 + 对外 canonical PacketChannel + 模块间无隐式共享信号）；直接修订本 ADR。
- **实现先于 ADR 的裁定**: 工作树里「复用 `include/cpu` 流水线」版首期实现（`ch_data_unit.h` / `ch_fetch_unit.h` / `examples/ch-riscv-*` 等）随本次反转**作废**，须按本 ADR 重写（含删除 `examples/ch-riscv-full/` 及其登记行）；D2 的通道契约（`ch_cpu_ports.h` / `ch_cpu_adapter.h`）仍适用，但**须按 D2 必改项修正**（见 D2 末条）。以本 ADR 裁决为准。

---

## 1. 背景与问题

- 旧 RV32I 产品线（`examples/riscv-mini`、`examples/riscv-full`）基于 `include/cpu/**`（32 头 / 9577 行：pipeline 5 级 + stages + cache + riscv/CSR/exception/mem map/CLINT），总线面是旧 stream-bus / AXI / TCM，与通用互连层（ADR-092）的 canonical PacketChannel 不通。
- 用户裁决（2026-12-19）：新增 **`include/ch-cpu/**`** = RV32I **stream-native 独立微架构**（第二条实现）：不调用 `include/cpu/**` 任何设计；对外取指/访存走 canonical PacketChannel；与旧线**并行**（旧线冻结）。
- 原 ADR-096 草稿的「只读复用 `include/cpu` 流水线 + 换总线面」被用户否决（= 旧核套壳，不是独立产品线）⇒ 本版重写 D1/D3/D4，并保留仍适用的 D2（通道模型/profile/opcode）、D5（首期能力上限）、D6（验证与登记）。
- 要解决的问题：① **stream 微架构契约**（级间 `ch_stream` / 反压 / 气泡 / flush / redirect / trap / hazard / 共享状态）；② **核逻辑首期 IN/OUT 清单**；③ **RV32I ISA 语义等价的验收判据**（不能靠双后端 parity 或逐拍对照）；④ **「零 include/cpu」的机判**。

## 2. 决策

### 2.1 **D1** —— 定位与边界：第二条独立微架构权威，零 `include/cpu` 依赖

- `include/ch-cpu/**` = **RV32I stream-native 微架构的独立权威**（与旧 `include/cpu/**` 并行）；旧 `include/cpu/**` 仍是旧 riscv-mini/full 产品线权威，**冻结不动**（不改一行）；`include/axi4/**` 冻结。
- **硬口径（无白名单）**：`include/ch-cpu/**`、`examples/ch-riscv-mini/**`、新增 ch-cpu 测试 **零 `#include` / 零链接符号依赖 `include/cpu/**`**（含传递闭包）；不复用 `include/cpu` 的任何类型 / 常量 / 函数（含 `rv32i_mem_map.h` / `rv32i_asm_encode.h` 等纯 constexpr 头）；**禁止整文件复制旧核实现**（常量与 ISA 编码允许在 `include/ch-cpu/` 自有头**独立定义**，地址常量须登记 `.rddf/checks/address-map-sites.tsv`）。**机判 = 常驻护栏** `scripts/verify_ch_cpu_no_cpu_dep.sh`（带 `--self-test` 投毒必红 → 还原复绿；挂 `ci.yml` + `guard-reachability.md` 双向登记）：① 剥注释后匹配锚定到**路径边界**的 `cpu/` include（`(^\|[<"/])cpu/`，覆盖 `<...>` / 相对路径 / 续行），**必须豁免 `ch-cpu/`**（`ch-cpu/foo.h` 含 `cpu/` 子串，不得误报；self-test 须含「`#include "ch-cpu/…"` 合法 TU 不误报」正例 + 真 `#include "cpu/…"` 投毒负例）；② 对 `test_ch_cpu*` 与 `tb_ch_riscv_mini` 的构建产物 `.d` 依赖闭包断言不含 `include/cpu/**`。⚠ V1 的一次性 grep **不是**常驻判据。
- 可只读复用的通用库层：`include/interconnect/**`（canonical PacketChannel / 字段表）、`include/chlib/**`（`ch_stream` 及组合子）、`include/core/**`、`include/bundle/**`、`include/utils/**`。不得复用 `include/cpu/**`、`include/axi4/**`、`include/interconnect/proto/**`。
- CPU 是 **core 级 master，不是总线协议** ⇒ **不并入** `include/interconnect/proto/**`；CPU 侧不再套协议适配器。
- 并行轨：不替换、不包装旧 stream-bus 线（`EngineMS`/`FullAdapter`），不改既有 riscv-mini / riscv-full 产品线；回滚 = 删除新增目录与登记行，旧线零改动。
- 既有面零改动（基线 `83380118`）：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`src/**`、`include/chlib/**`、`include/core/**`、`include/bundle/**`。
- **spec 冲突处置**：`openspec/specs/rv32i-canonical-home/spec.md` 现有条款「RV32I 微架构唯一权威在 `include/cpu/`」与 ch-cpu 冲突 ⇒ 关联 change MUST 提 spec delta 收窄为旧产品线权威 + 新增 ch-cpu 条款（不直接改主 spec）。

### 2.2 **D2** —— 通道模型 / profile / opcode（PacketChannel 原生口径 · 保留）

- **三条单向通道 · 全显式通道模型**：**A**（请求，CPU→fabric：addr/size/len/mask/tag）· **DW**（写数据，CPU→fabric：data/mask/tag）· **R**（响应，fabric→CPU：data/mask/status/tag/bad）。各通道字段集 = 括号内 profile 字段 ∪ 强制规范字段；每通道独立 `ch_stream<Payload_c>`，`Payload_c` 带 canonical 强制规范字段 `dst` / `opcode` / `last`（`PacketChannelPayload`，ADR-092 D2c）。**`A.mask` 语义**：本事务字节道掩码（读 = 全 1；写 = 实际字节道，与 `DW.mask` 等值，二者由同一 mask 源生成、MUST 一致；不一致按契约违例观测）；`PutFull` / `PutPartial` 按该 mask 是否全 1 判定；R 的 `mask` 读字节道（读全 1 / 写为 0）—— 见 D2 末条真值表。
- **读数据并入 R**（不做独立 D 通道）：单 outstanding 下免去「数据拍 ↔ 状态拍」跨通道排序（ADR-092 D2c 的「各通道独立、禁止跨通道共享单 outstanding 锁」语义不因合并而破坏）。
- **profile 登记**：CPU memory-side PacketChannel profile（`ChCpuAddrFields` / `ChCpuDataFields` / `ChCpuRspFields`）字段行（字段 / 宽度 / 必填 / 编码）MUST 登记进 `.rddf/checks/interconnect-canonical-fields.md`；本 profile 与 TL-C / CHI profile **不可混接**（跨 profile 对接另立 ADR）。适配器侧的 tie / 生成 / 拒收逐项登记 `.rddf/checks/interconnect-adapter-field-contracts.md`（`last=1`、`len=0`、`size`、`dst` 生成、`bad = (status != Okay)` 关系等；PacketChannel payload 无 `corrupt` 字段，该字段仅属 MemMapped），**每条**绑定 `tests/` 真实 TEST_CASE 名 + 改错必红变异（ADR-093 D2 / ADR-094 D3）；若捕获测试名扫描面未覆盖 `tests/test_ch_cpu*.cpp`，同 change 扩展 `scripts/lib/interconnect_field_contracts.py::parse_test_case_names` 并 `--self-test`。
- **opcode 编码（遵循 ADR-094 §6.1 明文）**：`fields.h` 的 `kOp*` 常量**仅用于 MemMapped**，CPU 不复用；CPU profile 自有 A 通道 opcode 编码（**沿用 canonical 4-bit**，`kOpcodeWidth=4`）**0=Get / 1=PutFull / 2=PutPartial**（登记于规范字段表该 profile 的 `opcode` 行），支持集仅此 3 个；写事务按字节道全 1 / 非全 1 区分 PutFull / PutPartial；不自造协议命名空间，不引用 TL-C / CHI 编码。
- **表外 opcode 闭集拒收（PacketChannel 原生口径，不合成协议级错误包）**：按 ADR-094 §6.1 —— **master 侧**不发起总线事务（`valid` 门控为 0）+ 由使用组件按 **D7 R5 本地消费**（撤销请求/不等待 R/丢配对 DW）并输出**寄存单拍脉冲** `opcode_err`（`& rst_n`）；**slave 侧**丢弃 + 观测口（不阻塞其他通道）。**不适用 ADR-094 §6.4 的错误应答表**（该表明文仅 MemMapped、PacketChannel 不在表内）。
- **`ChCpuAdapter` = 无状态字段映射 + opcode 合法性判定**（返回 `ch_bool` 判定信号）：平铺端口面（`ChCpuMasterPorts` / `ChCpuSlavePorts`）↔ `ch_stream<Payload_c>` 的逐字段接线 + 合法性判定；不持有拒收状态机、不承诺 Denied 应答 / DW 排空；拒收动作由**使用该端口的组件**承担。`opcode_err`（`ch_out`）MUST 由使用组件在 build 后 `<<=` 驱动（以 adapter 返回信号为驱动源，**不得悬空**）。
- **保留版 `ch_cpu_adapter.h` / `ch_cpu_ports.h` 必改项**（随重写一并修正，ADR 裁定而非可选）：① 删 `slave_reverse_in` 的「应答 Denied」旧注释（与 D2 不合成错误包冲突）；② master 侧拒收按 **D7 R5 本地消费**（`a_valid & !opcode_ok` 撤销请求、推进 FSM、不等 R、丢配对 DW；`master_forward_ready` 按本地消费语义接线）+ `opcode_err` 由使用组件寄存为**单拍脉冲**（`& rst_n`；空闲拍不得误报）；③ slave 侧闭集拒收须有真实接线落点（使用组件对表外 opcode 门控 `a_ready`/`dw_ready`/`r_valid` 以丢弃 + 置观测口）；④ 用自有 opcode 常量 `kChCpuOpGet=0 / kChCpuOpPutFull=1 / kChCpuOpPutPartial=2`（ch-cpu 自有头）替代 `kDefaultOpcodeMask`（不引用 `fields.h` 的 `kOp*`）；⑤ 在 ADR 钉死 `bad` 与 `status` 真值表：写事务读数据为 0、`mask` 读全 1 / 写实际掩码；`bad=1` ⟺ 错误响应（`status != Okay`）；`DecErr` / `SlaveErr` / `Denied` 与 `r_bad` 的映射由 CPU profile 登记表给出并逐条绑定测试。
- **模板参数编译期 fail-closed**：`SW` 为 2 的幂、`DW == 8*SW`、`IDW >= 1`（`static_assert`），**每条带固定诊断 token**；V2 须配**编译负例 TU + 固定诊断子串断言 + 正例对照**（范式同 ADR-094 D3；删掉 `static_assert` 必须转红）。
- **与护栏 `verify_interconnect_protocol_isolation.sh` R3 的联动**：该护栏按字段契约表「协议」列派生的集合要求 `include/interconnect/proto/<p>/` 目录存在；CPU 是 core 级 master、D1 禁止建 `proto/ch_cpu` 目录 ⇒ 必须在 `scripts/lib/interconnect_protocol_isolation.py` 增设「core 级 master 端口面（无 `proto/` 目录）」显式类别并补 `--self-test` 投毒（**不得**建空 `proto/ch_cpu/` 目录迎合护栏）。

### 2.3 **D3** —— 首期交付物与核逻辑范围（核逻辑优先 · 重写）

- 首期交付 = **独立 stream-native RV32I 5-stage 核（全链路 stream）+ 模块 + 标量通道面/适配器 + 1 个最小示例**：
  - 5 个 stream stage（IF / ID / EX / MEM / WB）+ 顶层流水线；
  - `ChCpuDecoder`（**唯一权威**：含 4 态 `illegal_reason` + `sys_trap_kind`）· `ChCpuAlu` · `ChCpuRegfile` · `ChCpuHazard`（纯 stall 版）· `ChCpuCsr`（9 寄存器 + WARL）· `ChCpuException`（trap entry）· **`ChCpuPc`（ch-cpu 自有：PC / next-PC mux / 分支与 JAL/JALR 目标解析，分支在 EX 级解析）** · load 车道/符号扩展逻辑 · **store 数据对齐（核内按 `addr[1:0]` 左移 + 按 `mask` 分 `PutFull` / `PutPartial`）** · 核内 mem-map 常量（ch-cpu 自有头，登记 `address-map-sites.tsv`）；
  - `ChFetchUnit` / `ChDataUnit`（**stream 版**：I 腿 A/R、D 腿 A/DW/R；A/DW/R 走 canonical PacketChannel，内部侧走 `ch_stream`）；
  - `ChCpuPorts`（`ChCpuMasterPorts` / `ChCpuSlavePorts`）与 `ChCpuAdapter`（D2 条文 + 必改项）。
- **首期 OUT（延后批次，不进首期验收）**：cache（i/d sync/async）/ CLINT / `address_decoder`（MMIO 外设）/ TCM / branch predictor 系列 / 中断（`mtip/meip` 源）/ 多 outstanding / 突发 / 预取 / 顶层 A/DW/R 端口产品单元 / 双后端 parity / 与旧核的逐拍微架构等价 / 转发（forwarding）/ 分支预测。
- **首期 CSR/特权最小集**：非法 opcode trap（reason 4 态 + 优先级）· ECALL / EBREAK trap · CSR 6 条指令 + 9 个 CSR（`mstatus` / `mtvec` / `mepc` / `mcause` / `mscratch` / `mhartid` / `mcycle` 低 32 / `minstret` 低 32 / `mtval`（ISA 语义取旧线登记值、**不 include 其头**））· `FENCE` = NOP · `WFI` = NOP；**`MRET` 与中断不在首期**（`MRET` 归 reason=1 已知未实现冻结，沿用旧线口径；中断端口 tie 0/不暴露）。9 CSR 的**复位值 / WARL 掩码**（含 `mtvec` 初值 / `mepc` 低 2 位）MUST 在 `include/ch-cpu/AGENTS.md` 给出**逐项表**并与测试逐条对应（手推期望，不得抄仿真输出）；缺表 ⇒ V3 不通过。
- **关键时序契约（须在组件头注释 + V3/V4 用例中钉死）**：
  - **复位 PC = `0x8000_0000`**；`mtvec` 复位值 / `mepc` WARL 掩码按上方 CSR 表；
  - **store 对齐责任方 = 核内**（左移对齐 + `mask` 产生 `PutFull`/`PutPartial`）；从端以 `ch_mem`（无字节写使能）做**字节道 RMW** 的时序由示例 slave 契约写明（`sread`/`aread` 选型与拍序，并遵守根 `AGENTS.md` 的 T2/T5/T6 时序不变量指针）；
  - **`ChCpuRegfile` WB → ID 同拍写透**规则要写死（有写透 ⇒ hazard 不必因 WB 停；无写透 ⇒ 必须停并列入 `ChCpuHazard` stall 条件）；
  - **`ChCpuCsr` 读写级**（读在 ID / 写在 WB）与单写口仲裁：trap entry 写与更老 CSR 指令写**不得静默丢弃**（后者冲突 ⇒ 显式 stall / 排空，不得沿用旧核「丢写不补偿」口径）；trap entry 只在最老未提交级执行（D4）。
- **首期示例 = 1 个**：`examples/ch-riscv-mini`（新核 + 点对点 PacketChannel slave，最小可运行）；`examples/ch-riscv-full` **取消**（新核只有一条 stream 流水线，无 mini/full 之分；full 线特性属 cache 等延后批次）。
  - **示例目录形态**（对齐 ADR-095 D1，**零护栏脚本改动**）：设计头直接放 `examples/ch-riscv-mini/ch_riscv_mini_top.h`（**不建 `src/` 子目录**），TB `tb_ch_riscv_mini.cpp`；避免撞 `verify_no_duplicate_rv32i_headers.sh` C1b（`examples/**/src/` 未登记 marker 即判红；`.non-product-lines` 不在 C1b 判据内）。若确需 `src/` ⇒ 须同 change 给 C1b 增加 `.non-product-lines` 识别并 `--self-test`。
  - **存储拓扑 / 地址布局**：**钉死单一平坦 RAM slave**（覆盖 `0x8000_0000` 与 `0x8001_0000` 两区；I/D 两腿接同一 slave）；官方套件镜像沿用**双 TCM 布局**（代码 `0x8000_0000`、`.tohost` / 数据 `0x8001_0000`，见 `examples/riscv-mini/tests/riscv-tests/PROVENANCE.md` §2.2）⇒ 示例/测试 harness MUST 按该布局映射两侧地址；**`tohost` 观测点** = 对 `0x8001_0000` 的 store 事件（地址 + 数据）。
  - **跨线测试资产依赖**：官方镜像（40 个，`examples/riscv-mini/tests/riscv-tests/images/`）为**复用既有资产**（CI 无 RISC-V 工具链，见 PROVENANCE §5）⇒ 在 D6 / `product-lines.md` 登记该依赖，不重建镜像。
- **对外边界统一口径**：顶层端口 = D2 的平铺标量通道面（`ChCpuMasterPorts`，ADR-042 D5）↔ `ChCpuAdapter` ↔ 内部 `ch_stream`；不保留两套并行口径（不做「核内 stream 再打回标量再回 stream」的套壳）。
- **端到端链路**：至少一条 Core 内部 `ch_stream` → `ChCpuAdapter` → 顶层平铺标量端口 → TB slave（含反压）作为 CTest 判据（D7 R1：slave 由示例 TB/父层装配，不在 `ch_riscv_mini_top.h` 内）；另可加 Core↔stream slave 直连（canonical `ch_stream`）的组件级用例。
- 示例内 slave 为**接线演示**（非权威；不得复制进产品代码）；示例断言 MUST 用精确期望（手推），不得用宽窗表达式；不得留死寄存器（Zero-Debt）。

### 2.4 **D4** —— 全链路 stream 微架构契约（重写）

- **数据面 = `ch_stream`**：每个流水级是独立 `Component`；**端口清单** = 级间数据面入/出**各 1 条 `ch_stream<StagePayload>`** + 显式声明的前端流（IF↔`ChFetchUnit` I 腿、MEM↔`ChDataUnit` D 腿）+ 共享状态读写口（ID 读 regfile/CSR、WB 写 regfile/CSR，各为显式 `ch_in/ch_out`）+ 带外控制口（D4 下一节）。**不做「输入/输出各一」的简化**——其余边一律显式声明，不得隐式。payload 为 `bundle_base` + `CH_BUNDLE_FIELDS_T`（ADR-091 D3.1）；**禁止 `ch_reg<Bundle>` 直接存储**（用字段级 reg 或 `serialize`/`deserialize` 为 `ch_uint<W>`）。**级间无隐式共享信号**：跨模块只走声明的 `ch_in/ch_out` 或 `ch_stream`；禁止父层读写子模块内部 `ch_reg`。
- **握手语义**：`valid & ready` 同拍转移；`valid && !ready` 期间 payload 保持稳定；`valid=0` = 空槽（气泡）；不丢拍 / 不重复拍；每个 stage 内为组合 + 显式 `ch_reg` 状态；不得出现组合环。**流纪律：`valid` 不得组合依赖 `ready`**（只允许 `ready` 组合依赖下游 `ready`/上游 `valid`，或独立寄存）。
- **级别间缓冲（禁 chlib pipe）**：若需要级间寄存槽 ⇒ 用 `include/ch-cpu/` **自有可 flush 1 深槽**（字段级 `ch_reg` 或 pack/unpack 为 `ch_uint<W>`，带 `flush`/`rst_n` 同步清空）。**禁止**用 `stream_m2s_pipe` / `stream_s2m_pipe` / `stream_half_pipe` 作级间缓冲（三者均无 `rst_n`/`flush`，会跨 flush/reset 复活被 kill 的 token）；**禁止**为加 flush 改 `include/chlib/**`（V1 冻结面）。`ready` 组合贯通须证明无环（IR 拓扑排序 + 反压测试），并**只**在 flush/reset 拍门控**被杀边界的输出 `valid`（`valid & !kill`）或接收侧 `ready` / 装载使能**；触发 flush 的较老级自身推进 `ready`（`branch_flush` 下的 EX→MEM、`trap_flush` 下的 MEM→WB）MUST NOT 被该 `flush` 拉低（否则触发 token 无法离开 ⇒ 活锁）。
- **反压**：反压 = `ready` 链（`ch_stream` 标准握手；ready 单一驱动，`<<=` 数据流边、禁止 `=` 重绑定，ADR-054/055）；hazard stall 必须以**显式反压**（拉低 ready / 注入气泡）实现，**不得**用跨级隐式共享 stall 信号。
- **控制面（不是 stream · 只走带外显式端口，删「或 payload sideband 字段」）**：`branch_flush` / `trap` / `redirect` / `commit` 事件 = **显式单拍同步控制端口**。**采用方案 A（精确按序 trap）**：分支在 **EX** 解析（`branch_flush` 杀 IF/ID 及前端在途 token）；异常条件在 **ID** 由 `ChCpuDecoder` 识别并随 token 携带，**trap entry 只在最老未提交级（MEM/WB）执行**（`trap_flush` 杀全部更年轻级、写 `mepc`/`mcause`、重定向 `mtvec`）；同拍优先级 **`trap > branch_flush > stall`**（更老 trap 杀同拍年轻分支；年轻分支不得杀更老 trap）。真值表（逐事件列源级 / 目的级 / kill 域 / 与握手同拍优先级）：

  | 事件 | 源级 | kill 域（清零 valid / 注入气泡） | 同拍优先级 |
  |---|---|---|---|
  | `branch_flush` | EX（taken branch / JAL / JALR） | IF、ID 及更年轻 token + IF↔Fetch 在途标记 | 低于 `trap`、高于 `stall` |
  | `trap_flush` | MEM/WB（最老未提交 trap token） | **严格更年轻于 trap token 所在级**：trap 在 MEM（WB 空）⇒ IF/ID/EX；trap 在 WB ⇒ IF/ID/EX/MEM；+ 前端在途 | 最高 |
  | `commit` | WB（非 trap 且存活的 token） | 无（只门控 regfile/CSR 写使能） | 与握手同拍 |

  **被 kill 的 token 的 regfile / CSR / 内存 store 写使能 MUST 由 kill 组合门控为 0**（不得修改任何架构状态）。**不得**把控制面做成流（反压时随流阻塞 ⇒ 无法旁路杀年轻级），也不得走流外共享寄存器。
- **hazard / forwarding**：首期**不做 forwarding**（性能非目标）；RAW/load-use/CSR RAW/结构冲突通过显式 stall 反压保证语义；旧 `rv32i-data-forwarding` 的距离矩阵**不继承**（只继承 RV32I ISA 可观测语义，不继承旧微架构拍数/阶段时序）。
- **共享架构状态**：regfile / CSR 是**显式组件**（显式端口 + 读/写口时序契约，如 ID 读 / WB 写；写透规则与仲裁见 D3）；禁止父层持有它们的内部寄存器当隐式旁路。
- **复位与陈旧响应契约**：含状态单元必填 `rst_n`（组件根级，不进端口结构体）；复位清空流水线/级间 token/缓冲（不复活，不交付半截响应），**flush 边界 = 本核自身状态**（不声称清 fabric 在途事务）。A/DW 的 `tag` = 每事务唯一递增值；tag 寄存器 + `next_tag` 带**上电初值**、**不随 `rst_n` 清零**（复位保持、下次事务递增），**`rst_n=0` 期间 `a_valid`/`dw_valid` = 0**。tag 安全性依赖 **单 outstanding + 同腿响应有序 + 已收请求不丢**（**不是**「fabric 反压」）；回绕上界：单腿每次未排空中途复位最多遗留 1 笔旧响应 ⇒ 累计遗留数须在 `2^IDW` 回绕前排空（首期 `IDW=4`，V3 须有用例覆盖多次未排空中途复位的上界论证）。R 接收 MUST 匹配 `r_tag == 当前在途 tag`（不匹配 ⇒ 丢弃，等待态 `r_ready` 保持 1 排空）；DW tag = 同事务 A tag；fabric MUST 回显请求 tag。
- **半笔写（A 已握手、DW 未握手）与复位契约（采用方案 A · 保留 A/DW 通道解耦）**：写入必须 **A 与 DW 同 tag 齐备** 才在从端提交；从端对**孤儿 A**（旧 tag 有 A 无 DW，随后收到同腿新 tag 请求）MUST **显式丢弃 + 观测口**（不得阻塞后续事务、不得用新 DW 写入旧 A 地址），或随核复位窗口清空半笔写缓冲。核侧契约：复位后首笔写使用新 tag，`rst_n=0` 期间不拉 `a_valid`/`dw_valid`。V3 必须含「A→(无 DW)→复位→新写」用例：不死锁、不写错地址。
- **取指 / 访存前端（stream 版）**：旧流水线专用时序（`data_ready = !data_req | kCool`、`data = ready + 1`、`instr_ready` 单拍脉冲）**不再作为契约**（属旧微架构）；新前端按 `ch_stream` 握手 + PacketChannel 单拍契约定义，含显式 `req_valid` / `primed` 状态位；**任意地址（含 0，如 `JAL x0,0`）可发起取指**；重定向后旧响应按 tag/地址匹配作废。
- **标量侧稳定性**：`a_opcode` 等端口须保持稳定至对应通道（A / DW）握手完成。
- **端口驱动纪律**：新增 `ch_in` 端口在**全部**实例化点显式驱动；每个 `ch_out` 无条件驱动（悬空输出是缺陷）；新增输入端口登记 `.rddf/checks/input-port-required-registry.md`（带判别性用例指针）。

### 2.5 **D5** —— 首期能力上限与显式非承诺

| # | 首期边界 | 口径 |
|---|---|---|
| L1 | 单拍事务（`len = 0`，`last` 恒 1） | 无突发；运行期输入 `len!=0` / `last!=1` **闭集拒收**（不发起事务 + 观测口），不静默截断；模板参数编译期 fail-closed |
| L2 | 无预取 | 性能非目标（不写拍数期望）；逐拍行为以测试为准 |
| L3 | 单 outstanding（I / D 两腿各自） | 不排队；`tag` = 每事务唯一递增值 + R 侧匹配（D4） |
| L4 | 响应错误仅观测口（`data_err` / `fetch_err`） | **即使核已有 trap，bus error 也不进 ISA**（显式非承诺） |
| L5 | 组件/示例判据首期**单后端**（interpreter） | **显式偏离 ADR-093 D3 默认双后端门槛**（**2026-12-28 实测：归位条件至今未兑现** —— `tests/test_ch_cpu.cpp` 的 `DUAL_BACKEND_TEST_PAIR(` 调用数 = **0**）；残余风险：`--emit-rtl` smoke 不跑 Verilator lint ⇒ 位宽/产物缺陷（`WIDTHEXPAND` 类）首期无机器拦截；归位条件 = 后续批次以 `add_dual_backend_test` + `verilator_e2e` 标签补齐（前置 = `third_party/verilator` 子模块构建），归位时优先补 `ChCpuAdapter` 纯组合 parity + lint |
| L6 | 重定向无取消 | 已发出的旧请求会完成，响应按 tag / 地址匹配丢弃（依赖 fabric 必回响应） |
| L7 | 首期无 forwarding / 无分支预测 / 无 cache / 无中断 | 性能非目标；纯 hazard stall 保证语义；缺的部件归延后批次 |

**明确非承诺**（不进首期验收）：多 outstanding / 突发 / 预取 / 乱序 / 一致性 / cache / CLINT / MMIO 外设 / 中断 / `MRET` / 与旧核逐拍或周期等价 / 双后端 parity / 顶层 A/DW/R 端口产品单元 / 直连 MemMapped L2 适配器（跨族桥接另立 ADR）/ 复用 `include/cpu` 任何头或常量。

### 2.6 **D6** —— 验证与登记

- **单元测试**：`tests/test_ch_cpu.cpp`（及必要的 `tests/test_ch_cpu_*.cpp`）进 CTest（lib 桶），手推期望值 + 显式 PASS/FAIL；覆盖 D2/D4/D5 的契约（具体见 V3）。
- **ISA 级验收**：新核跑官方 riscv-tests `rv32ui-p-*`（40 个；`tohost==1` PASS / `tohost==TESTNUM|1` FAIL 协议同上游；负向对照必须如实失败；排除项沿用 `PROVENANCE.md` 口径）+ 手推 micro-programs（见 V4）。**复用既有镜像资产** `examples/riscv-mini/tests/riscv-tests/images/`（跨线测试资产依赖，登记 `product-lines.md`）；**分片编排照 `test_rv32i_official_suite.cpp` 先例**（旧核 40 个 ≈7 min 超过 300 s 上限 ⇒ 拆独立二进制；新核无 forwarding 且每指令走 PacketChannel 往返 ⇒ 拍数更多 ⇒ 首期即按实测拍数分片，分片数与 `kMaxCycles` / TIMEOUT 据实测登记 `.rddf/checks/runtime-budget-registry.tsv`）。
- **最小示例**（形态沿用 ADR-095 轻量口径，不做 `.verif`/`.sv` 产品面四件套）：仅 `examples/ch-riscv-mini`（设计头 `ch_riscv_mini_top.h` 直接在示例目录、不建 `src/`，见 D3）—— 进 `examples/CMakeLists.txt` 的 **`CH_TRACKED_EXAMPLE_TARGETS`** + `examples/.non-product-lines` + `.rddf/checks/examples-rtl-sim-exclusions.tsv`（`reason` / `return_condition` 齐全）；`tb_*.cpp` 是 main 程序（**禁止** `TEST_CASE` / `tests/` 子目录）；输出 `RESULT: checks=N fails=0`（失败非零退出）。
- **emit CLI 契约（同 ADR-095 D1）**：用 `include/rtl_emit/cli.h` 的 `strip_mode_flags` + `require_out_dir` + `run_emit_cli`；**缺 `--out` ⇒ exit 2**（禁止 `--out rtl_out` 自动兜底）；**emit smoke 单一机器载体**：新增 `scripts/verify_examples_ch_cpu_emit.sh`（循环示例 `--emit-rtl --out <tmpdir>`：exit 0 + 产物存在；缺 `--out` 断言 exit 2；`--self-test` 投毒必红 → 还原复绿），挂 `.github/workflows/ci.yml` + `.rddf/checks/guard-reachability.md` 双向登记。
- **零 `include/cpu` 常驻护栏**：新增 `scripts/verify_ch_cpu_no_cpu_dep.sh`（D1 判据；`--self-test` 投毒必红 → 还原复绿），同挂 `ci.yml` + `guard-reachability.md` 双向登记。⇒ 本 change 新增 **2** 条护栏 ⇒ 根 `AGENTS.md` 护栏索引计数 **61→63** 并补 2 行；若扩 `parse_test_case_names` 则同步 R3 文案与 self-test 投毒自证。
- **护栏既有脚本联动**：`interconnect_protocol_isolation.py` R3 增核心级 master 类别 + self-test（D2）；`verify_no_duplicate_rv32i_headers.sh` C1b 由 D3 目录形态（无 `src/`）规避、**不需改脚本**；`stream_ready_ownership.py` 的 R6 `SCAN_ROOTS`（`samples/tests/examples`）与 R8b 发现器（当前仅 `include/interconnect/**`）是两套面 —— V6 须**显式**给出 `include/ch-cpu/**` 是否纳入的结论（纳入需改 R8b 发现器 + self-test；不纳入写明豁免理由）；若出现 `ch_in<ch_uint<4>> strbe` 类端口，同步登记「写入放大」类到 `input-port-required-registry.md`。
- **登记 / 簿记**：`tests/CMakeLists.txt`；根 `AGENTS.md` 测试锚点（`CTEST_TOTAL` 等）与 Test counts 快照；`examples/CMakeLists.txt`（`add_subdirectory` + `CH_TRACKED_EXAMPLE_TARGETS` + 头部计数注释）；`include/AGENTS.md`；`include/ch-cpu/AGENTS.md`（9 CSR 复位/WARL 表 + KNOWN LIMITATIONS 与 D5 同文）；`examples/ch-riscv-mini/AGENTS.md`；`.rddf/checks/product-lines.md`（含跨线镜像资产依赖）；`.rddf/checks/runtime-budget-registry.tsv`；`.rddf/checks/address-map-sites.tsv`；本 ADR 编号互引；`openspec/specs/rv32i-canonical-home/spec.md` 的 spec delta（**归档后手工同步 `## Purpose`**）。
- **禁止当正确性证据**：双后端 parity / 新旧核逐拍或周期等价（旧核 parity 对同构缺陷结构性失明；新架构拍数本就不同）；新老对照只允许架构终态 / 提交序列（可选）。

### 2.7 **D7** —— 口径补全（8 条裁决 · 2026-12-19 · metis gap 闭合）

补齐 D1–D6 未钉死、但 V3/V4 手推期望必需的口径（**不改 D1–D6 方向**）：

- **R1 adapter 放置与核端口形态**：**分层**：① 流水线级间 = `ch_stream<StagePayload>`（D4，不是总线 payload）；② `ChFetchUnit`/`ChDataUnit` 外侧至 Core 边界的 I/D 两腿 = `ch_stream<PacketChannelPayload>`（canonical A/DW/R 三通道）；③ **顶层封装** `examples/ch-riscv-mini/ch_riscv_mini_top.h` = Core + `ChCpuAdapter`（每腿一份：stream↔平铺标量），**对外端口 = 平铺标量**（`ChCpuMasterPorts` 的 I 腿 + D 腿两套 + `rst_n` + `fetch_err`/`data_err` 等观测口；ADR-042 D5）；**平坦 RAM slave 由示例 TB / 父层装配（不在 `ch_riscv_mini_top.h` 内）**（同 ADR-095 D1 的 `tilelink_c_example_top.h` 形态：设计头顶层不内嵌 slave，TB 驱动/响应）。`ChCpuAdapter` **仅在封装层出现**（不在 Core 内、不在 stage 间）；禁止「stream→标量→stream」双层转换。
- **R2 namespace**：新族全部公开头统一 `namespace ch::ch_cpu`（与旧线 `riscv::` / `ch::chlib` 隔离；保留版 `ch_cpu_ports.h`/`ch_cpu_adapter.h` 的 `namespace ch::cpu` 同样须按本裁决改名为 `ch::ch_cpu`，`ch::cpu` 随本 change 全头改名消亡）；**头文件内禁止 `using namespace`**（测试可显式 `using` 声明；V3 有 grep 判据 + 独立编译探针）。
- **R3 `next_tag` 上电初值 = 1（每腿独立计数）**：I / D 两腿各自一个 `next_tag`；该腿第 n 笔事务（n ≥ 1）`tag = n mod 2^IDW`（等价于 `(((n-1) mod 2^IDW) + 1) mod 2^IDW`；`IDW=4` 时 4-bit 表示序列 `1..15, 0, 1..`，0 为合法 tag 值，不表示「无在途」——「无在途」由 `active`/`valid` 区分）；`rst_n` 不清零（D4）。手推期望按腿分别计。
- **R4 未对齐访存语义（沿用旧线 ISA 语义、零 include 独立实现；核/前端限定 `SW == 4`）**：load：`LB`/`LBU` 用 `addr[1:0]` 选字节道；`LH`/`LHU` 用 `addr[1]` 选半字道（忽略 `addr[0]`）；`LW` 忽略 `addr[1:0]`；符号/零扩展按指令；**不 trap**。store：`SB` 把 rs2 低 8 位左移 `8*addr[1:0]`；`SH` 数据左移 `8*addr[1:0]`（mask 按 `addr[1]` 取 `0011`/`1100`）；`SW` 不改 lane（整字，忽略 `addr[1:0]`）；mask：`SB`=`1<<offset`、`SH`=`0011/1100`（按 `addr[1]`）、`SW`=`1111`。⚠ **已知怪癖（沿旧线逐字继承）**：`SH` @ `addr[1:0]=1` 时 mask=`0011` 而数据左移 8 位 ⇒ mask 覆盖道与数据落道不一致（不「顺手修正」；V4 有判别性用例，期望按本文字手推并在 PROVENANCE / 核说明登记）。`A.addr` 发 ALU 字节地址原样（不强制低位置 0）；从端按 `addr[AW-1:2]` 索引字、用 `mask` 选道；`A.mask`/`DW.mask` = 4 位字节道掩码（bit i 对应字节地址 `{addr[AW-1:2], i}`；读时 `A.mask` 全 1；写时 `A.mask == DW.mask` 同源等值，D2）。**参数边界**：RV32I 核与 `ChFetchUnit`/`ChDataUnit` 首期限定 `static_assert(SW == 4)`（32 位字需 4 字节道；`SW=8` 时 `SW` 指令 mask=`0x0F` 会被误判为 `PutPartial`）；通用 `ChCpuAdapter` 保持模板参数化（`SW` 2 的幂）。`ma_data` 排除理由 = 新核沿用上述静默对齐语义（期望值不成立，能力对齐；写入 change design / PROVENANCE 新核说明）。
- **R5 错误观测口语义**：`fetch_err` / `data_err` / `opcode_err` 均为**单拍事件脉冲**：由事件拍寄存 1 拍后在下一拍输出 1（下拍回 0），**输出端 `& rst_n`**（`rst_n=0` 期间必为 0），不 sticky。同拍多源各自独立置位（不合并）。
  - **master 侧表外 opcode 拒收（D2 修正）**：使用组件把 `a_valid & !opcode_ok` 视为**本地消费**（当拍/次拍撤销请求、推进 FSM、**不等待 fabric R**；配对的 DW 一并丢弃），`opcode_err` 由使用组件寄存为单拍脉冲（`& rst_n`）——**不得**让 `a_valid` 被门控为 0 而 `a_ready=1` 造成前端假握手后死等 R（死锁）；adapter 的 `master_forward_ready` 侧须按该本地消费语义接线（D2 必改项）。
  - **`fetch_err` / `data_err`**：对应腿 R 握手（`r_valid & r_ready`）且 `r_bad=1`（tag 匹配当前在途）拍触发；为核顶层 `ch_out<ch_bool>` 观测口（不入 payload；顶层平铺，ADR-042 D5）。**核行为**（错误不进 ISA，L4）：错误响应按「事务完成、数据无效」处理 —— `fetch_err`：丢弃该取指响应（不产生指令 token），**清 `req_addr` / 有效位使下一拍可重发**（持续总线错误 ⇒ 周期性 `fetch_err` 脉冲，属 L4 接受行为）；`data_err`：load **清该 token 的 WB `reg_write` 丢弃写回**（目标寄存器保持原值；指令照常退休并计入 `minstret`）、store 视为完成不重试；均无 trap。
- **R6 写通道对称边界（1 深 early-DW 暂存槽）**：master 允许 A 与 DW 同拍或先后（独立流；同事务 `A.tag == DW.tag`）。slave 设 **1 深 early-DW 暂存槽**：无待配对 A 的 DW 先锁存（不当拍丢弃）；后续同 tag A 到 ⇒ 配对提交；若先来**异 tag A / 非写 A**，或 `rst_n=0` ⇒ **丢弃暂存 DW** + 发单拍孤儿 DW 观测脉冲（不阻塞新请求）。**孤儿 DW 占位期间**仍受 D4 `2^IDW` 排空上界约束（半笔写/暂存缓冲随核同复位清空）。V3 增「DW 先于 A 正常配对」+「孤儿 DW（异 tag A 先到 / 复位）丢弃 + 观测脉冲」用例。
- **R7 共享平坦 RAM 并发仲裁（示例 slave 契约；逐拍判据落 V3，V5 只做功能断言）**：示例单 slave 服务 I/D 两腿：每拍至多接受一个 A（**I 腿固定优先**，D 腿 `a_ready=0` 反压）；已接受写事务的 DW 在 A+DW 齐备前优先于新 A 接受（防死锁）；R 每拍至多一笔、**按腿 + 接受顺序**路由返回（不凭 tag 区分 I/D；两腿首笔 tag 均为 1）。V3 增逐拍用例（N 拍 I+D 同 valid ⇒ N 拍 `i_a_ready=1`、`d_a_ready=0`；N+1 拍 `d_a_ready=1`；R 按接受顺序返回）；V5 只保留并发 I/D 流量下的功能断言（不写固定拍数期望）。
- **R8 CSR 未实现地址 / 只读写 / 非法 `funct3`（沿用旧线 ISA 语义）**：
  - 9 CSR 地址 / 复位值 / 写语义：`mstatus`=0x300（复位 `0x80`，可写；首期 trap 不更新 `MIE`/`MPIE` —— 登记延后，同旧线）、`mtvec`=0x305（复位 `0x8000_0100` = BASE `0x8000_0000` | MODE 0；写掩 `0xFFFFFFFC`，WARL MODE={0}）、`mepc`=0x341（复位 0；写掩 `0xFFFFFFFC`，低 2 位恒 0）、`mcause`=0x342（复位 0，可写）、`mtval`=0x343（复位 0，可写；**trap entry 不改写 `mtval`**，同旧线 —— trap 写序列 = 2 拍：`mepc` 当拍、`mcause` 下一拍；`mtval` 真值不实现，登记延后）、`mscratch`=0x340（复位 0，可写）、`mhartid`=0xF14（复位 0，只读）、`mcycle`=0xB00（低 32，复位 0，只读，每拍递增）、`minstret`=0xB02（低 32，复位 0，只读，commit/退休拍递增）。
  - 未实现 CSR 地址（不在 9 个清单内）：读返回 0、写忽略、**不 trap**；只读 CSR（`mhartid`/`mcycle`/`minstret`）写同被忽略（不 trap），读回硬件值。
  - **`OP_SYSTEM`（0x73）**：`funct3 ∈ {001,010,011,101,110,111}`（CSR 6 指令）按 CSR 语义；`funct3 = 100`（保留）⇒ 非法指令 trap（`illegal_reason = 3` → `mcause = 2`）；`funct3 = 000` 按 `imm[11:0]` 细分：`0x000 ECALL`（`mcause=11`）/`0x001 EBREAK`（`mcause=3`）/`0x105 WFI`（NOP）/`0x302 MRET`（冻结 `illegal_reason=1`，不 trap）/其余含 `0x102 SRET`（trap，`mcause=2`）。
- **验收载体**：R1/R2/R5/R6 → V3（+ V2 端到端 CTest + 结构判据）；R3/R4/R6/R7 → V3/V4/V5（R7 逐拍在 V3，功能并发在 V5）；R8 → V3（CSR 组件级）/ V4（ISA 语义 / trap 用例）；`ma_data` 排除理由 → V4。

## 3. 选项对比表

| 决策点 | 选项 | 结论 | 理由 |
|---|---|---|---|
| 总线面归属 | **A 复用旧 `include/axi4/**`（EngineMS/FullAdapter）** | ❌ 拒 | 旧线冻结；字段硬编码 AXI4，与 canonical PacketChannel 不同构 |
| 总线面归属 | **B 新族 `include/ch-cpu/**`，原生 canonical PacketChannel（D1/D2）** | ✅ 采纳 | 用户裁决；与通用互连层同构；旧线零回归 |
| 总线面归属 | **C 并入 `include/interconnect/proto/**`** | ❌ 拒 | CPU 是 core 级 master 不是协议；混淆 L2 适配器边界 |
| 规范 profile 家族 | **A canonical MemMapped 五流** | ❌ 拒 | 与 2026-12-19 第一次用户裁决冲突；跨族桥接在 ADR-092 已延后 |
| 规范 profile 家族 | **B PacketChannel 自定义 memory-side profile（D2）** | ✅ 采纳 | 用户裁决；代价：首期不能直连既有 12 个 MemMapped L2 适配器 |
| 微架构来源 | **A 重写全部核逻辑、不调用 `include/cpu/**`（D1/D3）** | ✅ 采纳 | 2026-12-19 第二次用户裁决：独立第二产品线，摆脱旧微架构历史包袱 |
| 微架构来源 | **B 只读复用 `include/cpu` 流水线 + 换总线面（原草稿）** | ❌ 拒 | 用户否决（旧核套壳，不是独立实现） |
| 微架构来源 | **C 复用旧核 + 适配器层** | ❌ 拒 | 同上；且旧微架构契约/缺陷被继承 |
| 零 include/cpu 口径 | **A 白名单允许纯 constexpr 头（地址常量/汇编编码器）** | ❌ 拒 | 边界模糊、易被绕过；「不调用设计」难以机判 |
| 零 include/cpu 口径 | **B 硬零（常驻护栏 `verify_ch_cpu_no_cpu_dep.sh`：剥注释 include 正则 + `.d` 闭包；无白名单；核内常量自有头）** | ✅ 采纳 | 可机判（grep 一次性清单不是常驻判据）；代价：需在 ch-cpu 自有头登记地址/复位常量 |
| Stream 深度 | **A 全链路 stream：级间 `ch_stream` + 对外 canonical PacketChannel + 无隐式共享信号（D4）** | ✅ 采纳 | 2026-12-19 第二次用户裁决 |
| Stream 深度 | **B 仅对外总线 stream，内部标量流水线** | ❌ 拒 | 与用户裁决冲突；仍是旧式隐式布线 |
| 控制面表达 | **A flush/trap/hazard 也做成 stream** | ❌ 拒 | 排序/取消语义易死锁，非数据不适合做流 |
| 控制面表达 | **B 数据面 stream + 控制面显式单拍端口（D4）** | ✅ 采纳 | 语义清晰；kill 域/优先级可手推 |
| 控制面载体 | **A 放进 payload sideband 字段（随流握手）** | ❌ 拒 | 反压时随 EX/MEM 阻塞，无法旁路杀 IF/ID 年轻 token |
| 控制面载体 | **B 只走带外显式端口（D4）** | ✅ 采纳 | 旁路可杀；配合 D4 真值表逐事件钉死 |
| trap 时机 | **A 精确按序 trap：ID 识别随 token 携带，最老未提交级（MEM/WB）执行 entry（D4）** | ✅ 采纳 | 异常精确、无排空死锁；同拍 `trap > branch_flush > stall` |
| trap 时机 | **B ID 早 trap + 排空 FSM** | ❌ 拒 | 贴近旧核但需额外排空 FSM 且「最老未提交」不成立 |
| 级间缓冲 | **A 复用 `chlib` 的 `stream_*_pipe`** | ❌ 拒 | 三个 pipe 均无 `rst_n`/`flush` ⇒ 跨 flush/reset 复活被 kill token |
| 级间缓冲 | **B 改 `include/chlib/**` 为 pipe 加 flush** | ❌ 拒 | 违反 D1 冻结面；扩大旧线回归面 |
| 级间缓冲 | **B' 复用 chlib `stream_fifo`（带 `flush` 实参）** | ❌ 拒 | `flush` 为全量清空，表达不了「按 kill 边界逐 token 门控输出 `valid`」的精确语义；且 FIFO 多槽不必要 |
| 级间缓冲 | **C `include/ch-cpu/` 自有可 flush 1 深槽（字段级 ch_reg / pack-unpack）** | ✅ 采纳 | 可 flush + 守 ADR-091 D3.1；不动 chlib |
| 半笔写复位 | **A 保留 A/DW 解耦：从端同 tag A+DW 齐备才提交，孤儿 A 显式丢弃 + 观测口（D4）** | ✅ 采纳 | 不死锁、不写错地址；保留通道独立性 |
| 半笔写复位 | **B 首期收窄：A/DW 同拍并发 + 从端 1 深暂存并随复位清空** | ❌ 拒（**D7 R6 部分采纳**：拒绝的仅是「A/DW 同拍并发」限制；1 深暂存槽按 R6 采纳） | 牺牲通道独立性；与 D2 独立流语义不齐 |
| 示例目录形态 | **A 设计头直接放 `examples/ch-riscv-mini/ch_riscv_mini_top.h`（无 `src/`）** | ✅ 采纳 | 对齐 ADR-095 D1；规避 C1b 判红、零脚本改动 |
| 示例目录形态 | **B 建 `src/` 并登记 `.non-product-lines`** | ❌ 拒 | `verify_no_duplicate_rv32i_headers.sh` C1b 不读 `.non-product-lines` ⇒ 判红 |
| forwarding | **A 首期做 forwarding 旁路** | ❌ 拒 | 复杂度高、性能非目标；旧距离矩阵不继承 |
| forwarding | **B 首期无 forwarding、纯 hazard stall** | ✅ 采纳 | 首期正确性优先；ISA 可观测语义等价即可 |
| 示例数目 | **A 保留 mini/full 两示例** | ❌ 拒 | 新核只有一条 stream 流水线，二者无差异 ⇒ 重复代码 |
| 示例数目 | **B 只留 1 个最小示例（`examples/ch-riscv-mini`）（D3）** | ✅ 采纳 | 示例聚焦；full 线特性属 cache 等延后批次 |
| 交付物形态 | **A 首期只交付核 + 模块 + adapter + 最小示例（D3）** | ✅ 采纳 | 边界清晰；顶层端口面产品单元归后续批次 |
| 交付物形态 | **B 首期即交付对外 A/DW/R 顶层端口的可装配 CPU 顶** | ❌ 拒（延后） | 范围扩大；示例已足以验证契约 |
| CSR/特权范围 | **A 非法/ECALL/EBREAK trap + CSR 6 指令 + 9 CSR + FENCE/WFI=NOP；`MRET`/中断延后（D3）** | ✅ 采纳 | 核逻辑优先的最小闭环；沿用旧线已登记边界 |
| CSR/特权范围 | **B 不做 trap/CSR** | ❌ 拒 | 用户明确 CSR/exception 属核逻辑首期范围 |
| CSR/特权范围 | **C 含 MRET + 中断 + 完整特权级** | ❌ 拒（延后） | 范围膨胀；延后批次 |
| 与旧线关系 | **A 替换旧 stream-bus 线** | ❌ 拒 | 与「并行」裁决冲突；回归面大 |
| 与旧线关系 | **B 并行轨，旧线冻结不动（D1）** | ✅ 采纳 | blast radius 最小；可整体回滚 |
| 复位陈旧响应 | **A 排空 drain-before-reissue** | ❌ 拒 | fabric 同时复位时旧响应永不到达 ⇒ 等待死锁 |
| 复位陈旧响应 | **B 每事务唯一 tag + 校验 `r_tag`（tag 寄存器不随 `rst_n` 清零）（D4）** | ✅ 采纳 | 复位前后 tag 必不同；不依赖 fabric 必回旧响应 |
| 复位陈旧响应 | **C 声明 `rst_n` 仅在 fabric 静默时断言** | ❌ 拒 | 把防腐义务转嫁集成方；与 D4 flush 口径冲突 |
| opcode 编码 | **A 复用 `fields.h` 的 `kOp*` 常量** | ❌ 拒 | ADR-094 §6.1 明文 `kOp*` 仅用于 MemMapped |
| opcode 编码 | **B CPU profile 自有编码 0/1/2（Get/PutFull/PutPartial），登记规范字段表（D2）** | ✅ 采纳 | 与 §6.1 不冲突；不自造协议命名空间 |
| opcode 编码 | **C 复用 TL-C opcode 编码（0=PutFullData）** | ❌ 拒 | 命名空间冲突；首期不接 TL-C |
| 表外 opcode 拒收 | **A §6.4 式协议错误应答（Denied / DecErr 保持型）** | ❌ 拒 | §6.4 明文仅 MemMapped、PacketChannel 不在表内 |
| 表外 opcode 拒收 | **B §6.1 原生闭集拒收：master 门控不发事务 + 观测口 / slave 丢弃 + 观测口（D2）** | ✅ 采纳 | 与既有 PacketChannel 口径一致；不合成错误包 |
| 首期能力 | **A 多 outstanding / 突发 / 预取** | ❌ 拒 | 复杂度高、验证面膨胀 |
| 首期能力 | **B 单 outstanding + 单拍 + 无预取（D5）** | ✅ 采纳 | 首期正确性优先；能力上限已登记 |
| 验证深度 | **A 首期即双后端（interpreter + verilator）** | ❌ 拒（延后） | 偏离 ADR-093 D3 默认门槛已登记；归位条件写实（D5 L5） |
| 验证深度 | **B 首期单后端（interpreter）+ 显式偏差与归位条件（D5 L5）** | ✅ 采纳 | 首期可交付；不混淆为 parity 已完成 |
| adapter 放置（D7 R1） | **A Core 本体全 stream；adapter 只在顶层封装层出现一次（D7 R1）** | ✅ 采纳 | 无双层转换；顶层平铺端口符 ADR-042 D5；端到端覆盖 adapter |
| adapter 放置（D7 R1） | **B adapter 放进 Core 内部再输出 stream** | ❌ 拒 | 与「顶层端口平铺标量」冲突；形成 stream→标量→stream 套壳 |
| namespace（D7 R2） | **A `ch::ch_cpu` 独立命名空间** | ✅ 采纳 | 与旧线 `riscv::`/`ch::chlib` 隔离；旧向 `ch::cpu` 随作废实现删除 |
| 未对齐访存（D7 R4） | **A 沿用旧线静默对齐语义（不 trap）** | ✅ 采纳 | ISA 可观测语义继承；`ma_data` 继续按能力对齐排除 |
| 未对齐访存（D7 R4） | **B 非对齐 trap 或按字节支持** | ❌ 拒（延后） | 非首期目标；会扩大 ISA 验收面 |
| 错误观测口（D7 R5） | **A 单拍事件脉冲 + 事务完成数据无效语义（D7 R5）** | ✅ 采纳 | 手推期望明确；不进 ISA（L4） |
| 错误观测口（D7 R5） | **B sticky 电平 / 进 ISA 触发 trap** | ❌ 拒 | 与 L4 显式非承诺冲突；sticky 需额外清除语义 |
| 未实现 CSR（D7 R8） | **A 读 0 / 写忽略 / 不 trap；只读写忽略** | ✅ 采纳 | 沿用旧线 ISA 语义（零 include 独立实现） |
| 未实现 CSR（D7 R8） | **B 未实现地址访问 trap** | ❌ 拒 | 与旧线已登记语义不一致，扩大 trap 面 |

## 4. 后果 / 代价

**正面**：ch-cpu 成为真正独立的第二条 RV32I 微架构实现（可独立演进/回归，`include/cpu` 出问题不影响它）；级间 `ch_stream` + 显式端口契约让增级/换级不会静默坏；对外与通用互连层 canonical 流同构（可接 PacketChannel 点对点链路与未来同 profile fabric；**不能**直连既有 12 个 MemMapped L2 适配器——跨族桥接按 ADR-092 D2d 延后另立 ADR）；旧 stream-bus 与 riscv-mini/full 产品线零回归；新增面集中在 `include/ch-cpu/**`（可整体回滚）；验收判据可机判。

**负面 / 风险**：
- **双微架构并存**（`include/cpu/**` 旧线 + `include/ch-cpu/**` 新线）⇒ 语义漂移 / 维护双成本 ⇒ 缓解：官方 riscv-tests `rv32ui-p-*` + 手推 micro-programs + 明确不继承旧微架构时序契约；
- 首期无 forwarding / 无分支预测 / 无 cache / 无中断 ⇒ 性能明显低于旧线（性能非目标）；
- 无预取 + 单拍 + 单 outstanding ⇒ 每指令开销大（性能非目标）；
- 错误不进 ISA / 重定向无取消 / 复位 flush 边界有限 ⇒ 复杂场景受限；
- tag 每事务唯一 ⇒ fabric/slave 必须回显并让 CPU 校验 `r_tag`；从端 MUST 遵守「同 tag A+DW 齐备才提交 + 孤儿 A 丢弃 + 观测口」的半笔写契约（不遵守会死锁或写错地址）；
- 精确按序 trap 要求 trap entry 在最老未提交级执行 + 逐事件 kill 真值表 ⇒ 控制口比旧核多一组；
- 官方套件按实测分片（无 forwarding + PacketChannel 往返拍数多）⇒ 多二进制 + 预算登记维护成本；
- 首期单后端 ⇒ 双后端 parity 无覆盖，且 `--emit-rtl` smoke 不跑 Verilator lint ⇒ 位宽/产物缺陷无机器拦截，归后续批次；
- 示例为轻量形态（无 `.verif`/`.sv` 产品面），升级需按 ADR-074 补四件套并移出落选表；
- 需同步维护 `.rddf/checks/interconnect-canonical-fields.md` 的 CPU profile 行、`.rddf/checks/interconnect-adapter-field-contracts.md` 的 tie/生成/拒收行、`.rddf/checks/input-port-required-registry.md` 的 `rst_n` 登记、`openspec/specs/rv32i-canonical-home/spec.md` 的 spec delta、地址常量登记；
- 实现先于 ADR（旧版已作废）⇒ 需按本 ADR 的 Verification 重写并逐条核对。

**回滚路径**：删除 `include/ch-cpu/**`、`tests/test_ch_cpu*.cpp`、`examples/ch-riscv-mini/`（及 `examples/ch-riscv-full/` 若残余）+ 撤回 `tests/CMakeLists.txt`、`examples/CMakeLists.txt`、`examples/.non-product-lines`、`examples-rtl-sim-exclusions.tsv`、`input-port-required-registry.md` / canonical-fields / adapter-field-contracts / `runtime-budget-registry.tsv` / `address-map-sites.tsv` 对应行、`product-lines.md`、新增护栏 `scripts/verify_examples_ch_cpu_emit.sh` / `scripts/verify_ch_cpu_no_cpu_dep.sh` 的 `ci.yml` / `guard-reachability.md` 登记与脚本本身、`interconnect_protocol_isolation.py` 新增类别、根与 `include/AGENTS.md` 目录树行 + 锚点计数回退、spec delta 撤回；旧线（`include/cpu/**` 等）零改动。

## 5. Verification（前瞻可勾选验收判据）

- [x] **V1 边界 / 零 `include/cpu` / 旧线零改动 / spec delta**：`include/ch-cpu/**` 含 D3 的 IN 清单模块；以基线 `83380118` 为基准 `include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`src/**`、`include/chlib/**`、`include/core/**`、`include/bundle/**` diff 为空；**`scripts/verify_ch_cpu_no_cpu_dep.sh` 绿**（剥注释正则锚定路径边界 + 豁免 `ch-cpu/`，含合法 `#include "ch-cpu/…"` TU 不误报正例；`test_ch_cpu*`/`tb_ch_riscv_mini` 的 `.d` 闭包不含 `include/cpu/**`；带 `--self-test` 且挂 `ci.yml` + `guard-reachability.md` 双向登记）；无整文件复制旧核实现；`include/ch-cpu/**` 无 `interconnect/proto/` 适配器内容；`grep -rn 'include "interconnect/proto/' include/ch-cpu` 无命中；`openspec/specs/rv32i-canonical-home/spec.md` spec delta 已落（`verify_openspec_delta.sh` 绿）+ **归档后手工同步 `## Purpose`** 已勾；`examples/ch-riscv-full` 已取消（目录与登记行撤回）；示例无 `src/` 子目录（C1b 场景，见 V5）。 ⇒ ⚠️ **本条含一次性历史「保护面零 diff」承诺（基线 `83380118`）⇒ 核验区间 MUST 用固定双端点**：`git diff 83380118 86faeed3 -- include/cpu include/axi4 include/interconnect src include/{chlib,core,bundle,utils} examples/riscv-mini/tests/riscv-tests`（**实测为空 ⇒ 本判据满足**）⇒ **禁止**单 commit `git diff <base>`（比的是工作区）/ 禁止拿 HEAD 或后续 change 的 `<BASE>` 作右端点 ⇒ 长期守护归常驻护栏 `verify_ch_cpu_no_cpu_dep.sh` ⇒ 详见本 ADR 的 `## dated addendum（2026-12-28 · R-1）`。
- [x] **V2 通道模型 / profile 与字段契约登记**：A/DW/R 三通道每通道独立 `ch_stream` 且 payload 为 `PacketChannelPayload`（含强制 `dst`/`opcode`/`last`）；CPU profile 字段行已登记 `.rddf/checks/interconnect-canonical-fields.md`；适配器 tie/生成/拒收行已登记 `.rddf/checks/interconnect-adapter-field-contracts.md`（每条绑定 `tests/` 真实 TEST_CASE 名，含 `last=1`/`len=0`/`size`/`dst` 生成/`bad = (status != Okay)`），`verify_interconnect_field_contracts.sh` 绿；`verify_interconnect_protocol_isolation.sh` 绿（R3 新核心级 master 类别 + `--self-test` 投毒；**无** `proto/ch_cpu` 目录）；opcode 编码为 CPU profile 自有 `kChCpuOp*` = 0/1/2（**不引用** `fields.h` 的 `kOp*`）；D2 适配器必改项 5 条逐项落（旧 Denied 注释删 / **master 侧拒收按 D7 R5 本地消费（`a_valid & !opcode_ok` 不等待 R、`opcode_err` 寄存单拍脉冲 `& rst_n`，无假握手死锁）** / slave 拒收接线 / 自有 opcode 常量 / `bad`↔`status` 真值表）；表外 opcode：master 侧零事务 + `opcode_err` 被真实驱动（**无悬空 ch_out**）、slave 侧丢弃 + 观测口，两方向均有行为断言（不合成错误应答包）；**端到端 CTest**：Core `ch_stream` → `ChCpuAdapter` → 顶层平铺标量端口 → TB slave（含反压；D7 R1）；**模板参数编译负例 TU ×4**（`SW` 非 2 幂 / `DW != 8*SW` / `IDW < 1` / 核与 `ChFetchUnit`/`ChDataUnit` 的 `SW != 4`）断言固定诊断 token + 正例对照，删 `static_assert` 必红。
- [x] **V3 stream 契约与组件级判据（手推期望 + 显式 PASS/FAIL）**：`ch_stream` 握手 `valid && !ready` payload 稳定 / 气泡 `valid=0` / 满拍不丢不重 / 反压保持 / 反压期间标量侧 `a_opcode`·`a_addr` 稳定；反压链无组合环且 ready 单一驱动；**`valid` 不组合依赖 `ready`**（IR/源码判据 + 用例）；级间缓冲为 ch-cpu 自有可 flush 1 深槽（不用 `stream_*_pipe`）；**控制面真值表逐事件逐拍用例**（`branch_flush` / `trap_flush` / `commit` 的 kill 域 + 同拍 `trap > branch_flush > stall` 优先级 + 被 kill token 的 regfile/CSR/store 写使能组合为 0）；flush / redirect / trap 后级间 token 不复活；**触发级不停摆**（`branch_flush`/`trap_flush` 触发拍若下游 `ready=1`，触发级 token 当拍正常离开）、**trap 在 MEM（WB 空）与 trap 在 WB 两场景分别成例**（kill 域严格更年轻）；**在途复位：旧 R（`r_tag` 不匹配）被丢弃且复位后首笔事务取回自己的响应；`rst_n=0` 期间 `a_valid`/`dw_valid`=0；`next_tag` 上电初值=1（D7 R3）且不随 `rst_n` 清零；多次未排空中途复位的回绕上界论证；半笔写「A 已握手→无 DW→复位→新写」不死锁、不写错地址；**写通道对称边界（D7 R6：DW 先于 A 正常配对 + 孤儿 DW 丢弃）**；**错误观测口（D7 R5：单拍脉冲 + 错误响应语义）**；**R1 adapter 封装层端到端路径**；**R2 namespace `ch::ch_cpu` 且头文件无 `using namespace`**（grep 判据 + 不依赖 using/namespace 的独立编译探针）；**R1 结构判据：Core 顶端口面无 `ChCpuMasterPorts` 成员（无裸露标量 `a_*` 口），adapter 仅出现在封装层**；`next_tag` 手推期望：**每腿独立** `tag = n mod 2^IDW`（`IDW=4` 序列 `1..15, 0`；0 为合法 tag）；**R7 逐拍仲裁用例**（N 拍 I+D 同 valid ⇒ N 拍 `i_a_ready=1`、`d_a_ready=0`；N+1 拍 `d_a_ready=1`；R 按腿+接受顺序返回）；相邻访存无下降沿；任意地址（含 `instr_addr == 0`）可发起取指；`len!=0` / `last!=1` 闭集拒收；读·写 `DecErr`·`Denied`·`r_bad` 错误路径；组件级：decoder（非法 4 态 + 优先级 + `sys_trap_kind`）、ALU、regfile（x0 硬零 + **WB→ID 写透规则**）、hazard（stall 条件含 load-use/CSR RAW/写透所需 stall）、CSR（**9 寄存器 + 复位值/WARL 表 + 单写口仲裁不静默丢更老写**）、exception（`mepc`/`mcause`/`mtvec`）、PC（复位值 + 分支目标解析）。
- [x] **V4 ISA 语义验收**：新核跑官方 riscv-tests `rv32ui-p-*` 40 个全过（`tohost` 协议；负向对照 `tohost=3` 必须如实失败；排除项按 `PROVENANCE.md` 登记，不静默改期望；**复用 `examples/riscv-mini/tests/riscv-tests/images/`** 并按双 TCM 布局映射：I `0x8000_0000` / D+tohost `0x8001_0000`；按实测拍数拆独立分片二进制，预算登记 `.rddf/checks/runtime-budget-registry.tsv`）；手推 micro-programs 覆盖：load-use / store→load 同址 / branch taken/not-taken + flush / `JAL`/`JALR` link / `x0` 恒零 / `LB`·`LBU`·`LH`·`LHU` 车道与符号扩展 / store 字节道 + lane（核对核内左移对齐 + `mask` 分流 `PutFull`/`PutPartial` + 从端 RMW）/ CSR 6 指令（含相邻 CSR RAW、`mtvec`/`mepc` WARL）/ trap entry（`mepc`=指令自身 PC、`mcause` 配对、trap 指令不退休、**同拍 trap 与年轻 branch：更老 trap 杀同拍年轻分支，年轻分支不得杀更老 trap**）/ 非法 4 态 / ECALL / EBREAK / FENCE / WFI / **`MRET` 冻结（不 trap、reason=1）/ `SRET`·未定义 `imm` trap**；**trap 写序列 = 2 拍（`mepc` 当拍 + `mcause` 下拍；`mtval` 不改写）**；**未对齐访存按 D7 R4 静默对齐语义**（含 `SH` @ `addr[1:0]=1` 怪癖与 `SB` @ 四偏移判别性用例，期望按 R4 手推）；**CSR 未实现地址 / 只读写 / 非法 funct3 / 9 CSR 复位与 WARL 值按 D7 R8**；**bus error 不进 ISA（仅观测口，D7 R5）**；**禁止**用双后端 parity 或与旧核逐拍/周期等价当正确性证据。
- [x] **V5 示例 / 登记守恒**：`examples/ch-riscv-mini` 进 `CH_TRACKED_EXAMPLE_TARGETS` 且被 `run_all_ported_tests.sh` 运行（C1 无 UNTRACKED）；`examples/.non-product-lines` 已登记；`examples-rtl-sim-exclusions.tsv` 有行且 `verify_examples_rtl_sim_coverage.sh` **绿**；`verify_example_test_wiring.sh` 绿；`examples/CMakeLists.txt` 头部计数注释同步；tb 输出 `RESULT: checks=N fails=0`（N>0、失败非零退出）、断言为**退休指令数不变量 + store 提交事件序列 + 终态内存读回**（**不得**用固定拍数期望）；示例 slave 无死寄存器；`--emit-rtl --out <dir>` smoke exit 0（缺 `--out` exit 2，用 `rtl_emit/cli.h` 三件套）；`scripts/verify_examples_ch_cpu_emit.sh` 存在、带 `--self-test`、挂 `ci.yml` + `guard-reachability.md` 双向登记；官方套件的 `kMaxCycles` / TIMEOUT 已按实测登记 `.rddf/checks/runtime-budget-registry.tsv`；设计头在 `examples/ch-riscv-mini/ch_riscv_mini_top.h`（无 `src/`；顶层暴露平铺标量 I/D 两腿 + `rst_n` + 观测口，slave 在示例 TB 装配 —— D7 R1）⇒ `verify_no_duplicate_rv32i_headers.sh` 绿；**并发 I/D 流量的功能断言**（D7 R7；不写固定拍数期望；逐拍仲裁判据在 V3）通过。
- [x] **V6 实例化点驱动完整 / 护栏登记**：新增 `ch_in` 在全部实例化点显式驱动；每个 `ch_out` 无条件驱动（无悬空）；所有带状态组件 `rst_n` 已登记 `.rddf/checks/input-port-required-registry.md`（带判别性用例指针）；`verify_input_port_required_registry.sh` 绿、`verify_rst_n_wiring.sh` 绿；**明确结论 + 落地**：`include/ch-cpu/**` 是否纳入 `scripts/lib/stream_ready_ownership.py` 的 R8b 发现器（R6 `SCAN_ROOTS` 与 R8b 是两套面）—— 纳入须改发现器 + self-test，不纳入写明豁免理由；`verify_no_duplicate_rv32i_headers.sh` 新面处置（新头不与旧核/旧示例同名 + C1b 已由无 `src/` 规避）；若声明地址常量 ⇒ 登记 `.rddf/checks/address-map-sites.tsv`；若出现字节写使能端口 ⇒ 补「写入放大」类登记。
- [x] **V7 首期边界登记可见**：`tests/CMakeLists.txt` 中 ch-cpu 测试为单后端 `add_catch_test`（**非** `add_dual_backend_test` ⇒ L5 偏差可见）；`include/ch-cpu/AGENTS.md` 的 KNOWN LIMITATIONS 与 D5 L1–L7 逐条同文（含 L5 残余风险：emit smoke 不跑 Verilator lint）；9 CSR 复位/WARL 表在 `include/ch-cpu/AGENTS.md` 且测试逐条对应；D5 每条边界有对应负例测试或登记行（`len!=0`/`last!=1` 拒收测试名、`tag` 行为测试、`fetch_err` 测试、无 forwarding 的 stall 测试、半笔写复位测试）。
- [x] **V8 文档 / 簿记与护栏**：`tests/CMakeLists.txt` 登记；根 `AGENTS.md` 锚点（`CTEST_TOTAL` 等）与 Test counts 快照同步 + 护栏索引 61→63（补 2 行）；`include/AGENTS.md` / `include/ch-cpu/AGENTS.md` / `examples/ch-riscv-mini/AGENTS.md` 存在且互引；`verify_test_counts.sh` / `verify_docs_links.sh` / `verify_agents_size.sh` / `verify_product_lines.sh` / `verify_header_self_contained.sh` / `verify_port_naming.sh` / `verify_guard_reachability.sh` 绿。



---

## dated addendum（2026-12-28 · R-1 · architect）

> **来源**：`.rddf/improvements/adr-092-102-governance-alignment-2026-12.md`（R-1 · 判据修订之一）· 关联
> `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7「逐条验收收口」。
> ⚠️ **本段性质**：**核验口径澄清**（**不改 D1 决策原文** · 本篇 `:32` 的「既有面零改动（基线 `83380118`）」**保留**）⇒ 只固定「这类一次性历史零 diff 判据的核验区间 + 长期守护归属」。

- **D1（`:32`）与 V1（`:220`）所指的「保护面零 diff」承诺 = 一次性历史承诺**：核验区间 = **本篇关联 change `ch-cpu-stream-native-2026-12` 的实施基线 commit → 实施终点 commit**（实测 `git diff --name-only 83380118 86faeed3 -- include/cpu include/axi4 include/interconnect src include/chlib include/core include/bundle include/utils examples/riscv-mini/tests/riscv-tests` = **空** ⇒ 该承诺**已满足**）。
- **核验规则（长期有效）**：一律用**固定双端点** `git diff <c1> <c2> -- <paths>` ⇒ **禁止**单 commit `git diff <base>`（比的是**工作区**）· **禁止**拿当前 HEAD 或后续 change 的基线作右端点。
- **长期守护归属**：ch-cpu 边界的**常驻**机器守护 = `scripts/verify_ch_cpu_no_cpu_dep.sh`（+ 其 `--self-test`）⇒ 本篇的零 diff 承诺是**该 change 实施期的历史验收**，**不被后续 change 继承**，**也不授予**后续 change 修改这些路径的许可。
- **本段不改任何决策条款**（D1 的保护面清单与范围一字未动）⇒ 只固定**核验基准与守护归属**。
