---
# ⚠️ 本文件是**活账**（★ 每次新增公开头 MUST 同步登记）⇒ ⇒ ⇒ 护栏
#    `scripts/verify_hierarchical_p8.sh` 的 **R4②** 对它做**双向核对**。
evidence: probe:scripts/verify_hierarchical_p8.sh
---

# 公共 API 面活账（`scripts/verify_hierarchical_p8.sh` 的 R4②）

> **权威**：本文件是「**哪些头文件构成公开 API 面**」的**唯一登记处** ⇒ ⇒
> 护栏 `scripts/verify_hierarchical_p8.sh` 的 **R4②** 对它做**双向核对**：
> ① 登记了**不存在**的头 ⇒ **红** · ② **存在未登记**的公开头 ⇒ **红**。

## 为什么需要这个文件

⚠️ **P8 之前**，「公开 API 面」只有一条判据 —— `verify_hierarchical_p8.sh` 的 R4①：
「**T3-005 那一段**的公开面 ⊆ 已裁决的 4 个公共头」⇒ ⇒ ⚠️ 但它的 base/head
**两端都钉死**在 T3-005 的两个 commit ⇒ ⇒ ⇒ **P8 新增的公共头不在窗口内**
⇒ ⇒ 「白名单 4 → 5 扩容」是**空操作**（判别力零变化）⇒ ⇒ ⇒ 需要一条**活的**判据。

⚠️ **P8 之后**，本文件成为那条活判据的**数据源** ⇒ ⇒ ⇒ **新增顶层公共头 MUST 登记**。

## 扫描范围

护栏扫的范围 = **顶层 `include/*.h`** + 这两个已裁决的 core 头：

| 头 | 为什么在扫描范围内 |
|---|---|
| `include/core/verilator_backend.h` | T3-005 已裁决的公共头（公开类型 `VerilatorResult`） |
| `include/core/verilator_port_set.h` | T3-005 已裁决的公共头（公开类型 `VerilatorPortSpec`） |

⚠️ **`include/` 的子目录头**（`core/` `chlib/` `ast/` … 的其余部分）**不在**扫描范围内
⇒ ⇒ 理由：它们是**实现细节级**的公开头（用户通常经由顶层头间接到达）⇒ ⇒ 登记它们
⇒ ⇒ 会让活账变成 167 行的清单 ⇒ ⇒ ⇒ **失去可审性** ⇒ ⇒ ⇒ ⇒ **顶层头**才是
「用户会直接 `#include` 的入口」⇒ ⇒ ⇒ 登记门槛落在**真正会扩张承诺**的地方。

## 登记清单

| 公共头 | 说明 | 登记日期 |
|---|---|---|
| `include/ch.hpp` | 核心聚合入口 | 2026-11-07 |
| `include/chlib.h` | chlib 组件聚合入口 | 2026-11-07 |
| `include/codegen_dag.h` | DAG codegen 入口 | 2026-11-07 |
| `include/codegen_naming.h` | 命名表入口（**两侧共享**同一份实现） | 2026-11-07 |
| `include/codegen_verilog.h` | 扁平 Verilog 发射入口（T3-005 已裁决） | 2026-11-07 |
| `include/component.h` | 组件基类 + `Granularity` | 2026-11-07 |
| `include/device.h` | 顶层设备封装 | 2026-11-07 |
| `include/hierarchy_analysis.h` | 层次化分析 + **诊断 API**（P6） | 2026-11-07 |
| `include/hierarchy_equivalence.h` | **等价性 helper**（P8 · 本 change 新增） | 2026-11-07 |
| `include/hierarchy_verilog.h` | 层次化 Verilog 发射入口（T3-005 已裁决） | 2026-11-07 |
| `include/interconnect.h` | 通用可插拔互连层公共聚合入口（ADR-092/093） | 2026-12-17 |
| `include/ch-stream.h` | ch-stream 视图层公共聚合入口（ADR-100） | 2026-12-25 |
| `include/noc.h` | NoC 多跳路由层公共聚合入口（ADR-102） | 2026-12-27 |
| `include/module.h` | 模块生命周期入口 | 2026-11-07 |
| `include/simulator.h` | 仿真器入口 | 2026-11-07 |
| `include/core/verilator_backend.h` | Verilator backend（T3-005 已裁决） | 2026-11-07 |
| `include/core/verilator_port_set.h` | Verilator 端口集（T3-005 已裁决） | 2026-11-07 |

## ⚠️ **已移除 / 已改名的公开符号**（**跨仓迁移指引** · 2026-11-09 起登记）

> **为什么需要这一节**（issue #28 的根因）：「零消费者 ⇒ 直接删」这条判决规则的
> **证据源只有仓内 `grep`** ⇒ ⇒ 对**跨仓下游**结构性失明 ⇒ ⇒ 下游**编译失败**
> 才第一次知道某个公开符号没了（真实发生：下游 ChipForge，2026-11-08）。
> ⇒ ⇒ 本节把「**哪些公开符号在什么时候没了 / 改名成什么了**」变成**可查的活账** ⇒ ⇒
> ⇒ 与 `docs/CHANGELOG.md` 的「用户可见变更」条目**互补**（本节 = **符号级** ·
> CHANGELOG = **变更级**）。

