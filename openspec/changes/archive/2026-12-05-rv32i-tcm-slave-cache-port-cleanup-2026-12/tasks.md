# Tasks: TCM 从口与 D-L1 的死端口 / 并发窗口收口

> **立项**：2026-12-03 · 母 improvement = `.rddf/improvements/rv32i-soc-platform-2026-11.md`
> （C-B5a 的 `design.md §9.1` R1–R3）· roadmap = `.rddf/roadmap/soc-bus-changes-2026-11.md`
> **前置**：C-B5a ✅ 已归档

## 0. 开工前

- [x] T0.1 **R1 修法定案**（候选 ①/②/③，见 `design.md` §3）⇒ ⇒ 选 **①**（`ar_ready` 补
      `!w_active`）⇒ ⇒ **不停下**（候选① = `design.md` §3 的推荐 + = spec delta
      `axi-slave-conformance`「从设备 MUST NOT 在写数据在途时接受读地址」的**同一契约**
      ⇒ ⇒ 无新决策面 ⇒ ⇒ 候选② 违反单端口语义 ⇒ 未取）
- [x] T0.2 **R2 / R3 处置定案** = **选甲（移除）**（`design.md` §4 的推荐 · 2026-12-03 定案）
      ⇒ ⇒ 理由：R2 的「死输入」在**当前语义下无害**（无效果 ⇒ 删除 = **零行为变化**）；
      「乙 扶正」会给两个组件引入**新语义**（新行为 + 新契约 + 新判据）⇒ 与本批「清理」定位不符
      ⇒ ⇒ ⚠️ **选乙才需要停下**（本批定位改变 ⇒ architect / planner 决策）⇒ 本次未走该分支
- [x] T0.3 影响面核对（`design.md` §5 的表）⇒ ⇒ 确认**核端口面 117 不变**
      ⇒ ⇒ 证据：`scripts/verify_riscv_soc_core_ports.sh --line riscv-full` PASS（117 逐字）

## 1. c1 —— R1（AR/W 并发窗口 ⇒ 丢 W beat ⇒ 写静默丢失）

- [x] T1.1 修 `include/axi4/tcm_axi_slave.h`（按 T0.1 的结论）⇒ ⇒ `ar_ready <<= !r_active &
      !w_active & !io().aw_valid`（`w_active` 的声明**前移**到读通路之前）
- [x] T1.2 `tests/test_tcm_axi_slave.cpp` 新增：构造「AW 已握手 · W beat 未到」窗口并发 AR
      ⇒ ⇒ 断言 W beat **不丢**（写生效）⇒ ⇒ 且从口**不死锁**（后续事务可继续）
      ⇒ ⇒ 落点 = **库层级**（1 个 `DUAL_BACKEND_TEST_PAIR` ⇒ 双后端）
- [x] T1.3 期望值**手推**（禁抄仿真输出）⇒ ⇒ 哨兵 `0xDEADBEEF`（**非零** ⇒ 「写生效」与
      「未写」在读回侧可区分）⇒ ⇒ 三个判别点：① 窗口内 `ar_ready` == 0（契约面）
      ② 窗口读回 == 哨兵（读被推迟到写之后）③ 写后读回 == 哨兵（写入生效）
- [x] T1.4 变异：还原缺陷形态 ⇒ ⇒ MUST 转红 ⇒ ⇒ 还原 + **重建** ⇒ 复绿
- [x] T1.5 吞吐影响量化（写/读交替的拍数变化）⇒ ⇒ 记进验收报告

### 1.1 c1 批进度记录（2026-12-03 · builder）

**修法**：`ar_ready` 补 `!w_active`（候选①）⇒ ⇒ 「写数据在途」窗口内读地址**不被接受**
⇒ ⇒ W beat 不可能撞上在途读 ⇒ ⇒ 写与读不得并发（TCM 单口）。

