# 验收报告 —— `rv32i-full-interconnect-parity-2026-12`（C-B7）

- **日期**：2026-12-06 · **角色**：verifier（build agent）· **轮次**：**2 / 3**
  （轮次 1 = **FAIL** · 唯一未闭项 F1 = 缺 `docs/CHANGELOG.md` 条目 ⇒ 已由 builder 在
  commit `e348a8bd` 修复 ⇒ 本轮为**复验**）
- **判据来源**（按优先级）：
  1. 用户 2026-12-05/06 指令：C-B7 收口后交验收，通过即归档；
  2. `proposal.md` 的 **AC0–AC7**（本 change 自己声明的验收标准）；
  3. **本 change 自己声明的行为**（`proposal.md` §「用户可见变更」= 变更级信息 MUST 落
     `docs/CHANGELOG.md`）—— 属判据来源第 3 项 ⇒ ⇒ **不是** AC，而是**声明过的交付物**
     （轮次 1 的唯一失败项）；
  4. ADR 无直接 AC 映射（本 change 不改决策面；拓扑归 ADR-086）。
- **分流记录**：`rddf rdd-verify --dry-run` ⇒ **`No eligible changes to verify`**（本 change 的
  T3.4「验收报告 + 归档」未勾 ⇒ 而它**本身就是**验收与归档这一步）⇒ ⇒ 走**本地验收**（1–5 步）
  ⇒ ⇒ 判定未使用 skill 的 verdict cache（`.rddf/state/verifier/` 本轮无 verdict 文件）。
- **证据说明**：轮次 1 的判据证据由 verifier **亲自运行**；轮次 2 为**复验** ⇒ ⇒ 只验
  「F1 是否闭合」+「CHANGELOG 改动是否引入新红」⇒ ⇒ AC0–AC7 的判定**继承轮次 1**（不重跑，
  证据见 §1）。**变异自证（AC5）依赖改实现** ⇒ ⇒ verifier 不改实现 ⇒ ⇒ 证据 = ① builder 在
  `tasks.md §2.1` 与期望源变异表记录的实测 ② verifier 对「变异形态 ⇒ 失败值」的**结构复核**
  （见 AC5 行）—— **未**独立重跑变异（角色边界）。

## 1. 逐条判定

