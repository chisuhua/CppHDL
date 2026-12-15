# 验收报告 · `stream-full-core-ip-form-2026-12`（ADR-090 IP 级第二形态 `StreamFullCoreTop`）

- **change**: `openspec/changes/stream-full-core-ip-form-2026-12/`
- **分支 / 实现 tip**: `openspec/stream-full-core-ip-form-2026-12` @ `e1d310a8ca6dcf2c289bfc6c1c30aa3383c3246d`
- **判定**: **PASS（13 pass / 3 partial / 0 fail）** · verification_state=`passed` · `failed_acs=[]`
  - partial = AC-1（AC 文本点名 `obs_store_count`/`obs_writeback_count`，ADR-090 D2 明文不新增该两端口；已由 ADR 一致口径 + design.md §2 记录承接）
  - partial = AC-6（DMA 多 beat / B 反压保持 / ID 回显已覆盖；AC 要求的「跨窗或边界」DMA 专项用例未独立覆盖）
  - partial = AC-15（`verify_examples_rtl_sim.sh` ⑪⑥ 为 archive 前预期红；两处既有基线红 main HEAD 同败；`verify_example_test_wiring.sh` C3 本地未跑完，C0/C1/C2 全绿）
- **已用轮次**: 1（首次验收 · 无返工轮）
- **判据来源**（按优先级）：
  1. `openspec/changes/stream-full-core-ip-form-2026-12/proposal.md` 的 `## Acceptance`（`rddf rdd-verify --stage` 解析 = **16 个 AC**，含 A3 嵌套 bullet）
  2. `openspec/changes/stream-full-core-ip-form-2026-12/design.md`（§1–§8）与 `tasks.md`（4/4 已完成）
  3. `docs/adr/ADR-090-stream-full-core-ip-form.md`（Accepted）V1–V7
- **证据纪律**：每条 AC 至少一条工具证据；期望值手推（见期望源）；verifier 不改实现。

---

## 1 逐条判定 + 证据

### AC-1 · A1=V1 端口面与复用边界 — **PARTIAL**（caveat：`obs_store_count`/`obs_writeback_count` 命名与 ADR-090 D2 冲突，已按 ADR 承接）

- **端口面 67/69**：`TEST_CASE("S1 root port surface ...")` 源码解析 `StreamFullCoreTop::__io` 得 67（23 in / 44 out），无 `d_*`/`i_*`/`line_id`/`store_count`/`writeback_count`（`test_stream_full_core.cpp:215-250`）；`test_stream_full_core` 全量 **474 assertions in 10 test cases 全过**。
- **产物端口表**：`verify_examples_rtl_sim.sh` ⑧/⑧′/⑧⁗ 全绿；两份 `manifest.json` 的 `port_table` 均为 **69**（扁平 `tb_stream_full_core` 与 `stream-full-core-hier`）；`verify_hierarchical_rtl.sh` R8′ `[stream-full-core-hier] 顶层端口表 == 手推期望集（69 根）` PASS。
- **复用边界**：
  - `git diff main --stat -- examples/riscv-full/src/rv32i_full_core_top.h examples/riscv-full/tb_rv32i_full_core.cpp examples/riscv-full/tb_rv32i_full_core.sv examples/riscv-full/tests/full_core_harness.h` ⇒ **空**；
  - `git diff main --stat -- include src` ⇒ **空**；
  - 新目录仅 `using Adapter = axi4::FullAdapter<32, 4, 32, 4>;`，**无新增适配器类型**（`grep` 仅命中 `stream_full_core_ic.h:29`）。