⚠️ **实测纠正立项时的因果描述（如实登记）**：立项文本（`proposal.md` 的 Why 表 +
spec delta 的 Requirement 正文）写的是「后续写数据 MUST 被丢弃 ⇒ ⇒ 从设备**永久卡死**」
⇒ ⇒ **实测不死锁**：`w_fire` 仍在 AXI 层完成（`w_ready` = `w_active` 不看 `r_active`）
⇒ ⇒ `w_active` 照常清零 ⇒ ⇒ 后续事务可继续 ⇒ ⇒ **真实后果 = 写入静默丢失**
（且 B 仍回 OKAY ⇒ ⇒ 比「卡死」更隐蔽：连响应都正常）
⇒ ⇒ 判据按「**写入是否生效**」（读回哨兵）立，**不**按「是否死锁」立
⇒ ⇒ spec delta 的 Requirement **主句**（「MUST NOT 在写数据在途时接受读地址」）仍然成立
⇒ ⇒ **不改 spec delta**（其「永久卡死」只是后果描述 ⇒ ⇒ 归档前由 `verify_openspec_delta.sh`
复核时确认是否需要订正措辞 ⇒ 本批**不**擅自改 spec 文本）。
> ⚠️ **2026-12-05（G0 批）后续**：该措辞**已按实测订正**（spec delta 的后果描述 + design/proposal 同批；
> 主句不变）⇒ ⇒ 见 `specs/axi-slave-conformance/spec.md` 的「后果描述的事实订正」块。

**变异证据**（AC2 · 两后端各跑一次）：

| 判别点 | 缺陷形态（还原后）| 修复形态 |
|---|---|---|
| ① 窗口内 `ar_ready` | `1`（⇒ AR 被接受 ⇒ **违反契约**）| `0` ✓ |
| ② 窗口读回的数据 | `0x0`（⇒ 读先于写被服务）| `0xDEADBEEF` ✓ |
| ③ 写后读回（写入生效？）| `0x0`（⇒ **写入被丢弃**）| `0xDEADBEEF` ✓ |
| 不死锁（`win_done`）| ✓ 通过（⇒ **证伪**「永久卡死」）| ✓ 通过 |
| 吞吐（AW→窗口读回完）| 4 拍 | 6 拍 |

⇒ ⇒ **三个判别点全部转红**（`CHECK` × 2 + `REQUIRE` × 1 ⇒ 一次变异运行暴露全部）
⇒ ⇒ 还原 + **重建** ⇒ 复绿（8 用例 / 74 断言）。

**吞吐代价（T1.5 · 手推 + 实测双记）**：写/读交替场景（AR 在「AW 已握手 · W 未到」窗口内
发起）⇒ ⇒ **AW → 窗口读回完**：修复前 **4 拍** / 修复后 **6 拍** ⇒ ⇒ **代价 = 2 拍**
（读被推迟到写完成之后：AR 接受推迟 1 拍 + TCM 读启动延迟 1 拍）。
⚠️ 修复前的 4 拍是**以丢失写入为代价**的 ⇒ ⇒ 两者**不可比**
⇒ ⇒ 表述口径 = 「修复后多等 2 拍，换回写入不丢」，**不是**「修复让读变慢 2 拍」。

**顺带登记面**：`include/axi4/tcm_axi_slave.h` 的 `rst_n` 补进
`.rddf/checks/port-naming-exempt.tsv`（该头被本批触及 ⇒ ⇒ 登记面 MUST 与树同源）
⇒ ⇒ 锚点 `EXPECTED_EXEMPT_PORTS` **1357 → 1358**（未登记债 79 → 78）。
⚠️ `verify_port_naming.sh` **仍红**（**78 条未登记端口** ⇒ ⇒ ⚠️ 2026-12-03 **订正**：
不是「全部来自 full 线流水线头」—— 实测分布 = `rv32i_full_pipeline.h` **34** +
`axi4/peripherals/axi_dma_lite_regs.h` **29** + `stages/full_if_stage.h` **13** +
`stages/if_stage.h` **2** ⇒ ⇒ 全部是**别的 change 的债**
⇒ ⇒ 本批**不顺手清理**（范围外）⇒ ⇒ 如实登记为预存红。


## 2. c2 —— R2 / R3（死输入 / 死端口 ⇒ 移除）

- [x] T2.1 移除 `TcmAxiSlave::tcm_ready` + 同步所有实例化点与测试
      ⇒ ⇒ 实例化点 5 处：`tests/test_tcm_axi_slave.cpp` · `examples/riscv-full/tests/full_core_harness.h`（×2）
      · `examples/riscv-full-soc/src/rv32i_full_soc_top.h`（×3）· `examples/riscv-mini/src/rv32i_core_top.h`
- [x] T2.2 移除 `DCacheSync` 的 `b_resp` / `b_valid` / `b_ready` + 同步实例化点与测试
      ⇒ ⇒ 3 处：`examples/riscv-mini/src/rv32i_core_top.h` · `examples/riscv-full/src/rv32i_full_core_top.h`
      · `tests/chlib/test_cache_pipeline_integration.cpp`
