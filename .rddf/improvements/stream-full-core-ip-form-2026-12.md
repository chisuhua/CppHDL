---
name: stream-full-core-ip-form-2026-12
priority: P1
source: >-
  用户目标「stream 接口版本产品线的 RTL 生成能力」+ ADR-088 D2 点名的 IP 级第二形态
  （full 核复合体 `Rv32iFullCoreTop` · 117 端口面的 stream 装配）从未设计与实现；
  ADR-090（Accepted · 2026-12-15）为本项的设计裁定
phase: phase-6
category: axi4
type: feature
状态: "✅ **已完成并归档**（2026-12-16 归档） · 原记录：approved（planner 2026-12-15）"
状态依据: >-
  planner 2026-12-15 起草（5 段 + 验收标准）并完成 metis 第 1 轮 review 逐条处置
  （见 `## metis 结论`）；设计权威 = ADR-090（Accepted）；批准登记 =
  `.rddf/improvement-approved.md`（已批准提案表）⇒ 已实施并归档（验收 PASS · 0 fail；
  change = `openspec/changes/archive/2026-12-16-stream-full-core-ip-form-2026-12/`）。
created_at: 2026-12-15
evidence: unmeasured
---

# Improvement: stream-bus 产品线 **IP 级第二形态**（`StreamFullCoreTop` · full 核复合体的本地 stream 装配）

**主题**: stream-bus 产品线并行轨（ADR-088 · FullAdapter · stream SoC · golden 差分）
- **关联 ADR**: **ADR-090**（Accepted · 2026-12-15 · IP 级第二形态设计权威）· ADR-088 D2/D3/D4/D5/D6（产品线并行轨）· ADR-077 D1（两级顶层）· ADR-078 D1（产品线归线）· ADR-084 D1=B（共口 mux · DMA 数据面腿不上引擎）· ADR-087（stream 引擎）· ADR-081（窗口表守卫）· ADR-071 v1.3（未映射取指 ⇒ 陷入）
- **关联 change**: `openspec/changes/archive/2026-12-16-stream-full-core-ip-form-2026-12/`
- **审稿指针**: `.rddf/reviews/ADR-090-stream-full-core-ip-form.md`
- **上游**: ADR-088 D2 点名但从未设计/实现；现有 stream 产品线仅 SoC 级第一形态 `StreamFullSocTop` + IP 级第三形态 `StreamRiscvMiniTop`

## 架构依据

- **ADR-090 D1–D5（Accepted）决定**（详见 ADR；此处只列落地要点）：
  1. 新 IP 级顶层 **`StreamFullCoreTop`**（`examples/stream-full-core/`）= 原样复用的 `Rv32iFullCoreTop`（117 端口 · **零改动**）+ 内部 I/D-TCM（`TcmAxiSlave<32,32,kTcmAddrWidth>` + inline `ch_mem`）+ 薄 wrapper **`StreamFullCoreIc`**（`EngineMS<2,2,32,4,32,4,StreamFullCoreDesc>` + `FullAdapter` · **无新适配器类型**）；**不是 117 端口 drop-in**（旧 117 口核产品与 `tb_rv32i_full_core` 并发零改动）。
  2. **根端口面** = 自有 **67** / 产物 **69**（+框架 2）：`ext_rst`(1) + `prog_we/prog_addr/prog_data`(3 · 写内部 I-TCM · `prog_addr` = **字索引**（低 `kTcmAddrWidth` 位，高位截断回绕）· 优先于 AXI 写 · 装载期 `ext_rst=1`) + `obs_*`(11)/`dbg_*`(17) 直通 + `axil_*`(19 直通根口 · 不进引擎) + `dma_*`(16 直通根口 → 核内共口 mux m1 · ADR-084 D1=B 不变) + 框架 2；去掉 `d_*`/`i_*` 根口；不新增 `line_id`/`store_count`/`writeback_count`。构造参数可选 `itcm_init`/`dtcm_init`（route A · `dtcm_init` 是 D-TCM 唯一预装载路径）。
  3. **引擎/地址表**：`StreamFullCoreIc.__io` = 根级 `rst_n`(1) + `FullMasterPorts` `m0{"m0_"}`（30 字段 · D 腿）· `m1{"m1_"}`（30 字段 · I 腿）+ `FullSlavePorts` `itcm{"itcm_"}` · `dtcm{"dtcm_"}`（各 30 字段）；窗表 `StreamFullCoreMap` = `{kItcm→s0, kDtcm→s1}`（逐窗 `static_assert ==` `rv32i_mem_map.h` · 复用 `FullWindowDesc` 守卫 · `N == EngineMS::kS` = 2 + N<S/N>S 编译反例）；未命中（仅经 m0/m1 到达引擎的 `kDram`/`kReserved`/其它非 MMIO 地址）⇒ 引擎 ERR ⇒ **DECERR**（读 `arlen+1` 拍逐拍 DECERR + 末拍 `rlast` + ID 回显；写末 W 后保持型 B；单拍亦满足）；取指未映射按 ADR-071 v1.3 陷入。
  4. **MMIO/静态输入边界**：程序级 MMIO 经核 pre-cache 分流直送 `axil_*` 根口（**不进引擎**）；IP 级无 MMIO 从设备 ⇒ 参考 TB/集成方 MUST 把 `axil_*` 8 根输入显式 tie 0 且**程序 MUST NOT 访问 MMIO**（否则 `AxilMmioMaster` 等 `axil_awready/wready/arready` 恒 0 ⇒ 流水线永久冻结，不是 DECERR）；无 DMA 时 `dma_*` 11 根输入 MUST tie 0。
  5. **复位**：`ext_rst` 高有效 → 顶层单次取反 `rst_n = !ext_rst` 同表达式喂 `StreamFullCoreIc.rst_n` + 两个 `TcmAxiSlave.rst_n`（I3 同窗）；wrapper `rst_n` 登记 + 在途复位/B 代际测试。
  6. **不属 SoC 根**（不走 `kind=soc` / ADR-077 D4′ 枚举）· `Rv32iFullCoreTop` 仍零 TCM（ADR-077 S4c-3a 不动）；`rtl-hierarchical-output` 的 8-module 条款不约束本形态（**必做** spec delta dated 澄清）；ADR-088 D5 legacy golden 差分对**本形态不适用**（无独立可跑孪生）。
