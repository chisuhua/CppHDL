---
name: ch-cpu-mem-bridge-2026-12
priority: P1
source: ADR-098（Accepted · 2026-12-21）D2/V2；用户 2026-12-21 批准 ADR-098 并指示 planner 据
  ADR 立项 （拆分为 ch-cache / bridge / mini-soc / full-soc / 多协议 wrapper）
phase: phase-6
category: cpu
type: feature
状态: "✅ **已完成并归档**（2026-12-22 归档） · 原记录：approved（planner 2026-12-21 批准 · metis 第 1 轮已处置 · 待 builder P0）"
状态依据: planner 2026-12-21 起草并批准（ADR-098 Accepted 后立项；metis 第 1 轮批量（2026-12-21，5 份合并轮）已逐条处置，见
  `## metis 结论`）
created_at: 2026-12-21
evidence: unmeasured
依赖: ADR-098, ADR-096, ADR-097, ADR-092, ADR-093, ADR-094
roadmap_ref:
  project_id: 层次化父侧落点收口 + mem 端口实参跨层支持 + RV32I ISA 缺口 + PortPolicy 三档分化
  phase: phase-6
---

# Improvement: ChCpuMemBridge —— CPU-profile ↔ canonical MemMapped 单拍桥（`include/ch-cpu`）

**主题**: stream-native cache 与 ch-riscv SoC 组合（ADR-098）

- **关联 ADR**: `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md`（**Accepted** · 2026-12-21）·
  ADR-096（CPU profile / D1 / D2 / D4 / D7 R5-R6）· ADR-092 D2a（MemMapped 规范）· ADR-093 V8（跨族桥接）·
  ADR-094 §6.4（错误应答）· ADR-097（core/riscv 分层）
- **关联 change**: `openspec/changes/ch-cpu-mem-bridge-2026-12/`（待 builder P0 由本 improvement 生成）
- **上游依赖**: 无（可与 `ch-cache-stream-native-2026-12` 并行；是 `ch-riscv-mini-soc-2026-12` 与
  `ch-riscv-full-soc-2026-12` 的硬前提）
- **审稿指针**: `.rddf/reviews/ADR-098-ch-cache-and-ch-riscv-soc.md`

## metis 结论

- **第 1 轮（2026-12-21 · 批量 5 份合并轮）已逐条处置**：
  1. **设计前置（已写入本稿，builder 不再重开）**：I 腿 CPU 侧只暴露 A 输入 + R 输出（不暴露 DW）；fabric 侧
     `MemMappedSlavePorts` 未用写输入按 tie 表常量驱动、未用写输出恒 0、全部 `ch_out` 无条件驱动；同拍读/写响应
     仲裁 = 固定优先级 `rd_beat` 优先 + `wr_resp` 1 深保持；`rd_beat.last!=1` 显式失败应答（`SlaveErr`/`bad=1`/
     `data=0`/锁存 tag）+ 观测；`opcode_err` 显式 `ch_out`（寄存单拍 `& rst_n`）覆盖表外 opcode /
     `len!=0` / `last!=1` / mask-opcode 自洽性违例；`PutFull` 要求 `DW.mask` 全 1、`PutPartial` 任意 mask，
     与 `A.mask`/`DW.mask` 一致性一并校验（违例本地消费 + `opcode_err`）。
  2. **扫描面/护栏**：bridge 测试命名 `tests/test_ch_cpu_mem_bridge.cpp` 落在既有 `tests/test_ch_cpu*.cpp`
     扫描面内（`verify_ch_cpu_no_cpu_dep.sh` C1/C2 `.d` 闭包已覆盖 `test_ch_cpu*`；字段契约 R3 亦覆盖，
     无需扩展扫描面）；`rst_n` 由 `input-port-required-registry` R2 自动要求登记 → A8 已含。
  3. **保护面措辞澄清**：保护面 = 源码/既有文档路径（ADR-098 D6 清单）；`tests/CMakeLists.txt`、`.rddf/checks/*`、
     `include/ch-cpu/AGENTS.md`、根 `AGENTS.md` 锚点属登记/文档面，允许改动（不属零 diff 面）。
  4. **可判性修正**：删去「预算 token / 如需要」等措辞；构建并发度改述为 `scripts/build-budget.sh` token +
     `nice -n 10`；A8 补 `verify_component_naming.sh` / 输入全驱动（`sim.set_input_value`）/ C4（core 下 bridge
     无 RV32I 标识、无 `using namespace`）检查。
  5. **V 映射**：本稿 = ADR-098 **V2** + V7（bridge 相关部分）；**V8**（关联 change / AC 映射回填）属 architect
     跨角色收口（planner 不写 `docs/adr/**`），不在本稿范围。

