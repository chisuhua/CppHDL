# axi4-legacy-retirement-2026-12 Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 完成 legacy AXI4 退役的 **R1 批次**（弃用登记 · 零物理移动）：① 类 4 三头的 4 个公开符号在活账「已弃用（尚未移除）」章登记 4 行（含移除窗口 + 迁移指引）并删章标题后缀；② `byte_lane` 中立化（新增 `include/chlib/byte_lane_mask.h`，`include/axi4/byte_lane.h` 改为转发头，全部消费者零改动）；③ `docs/CHANGELOG.md` 弃用公告 + 资产矩阵留档一致。

**Architecture:** 零物理移动 —— `include/axi4/**` 头文件集合不变（只 `byte_lane.h` 转发改写 + `AGENTS.md` 注释行）；弃用登记走活账「已弃用（尚未移除）」章（无 tsv 绑定、无锚点变动）；`byte_lane` 用转发头形态（实现落 `::chlib::detail`，旧符号路径 `axi4::detail::*` 经 `using` 保持可用）⇒ 全部消费者零改动、行为逐位不变。

**Tech Stack:** C++23 · Catch2 v3.7（`add_dual_backend_test` 双后端）· CMake · 仓内护栏脚本范式（`verify_public_api_visibility.sh` / `verify_header_self_contained.sh` / `verify_header_odr.sh` / `verify_example_only_headers.sh` / `verify_test_counts.sh`）

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/chlib/byte_lane_mask.h` | **新建**：`::chlib::detail` 下 3 个 `inline` 函数（`byte_lane_mask` / `byte_lane_valid_mask` / `byte_lane_apply`）的实现 |
| `include/axi4/byte_lane.h` | **改写为转发头**：`#include "chlib/byte_lane_mask.h"` + `namespace axi4::detail { using ...; }`（3 个符号） |
| `include/chlib.h` | 聚合头加一行 `#include "chlib/byte_lane_mask.h"` |
| `include/chlib/AGENTS.md` | STRUCTURE 加一行 `byte_lane_mask.h` |
| `include/axi4/AGENTS.md` | 实现位置注释行同步（:230,248-250） |
| `.rddf/checks/public-api-surface.md` | 「已弃用（尚未移除）」章 **+4 行** + 删标题后缀「—— 下游现在就该迁移」 |
| `docs/CHANGELOG.md` | 新增 `## 2026-12-25` 段（弃用公告 + 跨仓迁移指引） |

### Tests

| File | Responsibility |
|---|---|
| `tests/test_axi_byte_lane.cpp` | **不改**（既有测试经转发头间接覆盖 3 个符号） |
| `tests/CMakeLists.txt` | **不改**（零测试变动 ⇒ 计数锚点零变动） |

---

### Task 1: 前置 gate 核对 + 弃用登记（AC-1 / AC-2）

**Files:**
- Modify: `.rddf/checks/public-api-surface.md`
- Modify: `docs/CHANGELOG.md`
- Test: `scripts/verify_public_api_visibility.sh`

- [ ] **Step 1: 核对前置 gate（AC-2）** —— 确认 ADR-094 §7 G5 已落盘、已过 oracle → critic、Status 已转已决：

```bash
grep -n "G5" docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md
grep -n "G5\|§7" .rddf/reviews/ADR-094-real-protocol-adapters-and-axi4-family.md
grep -n "Status" docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md
```

Expected: 三条命令均命中；§7 Status 为已决（Accepted）。未满足 ⇒ **本 change 不启动**。

- [ ] **Step 2: 写失败测试（章内断言）** —— 先跑现有护栏确认基线，再写 AC-1 的章内断言命令：

```bash
awk '/已弃用（尚未移除）/,/^## /' .rddf/checks/public-api-surface.md | grep -cE '^\|'
awk '/已弃用（尚未移除）/,/^## /' .rddf/checks/public-api-surface.md | grep -cE 'AxiLiteSlave|AxiToAxiLiteConverter|AxiLiteToAxiAdapter|AxiLiteMatrix2x2'
grep -c '^### \*\*已弃用（尚未移除）\*\*$' .rddf/checks/public-api-surface.md
```