| 符号 / 头 | 移除或改名 | 日期 | 依据 | 迁移指引 |
|---|---|---|---|---|
| `tcm_ready`（`include/axi4/tcm_axi_slave.h` · `axi4::TcmAxiSlave` 的 TCM 侧输入） | **移除** | 2026-12-03 | change `rv32i-tcm-slave-cache-port-cleanup-2026-12`（**C-B8 c2** · R2）· ZERO-DEBT：**死输入**（声明后零读取点 ⇒ 从不影响行为） | 下游若驱动 `io().tcm_ready` ⇒ ⇒ **删掉那根线**（删除是**零行为变化**）；「装载期被背压」这个机制**本不存在** ⇒ ⇒ 装载优先由 SoC 侧**写口 mux** 表达（装载期到达的 AXI 写被**屏蔽**，不是被背压） |
| `chlib::DCacheSync` 的 B 通道：`b_resp` / `b_valid` / `b_ready`（`include/cpu/cache/d_cache_sync.h`） | **移除** | 2026-12-03 | change `rv32i-tcm-slave-cache-port-cleanup-2026-12`（**C-B8 c2** · R3）· ZERO-DEBT：write-through ⇒ 写响应**永不兑现**（`b_ready` 恒真且全仓零读取点） | 下游若等 D-L1 的写响应 ⇒ ⇒ **等不到** ⇒ ⇒ 改为「写必达下一级」（write-through）；⚠️ 上游从口的 `bready` MUST 由调用方 **tie 1**（消费它自己的 `bvalid` ⇒ 否则该从口的写方向永久死锁） |
| `Rv32iFullCoreTop::prog_*`（`examples/riscv-full/src/rv32i_full_core_top.h` · `prog_we` / `prog_addr` / `prog_data` 共 3 根） | **移除** | 2026-12-02 | change `rv32i-full-interconnect-2026-12`（**C-B5a a1**）· ADR-077 **D3**（`prog_*` 长期是 **SoC 根**端口）· 用户裁决②「完整核纯化」 | 下游若把核当「可装载 IP」驱动这 3 根 ⇒ ⇒ **MUST 改由 `Rv32iFullSocTop` 的根端口装载**（核内已无 TCM ⇒ 无装载目标）；装载语义**整体上移一层**，`itcm_init` / `dtcm_init` 构造参数**不变** |
| `chlib::ICacheSync` / `chlib::ICachePrefetch` 的 AXI **简化握手口**（`axi_addr` / `axi_valid` / `axi_ready` / `axi_data` / `axi_resp_valid` · 5 根） | **改名** → **AXI4-full 读通道**（`ar_addr`/`ar_len`/`ar_size`/`ar_burst`/`ar_valid`/`ar_ready` + `r_data`/`r_resp`/`r_last`/`r_valid`/`r_ready` · **11 根** · **只读 ⇒ 无 AW/W/B · 无 ID**） | 2026-11-28 | change `rv32i-i-l1-axi-full-2026-11`（**S4c-1a**）· ADR-078 **D7**（+ §7.1 dated 订正） | 下游若接旧简化口 ⇒ **MUST 改接 full 读通道**（`ar_len=3` / `ar_size=2` / `ar_burst=INCR` + **4 个 R beat** + `r_last` 收尾）；⚠️ **`ready` 语义未变**（仍是「请求已被接受」⇒ 数据**下一拍**到；**不是** D 侧的组合 ready）；⚠️ **新增语义**：`addr[3:2]` 选 lane（**「假 line」已修** —— 旧版同一 line 的 4 个地址恒读首字）；⚠️ 调用方 MUST 在 `miss` / 填充期间保持 `addr`；⚠️ 新增具名端口 ⇒ 产物端口名随之显式化 |
| `chlib::DCacheSync` 的 AXI **简化握手口**（`axi_addr` / `axi_wdata` / `axi_we` / `axi_valid` / `axi_ready` / `axi_rdata` / `axi_resp_valid` · 7 根） | **改名** → **AXI4 full 5 通道**（`ar_*` / `r_*` / `aw_*` / `w_*` / `b_*` · 19 根） | 2026-11-23 | change `rv32i-dcache-burst-2026-11`（**S3**）· G-7 裁决 = full AXI4 | ⚠️ **2026-12-03 起 B 通道已移除**（见本节首行 · **C-B8 c2**）⇒ ⇒ 当前 = **AR/R/AW/W「4 通道」**；本行的「5 通道 / 19 根」是 **2026-11-23 的历史口径**。<br>下游若接旧简化握手 ⇒ **MUST 改接 full 通道**（含 **4-beat burst** 的 `ar_len=3` / `r_last`）；⚠️ **前端有 1 根新增**：`strbe[4]`（字节使能 —— `SB`/`SH` 必须能只写选中字节；未驱动 ⇒ 读回全 1 ⇒ 整字覆盖 ⇒ 写入放大），且 `ready`/`miss` 改**组合**（对当拍 `addr`）、`rdata` 改**保持寄存器**、`req` 为**真握手**（MUST 保持到 `ready=1`）⇒ ⇒ 只接前端的下游**要改**：补 `strbe` 驱动 + 按握手语义保持 `addr`/`req`。⚠️ 另：`riscv::Rv32iPipeline` 新增 `data_req`（旧消费者不驱动 ⇒ 读回未定义 ⇒ MUST 驱动）；**新增**公开头 `include/axi4/tcm_axi_slave.h`（`axi4::TcmAxiSlave`） | **新增** 语义（旧版无）：`offset` 参与数据选择（**「假 line」已修**） ⇒ ⇒ 同 line 的 4 个地址现在读到**不同的字**（旧版恒读第一个字） |
| 头文件 `rv32i_pipeline_top.h`（example 侧核顶 · 随类改名） | **改名** → `rv32i_core_top.h` | 2026-11-23 | change `rv32i-core-rename-2026-11`（**R3c**）· 同批类名 `Rv32iPipelineTop` → `Rv32iCoreTop` | 下游若 `#include "rv32i_pipeline_top.h"` ⇒ ⇒ **MUST 改 include 路径**；⚠️ **端口面零变化**（34 根逐字不变）⇒ ⇒ 连线**不必改** |
| `Rv32iPipelineTop`（`examples/riscv-mini/src/rv32i_pipeline_top.h` · example 侧顶） | **改名** → `Rv32iCoreTop` | 2026-11-23 | change `rv32i-core-rename-2026-11`（**R3b**）· ADR-077 D2（模块类型名 = 非契约 ⇒ 改名不需 architect） | 下游若 `#include` 该头并实例化该类 ⇒ ⇒ **MUST 改类名**；⚠️ **端口面零变化**（34 根顶层端口的名字 / 方向 / 位宽 / 顺序**逐字不变**） ⇒ ⇒ 下游连线**不必改** |
| `chlib::ch_state_machine::is_built()` | **移除** | 2026-10-30 | ADR-050 D2（`c7b0b28`） | 改断言**可观测产物**：`entry_state()` + 状态寄存器节点已发射 |
| `chlib::ch_state_machine::on_exit` / `exit_action` | **移除** | 2026-10-30 | ADR-050 D2 | 改用 `on_active` 闭包 + `transition_when` |
| `chlib::ch_state_machine::on_entry` / `entry_action` | **移除** | 2026-10-30 | ADR-050 D2 | 运行时 entry 语义**未实现** ⇒ ⇒ 移出状态动作（独立立项） |
| `chlib::ch_state_machine::then()` / `next_state_on_exit()` / `has_exit_transition()` | **移除** | 2026-10-30 | ADR-050 D2 | 改用 `transition_when(cond, target)` |
| `chlib::ch_state_machine::state_changed` | **移除** | 2026-10-30 | ADR-050 D2 | 该字段**从不赋值** ⇒ ⇒ 改用 `is_in(state)` |
| `chlib::ch_state_machine::tick_state()` | **移除** | 2026-10-30 | ADR-050 D2 | **说谎**的 API（重复发射节点）⇒ ⇒ 改用 `is_in()` / `current_state_uint()` |
| `chlib::ch_state_machine::current_state()` | **改名** → `entry_state()` | 2026-10-30 | ADR-050 D3 | ⚠️ 旧名返回**编译期** entry ⇒ ⇒ 运行时状态用 `current_state_uint()` / `is_in()` |
| `CH_STATE_MACHINE` / `CH_STATE` / `CH_STATE_MACHINE_BUILD` 宏 | **移除** | 2026-10-30 | ADR-050 D2 | 改用 `chlib::ch_state_machine<State, N>` 类模板 |
| `chlib::ch_state_machine::state_def::parent`（+ `friend`） | **移除** | 2026-10-30 | ADR-050 D2 | 只服务 `then()` ⇒ ⇒ 随 `then()` 一并移除 |
| `get_lnode` 的「无约束通用入口」②（`include/core/bundle/bundle_base.h`） | **移除** | 2026-10-30 | ADR-053 决策 C | 改用 bundle 自带的 `impl()`（约束偏序下**恒胜** ⇒ ⇒ 爆炸半径 0） |
| `bundle_concat` / `bundle_slice_view` | **移除** | 2026-10-22 | ADR-043 | 改用 bundle 的**字段直连**（ADR-042 把字段改成一等节点 ⇒ 拼接/切片不再需要）；两者当时均为**静默失效**（`bundle_concat` 字段不在位布局里 · `bundle_slice_view` 根本不切片） |
| `conditional_reg_assign` | **改名** → `conditional_assign` | 2026-10-30 | ADR-051 | 旧名暗示「只对寄存器」⇒ 而**输出端口同样**需要条件化 ⇒ 改用 `conditional_assign(target).next() = v` |
| `include/cpu/cache/*_stub.h`（pass-through stub 族） | **物理删除** | 2026-10-20 | ADR-037 | 语义不构成合法 cache 行为 ⇒ ⇒ 改用 `i_cache_{sync,async}.h` / `d_cache_{sync,async}.h` |
| `WriteBufferEntry` / `WriteBufferConfig`（`include/cpu/cache/d_cache_write_buffer.h`） | **移除** | 2026-11-09 | ZERO-DEBT（phase-6 **P9** · 死数据：`buffer[4]` 零消费者） | 下游若引用 ⇒ ⇒ **自建**等价类型；wrapper 的 `__io` 签名与可观测行为**不变**；**真 FIFO 写缓冲 = 独立立项** |
| `prefetch_data` / `prefetch_addr` / `prefetch_valid` / `PrefetchConfig`（`include/cpu/cache/i_cache_prefetch.h`） | **移除** | 2026-11-09 | ZERO-DEBT（phase-6 **P9** · 死数据：预取缓冲零消费者） | 下游若引用 ⇒ ⇒ **自建**；**本组件现在不含任何预取状态** ⇒ **真预取 = 独立立项**；wrapper 的 `__io` 签名与可观测行为**不变** |
| `rv32i_forwarding.h` / `riscv::ForwardingUnit`（`include/cpu/pipeline/rv32i_forwarding.h`） | **物理删除** | 2026-11-11 | `rv32i-dead-component-consolidation` **C5**（零交付路径消费者 + 独有语义为空集：WB 档无覆盖 · `id_reg_read` 死输入） | 下游若引用 ⇒ ⇒ 改用仓内权威的 `riscv::HazardUnit`（**已接入真实流水线**）+ `chlib::ForwardingMux`（ADR-047 D2） |
| `hazard_detection_unit.h` / `riscv::HazardDetectionUnit`（`include/cpu/pipeline/hazard_detection_unit.h`） | **物理删除** | 2026-11-11 | `rv32i-dead-component-consolidation` **C6**（零交付路径消费者 + 其 MEM 级检测点在流水线里**永不触发**） | 下游若引用 ⇒ ⇒ 改用 `riscv::HazardUnit`（`include/cpu/pipeline/hazard_unit.h`） |
| `rv32i_hazard_complete.h` / `riscv::HazardUnitComplete`（`include/cpu/pipeline/rv32i_hazard_complete.h`） | **物理删除** | 2026-11-11 | `rv32i-dead-component-consolidation` **C6**（零交付路径消费者 + 2 个死输入 + 3 档语义；唯一存在理由是 parity 夹具） | 下游若引用 ⇒ ⇒ 改用 `riscv::HazardUnit`；⚠️ **这是显式批准的覆盖缩面**（`DUAL_BACKEND_PARITY_PAIRS` −6） |
| `Simulator::set_ab_verification()` / `is_ab_verification()` / `ab_verification_`（`include/simulator.h`） | **移除** | 2026-11-13 | ADR-035 **v2.2 · R9**（phase-6 **P8** · no-op：开启后每 `tick()` 只打一条 `CHWARN`，**从未**做过比对） | 运行期**无** interpreter-vs-JIT 双跑校验 ⇒ ⇒ 改用 **golden 测试**（`tests/jit/test_jit_golden.cpp` · 手推期望值）；下游若调用该 API ⇒ ⇒ **直接删除该调用**（它本来不改变任何行为） |
| `riscv::MemStage` 的 `mem_read_data`（输入）/ `mem_data`（输出）（`include/cpu/pipeline/stages/mem_stage.h`） | **移除** | 2026-11-14 | ADR-069 决策 **A0**（`memory-timing-contract` **T2** · §7.2 · **V5**）—— D-TCM 读口由 `aread`（0 拍）改为 `sread`（**1 拍**）⇒ ⇒ MEM 级（拍 N+1）**已无**正确数据 ⇒ ⇒ load 的**车道选择 / 符号扩展** MUST 迁到 **M2 的下游** | 下游若驱动 `MemStage::mem_read_data` 或消费 `MemStage::mem_data` ⇒ ⇒ **改用** `riscv::LoadLaneSelector`（新组件 · `include/cpu/pipeline/load_lane_selector.h` · 语义**逐字**不变）⇒ ⇒ 载体内（`Rv32iPipeline`）的接线**已迁**（`m2_load_data`）⇒ ⇒ ⚠️ **`MemStage::is_load` 保留**（公开契约，虽已无内部消费者） |
| `riscv::ALU_OP_*`（10 个常量：`ALU_OP_ADD` / `SUB` / `AND` / `OR` / `XOR` / `SLL` / `SRL` / `SRA` / `SLT` / `SLTU`）（`include/cpu/pipeline/stages/ex_stage.h`） | **移除** | 2026-11-14 | **B4 · C2（ALU 操作码编码归一）** —— 该头原**自带**一套 ALU op 编码（ADD 0 · SUB 1 · AND 2 · OR 3 · XOR 4 · SLL 5 · SRL 6 · SRA 7 · SLT 8 · SLTU 9）⇒ ⇒ 与库组件 `rv32i_alu.h` 的 `riscv::ALU_*`（ADD 0 · SLL 1 · SLT 2 · SLTU 3 · XOR 4 · SRL 5 · OR 6 · AND 7 · SUB 10 · SRA 11）**8 / 10 项不同** ⇒ ⇒ `alu_op = 3` 在旧侧 = **OR**、新侧 = **SLTU** ⇒ ⇒ 不归一就接入 = **零报错的行为漂移** ⇒ ⇒ 唯一权威 = `riscv::ALU_*`（依据 = `.rddf/checks/rv32i-alu-differential-list.md` 的 **Δ1**，差分实测） | ⚠️ **迁移指引**：下游若按**旧** `ALU_OP_*` 编码喂 `alu_op` ⇒ ⇒ **MUST 改用 `riscv::ALU_*`**（**旧编码不是「另一个等价编码」** ⇒ ⇒ 它会**算出别的操作**）⇒ ⇒ 数值对照 = `ADD 0 · SLL 1 · SLT 2 · SLTU 3 · XOR 4 · SRL 5 · OR 6 · AND 7 · SUB 10 · SRA 11` |
| `riscv::Rv32iAlu` 的 `mem_size` / `mem_signed`（输出）（`include/cpu/pipeline/rv32i_alu.h`） | **移除** | 2026-11-14 | **B4 · C3（组件接入）· Δ8 · ZERO-DEBT** —— 两个输出**全仓零消费者**（grep 命中 0）⇒ ⇒ 且它们只在 `funct3` 的 6 个组合下有意义 ⇒ ⇒ 而 `funct3` 在流水线的 ALU 路径上**无意义** ⇒ ⇒ 接入后它们会**冒泡成顶层端口**（无用的端口面）⇒ ⇒ 更该删 ⇒ ⇒ 依据 = `.rddf/checks/rv32i-alu-differential-list.md` 的 **Δ8** | 下游若读 `Rv32iAlu` 的 `mem_size` / `mem_signed` ⇒ ⇒ **MUST 自算**（load/store 的车道大小与符号扩展由**别处**负责）⇒ ⇒ ⚠️ `funct3` 输入**保留**（组件独立使用时仍有意义） |
| `riscv::Rv32iPipeline` 的 `clk`（输入）（`include/cpu/pipeline/rv32i_pipeline.h`） | **移除** | 2026-11-14 | **R8 改判**（用户裁决 **A2** · `.rddf/checks/decision-request-rv32i-ext-clock-dead-port-2026-11.md`）—— **零消费者**（`include/cpu/pipeline/**` 内无任何 `io().clk` 读取）⇒ ⇒ 流水线寄存器**全部**锁在框架 `default_clock` ⇒ ⇒ ZERO-DEBT：零消费者端口不得留存 | 下游若驱动 `pipeline.io().clk` ⇒ ⇒ **直接删除该驱动**（它**从不影响行为**：删前实测 `ext_clk` 0/1 交替翻转 ⇒ 60 拍 × 27 观测**逐拍全等**）⇒ ⇒ 真时钟源 = 框架 `default_clock`（TB 里接 `clk`） |
| `Rv32iPipelineTop` 的 `ext_clk`（输入）（`examples/riscv-mini/src/rv32i_pipeline_top.h`） | **移除** | 2026-11-14 | **R8 改判**（用户裁决 **A2**）—— 「**死端口**」（被赋值但零消费者 ⇒ 对行为零影响 ⇒ 却让用户「按名字接线」时踩第一个坑且**无任何报错**）⇒ ⇒ 顶层端口面 **32 → 31**（产物 **114 → 113** 端口） | 下游若连 `top_ext_clk` ⇒ ⇒ **删掉那根线**（TB 里 MUST 删，否则 verilator `PINMISSING` **致命**）⇒ ⇒ 真时钟源 = 框架 `default_clock` |
| 冒泡机制族（`UndrivenPolicy::Bubble` · `HierarchyPortOrigin::Bubbled` / `InlineFolded` · `PortProvenanceOrigin::Bubbled` / `InlineFolded` · `BubbledInput` / `bubbled_inputs` · `ensure_bubbled_port` · `dangling` 向量） | **移除** | 2026-11-17 | ADR-072 **D1-h**（悬空**后代**输入改为 **fail-closed**；后代 `ch_out` 不上任何 module 的端口表） | 下游若读 `HierarchyEmitResult.port_provenance` ⇒ 顶层端口**只有** `Self` / `ClockReset` / `Synthesized` 三个取值；若依赖「悬空输入冒泡成顶层 input」⇒ **改为**接上驱动源，或由父层显式 tie-off 常量（tie-off 的输入**有** driver）⇒ 未接 ⇒ 发射 `ok = false` + 点名端口/module/层级 ⇒ ⇒ ⚠️ **`inline` 折叠进根的后代输入同样被拒**（它不在根自有 `__io` 里 ⇒ 不是合法的顶层 `input`） ⇒ ⇒ 两条合法出路各有**机械**判据（`tests/test_hierarchy_verilog.cpp` 的两条**配对正向**用例） |
| `include/axi4/axi4_lite_example_top.h` / `AxiLiteTop`（顶层设计头 + 类） | **移除**（**移动** → `examples/axi4/axi4_lite_example_top.h`） | 2026-11-18 | `example-file-boundary-2026-11` **A2/A3**（蓝图 §4.3.3 职责分离：设计定义属 example 层 ⇒ 库 `include/` 不装 example 专属设计） | 下游若 `#include "axi4/axi4_lite_example_top.h"` ⇒ MUST 改为 `#include "axi4_lite_example_top.h"` 并把 `examples/axi4/` 加进 include 路径（或**自建**等价顶层）⇒ ⇒ 类名 / 端口面 / 行为**一字未改** |
| `include/axi4/axi_soc_example_top.h` / `AxiSocTop` / `AxiLiteTestMaster`（顶层设计头 + 两个类） | **移除**（**移动** → `examples/axi4/axi_soc_example_top.h`） | 2026-11-18 | `example-file-boundary-2026-11` **A2/A3**（同上） | 同上 ⇒ ⇒ `AxiLiteTestMaster` 的 23 个端口与 `AxiSocTop` 的 12 个自有端口**逐字不变** |
| `AxiLiteTop`（`include/` 内的类名引用） | **移除** | 2026-11-18 | `example-file-boundary-2026-11` **A3**（守护探针 · `scope=include/`） | 见上两行；⚠️ 本行是**机械探针锚点**（与下面两行的 `nofile` 探针同批）⇒ ⇒ 它保证「类定义没被搬回 `include/`」 |
| `AxiSocTop`（`include/` 内的类名引用） | **移除** | 2026-11-18 | 同上 | 同上 |
| `AxiLiteTestMaster`（`include/` 内的类名引用） | **移除** | 2026-11-18 | 同上 | 同上 |

