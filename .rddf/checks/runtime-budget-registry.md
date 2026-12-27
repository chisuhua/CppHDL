# 运行时预算登记（口径 / 复核 / 失效条件）

> **登记载体**：`.rddf/checks/runtime-budget-registry.tsv`（**脚本可读** · 单一真相）。
> **口径来源**：`docs/adr/ADR-085-runtime-guard-budget-and-timeout-semantics.md`
> （**Accepted** · D1–D5）。**本文件不改判定**：判定只看 tsv + 两个消费者
> （CMake 的 `ch_apply_test_budget()` 与 `scripts/verify_runtime_budget_registry.sh`）。

## 1. 为什么需要这张表

ADR-085 **D2** 把「预算不足」的处置顺序钉死为：**优化用例 → 登记抬预算 → known-failing**。
其中「登记抬预算」是**例外** ⇒ **D4** 要求它带**复核期**，且到期未复核 MUST
**fail-closed**（视同未登记 ⇒ 护栏判红）。只有把登记放在**脚本可读**的位置，这条
fail-closed 才能机械化；写在报告里的数字**不可审计**。

同时 **D4** 要求预算按**构建配置**分别定值：同一用例在 Debug（`-O0`）与 Release
的耗时不同（CI 实测倍率见 §3），因此登记行带 `build_config` 列。

## 2. 字段与判据

`#COLUMNS` 行是列序的唯一真相：

| 列 | 含义 | 合法值 / 约束 |
|---|---|---|
| `key` | test 名或 example 名 | 非空 |
| `layer` | 预算所在层 | `ctest` · `guard-example` · `guard-default` |
| `build_config` | 构建配置 | `Release` · `Debug` · `any` |
| `measured_s` | 实测耗时（秒） | 数值；`budget_s` MUST **严格大于**它 |
| `basis` | 实测值的来源 | `measured` · `derived` · `lower-bound` |
| `budget_s` | 预算（秒） | 正整数 |
| `action` | 处置 | `baseline` · `optimize` · `raise-with-registration` · `known-failing` |
| `review_by` | 复核期 | 例外行 MUST 有 `YYYY-MM-DD` 且 **不得早于今天**；其余行 MUST 为 `-` |
| `machine` | 机器条件（D4 明文） | 非空（核数 / 负载 / CI runner） |
| `note` | 依据 / 理由 | 非空；`basis=derived` MUST 写公式与倍率来源 |

判据（`scripts/verify_runtime_budget_registry.sh`）：
R1 schema + 枚举、R2 `budget_s > measured_s`、R3 复核期 fail-closed、
R4 `(key, layer, build_config)` 唯一；可选 `--build-dir <dir>` 用
`ctest --show-only=json-v1` 的**实际 TIMEOUT** 交叉核对（V11）。

## 3. 本批（2026-12-03）的实测来源

⚠️ **计时不可跨机器比较**（D4）。本批的实测值取自 **CI 日志**（run `46867171163`），
不是本机负载下的数字：