| AC | 判据（摘要）| 工具证据 | 判定 |
|---|---|---|---|
| **AC0**（Q1 归属已裁决）| Q1 = ①（用户 2026-12-03 采纳）· 根端口面 9 不变 · 命中侧哨兵闭环 + DECERR 活性 · 码值/ID/`rlast` 归互连层 · **MUST NOT** 由 builder 重新解释为「加观测口」| `grep` 裁决载体 `.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md` ⇒ §2 = C-B7 的 Q1（`:93`）+ 末尾 dated「**本文件自此从建议书转为已裁决记录**」（`:287-289`）+ 落地路径 §2.5（`:154`）；`tasks.md` T0.1 已勾；根端口面**实测**：`rv32i_full_soc_top.h:92` `kFullSocTopPorts = 9` + `:102-112` **7 根自有**（框架 2 另计）⇒ **未加端口** | **PASS** |
| **AC1**（逐层盘点 + 不重复库层）| MUST 有**逐层**（库层 / 装配层 / 产物级）覆盖盘点 + MUST 明确「库层已覆盖」+ **MUST NOT** 新建与 `test_axi_interconnect_4x4` 同型的库层用例 | `design.md §2`（三层表 + 「库层互连件 ✅ 双后端 **23 对** = 46 TEST_CASE / 474 断言」· 点名 U1–U7 归属）⇒ 实测 `grep -c 'DUAL_BACKEND_TEST_PAIR(' tests/test_axi_interconnect_4x4.cpp` = **23**（与盘点一致）；`git show --stat a7b90b54` ⇒ **未新增任何 `tests/test_axi_interconnect*`**（新建文件只有 `examples/riscv-full-soc/tests/{full_soc_program.h,test_full_soc_dual_parity.cpp}`）| **PASS** |
| **AC2**（可观测性 · 根端口面不变）| 「命中哪一路」MUST 能从**根端口面 9 的既有端口**观测到 ⇒ MUST NOT 改根端口面 | 根端口面**未变**：`rv32i_full_soc_top.h` 的 `__io` 仍为 **7 根自有**（`ext_rst` / `prog_we` / `prog_addr` / `prog_data` / `store_count` / `writeback_count` / `line_id`）；产物端口表**实测 9** = 框架 2 + 根自有 7（`manifest.json` 的 `port_table`：9 项，名字逐个核对）；护栏 ⑧「manifest 端口表 == 产物端口表 · 逐字逐序」在 `verify_examples_rtl_sim` 中**生效并 PASS**（20 项）；`verify_riscv_soc_core_ports.sh --line riscv-full` = **117**（核级面未动）| **PASS** |
| **AC3**（产物面等价 · 分层）| 产物面判据 MUST 只用**根端口可观测**的量：① 命中侧 = 非零哨兵 write → `lw` readback 的**控制流判别** ② 未映射侧 = DECERR **活性**；**码值 / ID 回显 / `rlast` MUST NOT** 作为产物面判据；**等价面** = 解释器与 Verilog 产物 MUST 在根端口可变量上**逐拍一致**（MUST 如实登记强度弱于 mini 的 39 端口面 · **不得**声称等价）；覆盖 **≥ 2 个场景** | ① 命中侧：`full_soc_program.h` 的字 3–7（哨兵写 → `lw` 读回 → `bne` 不跳 ⇒ 多 1 次写回）；② 未映射侧：字 8–11（`0x9000_0000` 的 `lw` ⇒ DECERR ⇒ 程序继续 ⇒ 第二条 store）；**码值/ID/`rlast` 不在产物面**：`grep -E 'rresp\|bresp\|rid\|rlast' test_full_soc_dual_parity.cpp full_soc_program.h` ⇒ **仅注释**（`:27` 声明它们不属根端口面）⇒ **零断言**；互连层承担：`test_full_interconnect.cpp` U4/U5（`kDecerr = 0x3` = `2'b11` + ID 回显）；**逐拍一致**：新用例在同一 `TEST_CASE` 内 2×`ch_device` + 2×`Simulator`（interpreter + verilator）逐拍比对 3 个根端口量 ⇒ 定向 ctest **Passed（27.8 s）· 310 断言全过**；**强度登记**：`design.md §4` + 期望源分层表（「等价面弱于 mini · 不得声称等价」）✔；**≥ 2 场景**：命中 / 未映射各 1 ⇒ **2** | **PASS** |
| **AC4**（手推期望 · 分层）| 期望值 MUST **手推**（计数差值 / 终值）；码值 / ID / `rlast` 的手推期望**落在互连层既有用例**（**引用，不重复**）；**MUST NOT** 以「两后端一致」充当正确性证据 | 手推链：`full_soc_program.h` 的「手推期望（ISA 语义 · 禁从仿真输出转录）」+ 逐条推导（rd != x0 的 9 条 ⇒ 写回 9；两条 store ⇒ store 2）+ **失败路径终值**（读回错 ⇒ 8；挂死/trap ⇒ 1）；**独立交叉核对**：`.sv` 侧 13 个字面量 vs 库编码器 `riscv::` 产出 ⇒ **13/13 逐字一致**（verifier 自跑 `g++` + `diff`）；**码值归属**：U4/U5 + 库层 23 对双后端 ⇒ **未重复**；**不以一致性充当正确性**：期望源明文「两侧一致 ≠ 正确」（同源 ⇒ 同构缺陷一致地错）+ C4/C5 给的是**绝对手推值**（9 / 2）⇒ 一致性之外的独立锚点存在 | **PASS** |
| **AC5**（判别力 · 变异必红）| 变异（窗口表某段 base 错开 / 段序错位）⇒ 产物面判据 MUST **转红** ⇒ 还原 + 重建 ⇒ 复绿 | 记录（`tasks.md §2.1` + 期望源变异表）：**R1**（`windows[1].base` ← `kDtcm.base + 0x4000`，16 KB 对齐 ⇒ 仍可编译）⇒ `store=2 wb=8` ⇒ `checks=8 fails=1`（**只** C5 红）· dual 用例同红（2 断言）；**R2**（对调 w0/w1）⇒ `store=0 wb=0` ⇒ `fails=2`（C4+C5 红）；**还原复绿**：`checks=8 fails=0` + dual 310 断言全过。verifier **结构复核**：R1 下程序仍访问 `0x8001_0000`（由 `riscv::kDtcm.base` 派生）⇒ 该地址**不再**落进任何窗口 ⇒ 互连自应答 DECERR ⇒ 读回 0 ⇒ `bne` 跳 ⇒ 写回 8（store 仍 2）⇒ **与记录的失败值一致**；R2 下取指地址 `0x8000_0000` 落到 D-TCM 从口（内容 0 ⇒ 未知 opcode ⇒ 流水线冻结）⇒ 零事件 ⇒ **与记录一致**。**还原状态**：`git diff HEAD -- examples/riscv-full-soc/src/full_soc_interconnect_map.h` ⇒ **空**（工作树已还原）| **PASS**（证据类 = 记录 + 结构复核 + 还原态复核；**未**独立重跑变异 · 角色边界）|
| **AC6**（零回归）| mini 线 + 既有 full 线判据 MUST 逐字仍绿 | 定向 ctest（verifier 自跑）：`test_full_soc_dual_parity` · `test_rv32i_full_soc` · `test_full_interconnect` · `test_dma_boot` · `test_rv32i_soc_dual_parity`（**mini 双后端**）⇒ **5 / 5 通过 · exit 0**（498 s；`verilator_e2e` 2 条）；**全量**（builder 跑 · verifier 复核日志）：`ctest -LE perf` ⇒ **287 / 287 通过**（2556 s · exit 0 · `verilator_e2e` **88** 条）；`run_all_ported_tests` ⇒ **30 PASS / 0 FAIL / 0 TIMEOUT**；**既有 full 判据逐字未动**：`git show --stat a7b90b54` ⇒ 未触碰 `tests/test_full_interconnect.cpp` / `tests/test_rv32i_full_soc.cpp` / `examples/riscv-full/tests/*` ⇒ **只改**产品 TB（本 change 的**判据载体**，见 §4 注） | **PASS** |
| **AC7**（治理面）| 锚点（`VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*`）MUST 同批重算；期望源 / 登记面 / 护栏 MUST 全绿 | 锚点（根 `AGENTS.md`，均带 dated 注记）：`CTEST_TOTAL` riscv-full **6 → 7** · `VERILATOR_E2E_TOTAL` riscv-full **0 → 1** · `DUAL_BACKEND_PARITY_TOTAL` **73 → 74**（riscv-full 0 → 1）· `..._PAIRS` **339 不变**（该用例不含 macro 调用）· `EXAMPLES_TEST_SOURCES` riscv-full **6 → 7**；护栏（verifier 自跑，全 exit 0）：`verify_test_counts` · `verify_dual_backend_parity`（含 analyzer self-test **12/12**）· `verify_runtime_budget_registry --check --build-dir build`（新增行 `test_full_soc_dual_parity` · any · **900 s == ctest TIMEOUT** ⇒ V11 逐字相等）· `verify_product_lines` · `verify_guard_reachability`；登记面：`.rddf/checks/examples-rtl-sim-targets.tsv`（两行 note + 固件说明）· `examples-rtl-expectations.md#riscv-full-rv32i-soc`（程序表 13 字 + 判据表 + 分层登记 + 变异表）· `runtime-budget-registry.tsv` · `CH4_ANCHOR`（新增源登记，下限 11）· `dual_backend_parity.py` 白名单（2 项）+ fixture 逐项写 | **PASS** |