- [x] T2.3 `.rddf/checks/public-api-surface.md` 的「已移除 / 已改名的公开符号」MUST 加两行
- [x] T2.4 `.rddf/checks/public-api-removals.tsv` MUST 加对应**机械探针**
      ⇒ ⇒ 4 条 `removed` 探针（`tcm_ready` + `b_resp` / `b_valid` / `b_ready` · 后者逐名立探针）
- [x] T2.5 `scripts/verify_public_api_visibility.sh` 的锚点（`EXPECTED_PROBES` /
      `EXPECTED_REMOVAL_ROWS`）MUST 同批重算 ⇒ ⇒ **52 → 56 / 35 → 37**
      ⇒ ⇒ 护栏 MUST 自行转红过一次（棘轮）⇒ ⇒ 证据见 §2.1
- [x] T2.6 `docs/CHANGELOG.md` MUST 加「用户可见变更」条目（下游迁移指引）
- [x] T2.7 零消费者核对（仓内 grep + **判据**：`verify_public_api_visibility` 的 `removed` 探针）
- [x] T2.8 ⚠️ **核端口面 MUST 逐字不变（117）** ⇒ ⇒ `verify_riscv_soc_core_ports --line riscv-full` 绿
      ⇒ ⇒ 证据见 §2.1

### 2.1 c2 批进度记录（2026-12-03 · builder）

**处置 = 甲（移除）**（`design.md` §4 的推荐 · T0.2 定案 ⇒ 未触发「停下」分支）。

**改了什么**

| 文件 | 改动 |
|---|---|
| `include/axi4/tcm_axi_slave.h` | 删 `ch_in<ch_bool> tcm_ready`；头注释改为「TCM 侧无 `ready`（无背压）」 |
| `include/cpu/cache/d_cache_sync.h` | 删 B 通道三根端口 + 唯一的 `io().b_ready <<= ch_bool(true)`；头注释加「AXI4 主口不含 B 通道」 |
| `examples/riscv-mini/src/rv32i_core_top.h` | B 三线 ⇒ **`dslave.io().bready <<= ch_bool(true)`**（**不是**删光了事 —— 见下）；删 `dslave.io().tcm_ready` |
| `examples/riscv-full/src/rv32i_full_core_top.h` | 删 `b_resp` / `b_valid` 的 tie（端口已不存在）+ 注释改述 |
| `examples/riscv-full/tests/full_core_harness.h` | 删 `islave` / `dslave` 的 `tcm_ready` 驱动 |
| `examples/riscv-full-soc/src/rv32i_full_soc_top.h` | 删 3 处 `tcm_ready` 驱动；ITCM 处注释改述（装载优先由**写口 mux** 表达，不是背压） |
| `tests/test_tcm_axi_slave.cpp` | 删 `slave.io().tcm_ready <<= tcm.io().ready` |
| `tests/chlib/test_cache_pipeline_integration.cpp` | 删 2 条 `set_input_value(b_*)` + 注释改述 |

⚠️ **`bready` 不能跟着一起删**（本批最容易踩的坑）：mini 核里 `dslave` 是 `TcmAxiSlave`
⇒ ⇒ 它的 B 通道是**真实现**（`bvalid` 保持到 `bready`）⇒ ⇒ 若 `bready` 变成未驱动（读 0）
⇒ ⇒ `b_valid` 永不清 ⇒ ⇒ `aw_ready` 被 `!b_valid` 永久挡住 ⇒ ⇒ **从口写方向死锁**
（= 制造一个真回归）。⇒ ⇒ 处置 = **tie 1**：语义与修复前的 `b_ready` 恒真**逐拍等价**。

**零行为变化论证（逐项）**

1. `tcm_ready`：`tcm_axi_slave.h` 内**零读取点**（`grep -n 'io().tcm_ready'` ⇒ 0）
   ⇒ ⇒ 驱动它本来就不改变任何节点 ⇒ ⇒ 删除不影响产物；
2. `b_resp` / `b_valid`：`d_cache_sync.h` 内**零读取点** ⇒ ⇒ 同上；
3. `b_ready`：恒 `ch_bool(true)` ⇒ ⇒ tie 1 后**逐拍等价**（mini 核仍消费 `dslave` 的 `bvalid`）；
4. full 核：`b_resp` / `b_valid` 原本 tie 常量（**因为从口侧必须有确值** —— ADR-072 D1-f 的
   悬空输入 fail-closed）⇒ ⇒ 端口移除后**不再需要** tie ⇒ ⇒ 核 `d_*` 端口面**一字未变**。

