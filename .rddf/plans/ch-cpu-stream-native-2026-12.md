# ch-cpu-stream-native-2026-12 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use skill_use("execute") to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 按已签批 ADR-096（含 D7 R1–R8）把 `include/ch-cpu/**` 落地为独立 stream-native RV32I 微架构首期（零 `include/cpu` 依赖 · 全链路 stream · 核逻辑优先 · 单示例 `examples/ch-riscv-mini`）。

**Architecture:** 5 级 stream 流水线（IF/ID/EX/MEM/WB），级间数据面 = `ch_stream<StagePayload>` 语义（组件端口 = 扁平 `bits/valid/ready` + 父层 `ch_stream<Payload>` 接线）；控制面 = 显式带外单拍端口（`branch_flush` / `trap_flush` / `commit`，`trap > branch_flush > stall`）；共享状态（regfile / CSR）为显式组件；前端 `ChFetchUnit`/`ChDataUnit` 对外 = canonical PacketChannel A/DW/R 三通道；顶层封装 = Core + 每腿 `ChCpuAdapter`（对外平铺标量）→ TB slave。核心常量（mem-map/opcode）在 `include/ch-cpu/` 自有头独立定义。

**Tech Stack:** C++23, CMake, Catch2 v3.7.0, `include/core/**` + `include/chlib/**` + `include/bundle/**` + `include/interconnect/canonical/**`（只读复用，零 `include/cpu/**`）。

---

## 设计要点（实施约束）

- **零 `include/cpu/**`**：`include/ch-cpu/**` / `examples/ch-riscv-mini/**` / `tests/test_ch_cpu*.cpp` 不得 `#include "cpu/..."`，不得复用其类型/常量/函数（含 `rv32i_mem_map.h` / `rv32i_asm_encode.h`）；ISA 与 mem-map 常量在 ch-cpu 自有头独立定义。
- **namespace**：`ch::ch_cpu`；头文件禁 `using namespace`。
- **opcode**：自有 `kChCpuOpGet=0 / PutFull=1 / PutPartial=2`（不引用 `fields.h` 的 `kOp*`）；表外闭集拒收（master 本地消费 + 寄存单拍 `opcode_err` `& rst_n`；slave 丢弃 + 观测口）。
- **流纪律**：`valid` 不组合依赖 `ready`；`valid && !ready` payload 稳定；被 kill token 写使能组合清 0；级间缓冲用 ch-cpu 自有可 flush 1 深槽（禁 `stream_*_pipe`/`stream_fifo`）。
- **复位/tag**：每腿独立 `next_tag` 上电初值 1、`tag=((n-1) mod 2^IDW)+1`、`rst_n` 不清零；`rst_n=0` 时 `a_valid/dw_valid=0`；半笔写 + 1 深 early-DW 槽 + 孤儿丢弃 + 单拍脉冲。
- **ISA 语义**：未对齐访存沿用旧线静默对齐（含 `SH @ addr[1:0]=1` 怪癖）；9 CSR 复位/WARL（`mtvec`=0x8000_0100、`mepc` 低 2 位 0、`mtval` trap 不改写、2 拍写 `mepc`→`mcause`）；`ECALL=11`/`EBREAK=3`/其余非法 `mcause=2`；`MRET` 冻结（不 trap）；`SRET`/未定义 `imm` trap；未实现 CSR 读 0 写忽略不 trap。
- **单后端**：`add_catch_test`（无 `verilator_e2e`）；不新增 dual pair；`VERILATOR_E2E_TOTAL`/`DUAL_BACKEND_PARITY*` 不变。

## File Structure

