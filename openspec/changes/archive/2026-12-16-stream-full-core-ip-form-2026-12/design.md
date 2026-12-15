# change-local design — stream-full-core IP 级第二形态（ADR-090）

> 权威设计 = `docs/adr/ADR-090-stream-full-core-ip-form.md`（Accepted）；主题文档 =
> `docs/architecture/stream-bus-product-line-design.md` §9；本文只记录**落地形状**、
> 判据映射、边界与变异自证（不复制 ADR 论证）。

## 1. 文件落点

| 文件 | 作用 |
|---|---|
| `examples/stream-full-core/src/stream_full_core_map.h` | 2 窗 `{kItcm→s0, kDtcm→s1}` 派生断言 + `kReserved`/`kDram` 不入表断言 + `StreamFullCoreDesc`/`StreamFullCoreEngine` 别名 + `N==kS` 断言 |
| `examples/stream-full-core/src/stream_full_core_ic.h` | 薄 wrapper `StreamFullCoreIc`（`__io` = `rst_n` + `m0{"m0_"}`/`m1{"m1_"}` + `itcm{"itcm_"}`/`dtcm{"dtcm_"}` · `EngineMS<2,2,...>` + `FullAdapter`） |
| `examples/stream-full-core/src/stream_full_core_top.h` | 顶层 `StreamFullCoreTop`（根端口 67 自有 / 69 产物）· 装配 core/ic/两 TCM 从口/内联 `ch_mem` · 腿 tie/转接 · `prog_*` I-TCM 装载 mux · `ext_rst` 单次取反同窗 |
| `examples/stream-full-core/compile_fail/stream_full_core_ic_n_{lt,gt}_s.cpp` | N<S / N>S 编译反例（专属 token · `static_assert(sizeof(Dut) > 0, "")` · 无 `main`） |
| `scripts/verify_stream_ic_compile_guards.sh` | 扩为**产品表驱动**双产品（stream-full-soc 原样 + stream-full-core 正例/反例 + 逐产品 P1/P2 自测） |
| `examples/stream-full-core/tb_stream_full_core.cpp` | 三模式激励驱动（默认 C++ 验证 12 checks · `--emit-rtl` · `--emit-rtl --hierarchical`；无 `--firmware-init`） |
| `examples/stream-full-core/tb_stream_full_core.sv` | 手写独立 SV TB（69 端口逐根连接 · `prog_*` 字索引装载 · 17 checks · 两形态共用） |
| `examples/stream-full-core/tests/{test_stream_full_core.cpp,stream_full_core_corpus.h}` | 唯一 Catch2 测试源（S1 + T1–T9 · A1–A4）+ 手推语料头（非测试源） |
| `examples/stream-full-core/CMakeLists.txt` | `test_stream_full_core`（Catch2 · `LABELS "base"` · `TIMEOUT 600`）+ `tb_stream_full_core`（不进 ctest） |

库层 `include/**` 零改动；`Rv32iFullCoreTop` / `tb_rv32i_full_core` / `tb_rv32i_full_core.sv` /
`full_core_harness.h` 零改动；未新增适配器类型；未抽公共库 helper（TCM/装载 mux 保持样例内联）。

## 2. 根端口面与直通接线（A1 判据映射）

- **端口数**：自有 67 = 23 输入（`ext_rst` 1 + `prog_*` 3 + `axil_*` 输入 8 + `dma_*` 输入 11）
  + 44 输出（`obs_*` 11 + `dbg_*` 17 + `axil_*` 输出 11 + `dma_*` 输出 5）；产物 69（+ 框架 2）。
  机判：`test_stream_full_core.cpp` S1（源码 `__io` 解析计数/方向/无禁用根口）+
  `verify_examples_rtl_sim.sh` ⑧（manifest `port_table[]` 逐字逐序）+ `verify_hierarchical_rtl.sh`
  R8′（手推 tuple `_STREAM_FULL_CORE`）。