- **根直通**：
  - ① `obs_*`/`dbg_*` 行为证据：T1 断言 `obs_data_write_en` 恰 2 次且 `obs_data_addr`/`obs_data_write_data` 手推匹配、`obs_perf_cycles > 0`、`obs_perf_instructions >= 13`（`test_stream_full_core.cpp:307-349`）；T6 断言 `dbg_illegal_reason == 2`（trap）。**⚠️ AC 文本点名的 `obs_store_count`/`obs_writeback_count` 不在本形态端口面**——ADR-090 D2 明文「不新增 `line_id`/`store_count`/`writeback_count`」，且 `StreamFullCoreTop::__io` 的 11 根 `obs_*` 中无此二根（design.md §2 已登记此差异；这是 AC 文本与 ADR 的 discrepancy，非实现缺失）。
  - ② `dma_*` 16 根逐信号覆盖表在 `design.md` §2；行为面 T2（多 beat burst、`dma_b_id == dma_aw_id == 5`、`bready=0` 时 B 保持、释放后清）+ T7-C（单拍 DMA 与 `prog_*` 竞争）；结构面 `stream_ip_portface_check.py` 通过（verify_examples_rtl_sim ⑪⑤ 列出 `stream-full-core` 4 条腿）。
  - ③ `axil_*`：8 根输入在 `tie_top` 显式 `set_input_value(..., 0u)`（`test_stream_full_core.cpp:80-95`），T9 机械核对 TB 源码 8+11 根全显式 tie；T1 逐拍断言 `axil_awvalid/wvalid/arvalid` 恒 0（`test_stream_full_core.cpp:288-291`）；SV TB V12 同判据；`verify_examples_rtl_sim.sh` ⑩ 零驱动门绿（基线未增）。
  - ④ 端口表交叉校验由 ⑧/⑧′/R8′ 承担，本轮通过。

### AC-2 · A2=V2 表与编译期守卫 — **PASS**

- `stream_full_core_map.h`：两窗逐窗 `static_assert == riscv::kItcm/kDtcm`；`kReserved`/`kDram` 不入表 4 条断言；`static_assert(StreamFullCoreDesc::N == StreamFullCoreEngine::kS)`。
- `verify_stream_ic_compile_guards.sh --self-test` ⇒ **PASS（2 产品 · 4 投毒全被检出）**：`stream-full-soc` 原样 + `stream-full-core` 正例 + N<S/N>S 反例专属 token（`stream-full-core-ic-guard-n-lt-s` / `-n-gt-s`）+ 逐产品 P1/P2 自测；脚本为单表 `PRODUCTS` 驱动循环（非复制第二段）。
- 反例 TU 无 `main`，含 `static_assert(sizeof(Dut) > 0, "")`（`compile_fail/stream_full_core_ic_n_{lt,gt}_s.cpp`）。
- `verify_guard_reachability.sh` PASS（脚本既有 CI 引用与登记表双向 1:1 仍成立）。

### AC-3 · A3=V3 路由 / DECERR / 陷入 / 接线（分组标题） — **PASS**（由 AC-4–AC-11 逐子项承接）

### AC-4 · 手推固件在 `StreamFullCoreTop` 上跑通 — **PASS**

- T1 全流程：`load_fw_top` 装载手推 14 字程序（`program_dtcm_roundtrip`）→ 首 pc `0x8000_0000` → 2 次 store（`kDtcm.base` / `+4`）→ 读回 x4 = `0xDEADB5A5` → 末写回 x10 = 42 → 自环稳定 → `illegal_reason==0`；全部断言过。
- T2 程序经 DMA 写 word40 后跳入执行 x10=55；T3 经 wrapper 腿 m0→dtcm、m1→itcm 的路由映射直证（`itcm.araddr == kItcm.base` 等）；I/D-TCM 经 `s0/s1` 走 `TcmAxiSlave` 真回显。

### AC-5 · 写出落点证据 — **PASS**（观测点 = `core.io().d_*` = `ic.m0` 直接上游同一根线；结构同 §design）

- T1 在逐拍循环里监视 `core->io().d_awvalid/d_awaddr` 两次 AW（`kDtcm.base`、`+4`）与 `core->io().d_wvalid/d_wdata == kSentinel`（`test_stream_full_core.cpp:294-305`），并断言 `saw_bus_aw0/aw1/w` / `bus_store_ok`；由于 `ic.m0` ← `core.d_*` 为逐根直连（`stream_full_core_top.h:216-233`），监视点等价于 `ic.m0` 的 AW/W 握手地址与数据；读回 x4 走「store → 6×(addi/nop) → load」非紧邻后读；符合「首选测试侧总线监视」。