| File | Responsibility |
|---|---|
| `include/ch-cpu/ch_cpu_mem_map.h` | 自有常量（reset PC `0x8000_0000`、`mtvec` 复位 `0x8000_0100`、CSR 地址、`tohost` `0x8001_0000`、opcode `kChCpuOp*`） |
| `include/ch-cpu/ch_cpu_ports.h` | `ChCpuAddrFields` / `ChCpuDataFields` / `ChCpuRspFields` / payloads / `ChCpuMasterPorts` / `ChCpuSlavePorts`（namespace `ch::ch_cpu`） |
| `include/ch-cpu/ch_cpu_adapter.h` | 无状态映射 + opcode 判定；D2 必改项 5 条（本地消费 / pulse / 自有 opcode / bad↔status / slave 拒收接线） |
| `include/ch-cpu/ch_cpu_decoder.h` | RV32I 解码（4 态 `illegal_reason` + `sys_trap_kind` + 控制信号） |
| `include/ch-cpu/ch_cpu_alu.h` | 组合 ALU（ADD/SUB/逻辑/移位/比较） |
| `include/ch-cpu/ch_cpu_regfile.h` | 32x32 regfile（x0 硬零 + WB→ID 写透旁路） |
| `include/ch-cpu/ch_cpu_csr.h` | 9 CSR + WARL + 2 拍 trap 写序列（`mepc`→`mcause`） |
| `include/ch-cpu/ch_cpu_pc.h` | PC / next-PC mux / 分支与 JAL/JALR 目标（EX 解析） |
| `include/ch-cpu/ch_cpu_payloads.h` | 级间 `StagePayload` bundles（IF/ID/EX/MEM/WB）+ pack/unpack 辅助 |
| `include/ch-cpu/ch_cpu_stages.h` | IF / ID / EX / MEM / WB 5 个独立 stream stage Component |
| `include/ch-cpu/ch_fetch_unit.h` | stream 版取指单元（I 腿 A/R；外部 `ch_stream<PacketChannelPayload>`；`fetch_err` 单拍脉冲；重定向作废） |
| `include/ch-cpu/ch_data_unit.h` | stream 版访存单元（D 腿 A/DW/R；`data_err` 单拍脉冲；错误响应语义） |
| `include/ch-cpu/ch_cpu_core.h` | Core 顶层（5 stage + 前端 + hazard + 控制面 + CSR/regfile 共享口 + 观测口） |
| `include/ch-cpu/AGENTS.md` | 目录契约 + 9 CSR 表 + KNOWN LIMITATIONS（与 D5 同文） |
| `tests/test_ch_cpu.cpp` | 组件级 + stream 契约 + adapter/ports 用例（V2/V3/V4） |
| `tests/test_ch_cpu_official.cpp` (+分片宏) | 官方 riscv-tests 40 个（复用既有镜像，双 TCM 布局） |
| `examples/ch-riscv-mini/ch_riscv_mini_top.h` | 示例顶层（Core + 每腿 adapter；对外平铺标量 I/D + `rst_n` + 观测口） |
| `examples/ch-riscv-mini/tb_ch_riscv_mini.cpp` | main 程序（TB 装配 RAM slave + 手推断言 + `--emit-rtl --out`） |
| `scripts/verify_ch_cpu_no_cpu_dep.sh` | 零 `include/cpu` 常驻护栏（`--self-test`） |
| `scripts/verify_examples_ch_cpu_emit.sh` | emit smoke 护栏（`--self-test`） |

---

## Tasks

### Task 1: 清理旧方向残留 + 锚点回退 + 登记基线

**Files:**
- Delete: `examples/ch-riscv-full/`, `examples/ch-riscv-mini/src/`
- Modify: `examples/CMakeLists.txt`, `examples/.non-product-lines`, `.rddf/checks/examples-rtl-sim-exclusions.tsv`, `.rddf/checks/product-lines.md`（经生成器）, `AGENTS.md`