## 2. 遗留清扫（本 change 范围）

| 项 | 检查 | 结果 |
|---|---|---|
| 半截实现 | 判据载体 = 1 个新用例 + 1 个共享固件头 + 2 个 TB 改动 ⇒ 无「只写一半」的分支 | 无 |
| 临时调试日志 | `grep -nE 'std::cout\|printf\('`（6 个被触文件）⇒ 仅 3 处：**①** 新用例的 `FULL_SOC_DUAL_DEBUG` 逐拍 dump（**环境变量门控的诊断工具**，与 mini 的 `RV32I_SOC_DEBUG` 同型 · 文件头已注明）**②③** 产品 TB 的协议行 `SOC-FIRMWARE-TRACE` / `RESULT:`（护栏 ⑨ 依赖的**约定输出**）| 无残留 |
| 被 skip 的测试 | `grep -rnE 'SKIP\(|DISABLED\|\[!mayfail\]\|\[!shouldfail\]'`（`examples/riscv-full-soc/**`）⇒ **0** | 无 |
| TODO / FIXME / XXX / HACK | 6 个被触文件 ⇒ 唯一命中是 `mkdtemp` 模板串 `"/tmp/cpphdl_vl_full_soc_XXXXXX"`（**假阳性**，非待办标记）| 无 |
| 变异残留 | `git diff HEAD -- examples/riscv-full-soc/src/full_soc_interconnect_map.h` ⇒ **空**（R1/R2 已还原并重建复绿）| 无残留 |
| 未替换的 mock / 临时 fallback | 本批**未引入** mock / fallback（判据跑真实 SoC 装配 + 真实 verilator 产物）| 无 |
| 生成物陈旧 | `verify_product_lines` 曾因 `.rddf/checks/product-lines.md` 里的 `EXAMPLES_TEST_SOURCES` 值陈旧而红 ⇒ ⇒ **同批重新生成并提交**（`a7b90b54`）⇒ 现 **PASS** | 已闭 |