Expected: 当前 `|` 行数 = 4（表头 + 分隔 + 2 既有行）· 符号命中 = 0 · 章标题等值 = 0（当前带后缀）⇒ FAIL。

- [ ] **Step 3: 写最小实现** —— ① 删 `.rddf/checks/public-api-surface.md` 章标题后缀（`### **已弃用（尚未移除）** —— 下游现在就该迁移` → `### **已弃用（尚未移除）**`）；② 在该章表格新增 **4 行**（每行 5 列非空：符号 / 弃用日 / 依据 / 移除窗口 / 迁移指引）：

| 符号 | 弃用日 | 依据 | 移除窗口 | 迁移指引 |
|---|---|---|---|---|
| `AxiLiteSlave` | 2026-12-25 | ADR-094 §7 G5 | 就绪矩阵全满足 + 下游窗口届满（复审目标日 2027-06-30 · 流程触发点：新层 AXI4-Lite 从端能力立项/就位 · 任何触及 `include/axi4/**` 的 change 启动） | 不建议新设计采用；继任能力尚未确立；现有下游暂无可执行替换路径 |
| `AxiToAxiLiteConverter` | 2026-12-25 | ADR-094 §7 G5 | 同上 | 同上 |
| `AxiLiteToAxiAdapter` | 2026-12-25 | ADR-094 §7 G5 | 同上 | 同上 |
| `AxiLiteMatrix2x2` | 2026-12-25 | ADR-094 §7 G5 | 同上 | 同上 |

⚠️ 新增行 MUST NOT 含粗体 `**移除**` / `**改名**` / `**物理删除**`（否则 `verify_public_api_visibility.sh` R2 行数正则误计 ⇒ `EXPECTED_REMOVAL_ROWS=37` → 38 ⇒ 红）⇒ 兼容面仍在期间**不得**登记进 `.rddf/checks/public-api-removals.tsv`。
③ `docs/CHANGELOG.md` 新增 `## 2026-12-25` 段（弃用公告 + 跨仓迁移指引）。

- [ ] **Step 4: 跑测试确认通过** —— 同 Step 2 的命令 + 护栏：

```bash
awk '/已弃用（尚未移除）/,/^## /' .rddf/checks/public-api-surface.md | grep -cE '^\|'   # == 8
awk '/已弃用（尚未移除）/,/^## /' .rddf/checks/public-api-surface.md | grep -cE 'AxiLiteSlave|AxiToAxiLiteConverter|AxiLiteToAxiAdapter|AxiLiteMatrix2x2'   # == 4
grep -c '^### \*\*已弃用（尚未移除）\*\*$' .rddf/checks/public-api-surface.md   # == 1
awk '/已弃用（尚未移除）/,/^## /' .rddf/checks/public-api-surface.md | grep -cE '不建议新设计采用|暂无可执行替换路径|2027-06-30|流程触发点'   # == 4
bash scripts/verify_public_api_visibility.sh
```

Expected: 全部 PASS。

- [ ] **Step 5: 延后 commit** —— 按仓内约定，execute 阶段不逐任务 commit（archive 阶段统一提交）。

---

### Task 2: `byte_lane` 中立化（AC-3）

**Files:**
- Create: `include/chlib/byte_lane_mask.h`
- Modify: `include/axi4/byte_lane.h`
- Modify: `include/chlib.h`
- Modify: `include/chlib/AGENTS.md`
- Modify: `include/axi4/AGENTS.md`
- Test: 编译探针 + `scripts/verify_header_self_contained.sh`

- [ ] **Step 1: 写失败测试（编译探针）** —— 写一个探针 TU，断言旧符号路径全量可用（含显式模板实参）：

```bash
printf '#include "axi4/byte_lane.h"\nusing M1 = decltype(axi4::detail::byte_lane_mask<32>);\nusing M2 = decltype(axi4::detail::byte_lane_valid_mask<32,32>);\nusing M3 = decltype(axi4::detail::byte_lane_apply<32,32>);\n' > /tmp/opencode/bl_probe.cpp
c++ -std=c++23 -fsyntax-only -Iinclude /tmp/opencode/bl_probe.cpp
```

