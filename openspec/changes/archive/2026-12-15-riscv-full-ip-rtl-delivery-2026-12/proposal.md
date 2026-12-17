# riscv-full-ip-rtl-delivery-2026-12

## Why

`riscv-full` 产品线（ADR-078）已有 **SoC 级** RTL 产物（`Rv32iFullSocTop` 扁平 + 层次化），
但 **IP 级**（`Rv32iFullCoreTop` · 零 TCM）没有独立发射入口 / 独立 TB / 登记行：
只能作为 `Rv32iFullCoreTop` module 出现在 full SoC 的层次化产物里。这样「riscv-full IP RTL」
无法独立交付与验证（与 mini 线的 `tb_rv32i_soc` 不对称）。

本 change 补上独立的 IP 级产品单元（发射入口 = `tb_rv32i_full_core` · 扁平 + 层次化两形态），
并把文档里的端口/模块数漂移一并订正。

## What Changes

- 新增 `examples/riscv-full/tb_rv32i_full_core.cpp`（发射入口 = TB 自身 · 默认模式 7 条手推判据）。
- 新增 `examples/riscv-full/tb_rv32i_full_core.sv`（手写独立 TB · 简化 I 侧 AXI4-full 存储模型 · 19 条判据）。
- 登记 `.rddf/checks/examples-rtl-sim-targets.tsv` 两行（`kind=target` + `kind=hier`）·
  更新 `REGISTERED_TARGETS` 18→19 / `REGISTERED_HIER` 4→5。
- 期望源新节 `.rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-core` +
  `scripts/lib/hier_r8p_expectations.py` 的 `_RISCV_FULL_CORE` 手推 tuple（117 根）。
- `examples/CMakeLists.txt` 跟踪 `tb_rv32i_full_core`；`examples/riscv-full/CMakeLists.txt` 注册 target。
- 文档漂移清理：`docs/developer_guide/rv32i-rtl-delivery-and-sim.md` 的端口/模块数
  （34/8/10 → 53/10/17）、`examples/riscv-full/.rddf-line.yaml` 的进度注记、
  `.rddf/checks/product-lines.md` / `scripts/product_line_scope.tsv` 的 full 端口数（34→117），
  `examples/riscv-full/README.md` 补 IP 级发射命令。
- 修改 `examples-rtl-sim-coverage` 的「两形态交付单元 MUST 提交可审计的产物面证据」Requirement：
  内联 `kind=hier` target 名集合加入 `riscv-full-rv32i-core-hier`。

## Acceptance

- [x] `tb_rv32i_full_core` 默认模式输出 `RESULT: checks=7 fails=0`
- [x] flat / hier 两形态 SV TB 输出 `RESULT: checks=19 fails=0`
- [x] `verify_examples_rtl_sim.sh`（新两行）与 `verify_hierarchical_rtl.sh` R8′ 通过
- [x] `verify_examples_rtl_sim_coverage.sh` 守恒通过（tracked 31 == covered ∪ excluded）
- [x] 文档漂移清理完成且 `verify_docs_links.sh` / `verify_roadmap_fragments.sh` 通过

## 用户可见变更

- 新增 riscv-full **IP 级 RTL 产品单元**的发射入口与独立 TB：
  `examples/riscv-full/tb_rv32i_full_core.cpp`（扁平 / 层次化两形态）+
  `examples/riscv-full/tb_rv32i_full_core.sv`（手写独立 TB）；同步登记 `examples-rtl-sim-coverage`
  与期望源；订正端口/模块数文档漂移（34/8/10 → 53/10/17 等）。无库层公开 API 变化，
  既有 SoC 级 / legacy 产物行为不变。
