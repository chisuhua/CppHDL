# ADR-092 ~ ADR-102 验收复核（复跑）报告（2026-12-28）

- **载体**：`.rddf/reviews/`（审查记录面 · 非 ADR 正文 · 非 change 产物）
- **上承**：`.rddf/reviews/adr-092-102-governance-review-2026-12-28.md`（主审账本 §7 逐条取证 · §9 收尾复核批；其中 §9.4 记「宿主无 `build/` 树 ⇒ ~35 条 ctest/示例判据今日无法复跑」）
- **本报告的作用**：把 2026-12-28 下午的**仓内复跑证据**落成可核记录，并**区分「仓内复跑通过（今日）」与「归档报告证据（今日未重跑）」两类**；同时对剩余 9 条未勾判据的后续路径做复核（§7）。
- **基准**：`HEAD = 9d288c71`（`fix(include): 跨目录裸名 include 改为相对 include/ 路径`）· 前序提交 `808e3855`（verilator pin v5.052）· `9985ad0b`（adr-governance 收尾）。
- **原始日志**：`/tmp/opencode/adr-audit/results/*.log`（临时目录，非仓内载体；本文件记录命令与输出摘要，可复现）。

---

## 1. 环境与前提（与 §9.4 的差异如实登记）

| 项 | 本核实测 | 说明 |
|---|---|---|
| `build/` 树 | **存在**（`build/CMakeCache.txt` 16:37 配置；19:33 增量重建 `libcpphdl.a` + 部分 `.o`） | §9.4 时「宿主无 `build/` 树」**已解除** ⇒ 依赖 ctest / 示例二进制的判据今日可复跑 |
| 构建配置 | `CMAKE_BUILD_TYPE=Release` · `BUILD_VERILATOR=OFF` · 宿主 verilator 注入（`CPPHDL_VERILATOR_DIR=<宿主前缀>/opt/verilator` · `CPPHDL_VERILATOR_WRAPPER=…/bin/verilator` · `CPPHDL_VERILATOR_BIN=…/bin/verilator_bin`）· `CMAKE_CXX_COMPILER=<宿主前缀>/opt/bin/g++-14` | 与 `docs/CHANGELOG.md` 的宿主预编译用法一致；`verilator_e2e` 用例**真跑**（标签时间非 0）而非 SKIP |
| Verilator 版本 | 宿主 `Verilator 5.052 2026-09-05 rev v5.052-61-g983a06a16` | ⚠️ 子模块 pin = `third_party/verilator ea338be9`（上游 **v5.052** tag）⇒ 宿主二进制在 tag 之后 **61 个提交**（`v5.052-61-g…`）⇒ 两者不是同一 commit（同为 5.052 线） |
| 文件系统 | 仓库所在挂载点 = **NFS**（aliyun NAS） | **NFS 慢**：A5 47 条 ctest 复跑 `551.14s` real（首跑 `119.79s`）；A6 13 条 `1258.89s`；单次 TU 编译 ~11s。判据结论不受影响，但时间数字不可当性能基准 |
| 系统负载 | `load average` ~7（4 核） | 与上一条叠加，同为 NFS 慢的观察面 |

---

## 2. 证据分类口径（两类不混用）

- **【仓内复跑】** = 本次（2026-12-28 · 本会话及紧邻的前序会话，同一 worktree）在**本仓 build/ 树**上实跑的命令 + 输出摘要。
- **【归档报告证据】** = 仅来自 15 份归档验收报告 / 主审账本的记录，**本次未重跑**（例如变异自证、归档报告里的 `--self-test` 记录等）。

> ⚠️ 本报告只覆盖「ctest / 示例 / 安装树 TU / 构建树依赖护栏 / commit-gate」这条已复跑面；
> 其余判据（含 94 条里的静态面判据）仍以主审账本 §7.3 的【新】/【档】记录为准，本报告**不推翻**其结论。

---

## 3. 13 组 ctest 判据（【仓内复跑】）

命令写法（`cd build && ctest --output-on-failure <filter>`）：