Expected: 当前 PASS（基线）⇒ 本步先确认基线；Step 3 改写后必须仍 PASS。

- [ ] **Step 2: 跑测试确认失败（新头不存在）** —— 先写新头的消费探针：

```bash
printf '#include "chlib/byte_lane_mask.h"\nusing M1 = decltype(chlib::detail::byte_lane_mask<32>);\nusing M2 = decltype(chlib::detail::byte_lane_valid_mask<32,32>);\nusing M3 = decltype(chlib::detail::byte_lane_apply<32,32>);\n' > /tmp/opencode/bl_new_probe.cpp
c++ -std=c++23 -fsyntax-only -Iinclude /tmp/opencode/bl_new_probe.cpp
```

Expected: FAIL（`chlib/byte_lane_mask.h` 不存在）。

- [ ] **Step 3: 写最小实现** —— ① 新建 `include/chlib/byte_lane_mask.h`：把 `include/axi4/byte_lane.h` 的 3 个函数实现原样搬入，ns 改为顶层 `::chlib::detail`（与 `include/chlib/stream.h:32` 一致），3 个函数 MUST 保留 `inline`（否则 `chlib.h` 被多 TU 包含 ⇒ 链接期 `multiple definition`）；② `include/axi4/byte_lane.h` 改为转发头：

```cpp
#pragma once
#include "chlib/byte_lane_mask.h"
namespace axi4 { namespace detail {
using ::chlib::detail::byte_lane_mask;
using ::chlib::detail::byte_lane_valid_mask;
using ::chlib::detail::byte_lane_apply;
} }
```

③ `include/chlib.h` 加一行 `#include "chlib/byte_lane_mask.h"`；④ `include/chlib/AGENTS.md` STRUCTURE 加一行 `byte_lane_mask.h`；⑤ `include/axi4/AGENTS.md:230,248-250` 实现位置注释同步。

⚠️ 新头文件名 MUST 避开与 `include/axi4/byte_lane.h` 同名（否则 `verify_example_only_headers.sh:102-105` 的 basename 归并判歧义 ⇒ 两个都不判）⇒ 定为 `include/chlib/byte_lane_mask.h`。

- [ ] **Step 4: 跑测试确认通过** —— 同 Step 1 + Step 2 的探针 + 护栏：

```bash
c++ -std=c++23 -fsyntax-only -Iinclude /tmp/opencode/bl_probe.cpp
c++ -std=c++23 -fsyntax-only -Iinclude /tmp/opencode/bl_new_probe.cpp
grep -c "^inline " include/chlib/byte_lane_mask.h   # >= 3
bash scripts/verify_header_self_contained.sh
bash scripts/verify_header_odr.sh
```

Expected: 全部 PASS。

- [ ] **Step 5: 延后 commit**。

---

### Task 3: 护栏 + 计数锚点 + 零物理移动（AC-4 / AC-5 / AC-6）

**Files:**
- Test: `scripts/verify_public_api_visibility.sh` · `scripts/verify_example_only_headers.sh` · `scripts/verify_test_counts.sh` · `scripts/verify_axi_window_overlap_guard.sh` · `scripts/verify_hierarchical_p8.sh` · `scripts/verify_chlib_naming_honesty.sh`

- [ ] **Step 1: 写失败测试（护栏全量）** —— 跑 AC-6 的 8 条护栏，确认基线：

```bash
bash scripts/verify_header_self_contained.sh
bash scripts/verify_header_odr.sh
bash scripts/verify_public_api_visibility.sh
bash scripts/verify_example_only_headers.sh
bash scripts/verify_test_counts.sh
bash scripts/verify_axi_window_overlap_guard.sh
bash scripts/verify_hierarchical_p8.sh
bash scripts/verify_chlib_naming_honesty.sh
```

Expected: 基线全绿（若红 ⇒ 先记录，不属本 change 引入）。

- [ ] **Step 2: 跑测试确认失败（负向判据）** —— 确认零物理移动与零测试变动：