## ⚠️ **行为变更（非符号移除）**（2026-11-11 起登记）

> **为什么需要这一节**：有些变更**不移除任何符号**，但**改变可观测行为** ⇒ ⇒
> 只查「符号还在不在」的护栏（R2/R5）对它**结构性失明** ⇒ ⇒ 下游「编译通过但行为变了」
> ⇒ ⇒ ⇒ 本节把这类变更也变成**可查的活账**。
>
> ⚠️ **与上面那节的分工**：上面 = **符号级**（没了 / 改名了）· 本节 = **行为级**（还在，但变了）。

| 符号 / 头 | 行为变更 | 日期 | 依据 | 迁移指引 |
|---|---|---|---|---|
| `axi4::EngineMS` 的 `kM/kS`（`include/axi4/stream_interconnect_s6.h`）+ 新头 `axi4::FullAdapter`（`include/axi4/stream_interconnect_full.h`） | ✅ **纯新增**：引擎加两个**编译期纯常量**（`static constexpr unsigned kM/kS` = 模板参数 · 零行为）供 ADR-088 D3 的 `N==S` 断言派生；`FullAdapter` = Full 腿 ↔ `Full*Signals` 四象限 adapter（照 `LiteAdapter` · 异构字段 `requires` 守卫 · prot tie 0） | 2026-12-10 | ADR-088（Accepted）· change `stream-interface-hw-and-soc-2026-12` b1 | 既有消费者**无需任何迁移**（无行为/签名变化）；新装配 MUST 用 `static_assert(FullWindowDesc<Map>::N == Eng::kS)` 而非本 TU 数字（第二真相被禁） |
| `Rv32iFullSocTop` 的 `prog_addr`（`examples/riscv-full-soc/src/rv32i_full_soc_top.h`）| ⚠️ **语义变更**：`prog_addr` 由「**I-TCM 内的字索引**」改为「**绝对字节地址**」⇒ ⇒ 装载目标由**同一张地址表**（`riscv::rv32i_mem_map.h`）译码（I-TCM 段 ⇒ I-TCM · 主存段 ⇒ **DRAM**）⇒ ⇒ **顶层端口面逐字不变**（仍是 9 根 · ADR-077 D3）⇒ ⇒ **非 I-TCM 段的地址 ⇒ 不写**（fail-closed）| 2026-12-06 | change `rv32i-full-l2-dram-2026-12`（**b1** 批 · Q1 = ①′ 用户 2026-12-03 裁决）· capability `rv32i-full-memory-bus`（ADDED）· ADR-086 **D4**（装载期 L2 复位 ⇒ 直写 DRAM 记忆体）| ⚠️ **迁移指引**：下游若驱动 SoC 根的 `prog_addr` ⇒ ⇒ MUST 改为**绝对字节地址**（`riscv::kItcm.base + 4 × 字索引`）⇒ ⇒ **沿用字索引的调用方会静默把固件装到错误位置**（装载被丢弃 ⇒ 程序跑的是 NOP ⇒ 表现为「无事件 / 计数为 0」）⇒ ⇒ ⚠️ **核级 harness 的同名 `prog_addr` 不在此范围**（`examples/riscv-full/tests/full_core_harness.h` 等 4 处⇒ ⇒ harness 自有字索引 ⇒ ⇒ 本次**不改**）|
| `riscv_full::Rv32iFullCoreTop`（`examples/riscv-full/src/rv32i_full_core_top.h`） | ⚠️ **组成 + 端口面变更**：不再持有 I-TCM / D-TCM（`itcm` / `dtcm` / `islave` / `dslave` 四个子件移出）⇒ ⇒ 端口面 **69 → 117**（新增 `d_*` 22 根 + `i_*` 29 根 · 移除 `prog_*` 3 根）⇒ ⇒ **行为逐字不变**（证据：三条既有核级判据 7/14/88 + `test_dma_boot` 11 断言 + `tb_riscv_full_soc` checks=8 的期望值**未动且仍绿**） | 2026-12-02 | change `rv32i-full-interconnect-2026-12`（a1/a2）· ADR-078 **D5**（S4c-3）· ADR-084 **D1 = B**（共口 mux） | 下游 MUST 重新接线两组主口：D 侧 → 互连 **m0** · I 侧 → 互连 **m1**；⚠️ D 侧**无 ID · 无 B 通道**（D-L1 write-through ⇒ B 在核边界被丢弃）⇒ ⇒ 互连侧 `m0_bready` MUST **tie 1**，否则该路写响应堵住互连；⚠️ **MMIO 段（`0x8010_0000`）不进** full 互连窗口表 ⇒ 未映射 ⇒ **DECERR**（用户裁决⑤：MMIO 继续挂 Lite 互联） |
| `axi4::TcmAxiSlave` 的**复位面**（`include/axi4/tcm_axi_slave.h`） | ⚠️ **已实施**（2026-12-01）· 新增 `ch_in<ch_bool> rst_n`（**低有效 · 时钟沿生效**）· 全部状态寄存器（`r_active`/`r_pending`/`r_addr`/`r_left`/`r_id_reg`/`w_active`/`w_addr`/`w_id_reg`/`b_valid`）改为 `select(!io().rst_n, <init>, ...)` 复位 pattern ⇒ ⇒ **复位窗口**从「仅框架 `default_reset`」扩到「**可由上层显式驱动**」（ADR-084 §2.2 要求 mux 与下游 slave 同窗口复位）⇒ ⇒ mini 线的 `dslave` 由 `ext_rst`（高有效）取反驱动 | 2026-12-01 | **ADR-084**（Accepted 2026-11-30）· capability `axi4-full-slave-burst` · change `axi-tcm-slave-rst-n-2026-12` | ⚠️ **新增端口** ⇒ 下游实例化点 MUST 显式驱动 `rst_n`（**未接线 = 永久复位** ⇒ D 路径全零）⇒ 迁移 = 实例化点加一行 `xxx.io().rst_n <<= <低有效复位源>;` |
| `axi4::TcmAxiSlave` 的 B 通道（`include/axi4/tcm_axi_slave.h`） | ✅ **已实施**（2026-11-30）· 写响应 `bvalid` 由**组合单拍脉冲**改为**寄存器保持到 `bready`**（置 1 优先 · 清除 = 握手）；且 `aw_ready` 增 `!b_valid` 门控（写方向单 outstanding **跨 B 握手**）⇒ ⇒ **对恒 `bready=1` 的消费方**语义不变（仅 B 相位后移 1 拍、下一次 AW 接受窗口后移 1 拍）；对 `bready` 有反压的合规 master（如 `AxiDma`）**修复了写死锁** | 2026-11-30 | **ADR-084 D3**（Accepted）· capability `axi4-full-slave-burst` · change `axi-tcm-slave-b-response-hold-2026-11` | 端口面**逐字不变**（无新增/移除符号）⇒ 无需迁移代码；若下游自己实现了「脉冲式 B」的从口 ⇒ 参照 `tcm_axi_slave.h` 改成保持形态 |
| `Rv32iPipelineTop` 的加载端口族（`examples/riscv-mini/src/rv32i_pipeline_top.h`） | ⚠️ **预告**（B3 批 · **未实施**）· `prog_addr` 语义由「**字索引**」改为「**字节地址**」· 且新增 D-TCM 加载通路（现 `prog_*` **只**接 I-TCM ⇒ ⇒ 有初始化 `.data` 的程序**装不进去**） | 2026-11-12 | `firmware-load-chain` **L1–L6**（`backlog:` · **未立项**） | ⚠️ **前置登记**（B3 开工前 MUST 先登记）⇒ ⇒ 下游按旧语义写的 TB **会断** ⇒ ⇒ 迁移 = 改写加载序列 + 改地址口径 · ⚠️ **2026-12-06 更新**：**full 线已实施**同名语义变更（SoC 根 `Rv32iFullSocTop` 的 `prog_addr` ⇒ **绝对字节地址** · 见本表首行 · change `rv32i-full-l2-dram-2026-12` b1 批）⇒ ⇒ 但**本行描述的 mini 线**（`Rv32iPipelineTop`）**仍未实施**（其 `prog_addr` 仍是字索引）⇒ ⇒ B3 批**仍是 backlog**（`firmware-load-chain` L1–L6 · 未立项）|
| `riscv::DataTCM` 的读口（`include/cpu/pipeline/rv32i_tcm.h`）· `Rv32iPipeline` 的 `data_ready`（`include/cpu/pipeline/rv32i_pipeline.h`） | ✅ **已实施**（2026-11-14 · B3 批 **T1 / T3**）· D-TCM 读口由**全组合读**（`aread` · 0 拍）改为**寄存读**（`sread` · 1 拍）⇒ ⇒ MEM 级数据采样相位整体后移 ⇒ ⇒ `data_ready` 的语义**登记**为「**固定 1 拍延迟**（**不是握手**）」⇒ ⇒ **driver 仍恒 1**（⚠️ **禁**在本批实现真反压 ⇒ ⇒ 那是「接 cache」独立立项）| 2026-11-12（预告）· 2026-11-14（实施） | `memory-timing-contract` **T1 / T3**（**ADR-069**（Accepted · 决策 **A0**）· **ADR-068** V7（Accepted）） | ⚠️ **契约面载体（2026-11-14 归档后）** = capability **`rv32i-memory-timing`**（`openspec/specs/rv32i-memory-timing/spec.md` · 5 requirements · 来自归档变更 `2026-11-14-memory-timing-contract-2026-11`）⇒ ⇒ 「机器可查的契约」与「ADR 推导」**双载体**⇒ ⇒ ⚠️ **迁移指引**：下游若按「**同拍**读回数据」写的 TB ⇒ ⇒ **MUST 改成「下一拍」**（或读 `data_ready` 语义）⇒ ⇒ 内存时序 golden **全部**重算（`load_use_stalls` 6 → **8** · `non_retired` 21 → **23** · 退休数 178 → **176**）⇒ ⇒ ⚠️ **ADR-068 的 V7 胜出** ⇒ ⇒ 「驱动 0 ⇒ MEM 冻结」的**反压实现不在本批** |
| `ch::build_hierarchical_name()` / `ch::Component::name()`（`include/component.h`） | **子组件全路径的拼接不再按父路径的「字面值」剥离路径段** | 2026-11-11 | `node-name-prefix-consistency` **P1**（F-A）· capability `component-ownership-and-naming` | ⚠️ **唯一受影响的情形**：根组件的 name 为空（`local_name_` 归一成 `"unnamed"`）⇒ ⇒ 其子组件的 `name()` 从**裸局部名**（`"kid"`）变为**带父前缀**（`"unnamed.kid"`）⇒ ⇒ **按 `name()` 精确匹配裸局部名的下游代码 MUST 更新**；常规路径（父名非空，如 `"top"`）**逐字节不变** |
| `ch::Component::name()` 的**根组件空名**语义 | **空名与用户真名 `"unnamed"` 在 `name()` 上永久不可区分**（**已登记代价**） | 2026-11-11 | 同上（F-A 的已知代价） | 空名根组件现在与「真名 `"unnamed"`」的根组件**行为完全相同** ⇒ ⇒ 若下游需要区分 ⇒ ⇒ 须**另立 item**（引入独立的「无名」标记而非复用字面名）⇒ ⇒ **不在本项** |
| 顶层 RTL 端口表（RV32I SoC） | ⚠️ **根组件自有的 31 个端口**（2026-11-14 R8 改判：删 `ext_clk` ⇒ 32 → 31）由 `top_unnamed_input*` / `top_unnamed_output*` 改为 **`top_<C++ 成员名>`**（例：`top_ext_rst` / `top_prog_we` / `top_obs_data_addr` / `top_dbg_id_pc`）⇒ ⇒ **当时**端口数量、方向、宽度、顺序全部不变（**114** 个顶层端口一一对应 · ⚠️ **2026-11-14 R8 改判后 = 113**，见上面「已移除」节的 `ext_clk` 行）⇒ ⇒ 仅**名字**变 | 2026-11-13 | `port-naming-ratchet` **N2 补遗「首批消化 32 端口」** · R17.2（architect 裁量闭 R17.1 =「现在做」） | 下游若按 `top_unnamed_*` **序号**硬编码顶层端口 ⇒ ⇒ **MUST 改为按名取**（这正是本项的立意）⇒ ⇒ ⚠️ **行为零变化**（只改名字；TB 期望值只依赖信号语义）⇒ ⇒ ⚠️ **后代冒泡端口仍无名字**（`top_pipeline_*` / `top_itcm_*` / `top_dtcm_*`，**80** 个）⇒ ⇒ 不在本项范围 ⇒ ⇒ ⚠️ **2026-11-14 · B4 · C3 订正**：`ExStage` 的算术核心改由库组件 `Rv32iAlu` 承担 ⇒ ⇒ **产物顶层端口 114 → 118**（+5 = ALU 组件的内部节点冒泡）⇒ ⇒ **根组件自有端口仍是 31**（不变）⇒ ⇒ ⇒ ⇒ 原 113 个端口**名一字未改**（只有新增）|
| 顶层 RTL 端口表（AXI4 示例：`AxiLiteTop` 20 个 + `AxiSocTop` 12 个） | ⚠️ **端口名**由 `top_unnamed_input*` / `top_unnamed_output*` 改为 **`top_<C++ 成员名>`**（例：`top_awaddr` / `top_awvalid` / `top_rdata` / `top_start` / `top_done`）⇒ ⇒ **端口数量、方向、宽度、顺序全部不变**（`AxiLiteTop` = 框架 2 + 根自有 20；`AxiSocTop` = 框架 2 + 根自有 12）⇒ ⇒ 仅**名字**变 | 2026-11-17 | ADR-075 **E1**（端口具名的前置）· change `rtl-verification-single-source-2026-11` | 下游若按 `top_unnamed_*` **序号**硬编码顶层端口 ⇒ ⇒ **MUST 改为按名取**（这正是本项的立意）⇒ ⇒ ⚠️ **行为零变化**（只改名字；TB 期望值只依赖信号语义）⇒ ⇒ ⚠️ `AxiLiteTestMaster` 的 23 个**成层**端口**不在**本次范围⇒ ⇒ 顶层组件已上提到 `include/axi4/axi4_lite_example_top.h` 与 `include/axi4/axi_soc_example_top.h`（下游若引用这两个类 ⇒ ⇒ 改用新头） |
| `Simulator::set_value_by_node_id()` / `get_value_by_node_id()`（`include/simulator.h`） | **新增**（按 `node_id` 读写端口值；**未命中返回 `false` / `nullopt`，绝不静默读 0**）⇒ ⇒ 供「IR 解释器」这类**按名寻址**的执行后端使用 | 2026-11-17 | ADR-074 **D1/D6**（IR 解释器）· change `rtl-verification-single-source-2026-11` | **新增**，无迁移 ⇒ ⇒ 下游可直接用；但 ⚠️ `node_id` 是**运行期**标识 ⇒ ⇒ 只在**同一个 ctx** 内有效（跨 ctx 无意义） |
| 顶层 RTL 端口表（RV32I SoC） | `mem_is_load` 的装配点**补上 driver** ⇒ ⇒ 该 `ch_in` **不再是无 driver 的顶层 input** ⇒ ⇒ **顶层 input 少 1 个**（8 → 7） | 2026-11-11 | `rv32i-dead-component-consolidation` **C8** · 契约相容（契约说的是「**无 driver 的** input」⇒ 补 driver = 修缺陷） | 下游若按端口**数量/序号**硬编码顶层 input ⇒ ⇒ MUST 改为**按名**取；**行为零变化**（MEM 级那一路在流水线里永不触发） |
| 端口清单（manifest）schema `rtl-emit-manifest-v1`（**新** capability `rtl-emit-portability`） | **新增**一份 manifest schema（10 个字段：`name` / `dir` / `width` / `role` / `driven` / `effective` / `owner` / `is_top_io` / `cpp_member` / `semantic`）⇒ ⇒ `driven`（节点级）与 `effective`（功能级）**拆成两个独立字段**（「有连线但无功能」这一类**单布尔表达不了**） | 2026-11-11 | `rtl-emit-product-tooling` **C4**（B1 批地基）· change `rtl-emit-manifest-schema-2026-11` | ⚠️ **无库代码变更**（纯规格）⇒ ⇒ 下游若实现 RTL / TB / 命名工具，MUST 按这 10 个字段产出 manifest；**端口面与命名规则一字未改** ⇒ ⇒ 现有产物解析不受影响 |
| `AxiLiteMatrix2x2`（`include/axi4/axi4_lite_matrix.h`）的窗口表 · 同批 `AxiInterconnect4x4` / `AxiLiteCrossbar` | ⚠️ **收窄一个「编译通过但未定义」的配置**：**两窗口重叠**的 map 现在**编译期拒收**（`axi-window-overlap-guard`）。此前：2×2 按「s0 优先」**静默错路由**（该解**未被任何规范性契约定义** ⇒ 属未定义行为），4×4 / crossbar 同样静默错路由 ⇒ ⇒ 本项把三者统一为**编译期失败** | 2026-11-30 | change `axi-interconnect-window-overlap-guard-2026-11` · ADR-081 口径 **A** | **迁移指引**：① 把重叠窗口改为**不重叠**；同一从口的不连续区间可用 `AxiLiteMapWindow` 的**两个不重叠窗口指向同一 `target`** 表达（`AxiAddrWindow` 无 `target` ⇒ 窗口下标恒等于从口下标 ⇒ 重叠只能造成错路由）② 若确需「高优先级匹配」语义 ⇒ 属**独立 change**（本项明文不提供，且**顺序不再构成优先级**）③ 非重叠表的**运行期行为逐位不变**（端口面 / 路由 / 仲裁 / DECERR 均不受影响） |
| UART RX demo 的 `data` / 采样点（`examples/spinalhdl-ported/uart_rx/uart_rx_top.h`（⚠️ 原 `uart_rx.cpp` · 2026-11-21 迁移后已删除）） | **① 解出的字节不再位反转**（旧：线上 LSB first ⇒ 解出的是**位反转**的字节，例：线上 `0x10` ⇒ 解出 `0x08`）· **② 采样点随 `prescale` 缩放**（旧：硬编码 `div == 4` ⇒ 只对 `prescale == 9` 成立 ⇒ 别的 `prescale` 在**位的前沿**采样）| 2026-11-12 | D6 + D7（实测缺陷 · 见 `.rddf/checks/decision-request-uart-rx-defects-2026-11.md`） | **无需迁移**（旧行为是错的）· ⚠️ 下游若**依赖**旧的位反转结果 ⇒ 那是在依赖一个缺陷 ⇒ 需改 |\n
| CLI 的产物卫生默认档（`ch::rtl_emit::CliOptions::emit_hygiene` · `tools/cpphdl-emit-rtl`） | **默认 off → on**（ADR-072 **D7**）：不带任何 flag 时产出的 `top.v` 现在**不含** blanket `lint_off`，且带 `default_nettype none` + 元数据头 + 剪零引用信号 + proxy 恒等直通 ⇒ ⇒ 逃生口 = `--no-emit-hygiene`（旧形态） | 2026-11-17 | `rtl-productization-surface-2026-11` **T12** · ADR-072 **D7** | **只改 CLI 层**：库层 `EmitOptions{}` / `verilogwriter(ctx)` **不动**（`EmitOptions{}.emit_hygiene == false`）⇒ ⇒ 49 处 ctx-only 调用点的产物**逐字节不变**。下游若**逐字节**比对 CLI 旧产物 ⇒ MUST 加 `--no-emit-hygiene` |
| 手写 FIFO demo 的 `full` 端口（`samples/fifo_example.cpp` + `examples/spinalhdl-ported/fifo/fifo_top.h`（⚠️ 原 `stream_fifo_example.cpp` · 2026-11-21 迁移后已删除）） | **`full` 的门限修正**：旧写法在**完整指针**空间里比 `wr+1 == rd` ⇒ 门限 = `2^(addr_width+1)-1`（N=16 ⇒ 31）⇒ **永不置位** ⇒ 第 N+1 次写入起地址混叠 ⇒ ⇒ 改为经典方案（**地址位相等 + wrap 位不同** ⇒ 容量 = N）| 2026-11-12 | D5（实测缺陷 · 见 `.rddf/checks/decision-request-fifo-full-threshold-2026-11.md`） | **无需迁移**（旧行为是错的）；若曾依赖「`full` 恒 0」，该依赖本就不成立 ⇒ 现在 `full` 会在满时正确置位。⚠️ 库组件 `chlib::sync_fifo` **未变**（它一直是对的）|

