# ADR-095 —— `examples/interconnect` 协议示例集形态（设计头 + C++ TB + 标准 emit-rtl / emit-only smoke）

- **Status**: **Accepted**（2026-12-18 用户签批 · 起草同日至 Proposed；oracle 首轮 REJECT（F-01～F-11）→ 修订 → 增量复核 **APPROVE** · critic 第 1 轮 REJECT（1 BLOCKER + 4 SF）→ 已逐条修订 → 闭合复审因模型不可用降级为内置自检代替，见审稿指针）· **2026-12-18 dated addendum（G2，见 ADR-094 §6.2）**：oracle 复核 APPROVE；critic 审稿因模型不可用按降级路径以内置自检代替
- **Date**: 2026-12-18
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-092 · ADR-093 · ADR-094（真实协议适配器范围）· ADR-087/088（既有 examples 先例）· ADR-074（RTL 验证单一真相）
- **关联 change**: `openspec/changes/archive/2026-12-19-interconnect-real-protocol-adapters-and-examples/`（**已归档**）
- **AC 映射**: V1→AC-8 · V2/V3→AC-9 · V4→AC-10 · V5/V6→AC-11
- **审稿指针**: `.rddf/reviews/ADR-095-examples-interconnect-protocol-demos.md`
- **与既有 ADR 关系**: 不修改 ADR-087/088；不改变 `examples/axi4/**`、`examples/stream/**` 的产品面登记与护栏。

---

## 1. 背景与问题

- 新通用互连层（`include/interconnect/**`，P0）**没有任何 examples**（`examples/`、`samples/` 对该层引用为零）。
- 用户裁决（2026-12-18）：新建独立目录 `examples/interconnect/` 构建**完整的不同协议示例**（覆盖
  ADR-094 D2 协议清单，含 AXI4 Full/Lite 在新层的重实现）；**示例形态 = 设计头 + C++ TB + 标准 `--emit-rtl`（emit-only smoke）**
  （不走 `.verif` / 生成 `.sv` 的产品面三模式）。
- 既有 examples 规范（`examples/axi4/AGENTS.md`、`examples/stream/AGENTS.md`）是「三角色分离 +
  `.verif` 单一验证源 + 生成 `.sv` 独立 TB + `.rddf/checks/examples-rtl-sim-targets.tsv` 登记 +
  `verify_examples_rtl_sim.sh` 两形态等式」⇒ 成本高，不适合一次铺开 12 协议。
- 需避免「新增即漏」与 CI 守恒冲突：`examples/CMakeLists.txt` 的 `CH_TRACKED_EXAMPLE_TARGETS` +
  `run_all_ported_tests.sh` C1 要求每个 main() 程序被跟踪；`verify_examples_rtl_sim_coverage.sh` ① 又要求
  `tracked == 覆盖表(kind∈{target,soc}) ∪ 落选表(.rddf/checks/examples-rtl-sim-exclusions.tsv)` 且互斥；
  `product_lines.py` C2 要求 `examples/` 每个一级目录登记 `examples/.non-product-lines` 或产品线 marker。

## 2. 决策

### 2.1 **D1** —— 目录与文件形态：`examples/interconnect/<proto>/`，设计头 + C++ TB（+ CLI 标准 emit-rtl）

- 目录：`examples/interconnect/<proto>/`（ADR-094 D2 的每个真实协议一个子目录），含：
  - `<proto>_example_top.h` —— 设计定义（**无 `main`**）：实例化 `include/interconnect/proto/<proto>` 适配器
    与 L1 Core（或协议通道链路），顶层端口具名平铺（ADR-042 D5）；
  - `tb_<proto>_example.cpp` —— 激励驱动（**含 `main`**）：手推期望断言；默认运行打印
    `RESULT: checks=N fails=0`（失败非零退出）；支持 `--emit-rtl` 发射；
  - 公共 `examples/interconnect/AGENTS.md`（文件角色/命令/覆盖清单）与 `examples/interconnect/CMakeLists.txt`
    （`add_subdirectory` + `add_executable` + 注册到 `CH_TRACKED_EXAMPLE_TARGETS`）。