| 量 | 值 | 来源 |
|---|---|---|
| Release ctest 逐条耗时 | 见 tsv | `ubuntu-22.04 - Release` job 的 `ctest` 输出（`Passed N sec`）|
| Debug/Release 倍率 | **6.4** | 5 条两配置都跑完的用例实测：`stall_integrity` 6.42 · `pipeline_wrapper` 7.68 · `full_core` 6.27 · `full_soc` 5.10 · `pipeline_debug` 6.31 |
| Debug 的 9 条 | 由 Release × 6.4 **推算** | Debug job 里它们都在旧预算（300 / 600）**被杀** ⇒ 真实耗时未知 ⇒ 只能推算 |
| `tb_riscv_full_soc` | 18.3 s | guard 日志时间戳差（Release runner）|
| `tb_riscv_soc` | **≥30 s（下界）** | guard 在 30 s 处被杀 ⇒ 真实值未知 |
| `test_rv32i_hier_rtl` | **5 s** | 2026-12-04 · 本机 ctest 单条路径（`ctest -R '^test_rv32i_hier_rtl$'`，build=ON/Release · verilator v5.048 **暖**缓存）· rc=0 |
| `test_rv32i_soc_dual_parity` | **478 s** | 2026-12-04 · 同上（暖缓存）· rc=0；另 CMake 注释载 2026-12-02 本机实测 **718 s**（暖缓存 · ctest 路径）|
| `riscv_mini_cache_smoke` | **3 s** | 2026-12-04 · 同上（暖缓存）· rc=0 |
| `test_stream_full_diff` | **376 s** | 2026-12-10 · 本机 4 核 · **空载** · build=ON（worktree 为 BUILD_VERILATOR=OFF）· ctest 单条路径 · rc=0；并行轮实测 478 s（争用）· change `stream-interface-hw-and-soc-2026-12` b5 批（J5 引入 P1 DRAM 语料 183 s → 376 s）|

> ⚠️ 上述 3 条的**机器条件**：4 核 · load average **12.3**（另一项目在编译）· build=ON/Release ·
> verilator **暖**缓存（`~/.cache/cpphdl/verilator` 命中 703 项）⇒ **CI 冷缓存 + 空载会更慢**
> ⇒ 它们的预算取 **ctest 的既有 TIMEOUT**（900 / 1500 / 600），不按本次实测值推导。


「推算」不违反 D4：D4 允许「按**实测倍率**推算并记录依据」。倍率本身是**实测**的。

## 4. 复核期与退出条件

本批所有 `raise-with-registration` 行的 `review_by` = **2026-12-24**。到期前 MUST：

1. 在**低负载**机器上对同配置重测受影响条目（至少 Release 的 9 条 + 两个 guard example）；
2. 用实测值替换 `derived` / `lower-bound` 行，或改成具体数字；
3. 若实测显示「同配置下也变慢」⇒ 按 D2 回到**优化用例**（D3 的允许清单），
   不得继续抬预算；
4. 复核完成后更新 `review_by`（或把 `action` 降为 `baseline` 且 `review_by` 改 `-`）。

**fail-closed**：到期未做上述动作 ⇒ `verify_runtime_budget_registry.sh --check`
判红 ⇒ `run_all_ported_tests.sh` / `scripts/verify_example_test_wiring.sh` 在启动时即退出 1
（ADR-085 D4/D5）。

### 4.1 复核记录

- **2026-12-27 复核**（到期行 17 条 ⇒ 全部 `review_by` 更新为 `2027-01-17`）：
  - **证据**：CI run `52111962494`（2026-12-27 · ubuntu-24.04 · `ctest -j4`）的 `Run tests`
    日志 ⇒ Release 9 条（`test_rv32i_core_mmio` / `test_rv32i_csr_instructions` / `test_rv32i_trap_entry` /
    `test_rv32i_official_suite_g1..g4` / `test_dma_boot` / `test_full_line_fetch_divergence`）与 Debug 7 条实测值；
    guard-example 3 条取 CI run `51623366411`（2026-12-24 · Examples Runtime Guard 成功轮）日志时间戳差。
  - **结果**：所有受影响条目实测 < 预算（余量最小 1.25x ⇒ 未触发 D2「同配置下变慢须先优化」）。
    Debug 5 条由 `derived` 改为 `measured`（当日实测）；Debug `official_suite_g1..g4` 因
    Debug leg 排除该 suite（`ci-runtime-u2404-2026-12`）无法直接实测 ⇒ 保留 `derived`，
    按当日 Release 实测 × 当日实测最大 Debug/Release 倍率 16.3 重算；
    `tb_riscv_soc` 由 `lower-bound` 改为 `measured`（50.2 s）。
  - **注意**：今日 Debug/Release 倍率实测为 11.5–16.3（原登记用 6.4）⇒ Debug 多条余量收窄
    （`test_rv32i_official_suite_g2/g3/g4` 约 1.25–1.27x）⇒ **下一次复核若继续变慢 MUST 按 D2
    回到优化用例，不得再抬预算**。