## 架构依据

- **ADR-098 D2**：`ChCpuMemBridge` 归 `include/ch-cpu`（`include/ch-cpu/core/mem_bridge.h`，最终文件名由
  change 定；namespace `ch::ch_cpu`）；ch-cache 不认识 CPU profile，bridge 是**唯一**理解 CPU profile 的地方。
- **每腿一个实例（共 2 个）**：I 腿只读特化（`kWriteCapable = false`：仅 A→`rd_req` / `rd_beat`→R，
  W 侧 tie 表 + 全部 `ch_out` 无条件驱动）；D 腿读写；共用同一组件模板。
- **端口方向（钉死）**：CPU 侧 A/DW 输入（接 `ChCpuCore` 的 `ChCpuAddrPayload`/`ChCpuDataPayload`
  stream 端口）、R 输出（接 `ChCpuRspPayload` stream 端口）；fabric 侧 `canonical::MemMappedSlavePorts`
  （宿主驱动 `rd_req`/`wr_addr`/`wr_beat` 出、读 `rd_beat`/`wr_resp` 入）。
- **I 腿 CPU 侧端口（钉死）**：只暴露 A 输入 + R 输出（**不暴露 DW**）；fabric 侧 `MemMappedSlavePorts` 未用写输入
  （`wr_beat_ready` 等）按字段契约表 tie 常量驱动，未用写输出 `wr_addr_valid`/`wr_beat_valid` 恒 0、payload 常量 0；
  全部 `ch_out` 无条件驱动。D 腿暴露 A/DW 输入 + R 输出。
- **响应仲裁（钉死）**：读写响应合流为单一 R；同拍 `rd_beat` 与 `wr_resp` 均到达时**固定优先级 `rd_beat` 优先**，
  `wr_resp` 进 1 深保持寄存器，读响应交付后的下一拍交付写响应（手推表进 change design）。
- **`rd_beat.last != 1` 失败形态**：显式失败应答 —— R `status=SlaveErr`、`bad=1`、`data=0`、`tag=锁存 tag`，
  并置 `opcode_err` 观测；不拼接后续 beat、不挂死。
- **`opcode_err`（显式 `ch_out<ch_bool>`，寄存单拍 `& rst_n`）**：覆盖 ① 表外 opcode ② `len!=0` / `last!=1` ③
  `A.mask`/`DW.mask` 不一致或 `A.opcode`/mask 自洽违例（`PutFull` 要求 `DW.mask` 全 1；`PutPartial` 允许任意 mask）
  三类事件；空闲拍不误报。全部违例本地消费（不发起事务、丢配对 DW、不等 R）。
- **映射表（显式映射、禁止按值透传；逐行登记字段契约表）**：

  | CPU profile（ADR-096 D2） | canonical MemMapped（ADR-092 D2a） |
  |---|---|
  | `A.opcode = Get`（读；`A.mask` 全 1） | `rd_req`：`opcode=kOpGet`、`addr=A.addr`、`size=A.size`（首期=log2(SW)）、`len=0`、`burst=INCR`、`id=锁存的 A.tag` |
  | `A.opcode ∈ {PutFull, PutPartial}` + `DW`（同 tag 齐备） | `wr_addr`（`opcode=kOpPutFull/kOpPutPartial`、`addr=A.addr`、`size=A.size`、`len=0`、`burst=INCR`、`id=锁存的 A.tag`）+ `wr_beat`（`data=DW.data`、`wstrb=DW.mask`、`last=1`） |
  | `rd_beat`（单拍） | `R`：`data=rd_beat.data`、`mask=全 1`、`status=norm(rd_beat.resp, rd_beat.corrupt)`、`bad=(status!=Okay)`、`tag=锁存的 A.tag`、`dst=0`、`opcode=0`、`last=1` |
  | `wr_resp` | `R`：`data=0`、`mask=0`、`status=norm(wr_resp.resp, wr_resp.corrupt)`、`bad=(status!=Okay)`、`tag=锁存的 A.tag`、`dst=0`、`opcode=0`、`last=1` |

