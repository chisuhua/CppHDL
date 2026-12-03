# Proposal: 预存红与**空转护栏**的收口 + CI `main` 全红的定位（C-B5a 残余 ④⑤⑥ + CI 面）

> **母 improvement**：`.rddf/improvements/rv32i-soc-platform-2026-11.md`（残余项的同族）
> **来源**：C-B5a 收口时的实测登记（`tasks.md §6` ①–⑥）+ CI 观察
> **性质**：**只动护栏 / 登记面 / CI 配置** ⇒ ⇒ **不改产品行为**（除 CI 配置的口径变更）
> **决策前置**：**`docs/adr/ADR-085-runtime-guard-budget-and-timeout-semantics.md`**（**Accepted** 2026-12-03
>   · 用户裁决「预算不足 ⇒ **优化用例**，不是抬预算」⇒ ⇒ **D1–D5** 是本 change 的口径来源
>   · 审稿 = oracle 2 轮 + critic 2 轮全闭 ⇒ ⇒ 记录 = `.rddf/reviews/ADR-085-*.md`）
> **前置**：无（可独立开工）—— ⚠️ 但 **Q3 已由用户裁决**（= ADR-085 **D2** 的处置顺序）⇒ ⇒ 不再是未决项

## Why

C-B5a 收口时把**五条预存红**与**一条空转护栏**如实登记了（不静默放过），但**登记不等于收口**。
更关键的是其中一条**不是红、而是绿得太假**：

| # | 项 | 形状 | 危害 |
|---|---|---|---|
| ① | `verify_port_naming.sh` 5 条未登记端口（`tcm_axi_slave.h` 的 `rst_n` · `rv32i_full_pipeline.h` 的 4 根）| 债 | 命名护栏对存量债**已知**（登记在案）⇒ ⇒ 但每加一个组件就多一份手工登记 |
| ② | `verify_example_assertion_quality.sh`：`test_rv32i_soc_dual_parity` 逐用例计数 **14 ≠ 15** | 分析器**局限** | raw string 破坏 brace-matching ⇒ ⇒ 逐用例扫描**未完整执行** ⇒ ⇒ 该文件后半段的用例**没被检查**<br>⚠️ **实测纠正（2026-12-03 · g2 批）**：本次 14≠15 的**真因 = C++14 数字分隔符**（`{1, 0x1234<撇号>5000ull},` 的 `}` 被撇号误判吞掉）⇒ raw string 是**同批加固**的真实隐患，**不是**本次的根因 |
| ③ | `verify_example_test_wiring.sh` / `run_all_ported_tests.sh` 的 **124**（`test_rv32i_soc_dual_parity` · `tb_riscv_soc` · `tb_riscv_full_soc`）| 预算 | 护栏内置 30 s / 300 s 预算 ⇒ ⇒ 在**慢机**上把「慢」误判成「失败」⇒ ⇒ CI 上也红（`PASS 29 / FAIL 1`）|
| ④ | **`update_test_count_anchors.sh --check` 空转** | ⚠️ **假绿** | 解析式只认**标量**锚点，而 S4c-0 起锚点是**分组**（`lib=…`）⇒ ⇒ 五个锚点全报「没有该锚点 ⇒ 跳过」且**以绿退出** ⇒ ⇒ 而它被多份验收报告当**证据引用** |
| ⑤ | CI `main` 最近 **5 次 run 全 failure**（含 docs-only 提交）| 🔴 **面红** | 早于 C-B5a ⇒ ⇒ **不是**本 change 引入 ⇒ ⇒ 但它意味着**任何新提交都在红 CI 上**⇒ ⇒ 无法用 CI 当门 |

⇒ ⇒ ④ 与 ⑤ 是**「绿不可信」与「门不可用」**两类问题 ⇒ ⇒ 它们比 ①②③ 更该先收
⇒ ⇒ ①②③ 的处置都需要**口径决策**（登记 vs 改名 · 改分析器 vs 登记例外 · 抬预算 vs 优化）⇒ ⇒ 决策点见 `design.md` §3。

## What Changes

