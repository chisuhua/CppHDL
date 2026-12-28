# interconnect-address-map-sites-registration-2026-12 — AC 验收报告

- 判据来源：`openspec/changes/interconnect-address-map-sites-registration-2026-12/proposal.md` 的 `## Acceptance` 段（A1–A10）。
- 基线：`be5ea818`（主仓 main HEAD，分支起点）；实现提交：`e4815527`（+ 本报告提交）；verdict 锚点 = 分支 tip `openspec/interconnect-address-map-sites-registration-2026-12`（见 verdict cache `codebase_commit`）。
- 裁定真源：`.rddf/reviews/adr-099-address-map-r1-adjudication-2026-12-28.md` §5 取代段。
- verdict cache：`.rddf/state/verifier/.ac-verdict-interconnect-address-map-sites-registration-2026-12.json`（schema v3 · `ac_fingerprint=ef103e22…` · `verification_state=passed`）。
- 已用轮次：1（无打回）。

## 逐条判定（每条 ≥1 条新鲜工具证据 · 本会话实跑）

| AC | 判定 | 置信 | 关键证据（本会话于工作树/提交 `e4815527` 新鲜执行） |
|---|---|---|---|
| A1 | pass | 0.95 | `verify_address_map_single_truth.sh` PASS：**登记 251 行 · P2′ 命中 144 个 (文件, 表达式) 对**（改前 250 / 143，仅 +1 tohost）；`grep -n kToHostAddr .rddf/checks/address-map-sites.tsv` ⇒ 数据行 `derived ... ch_riscv_soc_core.h kToHostAddr 0x80010000 ch::ch_cpu::kToHostAddr`（第 3 列归一锚不带前缀）；`definition include/ch-cpu/riscv/rv32i_mem_map.h` 恰 **1** 条；按 tab 切分校验 derived/literal 行 `cells[3]` 全部匹配 `^0x[0-9a-f]+$`（0 例外，含两处既有行 hex 统一小写 · 数值零变化）；R2 三窗口 base 仅入头部台账（0 数据行） |
| A2 | pass | 0.95 | `test -f .rddf/reviews/adr-099-address-map-r1-adjudication-2026-12-28.md` 且 §5 取代段在位（R1-a + R2 两支）；`docs/adr/ADR-083` 含 G-8 dated 段（`grep -l G-8` 命中）；`docs/adr/ADR-099` 含 G-10 dated 段（`grep -l G-10` 命中）——均由第一份提交 `34f223ad` 落盘 |
| A3 | pass | 0.95 | `bash scripts/verify_address_map_single_truth.sh` ⇒ rc=0 PASS（`--self-test` 另见 A4）；既有 literal/derived 行未漂移（护栏全量 P1/P1-b/P3/R-a/R-b 全绿，行数 250→251 只增 tohost）；tohost 被 P1 命中（改 `kToHostAddr` 定义值临时探针 ⇒ `[P1]` + `[P1-b]` 双红，已还原复绿）；P1 语义如实登记（tsv 头部注释明写「不验任意站点算式 · `kToHostAddr + 0x1000` 不被抓红」）；无表内自比 |
| A4 | pass | 0.95 | `bash scripts/verify_address_map_single_truth.sh --self-test` PASS（**9 项投毒全红 + 基线/还原全绿**）：新增 M5 改 `kToHostAddr` 定义值（红 · 手工复核命中 `[P1]`+`[P1-b]`）、M6 删引用（红 · R-a②/R-b）、M7 换未登记符号（红 · R-a②）、M8 新符号未登记下游（红 · R-a①）；均在合成夹具、先确认探针可编译再认红；无「跳过取值校验即可登记」分支 |
| A5 | pass | 0.95 | `verify_address_map_single_truth.sh` rc=0；`verify_guard_reachability.sh` rc=0；`verify_agents_size.sh` rc=0；本稿未新增护栏 ⇒ `git diff --name-only be5ea818 e4815527 -- .github/workflows/ci.yml .rddf/checks/guard-reachability.md AGENTS.md` = **0** |
| A6 | pass | 0.95 | `git diff --name-only be5ea818 e4815527` = 7 文件，全部落在允许集并集内：`.rddf/checks/address-map-sites.tsv` · `scripts/lib/address_map_single_truth.py` · `scripts/verify_address_map_single_truth.sh` · `scripts/fixtures/address_map_single_truth/{table_values.cpp,synthetic/examples/soc/src/top.h,synthetic/.rddf/checks/address-map-sites.tsv}` · `examples/ch-riscv-soc-common/ch_riscv_soc_core.h`；禁止面 diff（`docs/adr` · `include/ch-cpu` · `include/ch-cache` · `include/ch-dev` · `ch_riscv_soc_win_map.h` · `src` · `tests`）= **0** |
| A7 | pass | 0.90 | 本稿 §Impact 的 `另案（backlog：…）` 条目均有非空 slug：`address-map-bare-literal-scan-2026-12` · `ch-riscv-window-library-table-2026-12`；`rddf doctor --category deferral-registration` Summary 实施前 = `0 CRITICAL · 4 WARNING · 1 INFO`，实施后 = **同值（不增）** |
| A8 | pass | 0.90 | tsv 头部台账：tohost 行期望值手推依据 = ADR-099 D5 的 tohost 判定（`ADR-099:144` 的 `0x8001_0000`）；R2 三窗口 base 条目逐条注明依据 = ADR-099 D1 三窗口表（`ADR-099:76/77/78`）且含 `0x8000_0000` / `0x1000_0000` / `0x4000_0000` + 守护来源（窗口几何/SoC 端到端判据） |
| A9 | pass | 0.90 | 排序依赖逐条：① G-8 / G-10 两处 dated 修订在第一份 `34f223ad` 已落（早于本 change P0 的 `b9a17dae`/P2）② 本稿对 `docs/adr/**` diff = 0（无写面冲突）③ 延后登记不增 doctor 计数（见 A7） |
| A10 | pass | 0.95 | `ch_riscv_soc_core.h` tohost 判定 = `obs_v & (obs_addr == ch_uint<kAW>(ch::ch_cpu::kToHostAddr))`（语义逐字同 ADR-099 D5：写且地址 == `0x8001_0000`）；该文件 `0x8001` 裸字面量 grep = **0 命中**；`kToHostAddr` 定义值未改（`include/ch-cpu/riscv/rv32i_mem_map.h:12 = 0x80010000u`，`git diff -- include/ch-cpu` = 0）；三个窗口 base 仅 R2 头部台账（双份真相仍在，如实记录） |