| `riscv::AddressDecoder` 的**端口面**（`include/cpu/riscv/address_decoder.h`）· `riscv::rv32i_mem_map.h` 的**符号限定名** | ① **端口面 +4 输出**：`spi_cs` / `i2c_cs` / `pwm_cs` / `dma_cs` ⇒ ⇒ **总片选 9**（2 TCM + 7 MMIO）+ `error_cs` ⇒ ⇒ **公开面变更**（端口名 / 方向 / 位宽不变 ⇒ ⇒ 仅**数量**变）<br>② **7 个 MMIO 段的基址 / 容量由**手写**改**派生**自 `rv32i_mem_map.h`（**单一真相**）⇒ ⇒ **取值逐项不变**（`ADDR_CLINT_BASE` 等仍是 `0x80100000` …）⇒ ⇒ **零可观测变化**<br>③ ⚠️ **ODR 隐患已修**：`rv32i_mem_map.h` 的 include 原在 `namespace riscv { … }` **内部** ⇒ ⇒ 其符号落进 `riscv::riscv::kItcm` ⇒ ⇒ 而直接 include 它的 TU 里是 `riscv::kItcm` ⇒ ⇒ **两个 TU 里是两个不同实体** ⇒ ⇒ **ODR 违规**（且「谁先 include」决定符号落哪 ⇒ ⇒ **顺序依赖**）⇒ ⇒ 已把 include 移到 namespace **之外** | 2026-11-24 | change `rv32i-soc-mmio-channel-2026-11`（G-6）| ⚠️ **迁移指引**：① 下游若**实例化** `AddressDecoder` ⇒ ⇒ **新增的 4 个输出端口 MUST 被消费或显式 tie 0**（本仓的「未驱动输入」纪律针对输入；输出未消费 ⇒ ⇒ 判据里请显式断言「该片选在本用例中为 0」以免**静默漂移**）② 下游若曾写 `riscv::riscv::kItcm`（**意外的嵌套名**）⇒ ⇒ **MUST 改为 `riscv::kItcm` ⇒ ⇒ 否则**编译失败**（这是**修复**而非破坏）③ 既有片选与其取值**零变化** ⇒ ⇒ 既有消费者**零改动** |
| **RV32I 核的两根「提交事件」端口**：`Rv32iCoreTop::obs_data_write_en`（`examples/riscv-mini/src/rv32i_core_top.h`）· `Rv32iPipeline::dbg_wb_write_en`（`include/cpu/pipeline/rv32i_pipeline.h`） | ⚠️ **语义订正**（2026-11-24 · change `rv32i-commit-event-pulse-2026-11`）：两端口由「**电平**」改为「**单拍脉冲**（与事件时长无关）」⇒ ⇒ **端口名 / 方向 / 位宽全部不变**（核端口面仍 **34** ⇒ ⇒ C6 快照不动）⇒ ⇒ **功能面零变化**（`data_write_en` 仍是**功能信号** ⇒ ⇒ D-L1 的写握手次数恒为 1）⇒ ⇒ **观测面语义变化**：反压（`mem_stall`）期间不再持续为高 ⇒ ⇒ 「按事件计数」的观测面不再把**停顿拍数**算进**事件次数** ⇒ ⇒ **期望值变得可手推** | 2026-11-24 | change `rv32i-commit-event-pulse-2026-11`（capability `rv32i-commit-path` 的 **MODIFIED**）| ⚠️ **迁移指引**：下游若把这两根端口当「**电平**」用（如「高电平持续 ⇒ 事务未完成」）⇒ ⇒ MUST 改判「**该拍发生了事件**」⇒ ⇒ 「连续高电平拍数」不再等于「事件次数」⇒ ⇒ 计数类判据 MUST 改为**脉冲计数**（今日**零可观测变化** ⇒ ⇒ 既有 golden 逐项不变 ⇒ ⇒ 仅含反压的程序会看到差异）|