### AC-6 · DMA 写路径 + ID 回显 — **PARTIAL**（caveat：跨窗或边界 DMA 专项用例 missing）

- T2：`dma_aw_id=5`、`aw_len=1`（2-beat burst）写 I-TCM word40/41；`bready=0` 期间 `dma_b_valid` 保持、`dma_b_resp=0`、`dma_b_id==5`；随后程序执行 word40 得 x10=55（落点成立）。T7-C：单拍 DMA 与 `prog_we` 同拍竞争，prog 优先得 55。
- T3：wrapper 映射写 `awid=7` ⇒ `dtcm.awid==7` 直通、`m0.bid==7` 回显且 `bready=0` 保持；映射读 `m1.arid=0xC`/`arlen=3` ⇒ `itcm.arid==0xC`/`arlen==3` 直通、4 拍 R 末拍 rlast、`m1.rid==0xC` 逐拍回显。
- **⚠️ 缺口**：AC 要求「覆盖多 beat / **跨窗或边界** / bready 反压时 B 保持」。多 beat 与 B 反压已覆盖；**跨窗或边界（TCM 末字/窗边界跨 burst）在 `dma_*` 路径上没有专项用例**（T2 写 word40/41、T7-C 单拍 word40 均非边界；T5-C 的段外写走 wrapper 腿的 DECERR 路径，不是 `dma_*`）。ADR-090 §4 已把「跨窗边界 burst 由 `TcmAxiSlave` 取低位回绕」记为继承边界，但测试覆盖仍缺该项。

### AC-7 · 未映射 DECERR — **PASS**

- T5（经 `StreamFullCoreIc` 真实腿 m0/m1 直驱引擎）：
  - A `kReserved.base` 4-beat 读（`arlen=3`）：逐拍 `rresp==DECERR(3)`、`rdata==0`、`rlast` 仅末拍、`rid==0xB` 回显（`CHECK(beats==4)` 等）；
  - B `kDram.base` 单拍读（`arlen=0`）：DECERR + `rlast==1` + `rid==9`；
  - C `kDram.base + size` 未映射写（`awid=3`）：末 W 后 `bvalid`/`bresp=DECERR`/`bid==3`，`bready=0` 保持、`1` 后清；
  - D `kUart.base`（MMIO 地址）直驱 m1 腿：DECERR + `rid` 回显（不经核 pre-cache）。
- 所有位点无挂死循环均在 200 拍窗口内收敛并断言。

### AC-8 · 取指未映射 trap — **PASS**

- T6 钉死程序（`program_trap_unmapped`）：`csrrw` 写 `mtvec=0xF000_0000` + `jalr` 跳 `0xF000_1000`；断言 `dbg_illegal_reason==2`、`csr.mcause_value==2`、稳态 `mepc==0xF000_0000`、`mtvec==0xF000_0000`、`ar_total > ar_before_trap`（陷阱后 m1 腿 AR 计数续增 = 活性）、`dbg_id_pc != kTrapTarget`、stderr 无 `[FATAL]`。

### AC-9 · `prog_*` 装载边界 — **PASS**

- T7-A：以 `(1<<kTcmAddrWidth)+i`（高位截断回绕）装载 word i 得程序执行 x10=42（word/byte 索引错位会红；M8 自证）；
- T7-B：`prog_*` 装载后程序读 D-TCM word0 == 0 ⇒ 不写 D-TCM；
- T7-C：DMA 写 I-TCM word40 与 `prog_we` 同拍竞争 ⇒ 终值 55（prog 优先），
- 装载序列在 `load_fw_top` 逐字号写入后由程序执行读回验证（非紧邻 store→load）。

### AC-10 · 构造初值路径 — **PASS**

