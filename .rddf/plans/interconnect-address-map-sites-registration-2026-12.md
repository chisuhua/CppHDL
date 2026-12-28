# interconnect-address-map-sites-registration-2026-12 Implementation Plan

> **两支同批**：R1-a（tohost `0x8001_0000` · 护栏能力扩展 + 引用化 + 登记） + R2（三个窗口 base · tsv 头部盲区台账具名登记）。
> 权威：`.rddf/improvements/interconnect-address-map-sites-registration-2026-12.md`（A1–A10）·
> 裁定真源 = `.rddf/reviews/adr-099-address-map-r1-adjudication-2026-12-28.md` §5 取代段。
> ⚠️ 零 `docs/adr/**` 改动 · 零 `include/ch-cpu/**` 定义改动 · 零 `ch_riscv_soc_win_map.h` 改动。

**Goal:** 让 tohost 槽进入 `.rddf/checks/address-map-sites.tsv` 并受 P1 + P1-b 保护（同时消除装配层裸字面量双份真相）；三个窗口 base 在 tsv 头部盲区台账逐条具名登记（R2）。

**Architecture:** 扩展 `scripts/lib/address_map_single_truth.py` 的显式符号清单/正则/归一（支持 `ch::ch_cpu::` 命名空间限定名），扩探针打印与合成夹具铺底，新增 self-test 新符号投毒夹具；装配层 tohost 判定改引用 `ch::ch_cpu::kToHostAddr`（数值零变化）。

**Tech Stack:** Python 3（stdlib）· bash 护栏 · g++ `-std=c++23`。

---

### Task 1 (A-2 / A-3): 护栏解析器扩展（`ch::ch_cpu::` 限定名）+ 探针 + 合成夹具

**Files:**
- Modify: `scripts/lib/address_map_single_truth.py`
- Modify: `scripts/fixtures/address_map_single_truth/table_values.cpp`
- Modify: `scripts/verify_address_map_single_truth.sh`
- Modify: `scripts/fixtures/address_map_single_truth/synthetic/examples/soc/src/top.h`
- Modify: `scripts/fixtures/address_map_single_truth/synthetic/.rddf/checks/address-map-sites.tsv`

- [x] Step 1: `address_map_single_truth.py`：`ADDRESS_SYMBOLS` 显式加归一后键 `kToHostAddr`；`normalize()` 支持 `ch::ch_cpu::` 前缀（显式枚举 · 禁 glob）；`_RX` 增 `ch::ch_cpu::kToHostAddr` 限定名匹配（保留 `(?<!:)` 约定）
- [x] Step 2: `table_values.cpp` 增 `#include "ch-cpu/riscv/rv32i_mem_map.h"` + `CH_PRINT("kToHostAddr", ch::ch_cpu::kToHostAddr)`
- [x] Step 3: `verify_address_map_single_truth.sh` 的 `reset_tree()` 铺底 `include/ch-cpu/riscv/rv32i_mem_map.h`
- [x] Step 4: 合成夹具 `top.h` 增 1 处 `ch::ch_cpu::kToHostAddr` 引用（含 include）；合成 tsv 增 1 条 `derived` 行（`kToHostAddr` / `0x80010000` / `ch::ch_cpu::kToHostAddr`）
- [x] Step 5: 跑 `verify_address_map_single_truth.sh --self-test`（既有 5 投毒 + 基线/还原全绿）

### Task 2 (A-1 / A-4 / A-5 / A-6): 装配层 tohost 引用化 + tsv 登记 + R2 头部台账

**Files:**
- Modify: `examples/ch-riscv-soc-common/ch_riscv_soc_core.h`
- Modify: `.rddf/checks/address-map-sites.tsv`

- [x] Step 1: `ch_riscv_soc_core.h` 的 tohost 命中判定改为引用 `ch::ch_cpu::kToHostAddr`（include `ch-cpu/riscv/rv32i_mem_map.h`；数值零变化 = `0x80010000`）
- [x] Step 2: tsv 保留既有 `definition include/ch-cpu/riscv/rv32i_mem_map.h` 行（恰 1 条）；新增 1 条 `kind=derived` 行（文件 = `examples/ch-riscv-soc-common/ch_riscv_soc_core.h` · 锚 = `kToHostAddr` · 期望 = `0x80010000` · 第 5 列 = `ch::ch_cpu::kToHostAddr`）
- [x] Step 3: tsv 头部盲区台账补：① 三个窗口 base 逐条具名登记（`ch_riscv_soc_win_map.h:14/15/16` + 期望值 + P2′ 不覆盖裸字面量 + 守护来源）② 算式盲区登记（`kToHostAddr + 0x1000` 不被 P1 抓红）③ 手推依据（ADR-099 D5 / ADR-099 D1）
- [x] Step 4: 跑 `verify_address_map_single_truth.sh` 主检查绿

### Task 3 (A-3/A-4 自证 + A-5/A-7 验证): 新符号投毒夹具 + 全量回归 + 簿记

**Files:**
- Modify: `scripts/verify_address_map_single_truth.sh`

- [x] Step 1: `--self-test` 新增 3 条新符号投毒（改 `kToHostAddr` 定义值 ⇒ P1/P1-b 红 · 删除引用 ⇒ R-a② 红 · 换成未登记符号 ⇒ R-a 红）⇒ 还原复绿
- [x] Step 2: 全量复核：`verify_address_map_single_truth.sh`（主 + `--self-test`）· `verify_guard_reachability.sh` · `verify_agents_size.sh` · `verify_ch_riscv_soc_structure.sh` · `verify_examples_ch_cpu_emit.sh`（若受 include 影响）
- [x] Step 3: 核对 A6 允许改动集（`git diff --name-only <BASE> <END>`）与 A7 `rddf doctor --category deferral-registration` 命中数不增
