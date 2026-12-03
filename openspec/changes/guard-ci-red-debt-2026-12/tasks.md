# Tasks: 预存红 / 空转护栏 / CI 全红的收口

> **立项**：2026-12-03 · 母 improvement = `.rddf/improvements/rv32i-soc-platform-2026-11.md`
> · roadmap = `.rddf/roadmap/soc-bus-changes-2026-11.md`（护栏面另立行）
> **前置**：无

## 0. 开工前

- [x] T0.1 **Q3 = 用户裁决（2026-12-03）= ② 优化用例** ⇒ ⇒ 口径载体 = **ADR-085**（Accepted ·
      **D1–D5**）⇒ ⇒ **不再阻塞** ⇒ ⇒ 本批 MUST 与 ADR-085 逐条对齐
- [ ] T0.2 Q1 / Q2 定案（认得的锚点形态范围 · 命名债走改名还是登记）

## 1. g1 —— ④ 锚点护栏 fail-closed

- [ ] T1.1 `scripts/update_test_count_anchors.sh` 支持**分组形态**锚点（`lib=…, riscv-…=…`）
- [ ] T1.2 解析不到锚点 ⇒ ⇒ MUST **判红**（MUST NOT 「跳过」而绿）
- [ ] T1.3 **投毒自证**：改一个锚点 ⇒ ⇒ 必红 ⇒ ⇒ 还原 ⇒ 复绿（自证形态 MUST 可重复）
- [ ] T1.4 既有用法兼容（`--check` / `--dry-run` / `apply`）

## 2. g2 —— ② 分析器对 raw string 稳健

- [ ] T2.1 `scripts/lib/assertion_quality.sh` 的逐用例扫描 MUST 跳过 raw string 区段**且计入**
- [ ] T2.2 `test_rv32i_soc_dual_parity` MUST 报「逐用例计数 == 分析器字面用例数」
- [ ] T2.3 fixture MUST 覆盖「文件含 raw string」形态 ⇒ ⇒ `verify_assertion_quality_fixtures.sh` 绿
- [ ] T2.4 ⚠️ 覆盖扩大后**暴露的新违规 MUST 逐条处置**（MUST NOT 靠缩面消解）

## 3. g3 —— ① 命名债

- [ ] T3.1 按 Q2 结论处理 5 条未登记端口（改名 ⇒ ⇒ 同批更新期望源 / 契约表 / C6 快照）
- [ ] T3.2 `verify_port_naming.sh` MUST 绿
- [ ] T3.3 ⚠️ **测试文件注释里不得提及带 `rst_n` 的组件类名**（`verify_rst_n_wiring` 按**文本提及**判定）

## 4. g4 —— ③ 运行时预算口径（= **ADR-085 D1–D4**）

- [ ] T4.1 按 **ADR-085 D2** 的顺序实施：**优化用例（首选）** → 登记抬预算（例外）→ known-failing
      ⇒ ⇒ **判据 MUST NOT 被放松**（= D3 的允许/禁止清单）
- [ ] T4.2 超时 MUST 与失败**可区分**（护栏输出形态）⇒ ⇒ ⚠️ **但门内仍判红**（退出码非零 = **D1**）
      ⇒ ⇒ **MUST NOT** 做成「不计入失败数 ⇒ exit 0」⇒ ⇒ 反向判据（构造必超时 ⇒ 必红）MUST 有
      （= **V2**）
- [ ] T4.3 超时 MUST 报出**实测耗时**（= D1 / **V2**）
- [ ] T4.4 `tb_riscv_soc` / `tb_riscv_full_soc` 的 30 s 超时 MUST 有明确结论
- [ ] T4.5 **登记载体路径 MUST 在本批点名**（= ADR-085 **V1**：目标 / 实测 / **构建配置** / 预算 /
      处置 / 复核期）⇒ ⇒ 载体 MUST 落在**脚本可读**的位置（= **D4** 的 fail-closed 前置）
- [ ] T4.6 预算 MUST 按**构建配置**分别定值（= **D4**）⇒ ⇒ 登记 MUST 同时记**机器条件**
      （核数 / 负载）⇒ ⇒ 「实测」可复算
- [ ] T4.7 **ctest 的 `TIMEOUT` 属性**（第 ① 层预算）MUST 走**同一流程**（登记 + CHANGELOG +
      复核期 fail-closed = **D4** / **V11**）⇒ ⇒ 现象 ⑥ 的 9 条 MUST 有结论（**V10 ①**）
- [ ] T4.8 capability `example-runtime-coverage` 的主 spec 措辞
      MUST 由本 change 的 **spec delta** 同步（= ADR-085 **V12**）⇒ ⇒ 「超时**记为失败**」改为
      「**报告类目单列** · **门内仍判红**」⇒ ⇒ ⚠️ MODIFIED MUST **逐字完整重述**该 Requirement
      （指南规则 3）

## 5. g5 —— ⑤ CI 定位 + 收口

- [x] T5.1 `main` 最近失败 run 的**逐 job / step 定位**（`gh run view --log-failed`）⇒ ⇒ **已定位
      三条独立原因**（run `46867171163`）：① Debug job 的 ctest **9 条 `TIMEOUT 300`**（第 ① 层预算 ·
      本地同 TIMEOUT 全绿 ⇒ 差异 = Debug -O0 + CI runner）② Examples Runtime Guard 的 `tb_riscv_soc`
      >30 s（第 ② 层预算）③ Release job 的 `verify_address_map_single_truth` **20 项违规**（真实漂移
      `.verif` 半迁态 + 台账 2≠3 / 3≠2 · **护栏自检输出混入** `ADR-NOPE.md` / `状态非法：'已收囗'`）
      ⇒ ⇒ ⚠️ **③ 不属 ADR-085 决策面**（= **V10 ③**）⇒ ⇒ 只作**登记** ⇒ ⇒ 处置归 **AC5**
- [ ] T5.2 每条失败 MUST 被处置或登记（含「早于本 change」的证据）⇒ ⇒ **MUST NOT**「一直红所以不管」
- [ ] T5.3 本批改动的每个护栏 MUST 跑 `--self-test` ⇒ ⇒ 绿
- [ ] T5.4 登记面 / 锚点 / 期望源同批重算且全绿
- [ ] T5.5 验收报告（逐条 AC + 工具证据 + 遗留清扫 + 已用轮次）
- [ ] T5.6 归档 + 回填母 improvement + roadmap 行

## 6. 预存红（本批要收的项：①–④）

| # | 护栏 | 现象 | 收口批次 |
|---|---|---|---|
| ① | `verify_port_naming.sh` | 5 条未登记端口 | g3 |
| ② | `verify_example_assertion_quality.sh` | 逐用例 14 ≠ 15 | g2 |
| ③ | `verify_example_test_wiring.sh` / `run_all_ported_tests.sh` | 退出码 124 | g4 |
| ④ | `update_test_count_anchors.sh --check` | **空转**（假绿）| g1 |
| ⑤ | CI `main` | 最近 5 次 run 全 failure | g5 |