- **既有适配器/引擎零改动**：`include/**` 不改；引擎 `kM/kS`、`FullAdapter`、`LiteAdapter` 均复用（`stream_interconnect_full.h`/`stream_interconnect.h`/`stream_interconnect_s6.h`）。
- **相邻先例**：`StreamFullSocTop`（SoC 级 · 9 口 · 含 L2/DRAM/DMA/line_id）· `StreamRiscvMiniTop`（IP 级第三形态 · 53 口 drop-in · 表 `{kDtcm}` N=S=1）· `full_core_harness.h`（test-only · 不产品化）· `riscv-full-ip-rtl-delivery-2026-12`（IP 级 legacy 117 口 RTL 产品单元 · 已归档先例）。

## 范围

- **In Scope**（固定文件集合 · 不增不减；如实现需要新增文件 MUST 先更新本表）：
  - `examples/stream-full-core/src/{stream_full_core_top.h,stream_full_core_ic.h,stream_full_core_map.h}`（`StreamFullCoreTop` / `StreamFullCoreIc` / `StreamFullCoreMap` + Desc + Engine 别名）。
  - `examples/stream-full-core/CMakeLists.txt`：**1 个 Catch2 ctest target** `test_stream_full_core`（源 = 下述唯一测试源 · `LABELS "base"` · `TIMEOUT 600` · `add_test` 注册）+ 可执行 `tb_stream_full_core`（**不进 ctest**）；`add_subdirectory(stream-full-core)` 加入 `examples/CMakeLists.txt`，`CH_TRACKED_EXAMPLE_TARGETS` += `tb_stream_full_core`。
  - 顶层装配：`Rv32iFullCoreTop` 原样 instance（`ch_layer`）+ `TcmAxiSlave` ×2 + inline `ch_mem` ×2（I/D-TCM）+ `StreamFullCoreIc` + `prog_*` 装载 mux（I-TCM；RMW 字节写、sread 1 拍）；D 腿/I 腿按 ADR-090 D3 逐根接线 + tie；`axil_*`/`dma_*` 直通根口。
  - 激励驱动 `examples/stream-full-core/tb_stream_full_core.cpp`（**三模式**：默认 C++ 验证 / `--emit-rtl` / `--emit-rtl --hierarchical`；**无 `--firmware-init`**）+ 独立手写 SV TB `examples/stream-full-core/tb_stream_full_core.sv`（**自带 `prog_*` 字索引装载序列** · 两形态共用）→ 产物顶层端口表 **69** · 层次化非退化（≥2 module 含根 `top`）。
  - 判据测试源：**唯一 1 个** `examples/stream-full-core/tests/test_stream_full_core.cpp`（可配非测试头 `stream_full_core_corpus.h`，**不得**新增第二个带 TEST_CASE/CATCH_ 的源文件）：映射路由（I-TCM 取指 + D-TCM 写/读 + 手推终值）· 写出落点证据（测试侧总线监视首选）· DMA 写路径 + `dma_b_id == dma_aw_id` · 映射写/读非零 ID 回显 · 未映射 DECERR（4-beat 读 + 单拍读 + 保持型 B）· 取指未映射 trap 三元组（钉死 `mtvec=0xF000_0000` / 跳 `0xF000_1000` / 稳态 `mepc=0xF000_0000` / `mcause=2` / `reason=2`）· wrapper 在途复位 + B 代际 · 构造初值路径；变异自证按 ADR-090 V6。
  - compile-fail 反例 ×2（`compile_fail/stream_full_core_ic_n_lt_s.cpp` / `_n_gt_s.cpp`）含 `static_assert(sizeof(Dut) > 0, "")`（ADR-081 D1′）；**扩展** `scripts/verify_stream_ic_compile_guards.sh` 为**产品表驱动**双产品（新增专属 token `stream-full-core-ic-guard-n-lt-s` / `stream-full-core-ic-guard-n-gt-s` + 逐产品 P1/P2 自测；不新建 CI 入口，沿用 ci.yml 既有两 leg + guard-reachability 双向登记）。
  - **硬门登记面（缺任一即不完成）**：
    1. `openspec/specs/examples-rtl-sim-coverage/spec.md` 的 hier 内联集合增 `stream-full-core-hier` —— 经 change 的 spec delta（MODIFIED 该 Requirement，标题逐字保留）在 archive 合并进主 spec（`stream_ip_inventory_check.py` ⑥ 双向等式；主 spec 合并前该条预期红，archive 后必绿 —— 同 `riscv-full-ip-rtl-delivery-2026-12` 先例）。
    2. `scripts/verify_example_assertion_quality.sh` 的 `CH4_ANCHOR` 为 `examples/stream-full-core/tests/test_stream_full_core.cpp` 登记一行（含语义 + 断言数下限；下限不得低于实现完成时 `real_assert_count` 的实测值，且 ≥ 20）。
    3. `examples/CMakeLists.txt::CH_TRACKED_EXAMPLE_TARGETS` += `tb_stream_full_core`；`examples/stream-full-core/CMakeLists.txt` 的 `test_stream_full_core` 带 `LABELS "base"` + `TIMEOUT 600`；若实测运行 > 300 s ⇒ 在 `.rddf/checks/runtime-budget-registry.tsv` 登记 10 列行且 `budget_s` 与 CMake TIMEOUT 一致（≤ 300 s 则不登记，与既有 `test_stream_full_riscv_mini` 同型）。
    4. 登记链：`examples/riscv-full/.rddf-line.yaml::members` += `examples/stream-full-core`；重生成 `.rddf/checks/product-lines.md`；tsv 两行（`tb_stream_full_core` `kind=target` · `stream-full-core-hier` `kind=hier`）；期望源 `.rddf/checks/examples-rtl-expectations.md#stream-full-core-rv32i-core`（手推端口表 69）；`scripts/lib/hier_r8p_expectations.py` 新增 `stream-full-core-hier` tuple；`stream-golden-manifest.md` **追加独立小节**（不得插入 §2/§3）；`.rddf/checks/input-port-required-registry.md` 登记 `StreamFullCoreIc.rst_n`（判别性用例指针 = `examples/stream-full-core/tests/test_stream_full_core.cpp`）。
    5. **stream IP 清单策略（已裁定）**：`.rddf/checks/stream-ip-inventory.tsv` 新增 `stream-full-core` 行（逐引擎腿/挂载点，经 `stream_ip_portface_check.py` ⑤ 核对通过；预期 = `Rv32iFullCoreTop` 对应 m0/m1 腿 + `TcmAxiSlave` 对应 s0/s1 腿，`a1_exposure` 按核对器实测判定）+ `scripts/lib/stream_ip_portface_check.py::TYPE_HEADER` += `StreamFullCoreIc`（否则 ⑤ fail-closed）。
    6. 锚点 before→after（逐项复算并在 change/commit 记录）：

       | 锚点 | before | after |
       |---|---|---|
       | `CTEST_TOTAL` riscv-full（lib=291 · riscv-mini=3） | 12 | **13** |
       | `EXAMPLES_TEST_SOURCES` riscv-full（riscv-mini=27） | 12 | **13** |
       | tsv `REGISTERED_TARGETS` | 19 | **20** |
       | tsv `REGISTERED_HIER` | 5 | **6** |
       | `VERILATOR_E2E_TOTAL` | lib=87, riscv-mini=1, riscv-full=1 | **不变**（不加 `verilator_e2e` 标签） |
       | `DUAL_BACKEND_PARITY_TOTAL` / `_PAIRS` | riscv-mini=74/341, riscv-full=1/0 | **不变**（不使用 `DUAL_BACKEND_TEST_PAIR` 宏） |
       | root AGENTS「examples 的 main() 程序」+ Test counts 快照 | 39 | **40** |
       | root AGENTS「其中 non-perf」 | 284（既有陈旧，实测 295） | 实测 +1 并如实记录（296），只动与本次相关行 |
       | `CH_TRACKED_EXAMPLE_TARGETS` | 现有集合 | **+`tb_stream_full_core`** |
       | runtime-budget-registry | 无该行 | 默认无；实测 >300 s 才登记 |
  - 文档更新：落点定死 = **`examples/riscv-full/AGENTS.md`** 增加 `examples/stream-full-core/` 产品指引 / 命令（三模式 + SV TB + `prog_*` 字索引 + 集成边界 + `test_stream_full_core`）；`docs/architecture/stream-bus-product-line-design.md` §9 已存在，只需在必要处补本文指针。**不**在 `examples/stream-full-core/` 新建独立 AGENTS.md（与 `examples/stream-*` 现行约定一致）。
  - 能力/spec delta：**`stream-bus-product-line` 必须同时**（a）ADD 一条 IP 级第二形态 Requirement（端口面 67/69 · 窗表 `{kItcm,kDtcm}` · DECERR/取指陷入 · 静态输入边界 · `N==S` 守卫）；（b）**MODIFIED 既有「交付 MUST 经 golden 差分回归」Requirement，标题逐字保留**，把本形态记为不适用并指向 ADR-090（主 spec 的 `## Purpose` 目前写「交付判据 MUST 是差分」⇒ 冲突必须显式处理；`## Purpose` 走归档后手工替换通道，登记为 change 的归档后手工步骤，不直接改主 spec）；**`rtl-hierarchical-output`** 落 spec delta（或 dated 澄清记录）：8-module 条款只约束核复合体，本形态不受该数字约束（必做，不得写「若需要」）。