**Steps:**
- [ ] 删除 `examples/ch-riscv-full/` 及其在 `examples/CMakeLists.txt` / `.non-product-lines` / exclusions tsv 的行；`grep -rn "ch-riscv-full\|tb_ch_riscv_full"` 零命中
- [ ] 删除 `examples/ch-riscv-mini/src/`，更新 `examples/ch-riscv-mini/CMakeLists.txt`（不引用 src）
- [ ] `AGENTS.md` 锚点回退：`main()` 55→54、`CTEST_TOTAL` lib 342→341（清理旧 ch-cpu 测试后再按新 target 增）、`product-lines.md` 重新生成
- [ ] 构建验证：`cmake --build build` 无因删除产生的悬空 target

### Task 2: `include/ch-cpu/` 基础头（ports/adapter/常量/解码/ALU/regfile/CSR/PC）

**Files:**
- Create: `include/ch-cpu/ch_cpu_mem_map.h`, `ch_cpu_ports.h`, `ch_cpu_adapter.h`, `ch_cpu_decoder.h`, `ch_cpu_alu.h`, `ch_cpu_regfile.h`, `ch_cpu_csr.h`, `ch_cpu_pc.h`

**Steps:**
- [ ] 写 `ch_cpu_ports.h`（namespace `ch::ch_cpu`；自有 `kChCpuOp*`；`bad = (status != Okay)`）
- [ ] 写 `ch_cpu_adapter.h`（D2 必改项 5 条：无 Denied 注释、master 本地消费 + 寄存单拍脉冲、slave 拒收接线、自有 opcode 常量、`bad`↔`status` 真值表）
- [ ] 写 decoder/ALU/regfile(x0 + 写透)/CSR(9 寄存器 + WARL + 2 拍写序列)/PC
- [ ] 写单测组件级用例并在 `tests/test_ch_cpu.cpp` 中验证（手推期望 + 显式 PASS/FAIL）
- [ ] 编译 + 运行测试通过

### Task 3: 级间 payload + 5 个 stream stage + stream 版前端

**Files:**
- Create: `include/ch-cpu/ch_cpu_payloads.h`, `ch_cpu_stages.h`, `ch_fetch_unit.h`（重写）, `ch_data_unit.h`（重写）

**Steps:**
- [ ] 定义 IF/ID/EX/MEM/WB payload bundles + 可 flush 1 深寄存槽辅助
- [ ] 5 个 stage Component（流端口 + 带外控制口 + 共享状态读写口；`valid` 不依赖 `ready`）
- [ ] stream 版 `ChFetchUnit`（任意地址含 0 可发起；`fetch_err` 清 `req_addr` 可重发；单拍脉冲 `& rst_n`）
- [ ] stream 版 `ChDataUnit`（A/DW/R；错误响应语义；`tag` 每腿初值 1 不清零；本地消费拒收）
- [ ] stream 契约用例（握手稳定 / 气泡 / 反压 / 复位 / 半笔写 / 拒收 / 错误脉冲）

### Task 4: `ChCpuCore` 顶层（流水线装配 + hazard + 控制面真值表 + 观测口）

**Files:**
- Create: `include/ch-cpu/ch_cpu_core.h`

**Steps:**
- [ ] 装配 5 stage + 前端 + regfile/CSR；显式 `branch_flush` / `trap_flush` / `commit` 真值表（`trap > branch_flush > stall`；kill 域严格更年轻；被 kill token 写使能清 0）
- [ ] 纯 stall hazard（无 forwarding；WB→ID 写透）
- [ ] 观测口 `fetch_err` / `data_err` / `opcode_err` / `instret` 等
- [ ] 顶层 IA 用例：微程序（ADDI/ADD/SW/LW/分支/JAL/JALR/CSR/trap/load-use）

### Task 5: `tests/test_ch_cpu.cpp` 完整判据（V2/V3/V4）

**Files:**
- Modify: `tests/test_ch_cpu.cpp`, `tests/CMakeLists.txt`