## 5. 范围说明（存量非 300 的 ctest TIMEOUT 不回溯登记）

ADR-085 V11 的「任何 TIMEOUT 调整 MUST 登记」是**本 ADR 生效后的流程约束**。
本 change 只登记**本批调整/触及**的条目（现象⑥ 的 9 条 + 2 个 guard example）。
存量里还有 **55 条**显式非 300 的 `TIMEOUT`（Release 配置实测 · `ctest --show-only=json-v1`；
verilator/perf/spinalhdl-ported 等），
它们在 ADR 之前就存在、且在调用点带理由（例如 `test_rv32i_soc_dual_parity` 的
600→900→1500 注释、`add_dual_backend_test` 的 180 默认值）⇒ ⇒ **本批不回溯登记**
（属范围外的历史存量；回溯会给本表灌入一批**没有 CI 实测**的数字，反而降低表的
可审计性）。若后续调整这些值 ⇒ **MUST** 按本表 schema 登记。

### 5.1 范围例外（2026-12-04 · change `guard-ci-red-debt-2026-12` g5 ⑧）

**登记** C3（`scripts/verify_example_test_wiring.sh`）**直接跑二进制**时暴露的
「**C3 比 ctest 更严**」缺口：

- C3 的预算 = 登记表 `ctest` 行；**无行则回落历史默认 300 s** ⇒ ⇒
  「ctest TIMEOUT > 300 且无登记行」的条目 ⇒ **C3 的上限比 ctest 更低** ⇒
  ctest 能过的条目在 C3 里**超时判红**（假红）。
- 本批实测命中 3 条（**恰好 = C3 域 ∩ CI ctest 排除集**）：
  `test_rv32i_soc_dual_parity`（ctest 1500）· `test_rv32i_hier_rtl`（ctest 900）·
  `riscv_mini_cache_smoke`（ctest 600）⇒ 已按 schema 登记（`build_config=any`，
  `measured_s` = 本机 ctest 实测 + 机器条件见 §3），并接进
  `examples/riscv-mini/CMakeLists.txt` 的 `ch_apply_test_budget()` foreach
  （**值与既有 ctest TIMEOUT 逐字相同 ⇒ 零行为变化**，只是把「真相」收到一处）。
- ⚠️ 这**不是**「回溯登记存量 TIMEOUT」（§5 的理由是「没有 CI 实测的数字」）：
  这 3 条有**本机 ctest 实测**，且 `test_rv32i_soc_dual_parity` 已在本批**实际造成
  护栏假红**（实测 478 s ≫ 300 s 默认预算 ⇒ C3 报「超时」而 ctest rc=0）。
- ⚠️ **已知遗留（本批不做）**：**系统性**修法 = 「无登记行时回落 **ctest 的实际
  TIMEOUT**」⇒ 本批**不**采用，理由 = 那会把护栏对挂死条目的保护从 300 s 放宽到
  1500 s（改的是**保护的强度**，不只是口径）⇒ ⇒ 属独立 work item。

## 6. 已知的优化候选（**本批不做** · 记录以便复核时处置）

- `examples/riscv-soc/tb_riscv_soc.cpp` 的 `kFillWords=64` / `kCycles=100` 是**解释器**
  的骨架耗时来源。缩减它们可能抬高速度，但属于**产品 TB 行为变更** ⇒ 超出本
  change 的 Out of Scope（本批只动护栏 / 登记面 / CI 配置）⇒ 不在本批顺手改。
- `test_rv32i_official_suite_g1..g4` 的 Debug 耗时是**解释器**决定的；把判据改成
  JIT 会改变被测后端 ⇒ 属判据变更（D3 禁止）⇒ 不在预算决策内处理。