## 补充证据

- 编译面：`g++ -std=c++23 -fsyntax-only -Iinclude -Iinclude/core -Iinclude/ast -Iinclude/abstract -Iinclude/utils -Iexternal/inipp -Iexamples/ch-riscv-soc-common` 包含 `ch_riscv_soc_core.h` 的 TU ⇒ rc=0（`warnings only`；探针 / 护栏均为本机 g++ 实跑）。
- 护栏面：`verify_ch_riscv_soc_structure.sh` rc=0 · `verify_docs_links.sh` rc=0 · `verify_examples_rtl_sim_coverage.sh` rc=0 · `verify_address_map_single_truth.sh --self-test` rc=0。
- 宿主无 `build/` 目录 ⇒ 未跑 ctest / 示例二进制（属于环境限制，非本 change 判据）。

## 遗留清扫结果（commit 前复核）

- 新增/修改行 TODO/FIXME/XXX/HACK 命中 = 0（`git diff be5ea818 e4815527 | grep -nE '^\+.*(TODO|FIXME|XXX|HACK)'` ⇒ 空）。
- 无临时调试输出（`cout`/`cerr`/`printf` 新增 = 0；探针的 `CH_PRINT` 为既有机制的一部分）。
- 无被 skip 的测试 / 未替换的 mock / 临时 fallback。
- 合成夹具与探针改动仅服务 `--self-test`，不进产品构建。

## 备注

- A1 的「按 tab 切分校验 `cells[3]` 匹配 `^0x[0-9a-f]+$`」要求下来自既有 `literal` 行的两处大写 hex 期望值（`0x80106FFF` / `0x80107FFF`）已统一为小写（`0x80106fff` / `0x80107fff`），**数值零变化**，anchor 列保持与代码原文一致。