- 协议集合 = **ADR-094 D2 的真实协议清单全量**（AXI4 Full / AXI4-Lite / AXI4-Stream / APB /
  Wishbone classic / Wishbone pipelined / AHB-Lite / Avalon-MM / TL-UL / TL-UH / TL-C / CHI）；
  `pilot_mem`/`pilot_noc` 示例可选、不作验收项。每个示例 MUST 使用**新层适配器**；AXI4 Full/Lite 示例
  **不得**引用 `include/axi4/**` 旧引擎（`EngineMS`/`FullAdapter`/`LiteAdapter`）。
- **`--emit-rtl` CLI 契约统一复用 `include/rtl_emit/cli.h`**（`strip_mode_flags` + `require_out_dir` +
  `run_emit_cli`）：`--emit-rtl --out <dir>`；缺 `--out`/未知参数 exit 2（拒绝污染 CWD）；`emit_hygiene`
  默认 on；存在诊断（悬空输入等）⇒ exit 1；成功 exit 0（manifest + 产物写出）。

### 2.2 **D2** —— 验证与登记：「轻量但不静默」

- 每个 `tb_<proto>_example.cpp` MUST 进 `examples/CMakeLists.txt` 的 `CH_TRACKED_EXAMPLE_TARGETS`
  ⇒ 被 `all-examples` 构建、被 `run_all_ported_tests.sh` 运行（满足 C1/C2/C3 守恒）。
- **显式落选登记（闭合 CI 守恒）**：每个 `tb_<proto>_example` MUST 逐行登记
  `.rddf/checks/examples-rtl-sim-exclusions.tsv`（`reason` = ADR-095 协议接口轻量示例、非 RTL 产品单元；
  `return_condition` = 升级产品面时按 ADR-074 补齐 `.verif`/`.sv` 四件套并转入覆盖表），同步该表头部计数注释；
  **不**登记 `.rddf/checks/examples-rtl-sim-targets.tsv`。
- **不要求**：`.verif` 验证源 / 生成 `.sv` 独立 TB / `verify_examples_rtl_sim.sh` 两形态等式。
- **emit-only smoke 必须机器执行（单一载体）**：唯一入口 = `scripts/verify_examples_interconnect_emit.sh`
  （循环 `examples/interconnect/*/tb_*_example --emit-rtl --out <tmpdir>`：exit 0 且 manifest/产物存在；
  无 Verilator/`.verif`/`.sv`）；`--self-test` 做「悬空输入 / 未具名端口」投毒自证（必红 → 还原复绿）；
  该脚本挂 `.github/workflows/ci.yml` 且与 `.rddf/checks/guard-reachability.md` 双向登记（含 `--self-test` 调用点）。
- **质量门槛（每示例 MUST）**：① 手推期望值（禁抄仿真输出）；② 覆盖正常事务 + 反压/stall +
  协议边界或错误路径（按 ADR-094 D3 能力 cap 判断）；③ 显式 PASS/FAIL 判定（`RESULT: checks=N fails=0`，
  失败非零退出）；④ 不复制库适配器语义（见 D3）。
- **簿记**：新 `main()` 程序同步根 `AGENTS.md` Test counts 快照的「examples 的 main() 程序」计数 +
  四个测试锚点（若新增 ctest target/dual pair 则同步 `CTEST_TOTAL`/`VERILATOR_E2E_TOTAL`/
  `DUAL_BACKEND_PARITY_TOTAL`/`_PAIRS`）且必过 `verify_agents_size.sh`（≤72 KiB，只改锚点数字/索引，
  不写流水）；修正 `examples/CMakeLists.txt` 头部已陈旧的计数注释；`.rddf/checks/examples-rtl-sim-exclusions.tsv`
  头部计数注释同步。
- **运行时预算**：`run_all_ported_tests.sh` 对无登记行的 example 回退默认 `TIMEOUT_SECONDS`（免逐项登记）；
  示例默认沿用该默认值；**若实测某示例超过默认预算** ⇒ MUST 在 `.rddf/checks/runtime-budget-registry.tsv`
  新增 `guard-example` 行（`measured_s` 实测 + `basis`/`action` 按 ADR-085 D4 口径登记，不得静默超时）。
- **不触发** Catch2 源口径：这些 tb 是 main() 程序（**禁止**在 `examples/interconnect/**` 使用 `TEST_CASE`
  或建 `examples/interconnect/tests/` 子目录），因此 `EXAMPLES_TEST_SOURCES` 锚点不变，
  `verify_example_test_wiring.sh` / `verify_example_assertion_quality.sh` 维持绿。

