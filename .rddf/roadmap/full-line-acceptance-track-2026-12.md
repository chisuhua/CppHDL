# full 线验收跟踪 —— `riscv-full` / `riscv-full-soc`（2026-12）

> **状态**：active · **维护者**：builder（按用户 2026-12-05 指令；本文件创始于 planner 回合）
> **本文件 = 执行跟踪的**唯一**状态面**。判据真相仍在各 change 的 `proposal/design/tasks`、ADR、
> `.rddf/checks/**` 台账与 capability —— **本文件不复制判据正文**（避免第三份真相）。
> **权威链**：`docs/adr/ADR-077`（两级顶层）· `ADR-078`（双产品线 · D5/D8）· `ADR-079`（full 取指）·
> `ADR-084`（共口 mux）· **`ADR-086`（L2/DRAM 地址语义与拓扑 · Accepted 2026-12-05 · ⚠️ 审查降级）** ·
> `.rddf/roadmap/soc-bus-changes-2026-11.md`（C-B6/B7/B8 行）。

## 0. 维护规则

1. 每批完成 ⇒ 更新 §6 状态表（批 / 状态 / 证据 / 日期）；**只改状态与指针，不改判据**。
2. 推进中发现需要改 plan / AC / tasks ⇒ 按 `plan_drift` 处理（停该批、记录、回 planner）；
   需要改已签批 ADR 的决策 ⇒ `design_drift`（回 architect）。**不得**在本文件里改判据。
3. ADR-086 的**补审未完成**前，任何引用都必须带「审查降级（补审待办）」标注。
4. 状态词：`todo` / `in-progress` / `blocked` / `done`。**blocked 必须写阻塞项与解除条件**。

## 1. 终态（验收对象）

| 层 | 终态 | 契约载体 |
|---|---|---|
| **核** `Rv32iFullCoreTop` | 零 TCM · 端口面 **117**（框架 2 + 自有 115 = 38 IN + 77 OUT）· I-L1（16 B 行 / 4-beat burst / 1 拍 hit）→ 共口 mux → `i_*` 29 根 · D-L1（write-through · 无 B）→ `d_*` 22 根 · `axil_*` 19 · `dma_*` 16 · obs/dbg 28 | `examples/riscv-full/AGENTS.md`（117 表）· `verify_riscv_soc_core_ports.sh --line riscv-full` |
| **SoC 根** `Rv32iFullSocTop` | 端口面 **9**（框架 2 + `ext_rst` / `prog_*` / `store_count` / `writeback_count` / `line_id`） | `rv32i_full_soc_top.h` · `verify_*.sh` 的期望表 |
| **存储层次** | SoC 级 I/D-TCM（各 16 KB）· **L2（16 B 行 · write-through · 无 dirty · 单 outstanding · DRAM 私有）** · DRAM（可编程数组） | **ADR-086** D1–D4 |
| **互连** | full `AxiInterconnect4x4`：m0 = 核 D · m1 = 核 I · s0/s1 = I/D-TCM · **s3 = L2** · s2/`w2` 预留 · m2/m3 预留 | ADR-086 · `full_soc_interconnect_map.h` |
| **外设 / boot** | Lite 2×7（s6 = DMA 寄存器面）· `AxiDma` boot 闭环（MMIO 配置 → 源内存 → I-TCM） | ADR-078 D10/D11 · `test_dma_boot` |
| **地址空间** | `0x8000_0000` I-TCM · `0x8001_0000` D-TCM · `0x8010_0000–7FFF` MMIO（8×4 KB）· `0xF001_0000` DRAM（s3，容量 Q3）· `0xF000_0000` 预留（s2） | `include/cpu/riscv/rv32i_mem_map.h`（单一真相） |
| **产物面** | 扁平 + 层次化（当前 17 module）· 独立手写 `.sv` TB · 手推期望源 | `.rddf/checks/examples-rtl-sim-targets.tsv` · `examples-rtl-expectations.md` |

## 2. 决策与修订要点

### 2.1 ADR-086（C-B6 的拓扑变更）