| 组 | ctest filter | 结果 | 用时 | 对应判据（主审账本 §7.3） |
|---|---|---|---:|---|
| A1 | `-R '^(test_interconnect_core\|test_interconnect_mem_mapped\|test_interconnect_stream_link\|test_interconnect_packet_channel\|test_interconnect_dual\|test_interconnect_wide)$'` | **6/6 passed** | 21.83s | 92-2 · 92-3（部分） |
| A2 | `-R 'compile_(fail\|ok)$' -L base` | **63/63 passed** | 187.44s | 92-3 · 93-2 · 94-2 · 100-6 · 102-6 |
| A3 | `-R '^test_interconnect'` | **45/45 passed** | 121.94s | 93-1 · 93-7 · 94-2 |
| A4 | `-R '^(test_interconnect_axi4_full\|test_interconnect_axi4_lite)$'` | **2/2 passed** | 1.40s | 94-4 |
| A5 | `-R 'interconnect'` | 首跑 **45/47** + 2 **Not Run** ⇒ 补建两个缺失二进制后**重跑 47/47 passed** | 119.79s → 551.14s | 95-2 · 95-4（+ 示例/组件混组） |
| A6 | `-R '^(test_ch_cpu\|test_ch_cpu_official_g[1-8]\|test_ch_cpu_positive_control_compile_ok\|test_ch_cpu_isa_missing_.*_compile_fail)$'` | **13/13 passed** | 1258.89s | 96-3 · 96-4 · 97-2 · 97-4 |
| A7 | `-R '^test_ch_cpu_mem_bridge'` | **5/5 passed** | 25.99s | 98-2 |
| A8 | `-R '^test_ch_cache'` | **10/10 passed** | 32.09s | 98-3 |
| A9 | `-R '^test_ch_riscv_soc_protocols$'` | **1/1 passed** | 16.71s | 99-3 |
| A10 | `-R '^test_ch_stream'` | **6/6 passed** | 12.34s | 100-3 · 100-4 · 100-6 |
| A11 | `-R '^test_interconnect_fabric$'` | **1/1 passed** | 22.73s | 101-6 |
| A12 | `-R '^test_noc_router$'` | **1/1 passed** | 22.39s | 102-3 · 102-5 · 102-7 |
| A13 | `-R '^test_noc_.*compile'` | **4/4 passed** | 10.57s | 102-6 |

### 3.1 A5 首跑 2 条 Not Run 的处置（如实）

- 首跑日志（`A5_095V2_examples_interconnect.log`）：`#31 test_full_interconnect` · `#198 test_axi_interconnect_4x4` = **Not Run**（可执行文件不存在；`test_full_interconnect` 尚未构建、`test_axi_interconnect_4x4` 二进制路径未建）⇒ 属**环境信号**（非判据信号）。
- 处置：补建两个 target（`build/examples/riscv-full-soc/test_full_interconnect` 18:51 · `build/tests/test_axi_interconnect_4x4` 18:51）后重跑 `-R 'interconnect'` ⇒ **47/47 passed**（`A5_rerun_47.log`，本会话于 19:39 复跑，551.14s）。
- 附注：`A5_095V2_examples_interconnect.log` 首跑是**保留**的（未覆盖）——同一 filter 的两份日志并存，首跑记录 2 Not Run 这一环境事实。

---

## 4. 双后端（`verilator_e2e`）4 组（【仓内复跑】）

| 组 | ctest 命令 | 结果 |
|---|---|---|
| B1 | `ctest -L verilator_e2e -R '^test_ch_stream_mux$'` | **1/1 passed**（1.06s） |
| B2 | `ctest -L verilator_e2e -R '^test_interconnect_fabric$'` | **1/1 passed**（23.09s） |
| B3 | `ctest -L verilator_e2e -R '^(test_interconnect_dual\|test_interconnect_wide)$'` | **2/2 passed**（11.71s） |
| B4 | `ctest -L verilator_e2e -R '^(test_ch_cpu_mem_bridge\|test_ch_cache)$'` | **2/2 passed**（25.37s） |

> 说明：B 组与 A 组的是同一批 target 的**双后端**口径（A 组为完整 suite 时间，B 组只看 `verilator_e2e` 标签）。`Label Time Summary: verilator_e2e` 非 0 ⇒ 双后端**真跑**（宿主 verilator 注入生效）。

---

## 5. 12 个 interconnect 示例逐条 checks（【仓内复跑】）

直接运行 `build/examples/interconnect/tb_ic_*`：