- **Out of Scope**:
  - 修改 `Rv32iFullCoreTop`（117 端口零改动）· `StreamFullSocTop` / `StreamRiscvMiniTop` / legacy SoC（零行为/产物改动）· `include/**` 库层（引擎/适配器/缓存/核零改动）。
  - **不得把 TCM / `prog_*` 装载 mux 抽成公共库 helper**（保持本形态样例内联；跨形态复用是另立决策）。
  - L2/DRAM、`AxiDma`、`AxiDmaLiteRegs`、MMIO 外设进本 IP 形态（归 SoC 级第一形态）。
  - `axil_*` 进引擎 / 外部 MMIO 从设备 / `dma_*` 数据面进引擎（另立决策）。
  - `--emit-rtl --firmware-init` 模式（三模式定案；SV TB 自带 `prog_*` 装载）。
  - legacy 差分（ADR-088 D5 不适用；以手推 + 变异自证承接）。

## Why

- **现状**：stream-bus 产品线在 ADR-088 D2 明列三形态；当前已交付 SoC 级 `StreamFullSocTop` 与 IP 级第三形态 `StreamRiscvMiniTop`，**缺 IP 级第二形态**（full 核复合体 `Rv32iFullCoreTop` 的 stream 装配）⇒ stream 产品线在 full 线 IP 级**无 RTL 生成/产物能力**。用户目标「stream 接口版本产品线的 RTL 生成能力」在该形态缺口上未闭合。
- **漏了会怎样**：① full 线 IP 级只能用 legacy 117 口核（无 stream 装配/RTL 产物登记）或退到 SoC 级（丢失 IP 级 `obs/dbg/axil/dma` 接口面）；
  ② ADR-088 D2 点名的范围长期悬空 ⇒ 三形态声称与实现不一致；
  ③ 未映射 DECERR/取指陷入等 stream 语义仅在 SoC 级可验证（IP 级无独立判据）。
