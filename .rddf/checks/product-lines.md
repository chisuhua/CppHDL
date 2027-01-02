# 产品线登记面（**派生物** —— 由 `scripts/gen_product_lines.py` 生成）

> ⚠️ **本文件 MUST NOT 手工编辑** —— 它是每条产品线 marker 的**派生物**
> （marker = `examples/<line>/.rddf-line.yaml`，是产品线的**唯一真相**）。
> 手改 ⇒ `scripts/gen_product_lines.py --check` 报红 ⇒ 元护栏 C1 报红。
>
> **来源**：ADR-078（`docs/adr/ADR-078-dual-product-lines-and-full-line-scope.md`）
> 的 D8「产品线抽象」· S4c-0。

## 1. 产品线表

| 产品线 | 锚点目录（IP 级） | 成员目录 | 关联 ADR | 关联 capability |
|---|---|---|---|---|
| `riscv-full` | `examples/riscv-full` | `examples/riscv-full`<br>`examples/riscv-full-soc`<br>`examples/stream-full-soc`<br>`examples/stream-full-core` | ADR-078 | `rv32i-product-lines` `rv32i-data-forwarding` |
| `riscv-mini` | `examples/riscv-mini` | `examples/riscv-mini`<br>`examples/riscv-soc`<br>`examples/stream-riscv-mini` | ADR-035 ADR-046 ADR-047 ADR-069 ADR-077 | `rv32i-isa-semantics` `rv32i-data-forwarding` `rv32i-memory-timing` `rv32i-dcache-timing` `cpu-cache-subsystem` `rv32i-mmio-channel` |

## 2. CI 锚点分组

| 锚点 | 值 | 归组形态 |
|---|---|---|
| `CTEST_TOTAL` | `lib=455, riscv-mini=3, riscv-full=13` | 已归组 |
| `VERILATOR_E2E_TOTAL` | `lib=129, riscv-mini=1, riscv-full=1` | 已归组 |
| `DUAL_BACKEND_PARITY_TOTAL` | `riscv-mini=116, riscv-full=1` | 已归组 |
| `DUAL_BACKEND_PARITY_PAIRS` | `riscv-mini=552, riscv-full=0` | 已归组 |
| `EXAMPLES_TEST_SOURCES` | `riscv-mini=27, riscv-full=13, ch-riscv-soc=2, ch-dev=9, ch-cache=1` | 已归组 |

## 3. 脚本处置表

**权威源** = `scripts/product_line_scope.tsv`（15 行）⇒ 本节只是其**摘要视图**。