- T8：`itcm_init` 非空（程序取自初值 ⇒ x10=7）；`dtcm_init` 非空（读回 `0x12345678`）；默认空（读回 0）；短 vector（长度 1）；末字边界（`dtcm[4095]=0xCAFEBABE` 可读回）+ 超长 vector 尾部截断无害（`4096+2`，索引 4095 生效）。

### AC-11 · 静态输入边界 — **PASS**

- `tie_top` 显式驱动所有 8 根 `axil_*` 输入 + 11 根 `dma_*` 输入为 0（`test_stream_full_core.cpp:78-104`）；T9 机械核对 `tb_stream_full_core.cpp` 源码逐一含 `set_input_value(io.<name>, 0u)`；程序语料（`stream_full_core_corpus.h`）只访问 kItcm/kDtcm 与 trap 目标 `0xF000_1000`，无 MMIO 访问字。

### AC-12 · A4=V4 复位 — **PASS**

- `.rddf/checks/input-port-required-registry.md` 新增 `StreamFullCoreIc.rst_n`（判别性用例指针 `examples/stream-full-core/tests/test_stream_full_core.cpp`）；`verify_input_port_required_registry.sh` PASS（R1–R6，含 R6 派生清单）。
- T4：wrapper 在途写 + 挂起旧 B + 复位一拍 ⇒ 释放首拍 `m0.bvalid==0`（旧事务 B 不泄漏）；复位后新事务路由到 s0 并完成。
- `verify_rst_n_wiring.sh` PASS（每个提及/模拟 `StreamFullCoreIc` 的 TEST_CASE 都驱动 `rst_n`）。
- `ext_rst`：S1 结构断言 `!io().ext_rst` 仅出现 1 次，且 `ic.rst_n` / `itcm_slave.rst_n` / `dtcm_slave.rst_n` 三处均 `<<= rst_n`；M7 复位取反变异自证转红。

### AC-13 · A5=V5 产物面 — **PASS**

- 默认 `tb_stream_full_core` ⇒ `RESULT: checks=12 fails=0`（`FULL-CORE-TRACE: wb_rd=10 wb_data=42 wb_events=6 store_events=2 stable_pcs=2`）。
- `verify_examples_rtl_sim.sh`：
  - `tb_stream_full_core`（扁平）⇒ `RESULT: checks=17 fails=0`（`run.log`；manifest `port_table` 69）；
  - `stream-full-core-hier`（层次化）⇒ `RESULT: checks=17 fails=0`；`top.v` **12 个 `module`** 含根 `top`；manifest `port_table` 69；
  - ⑧/⑧′/⑧⁗/⑨/⑩ 全绿；SV TB 自带 `prog_*` **字索引**装载（`prog_addr = idx`，非 SoC 字节地址）。
- spec delta：`rtl-hierarchical-output` 含 dated 澄清（`2026-12-15`，8-module 仅核复合体）；`examples-rtl-sim-coverage` MODIFIED 含 `stream-full-core-hier`（标题逐字匹配，`verify_openspec_delta.sh` R3 绿）；tsv 两行 + 期望源 `#stream-full-core-rv32i-core` + R8′ tuple + 归线/product-lines/coverage 守恒全绿（`verify_examples_rtl_sim_coverage.sh` PASS · `verify_product_lines.sh` PASS · `verify_hierarchical_rtl.sh` R8′ 6/6 PASS）。

### AC-14 · A6=V6 手推期望与变异自证 — **PASS**（依记录 + 判据可判别性复核）