- **为什么是 P1**：ADR-090 已签批（Accepted）且用户明确选定补该形态 ⇒ 直接交付产品级 RTL 能力（新顶层 + 产物面 + 登记 + 判据）；不是可选增强。

## What Changes

1. **`stream_full_core_map.h`**：`StreamFullCoreMap` 2 窗 `{kItcm,kDtcm}` → `StreamFullCoreDesc` / `StreamFullCoreEngine = EngineMS<2,2,32,4,32,4,Desc>`；逐窗 `static_assert ==` 库层表 + `N == kS`；`kReserved` 不入表断言。
2. **`stream_full_core_ic.h`**：`StreamFullCoreIc`（`__io` = `rst_n` + `m0{"m0_"}`/`m1{"m1_"}` `FullMasterPorts` + `itcm{"itcm_"}`/`dtcm{"dtcm_"}` `FullSlavePorts`，各 30 字段；`FullSlavePorts` 不含 `rst_n`）；`create_ports()` override；`describe()` 按 inputs build 前 / outputs build 后 + 显式 `rst_n` 喂 `EngineMS::build`；腿结构体在 `__io` 内（文本护栏可见）；腿输入输出全 tie；D 腿 tie `awid/wid/arid=0`、`bready=1`、len/size/burst 转接、`bid/bresp/bvalid/rid` 不接；I 腿 `wid=0` 其余全转接；`bid/rid` 真回显。
3. **`stream_full_core_top.h`**：`StreamFullCoreTop`（root 67 自有 + 框架 2 = 69 产物）；`ch_layer<riscv_full::Rv32iFullCoreTop>` + `ch_layer<StreamFullCoreIc>` + `TcmAxiSlave` ×2 + inline `ch_mem` ×2；I-TCM `prog_*` 装载 mux（字索引低 `kTcmAddrWidth` 位、高位截断回绕、优先于 AXI 写、不写 D-TCM、RMW/sread）；d_*/i_* → ic 腿逐根 tie/转接；s0/s1 → TcmAxiSlave；axil/dma 直通；`rst_n = !ext_rst` 单次取反同窗喂 ic + 两 slave；obs/dbg 直通；可选 `itcm_init`/`dtcm_init` 构造参数（各自独立生效；默认空 = 零变化）。
4. **`tb_stream_full_core.cpp`**（三模式 + 默认 C++ 验证 + 发射 factory root `top`）· **`tb_stream_full_core.sv`**（手写 · 两形态共用 · `prog_*` 字索引装载 · 端口表 69 逐根连接 · 固定 `checks/fails` 协议）。
5. **tests**：`examples/stream-full-core/tests/test_stream_full_core.cpp`（唯一测试源；映射/DECERR/陷入/DMA/B-ID/复位/构造初值/写落点/静态输入 tie）· 变异自证清单落 change 侧 · compile_fail ×2。
6. **守卫扩展**：`scripts/verify_stream_ic_compile_guards.sh` 产品表驱动双产品 + 专属 token + 逐产品 P1/P2 self-test。
7. **登记/锚点/文档**：line member、CMake、product-lines 重生成、tsv 两行、期望源节、R8′ tuple、manifest 独立小节、input-port-required-registry 行、inventory 行 + `TYPE_HEADER`、CH4_ANCHOR 行、CH_TRACKED 行、锚点（CTEST_TOTAL riscv-full 12→13 / EXAMPLES_TEST_SOURCES riscv-full 12→13 / REGISTERED_TARGETS 19→20 / REGISTERED_HIER 5→6 / examples main 39→40 / non-perf +1 实测）；`examples/riscv-full/AGENTS.md` 产品指引。
8. **spec delta**：`stream-bus-product-line` ADD IP 形态 Requirement + MODIFIED golden 差分 Requirement（标题逐字保留；`## Purpose` 归档后手工改）；`rtl-hierarchical-output` 8-module 作用域 dated 澄清；`examples-rtl-sim-coverage` MODIFIED hier 内联集合（+`stream-full-core-hier`）。