- **决策**：**单视图透明 L2** —— DRAM 段（`0xF001_0000`）⇒ **s3 = L2**；DRAM **私有于 L2**（L2 私有下游、不经互连）；
  `w2`/s2 **保持预留**；L2 write-through / 无 dirty / 行 16 B / 单 outstanding；根端口 9、核 117 不变。
- **对 change 文本的影响**（builder 在 G0 批落实）：
  1. C-B6 的 `proposal.md`「What Changes」/AC2/AC5：**L2 接 s2 · DRAM 接 s3** → **DRAM 段 ⇒ s3 = L2 · DRAM 私有**；
  2. C-B6 的 `design.md §2` 拓扑图 + §3 Q2/Q3 的范围（容量/相联度/替换 + Q3 定窗前**必须**定 Q2/Q3）；
  3. C-B6 的判据：AC3 的写穿**改为组件级**（L2 + 记录型 DRAM 从口）；AC4 的「装载 ⇒ 读回」仍端到端；
  4. C-B7 的 p2 判据**不得**使用 `0xF000_0000` / `0xF001_0000`（前者预留、后者属 C-B6）；未映射地址**不得**用 `0x8010_0000`
     （核把 MMIO 段改道 `axil`，见 `rv32i_full_core_top.h:366-370`）。
- ⚠️ **审查降级**：ADR-086 的 oracle/critic 因 `Model unavailable` 未执行（用户 2026-12-05 裁决接受）
  ⇒ ⇒ **补审待办**：审查通道恢复后补 oracle + critic；出现 BLOCKER ⇒ 回 ADR 修订流程。

### 2.2 三个活跃 change 的修订清单（G0 批）

| change | 修订点（摘要） | 状态 |
|---|---|---|
| `rv32i-tcm-slave-cache-port-cleanup-2026-12` | ① spec delta / design / proposal 的「永久卡死」→「写入静默丢失（B 仍 OKAY）」；② AC5 与 T3.1 的「锚点逐字不变」改为列期望值（297 / 87 / 339 / 73）；③ AC1 注明「不死锁」无判别力；④ tasks §4 预存红表按 C-D2 收口事实重写 | **archived**（2026-12-05）|
| `rv32i-full-interconnect-parity-2026-12` | ① AC0/AC2 的「Q1 = architect 裁决项」→「已裁决」；② AC3/AC4 的「DECERR + ID 回显」分层（码值/ID 归互连层；产物面只判**活性**）；③ 「逐拍全等」的观测面 = SoC 根 2 个可变量 + 载体 = **hand-crafted dual**（白名单 + 锚点）；④ 命中侧哨兵改成**控制流判别**（`writeback_count` 差值手推）；⑤ 补地址选择约束与白名单任务 | **done**（2026-12-05）|
| `rv32i-full-l2-dram-2026-12` | ① AC0 →「已裁决（①′ · 不触 ADR）」、T0.1 勾选；② 拓扑按 ADR-086 改写（AC2/AC3/AC5/design §2/spec delta）；③ AC6 改为「断言不变 + 装载序列改写属 Q1 授权」；④ 补 Q1 落地路径任务（capability scope 句 / 公开面两处 / CHANGELOG / **5 处消费方**）；⑤ Q2/Q3（含容量、窗大小、替换）前移到 b1 前；⑥ AC4 的「确定值」写明 = 0；⑦ **b2/b3 合并**（DRAM 私有于 L2 ⇒ 同批）| **done**（2026-12-05）|

## 3. 批次与门（**执行顺序**）