1. **④ 修成 fail-closed**：锚点护栏 MUST 识别**分组形态**锚点 ⇒ ⇒ 若解析不到 ⇒ ⇒ MUST **判红**
   （MUST NOT 「跳过」而绿）⇒ ⇒ 并 MUST 有**机械探针**证明它在分组形态下确实会红
   （自证形态：`--self-test` 投毒 ⇒ 必红 ⇒ 还原复绿）；
2. **② 分析器对 raw string 稳健**：逐用例扫描 MUST 不被 raw string 破坏 ⇒ ⇒ 计数 MUST 与
   分析器报告的字面用例数**一致** ⇒ ⇒ 该文件 MUST 不再报「逐用例扫描未完整执行」；
3. **① 命名债收口**：5 条未登记端口 MUST **改名**（首选）或**登记进豁免表**（附根因）⇒ ⇒ 决策见
   `design.md` §3 Q2；
4. **③ 运行时预算口径**：MUST 区分「**失败**」与「**超时**」⇒ ⇒ 护栏 MUST 报「超时」并给出
   **实测耗时** ⇒ ⇒ 是否抬预算 / 是否优化 MUST 有**书面口径**（`design.md` §3 Q3）⇒ ⇒
   ⚠️ **抬预算 MUST NOT 放松判据**（只放宽时间 ⇒ 判据本身不变）；
5. **⑤ CI 定位与处置**：MUST 定位 `main` 上失败的具体 job / step ⇒ ⇒ 逐条处置或登记 ⇒ ⇒
   ⚠️ **本批 MUST NOT** 把「CI 一直红」当成常态放过。

## Out of Scope

- **产品行为**（本批只动护栏 / 登记面 / CI 配置）；
- **判据本身的放松**（任何「为了让护栏绿而弱化判据」都判违规）；
- **CI 基础设施升级**（runner 规格 / 缓存策略等 ⇒ ⇒ 除非定位结论要求）；
- **C-B5a 的任何代码面**（已归档 ⇒ ⇒ 只读）。

## 验收标准

- [ ] **AC1（④ fail-closed）** 锚点护栏 MUST 在**分组形态**锚点下**实际比较**（MUST NOT 报「跳过」）
  ⇒ ⇒ 锚点与实际不一致时 MUST **判红** ⇒ ⇒ MUST 有**投毒自证**（改锚点 ⇒ 必红 ⇒ 还原复绿）
- [ ] **AC2（② 分析器稳健）** `verify_example_assertion_quality.sh` MUST 对
  `test_rv32i_soc_dual_parity` 报「逐用例计数 == 分析器字面用例数」⇒ ⇒ **零违规**
  ⇒ ⇒ MUST 有 fixture 覆盖「文件含 raw string」这一形态
- [ ] **AC3（① 命名债）** 5 条未登记端口 MUST **零残留**：或改名（⇒ ⇒ 产物端口名变更 ⇒ ⇒ 须同批更新
  期望源 / 契约表）或登记进豁免表（附根因 + 失效条件）⇒ ⇒ `verify_port_naming.sh` MUST 绿
- [ ] **AC4（③ 预算口径 · = ADR-085 D1–D4）** 运行时护栏 MUST 区分「失败」与「超时」
  ⇒ ⇒ 超时 MUST 报出**实测耗时**⇒ ⇒ **MUST 仍使护栏整体判红**（退出码非零 · ADR-085 **D1**）
  ⇒ ⇒ MUST 有**书面口径**（处置顺序 = ADR-085 **D2**：优化 → 登记抬预算 → known-failing）
  ⇒ ⇒ **判据 MUST NOT 被放松**（ADR-085 **D3** 的允许/禁止清单）⇒ ⇒ 预算 MUST 按**构建配置**
  分别定值（ADR-085 **D4**）⇒ ⇒ `tb_riscv_soc` / `tb_riscv_full_soc` 的 30 s 超时 MUST 有明确结论
  ⇒ ⇒ ⚠️ **登记载体路径 MUST 在本 change 内点名**（ADR-085 **V1**）⇒ ⇒ 否则 AC4 不可勾选
  ⇒ ⇒ **本 change 点名：`.rddf/checks/runtime-budget-registry.tsv`**（脚本可读 · 唯一真相；
  人读说明 = `.rddf/checks/runtime-budget-registry.md`；校验器 = `scripts/verify_runtime_budget_registry.sh`；
  CMake 消费者 = 根 `CMakeLists.txt` 的 `ch_apply_test_budget()`）
  ⇒ ⇒ ⚠️ 处置 MUST 走**优化用例**（用户裁决）⇒ ⇒ 抬预算只作**例外**（须理由 + 失效条件 + 复核期
  ⇒ ⇒ 且复核期到期 MUST fail-closed（ADR-085 **D4**）