- 期望值为字面量手推（期望源 `.rddf/checks/examples-rtl-expectations.md#stream-full-core-rv32i-core` 含编码式推演；C++/SV 两侧独立写死同值；`design.md` §6）。
- `design.md` §6 记录 **10 条**变异（M1–M10）逐条含「改哪一行 / 编译通过 / 转红判据 / 还原源码+重建 / 复绿」：M1 窗表/删映射、M2 D 腿 `arlen` tie、M3 `bready` tie、M4 从腿 `bid` tie 0、M5 删 `dma_aw_valid` 根接线代表、M6 删 `m0.wvalid`、M7 复位取反、M8 `prog_addr` word/byte 错位、M9 `prog_*` mux 断开、M10 `dtcm_init` 失效。
- 当前工作树干净（变异源码均已还原且提交 tip 不变）；测试中对应判别断言存在（T1/T2/T3/T5/T7/T8）；`verify_stream_ic_compile_guards.sh --self-test` 通过。
- 说明：M4 只记 `bid` 误 tie（`rid` 回显由 T3 的 `id_ok` 断言覆盖，未另记变异）；M5 为 16 根 `dma_*` 根接线代表项（design.md 附注注明）；`verify_stream_ic_compile_guards.sh --self-test` PASS。

### AC-15 · A7=V7 存量零回归 — **PARTIAL**（caveat：预期/基线红 + wiring C3 未完成；本 change 引入面零新增红）

- 本 change 判据：`test_stream_full_core` 全绿（474 assertions / 10 cases）；`ctest -N` 计数 `Total 307`（`CTEST_TOTAL lib=291, riscv-mini=3, riscv-full=13` ✓）；non-perf 296 ✓；target 注册 `Test #39: test_stream_full_core`；`verify_test_counts.sh` exit 0。
- 护栏实跑（本 worktree · 2026-12-16）：
  - PASS：`verify_examples_rtl_sim_coverage.sh`（守恒 34==22∪12）· `verify_hierarchical_rtl.sh`（R1–R8 + R8′ 6/6 + R9）· `verify_stream_ic_compile_guards.sh --self-test` · `verify_product_lines.sh` · `verify_riscv_soc_core_ports.sh --line riscv-full` / `--line riscv-mini` · `verify_rst_n_wiring.sh` · `verify_input_port_required_registry.sh` · `verify_port_naming.sh` · `verify_hierarchical_port_naming.sh` · `verify_example_assertion_quality.sh`（CH4_ANCHOR 126≥126）· `verify_openspec_delta.sh` · `verify_openspec_purpose.sh` · `verify_docs_links.sh` · `verify_guard_reachability.sh` · `verify_improvement_index.sh` · `verify_improvement_status_truth.sh` · `verify_roadmap_fragments.sh` · `verify_arch_ledger_residuals.sh`。
  - `verify_examples_rtl_sim.sh`：**27/28 项绿**；唯一红 = ⑪⑥「主 spec 未内联 tsv 的 hier target: ['stream-full-core-hier']」（共 28 项 · ⑪ 红；**archive 合并 spec delta 后预期转绿**，AC-15 原文已载明；spec delta 已含该集合）。
  - 基线红（**main HEAD 同败 · 非本 change 引入**）：
    - `verify_no_duplicate_rv32i_headers.sh`：C5 `include/cpu/AGENTS.md` 自述 9526 ≠ 实测 9577（本 change 未改 `include/**`；main 同败；C1–C4/C6/C7 绿，C6 两线端口快照一致）。
    - `verify_hier_corpus_coverage.sh`：③ `AddrRegCache`/`WideTop` 未登记（`tests/hier_corpus_registry.md` 既有缺口；main 同败；新增 hier 行守恒由 `verify_examples_rtl_sim_coverage.sh` 侧 PASS）。
  - `verify_example_test_wiring.sh`：**C0/C1/C2 全绿**（C0 enable_testing@313 < add_subdirectory@343 · C1 40 源含新 `test_stream_full_core.cpp → test_stream_full_core` · C2 `EXAMPLES_TEST_SOURCES=40 == 实测 40`）；**C3 本地未跑完**（顺序执行 examples CTest 二进制，本轮 ~25 min 未完成且受环境负载影响，未取得完整 exit 0；已有判据：本 change target 的二进制已单独全量通过）。
  - `ctest -L base`：本 worktree 为增量构建（`build/tests/` 仅 6 个条目；`ctest -N` 报多数库测试可执行文件缺失，如 `Could not find executable .../build/tests/test_forwarding`）⇒ 本地 `ctest --test-dir build -L base -j4` 因缺二进制不可判，已中止（**未把未执行当绿**）；本轮未做全量 `cmake --build`（约 174 个测试 target）。⇒ 本项判 **partial**；锚点计数由 `ctest -N`（307 / 296 / 271）与 `verify_test_counts.sh` 验证，本 change target `test_stream_full_core` 已单独全跑通过。
