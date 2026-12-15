# stream-full-core-ip-form-2026-12 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use skill_use("execute") to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.
>
> 权威引用：设计 = `docs/adr/ADR-090-stream-full-core-ip-form.md`（Accepted）；主题文档 =
> `docs/architecture/stream-bus-product-line-design.md` §9；planner 依据 =
> `.rddf/improvements/stream-full-core-ip-form-2026-12.md`（approved · A1–A8）；
> change-local 设计 = `openspec/changes/stream-full-core-ip-form-2026-12/design.md`。

**Goal:** 交付 stream-bus 产品线 IP 级第二形态 `StreamFullCoreTop`（`examples/stream-full-core/`）：
原样 `Rv32iFullCoreTop` + 内部 I/D-TCM + 薄 wrapper `StreamFullCoreIc`（M=2 `{m0=D,m1=I}` →
S=2 `{s0=I-TCM,s1=D-TCM}`），根端口面自有 67 / 产物 69，三模式 TB + 手写 SV TB + 单一 Catch2
判据源 + 全量登记链与 spec delta，满足 A1–A8 且存量零回归。

**Architecture:** 核 `Rv32iFullCoreTop` 117 口零改动；`StreamFullCoreIc` 内部 `EngineMS<2,2,...>` +
`FullAdapter` 复用（不新增适配器类型）；`StreamFullCoreTop` 提供 `prog_*` 字索引装载（`ext_rst=1`
期间写内部 I-TCM、优先于 AXI 写）、`ext_rst` 单次取反同窗驱动 ic + 两 `TcmAxiSlave`、`axil_*`/`dma_*`
直通根口（`axil` 不进引擎、`dma` 数据面腿不上引擎）。库层 `include/**` 零改动。

**Tech Stack:** C++23, CMake, Catch2 v3.7.0, Verilator（产物面）, bash 护栏。

---

### Task 1: 地址表 + 薄 wrapper + 编译期守卫扩展

**Files:** `examples/stream-full-core/src/stream_full_core_map.h` · `examples/stream-full-core/src/stream_full_core_ic.h` · `examples/stream-full-core/compile_fail/stream_full_core_ic_n_lt_s.cpp` · `examples/stream-full-core/compile_fail/stream_full_core_ic_n_gt_s.cpp` · `scripts/verify_stream_ic_compile_guards.sh`

- [x] Step 1 (Red)：先写反例 ×2（专属 token `stream-full-core-ic-guard-n-lt-s` / `-n-gt-s` + `static_assert(sizeof(Dut) > 0, "")`）与产品表驱动守卫骨架 → 新 map 正例未存在时脚本红
- [x] Step 2：`stream_full_core_map.h`（2 窗 `{kItcm,kDtcm}` · 逐窗派生断言 · `N==kS` 断言 · `kReserved` 不入表）+ `stream_full_core_ic.h`（`__io` = `rst_n` + `m0{"m0_"}`/`m1{"m1_"}` + `itcm{"itcm_"}`/`dtcm{"dtcm_"}`；`create_ports` override；inputs build 前 / outputs build 后；腿结构体在 `__io`）
- [x] Step 3 (Green)：扩展 `verify_stream_ic_compile_guards.sh` 为**产品表驱动**双产品（SoC 原样 + full-core 正例/反例 + 逐产品 P1/P2 自测）；`--self-test` 绿
- [x] Step 4：结构核对 `stream_ip_portface_check.py::TYPE_HEADER` 补 `StreamFullCoreIc`（此时先记待登记）
- [x] Step 5：按路径 commit

### Task 2: `StreamFullCoreTop` 装配 + TCM + `prog_*` 装载

**Files:** `examples/stream-full-core/src/stream_full_core_top.h`

- [x] Step 1：顶层 `__io` 根端口面（自有 67：`ext_rst` 1 + `prog_*` 3 + `obs_*` 11 + `dbg_*` 17 + `axil_*` 19 + `dma_*` 16；顺序按核心 `__io` 相对顺序保留）
- [x] Step 2：装配 `ch_layer<Rv32iFullCoreTop>` + `ch_layer<StreamFullCoreIc>` + `TcmAxiSlave` ×2 + 内联 `ch_mem` ×2；D/I 腿按 ADR-090 D3 逐根 tie/转接；`s0→itcm_slave` / `s1→dtcm_slave`；`axil_*`/`dma_*` 根直通；`obs/dbg` 直通
- [x] Step 3：`rst_n = !ext_rst` 单表达式喂 ic + 两 slave（同窗）；构造可选 `itcm_init`/`dtcm_init`
- [x] Step 4：I-TCM `prog_*` 装载 mux（字索引低 `kTcmAddrWidth` 位 · 高位截断回绕 · `prog_we` 优先于 AXI 写 · byte RMW/sread）；D-TCM 纯 AXI（`dtcm_init` 为唯一预装载）
- [x] Step 5：编译 + 最小 smoke（TB 前先过 `verify_riscv_soc_core_ports` / portface 核对预期）→ commit 前置留到 Task 4

