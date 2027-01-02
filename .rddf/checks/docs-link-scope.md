---
# ⚠️ **本文件是台账** ⇒ ⇒ `evidence:` 必填（`scripts/verify_ledger_evidence.sh` 的 R1）
#    ⇒ 指向**派生器自己的护栏**（本表的分级漂移由它抓 ⇒ ⇒ 同一载体）
evidence: probe:scripts/verify_docs_links.sh
---

# 文档链接护栏 —— 分级登记表（**派生 · 禁手改**）

> ⚠️ **本文件由 `scripts/lib/docs_link_scope.py --render` 生成** ⇒ ⇒ **手改无效**
> （下次 `--render` 会覆盖 ⇒ 分级漂移会被 C5 抓）。
> 分级规则见 `docs/DOCUMENT-ARCHITECTURE.md` §9.1（治理口径正本）。

**统计**：扫描 757 篇 · L1 **61** 篇 · L2/L3 696 篇

## 显式登记的例外（无法由前缀机械判定）

| 文件 | 级别 |
|---|---|
| `docs/CHANGELOG.md` | L2 |

## L1 活文档（死链 / 行号 / 本机路径 MUST 全绿）

| # | 文件 |
|---|---|
| 1 | `QUICK_REFERENCE.md` |
| 2 | `READING-GUIDE.md` |
| 3 | `README.md` |
| 4 | `docs/DOCUMENT-ARCHITECTURE.md` |
| 5 | `docs/PROJECT-OVERVIEW.md` |
| 6 | `docs/README.md` |
| 7 | `docs/architecture/2026-11-02-hierarchical-rtl-output.md` |
| 8 | `docs/architecture/2026-11-17-rtl-verification-single-source.md` |
| 9 | `docs/architecture/2026-11-19-document-governance.md` |
| 10 | `docs/architecture/2026-12-07-stream-bus-compiler-spike-evidence.md` |
| 11 | `docs/architecture/2026-12-08-adr-087-rev2-d8-delta-handoff.md` |
| 12 | `docs/architecture/README.md` |
| 13 | `docs/architecture/ch-verif-traffic-library-contract.md` |
| 14 | `docs/architecture/generic-interconnect-architecture.md` |
| 15 | `docs/architecture/rv32i-microarchitecture.md` |
| 16 | `docs/architecture/spikes/README.md` |
| 17 | `docs/architecture/stream-bus-product-line-design.md` |
| 18 | `docs/developer_guide/README.md` |
| 19 | `docs/developer_guide/architecture/verilog-codegen-architecture.md` |
| 20 | `docs/developer_guide/openspec-specs-guide.md` |
| 21 | `docs/developer_guide/patterns/COMPONENT-LIFECYCLE-GUIDE.md` |
| 22 | `docs/developer_guide/patterns/HIERARCHICAL-DELIVERY-EVIDENCE.md` |
| 23 | `docs/developer_guide/patterns/HIERARCHICAL-RTL-AUTHORING-GUIDE.md` |
| 24 | `docs/developer_guide/patterns/JIT-DEBUGGING-GUIDE.md` |
| 25 | `docs/developer_guide/patterns/PORT-NAMING-GUIDE.md` |
| 26 | `docs/developer_guide/rv32i-rtl-delivery-and-sim.md` |
| 27 | `docs/developer_guide/verilator-integration.md` |
| 28 | `docs/ip/README.md` |
| 29 | `docs/ip/ch-dev/ch-dma.md` |
| 30 | `docs/riscv-mini/dual-backend-gap-analysis.md` |
| 31 | `docs/riscv-mini/test-architecture.md` |
| 32 | `docs/simulation/ARCHITECTURE.md` |
| 33 | `docs/skills/README.md` |
| 34 | `docs/skills/cpphdl-bundle-patterns/SKILL.md` |
| 35 | `docs/skills/cpphdl-component-lifecycle/SKILL.md` |
| 36 | `docs/skills/cpphdl-input-port-assignment/SKILL.md` |
| 37 | `docs/skills/cpphdl-shift-fix/SKILL.md` |
| 38 | `docs/skills/cpphdl-simulator-port-value/SKILL.md` |
| 39 | `docs/skills/simulator-api-quickref.md` |
| 40 | `docs/usage_guide/01-simulator-api.md` |
| 41 | `docs/usage_guide/02-component-design.md` |
| 42 | `docs/usage_guide/03-bundle-patterns.md` |
| 43 | `docs/usage_guide/04-testbench-guide.md` |
| 44 | `docs/usage_guide/05-verilator-backend.md` |
| 45 | `docs/usage_guide/06-spinalhdl-comparison.md` |
| 46 | `docs/usage_guide/07-stream-components.md` |
| 47 | `docs/usage_guide/README.md` |
| 48 | `examples/riscv-full-soc/README.md` |
| 49 | `examples/riscv-full/README.md` |
| 50 | `examples/riscv-mini/README.md` |
| 51 | `examples/riscv-mini/RUNNING-ELF.md` |
| 52 | `examples/riscv-mini/tests/riscv-arch-test/PROVENANCE.md` |
| 53 | `examples/riscv-mini/tests/riscv-tests/PROVENANCE.md` |
| 54 | `examples/riscv-soc/README.md` |
| 55 | `examples/spinalhdl-ported/README.md` |
| 56 | `tests/README.md` |
| 57 | `tests/benchmark/README.md` |
| 58 | `tests/fixtures/assertion_quality/README.md` |
| 59 | `tests/fixtures/hierarchical_tree_extract/README.md` |
| 60 | `tests/fixtures/struct_ports/README.md` |
| 61 | `tests/hier_corpus_registry.md` |

## 规则摘要

- **L1 前缀**：`docs/usage_guide/` · `docs/developer_guide/` · `docs/skills/` · `docs/simulation/` · `docs/riscv-mini/` · `docs/ip/` · `docs/architecture/` · `tests/` · `examples/` · `samples/`
- **L2/L3 前缀（最长优先）**：`docs/adr/` · `docs/archive/` · `docs/skills/archive/` · `.rddf/` · `openspec/changes/archive/`
- **混合目录派生**：`docs/architecture/phases|*review*|README.md` ⇒ L2，其余 `docs/architecture/*.md` ⇒ L1；仓根散落 `*.md` ⇒ L1（`PHASE1-REVISED-PLAN.md` / `perf_results.md` / `Compare.md` ⇒ L3）；`docs/*.md` ⇒ L1
- **out-of-scope（不扫）**：`AGENTS.md` 家族 · `openspec/**` · `.rddf/checks/**` · `external/**`
- **P1 豁免**：`docs/archive/**`（逐字保留区）