**登记面 / 锚点（同批重算）**

| 载体 | 变化 |
|---|---|
| `.rddf/checks/public-api-surface.md` | +2 行（两族各一行 · 含迁移指引） |
| `.rddf/checks/public-api-removals.tsv` | +4 条 `removed` 探针 |
| `scripts/verify_public_api_visibility.sh` | `EXPECTED_REMOVAL_ROWS` 35 → **37** · `EXPECTED_PROBES` 52 → **56** |
| `.rddf/checks/port-naming-exempt.tsv` | 删 4 行（这 4 根端口不再存在）⇒ ⇒ 1358 → **1354** |
| `scripts/verify_port_naming.sh` | `EXPECTED_EXEMPT_PORTS` 1358 → **1354** |
| `docs/CHANGELOG.md` | 置顶条目（含两条迁移指引） |
| `include/cpu/AGENTS.md` · `include/axi4/AGENTS.md` · `examples/riscv-full/AGENTS.md` | 同步端口面描述（R2/R3 的事实） |

**棘轮自证（T2.5 · 可重复）**：把 `HEAD` 版本的同名头取到临时目录，用**同一套判定**
（剥注释/字符串后 `pid in blob`）跑 4 条探针 ⇒ ⇒ **旧树 4/4 全红 · 现树 4/4 全绿**
⇒ ⇒ 探针有判别力（不是恒绿）。

**验证证据（2026-12-03 · 本批）**

| 判据 | 命令 | 结果 |
|---|---|---|
| 编译（**全量重建**后再跑测试） | `cmake --build build -j4` | 0 error（`grep -c 'error:'` = 0） |
| **全量零回归** | `ctest --test-dir build -LE perf --output-on-failure` | **286 / 286 通过 · 0 失败**（3286.8 s） |
| 直接相关 17 条（含 6 条 `verilator_e2e`） | `ctest -R '^(test_tcm_axi_slave\|test_cache_*\|test_phase4_chlib\|test_rv32i_full_soc\|test_dma_boot\|test_full_*\|test_rv32i_full_core)$'` | 17 / 17 通过 |
| **核端口面 117 逐字**（T2.8） | `scripts/verify_riscv_soc_core_ports.sh --line riscv-full` | PASS（V1/V2/V3 · 115 核自有逐字） |
| 单源化 + C5 计数 + C6 逐线快照 | `scripts/verify_no_duplicate_rv32i_headers.sh` | PASS（C5 自述计数 32 / 9526 与磁盘一致） |
| 公开面登记 + 探针 + 缩面锚点 | `scripts/verify_public_api_visibility.sh` | PASS（R1–R6） |
| 锚点守恒 | `scripts/verify_test_counts.sh` · `scripts/verify_dual_backend_parity.sh` | PASS（297 / 87 / 339 逐字不变） |
| 端口命名棘轮 | `scripts/verify_port_naming.sh` | R2 ✓（1354）· **R1 红 = 78 条预存债**（见下） |
| rst_n 接线 · docs 链接 · AGENTS 体积 | `verify_rst_n_wiring` · `verify_docs_links` · `verify_agents_size` | 全绿 |
| openspec delta | `scripts/verify_openspec_delta.sh` | PASS（4 条全绿 · 含本 change） |
| 断言质量 | `scripts/verify_example_assertion_quality.sh` | **预存红**：`test_rv32i_soc_dual_parity` 14 ≠ 15 ⇒ 归 **C-D2 g2**（本批未改该文件） |
| examples 的 **RTL 产物面**（扁平 + 层次化） | `scripts/verify_examples_rtl_sim.sh` | **PASS**（20 项 · `tb_riscv_full_soc` 两形态 `checks=8 fails=0` · hier module 17 · ⑧ 四件套 == 产物端口表） |
| examples 运行护栏 | `./run_all_ported_tests.sh` | 29 PASS / 1 FAIL：`tb_riscv_soc` **>30 s** ⇒ 单跑 **121.9 s**、`checks=16 fails=0` ⇒ ⇒ **预存红 ③**（预算 vs 机器速度 ⇒ 归 **C-D2 g4**，与本批无关） |

**预存红的剩余量（**未变** · 如实登记）**：