### Task 3: TB 三模式 + 手写 SV TB + 单一 Catch2 判据源（含变异自证）

**Files:** `examples/stream-full-core/tb_stream_full_core.cpp` · `examples/stream-full-core/tb_stream_full_core.sv` · `examples/stream-full-core/tests/test_stream_full_core.cpp` · `examples/stream-full-core/tests/stream_full_core_corpus.h` · `examples/stream-full-core/CMakeLists.txt`

- [x] Step 1 (Red)：`test_stream_full_core.cpp` 先写手推判据（映射路由 · 写出落点监视 · DMA 写 + `dma_b_id==dma_aw_id` · 非零 ID 回显 · DECERR 4-beat/单拍/保持型 B/MMIO 直驱 · trap 三元组 + 活性 · wrapper 在途复位/B 代际 · `prog_*` 字索引/优先/不写 D-TCM · `itcm_init`/`dtcm_init` 各自非空 + 默认空 · axil 不活跃/静态 tie）→ 编译/运行红
- [x] Step 2：`tb_stream_full_core.cpp` 默认验证模式手推 C++ 判据 + `--emit-rtl`/`--emit-rtl --hierarchical` 模式（无 `--firmware-init`）
- [x] Step 3 (Green)：`tests/test_stream_full_core.cpp` 全绿（interpreter）；`tb_stream_full_core` 默认模式 `RESULT: checks=N fails=0`
- [x] Step 4：`tb_stream_full_core.sv`（手写 · 两形态共用 · `prog_*` 字索引装载 · 69 端口逐根连接 · 手推判据）
- [x] Step 5：变异自证（10 条：错误窗表/删映射 · D 腿 ar_len tie · bready tie · bid/rid tie 0 · 删 dma 根接线 · 删末次 store W · 复位取反/断开 · prog word/byte 错位 · prog mux 断开 · dtcm_init 失效）逐条：改行 → 编译确认 → 记录转红项 → 还原源码 + 重建受影响 target → 复绿；变异清单落 change notes
- [x] Step 6：两形态产物验证（扁平 + 层次化经 SV TB `checks/N fails=0`；端口表 69；层次化 ≥2 module 含根 `top`）

### Task 4: 登记链 / 锚点 / spec delta / 文档 / 全量验证

**Files:** `examples/riscv-full/.rddf-line.yaml` · `examples/CMakeLists.txt` · `.rddf/checks/product-lines.md` · `.rddf/checks/examples-rtl-sim-targets.tsv` · `.rddf/checks/examples-rtl-expectations.md` · `scripts/lib/hier_r8p_expectations.py` · `.rddf/checks/stream-golden-manifest.md` · `.rddf/checks/input-port-required-registry.md` · `.rddf/checks/stream-ip-inventory.tsv` · `scripts/lib/stream_ip_portface_check.py` · `scripts/verify_example_assertion_quality.sh` · `AGENTS.md` · `examples/riscv-full/AGENTS.md` · `openspec/changes/stream-full-core-ip-form-2026-12/specs/**` · change docs

- [x] Step 1：line member + `add_subdirectory` + `CH_TRACKED_EXAMPLE_TARGETS` + 重生成 `product-lines.md`
- [x] Step 2：tsv 两行（`tb_stream_full_core` target / `stream-full-core-hier` hier）+ 锚点（REGISTERED_TARGETS 19→20 · REGISTERED_HIER 5→6）+ 期望源 `#stream-full-core-rv32i-core` + R8′ tuple + manifest 独立小节 + registry 行 + inventory 行 + `TYPE_HEADER`
- [x] Step 3：CH4_ANCHOR 行 + root AGENTS 锚点（`CTEST_TOTAL` riscv-full 12→13 · `EXAMPLES_TEST_SOURCES` 12→13 · examples main 39→40 · non-perf 实测 +1）+ `examples/riscv-full/AGENTS.md` 产品指引
- [x] Step 4：spec delta 3 capability（`stream-bus-product-line` ADD + MODIFIED golden 差分；`rtl-hierarchical-output` 8-module 作用域；`examples-rtl-sim-coverage` hier 内联集合 +`stream-full-core-hier`）+ `design.md` + `tasks.md` 勾选
- [x] Step 5：全量验证（`cmake --build build -j$(nproc)`（改 examples 源则重建相关 target）· `ctest -L base` · `verify_examples_rtl_sim.sh` · `verify_examples_rtl_sim_coverage.sh` · `verify_hierarchical_rtl.sh` · `verify_hier_corpus_coverage.sh` · `verify_stream_ic_compile_guards.sh --self-test` · `verify_product_lines.sh` · `verify_riscv_soc_core_ports.sh --line riscv-full/riscv-mini` · `verify_rst_n_wiring.sh` · `verify_input_port_required_registry.sh` · `verify_port_naming.sh` · `verify_hierarchical_port_naming.sh` · `verify_no_duplicate_rv32i_headers.sh` · `verify_example_test_wiring.sh` · `verify_example_assertion_quality.sh` · `verify_test_counts.sh` · `verify_docs_links.sh`）；按路径 commit
