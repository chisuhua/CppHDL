# stream-interface-hw-and-soc-2026-12 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use skill_use("execute") to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.
>
> 权威引用：决策 = ADR-088（Accepted）；形态 = `docs/architecture/stream-bus-product-line-design.md`
> rev b（§2 地址表 / §2.5 I1–I7 / §3 逐腿契约 / §4 落点 / §6 判据-suite）；change-local 增量 =
> `openspec/changes/stream-interface-hw-and-soc-2026-12/design.md`（D-1..D-5）。
> **T0 spike 已完成（设计 §7 回填）**：D3.1 形态可行；两条组件纪律 = `create_ports()` override +
> 结构体腿全 tie。

**Goal:** 交付 stream-bus 产品线的硬件件——`FullAdapter` + `EngineMS::kM/kS` + stream full SoC
（`StreamFullIc` / `StreamFullSocTop` / TB 四模式 / 独立 SV TB）+ golden manifest 差分与 DECERR/复位
判据套件 + StreamRiscvMini（后置批）——满足 ADR-088 V1–V9（映射 A1–A11），且 legacy 全绿零触碰。

**Architecture:** 引擎与 `LiteAdapter` 行为面不动；混合腿全部归一到 `FullMasterSignals`/`FullSlaveSignals`
局部对象喂 `EngineMS::build(ma, sa, desc, rst_n)`（`b2_reset.cpp:29-40` 同型）；SoC 根面 = 声明 7 + 框架 2 = 9 ·
line_id=3；地址表 4 窗 `{kItcm,kDtcm,kDram,kDma}` 派生自 `rv32i_mem_map.h` 且 `N==kS` 编译期钉死；
DMA 腿不上引擎（ADR-084 不变）。

**Tech Stack:** C++23, CMake, Catch2 v3.7.0, Verilator（产物面）, bash 护栏。

---

### Task 1 (b1): EngineMS::kM/kS + FullAdapter + 单元判据

**Files:** `include/axi4/stream_interconnect_s6.h` · `include/axi4/stream_interconnect_full.h` · `tests/test_full_adapter_fields.cpp` · `.rddf/checks/public-api-surface.md`

- [ ] Step 1 (Red)：`tests/test_full_adapter_fields.cpp` 断言 `EngineMS::kM/kS` 存在 +
      `FullAdapter::master_in/out` 对 D 型腿（22 根面模拟）逐字段转接/tie 值 → 编译失败
- [ ] Step 2：`s6.h` 加 `static constexpr unsigned kM = M, kS = S;`（零行为）；写
      `stream_interconnect_full.h`（四象限 + `requires` 守卫 + prot/ids/bready tie 表）
- [ ] Step 3 (Green)：三腿形态（D 22 / I 29 / Tcm 29+rst）各实例化编译必过；全量重建 + ctest 绿
- [ ] Step 4：M4 变异（删任一 `requires` 守卫 → 对应用例编译红）+ 还原复绿登记
- [ ] Step 5：`public-api-surface.md` 登记 kM/kS + FullAdapter；按路径 commit

### Task 2 (b2): stream 地址表 + N==S 反例 + compile-guards 脚本 + manifest 初版

**Files:** `examples/stream-full-soc/src/stream_full_soc_map.h` · `examples/stream-full-soc/compile_fail/stream_ic_n_lt_s.cpp` · `examples/stream-full-soc/compile_fail/stream_ic_n_gt_s.cpp` · `scripts/verify_stream_ic_compile_guards.sh` · `.github/workflows/ci.yml` · `.rddf/checks/guard-reachability.md` · `.rddf/checks/stream-golden-manifest.md`

- [ ] Step 1 (Red)：`verify_stream_ic_compile_guards.sh` 首跑（反例文件先写「不该编译过」的期望）→ 红
- [ ] Step 2：地址表头（逐段派生断言 + `static_assert(N == EngineMS<...>::kS)` + 差异①②注释）；
      反例 ×2（专属 token `stream-ic-n-ne-s`）；守卫脚本（token 匹配 + 编译失败断言 + `--self-test` 投毒）
- [ ] Step 3 (Green)：守卫脚本绿 + 正常 TU 编译过；挂 ci.yml + guard-reachability 双向登记
- [ ] Step 4：M7 变异（改 token → 守卫红）还原复绿；manifest 初版落基线 `60e00a6e`
- [ ] Step 5：全量重建 + 相关 ctest 绿；commit

### Task 3 (b3): StreamFullIc wrapper + rst_n 登记链 + I3 复位代际判据

**Files:** `examples/stream-full-soc/src/stream_full_ic.h` · `examples/stream-full-soc/tests/test_stream_ic_reset.cpp` · `.rddf/checks/input-port-required-registry.md` · `scripts/verify_input_port_required_registry.sh`