**Steps:**
- [ ] 组件级：decoder（非法 4 态 + 优先级 + `sys_trap_kind`）、ALU、regfile、hazard、CSR、exception、PC
- [ ] 流契约：反压、控制面 kill/优先级、复位陈旧响应、半笔写/early-DW、错误脉冲、拒收、adapter 必改项、编译负例 TU ×4
- [ ] 微程序覆盖 V4 清单（含 R4 静默对齐与 `SH` 怪癖 / R8 CSR / trap 2 拍写序列 / MRET 冻结 / SRET trap）
- [ ] `tests/CMakeLists.txt` 单后端 `add_catch_test(test_ch_cpu ...)`；锚点更新

### Task 6: `examples/ch-riscv-mini`（设计头无 `src/` + TB + emit smoke）

**Files:**
- Create: `examples/ch-riscv-mini/ch_riscv_mini_top.h`; modify `tb_ch_riscv_mini.cpp`（main，禁止 TEST_CASE）、`CMakeLists.txt`
- Register: `examples/CMakeLists.txt`（`CH_TRACKED_EXAMPLE_TARGETS` + 头部计数）、`examples/.non-product-lines`、exclusions tsv

**Steps:**
- [ ] 顶层 = Core + 每腿 `ChCpuAdapter`（对外平铺标量 I/D + `rst_n` + 观测口）；slave 由 TB 装配（单一平坦 RAM，I 优先 / 写 DW 优先 / R 按接受顺序）
- [ ] TB：手推断言（退休指令数不变量 + store 事件序列 + 终态内存读回，非固定拍数）；`RESULT: checks=N fails=0`；`--emit-rtl --out` 走 `rtl_emit/cli.h`（缺 `--out` exit 2）
- [ ] 运行 `tb_ch_riscv_mini` 通过 + emit smoke

### Task 7: 官方 riscv-tests（40 个）+ 预算登记

**Files:**
- Create: `tests/test_ch_cpu_official.cpp`; register in `tests/CMakeLists.txt`, `.rddf/checks/runtime-budget-registry.tsv`

**Steps:**
- [ ] 复用 `examples/riscv-mini/tests/riscv-tests/images/`（双 TCM 布局：I `0x8000_0000` / D+tohost `0x8001_0000`）；按实测拍数拆分分片二进制
- [ ] 负向对照 `tohost=3` 如实失败；排除项 `fence_i` / `ma_data`
- [ ] 实测 `kMaxCycles`/TIMEOUT 登记 tsv；`CTEST_TOTAL` 同步

### Task 8: 两条新护栏 + 共享脚本扩展 + 登记/簿记

**Files:**
- Create: `scripts/verify_ch_cpu_no_cpu_dep.sh`, `scripts/verify_examples_ch_cpu_emit.sh`
- Modify: `scripts/lib/interconnect_protocol_isolation.py`, `scripts/lib/interconnect_field_contracts.py`, `.github/workflows/ci.yml`, `.rddf/checks/guard-reachability.md`, `.rddf/checks/*`, `AGENTS.md`, `include/AGENTS.md`, `include/ch-cpu/AGENTS.md`, `examples/ch-riscv-mini/AGENTS.md`

**Steps:**
- [ ] `verify_ch_cpu_no_cpu_dep.sh`：剥注释锚定正则 `(^|[<"/])cpu/` 豁免 `ch-cpu/` + `.d` 闭包 + `--self-test`（含合法 `ch-cpu/` 正例与真 `include "cpu/` 负例）
- [ ] `verify_examples_ch_cpu_emit.sh` + `--self-test`；两条护栏挂 `ci.yml` + `guard-reachability.md`（根 AGENTS 护栏索引 61→63）
- [ ] `interconnect_protocol_isolation.py` R3 核心级 master 类别 + `--self-test`；`parse_test_case_names` 扩 `tests/test_ch_cpu*.cpp` + `--self-test`
- [ ] 登记表：canonical-fields / adapter-field-contracts / input-port-required-registry / address-map-sites / product-lines（经生成器）
- [ ] 全量护栏绿 + `verify_openspec_delta.sh` 绿 + 文档同步