| 示例二进制 | 输出 |
|---|---|
| `tb_ic_ahb_lite_example` | `RESULT: checks=9 fails=0` |
| `tb_ic_apb_example` | `RESULT: checks=10 fails=0` |
| `tb_ic_avalon_mm_example` | `RESULT: checks=12 fails=0` |
| `tb_ic_axi4_full_example` | `RESULT: checks=25 fails=0` |
| `tb_ic_axi4_lite_example` | `RESULT: checks=17 fails=0` |
| `tb_ic_axi4_stream_example` | `RESULT: checks=6 fails=0` |
| `tb_ic_chi_example` | `RESULT: checks=10 fails=0` |
| `tb_ic_tilelink_c_example` | `RESULT: checks=9 fails=0` |
| `tb_ic_tilelink_uh_example` | `RESULT: checks=9 fails=0` |
| `tb_ic_tilelink_ul_example` | `RESULT: checks=12 fails=0` |
| `tb_ic_wishbone_classic_example` | `RESULT: checks=14 fails=0` |
| `tb_ic_wishbone_pipelined_example` | `RESULT: checks=15 fails=0` |

⇒ 12 个示例 · 合计 **148 checks · fails=0**（对应 95-2 / 95-4 的判据；复跑日志 `D_examples_recheck.log`）。

---

## 6. 构建树依赖护栏（C 组 · 【仓内复跑】）+ 安装树 TU（E 组）

### 6.1 C 组护栏（4 条 · 依赖 `build/`）

| 护栏 | 结果 |
|---|---|
| `scripts/verify_test_counts.sh` | rc=0 · `CTEST_TOTAL lib=391, riscv-mini=3, riscv-full=13`（= 407 与 `ctest -N` 一致）· `VERILATOR_E2E_TOTAL lib=98, riscv-mini=1, riscv-full=1`（= 100 一致） |
| `scripts/verify_rst_n_wiring.sh` | rc=0 · `rst_n wiring OK` |
| `scripts/verify_examples_interconnect_emit.sh` | rc=0 · 12 示例 `emit-rtl` 产物存在（`manifest.json` + `top.v`）· `✅ interconnect emit smoke: PASS` |
| `scripts/verify_examples_rtl_sim_coverage.sh` | rc=0 · 守恒 `49 == 24 ∪ 25` · 落选登记完备 · 列纯度 PASS |

### 6.2 安装树仓外消费 TU（ADR-100 V7 / ADR-102 V1 · 【仓内复跑】）

`9d288c71` 修完 17 文件 / 28 行跨目录裸名 include 后重新安装：

```bash
cmake --install build --prefix /tmp/opencode/adr-audit/prefix2        # install2.log 19:20
```

`prefix2/include/cpp-hdl` 与工作树 `include/` 逐文件一致（`diff -rq` 只差 `AGENTS.md` 不安装）。

**(a) ADR-100 V7 consumer TU**（仓内 fixture `tests/fixtures/ch_stream_ports/consumer_tu.cpp`）：

```bash
g++ -std=c++23 -O2 -I/tmp/opencode/adr-audit/prefix2/include/cpp-hdl \
  tests/fixtures/ch_stream_ports/consumer_tu.cpp \
  -L/tmp/opencode/adr-audit/prefix2/lib -lcpphdl -lLLVM-18 \
  -o /tmp/opencode/adr-audit/consumer_recheck
/tmp/opencode/adr-audit/consumer_recheck
```

- 编译 rc=0（11.3s；仅既有 `-Wformat-security` warning：`utils/logger.h:33/40`）
- 运行输出 `RESULT: PASS`（`E_consumer_build.log` / `E_consumer_run.log`）

**(b) ADR-102 V1 noc 发射 TU**（源 `/tmp/opencode/adr-audit/noc_consumer.cpp` —— ⚠️ 见 §8 治理项 #1：临时 TU，仓内无载体）：

```bash
g++ -std=c++23 -O2 -I/tmp/opencode/adr-audit/prefix2/include/cpp-hdl \
  /tmp/opencode/adr-audit/noc_consumer.cpp \
  -L/tmp/opencode/adr-audit/prefix2/lib -lcpphdl -lLLVM-18 \
  -o /tmp/opencode/adr-audit/noc_consumer_recheck
/tmp/opencode/adr-audit/noc_consumer_recheck
```

- TU 内容：`#include "noc.h"` + `ch::noc::NocRouter<PacketChannelPayload<Fields,void,2>, Mesh2DXY<2,2>>` + `toVerilogHierarchical` 发射
- 编译 rc=0；运行输出 `RESULT: PASS`（emit 成功；`E_noc_build.log` / `E_noc_run.log`）

### 6.3 header 自包含性

`bash scripts/verify_header_self_contained.sh` ⇒ rc=0 · `R1 275 个头中 261 个能单独编译（14 个分片头按设计豁免）` · `R2a/R2b/R2c` 全过 · PASS（`header_self_contained.log`）。

---

