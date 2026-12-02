# Tasks: 预存红 / 空转护栏 / CI 全红的收口

> **立项**：2026-12-03 · 母 improvement = `.rddf/improvements/rv32i-soc-platform-2026-11.md`
> · roadmap = `.rddf/roadmap/soc-bus-changes-2026-11.md`（护栏面另立行）
> **前置**：无

## 0. 开工前

- [ ] T0.1 **Q3 交用户裁决**（运行时预算：抬预算 / 优化 / 登记 known-failing）⇒ ⇒ 未裁决不得改默认值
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

## 4. g4 —— ③ 运行时预算口径

- [ ] T4.1 按 Q3 裁决实施（抬预算 / 优化 / 登记）⇒ ⇒ **判据 MUST NOT 被放松**
- [ ] T4.2 超时 MUST 与失败**可区分**（护栏输出形态）
- [ ] T4.3 超时 MUST 报出**实测耗时**
- [ ] T4.4 `tb_riscv_soc` / `tb_riscv_full_soc` 的 30 s 超时 MUST 有明确结论

## 5. g5 —— ⑤ CI 定位 + 收口

- [ ] T5.1 `main` 最近失败 run 的**逐 job / step 定位**（`gh run view --log-failed`）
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