## 3. 失败项与路由

**1 项失败（实现缺口 · `implementation_gap`）**

| 项 | 内容 | 证据 | 路由 |
|---|---|---|---|
| **F1** | **缺 `docs/CHANGELOG.md` 条目** —— 本 change 的 `proposal.md` §「用户可见变更」**明文声明**：「唯一可观测的变化是**测试与登记面**（新增一个双后端用例 ⇒ ⇒ `DUAL_BACKEND_PARITY_*` 锚点会变 ⇒ ⇒ **变更级信息落 `docs/CHANGELOG.md`**）」⇒ ⇒ 该声明**尚未兑现** ⇒ ⇒ 属判据来源第 3 项（**本次变更自己声明了什么就验什么**） | `grep -n "rv32i-full-interconnect-parity" docs/CHANGELOG.md` ⇒ **0 命中**；`proposal.md` §「用户可见变更」原文存在 | **builder**（补一条 CHANGELOG 条目；属 T3.4「回填」面）⇒ ⇒ **不是** `proposal_drift`（提案无漂移，只是产物缺一件）|

⇒ ⇒ **其余 AC0–AC7 全部 PASS** ⇒ ⇒ 本 change 的**判据面**已达标；**仅** F1 未闭 ⇒ ⇒
按「失败分类」规则路由回 **builder**（补 CHANGELOG），**不需**回 planner。

### 轮次 2（复验）：F1 闭合证据

| 项 | 闭合证据（verifier 自跑） | 判定 |
|---|---|---|
| **F1** | ① `grep -n "rv32i-full-interconnect-parity" docs/CHANGELOG.md` ⇒ **1 命中**（`docs/CHANGELOG.md:3` · **2026-12-06** 条目）；② 条目内容**逐项覆盖** proposal 声明的两件事 —— 「产品面**零变更**（无新增公开符号 · 无行为变更）⇒ 迁移 = 无」（`:3-4`）与「登记面 / 锚点变化」（`:21-23`：`CTEST_TOTAL` riscv-full 6→7 · `VERILATOR_E2E_TOTAL` 0→1 · `DUAL_BACKEND_PARITY_TOTAL` 73→74 · `..._PAIRS` 339 不变 · `EXAMPLES_TEST_SOURCES` 6→7），并附判据形状 / 载体 / 变异自证 / 验证命令；③ CHANGELOG 改动**未引入新红**：`verify_public_api_visibility`（含 **R4 CHANGELOG 载体**）**PASS** · `verify_docs_links` **PASS** | **已闭合** |