| 门 | 批 | 入口条件 | 出口判据（摘要） |
|---|---|---|---|
| **G0** | 三 change 文本修订（builder）| ADR-086 Accepted（降级）| 三 change 自洽；C-B6 的 AC/design 与 ADR-086 一致；预存红表复测后更新；`verify_openspec_delta.sh` 4 条绿 |
| **G1** | **C-B8 c3 收口**（验 → 归档）| G0 的 C-B8 修订完成 | 全量重建 + 全量 `ctest -LE perf` 绿；四个锚点 == 期望；`verify_public_api_visibility` / `verify_riscv_soc_core_ports --line riscv-full` / `verify_examples_rtl_sim` 绿；verifier PASS；`rddf archive` + 回填 |
| **G2** | **C-B7 p2 → p3** | G1 归档（同文件面不并行）| 判据（活性 + 控制流判别）+ hand-crafted dual + 白名单/锚点 + 扁平/层次化产物面 + 变异 ≥2 必红 + 全量零回归 + 归档 |
| **G3** | **C-B6 Q2/Q3 定案 + b1** | G2 归档；Q2/Q3 落 `design.md`（含容量/窗大小/替换）| 库层地址表加段（含 w2 的预留定义）+ 窗口表派生 + 逐段 `static_assert` + 既有段逐字不变 + U6 仍绿 |
| **G4** | **C-B6 b2**（DRAM + L2 + 装载语义 · **同批**）| b1 绿 | DRAM 私有阵列 + L2（write-through · 私有下游）+ `prog_addr` 字节地址 + 5 处消费方 + capability/公开面/CHANGELOG + 装载 ⇒ 读回 + 组件级写穿 + 复位窗口 + 变异必红 |
| ~~G5~~ | ~~C-B6 b3（L2）~~ | **并入 G4**（ADR-086 D1：DRAM 私有于 L2 ⇒ 无 L2 时 DRAM 不可达）| — |
| **G6** | **C-B6 b4 收口** | b3 绿 | 锚点/护栏/期望源/登记面 + 全量零回归 + 验收报告 + 归档 + 回填母 improvement/roadmap |
| **G7** | **产品验收**（核 + SoC）| G1–G6 全 done | §5 的判据全勾 + 三 change 均已归档 |
| **G8** | （可选）**C-D3**（`kind` 归属）| ADR-077 D4′（architect 单独回合）| 需独立 change；**不阻塞** G7 |

## 4. 关键约束（推进时**不得**违反）

1. **一次只推一个 change**（roadmap 纪律；三个 change 的写面重叠：`examples/riscv-full-soc/**`、`tests/**`、锚点）。
2. **根端口面 9 / 核端口面 117 全程不变**；任何「加端口」都是 architect 决策面。
3. **既有判据的断言逐字不改**；C-B6 的「装载序列改写」属 Q1 的授权范围（只改激励地址算术，不改断言语义）。
4. **手推期望值**：禁抄仿真输出；两后端一致 ≠ 正确。
5. **锚点**：每批全量重建后重算；锚点编辑权 = 最后合入者。
6. **包裹式修改禁令**：`git add` 按路径；不使用 `git add -A`。

## 5. 产品验收判据（G7 用 · 可勾选）

- [x] **A1 核契约**：核端口 117 逐字（V1/V2/V3 三方闭环）；核零 TCM；`d_*` 22 根无 B。（2026-12-21：`verify_riscv_soc_core_ports.sh --line riscv-full` PASS · 117 端口 + 两条兄弟边）
- [x] **A2 SoC 契约**：根端口 9 逐字；`prog_*` 仍在；`line_id` 常量正确。（`verify_examples_rtl_sim` PASS(29) · `tb_riscv_full_soc` checks=8 fails=0）
- [x] **A3 地址空间**：I/D-TCM / MMIO / DRAM 段均由库层表派生；两两不重叠（编译期）。（`verify_address_map_single_truth.sh` PASS；`test_full_soc_l2` / `test_full_mmio` 通过）
- [x] **A4 存储层次**：DRAM 装载 ⇒ CPU 读回同值；L2 写穿（组件级）+ 无 dirty；未装载 ⇒ 0。（`test_full_soc_l2` + `test_full_soc_dual_parity` PASS）
- [x] **A5 互连**：s0/s1/s3 路由正确；未映射 ⇒ DECERR 且程序继续（活性）；s2 预留语义不变。（`test_full_interconnect` / `test_full_soc_dual_parity` PASS）
- [x] **A6 外设 / boot**：`test_dma_boot` 手推断言全绿；MMIO 经 Lite 2×7；非 DMA 段 DECERR。（`test_dma_boot` PASS）
- [x] **A7 产物面**：扁平 + 层次化均可发射、lint 干净、独立 `.sv` TB 判据全绿；module 集与端口表登记一致。（`verify_examples_rtl_sim.sh` PASS(29)）
- [x] **A8 双后端**：受影响判据的 `DUAL_BACKEND_PARITY_*` / `VERILATOR_E2E_TOTAL` 覆盖不缩面且锚点重算。（`verify_dual_backend_parity.sh` / `verify_test_counts.sh` PASS）
- [x] **A9 零回归**：mini 线逐字不变（八条 mini 护栏 + `tb_rv32i_soc` / `tb_riscv_soc`）。（`verify_riscv_soc_core_ports.sh`（mini）PASS；`tb_rv32i_soc` 24/0、`tb_riscv_soc` 16/0）
- [x] **A10 治理面**：三 change 归档完成；验收报告落 `.rddf/reviews/`；遗留清扫逐条闭合；母 improvement / roadmap 回填。（C-B8/C-B7/C-B6 均已归档；报告在 `.rddf/reviews/`；残留 C-D3 已登记 §7 ③）