- `verify_port_naming.sh` **R2 已绿**（1354 == 锚点）· **R1 仍红**：**78 条**未登记端口
  ⇒ ⇒ 实测分布（**修正 c1/c2 早期的「全部来自 full 线流水线头」**）：
  `rv32i_full_pipeline.h` **34** · `axi4/peripherals/axi_dma_lite_regs.h` **29** ·
  `stages/full_if_stage.h` **13** · `stages/if_stage.h` **2**
  ⇒ ⇒ **别的 change 的债** ⇒ 本批**不顺手清理**（与 c1 的登记一致：79 → 78 后维持）
  ⇒ ⇒ ⚠️ **后续状态（2026-12-03 · C-D2 g3 批）**：这 78 条已按用户裁决**登记**进豁免表
  （锚点 1354 → 1432 · 根因/失效条件见 `.rddf/checks/port-naming-debt.md`）⇒ ⇒ 该护栏现**全绿**；
- `.rddf/checks/public-api-surface.md` 的历史行（`DCacheSync` 的 AXI 简化口 → **19 根**）
  ⇒ ⇒ **历史记述，不回溯改写**（本批新增的两行才是「B 通道移除」的登记）；
  ⚠️ 但其**迁移指引**里「MUST 改接 full **5 通道**」会误导下游 ⇒ ⇒ 已在同格加**指针**
  （「2026-12-03 起 B 通道已移除 ⇒ 当前 = AR/R/AW/W **4 通道**；该行是 2026-11-23 的历史口径」）
  ⇒ ⇒ 行/second-column 未动 ⇒ ⇒ R2 行数锚点不受影响。

**范围外既有漂移（**只登记 · 不改** ⇒ ⇒ 交 architect 的 dated 订正）**

| # | 载体 | 事实 | 为什么不改 |
|---|---|---|---|
| ① | `docs/adr/ADR-079-...md:28`（事实 ⑨）| 「D 侧是 D-L1（组合 `ready` + 读写 **5 通道**）」⇒ ⇒ 本批移除 B 后 = **4 通道** | ① 已签批 ADR 的**表格行**不属「描述性措辞豁免」⇒ 要 oracle → critic（architect 路径）；② 该事实只服务「协议层同型」的**类比**⇒ ⇒ **决策面零影响**（full 线取指仍走 AXI4-full） |
| ② | `docs/adr/ADR-084-...md:42`（事实 ⑨）与 `:106`（§3 共性必修表）| 引用 `d_cache_sync.h:314` 的 `b_ready <<= true` 为「掩盖项」，要求「**至少登记为已知前提**」 | 该行代码**已不存在**（端口移除 ⇒ 掩盖项被**消除**，超出 ADR 的最低要求）⇒ ⇒ 表格行的订正同上归 architect |
| ③ | `.rddf/handoffs/next-session-2026-12-03-b.md:53` · `.rddf/improvements/axi-tcm-slave-b-response-hold-2026-11.md:56` | 提到 `DCacheSync` 的 `b_resp` / `b_valid` | **历史快照**（handoff / improvement 当时的证据）⇒ ⇒ 不改写 |

⚠️ ①② 的**处置建议**（给下一轮）：一次 architect 回合里做 **ADR-079 / ADR-084 的 dated 订正**（只改事实行 + 指向本 change 的 c2 批）⇒ ⇒ **不需要**重开决策。



## 3. c3 —— 收口

- [x] T3.1 零回归：`test_cache_sync` · `test_cache_pipeline_integration` · `riscv_mini_cache_smoke`
      · 核级三条 · `test_dma_boot` · 锚点期望值 = `CTEST_TOTAL` 289/2/6 · `VERILATOR_E2E_TOTAL` 86/1/0 ·
      `DUAL_BACKEND_PARITY_TOTAL` 73 · `DUAL_BACKEND_PARITY_PAIRS` **339**（基线 338 + c1 的 1 对；其余分量逐字不变）
- [x] T3.2 受影响锚点 / 期望源 / 护栏全绿
- [x] T3.3 验收报告（逐条 AC + 工具证据 + 遗留清扫 + 已用轮次）
      ⇒ ⇒ **PASS（轮次 1/3）** · 报告 = `.rddf/reviews/rv32i-tcm-slave-cache-port-cleanup-2026-12-verify.md`
- [x] T3.4 归档 + 回填母 improvement + roadmap 行（lightweight 路径：`openspec archive --yes` + `rddf archive-sync`）

### 3.1 c3 批进度记录（2026-12-05 · builder 自查 · **verifier 待跑**）

**全量重建**：`cmake --build build -j4` ⇒ **exit 0 · 0 error**（先全量重建，再跑测试）。