- **`obs_*` 行为证据**：T1 断言 `obs_data_write_en` 恰 2 次且 addr/data 手推（`kDtcm.base`/`+4`）、
  `obs_data_addr` / `obs_data_write_data` 一致、`obs_perf_cycles > 0`、`obs_perf_instructions >= 14`。
  ⚠️ **A1 点名的 `obs_store_count` / `obs_writeback_count` 不在本形态端口面**：ADR-090 D2
  明文不新增 `line_id`/`store_count`/`writeback_count` 根口（它们是 `StreamFullSocTop` 专属）；
  本形态的 `obs_*` 行为证据以上述 `obs_data_write_en` + `obs_perf_*` 承接（`dbg_illegal_reason`
  在 T6 trap 判据中体现）。
- **`dma_*` 16 根逐信号覆盖表**：

  | 信号 | 方向 | 判据 | 覆盖 |
  |---|---|---|---|
  | `dma_aw_addr/id/len/size/burst/valid` | in | T2 驱动（2-beat burst · id=5 · kItcm 基址+40 字）| 行为（T2）+ 结构（portface check ②） |
  | `dma_w_data/strb/last/valid` | in | T2 驱动 2 beat（`w_last` 区分末拍）；T7-C 单拍 | 行为（T2/T7-C）+ 结构 |
  | `dma_b_ready` | in | T2 反压（0 保持 → 1 消费）| 行为（T2）+ 结构 |
  | `dma_aw_ready` | out | T2 等待握手；`b_id==aw_id` | 行为（T2）+ 结构 |
  | `dma_w_ready` | out | T2 逐 beat 等待 | 行为（T2）+ 结构 |
  | `dma_b_id` | out | T2 `== aw_id (5)`（非零回显；`itcm.bid` tie 0 变异 ⇒ 红） | 行为（T2）+ 结构 |
  | `dma_b_resp` | out | T2 `== 0`（OKAY 映射写） | 行为（T2）+ 结构 |
  | `dma_b_valid` | out | T2 出现 + `bready=0` 保持 + 消费后清 | 行为（T2）+ 结构 |

- **`axil_*` 精确判据**：8 根输入（`awready, wready, bresp, bvalid, arready, rdata, rresp, rvalid`）
  在 TB 显式 tie 0（T9 源码机械核对 + 所有 Top 用例 `tie_top`）；11 根输出中 3 个请求
  `axil_awvalid/wvalid/arvalid` 逐拍恒 0（C++ T1 / SV V12）；其余 8 根按结构核对（portface check /
  发射器 undriven 门）。程序字表无 MMIO 访问（语料只访问 `kDtcm`/`kItcm`）。
- **`axil`/`dma` 直通**：`core.axil_*` 与根口逐根直连（不进引擎）；`core.dma_*` 与根口逐根直连
  （数据面腿经核内共口 mux，不经 `StreamFullCoreIc` 引擎）。

## 3. 腿接线与边界（A3/A4）

- **D 腿 → `ic.m0`**：`awaddr/awlen/awsize/awburst/awvalid`、`wdata/wstrb/wlast/wvalid`、
  `araddr/arlen/arsize/arburst/arvalid`、`rready` 转接；`awid/wid/arid=0`、`bready=1`；
  `m0.bid/bresp/bvalid/rid` 不接（D-L1 write-through 无 B / 无 ID）。
- **I 腿 → `ic.m1`**：`aw*`（含 `awid`）、`wdata/wstrb/wlast/wvalid`、`bready`、`ar*`（含 `arid`）、
  `rready` 全转接；`wid=0`；`bid/bresp/bvalid/rid/rdata/rresp/rlast/rvalid/awready/wready/arready` 回接核。
- **s0 → `itcm_slave`、s1 → `dtcm_slave`**：AXI 全通道直连（含 `bid/rid` 真回显）；两从口
  `rst_n` 与 `ic.rst_n` 同表达式 `rst_n = !ext_rst`（顶层仅一处 `!io().ext_rst` · S1 结构断言）。
- **未映射 DECERR**（T5，经 wrapper 真实腿）：`kReserved` 4-beat 读（`arlen=3`）逐拍 DECERR +
  rdata=0 + 仅末拍 rlast + `rid=0xB` 回显；`kDram` 单拍读（`arlen=0`）DECERR + rlast + `rid=9`；
  `kDram` 段外写（`awid=3`）末 W 后保持型 B（`bready=0` 保持 → 1 清）；`kUart`（MMIO 地址）
  直驱 wrapper 腿同样 DECERR（不经核 pre-cache）。