- [ ] Step 1 (Red)：wrapper 级判据（在途复位 + 「复位释放后第一笔写的 B 不得来自旧事务」+ I3）→ 红
- [ ] Step 2：`StreamFullIc`（`__io` = rst_n + 3×FullMasterPorts? 不——腿含 axil：`FullMasterPorts` m0/m1 +
      `LiteMasterPorts` m2 + `FullSlavePorts` s0/s1/s2 + `LiteSlavePorts` s3；`create_ports` override；
      signals 归一 + build 显式 rst_n）
- [ ] Step 3 (Green)：判据绿（interpreter）；R2 扫描面窄扩 `examples/stream-full-soc/src` + 登记行
- [ ] Step 4：M6 变异（删登记行 → R2+R1 红）还原；R3 判别性用例进 `COMPONENTS_W_RST_N` 派生链
- [ ] Step 5：全量重建 + commit

### Task 4 (b4): StreamFullSocTop + TB 四模式 + 独立 SV TB + 差分/DECERR/产物面

**Files:** `examples/stream-full-soc/src/stream_full_soc_top.h` · `examples/stream-full-soc/tb_stream_full_soc.cpp` · `examples/stream-full-soc/tb_stream_full_soc.sv` · `examples/stream-full-soc/tests/test_stream_full_diff.cpp` · `examples/stream-full-soc/tests/test_stream_full_decerr.cpp` · `examples/stream-full-soc/tests/stream_corpus.h` · `.rddf/checks/examples-rtl-sim-targets.tsv` · `.rddf/checks/examples-rtl-expectations.md`

- [ ] Step 1 (Red)：`stream_corpus.h`（P2 末 store 读回 + P3 边界集）手推期望 + 差分/DECERR 判据先写 → 红
- [ ] Step 2：`StreamFullSocTop`（legacy 9 根同构 · line_id=3 · TcmAxiSlave×2+ch_mem 照抄装载 mux ·
      FullSocL2 · AxiDmaLiteRegs · DMA/srcslave 直连保持）+ TB 四模式
- [ ] Step 3 (Green)：C++ 判据全绿（interpreter）；M1/M2/M3/M5 变异逐条投毒→红→还原→全量重建→绿，登记 M 表
- [ ] Step 4：独立 SV TB（两形态共用 · Verilator lint + 跑 · checks 手推值）+ tsv 两行 + 期望表新节
- [ ] Step 5：`--emit-rtl --hierarchical` 产物过 `verify_hierarchical_rtl` 口径 + commit

### Task 5 (b5): 归线 + 锚点表 + 文档同步 ×9 + V7 面

**Files:** `examples/riscv-full/.rddf-line.yaml` · `examples/riscv-mini/.rddf-line.yaml` · `examples/CMakeLists.txt` · `.rddf/checks/product-lines.md` · `AGENTS.md` · `include/axi4/AGENTS.md` · `include/axi4/stream_interconnect_s6.h` · `include/axi4/stream_interconnect.h` · `include/axi4/stream_interconnect_lite.h` · `include/cpu/riscv/rv32i_mem_map.h` · `examples/riscv-full/src/rv32i_full_core_top.h` · `scripts/verify_example_only_headers.sh`

- [ ] Step 1：members += + `add_subdirectory` + `gen_product_lines.py` 重生成 → C1/C2/C3 + C1b 绿
- [ ] Step 2：锚点逐项 before→after（CTEST_TOTAL / VERILATOR_E2E_TOTAL / DUAL_BACKEND_PARITY* /
      EXAMPLES_TEST_SOURCES / main() 34→+N / CH_TRACKED / EXPECTED 43→44）+ `verify_test_counts` 绿
- [ ] Step 3：文档同步 ×9（设计 §8 逐条：改哪行/谁判）；根 AGENTS 只改数字行（体积）
- [ ] Step 4：V7 判据（轮询量下界手推值 + 并发确定性触发）落地并绿
- [ ] Step 5：全量 ctest + `run_all_ported_tests.sh` + 相关护栏全绿；commit

### Task 6 (b6): StreamRiscvMini（A9 · 后置批）

**Files:** `examples/stream-riscv-mini/` · `examples/riscv-mini/.rddf-line.yaml` · 锚点行

- [ ] Step 1 (Red)：drop-in 判据（C6 快照 51 集合相等 + 产物 53 + 总线探针 DECERR + legacy 守恒
      `checks=24`）先写 → 红
- [ ] Step 2：新顶层（pipeline + InstrTCM 直连 + DCacheSync→FullAdapter→EngineMS<1,1>→TcmAxiSlave；
      表 `{kDtcm}` N=S=1；`create_ports` override）+ 四模式 TB
- [ ] Step 3 (Green)：mini 线全绿 + 守恒判据过
- [ ] Step 4：产物面（tsv + 期望表 + hier 非退化）+ M 变异登记
- [ ] Step 5：锚点同步 + commit