## 7. commit-gate 全量 verify_commands（【仓内复跑 · 本会话 · 2026-12-28 19:5x】）

| # | 命令 | rc | 输出摘要 |
|---|---|---:|---|
| 1 | `bash scripts/verify_docs_links.sh` | 0 | `✅ docs-links: PASS（L1 58 篇 · 链接 198 条 · 引用 209 处 · L2/L3 659 篇不扫）` |
| 2 | `bash scripts/verify_guard_reachability.sh` | 0 | `✅ verify_guard_reachability: PASS`（83 个被引用脚本 · 登记表双向 1:1） |
| 3 | `bash scripts/verify_openspec_delta.sh` | 0 | `no active OpenSpec change to check — this gate has ZERO signal`（⚠️ 无 active change ⇒ 零信号，非「已通过」） |
| 4 | `bash scripts/verify_openspec_purpose.sh` | 0 | `✅ openspec Purpose 护栏：占位符 0 个 ⟷ 登记表一致 · 登记债 27 条 · 69 个 spec 已扫` |
| 5 | `bash scripts/verify_improvement_index.sh` | 0 | 索引状态列与 frontmatter 逐行一致（6 行） |
| 6 | `bash scripts/verify_improvement_status_truth.sh` | 0 | `✅ improvement 状态真实性通过（122 份 · 已交付 62 · 终态 112）` |
| 7 | `bash scripts/verify_arch_ledger_residuals.sh` | 0 | `PASS 残留登记一致性（29 行）` |
| 8 | `bash scripts/verify_product_lines.sh` | 0 | `✅ verify_product_lines: PASS`（2 条产品线 · C1/C2/C3 全绿） |
| 9 | `bash scripts/verify_roadmap_fragments.sh` | 0 | `✅ verify_roadmap_fragments: PASS`（AUTO 块守恒） |
| 10 | `bash scripts/verify_test_counts.sh` | 0 | 计数锚点一致（同 §6.1） |

⇒ **10/10 rc=0**（`.rddf/commit-gate.json` 的 `verify_commands` 全量）。

---

## 8. 剩余 9 条未勾判据的后续路径复核

> 构成（主审账本 §7.4 / §9.2 终态）：11 篇顶格 checkbox 99 行 = 90 勾 / 9 未勾。
> 本节复核这 9 条在 **2026-12-28 19:5x** 的状态是否变化 ⇒ **未变化**（无新落地）。

### 8.1 分期延后 6 条（等承接方进入 builder P0）

| ADR | 判据 | 承接方 | 当前态（实测） |
|---|---|---|---|
| ADR-098 | V4 SoC mini/full | `ch-riscv-full-soc-2026-12` | improvement `状态: approved（待 builder P0）`；`.rddf/improvement-approved.md:12` 列名同；`.rddf/state/.planner-handoff.json` `awaiting_builder` 含之；`openspec/changes/ch-riscv-full-soc-2026-12/` **不存在**（未 P0） |
| ADR-098 | V5 多协议边界 | `ch-riscv-soc-multiprotocol-2026-12` | 同上（`improvement-approved.md:13` · `awaiting_builder` 含之 · `openspec/changes/…` 不存在） |
| ADR-099 | V4 cache 接缝 | `ch-riscv-full-soc-2026-12` | 同 098-V4 |
| ADR-099 | V5 协议表面与端到端归属 | `ch-riscv-soc-multiprotocol-2026-12` | 同 098-V5 |
| ADR-099 | V6 登记与护栏同步 | `ch-riscv-full-soc-2026-12`（`address-map-sites.tsv` 4 常量支 → `interconnect-address-map-sites-registration-2026-12` 已归档 · G10-1 已改勾 ✅；其余子项仍待 full 档） | 同 098-V4（`openspec/changes/…` 不存在）；`address-map-sites` 支已落地（G10-1 已 [x]） |
| ADR-099 | G4-3 各承接方 A9 落地时同批撤销限定 | `ch-riscv-full-soc-2026-12`（9 行）· `ch-riscv-soc-multiprotocol-2026-12`（1 行） | 两家承接方 **A9 未落地** ⇒ 撤销动作未发生（设计意图） |

**后续路径（复核结论）**：前置条件 = 对应 improvement 进入 builder P0（rdd-builder 的 canonical preconditions：`improvement` 存在 ✅ + `.rddf/state/.planner-handoff.json` 存在 ✅ ⇒ 可调用）。待其落地后按各 block 行尾所列「撤销触发条件」**逐行**撤销限定并改勾；本轮无动作。

