# riscv-full-ip-rtl-delivery-2026-12 验收报告

- **change**：`riscv-full-ip-rtl-delivery-2026-12`（已归档：`openspec/changes/archive/2026-12-15-riscv-full-ip-rtl-delivery-2026-12/`）
- **日期**：2026-12-15
- **角色**：builder（本地验收 · 未调用 `rdd-verifier` skill：无 proposal `## 验收标准` 机器段 / 归档已完成）
- **已用轮次**：1

## 判据来源

change 的 `## Acceptance`（`proposal.md` 5 条）。

## 逐条判定

| AC | 判定 | 证据 |
|---|---|---|
| 默认模式 `RESULT: checks=7 fails=0` | PASS | `./build/examples/riscv-full/tb_rv32i_full_core` ⇒ `RESULT: checks=7 fails=0` |
| 两形态 SV TB `RESULT: checks=19 fails=0` | PASS | `verify_examples_rtl_sim.sh` 两行（`tb_rv32i_full_core` / `riscv-full-rv32i-core-hier`）均 `RESULT: checks=19 fails=0` |
| `verify_examples_rtl_sim` + `verify_hierarchical_rtl` R8′ | PASS | 前者 `PASS（26 项）`；后者 `R8′ 5 个 kind=hier 单元 · 双向相等 · 锚点=5` + `riscv-full-rv32i-core-hier 117 根` |
| `verify_examples_rtl_sim_coverage` 守恒 | PASS | `33 == 21 ∪ 12`（落选表 12 行完整 · 列纯） |
| 文档漂流清理 + `verify_docs_links` / `verify_roadmap_fragments` | PASS | 两护栏 PASS；`verify_product_lines` PASS；`verify_riscv_soc_core_ports --line riscv-full` PASS（117 端口） |

## 附加验证

- `verify_example_assertion_quality.sh` PASS；`verify_port_naming.sh` PASS
- 层次化产物 module 数：`riscv-full IP` = 8（`top` + 5 stage + `HazardUnit` + `ForwardingMux_32_`）；端口 117（手推 tuple 来自 `rv32i_full_core_top.h` `__io` 声明顺序）
- 零驱动门 ⑩：`riscv-full-rv32i-core-hier` PASS（未驱动集合 == 基线）
- 登记面：`product-lines.md` 由 marker 重新派生（`gen_product_lines.py --check` OK）

## 遗留清扫

- stream / riscv 范围内无新增 TODO / 注释掉的代码 / skip 测试；`tb_rv32i_full_core.*` 无未完成标记。
- 未使用输出显式接 `sink`（避免 Verilator UNUSEDSIGNAL）。

## 注意

- 验收过程中误删 `.rddf/state/verifier/`（gitignored 记账目录 · 内含历史 verdict cache / audit log）；
  该目录不属本 change 产物，已在报告中如实披露、不补造。