## 6. 状态表（**builder 维护**）

| 门 | 状态 | 证据（commit / 报告 / 命令）| 日期 |
|---|---|---|---|
| G0 | done | 三 change 修订 commit `39c1ba4e`；`verify_openspec_delta` 4 条绿；预存红已复测（C-B8 tasks §3.1）| 2026-12-05 |
| G1 | done | 重建 0 error；`ctest -LE perf` **286/286**（2474 s）；`verify_examples_rtl_sim` PASS（20 项）；`run_all_ported_tests` 30/0；11 条护栏全绿（含 `port_naming` 1432 · `wiring` PASS@3600 s）· verifier **PASS（1/3）** · 归档 `openspec/changes/archive/2026-12-05-rv32i-tcm-slave-cache-port-cleanup-2026-12` | 2026-12-05 |
| G2 | done | C-B7 p2 落地：13 字固件（命中侧哨兵闭环 + 未映射 DECERR 活性）· 新 ctest `test_full_soc_dual_parity`（hand-crafted dual · 310 断言 · 33 s 暖缓存）· 产品 TB（C++/`.sv`）同固件 ⇒ 两形态 `checks=8 fails=0` · 变异 R1/R2 必红 + 还原复绿 · 锚点 riscv-full 7/1/74（PAIRS 339）| 2026-12-05 |
| G3 | in-progress（**b1 批自查 done** · 待 b2/b3）| C-B6 **b1 批**落地：地址表扩段（`kDram` 16 KiB / `kReserved` 4 KiB · 7 条编译期断言）· 窗口表 w2/w3 **派生** · 装载口改**绝对字节地址**（Q1 = ①′ · 根端口面 9 不变）· **U8** 中间态判据（主存段 ⇒ s3 无响应）· 治理面（2 个 capability delta + 公开面 3 处 + CHANGELOG + CH4_ANCHOR 38→43）· 全量 `ctest -LE perf` **287/287** + `run_all_ported_tests` 30/0 + 7 条护栏绿 | 2026-12-06 | C-B6 的**开工闸门已闭**：T0.2 **Q2/Q3 定案**（L2 = ② 新写 SoC 级 L2 · 落 `examples/riscv-full-soc/src/full_soc_l2.h`（example-local ⇒ 公开面零增长）· 段 base `0xF001_0000` 不变 · 段/DRAM/L2 均 **16 KiB** · 直接映射 · 行 16 B · 无替换 ⇒ `design.md §3.1`）+ T0.3 窗口/从口口径已确认 | 2026-12-06 |
| G4 | done（**b2/b3 批实现 + 判据**（提交 `de8a77e3`）· **b4 批：F1 修复 + store 方向判据 + 补审收口 done** ⇒ **已归档（见 G6）**）| C-B6 **b2/b3 批**落地：`examples/riscv-full-soc/src/full_soc_l2.h`（`FullSocL2` · write-through · 无 dirty · 16 B 行 · 1024 行 · 直接映射 · 单 outstanding · 复位代失效 · 写穿作废行）· SoC 级私有 DRAM（4096 字 · L2 私有下游 + 装载通道）· 装载通道直写 DRAM（绝对字节地址）· s3 = L2 · w2 预留不变 · 组件级 J1–J6（`test_full_soc_l2` · 41 断言）· SoC 级「经 CPU 经 L2 读回装载值 + 未装载读 0」双后端（`test_full_soc_dual_parity` 新增 TEST_CASE · 每后端 310 断言 · 逐拍全等）· **6** 条变异各自转红（写失效 / 提前应答 / 填充错位 / 复位代冻结 / 装载不写 DRAM / r_off 行号）· 层次化 module 17→18 · `verify_examples_rtl_sim` PASS(20) · mini TB 零回归（tb_rv32i_soc 24 / tb_riscv_soc 16）| 2026-12-06 |
| ~~G5~~ | 并入 G4 | — | — |
| G6 | done | C-B6 **b4 批**落地：ADR-086 补审收口（oracle REJECT·2 BLOCKER 已修 → critic APPROVE_WITH_CONDITIONS·无 BLOCKER）⇒ N1 接受互斥（`ar_ready <<= !busy & !aw_fire` · J9）+ 偏移读（`r_lane` · J10）+ 等容 `static_assert`（⑧）+ spec/AC3 扩（副本新鲜度/接受互斥/burst/`prog_*`）· 组件级 **J1–J10（72 断言/7 用例）** · 双后端 **930/3** · 全量 `ctest -LE perf` **288/288** · 变异 M9/M10 转红 · **验收轮次 3 PASS**（builder 自查）· **已归档** `openspec/changes/archive/2026-12-07-rv32i-full-l2-dram-2026-12/`（spec +5）| 2026-12-07 |
| G7 | done | 产品验收 PASS（2026-12-21 · builder）：`verify_riscv_soc_core_ports.sh --line riscv-full` PASS（117 端口 + 兄弟边）· 目标 ctest **13/13** PASS（`test_rv32i_full_soc` / `test_dma_boot` / `test_full_interconnect` / `test_full_soc_dual_parity` / `test_full_soc_l2` / `test_rv32i_full_core` / `test_full_line_fetch_divergence` / `test_full_mmio` / `test_rv32i_soc_dual_parity` / `test_full_adapter_fields` / `test_full_fetch_{smoke,backpressure,golden}`）· TB：`tb_riscv_full_soc` 8/0 · `tb_rv32i_soc` 24/0 · `tb_riscv_soc` 16/0 · `tb_rv32i_full_core` 7/0 · `verify_examples_rtl_sim` PASS(29) · `verify_examples_rtl_sim_coverage` / `verify_dual_backend_parity` / `verify_test_counts` / `verify_riscv_soc_core_ports`（mini）PASS · §5 A1–A10 全勾 | 2026-12-21 |
| G8 | todo（可选）| — | — |