- **`norm(resp, corrupt)`**：`resp == Okay && corrupt ⇒ SlaveErr`；其余 `resp` 原样（`ExOkay` 按非 Okay
  保守处置）；恒有 `bad == (status != Okay)`；不得出现 `bad=1 && status=Okay`。
- **`tag` 回填**：由 bridge 锁存的 CPU 请求 tag 生成（读 `A.tag`；写校验 `A.tag`/`DW.tag` 一致）；
  下游 `rd_beat.id`/`wr_resp.id` 仅可选一致性观测，**不得**直接透传回 CPU（无 ID 协议恒 0 ⇒ 失配死锁）。
- **CPU-profile 从端契约（ADR-096 D2 / D7 R5/R6）**：A/DW 可同拍/先后；**early-DW 1 深暂存槽**；
  孤儿 DW（异 tag / 复位后）丢弃 + 寄存单拍观测脉冲（`& rst_n`）；A 与 DW 同 tag 齐备**才**发下游写；
  `A.mask` 读全 1 / 写与 `DW.mask` 一致；`A.size == log2(SW)`、`len == 0`、`last == 1`；
  表外 opcode / 非法帧本地消费（不发起事务、丢配对 DW、不等 R、`opcode_err` 寄存单拍 `& rst_n`，
  空闲拍不误报、无假握手死锁）；读写响应合流到单一 R（同拍均到达显式仲裁/保持，不丢响应）；
  `rd_beat.last != 1` 显式失败/观测（不静默拼接）。
- **跨族边界**：本桥是 ADR-093 V8 / ADR-094 D3「跨族桥接待真实消费者另立 ADR」的**唯一放开点**
  （仅 CPU-profile ↔ MemMapped 单拍）；`InterconnectCrossFamilyGuard` 不变，不得放行其他隐式跨族连接。
- **复位**：与 SoC 共享**系统级同步 `rst_n`**（ADR-098 D7）——不承诺跨复位在途事务区分；
  `rst_n=0` 期间 R 输出 `valid=0`、内部暂存清除。
- **零 `include/cpu` 硬口径**：bridge 属 `include/ch-cpu/**`，不得 include `include/cpu/**` 或 `include/ch-cache/**`。
- **参数面**：`AW/IDW/DW/SW` 与所接协议 canonical 类型同源（per-protocol `IDW`：AXI4-Lite/APB/WB×2/AHB-Lite/Avalon=1；AXI4-Full/TL-UL/TL-UH=4）；`DW == 8*SW` 等固定 token 断言沿用 ADR-096 编译负例范式。

## 范围

- **In Scope**：
  - `include/ch-cpu/core/mem_bridge.h`（新文件）`ChCpuMemBridge<AW, IDW, DW, SW, kWriteCapable>`（I 只读 / D 读写）；
  - `tests/test_ch_cpu_mem_bridge.cpp`（单后端/双后端 parity，见 Acceptance；命名落在既有
    `tests/test_ch_cpu*.cpp` 扫描面内）与 `tests/CMakeLists.txt` 登记；
  - 字段契约表 `.rddf/checks/interconnect-adapter-field-contracts.md` 增 `core:ch_cpu` 行（bridge 映射/拒收/生成），
    每条绑定真实 Catch2 捕获测试名 + 改错必红变异；
  - `include/ch-cpu/AGENTS.md`（bridge 段：端口/映射/从端契约/复位/非承诺）；
  - `.rddf/checks/input-port-required-registry.md`（bridge 的 `rst_n` 行 + 判别性用例指针；测试注释不写带
    `rst_n` 组件类名）；
  - 测试计数锚点更新（新增 ctest target 时同步 `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` /
    `DUAL_BACKEND_PARITY_*`）与 `examples` 计数（如未动示例则不变）；
  - 护栏核对：`verify_ch_cpu_no_cpu_dep.sh`（主 + `--self-test`，新 test target 的 `.d` 闭包纳入）、
    `verify_header_self_contained.sh`、`verify_rst_n_wiring.sh`、`verify_input_port_required_registry.sh`（主 + `--self-test`）、
    `verify_port_naming.sh`、`verify_interconnect_field_contracts.sh`、`verify_test_counts.sh`。