```bash
git diff <base>..HEAD -- include/axi4/axi4_lite_slave.h include/axi4/axi4_lite_matrix.h include/axi4/axi_to_axilite.h
git diff --name-only <base>..HEAD -- include/axi4
git diff <base>..HEAD -- openspec/specs tests
git diff <base>..HEAD -- tests/CMakeLists.txt
git diff <base>..HEAD -- AGENTS.md
```

Expected: 前 4 条为空；`include/axi4` 只允许 `byte_lane.h` + `AGENTS.md`；`AGENTS.md` 空（锚点段逐字未变）。

- [ ] **Step 3: 写最小实现** —— 本步**不改产品代码**：只核对 AC-4/AC-5/AC-6 的判据（若发现越界 ⇒ 回退越界改动）。确认 `include/axi4/**` 头文件集合不变、`tests/**` 与 `openspec/specs/**` 零 diff、4 个计数锚点逐字未变。

- [ ] **Step 4: 跑测试确认通过** —— 同 Step 1 的 8 条护栏 + Step 2 的 5 条 diff 判据 ⇒ 全部 PASS。

- [ ] **Step 5: 延后 commit**。

---

### Task 4: 全量回归（AC-7）

**Files:**
- Test: 全仓构建 + ctest + examples + samples

- [ ] **Step 1: 写失败测试（全量重建）** —— 按仓内纪律先全量重建（`ctest` 不自动重建 ⇒ 旧二进制假绿）：

```bash
cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"
```

Expected: 0 errors。

- [ ] **Step 2: 跑测试确认失败（基线）** —— 跑 ctest 确认基线：

```bash
ctest --test-dir build --output-on-failure
```

Expected: 基线全绿。

- [ ] **Step 3: 写最小实现** —— 本步**不改产品代码**：只确认在役产品线（`riscv-full` / `riscv-mini` / `riscv-soc` / `stream-full-*` / `stream-riscv-mini`）零改动。

- [ ] **Step 4: 跑测试确认通过** —— 全量回归：

```bash
cmake --build build --target all-examples -j"$($HOME/.config/opencode/scripts/build-budget.sh)"
./run_all_ported_tests.sh
bash scripts/run_all_samples.sh
git diff <base>..HEAD -- examples
```

Expected: 全部 PASS；`examples` diff 为空。

- [ ] **Step 5: 延后 commit**。

---

### Task 5: 归档连带义务 + 资产矩阵留档（AC-8）

**Files:**
- Modify: `docs/CHANGELOG.md`
- Modify: `.rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md`（核对一致）
- Test: `scripts/verify_public_api_visibility.sh` · `scripts/verify_chlib_naming_honesty.sh`

- [ ] **Step 1: 写失败测试（归档连带义务）** —— 跑 AC-8 的判据：

```bash
grep -c "AxiLiteSlave\|AxiToAxiLiteConverter\|AxiLiteToAxiAdapter\|AxiLiteMatrix2x2" .rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md
grep -c "axi4_lite_slave.h\|axi4_lite_matrix.h\|axi_to_axilite.h" .rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md
grep -n "## 2026-12-25" docs/CHANGELOG.md
bash scripts/verify_public_api_visibility.sh
bash scripts/verify_chlib_naming_honesty.sh
```

Expected: 基线（`## 2026-12-25` 未落 ⇒ FAIL）。

- [ ] **Step 2: 跑测试确认失败** —— 同 Step 1。

- [ ] **Step 3: 写最小实现** —— ① 确认 `docs/CHANGELOG.md` 的 `## 2026-12-25` 段已落（Task 1 已写）；② 确认 proposal.md 带 `<!-- touched-components: -->`（空标记：`byte_lane` 非 chlib 组件 ⇒ 无组件须登记）；③ 确认资产矩阵与本 change 的 3 个头名 + 4 个符号名逐字一致；④ 归档文件 MUST 带非空 `## 用户可见变更` 段（`verify_public_api_visibility.sh` R1）。

- [ ] **Step 4: 跑测试确认通过** —— 同 Step 1 ⇒ 全部 PASS。

- [ ] **Step 5: 延后 commit** —— archive 阶段统一提交。