| `riscv::AddressDecoder` 的**端口面**（`include/cpu/riscv/address_decoder.h`）· `riscv::kMmioBytes`（`include/cpu/riscv/rv32i_mem_map.h`） | ① **端口面 +1 输出**：`timer_cs`（**具名**）⇒ ⇒ **片选 10 个**（2 TCM + **8 MMIO**）+ `error_cs` ⇒ ⇒ **11** 个片选类输出 ⇒ ⇒ **公开面变更**（既有端口名 / 方向 / 位宽不变）<br>② **MMIO 窗口由 7 段扩到 8 段**：`kMmioBytes` 由 `0x7000` → **`0x8000`**（TIMER 段**追加在末尾** `0x8010_7000` ⇒ ⇒ **既有 7 段的基址 / 取值逐项不变**）<br>③ ⚠️ **核内 pre-cache 分流的窗口随之右移一格**：`in_mmio()` / `kMmioBase + kMmioBytes` ⇒ ⇒ 地址 `0x8010_7000..0x8010_7FFF` 由「落进 D-L1」改为「走 MMIO 通道」⇒ ⇒ **既有程序零影响**（无程序触碰该段）⇒ ⇒ 该段在 SoC 侧由 crossbar 映射到 TIMER / `ERR`（S4b P3） | 2026-11-27 | change `rv32i-soc-peripherals-interconnect-2026-11`（**D-1** · S4b-P2）| ⚠️ **迁移指引**：① 下游若**实例化** `AddressDecoder` ⇒ ⇒ **新增的 `timer_cs` 输出 MUST 被消费或显式断言为 0**（输出未消费 ⇒ ⇒ 判据里请显式断言「该片选在本用例中为 0」以免**静默漂移**）② 下游若把 `kMmioBytes` 当「**7 段**的常量」硬编码 ⇒ ⇒ MUST 改为派生读取 （`0x7000` → `0x8000`）③ 下游若自带 MMIO 窗口表 ⇒ ⇒ MUST 与库层表对齐（否则**地址路由错位** ⇒ ⇒ 编译期 `static_assert` 拦不住跨仓副本 ⇒ ⇒ 需自建断言）|
| `chlib` stream 组件（`include/chlib/stream*.h` · `include/chlib/fifo.h`） | ⚠️ **行为订正（dated；标称路径逐位不变）**：`stream_arbiter_round_robin` stall 期选中/payload 稳定（`last_grant` 仅 `output.fire` 推进）· `stream_join` ready 加 `AND_{j≠i} valid[j]` 门控 · `stream_s2m_pipe` 补 1 深度 skid buffer（`input.ready` 含 skid 占用项）· `stream_fifo`/`sync_fifo` 支持任意 `DEPTH >= 1`（`DEPTH=1` 容量=1）与末尾可选 `flush`（取代 ADR-045 §2.3 的 2 的幂约束）· `stream_fork(..., false)` 改为真异步（取代 ADR-057 D2 建图期拒绝）· width adapter 默认 `padding=false` 非整数倍宽度编译期 `static_assert` 拒收（`padding=true` 显式允许） | 2026-12-16 | ADR-091（Accepted）· change `stream-interface-gap-remediation-2026-12` | 下游若按旧缺陷边缘建期望值 MUST 复核；默认位向量路径 / 整数倍默认调用逐位不变；详见 ADR-091 D3.3/D3.5/D3.6 与 `.rddf/checks/chlib-naming-honesty-registry.md` |
| `ch::interconnect::WindowTable<Map,S,ADDR_W>` 的 map 契约（`include/interconnect/window_desc.h`） | ⚠️ **契约变更**：移除 `N==S`（token `interconnect-window-n-ne-s` 退役）；`Map::windows` 元素类型 `WindowDesc` → `RoutedWindowDesc`（新增 fail-closed token `interconnect-window-desc-invalid` / `interconnect-window-target-invalid`）；`decode` 返回命中窗 `target`（`kErr`/未命中统一映射错误档 `S`）；几何单窗口 `WindowDesc` 消费者（`ch-cache` / `ch-dev`）API 不变 | 2026-12-29 | **ADR-103**（Accepted 2026-12-29）· change `fabric-window-target-2026-12` | 迁移：每个路由 map 元素改 `RoutedWindowDesc{base,size,target}` 并显式补 `target = 原窗口下标 i`（identity ⇒ 行为逐位不变）；多窗同 target / `kErr` 窗显式声明；`WindowTable` map 必须为 `RoutedWindowDesc`（C 数组） |
### **已弃用（尚未移除）**