- **Out of Scope**：
  - `include/ch-cache/**`（`ch-cache-stream-native-2026-12`）· SoC 组装/示例（`ch-riscv-mini-soc` / `ch-riscv-full-soc`）·
    InstructionBuffer / StoreBuffer · 多拍/burst（`len!=0`）· 其他协议桥接/跨族桥接 ·
    ADR-092/093/094/096/097 正文修改 · `include/cpu/**`、`include/interconnect/**`、`include/axi4/**`、
    `include/{chlib,core,bundle,utils}/**`、`src/**`、既有 examples（保护面零 diff）· CHI/TL-C 映射 ·
    中断/MRET/CLINT。

## Why

- `ch-cpu` 对外仅说 CPU-profile PacketChannel（A/DW/R；单拍/单 outstanding/写也等 R），而
  `include/interconnect` 的 L1/L2 与 L2 协议适配器消费 canonical MemMapped；二者之间没有桥
  ⇒ ch-cpu 无法直接接入通用互连或任何真实协议适配器。
- 桥必须独立于 cache：`ch-riscv-mini-soc`（无 cache）同样需要它；把 CPU-profile 映射写两份（cache 内 + 桥内）
  会引入第二套映射真相。
- 由 ADR-098 钉死：桥归 `include/ch-cpu`（唯一懂 CPU profile 的地方），作为 ADR-093 V8 的真实消费者落实篇。

## What Changes

- 新建 `include/ch-cpu/core/mem_bridge.h`：`ChCpuMemBridge` 组件模板 + `kWriteCapable` 只读特化；
  实现 D2 映射表、`norm`/`bad`、tag 锁存回填、CPU-profile 从端契约（early-DW/孤儿 DW/一致性/本地消费/
  `opcode_err`）、单 R 合流仲裁/保持、`rd_beat.last!=1` 失败/观测、共享系统复位行为。
- 新建 `tests/test_ch_cpu_mem_bridge.cpp`：
  - 映射逐字段用例（Get→rd_req；PutFull/PutPartial→wr_addr+wr_beat；wstrb=DW.mask；rd_beat→R；wr_resp→R
    的 `data=0`/`mask=0`/`dst=0`/`opcode=0`/`last=1`）；`norm`/`bad == (status != Okay)` 恒等（含
    `corrupt=1 && resp=Okay ⇒ SlaveErr`、`ExOkay`/`Retry`/`Denied`）；
  - tag 锁存回填（下游 id=0 路径 / 下游 id 与锁存不一致仅观测）；`IDW=1` 变体 tag 回绕（正常事务 2 值循环；
    可用模板实例化 + 双后端）；
  - CPU-profile 从端契约：A/DW 同拍/先后；early-DW 1 深槽；异 tag/非写 A 孤儿 DW 丢弃 + 寄存单拍观测脉冲
    （槽占又来 DW 丢新 + 脉冲）；`A.mask`/`DW.mask` 不一致拒收；A+DW 同 tag 齐备才发下游写；表外 opcode /
    `len!=0` / `last!=1` 本地消费（不发起事务、不等 R、`opcode_err` 寄存单拍 `& rst_n`、空闲不误报、无假握手死锁）；
  - 读写响应合流单 R 的同拍到达仲裁/保持；`rd_beat.last!=1` 显式失败/观测；
  - `rst_n=0` 期间 R `valid=0` / 内部暂存清除 / 空闲 stray 响应按 ready 排空不误上送（D7 前提，不承诺跨复位区分）；
  - I 腿只读特化：W 侧 tie 值/全 `ch_out` 驱动。
- 字段契约表新增 bridge 行（`core:ch_cpu`）+ 捕获测试名 + 各自改错必红变异；确认
  `scripts/lib/interconnect_field_contracts.py` 的 R3 扫描面已覆盖 `tests/test_ch_cpu*.cpp`
  （若新文件/用例名不在扫描模式内则扩展 + `--self-test`）。