| 判据 | 命令 | 结果 |
|---|---|---|
| 全量零回归 | `ctest -LE perf --output-on-failure` | **286 / 286 通过 · 0 失败**（2474 s）|
| 定向 13 条（tcm / cache 族 + 全量节点） | `ctest -R '<13 条>'` | 13 / 13 通过 |
| 公开面登记 + 探针 + 缩面锚点 | `verify_public_api_visibility.sh` | PASS |
| 核端口面 117 逐字 | `verify_riscv_soc_core_ports.sh --line riscv-full` | PASS（V1/V2/V3/V5）|
| 锚点守恒（CI 门） | `verify_test_counts.sh` | PASS |
| 双后端 parity + 观测向量 | `verify_dual_backend_parity.sh` | PASS（C1–C4 + C2b）|
| 头唯一 / C6 快照 | `verify_no_duplicate_rv32i_headers.sh` | PASS |
| rst_n 接线 | `verify_rst_n_wiring.sh` | PASS |
| docs 链接 | `verify_docs_links.sh` | PASS |
| AGENTS 体积 | `verify_agents_size.sh` | PASS（55 KiB ≤ 72 KiB）|
| 端口命名棘轮 | `verify_port_naming.sh` | **PASS（1432）** |
| 断言质量 | `verify_example_assertion_quality.sh` | **PASS**（预存红 ② 已收口）|
| 测试接线 | `verify_example_test_wiring.sh` | **PASS**（⚠️ 本机需 **>600 s**；给 **3600 s** 预算后 PASS）|
| 产物面（扁平 + 层次化） | `verify_examples_rtl_sim.sh` | **PASS（20 项）** · 两形态 `checks=8 fails=0` · hier **17 module** |
| examples 运行护栏 | `run_all_ported_tests.sh` | **PASS 30 / FAIL 0 / TIMEOUT 0**（`STALE-ARTIFACT 16` 为提示项）|
| openspec delta | `verify_openspec_delta.sh` | 4 条全绿 |

**预存红复测（§4 的重写依据）**：① `verify_port_naming` **绿**（1432）· ② 断言质量 **绿** · ③ `run_all_ported_tests` **绿**；
`verify_example_test_wiring` 在本机属**慢**（内部逐条跑 CTest）而非失败 · ④ `update_test_count_anchors --check`
内部会调用 `verify_example_test_wiring.sh` ⇒ 本机无法在合理时间内完成；**CI 侧锚点门 = `verify_test_counts` 已绿**。

⚠️ **本记录是 builder 的自查证据，不是验收判定**；判定以 verifier 的 `.rddf/reviews/…-verify.md` 为准。

## 4. 预存红

> ⚠️ **2026-12-05（G0 批）**：本表立项于 2026-12-03，①–④ 已被 **C-D2**（`guard-ci-red-debt-2026-12` ·
> 2026-12-04 归档）**全部收口**：① 78 条已按用户裁决登记（`port-naming-debt.md` · 锚点 1432，护栏转绿）·
> ② 分析器词法误判已修（15 == 15）· ③ 超时口径已修（ADR-085 + 预算登记）· ④ 锚点工具已 fail-closed。
> ⇒ ⇒ **c3 复测后按实测重写本表**；**不得**沿用下表作为「预存红」证据。

| # | 护栏 | 立项时（2026-12-03）| **2026-12-05 复测** | 结论 |
|---|---|---|---|---|
| ① | `verify_port_naming.sh` | 78 条未登记端口（别的 change 的债）| **PASS（1432）**（C-D2 g3 已登记）| **已收口** |
| ② | `verify_example_assertion_quality.sh` | `test_rv32i_soc_dual_parity` 14 ≠ 15 | **PASS**（C-D2 g2 已修）| **已收口** |
| ③ | `verify_example_test_wiring.sh` / `run_all_ported_tests.sh` | 退出码 124（机器速度）| `run_all_ported_tests` **PASS 30/0**；`verify_example_test_wiring` **PASS**（⚠️ 本机 >600 s ⇒ 需 ≥3600 s 预算；**慢 ≠ 失败**）| **已收口**（本机预算注记）|
| ④ | `update_test_count_anchors.sh --check` | 空转（分组锚点下假绿）| 已 fail-closed（C-D2 g1）；⚠️ 该工具内部调用 `verify_example_test_wiring.sh` ⇒ 本机无法在合理时间跑完；**CI 门 = `verify_test_counts` PASS** | **已收口**（工具非门）|