| 符号 | 弃用日 | 依据 | 移除窗口 | 迁移指引 |
|---|---|---|---|---|
| `ch_bool` / `port<ch_bool>` 上的 `&&` / `\|\|` | 2026-10-19 | ADR-036 | ⚠️ **日历锁：最早 2027-04-17** | 改用 `&` / `\|`；mixed 语义 MUST 写成显式 nonzero-test（`(lhs != 0_d) & rhs`） |
| `ICacheComplete` / `DCacheComplete` | 2026-10-20 | ADR-039 / ADR-041 | （尚无窗口） | 改用 `ICacheSync` / `DCacheSync`（或 `_async` 变体） |
| `AxiLiteSlave` | 2026-12-25 | ADR-094 §7 G5 | 就绪矩阵全满足 + 下游窗口届满（复审目标日 2027-06-30 · 流程触发点：新层 AXI4-Lite 从端能力立项/就位 · 任何触及 `include/axi4/**` 的 change 启动） | 不建议新设计采用；继任能力尚未确立；现有下游暂无可执行替换路径 |
| `AxiToAxiLiteConverter` | 2026-12-25 | ADR-094 §7 G5 | 同上 | 不建议新设计采用；继任能力尚未确立；现有下游暂无可执行替换路径 |
| `AxiLiteToAxiAdapter` | 2026-12-25 | ADR-094 §7 G5 | 同上 | 不建议新设计采用；继任能力尚未确立；现有下游暂无可执行替换路径 |
| `AxiLiteMatrix2x2` | 2026-12-25 | ADR-094 §7 G5 | 同上 | 不建议新设计采用；继任能力尚未确立；现有下游暂无可执行替换路径 |