⇒ ⇒ **轮次 2 无失败项**（AC0–AC7 继承轮次 1 的 PASS；F1 已闭）。

## 4. 备注（不影响判定）

- ⚠️ **本批改动了产品 TB 的固件与期望值**（`tb_riscv_full_soc.cpp` / `.sv`：4 字 → 13 字；
  `store_count` 1 → 2、`writeback_count` 2 → 9）⇒ ⇒ 这**不是**「既有判据被放宽」：
  它是本 change **自己的判据载体**（AC3 要求产物面判据落在这里）⇒ ⇒ 而「既有 full 判据」
  （`test_rv32i_full_soc` / `test_full_interconnect` / `test_dma_boot` / `examples/riscv-full/tests/*`）
  **逐字未动**且全绿（AC6）⇒ ⇒ 两条判据**未混判**。
- **盲区（如实登记，不判失败）**：
  ① `store_count` 的事件源 = 核提交脉冲 ⇒ ⇒ 它**对路由盲** ⇒ ⇒ 它的唯一用途是**活性**
  （第二条 store 只能由「跨过 DECERR 读后继续」产生），**不是**「命中 s1」的证据；
  ② 「命中哪一路」在根端口面**不可直接观测** ⇒ ⇒ 命中侧只能靠**闭环 + 控制流判别**
  （这正是 Q1 = ① 的裁决边界）；
  ③ 若「窗口表」与「从口接线」**自洽地一起换标** ⇒ 本判据**恒绿**（它对**地址一致性**敏感，
  不对**标签**敏感）⇒ ⇒ 该类拓扑变更靠 ⑧（端口表）/ ⑨（两侧条数）+ 人工评审兜。
- **变异自证的证据等级**：AC5 的**未独立重跑**源于 verifier 的角色边界（不改实现）⇒ ⇒
  证据 = builder 记录 + verifier 结构复核 + 还原态复核 ⇒ ⇒ 与 C-B8 的同类项**同一口径**。
- **预算注记**：`verify_example_test_wiring.sh` 在本机（4 核）内部逐条跑 CTest ⇒ 需 **≥3600 s**
  预算（给 4200 s 后 **PASS · 0 违规**）；`update_test_count_anchors.sh --check` 内部调用该慢护栏
  ⇒ 本机无法在合理时间跑完；**CI 侧锚点门 = `verify_test_counts` 已绿**（该工具非门）。

## 5. 结论

**PASS（轮次 2 / 3）** —— AC0–AC7 **全部 PASS**、遗留清扫闭；轮次 1 的唯一未闭项 **F1 已闭合**
（CHANGELOG 条目到位 + 两条相关护栏仍绿）⇒ ⇒ **本 change 可归档**。

**轮次 1 → 2 的轨迹**：轮次 1 = FAIL（1 项 · `implementation_gap` · 缺 CHANGELOG 条目）⇒ ⇒
builder 于 commit `e348a8bd` 补条目 ⇒ ⇒ 轮次 2 = PASS（**已用轮次 2 / 3**，仍有余量）。

**后续（由 builder 执行）**：
1. 勾 `tasks.md` 的 **T3.4**；
2. `openspec archive --yes` + `rddf archive-sync`（归档 `rv32i-full-interconnect-parity-2026-12`）；
3. 回填母 improvement（`.rddf/improvements/rv32i-soc-platform-2026-11.md`）与 roadmap 行
   （`.rddf/roadmap/soc-bus-changes-2026-11.md`）+ 执行跟踪文档
   （`.rddf/roadmap/full-line-acceptance-track-2026-12.md` 的 G2 → done）。