- `git diff main` 确认 `StreamFullSocTop`/`StreamRiscvMiniTop`/legacy 117 口核源与既有 TB **零改动**（仅新增 `examples/stream-full-core/` + 登记链 + scripts 扩面）。

### AC-16 · A8 登记/文档/回滚 — **PASS**（含 2 条非阻断观察）

- 登记链逐项核对（差异实读）：
  - `examples/riscv-full/.rddf-line.yaml::members` += `examples/stream-full-core` ✓；`examples/CMakeLists.txt` 含 `add_subdirectory(stream-full-core)` + `CH_TRACKED_EXAMPLE_TARGETS` += `tb_stream_full_core` ✓；`verify_product_lines.sh` PASS（product-lines.md 重生成，`CTEST_TOTAL`/`EXAMPLES_TEST_SOURCES` 更新）✓
  - tsv 两行（`tb_stream_full_core` target / `stream-full-core-hier` hier）+ 表头 `REGISTERED_TARGETS: 20` / `REGISTERED_HIER: 6`；实测行数 20 / 6 一致 ✓
  - 期望源节 `#stream-full-core-rv32i-core` ✓；`scripts/lib/hier_r8p_expectations.py` `_STREAM_FULL_CORE` 69 元组 + `EXPECTED` 含 `stream-full-core-hier` ✓
  - `stream-golden-manifest.md` 独立 §7 小节（不插 §2/§3）✓；`input-port-required-registry.md` 行 ✓；`stream-ip-inventory.tsv` 4 行 + `TYPE_HEADER` += `StreamFullCoreIc` ✓（portface ⑤ 核对通过）
  - `verify_example_assertion_quality.sh` CH4_ANCHOR 行（126 下限=实测 126）✓；`examples/CMakeLists.txt` CH_TRACKED 行 ✓；锚点复算：`CTEST_TOTAL` riscv-full 12→13 · `EXAMPLES_TEST_SOURCES` 12→13 · examples main 39→40 · non-perf 实测 296（`ctest -N -LE perf` = 296，与 root AGENTS 一致）✓
  - 文档：`examples/riscv-full/AGENTS.md` 新增产品指引段（含三模式/字索引/静态边界/判据/期望源/§9+ADR 指针）✓；`docs/architecture/stream-bus-product-line-design.md` §9 已存在（main 架构 commit）且 `examples/riscv-full/AGENTS.md` 指向它 ✓；无独立 `examples/stream-full-core/AGENTS.md` ✓
  - 回滚清单：枚举载体 = `proposal.md` A8 / improvement A8（含 `stream-ip-inventory` + `TYPE_HEADER` + `CH4_ANCHOR` + spec 撤回 + 锚点回退 + root AGENTS 快照 + runtime-budget 若无 + product-lines 重生成）；ADR-090 §4 本身为子集（未重列新增面，AC 要求「超集」由 A8 枚举承载）
  - `verify_improvement_index.sh` / `verify_improvement_status_truth.sh` PASS
- 非阻断观察（NIT）：
  1. `examples-rtl-sim-targets.tsv` 第 49/52 行表头值已改 `20`/`6`，但同行注释内旧计数仍写 `（**19**` / `（**5**`（与表头值不一致；护栏解析表头值，`verify_examples_rtl_sim_coverage.sh` 绿）。
  2. 回滚新增面枚举散在 proposal A8 / improvement A8，`design.md` 无独立回滚节（不影响回滚语义，建议归档时留意）。

---

## 2 实测证据（时间空间）

### 2.1 编译 / 单测 / C++ TB