### 8.2 未实施 3 条（需 planner + architect 裁决 —— 本报告不改判据）

| ADR | 判据 | 缺口（实测复核） | 需要的裁决 |
|---|---|---|---|
| ADR-094 | V11 弃用登记批的零改动面 | 「`include/axi4/**` · `include/cpu/**` · `openspec/specs/**` · `tests/**` diff 全为空」**按提交/区间不可机判**（弃用登记批与 `byte_lane` 中立化同处 `15e39da6`）⇒ 主审账本 P-1 | architect 出判据修订 **R-4（显式例外集）** + oracle→critic 双审（属实质变更 ⇒ dated addendum） |
| ADR-100 | V2 探针先行 | 探针结论只在归档 change `design.md §1`；探针源 `tests/fixtures/ch_stream_ports/ch_stream_ports_probe.h` **已不在仓内**（该目录仅剩 `consumer_tu.cpp`）⇒ 主审账本 P-2 | architect 裁决：补 dated 回写（结论 + 探针退役登记）或改判据措辞 |
| ADR-101 | V9 顺序门控 | `.rddf/roadmap/objectives/` 4 个文件（`objective-cache-stub-retired.md` · `objective-riscv-mini-convergence.md` · `objective-rv32i-e2e.md` · `objective-test-coverage-100pct.md`）中 `fabric` / `legacy` / `V6` **0 命中** | planner/architect 落门控载体或修订判据 |

---

## 9. 未覆盖面 / 残余（如实登记）

- **变异自证类证据未重跑**：归档报告里的 M1–M6 等变异记录仍属【归档报告证据】（本报告未重跑 mutation）。
- **94 条既有判据里非 ctest 面**（固定双端点 diff 等）——仍以主审账本 §7.3 / §9.4 为记录；其中的 4 条保护面 diff（`2fbc73e6..94effb0b` / `68de7fe8..612187b7` / `83380118..86faeed3` / `ddf2aea1..46be41dd`）本次**未**复跑（属台账记录）。
- **A5 首跑 2 条 Not Run** 已按环境信号处置（§3.1）；补建二进制后 47/47 通过。
- **宿主 verilator 与 pin 的 61 提交差**（§1）：`verilator_e2e` 的结论建立在宿主 `v5.052-61-g983a06a16` 上——与 pin `ea338be9` 非同一 commit；同为 5.052 线。需按 CI（子模块 pin 构建）口径复核时另跑一次。
- 未触碰 `.rddf/reviews/ch-riscv-soc-arch-conflict-options-2026-12-23.md`（既有会话遗留未跟踪文件）与 `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md`（历史台账不重写）。

---

## 10. 后续治理批（dated 追加 · 2026-12-28 晚）

> 本节追加于复跑报告落盘之后，不改 §1–§9 的历史记录。明细见 `.rddf/reviews/adr-092-102-governance-followup-2026-12-28.md`。

§8.2 列出的 3 条「未实施」判据与本报告 §6.2 的安装树载体缺口已按 4 条 `governance_tasks` 逐项落地：

| # | 判据 | 处置 |
|---|---|---|
| ADR-094 | V11 | **R-4 判据修订**（显式例外集 · 固定双端点 `15e39da6~1 → 15e39da6`）⇒ 改勾（AC-3 + AC-4 + AC-5 + AC-6） |
| ADR-100 | V2 | **dated 回写**（形态 A 不可行 ⇒ 形态 B；探针源退役登记）⇒ 改勾 |
| ADR-101 | V9 | **门控载体** = `.rddf/roadmap/objectives/objective-interconnect-sequence-gate.md` ⇒ 改勾 |
| ADR-100 V7 / ADR-102 V1 | 安装树条款 | 长期载体 = `tests/fixtures/noc_consumer/noc_consumer_tu.cpp` + `tests/fixtures/install_tree_consumer/CMakeLists.txt` + `scripts/verify_downstream_consumer.sh` **R7/R8**（仅单一 `-I` 编译+链接+运行 ⇒ `RESULT: PASS`；`--self-test` M3a/M3b 投毒必红） |

- 审稿：oracle（arch）**APPROVE** + critic（arch, plan, build）**APPROVE**（0 BLOCKER · 1 NIT）。
- 11 篇顶格 checkbox 终态：99 = 已勾 **93** / 未勾 **6**（全部为分期延后）· 未实施 **0**。
- **§9 的「未覆盖面」不变**：变异自证、4 条保护面固定双端点 diff 等仍未重跑（仍属归档报告证据）。