## 7. 风险与残留

| # | 项 | 处置 |
|---|---|---|
| ① | **ADR-086 审查降级未补审** | 审查通道恢复后补 oracle + critic；出现 BLOCKER ⇒ 回修订流程（G3 前完成）|
| ② | **审查通道故障**（`Model unavailable: opencode/minimax-m4`）| 影响所有 subagent 审查；不换模型重试；记录在案，恢复后补 |
| ③ | **C-D3**（full SoC 的 `kind` 归属）| 需 ADR-077 D4′ + 独立 change；**不阻塞** G7，但 G7 验收时须在报告里登记为残留 |
| ④ | **L2 写穿无 SoC 端到端判据**（ADR-086 残留①）| 组件级判据替代；若要求端到端 ⇒ 需 ADR-077 D3 的观测口决策 |
| ⑤ | **w2/s2 永久预留** | ADR-086 残留③；未来扩展另立决策 |
| ⑥ | **预存红 / 预算**（C-D2 已收口；以最新复测为准）| G0 复测后更新 C-B8 的 §4 表；G1 起每批复核 |
| ⑦ | **时间/资源**：G1 全量 ctest ≈ 55–60 min；G5 需新组件 | 按批推进，不合并批次 |

## 8. 变更记录（维护日志）

- **2026-12-05 · planner**：创建本文件。ADR-086（单视图透明 L2）Accepted（审查降级 · 用户裁决）；
  三个 change 的修订清单入 §2.2；执行顺序定为 G0 → G1 → G2 → G3–G6 → G7（G8 可选）。