## 验收标准

（= ADR-090 V1–V7 映射 + metis 补强；行内括注为可判形态）

- [ ] **A1=V1 端口面与复用边界**：`StreamFullCoreTop` 自有 67 / 产物 69（框架 2）端口表手推并被机械核对（名/方向/位宽）；**「diff 为空」文件集合 = `examples/riscv-full/src/rv32i_full_core_top.h` · `examples/riscv-full/tb_rv32i_full_core.cpp` · `examples/riscv-full/tb_rv32i_full_core.sv` · `examples/riscv-full/tests/full_core_harness.h`**（`git diff <base> -- <这些路径>` 为空；基线 = 派发简报声明的基线）；无新增适配器类型；无 `d_*`/`i_*`/`line_id`/`store_count`/`writeback_count` 根口；**根直通接线判据**：① `obs_*`（点名 `obs_store_count` / `obs_writeback_count` 随程序运行变化）与 `dbg_*`（点名 `dbg_illegal_reason` 在 trap 判据中体现）有行为证据；② `dma_*` 16 根逐信号覆盖表（行为：DMA 写路径 + `dma_b_id == dma_aw_id`；结构：其余由 `stream_ip_portface_check.py` 未驱动/位宽/方向检查覆盖，表落 change 侧）；③ `axil_*` 默认配置精确判据：8 根输入（`awready, wready, bresp, bvalid, arready, rdata, rresp, rvalid`）显式 tie 0 且不得未驱动；11 根输出（`awaddr, awprot, awvalid, wdata, wstrb, wvalid, bready, araddr, arprot, arvalid, rready`）在程序无 MMIO 访问时**恒不活跃** = `awvalid == 0 && wvalid == 0 && arvalid == 0`（逐拍检查；其余 8 根数据/属性/ready 输出按结构核对，不作为活跃判据）；结构检查 + 发射器 undriven 检查判定；**不要求** TB 从设备驱动下的行为证据；④ 端口表副本交叉校验由既有护栏承担（四件套 + ⑧/⑧′ + R8′），本项不另造第二份判定。
- [ ] **A2=V2 表与编译期守卫**：`StreamFullCoreMap` 两窗逐窗 `static_assert ==` 库层 `kItcm`/`kDtcm`；`static_assert(StreamFullCoreDesc::N == StreamFullCoreEngine::kS)`；扩展后的 `verify_stream_ic_compile_guards.sh` **产品表驱动**（非复制第二段），含 SoC 原样 + 新 map 正例 + `stream_full_core_ic_n_lt_s.cpp`/`_n_gt_s.cpp` 编译必红且 stderr 含 `stream-full-core-ic-guard-n-lt-s` / `stream-full-core-ic-guard-n-gt-s` + 逐产品 P1/P2 自测；反例 TU 含 `static_assert(sizeof(Dut) > 0, "")`；挂 CI + guard-reachability 双向登记。
- [ ] **A3=V3 路由 / DECERR / 陷入 / 接线**：
  - 手推固件在 `StreamFullCoreTop` 上跑通（I-TCM 取指经 I 腿→引擎→s0；D-TCM 写/读经 D 腿→引擎→s1；终值/自环/写回手推）；
  - **写出落点证据**（继承 ADR-088 D5 + 设计 I6：首选测试侧总线监视 `ic` `m0`/`m1` AW 握手地址 + W 数据；次选带下界/超时轮询读回；禁依赖紧邻 store 后的 load 读回）；
  - **DMA 写路径 + ID 回显**：经 `dma_*` 非零 `dma_aw_id` burst 写 I-TCM ⇒ 落点成立 + `dma_b_id == dma_aw_id`；覆盖多 beat / 跨窗或边界 / `bready` 反压时 B 保持；wrapper 非零 ID 映射写/读验证 TCM `bid`/`rid` 真回显；
  - **未映射 DECERR**：经 `StreamFullCoreIc` 真实腿部（m0/m1 直驱引擎）对 `kDram`/`kReserved`/其它非 MMIO 段：4-beat 读（`arlen=3`）逐拍 DECERR + 末拍 `rlast` + 非零 ID 回显；单拍读（`arlen=0`）同样 DECERR；写末 W 后保持型 B（`bresp=DECERR`，`bid` 回显）；总线无挂死；**wrapper 腿部直驱 MMIO 地址** ⇒ 同走 ERR ⇒ DECERR（不经核 pre-cache）；
  - **取指未映射**：钉死程序 `csrrw` 写 `mtvec=0xF000_0000` + `jalr` 跳 `0xF000_1000` ⇒ `dbg_illegal_reason==2` / `mcause==2` / 稳态 `mepc==0xF000_0000` / 无 `[FATAL]`；**防假 trap 活性判据**：陷阱环下 m1 腿 AR 计数跨陷阱跃迁续增（或等价可观测活性）；
  - **`prog_*` 装载边界**：`prog_addr` 为字索引（低 `kTcmAddrWidth` 位；高位截断/回绕，区别于 SoC 字节地址）有显式判据；`prog_we` 优先于 AXI 写（与 DMA/AXI 写 I-TCM 同拍竞争时按字索引写入）；`prog_*` 不写 D-TCM（对照判据）；`prog_we` 装载序列落点（测试侧监视或预装载读回，不在 store 后紧邻 load）；
  - **构造初值路径**：`itcm_init` 与 `dtcm_init` **各自**有非空判据（预装载读回/取指）+ 默认空**零变化**判据（空/短/长/末字边界：按 vector 长度逐字写入、超出 TCM 容量的行为无害/截断或按实现定义并记录）；
  - **静态输入边界**：TB `axil_*` 8 输入 tie 0 + 程序字表无 MMIO（核对）；无 DMA 时 `dma_*` 11 输入 tie 0（核对驱动表）。