> ⚠️ **本节的规则**：
> - **移除 / 改名**任何**公开符号** ⇒ ⇒ MUST 在本节加一行（符号 · 日期 · 依据 · 迁移指引）
>   ⇒ ⇒ 否则护栏 `scripts/verify_public_api_visibility.sh`（R2）**红**。
> - 本节登记的符号 MUST **确实不存在**于当前源码（⇒ ⇒ R2 的「登记了仍存在的符号 ⇒ 红」）
>   ⇒ ⇒ ⇒ 「删了又加回来」必须同步删登记行。
> - 本节 MUST **非空**（⇒ ⇒ 防「登记表被清空 ⇒ 静默缩面」）⇒ ⇒ R2。
> - **机器探针**在 `.rddf/checks/public-api-removals.tsv`（逐符号 / 逐文件族 · 四种 kind ·
>   判定在**剥掉注释与字符串字面量之后**进行）⇒ ⇒ 本节是**人读**的（含迁移指引），
>   tsv 是**机器读**的 ⇒ 两者由护栏 **R5/R6** 双向绑定（探针 id MUST 出现在本节）。

## ⚠️ **新增公开符号（非行为变更）**（2026-11-17 起登记）

> **为什么需要这一节**：新增**符号**（既不是新头文件、也不是移除）此前**没有落点**
> ⇒ ⇒ 「公开面扩张」只能靠 diff 逐行看 ⇒ ⇒ 不可检索。
> ⚠️ **与相邻两节的分工**：已移除 / 改名 = **符号级消失** · 行为变更 = **还在但变了** ·
> 本节 = **新增**（含新增重载）。

| 符号 | 归属头 | 日期 | 依据 | 迁移指引 |
|---|---|---|---|---|
| `riscv::kDram` / `riscv::kReserved` / `riscv::kDramBytes` · `riscv::in_dram(uint64_t)` | `include/cpu/riscv/rv32i_mem_map.h` | 2026-12-06 | change `rv32i-full-l2-dram-2026-12`（**b1** 批 · Q3 定案）· **ADR-086 D1**（地址由 ADR 钉死）| **新增**（无迁移）：主存段 `kDram` = `0xF001_0000` · **16 KiB**（Q3）⇒ ⇒ 路由到 **s3 = L2**；预留段 `kReserved` = `0xF000_0000` · 4 KiB ⇒ ⇒ 路由到 **s2**（**不接设备** · tie 0）⇒ ⇒ 两段与既有段**两两不重叠**（编译期 `static_assert`）⇒ ⇒ **禁**在别处手写这两个地址 |
| `Rv32iFullCoreTop` 的 `d_*`（22 根）/ `i_*`（29 根）**AXI4-full 主口** | `examples/riscv-full/src/rv32i_full_core_top.h` | 2026-12-02 | change `rv32i-full-interconnect-2026-12`（**a1**）· ADR-078 **D5** | 新接法：接 `AxiInterconnect4x4` 的 m0 / m1；⚠️ **I 侧含 ID · D 侧不含** ⇒ 两侧的 B/R 通道方向不同，勿混用 |
| `FullSocInterconnectMap`（窗口表 · `windows[]` 4 条）· 新头 `examples/riscv-full-soc/src/full_soc_interconnect_map.h` | 同左 | 2026-12-02 | change `rv32i-full-interconnect-2026-12`（**a2**）· ADR-081（窗口不重叠的编译期护栏） | **产品与判据同源** ⇒ ⇒ 改表即改判据（`test_full_interconnect` 的 U1–U6 直接读该表）；⚠️ `AxiAddrWindow` **无 `target` 字段** ⇒ ⇒ **窗口下标 == 从口下标** ⇒ ⇒ 「指错从口」只能靠「不进表」表达 |
| `axi4::AxiDmaLiteRegs` | `include/axi4/peripherals/axi_dma_lite_regs.h` | 2026-12-02 | change `rv32i-full-dma-boot-2026-12`（ADR-078 D6）| **新增**（无迁移）：`AxiDma` 的 AXI4-Lite 寄存器窗口（`CTRL`/`STATUS`/`SRC_ADDR`/`DST_ADDR`/`LENGTH`，未映射 ⇒ DECERR）|
| `axi4::TcmAxiPortMux` | `include/axi4/tcm_axi_port_mux.h` | 2026-12-01 | change `rv32i-full-soc-assembly-2026-12`（ADR-084 D1 = B · D2 合同）| **新增**（无迁移）：共享 AXI4 从口的 2:1 单事务串行 mux；m0 = 只读（AR/R）· m1 = 五通道 · `rst_n` 低有效 |
| `riscv::FullIfStage` | `include/cpu/pipeline/stages/full_if_stage.h` | 2026-12-01 | change `rv32i-full-fetch-bus-2026-11`（ADR-079 D1 · fork）| **新增**（无迁移）：full 线取指变体，端口面与 `riscv::IfStage` 逐字相同；`instr_ready` 语义 = 「请求已被接受」（`data` = `ready` + 1）|
| `riscv::Rv32iFullPipeline` | `include/cpu/pipeline/rv32i_full_pipeline.h` | 2026-12-01 | 同上 | **新增**（无迁移）：full 线流水线顶层；7 个 `ch_layer` 与类型名与共享顶层相同，取指换 `FullIfStage` |
| `axi4::TcmAxiSlave` 的 `rst_n` 端口（`ch_in<ch_bool>`） | `include/axi4/tcm_axi_slave.h` | 2026-12-01 | **ADR-084**（Accepted 2026-11-30）· change `axi-tcm-slave-rst-n-2026-12` | ⚠️ **新增端口**（低有效复位 · 时钟沿生效）· 配套：9 个状态寄存器全部改用 `select(!io().rst_n, <init>, ...)` 复位 pattern ⇒ ⇒ **实例化点 MUST 显式驱动**（未接线 = 永久复位 ⇒ D 路径全零 ⇒ 零编译错误的静默破坏）⇒ 迁移 = 实例化点加一行 `xxx.io().rst_n <<= <低有效复位源>;` |
| `riscv::kMmioBase` / `riscv::kMmioBytes` / `riscv::kMmioSegmentBytes` · `riscv::kClint` / `kUart` / `kGpio` / `kSpi` / `riscv::kI2c` / `kPwm` / `kDma` · `riscv::in_mmio(uint64_t)` | `include/cpu/riscv/rv32i_mem_map.h` | 2026-11-24 | change `rv32i-soc-mmio-channel-2026-11`（G-6「MMIO 地址表 = **库层全表** + SoC 装配」）| **新增**（无迁移）：**7 个 MMIO 段**（每段 **4 KB** · 自 `0x8010_0000` **顺延派生** ⇒ ⇒ 禁手写 `0x7000`）· `in_mmio()` 是「核内 pre-cache 分流」的**唯一**判据（**方向 MUST 是「∈ MMIO 段」** ⇒ ⇒ 取反会让字节地址 0 落进 MMIO 旁路 ⇒ ⇒ 核级 TB 挂死 ⇒ ⇒ G-9 订正块）|
| `riscv::ADDR_SPI_BASE` / `ADDR_I2C_BASE` / `ADDR_PWM_BASE` / `ADDR_DMA_BASE` · `ADDR_CLINT_SIZE` / `ADDR_UART_SIZE` / `ADDR_GPIO_SIZE` / `ADDR_SPI_SIZE` / `ADDR_I2C_SIZE` / `ADDR_PWM_SIZE` / `ADDR_DMA_SIZE` · `ADDR_SPI_END` / `ADDR_I2C_END` / `ADDR_PWM_END` / `ADDR_DMA_END` | `include/cpu/riscv/address_decoder.h` | 2026-11-24 | 同上 | **新增**（无迁移）：全部**派生**自 `rv32i_mem_map.h`（禁手写第二份）⇒ ⇒ 既有 `ADDR_CLINT_BASE` / `ADDR_UART_BASE` / `ADDR_GPIO_BASE` 的**取值逐项不变** ⇒ ⇒ 既有消费者**零改动** |
| `riscv::LUI(uint32_t rd, uint32_t imm_hi20)` | `include/cpu/riscv/rv32i_asm_encode.h` | 2026-11-24 | change `rv32i-soc-mmio-channel-2026-11`（S4a-P5）| **新增**（无迁移）：与 `AUIPC` 配对 —— `AUIPC` 是 `pc + imm`（opcode 0x17）⇒ ⇒ **不能**与 PC 无关地装载一个基址；SoC 级程序需要 `x4 = 0x8010_2000`（`kGpio.base`）⇒ ⇒ 只能靠 `LUI`（opcode 0x37）⇒ ⇒ 编码 `(imm_hi20 << 12) | (rd << 7) | 0x37` · 与手算常量在 TB 里 `static_assert` 交叉校验 |
| `ch::toVerilog(const std::string &, Component &, const EmitOptions &)` | `include/codegen_verilog.h` | 2026-11-17 | ADR-072 决策 **D1-b**（**新增**带根入口；ctx-only 入口 = **非产品遗留路径**） | **新增**（无迁移）：既有 `toVerilog(path, ctx[, options])` 的签名与产物**逐字节不变** ⇒ ⇒ 下游既有代码零动作；要拿**产品端口面**（根组件自有 `__io`）MUST 改用本重载 |
| `ch::make_flat_module_view(Component &, bool)` | `include/codegen_verilog.h` | 2026-11-17 | 同上（端口选择 = **根组件自有 `__io`**） | **新增**（无迁移）：与 `make_flat_module_view(ctx, …)` 的差异**只有端口面**（后代 `ch_out` 不上顶层） |
| `ch::rtl_emit::VerifOpKind::Record` / `ExpectSeqSelf` / `ExpectSeqStep` / `ExpectSeqCount` + `VerifOp` 的 `port2` / `seq_n` / `seq_lag` / `seq_value` / `seq_count` + `kVerifHistoryDepth` | `include/rtl_emit/verif.h` | 2026-11-21 | **ADR-076** D1（`.verif` 原语集增补：历史/序列判据） | **新增**（无迁移）：既有 `.verif` 的语义与渲染产物**逐字节不变**（护栏 ⑥' 新鲜度 ✓）；新原语的**参数**是扫描期求值的**字面量** ⇒ ⇒ 不引入表达式 ⇒ ⇒ ADR-074 D2 的「IR 无表达式」不变量保持 |
| `riscv::kTimer`（`include/cpu/riscv/rv32i_mem_map.h`）· `riscv::ADDR_TIMER_BASE` / `ADDR_TIMER_SIZE` / `ADDR_TIMER_END`（`include/cpu/riscv/address_decoder.h`） | `include/cpu/riscv/rv32i_mem_map.h` · `include/cpu/riscv/address_decoder.h` | 2026-11-27 | change `rv32i-soc-peripherals-interconnect-2026-11`（**D-1** · S4b-P2：TIMER 段**追加在末尾** ⇒ ⇒ **既有 7 段零移动**）| **新增**（无迁移）：`kTimer.base = 0x80107000` · `size = 4 KB` ⇒ ⇒ **全部派生**（`kMmioBase + 7 × kMmioSegmentBytes`）⇒ ⇒ 禁手写第二份 |
| `axi4::axi_window_overlap` / `axi4::axi_windows_non_overlapping` / `axi4::axi_first_overlapping_pair` | `include/axi4/interconnect_common.h` | 2026-11-30 | change `axi-interconnect-window-overlap-guard-2026-11` · ADR-081（Accepted rev.4）| **新增**（无迁移）：**纯 constexpr** 编译期判据（窗口重叠 / 整表两两不重叠 / 首个重叠窗口对）⇒ 只在 `static_assert` 上下文求值 ⇒ **不产生运行期代码**、端口面与运行期行为**零变化**；泛型 ⇒ `AxiAddrWindow` 与 `AxiLiteMapWindow` 同型可用（禁写两份） |
| `ch_stream::isFree()` · `ch_stream::queue<DEPTH>()` | `include/bundle/stream_bundle.h` · `include/bundle/stream_bundle_member_inlines.h` | 2026-12-16 | ADR-091 D2#1/#2 · change `stream-interface-gap-remediation-2026-12` | **新增**（无迁移）：`isFree() = !valid \| ready`；`queue<DEPTH>()` 返回 `StreamFifoResult<T,DEPTH>`，不自动改写调用方 ready |
| `stream_fifo` / `stream_queue` 的 `flush` 入参 · `sync_fifo` 显式 `DEPTH` + 末尾 `flush` 入参 | `include/chlib/stream.h` · `include/chlib/fifo.h` | 2026-12-16 | 同上（D2#4/#5 · D3.2） | **新增**（默认值不变、存量调用零改动）：`DEPTH >= 1` 任意深度；`flush` 为末尾可选实参 |
| `stream_arbiter_engine` · `stream_arbiter_lower_first` · `stream_arbiter_sequential_order` | `include/chlib/stream.h` | 2026-12-16 | 同上（D2#11/#12/#13 · D3.4） | **新增**（无迁移）：策略 × 锁单引擎；既有 priority / round_robin / lock 为薄封装（行为见上表） |
| `stream_mux_with_select` · `stream_demux_with_select` · `stream_join_combine` · `stream_transaction_extender` · `stream_transaction_counter` | `include/chlib/stream.h` · `include/chlib/stream_transaction.h` | 2026-12-16 | 同上（D2#16/#18/#19 · D3.7/D3.8） | **新增**（无迁移）：safe-select（joinSel 同步握手）· N 路异构 Bundle 汇合 · 事务展长/计数（`noDelay=false`） |
| `stream_width_order`（`stream_width_adapter` / `stream_narrow_to_wide` / `stream_wide_to_narrow` 的 `ORDER`/`PADDING` 模板参） | `include/chlib/stream_width_adapter.h` | 2026-12-16 | 同上（D2#9/#10 · D3.5） | **新增**（默认 `LOWER_FIRST` / `padding=false` 保持既有行为）：非整数倍默认编译期拒收，`PADDING=true` 显式允许 |
| `ch::ch_stream_component::ChStreamMux<N, T>` / `ChStreamMuxPorts<N, T>` | `include/ch-stream/ch_stream_mux.h`（聚合入口 `include/ch-stream.h`） | 2026-12-25 | **ADR-100**（Accepted 2026-12-25）· change `stream-component-library-2026-12` | **新增**（无迁移）：`chlib::stream_mux` 的薄 Component 包装（平铺具名端口 `in{i}_payload`/`in{i}_valid`/`in{i}_ready` · `select` · `out_payload`/`out_valid`/`out_ready`）；路数支持集 `{2,3,4,8}`；`T ∈ {ch_uint<W> (W<=64), ch_bool}`；无 `rst_n` |
| `ch::noc::RoutePorts<Payload,DEG>` / `NocLinkPort<I,WTotal>` / `Mesh2DXY<W,H>` / `NocRouterCore<Payload,Route>` / `NocRouter<Payload,Route>` / `NocMesh2D<W,H,Payload>` / `NocMesh2DBuilder<W,H,Payload>` / `MeshLocalPorts<W,H,Payload>` / `LocalPortsView` concept | `include/noc/**` + 聚合入口 `include/noc.h` | 2026-12-27 | **ADR-102**（Accepted 2026-12-26）· change `noc-routing-layer` | **新增**（无迁移）：多跳路由层（`Route` 双模型 + `Route::Ports` 绑定 · `NocRouter`/`NocMesh2D` 薄 Component · 平铺具名端口 `p{i}_*` / `l{n}_*` · `W_total <= 64` 编译期守卫）；与既有 `include/interconnect/**` 零重叠 |
| `ch::interconnect::RoutedWindowDesc` · `ch::interconnect::kErr` · 泛型 `window_overlap` / `window_is_valid` / `window_fits` / `windows_non_overlapping`（C 数组 + `std::array`）· `is_routed_window_map<Map>` | `include/interconnect/window_desc.h` | 2026-12-29 | **ADR-103**（Accepted 2026-12-29）· change `fabric-window-target-2026-12` | **新增**（无迁移）：`RoutedWindowDesc` 非聚合三参 `constexpr` ctor（禁两参/默认实参）· `kErr = 0xFFFF'FFFFu`（与 `axi4::kErr` 等值）；`WindowTable<Map,S,ADDR_W>` 的 `Map::windows` 元素类型 MUST 为 `RoutedWindowDesc`；下游若自定义路由 map ⇒ 显式补 `target = 原窗口下标 i`（identity 行为逐位不变） |