### 2.3 **D3** —— 与 `tests/` 的分工：示例不造第二套权威

- `examples/interconnect/**` = **面向使用者的最小端到端用法与装配示范**（每协议一个）：展示端口接线、
  adapter 四象限调用、L1 Core/通道链路装配与基本事务流程。
- 深层判据仍归 `tests/` + 护栏：字段契约表逐字段 tie/转接、错 tie 变异必红、编译负例全集、
  L1 协议无关性 banned-token 扫描、反压矩阵穷举、宽 payload 产物面等；**字段契约捕获测试名 MUST 指向
  `tests/test_interconnect_*.cpp`**（ADR-094 D3），不得填示例 TB 名。
- **禁止**在 examples 中重定义协议语义/字段映射（必须复用 `include/interconnect/proto/<proto>/**` 与
  `include/interconnect/core/**`）；示例与测试不得各写一份权威；不新建 `.verif` 语义源。

### 2.4 **D4** —— 与既有 examples / 产品面 / PacketChannel 拓扑的关系

- 不修改既有 `examples/axi4/**`、`examples/stream/**`、`examples/stream-full-*` 的文件与产品面登记；
  `examples/interconnect` 独立目录、独立 `CMakeLists.txt`，由 `examples/CMakeLists.txt` `add_subdirectory` 引入。
- **`examples/.non-product-lines` 登记**：新增一行
  `examples/interconnect<TAB>通用互连协议接口示例（无 RV32I 核）`（product_lines.py C2 归属完备性）。
- 旧 `examples/axi4` 继续演示旧实现（不删不迁）；新层 AXI4 Full/Lite 示例只在 `examples/interconnect/`。
- **TL-C / CHI 示例边界**（与 ADR-094 D4 同句）：**协议层通道视图 + 点对点独立通道链路**
  （验证正向阻塞时反向通道独立推进）；**多节点 PacketChannel M×S 交换不在本期**（不放开 `core/**`）；
  示例不得自写路由/仲裁（ADR-093 D5）；示例说明显式标注「仅协议层接口，不含一致性/credit/retry」。
- `examples/interconnect/**` 进入根 `AGENTS.md` 的 examples 索引与 `examples/interconnect/AGENTS.md`；
  产品面 RTL 仿真登记（tsv/.verif/.sv）明确不在本次接入。

## 3. 选项对比表

| 决策点 | 选项 | 结论 | 理由 |
|---|---|---|---|
| 示例验证形态 | **A 完整三模式产品面（`.verif` + 生成 `.sv` + tsv 登记）** | ❌ 拒 | 12 协议铺开成本过高；用户明确选择轻量形态 |
| 示例验证形态 | **B 设计头 + C++ TB + 标准 emit-rtl smoke（本 ADR D1/D2）** | ✅ 采纳 | 用户裁决；可运行、有手推断言、可机执行 emit smoke |
| 示例验证形态 | **C 仅设计头 + 无断言 demo** | ❌ 拒 | 无判别力；违背「显式 PASS/FAIL」纪律 |
| 目录落点 | **A 扩展现有 `examples/axi4/**` / `examples/stream/**`** | ❌ 拒 | 混淆新旧 AXI4 实现；污染既有产品面登记 |
| 目录落点 | **B 新目录 `examples/interconnect/<proto>/`（本 ADR D1）** | ✅ 采纳 | 与 include/interconnect 对应；独立隔离；可整体回滚 |
| 目录落点 | **C 只在 `tests/` 旁挂示例** | ❌ 拒 | 示例不可见、不符合 examples/ 角色 |
| 登记/运行策略 | **A 只 `add_executable`，不纳入运行护栏** | ❌ 拒 | 触发 C1「新增即漏」；示例从不被运行 |
| 登记/运行策略 | **B 纳入 `CH_TRACKED_EXAMPLE_TARGETS` + 落选表登记；不接 `.verif`/targets tsv（本 ADR D2）** | ✅ 采纳 | 被构建+被执行；且满足 `verify_examples_rtl_sim_coverage` 守恒 |
| 登记/运行策略 | **C 构建但不执行（disabled_examples）** | ❌ 拒 | 违背「示例必须可运行」目标 |
| 验证源 | **A 强制 `.verif` 单一语义源** | ❌ 拒 | 与 B 形态冲突、成本高 |
| 验证源 | **B C++ TB 手推期望断言 + emit-only smoke（本 ADR D1/D2）** | ✅ 采纳 | 期望可审计；发射可机执行 smoke |
| 验证源 | **C 仅靠 emit-rtl 产物与 C++ 双跑对照** | ❌ 拒 | 无独立手推期望；同构缺陷两后端一致地错 |