- `include/ch-cpu/AGENTS.md` 增 bridge 小节；`input-port-required-registry.md` 增 `rst_n` 行；
  `tests/CMakeLists.txt` 注册新 test target（若双后端则带 `verilator_e2e` 标签并同步锚点）。
- 不改 `include/ch-cache/**`、SoC 示例、既有 `ChCpuAdapter`、`examples/ch-riscv-mini`。

## Acceptance

> 单一权威 = ADR-098 D2 + V2 + 本节；每条须有工具证据（命令 + 输出摘要），禁止凭 AC 文本推断。

- [ ] **A1 组件/端口/实例**：`ChCpuMemBridge` 在 `include/ch-cpu/core/mem_bridge.h`（namespace `ch::ch_cpu`）；
  I 腿只读特化（`kWriteCapable=false`：CPU 侧**只暴露 A 输入 + R 输出，不暴露 DW**；W 侧未用输入按 tie 表常量、
  未用写输出恒 0、全部 `ch_out` 无条件驱动）/ D 腿读写（A/DW 入 R 出）；每腿 1 实例（共 2）的装配断言/用例；
  fabric 侧 `canonical::MemMappedSlavePorts` 方向正确（编译期类型）；`kWriteCapable=false` 编译/端口测试；
  模板宽度负例（`DW!=8*SW` 等沿用 ADR-096 既有 token）+ 正例对照。
- [ ] **A2 映射表与真值**：D2 表逐字段成立；`norm` 与 `bad == (status != Okay)` 恒成立（含
  `corrupt=1 && resp=Okay ⇒ SlaveErr`、`ExOkay`/`Retry`/`Denied` 非 Okay）；`R.dst=0`/`opcode=0`/`last=1`；
  `len=0`/`last=1` 恒发；`A.mask` 读全 1/写与 `DW.mask` 一致（不一致拒收）。
- [ ] **A3 tag 回填与无 ID 路径**：R.tag 由锁存的 CPU tag 回填（不依赖下游 id；下游 id=0 的 AXI4-Lite 路径
  用例通过）；下游 id 与锁存不一致仅可选观测不改变交付；`IDW=1` 变体 tag 回绕用例通过。
- [ ] **A4 CPU-profile 从端契约**：A/DW 同拍/先后；early-DW 1 深槽；孤儿 DW（异 tag/非写 A/槽占又来 DW）
  丢弃 + 寄存单拍观测脉冲（`& rst_n`）；A+DW 同 tag 齐备才发下游 `wr_addr`/`wr_beat`；`A.mask` 读全 1 / 写与
  `DW.mask` 一致；`PutFull` 要求 `DW.mask` 全 1 / `PutPartial` 任意 mask（违例同路拒收）；表外 opcode /
  `len!=0` / `last!=1` 本地消费（不发起事务、不等 R）；**`opcode_err` 为显式 `ch_out<ch_bool>`**（寄存单拍 `& rst_n`，
  覆盖表外 opcode / 非法帧 / mask-opcode 违例三类，空闲不误报、无假握手死锁）；全部正反例 + 判别性断言。
- [ ] **A5 响应合流/失败形态**：读/写响应合流单一 R；同拍均到达 = 固定优先级 `rd_beat` 优先 + `wr_resp` 1 深保持
  （手推序列表，不丢响应）；`rd_beat.last!=1` 显式失败应答（R `SlaveErr`/`bad=1`/`data=0`/锁存 tag）+ `opcode_err`
  （不静默拼接）；复位行为（`rst_n=0` 时 R valid=0、状态清空、空闲 stray 排空不误上送；不承诺跨复位在途区分——D7）。
- [ ] **A6 字段契约表**：`.rddf/checks/interconnect-adapter-field-contracts.md` 增 `core:ch_cpu` 行
  （bridge 的转接/生成/拒收/tie），每条绑定 `tests/test_ch_cpu*.cpp` 真实 Catch2 捕获测试名；改错必红
  变异逐条登记；`scripts/lib/interconnect_field_contracts.py` R3 既有扫描面已覆盖 `tests/test_ch_cpu*.cpp`
  （bridge 测试命名 `tests/test_ch_cpu_mem_bridge.cpp`，无需扩展扫描面）；`verify_interconnect_field_contracts.sh` 绿。