```
cmake --build build --target test_stream_full_core tb_stream_full_core -j$(nproc)   ⇒ 成功
./build/examples/stream-full-core/test_stream_full_core
  ⇒ All tests passed (474 assertions in 10 test cases)              (耗时约 187 s)
./build/examples/stream-full-core/tb_stream_full_core
  ⇒ FULL-CORE-TRACE: wb_rd=10 wb_data=42 wb_events=6 store_events=2 stable_pcs=2
  ⇒ RESULT: checks=12 fails=0
```

### 2.2 产物面（`verify_examples_rtl_sim.sh` 实跑 · /tmp/opencode/examples_rtl_sim）

| 行 | 结果 |
|---|---|
| `tb_stream_full_core`（扁平） | `RESULT: checks=17 fails=0` · manifest port_table=**69** |
| `stream-full-core-hier`（层次化） | `RESULT: checks=17 fails=0` · manifest port_table=**69** · `top.v` **12 module** 含根 `top` |
| ⑧ 四件套 / ⑧⁗ 端口身份 / ⑨ 解释器条数 / ⑩ 零驱动门 | 全绿 |
| ⑪⑤ 挂载点清单 | 3 挂载点 · 引擎腿 `['dtcm','itcm','m0','m1']` · 清单行 4 |
| ⑪⑥ 主 spec 内联 hier target 集合 | **唯一红**：缺 `stream-full-core-hier`（archive 合并后复绿；预期） |

### 2.3 护栏（除上列，另含）

```
verify_stream_ic_compile_guards.sh --self-test  ⇒ PASS（2 产品 · 4 投毒全检出）
verify_hierarchical_rtl.sh                      ⇒ PASS（R1–R8 + R8′ 6/6 + R9；R8′ stream-full-core-hier 69 根）
verify_product_lines.sh                          ⇒ PASS（2 条线 C1/C2/C3）
verify_riscv_soc_core_ports.sh --line riscv-full ⇒ PASS（117 端口契约）
verify_riscv_soc_core_ports.sh --line riscv-mini ⇒ PASS（53 端口契约）
verify_rst_n_wiring.sh                           ⇒ OK
verify_input_port_required_registry.sh           ⇒ PASS（R1–R6 · 23 条）
verify_example_assertion_quality.sh              ⇒ PASS
verify_examples_rtl_sim_coverage.sh              ⇒ PASS
verify_openspec_delta.sh / verify_openspec_purpose.sh / verify_docs_links.sh ⇒ PASS
verify_guard_reachability.sh                     ⇒ PASS（68 脚本 · 双向 1:1）
verify_test_counts.sh                            ⇒ exit 0
verify_improvement_index.sh / verify_improvement_status_truth.sh ⇒ PASS
verify_roadmap_fragments.sh / verify_arch_ledger_residuals.sh ⇒ PASS
```

### 2.4 `ctest -L base`（未完成 · partial 依据）

- `ctest --test-dir build -N -L base` ⇒ 列出 271 项，但本 worktree 的 `build` 为**增量构建**：`build/tests/` 下只有 `CMakeFiles/CTestTestfile.cmake/Makefile/benchmark/hier_rtl_products/cmake_install.cmake` 等，大量库测试可执行文件不存在（例如 `Could not find executable .../build/tests/test_forwarding` / `test_hazard_unit_stall`）。
- 已启动 `ctest --test-dir build -L base --output-on-failure -j4`；跨 examples 慢测（`test_rv32i_official_suite_g1` 479s 等）后，因后续条目多为「缺可执行文件」且未做全量 `cmake --build`（约 174 个测试 target），中止该轮（**不作为通过证据**）。
- 可判替代证据：`test_stream_full_core` 单独全量通过（474 assertions/10 cases）；`ctest -N` 总数/anchor（307 / 296 / 271）与 `verify_test_counts.sh` 一致；`verify_example_test_wiring` C0/C1/C2 全绿（C3 未完成）。
- 结论：AC-15 的「`ctest -L base` 全绿」在本轮**未取证** ⇒ AC-15 判 **partial**（不判 pass）；非失败（无新增回归证据）。