- **取指未映射 trap**（T6）：程序 `csrrw` 写 `mtvec=0xF000_0000` + `jalr` 跳 `0xF000_1000` ⇒
  `dbg_illegal_reason==2`、`mcause==2`、稳态 `mepc==0xF000_0000`、`mtvec==0xF000_0000`、
  核 I 侧 AR 上升沿计数跨陷阱跃迁增长（活性）、`dbg_id_pc != 0xF000_1000`、stderr 无 `[FATAL]`。
- **在途复位 / B 代际**（T4）：wrapper 在途写 + 挂起旧 B + 复位一拍 ⇒ 复位释放首拍
  `m0.bvalid==0`（route/act 清零不泄漏旧 B）；复位后新事务路由到 s0 并完成。
- **`ext_rst` 单次取反同窗**：结构（S1 正则：仅一处 `!io().ext_rst` 且 ic/itcm_slave/dtcm_slave 三处
  `<<= rst_n`）；行为（复位取反变异 M7 ⇒ T1 红）。

## 4. `prog_*` 装载边界（A3）

- **字索引**：`itcm_waddr = select(prog_active, bits<kAw-1,0>(prog_addr), slave.tcm_addr)`；
  `prog_addr` 低 `kTcmAddrWidth` 位、高位截断回绕（T7-A 用 `(1<<kTcmAddrWidth)+i` 写 word i ⇒
  程序 `jal` 到 word5 执行 `x10=42`）；字节偏移错位变异 M8 ⇒ 红。
- **优先于 AXI 写**：`prog_active` 时 `waddr/wwrite/wdata/wstrbe/wvalid` 全选 prog 侧（T7-C 令
  DMA 写 word40=99 与 `prog_we` 写同字=55 同拍 ⇒ 终值 55；AXI 覆盖 ⇒ 99 ⇒ 红）。
- **不写 D-TCM**：`prog_*` 只接 I-TCM 写 mux；T7-B 程序读 D-TCM word0 得 0（若 prog 误写 D-TCM
  会读到指令字）。
- **读口**：I-TCM `sread` 用从口 `tcm_addr/tcm_valid`（与写口独立端口）⇒ `prog_we` 活跃期不污染
  从口读；D-TCM 纯 AXI（`dtcm_init` 为唯一预装载路径），byte RMW + `sread`。
- **DMA 路径边界（诚实登记）**：`dma_*` 经核内共口 mux（`mux.rst_n = !ext_rst`）⇒ DMA 写路径
  **仅在 `ext_rst=0` 期间可用**（T2 / T7-C 在释放复位、核心运行延时循环期间发 DMA）；
  `prog_*` 装载在 `ext_rst=1` 期间可用。

## 5. 构造初值路径（A3）

- `itcm_init` / `dtcm_init` 各自独立传入内联 `ch_mem`（`ch_mem(vector)` 按 `min(depth, size)` 逐字拷贝，
  缺省 0）。T8 覆盖：`itcm_init` 非空（程序取自初值 ⇒ x10=7）；`dtcm_init` 非空（读回 0x12345678）；
  默认空（读回 0）；末字边界 + 超长截断（vector 4096+2，仅 index 4095 = `0xCAFEBABE` 生效，尾部被
  截断无害）；短 vector（长度 1 · 余下为 0）。

## 6. 变异自证（A6 · 10 条）

（2026-12-15 实测 · 每条均：改行 → `cmake --build build --target test_stream_full_core` 确认仍可编译 → 跑指定判据 filter 转红 → 还原源码 + 重建 target → 同一 filter 复绿。全部 10 条：编译通过 · 转红 · 还原复绿。）