- **2026-12-05 · builder（G0 批）**：三 change 修订完成（见 §2.2 全部 done）；`verify_openspec_delta.sh` 4 条绿。
  **G4/G5 合并**（ADR-086：DRAM 私有于 L2 ⇒ b2/b3 同批）。G0 剩余 = C-B8 的预存红**复测**（c3 跑测后回填）。
- **2026-12-05 · builder（G1 自查）**：C-B8 的 c3 自查完成 —— 全量重建 0 error · `ctest -LE perf` **286/286** ·
  `verify_examples_rtl_sim` PASS（20 项 · hier 17 module）· `run_all_ported_tests` 30 PASS/0 FAIL ·
  `port_naming` PASS(1432) · `example_test_wiring` PASS（本机需 ≥3600 s 预算）· 其余护栏全绿。
  ⇒ ⇒ **C-B8 已可交 verifier**（T3.1/T3.2 已勾；T3.3/T3.4 待验收/归档）。
- **2026-12-05 · verifier → builder（G1 收口）**：verifier **PASS（轮次 1/3）**（AC1–AC6 + 遗留清扫闭，无失败项）；
  `openspec archive --yes` 归档为 `2026-12-05-rv32i-tcm-slave-cache-port-cleanup-2026-12`（主 spec
  `axi-slave-conformance` +1 · `rv32i-dcache-timing` +1）；`rddf archive-sync` 已更新 iteration。
  ⇒ ⇒ **G1 done**；下一步 **G2 = C-B7 p2**。
- **2026-12-05 · builder（G2 批 · C-B7 p2）**：判据落地 —— 固件 13 字（`tests/full_soc_program.h`）：
  哨兵 `0xDEADB5A5` 写入 D-TCM → `lw` 读回 → `bne` 控制流判别（写回 9 / 读回错 8）+ 未映射
  `0x9000_0000` 的 DECERR 活性（store 2 / 挂死 1）。载体：新 ctest `test_full_soc_dual_parity`
  （hand-crafted dual · 两后端逐拍全等 · **310 断言** · 33 s 暖缓存）+ 产品 TB（C++ 与 `.sv` 各自手推
  同一组字面量）⇒ 两形态 `checks=8 fails=0`。变异：R1 窗口表 base 错开（+0x4000）⇒ 写回 8（只 C5 红）·
  R2 段序错位 ⇒ store/wb 0（C4+C5 红）⇒ 还原 + 重建复绿。锚点：CTEST riscv-full **7** ·
  VERILATOR_E2E riscv-full **1** · PARITY_TOTAL **74**（PAIRS 339 不变）· EXAMPLES_TEST_SOURCES
  riscv-full **7**。**全量零回归（T3.3）**：`ctest -LE perf` **287/287**（2556 s · exit 0 ·
  `verilator_e2e` 88 条）+ `run_all_ported_tests` **30 PASS / 0 FAIL**。
  **验收（verifier）**：轮次 1 = **FAIL**（唯一未闭项 F1 = 缺 `docs/CHANGELOG.md` 条目 ⇒ implementation_gap）⇒ ⇒ builder 补条目（`e348a8bd`）⇒ ⇒ 轮次 2 = **PASS**（已用 2/3）⇒ ⇒ **已归档**（`openspec/changes/archive/2026-12-06-rv32i-full-interconnect-parity-2026-12` · 主 spec `axi-interconnect-routing` +1 · `dual-backend-test-coverage` +1 · `rddf archive-sync` 已更新 iteration）。**下一步** = G3（C-B6 b1 批：地址表扩段 + 窗口表 w3 派生 + `prog_addr` 语义改写（Q2/Q3 已于 2026-12-06 定案并落 `design.md §3.1` ⇒ 闸门已闭）。