## 4. 后果 / 代价

**正面**：每协议有可运行、可读的最小示例；`examples/interconnect` 成为新层真实协议用法入口；不改既有
examples；满足 `run_all_ported_tests.sh` 与 `verify_examples_rtl_sim_coverage` 守恒；emit smoke 机器可判。

**负面 / 风险**：
- C++ TB 无 `.verif` 强制等式 ⇒ 断言质量依赖手推 + review + `RESULT: checks=N fails=0` 约定；
- 落选表登记后，若将来升级产品面需同步移出落选表并入覆盖表（return_condition 已写明）；
- 12 个示例 main() 增加 `run_all_ported_tests.sh` 运行时长（保持单测级轻量）；
- 根 `AGENTS.md` 接近 72 KiB 上限 ⇒ 只更新锚点/索引，禁写流水；`examples/CMakeLists.txt` 计数注释需同步；
- emit smoke 不替代 Verilator/lint 产品面验证（后者仍由 `tests/` 的宽 payload/负例护栏覆盖）。

**回滚路径**：删除 `examples/interconnect/**` + 撤回 `examples/CMakeLists.txt` 的 `add_subdirectory` 与
`CH_TRACKED_EXAMPLE_TARGETS` 条目 + 移除 `.rddf/checks/examples-rtl-sim-exclusions.tsv` 对应行 +
`examples/.non-product-lines` 行 + 快照计数回退；既有 examples/tests 零改动。

## 5. Verification（前瞻可勾选验收判据 · 映射 AC-8～AC-11）

- [x] **V1 目录/文件齐全**：ADR-094 D2 每个协议有 `<proto>_example_top.h`（无 `main`）+
  `tb_<proto>_example.cpp`（有 `main`）；`examples/interconnect/AGENTS.md` 与 `CMakeLists.txt` 存在；
  `grep '^int main'` 只命中 tb；**无 `TEST_CASE`、无 `examples/interconnect/tests/`**。
- [x] **V2 可运行**：`./run_all_ported_tests.sh` 全绿（含新增示例）；每示例输出 `RESULT: checks=N fails=0`
  （N>0，失败非零退出）；断言为手推期望；不使用旧 `include/axi4/**` 引擎。
- [x] **V3 登记/守恒**：每个示例在 `CH_TRACKED_EXAMPLE_TARGETS` 且逐行登记
  `.rddf/checks/examples-rtl-sim-exclusions.tsv`（reason/return_condition 齐全）⇒
  `verify_examples_rtl_sim_coverage.sh` 绿；`examples/.non-product-lines` 已登记 `examples/interconnect`
  ⇒ `product_lines.py` 归属检查绿；`verify_example_test_wiring.sh` / `verify_example_assertion_quality.sh` 绿。
- [x] **V4 emit-only smoke（机器执行）**：单一载体 `scripts/verify_examples_interconnect_emit.sh` 遍历全部示例
  `--emit-rtl --out <dir>`（exit 0 + manifest/产物存在，复用 `rtl_emit/cli.h`；缺 `--out` exit 2）；
  `--self-test`「悬空输入/未具名端口投毒必红 → 还原复绿」；挂 `ci.yml` + `guard-reachability.md` 双向登记；
  不要求生成 `.sv` / targets tsv / 两形态等式。
- [x] **V5 既有面/簿记**：`examples/axi4/**`、`examples/stream/**`、`tests/**` 既有文件不变
  （除 ADR-094 D3 / §6.2 的 `WSkid` 必填 `rst_n` 复位修正及其调用点）；
  根 AGENTS.md Test counts 快照与四个测试锚点、`examples/CMakeLists.txt` 头部计数注释、
  落选表头部计数注释同步；`verify_agents_size.sh` 通过（≤72 KiB）。
- [x] **V6 边界**：示例只演示 ADR-094 D3 cap 内行为；TL-C/CHI 示例为点对点独立通道链路并显式标注
  「仅协议层接口」；不含路由/仲裁/一致性引擎。