- [ ] **A4=V4 复位**：`StreamFullCoreIc.rst_n` 进 `.rddf/checks/input-port-required-registry.md`（带判别性用例指针 = `examples/stream-full-core/tests/test_stream_full_core.cpp`）+ 派生清单；对交付 wrapper 本体的在途复位 + B 代际测试（复位释放后首拍不得泄漏旧事务 B）；**每个提及/模拟 `StreamFullCoreIc` 的 TEST_CASE 必须驱动 `rst_n`**（per-TEST-CASE，`verify_rst_n_wiring` 判据）；`ext_rst` 单次取反同窗驱动 ic + 两 `TcmAxiSlave` 落可判项（结构：顶层仅一处 `!ext_rst` 且同表达式连到三处；行为：单次复位后三者同时退出复位 / 在途测试）；`verify_rst_n_wiring` / `verify_input_port_required_registry` 绿。
- [ ] **A5=V5 产物面**：TB 三模式（默认 C++ / `--emit-rtl` / `--emit-rtl --hierarchical`）；两发射产物经同一手写 SV TB（`prog_*` **字索引**装载，不照抄 SoC 字节地址）+ 固定判据（`RESULT: checks=N fails=0`，N 两模式相等）；顶层端口表 == 手推 69；层次化 ≥2 module 含根 `top`；`rtl-hierarchical-output` 8-module 作用域 dated 澄清落 spec delta（必做）；tsv 两行 + 期望源 `#stream-full-core-rv32i-core` + R8′ tuple + 归线/product-lines/coverage 守恒 + `examples-rtl-sim-coverage` spec delta（+`stream-full-core-hier`）。
- [ ] **A6=V6 手推期望与变异自证**：期望值全部手推（禁抄仿真）；至少覆盖变异（每条 MUST 记录：改哪一行 / 编译确认仍可编译 / 转红的判据项 / 还原源码 + 全量重建 / 复绿）：
  「错误窗表/删映射 ⇒ 红」「D 腿 `ar_len` 误 tie ⇒ 红」「`bready` 误 tie ⇒ 红」「TCM 从腿 `bid/rid` 误 tie 0 ⇒ 红」「删任一 `dma_*` 根接线 ⇒ 红」「删末次 store W 拍 ⇒ 红」「复位连线取反/断开 ⇒ 红」「`prog_addr` word/byte 索引错位 ⇒ 红」「`prog_*` 装载 mux 断开 ⇒ 红」「`dtcm_init` 失效/未生效 ⇒ 红」；还原后全量重建再判绿（`src/**`/`include/**` 未改 ⇒ 测试二进制重建即可，但须重新编译受影响 target）；`verify_stream_ic_compile_guards.sh --self-test` 通过。