## ⚠️ **状态标注**（**既非移除、亦非新增** · 2026-11-30 起登记）

> **为什么需要这一节**：有些公开符号**既没有被移除、也不是新增**，但其**使用状态**需要登记
> （典型 = 「仅测试使用」）⇒ ⇒ 落进「已移除 / 已改名」章会触发 **R5**（该章校验登记为已移除的符号
> **必须真的不存在**）⇒ ⇒ 落进「新增公开符号」章**语义不对** ⇒ ⇒ 故单开本节。
> ⚠️ **本节的行 MUST NOT 含粗体 `**移除**` / `**改名**` / `**物理删除**` 三个 token**
> ⇒ ⇒ 否则 R2 的行数锚点（统计区间 = 本章 → `^## 维护规则`）会破。

| 符号 | 归属头 | 状态 | 依据 | 说明 |
|---|---|---|---|---|
| `riscv::AddressDecoder` | `include/cpu/riscv/address_decoder.h` | **仅测试使用**（test-only）| ADR-083 **D3**（用户 2026-11-29 裁决 = ②「保留并登记为 test-only」）| **零生产消费者**（全仓只在 `examples/riscv-mini/tests/test_riscv_tests_soc.cpp` 里实例化）⇒ ⇒ **保留组件 + 登记状态** ⇒ ⇒ **不退役**（退役 = 跨仓编译失败 + 覆盖缩面：`local_addr` 段内偏移消失 ⇒ 「某分支减错基址」一族缺陷不可观测）⇒ ⇒ 本行**不含**「移除 / 改名 / 物理删除」粗体 token |

## 维护规则

- **新增**顶层公共头 ⇒ ⇒ **MUST** 在上表加一行（否则护栏 R4② **红**）。
- **删除**顶层公共头 ⇒ ⇒ **MUST** 从上表删行（否则护栏 R4② **红**：登记了不存在）。
- ⚠️ **登记面 = 只有「## 登记清单」这一段**（2026-11-20 起）：R4② 的①② 都只读它
  ⇒ ⇒ 下方「已移除 / 改名」「行为变更」等段是**历史记录**，其中出现的路径
  **不要求存在**、**也不构成「已登记」**。⇒ ⇒ 该段缺失 / 为空 ⇒ 护栏**红**（fail-closed，
  防止改一个段标题就把双向核对**静默关掉**）。
- ⚠️ **上表是「承诺」而不是「清单」** ⇒ ⇒ 加一行 = **接受**该头的语义承诺
  （⇒ ⇒ 公共 API 面**扩张** ⇒ ⇒ 需要 review ⇒ ⇒ ⇒ 与 P6 的「公开 API 面登记机制」
  backlog 同源 ⇒ ⇒ **本文件是该机制的第一版落地**）。

## 相关

- 护栏：`scripts/verify_hierarchical_p8.sh`（R1 / R2 / R2' / R3 / R4① / R4②）
- capability：`hierarchical-equivalence-public-helper`（P8 的公共面契约）
- 既有 capability：`rtl-hierarchical-output`（产物契约 —— **不**由本文件登记）