| # | 变异（改哪一行） | 编译 | 转红判据（Catch2 filter · 失败项摘要） | 还原 + 重建 + 复绿 |
|---|---|---|---|---|
| M1 | `stream_full_core_map.h`：window[1] 改为 `{0x90000000, 0x1000}` + 删除 window-1 同表 `static_assert`（错误窗表/删映射） | ✅ | `[top]`：T1 `bus_store_ok` / `saw_wb_x4_ok` / `obs_store_ok` 红（D-TCM 访问落表外 ⇒ DECERR） | ✅（重建 5s · `All tests passed`） |
| M2 | `top.h`：`ic.io().m0.arlen <<= ch_uint<4>(0_d)`（D 腿 ar_len 误 tie） | ✅ | `[top]`：T1 `obs_store_events == 2` 红（`3 == 2` · D-L1 fill 拍数/事件错位） | ✅（重建 4s · 复绿） |
| M3 | `top.h`：`ic.io().m0.bready <<= ch_bool(false)`（bready 误 tie） | ✅ | `[top]`：T1 `obs_store_events == 2`（`1 == 2`）/ `last_wb_rd == 10` / `last_wb_data == 42` 等红（首笔 B 未消费 ⇒ 第二次写被堵） | ✅（重建 5s · 复绿） |
| M4 | `top.h`：`ic.io().itcm.bid <<= ch_uint<4>(0_d)`（TCM 从腿 bid 误 tie 0） | ✅ | `[dma]`：T2 `dma_b_id == kDmaId` 红（`0 == 5`） | ✅（重建 4s · 复绿） |
| M5 | `top.h`：`core.io().dma_aw_valid <<= ch_bool(false)`（删 dma_* 根接线 · 代表项） | ✅ | `[dma]`：T2 `aw_done` 红（DMA AW 永不被接） | ✅（重建 4s · 复绿） |
| M6 | `top.h`：`ic.io().m0.wvalid <<= ch_bool(false)`（删 D 腿 store W 拍） | ✅ | `[top]`：T1 `saw_bus_aw1` / `saw_wb_x4_ok` / `obs_store_events == 2` / `last_wb_rd == 10` 等红（写不落盘 ⇒ 读回 0） | ✅（重建 3s · 复绿） |
| M7 | `top.h`：`ch_bool rst_n(io().ext_rst.impl())`（复位连线取反/去掉取反） | ✅ | `[top]`：T1 `seen_first_pc` / `first_pc == kPcBase` / `saw_bus_aw0` / `saw_bus_aw1` 等红（ic/从口复位极性反 ⇒ 无执行） | ✅（重建 2s · 复绿） |
| M8 | `top.h`：`itcm_waddr` 的 `prog_addr` 右移 2 位（word/byte 索引错位） | ✅ | `[prog]`：T7-A `seen_wb` / `settled` / `last_rd == 10` / `last_data == 42` 红（装载落错字 ⇒ 取指 0 ⇒ 陷阱） | ✅（重建 2s · 复绿） |
| M9 | `top.h`：`ch_bool prog_active(false)`（prog_* 装载 mux 断开） | ✅ | `[prog]`：T7-A 同组红（`seen_wb false` · `last_rd 0` · `last_data 0`） | ✅（重建 3s · 复绿） |
| M10 | `top.h`：`dtcm_mem(std::vector<uint32_t>{}, "dtcm_mem")`（dtcm_init 失效） | ✅ | `[init]`：T8 `r.second == 0x12345678` 红（`0 == 0x12345678`）与末字 `0xCAFEBABE` 红（`0 == 0xCAFEBABE`） | ✅（重建 2s · 复绿） |

附注：M5 为「删任一 `dma_*` 根接线」的代表项（`dma_aw_valid` 路径全）——其余 `dma_*` 线同属 T2 驱动/观测面，删任一根均使 T2 红或 portface check 红（未逐根展开）。M8/M9 的 `[prog]` filter 含 T7-B/C；故障态下它们等待满轮（故转红耗时较长），还原后 32s 内复绿。

## 7. spec delta 与归档后手工步骤

- `stream-bus-product-line`：ADDED「IP 级第二形态 MUST 以端口面 67/69 与 2 窗表交付且静态边界可判」；
  MODIFIED「交付 MUST 通过 golden 差分回归」（标题逐字保留；本形态记为不适用并指向 ADR-090）。
- `rtl-hierarchical-output`：ADDED「RV32I 层次化交付物的 8-module 约束 MUST 仅作用于核复合体交付」
  （dated 澄清 2026-12-15）。