- [ ] **A7=V7 存量零回归**：`ctest -L base`（锚点）· `verify_examples_rtl_sim.sh` · `verify_examples_rtl_sim_coverage.sh` · `verify_hierarchical_rtl.sh` · `verify_hier_corpus_coverage.sh`（新增 hier 行守恒）· `verify_stream_ic_compile_guards.sh` + `--self-test` · `verify_product_lines.sh` · `verify_riscv_soc_core_ports.sh --line riscv-full`（及 `--line riscv-mini`）· `verify_rst_n_wiring.sh` · `verify_input_port_required_registry.sh` · `verify_port_naming.sh` · `verify_hierarchical_port_naming.sh` · `verify_no_duplicate_rv32i_headers.sh` · `verify_example_test_wiring.sh` · `verify_example_assertion_quality.sh` · `verify_test_counts.sh` · `verify_openspec_delta.sh` · `verify_guard_reachability.sh` · `verify_docs_links.sh` 绿（`verify_examples_rtl_sim` ⑪ ⑥ 的 `stream-full-core-hier` 在 archive 合并主 spec 后复绿）；`StreamFullSocTop`/`StreamRiscvMiniTop`/legacy 117 口核行为与产物不变。
- [ ] **A8 登记/文档/回滚**：line member + CMake + product-lines 重生成 + tsv 两行 + 期望源 + R8′ tuple + manifest 独立小节 + registry 行 + inventory 行 + `TYPE_HEADER` + CH4_ANCHOR 行 + CH_TRACKED 行 + 锚点 before→after 逐项复算；文档落点 = `examples/riscv-full/AGENTS.md` 产品指引 + 设计 §9 指针；**回滚清单 = ADR-090 §4 超集**，必须枚举本轮新增登记面：`examples/stream-full-core/` 删除 · line member 行 · `examples/CMakeLists.txt`（add_subdirectory + CH_TRACKED 行）· tsv 两行 + `REGISTERED_TARGETS` 19→20 / `REGISTERED_HIER` 5→6 回退 · 期望源 `#stream-full-core-rv32i-core` 节 · R8′ tuple · manifest 独立小节 · input-port-required-registry 行 · stream-ip-inventory 行 + `TYPE_HEADER` 的 `StreamFullCoreIc` · CH4_ANCHOR 行 · 主 spec `examples-rtl-sim-coverage` 内联集合与 `stream-bus-product-line`/`rtl-hierarchical-output` spec 变更（按 change 撤回）· 锚点回退（`CTEST_TOTAL` riscv-full 13→12 · `EXAMPLES_TEST_SOURCES` 13→12 · examples main 40→39 · non-perf 实测回退）· root AGENTS 快照 · runtime-budget 行（若加）· 重生成 product-lines；`verify_improvement_index.sh` / `verify_improvement_status_truth.sh` 绿。

## Acceptance

同 `## 验收标准`（判据只维护一处；本节为 brainstorm HARD-GATE 的固定段名，内容不复制）。

## Capabilities

- **既有 capability 扩面**：`stream-bus-product-line` —— **ADD** IP 级第二形态 Requirement（端口面 67/69、窗表 2 窗 `{kItcm,kDtcm}`、DECERR/取指陷入、静态输入边界、`N==S` 守卫）；**MODIFIED** 既有「交付 MUST 经 golden 差分回归」Requirement（标题逐字保留）：本形态无独立可跑孪生 ⇒ 差分不适用，改由手推期望 + 变异自证承接（ADR-090）；`## Purpose` 的相应改写登记为归档后手工通道（先例 = `stream-bus-composition-purpose-2026-12`）。
- **既有 capability 对齐**：`rtl-hierarchical-output` —— **必做** spec delta（或 dated 澄清记录）：8-module 条款只约束核复合体交付，本形态非核复合体/非 SoC 根 ⇒ 不受 8 约束；层次化判据 = ≥2 module 含根 `top`。
- **既有 capability 对齐**：`examples-rtl-sim-coverage` —— MODIFIED hier 内联 target 集合 +`stream-full-core-hier`（标题逐字保留；archive 合入主 spec）。
- **不新增 capability**：只扩 `stream-bus-product-line` 的形态面（与 ADR-088 同一 capability）。
- **不改**：引擎/适配器/库层语义；`Rv32iFullCoreTop` 端口与行为；legacy 117 口产品。

## Impact

- **影响面**：新增 `examples/stream-full-core/`（3 源 + 2 TB + 1 测试源 + tests 头 + compile_fail ×2 + CMakeLists）· 扩 `scripts/verify_stream_ic_compile_guards.sh` · 登记面（tsv/期望源/R8′/manifest/registry/line/CMake/product-lines/inventory/TYPE_HEADER/CH4_ANCHOR/CH_TRACKED/锚点）· spec delta 3 capability · 文档（`examples/riscv-full/AGENTS.md` 指针）；**无库层改动、无 legacy 改动**。
- **风险**：① 端口/腿 tie 错（`bready=1`、len 转接、ID 回显）⇒ A1/A3/A6 判据 + 变异；② 窗表/N==S 错位 ⇒ A2 编译反例；③ `prog_*` 字索引 vs SoC 字节地址混用 ⇒ SV TB 手推 + ADR 文档写明；④ 层次化发射跨层连接（A1 回归面）⇒ G3/G4 既有护栏 + `verify_examples_rtl_sim.sh` 两形态跑；⑤ `axil`/`dma` 静态输入未 tie ⇒ A3 驱动表核对 + undriven 门；⑥ `test_stream_full_core` 运行超 300 s ⇒ 实测后按 A5/硬门 3 登记 runtime budget。
- **成本**：新增 1 个测试源 + **1 个 ctest target**（riscv-full 桶 12→13；`EXAMPLES_TEST_SOURCES` 12→13）；新增 1 个 TB 可执行；tsv 两行（REGISTERED_TARGETS 19→20 · REGISTERED_HIER 5→6）；TB 产物面两形态跑；compile-guard 自测扩为双产品。
- **收益**：stream-bus 产品线三形态齐备（SoC 9 口 + full IP 69 口 + mini IP 53 口）；full 线 IP 级获得独立 stream RTL 产品 + 判据；`Rv32iFullCoreTop` 零回归。
- **不做会怎样**：ADR-088 D2 的 IP 级第二形态持续缺失 ⇒ full 线 IP 级无 stream 装配/产物能力。
- **回滚路径**：见 A8 超集清单（删除 `examples/stream-full-core/` + 逐项回退登记面与 spec delta + 重生成 product-lines ⇒ legacy 与既有 stream 形态零变化；库层/引擎零改动）。