- [ ] **A7 双后端与锚点**：组件级测试双后端 parity（interpreter + verilator，`verilator_e2e` 标签）；
  `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` 依据实增同步并在
  `verify_test_counts.sh` 通过；`CTEST_TOTAL` 若新增 target 同步更新。
- [ ] **A8 护栏/登记/零依赖**：`verify_ch_cpu_no_cpu_dep.sh`（主 + `--self-test`，含新 test target 的 `.d`
  闭包）+ `verify_header_self_contained.sh` + `verify_rst_n_wiring.sh`（测试注释不写带 `rst_n` 组件类名）+
  `verify_input_port_required_registry.sh`（主 + `--self-test`，bridge `rst_n` 行 + 用例指针；测试注释不写带
  `rst_n` 类名）+ `verify_port_naming.sh` + `verify_component_naming.sh` + `verify_test_counts.sh` 全绿；
  bridge 源文件零 `include/cpu`、零 `include/ch-cache`；**每个实例化点显式驱动全部输入端口**（测试用
  `sim.set_input_value` 驱动 `rst_n` 等）；`include/ch-cpu/core/**` C4 合规（无 RV32I 标识、无 `using namespace`）；
  `include/ch-cpu/AGENTS.md` 同步；保护面（**源码/既有文档路径**：`include/cpu/**`、`include/axi4/**`、
  `include/interconnect/**`、`include/chlib/**`、`include/core/**`、`src/**`、既有 examples、ADR-092/093/094/096/097 正文）
  零 diff（`tests/CMakeLists.txt`、`.rddf/checks/*`、`include/ch-cpu/AGENTS.md`、根 `AGENTS.md` 锚点为允许的
  登记/文档面）；全量构建 0 error（并发度取 `scripts/build-budget.sh` token，不写死 `-jN`；重构建 `nice -n 10`）；
  既有 `test_ch_cpu*` 零回归、`tb_ch_riscv_mini` 输出 `RESULT: checks=N fails=0`。

## Capabilities

- **新增**：`ch-cpu-mem-bridge` —— CPU-profile ↔ canonical MemMapped 单拍桥契约（映射真值表 ·
  `norm`/`bad` 恒等式 · tag 锁存回填 · CPU-profile 从端契约 · 响应合流 · 共享系统复位前提 ·
  `core:ch_cpu` 字段契约行）。经 change spec delta（ADDED）新增，归档后合并主 spec。
- **复用/不改**：`ch-cpu-isa-contract`（ADR-097）· `generic-interconnect-contract`（ADR-092/093/094）·
  `ch_cpu` 既有端口面（`ChCpuCore` 不动）。

## Impact

- **改动面**：`include/ch-cpu/core/mem_bridge.h`（新）· `tests/test_ch_cpu_mem_bridge.cpp`（新）·
  `tests/CMakeLists.txt` · `.rddf/checks/interconnect-adapter-field-contracts.md` ·
  `.rddf/checks/input-port-required-registry.md` · `include/ch-cpu/AGENTS.md` · 计数锚点（根 `AGENTS.md`）·
  change 文档（proposal/design/tasks，由 builder P0/P1 生成）。
- **保护面零改动**（源码/既有文档路径）：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、
  `include/ch-cache/**`（不属本 change）、`src/**`、`include/{chlib,core,bundle,utils}/**`、既有 examples、
  ADR-092/093/094/096/097 正文；登记/文档面（`tests/CMakeLists.txt`、`.rddf/checks/*`、`include/ch-cpu/AGENTS.md`、
  根 `AGENTS.md` 锚点）允许改动。
- **风险**：① 响应合流/同拍到达若缺仲裁会丢响应 ⇒ 需显式用例；② `opcode_err` 空闲拍误报 ⇒ 需寄存单拍 +
  `& rst_n` 断言；③ 下游无 ID（id=0）路径遗漏 ⇒ A3 必测；④ 双后端 parity 的 Verilator 构建成本
  （并发度取 `scripts/build-budget.sh` token）；⑤ 不扩 `ChCpuCore`/`ChCpuAdapter` 端口面（保持既有兼容）。
- **依赖**：ADR-098（Accepted）D2/V2 为设计权威；ADR-096 D2/D4/D7 为 CPU profile 与从端契约权威；
  下游：mini/full SoC 变更依赖本 change 的 bridge。