| 脚本 | 类 | S4c-0 的动作 | 何时才需按线分组 |
|---|---|---|---|
| `scripts/probe_r21_hier_granularity.sh` | **A** | 只登记不改（一次性探针） | 不分组 |
| `scripts/rv32i_rtl_sim_env.sh` | **A** | 只登记不改（mini 线专有 TB） | 不分组 |
| `scripts/verify_dtcm_read_timing.sh` | **A** | 只登记不改（mini 线专有场景） | 不分组 |
| `scripts/verify_rv32i_fw_init_rtl.sh` | **A** | 只登记不改（mini 线专有场景） | 不分组 |
| `scripts/verify_rv32i_elf_e2e.sh` | **A** | 只登记不改（full 线有对应物时再加行） | full 线有 ELF 流程时另议 |
| `scripts/verify_rv32i_official_rtl.sh` | **A** | 只登记不改（语料在 mini 线） | 不分组 |
| `scripts/verify_no_duplicate_rv32i_headers.sh` | **B** | **已落实**（change `rv32i-full-soc-assembly-2026-12` C4 批）：① **扫描面按 marker 派生**（`examples/*/.rddf-line.yaml` 的 `members:`）∪ 磁盘实际存在的 `examples/**/src/` ⇒ ⇒ full 线的 8 个头**不再结构性不可见**；② **C6 逐线快照**（`CH_PORT_SNAPSHOTS`）⇒ ⇒ mini 51 / full 32 两条**互不串扰**；③ **C1b 反向判据**：未登记进任何 marker 的 example 侧目录 ⇒ 判红 + 点名 ⇒ ⇒ 「新线忘了登记 marker」不静默漏检。**两态实测**：full 线存在 ⇒ PASS；人为造未登记目录 ⇒ 必红 | 持续（再加一条线 = 加一个 marker + 一行快照） |
| `scripts/verify_riscv_soc_core_ports.sh` | **B** | **已落实**（change `rv32i-full-soc-assembly-2026-12` C4 批）：**`--line <产品线>`** + **逐线参数表** ⇒ ⇒ mini（53 端口 / `Rv32iCoreTop` / `examples/riscv-mini/AGENTS.md`）与 full（117 端口 / `Rv32iFullCoreTop` / `examples/riscv-full/AGENTS.md`）**各自**与各自产物比对、**互不串扰**（ADR-078 AC4）；**未知线 ⇒ exit 2**（fail-closed）。**两态实测**：mini 与 full 两行各自 PASS；未知线 ⇒ exit 2 | 持续（再加一条线 = 逐线参数表加一行 + 核侧契约表） |
| `scripts/verify_example_assertion_quality.sh` | **B** | **已落实**：SRC_LIST 自动收集 + **登记 1 行**（full 线 · 真断言数下限 9）⇒ ⇒ 漏登记当场红。**两态实测**：present=1（既有红）· absent=1（+1 条**真** STALE = 锚点文件消失，属正确行为）⇒ 退出码相同 | 持续 |
| `scripts/verify_example_test_wiring.sh` | **B** | **已落实**：源集合**已是全扫**（`find examples -path '*/tests/*'`）⇒ 新线**自动覆盖**（实测 `OK ... → test_rv32i_full_soc`）⇒ **零改动**。⚠️ 两态未做端到端实测（单次 ~15 min 且其 C3 有既有 245s 超时脆弱性）⇒ 以逻辑论证 + 单态实测代替 | 持续 |
| `scripts/verify_examples_rtl_sim.sh` | **B** | **已落实（零改动）**：full 线**无 RTL 产物** ⇒ tsv 无行合法；「有产物但未登记」由 `verify_examples_rtl_sim_coverage.sh` 的**守恒**判据承担（实测 30 == 17 ∪ 13）⇒ 本脚本按 tsv 逐行 ⇒ full 线不涉及 | full 线进 tsv => S4c-1 起 |
| `scripts/verify_hierarchical_rtl.sh` | **B** | **已落实**：R8′ 覆盖守恒按 tsv 的 `kind=hier` 集合派生（含 full 线 `riscv-full-rv32i-core-hier` / `riscv-full-rv32i-soc-hier`）· 主产物目录仍取 mini 线语料 | 持续（按 tsv 派生） |
| `scripts/lib/rv32i_obs_vector.py` | **B** | **实测：两态退出码同为 0**（其宿主护栏 `verify_dual_backend_parity` 的 C4 只盯 mini 核的 39 根 ch_out）⇒ ⇒ S4c-0 **零改动** | full 线的向量源 => S4c-1 |
| `scripts/lib/dual_backend_parity.py` | **B** | **实测：两态退出码同为 0** ⇒ ⇒ S4c-0 **零改动**（扫描面本来就全扫；`HANDCRAFTED_DUAL` 是显式白名单） | full 线有 dual pair => S4c-1 起 |
| `scripts/verify_full_fetch_isolation.sh` | **B** | **已落实（零改动）**：它判的是**fork 隔离**（full 顶层 vs 共享顶层的差异白名单 + 共享件零 diff + mini 产物端口表）⇒ 与产品线分组正交；其 mini 侧语料由 `RV32I_HIER_EMITTER` 覆盖（同 `verify_hierarchical_rtl.sh` 先例） | full 线语料接入 => S4c-1 起 |

⇒ **A 类 6 个**（该线专属 · 只登记不改）· **B 类 9 个**（MUST 参数化）