- [ ] **AC5（⑤ CI 定位）** MUST 有 `main` 失败的**逐 job / step 定位结论** ⇒ ⇒ 每条 MUST 被
  **处置**或**登记**（含「早于本 change」的证据）⇒ ⇒ ⚠️ **MUST NOT** 存在「一直红所以不管」
  ⇒ ⇒ ⚠️ **CI 全红是三条独立原因**（实测 run `46867171163`）⇒ ⇒ MUST **逐条**给结论：
  ① **Debug job · ctest 9 条 `TIMEOUT 300`**（`test_dma_boot` · `test_full_line_fetch_divergence` ·
  `test_rv32i_core_mmio` · `test_rv32i_csr_instructions` · `test_rv32i_trap_entry` ·
  `test_rv32i_official_suite_g1..g4`）⇒ ⇒ 这 9 条**在本地同一 TIMEOUT 下全绿** ⇒ ⇒ 差异 =
  **Debug（-O0）+ CI runner** ⇒ ⇒ 属**第 ① 层预算**（ADR-085 **D4**）⇒ ⇒ 处置走 ADR-085 **D2**
  ② **Examples Runtime Guard · `tb_riscv_soc` >30 s**（`PASS 29 / FAIL 1`）⇒ ⇒ 属**第 ② 层预算**
  ③ **Release job · `verify_address_map_single_truth` 20 项违规** ⇒ ⇒ **真实漂移**（`.verif` 半迁态
  + 台账行数 2≠3 / 3≠2）+ **护栏自检输出混入**（`ADR-NOPE.md` · `状态非法：'已收囗'`）
  ⇒ ⇒ ⚠️ **③ 不属 ADR-085 决策面**（ADR-085 **V10 ③**）⇒ ⇒ 只作**登记** ⇒ ⇒ 两类 MUST 分别处置
- [ ] **AC6（零回归）** 本批改动的护栏 MUST 在**无改动**时保持原有判定口径（除本批明确放宽的项）
  ⇒ ⇒ 每个被改的护栏 MUST 跑 `--self-test`（若支持）⇒ ⇒ MUST 绿
- [ ] **AC7（治理面）** 受影响的登记面 / 锚点 / 期望源 MUST 同批重算且全绿 ⇒ ⇒ 遗留清扫逐条闭合

## 用户可见变更

**行为变更（护栏口径）**：

| 符号 | 变更 |
|---|---|
| `scripts/update_test_count_anchors.sh` | ⚠️ 由「解析不到 ⇒ 跳过且绿」改为「**解析不到 ⇒ 判红**」⇒ ⇒ **MUST NOT** 再被当证据引用而不核 |
| `scripts/verify_example_assertion_quality.sh` 的逐用例扫描 | ⚠️ 对 **raw string** 稳健 ⇒ ⇒ 覆盖范围**扩大**（原先漏检的用例**开始被检查**）⇒ ⇒ 可能暴露新违规 ⇒ ⇒ 那是**本批的目的**，MUST NOT 靠缩面消解 |
| 运行时护栏（`verify_example_test_wiring.sh` / `run_all_ported_tests.sh`） | ⚠️ 「超时」与「失败」MUST 可区分（**报告类目单列**）⇒ ⇒ **但门内仍判红**（退出码非零）⇒ ⇒ 「超时 ≠ 失败」**只改报告口径，不改门的通过性**（= **ADR-085 D1** 的口径 · 措辞同步义务 = ADR-085 **V12**）|