- `examples-rtl-sim-coverage`：MODIFIED「两形态交付单元 MUST 提交可审计的产物面证据」（内联集合
  +`stream-full-core-hier`；标题逐字保留）。
- **归档后手工步骤（`## Purpose` 通道）**：主 spec `stream-bus-product-line` 的 `## Purpose` 目前写
  「交付判据 MUST 是差分」⇒ 归档合并后按手册替换为「差分（SoC/mini）+ 手推与变异（IP 级第二形态）」
  （先例 = `stream-bus-composition-purpose-2026-12`）；`verify_examples_rtl_sim.sh` ⑪/⑥ 的
  `stream-full-core-hier` 在 archive 合并主 spec 前预期红、archive 后必绿。

## 8. 验证记录（2026-12-15/16 实测）

- **A1 复用边界**：`git diff main -- <Rv32iFullCoreTop 四件套>` 为空；`include/**` 零 diff；未新增适配器类型。
- **编译/判据**：
  - `cmake --build build --target test_stream_full_core tb_stream_full_core` ✅
  - `test_stream_full_core`（全量）：`All tests passed (474 assertions in 10 test cases)` · 耗时 187 s（< 300 s ⇒ 不登记 runtime-budget-registry；TIMEOUT=600）
  - `tb_stream_full_core`（默认）：`RESULT: checks=12 fails=0`（`wb_rd=10 wb_data=42 wb_events=6 store_events=2 stable_pcs=2`）
  - `tb_stream_full_core --emit-rtl` + 手写 SV TB（Verilator）：`RESULT: checks=17 fails=0`（扁平 · 69 端口 `port_table[]`）
  - `tb_stream_full_core --emit-rtl --hierarchical` + 同一 SV TB：`RESULT: checks=17 fails=0`（12 module · 根 `top`）
- **变异自证**：§6 十条全部「编译通过 · 转红 · 还原复绿」。
- **护栏**（绿）：`verify_stream_ic_compile_guards.sh --self-test`（2 产品 · 4 投毒）· `verify_examples_rtl_sim.sh` 除 ⑪⑥ 外全绿（⑪⑥ `stream-full-core-hier` 主 spec 未合并前**预期红** · archive 后复绿）· `verify_hierarchical_rtl.sh`（R1–R8 + R8′ 6/6 + R9）· `verify_examples_rtl_sim_coverage.sh` · `verify_product_lines.sh` · `verify_riscv_soc_core_ports.sh --line riscv-full/riscv-mini` · `verify_rst_n_wiring.sh` · `verify_input_port_required_registry.sh`（23 条）· `verify_port_naming.sh` · `verify_hierarchical_port_naming.sh` · `verify_example_assertion_quality.sh`（本文件 126 ≥ 126）· `verify_test_counts.sh`（CTEST_TOTAL riscv-full 13 · EXAMPLES_TEST_SOURCES riscv-full 13 · examples main 40）· `verify_openspec_delta.sh` · `verify_openspec_purpose.sh` · `verify_docs_links.sh` · `verify_guard_reachability.sh` · `verify_improvement_index.sh` · `verify_improvement_status_truth.sh` · `verify_roadmap_fragments.sh` · `verify_arch_ledger_residuals.sh`。
- **基线红（与本 change 无关 · main HEAD 同败 · 如实登记不静默）**：
  - `verify_no_duplicate_rv32i_headers.sh` 仅 C5 `include/cpu/AGENTS.md` 自述行数 9526 ≠ 实测 9577（include/cpu 零改动 · main 同值）⇒ 属既有文档漂移；C1–C4/C6/C7 绿（C6 两线快照一致）。
  - `verify_hier_corpus_coverage.sh` ③ 报 `AddrRegCache`/`WideTop` 未登记（`tests/hier_corpus_registry.md` 既有缺口 · main 同败 · 新语料无关）。
  - `verify_example_test_wiring.sh`：C0/C1/C2/C3b 取决于本构建二进制齐全度（本地以 main 同源二进制补齐后运行，详见验证证据）；**本 change 的 target 已注册 CTest 且 source 归属/计数守恒**。