## metis 结论

（预算 1/1 · metis 2026-12-15 第 1 轮 6 节输出已逐条处置；本节为 planner 写集内唯一落盘载体。）

| # | metis finding（P0/P1） | 处置 |
|---|---|---|
| 1 | 补 4 个硬门：主 spec hier 内联集合 / CH4_ANCHOR / CH_TRACKED / LABELS+TIMEOUT+预算 / root AGENTS 快照 | 已入 In Scope「硬门登记面」1–4、6 与 A5/A7/A8；锚点 before→after 表列全（含 non-perf 实测说明） |
| 2 | `stream-bus-product-line` golden 差分契约冲突；`rtl-hierarchical-output` 作用域必做 | Capabilities + In Scope spec delta + What Changes 8：ADD + MODIFIED（标题逐字保留）+ Purpose 归档后手工通道；8-module dated 澄清定「必做」 |
| 3 | 定死测试文件数 / target 名 / label / TIMEOUT / 全部锚点 before→after；消除「+1 源」矛盾 | 固定 1 测试源 + 1 ctest target `test_stream_full_core`（base/600）；锚点表列全（CTEST_TOTAL 12→13 / EXAMPLES_TEST_SOURCES 12→13 / REGISTERED_TARGETS 19→20 / REGISTERED_HIER 5→6 / 其余不变）；Impact 成本段与 In Scope 对齐 |
| 4 | 决定 stream-ip-inventory 策略 | 已裁定：登记 `stream-full-core` 行（经核对器 ⑤）+ `TYPE_HEADER` += `StreamFullCoreIc`；写入 In Scope 硬门 5 与 A8 回滚 |
| 5 | A3 补 MMIO 直驱 DECERR / `prog_*` 字索引与优先级 / 两 init 各自非空 / A6 增变异 | A3 已逐项补（含 DMA 多 beat/bready 反压、单拍+4-beat DECERR、非零 ID、trap 活性）；A6 增 word/byte 错位、mux 断开、dtcm_init 失效 + 每条变异记录 5 项 |
| 6 | A4 registry 判别性指针 / 每 TEST_CASE 驱动 rst_n / 单次取反同窗可判 | A4 已写入 |
| 7 | A1/A3 axil 精确引脚与取值、obs/dbg 点名、dma 16 根覆盖表 | A1 已写入（axil 判据按组件 `__io` 方向逐名列出 + 三请求输出恒 0；obs/dbg 点名；dma 行为+结构分工） |
| 8 | A7 补点名护栏 | A7 已补 `verify_hier_corpus_coverage` / `verify_example_assertion_quality` / `verify_test_counts` / `verify_openspec_delta` / `verify_guard_reachability` / `verify_docs_links` / `--self-test` |
| 9 | 回滚清单 = ADR-090 §4 超集并枚举新增登记面 | A8 + Impact 回滚路径已逐项枚举（含 inventory/TYPE_HEADER/CH4_ANCHOR/CH_TRACKED/spec/锚点/root AGENTS 快照） |
| 10 | 文档落点定死；diff 为空文件集合与基线；禁止抽公共库 helper；端口表交叉校验由既有护栏承担 | In Scope 文档行 + A1 列出 4 个文件与「基线 = 简报声明」；Out of Scope 明禁抽 helper；A1 ④ 交叉校验归既有护栏 |
| 边界 | `prog_we` 与 AXI/DMA 写同拍竞争、init 空/短/长/末字、DMA 多 beat/B 保持、DECERR 单拍/ID、trap 活性、复位在途 B、层次化 undriven | 分别落 A3/A4/A5/A6（见上） |

**未采纳 / 调整说明**：
- metis 建议「为每个新测试目标登记 runtime-budget 行」——调整为**实测 >300 s 才登记**（仓内既有 `test_stream_riscv_mini` / `test_stream_full_trap` TIMEOUT 600 均无 registry 行，`verify_example_test_wiring` C3 默认预算 300 s，V11 只交叉核对表内行）；如实测超 300 s 则按表登记，不留静默超时。
- metis 建议「todo/diff 基线用 change 父提交」——采纳为「基线 = 派发简报声明（`→` 后 SHA）」，不写死 HEAD，避免多会话漂移。