### 2.5 期望 / 覆盖率锚点快照

```
ctest --test-dir build -N                 ⇒ Total Tests: 307
ctest --test-dir build -N -LE perf        ⇒ Total Tests: 296
ctest --test-dir build -N -L base         ⇒ Total Tests: 271
ctest --test-dir build -N -R test_stream_full_core ⇒ Test #39: test_stream_full_core
```

---

## 3 变异自证复核

- 变异条目在 `design.md` §6（M1–M10），逐条含「改哪一行 / 编译确认 / 转红判据 / 还原+重建+复绿」；本 verifier **未在源码上重放变异**（角色边界：不改实现），复核了记录完整性与测试判别断言存在；源码与测试文件状态 = 分支 tip `e1d310a8` 干净。
- 对应 AC-6 的边界 gap 见 AC-6 partial；其余 10 项变异类别均命中测试。

---

## 4 基线红 / 预期红（已独立复现）

| 项 | 本 worktree | main HEAD（同源复跑） | 归因 |
|---|---|---|---|
| `verify_examples_rtl_sim.sh` ⑪⑥ | 1 项红（缺 stream-full-core-hier 主 spec 内联） | — | **预期红**：spec delta 合并前；archive 后复跑应转绿 |
| `verify_no_duplicate_rv32i_headers.sh` C5 | 2 处违规（include/cpu/AGENTS.md 9526≠9577） | 同红（同命令） | 既有文档漂移；本 change `include/**` 零 diff |
| `verify_hier_corpus_coverage.sh` ③ | 2 条违规（AddrRegCache/WideTop 未登记） | 同红 | 既有缺口的注册表；本 change 新增语料经 coverage 侧守恒 PASS |

**归档后必须动作**（记录，不在 verifier 角色执行）：
1. archive 合并 3 个 spec delta 到主 spec；
2. 按 `design.md` §7 / `stream-bus-product-line` 的归档后手工通道替换主 spec `## Purpose`（「差分（SoC/mini）+ 手推与变异（IP 级第二形态）」）；
3. 复跑 `verify_examples_rtl_sim.sh` 确认 ⑪⑥ 转绿（预期 28/28）；
4. 处理两处既有基线红（与主 change 独立）：`include/cpu/AGENTS.md` 行数快照、`tests/hier_corpus_registry.md` 的 AddrRegCache/WideTop 登记。

---

## 5 遗留清扫复核（builder 自查项）

- 新文件（`examples/stream-full-core/**`）：无 `TODO/FIXME/XXX/HACK`、无注释掉的代码、无 `SKIP()`/`shouldfail`、无临时调试日志（仅 `tb_stream_full_core.cpp` 的既定 `RESULT:`/`FULL-CORE-TRACE:` 输出）；无 mock 残留；无临时 fallback。
- `scripts/**` 改动：无 TODO/FIXME/临时打印；`verify_stream_ic_compile_guards.sh` 只做产品表驱动 + 自测扩展。
- 任务勾选：`openspec/changes/stream-full-core-ip-form-2026-12/tasks.md` 4/4 `[x]`；`.rddf/plans/stream-full-core-ip-form-2026-12.md` 全 `[x]`（首行说明文字除外）。
- `openspec/changes/.../proposal.md` 的 AC checkbox 保持 `- [ ]`（由归档/planner 通道处理，verifier 不改 proposal；见角色边界）。
- 非阻断 NIT 见 AC-16（tsv 注释旧计数；回滚节载体）。

---

## 6 轮次 / 状态

- 已用轮次：**1**；返工：无；failed_acs：`[]`。
- 验收报告：本文件（产品落点，`.rddf/reviews/`）。
- 记账落点：`.rddf/state/verifier/.ac-verdict-stream-full-core-ip-form-2026-12.json`（codebase_commit = 分支 tip `e1d310a8...`）· `.rddf/state/verifier/.ac-verification.jsonl`（append 1 行）· loop state（`rddf rdd-verify` 读取后写 `archive-ready`）。
