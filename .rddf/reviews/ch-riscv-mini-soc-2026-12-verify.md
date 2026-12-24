# ch-riscv-mini-soc-2026-12 — AC 验收报告

- 判据来源：`openspec/changes/ch-riscv-mini-soc-2026-12/proposal.md` 的 `## Acceptance` 段（A1–A8）；权威引用 ADR-099 D1/D2/D3/D5/D6/D7 + V1/V3/V4/V5/V6/V7、ADR-098 D6/D7（Amends ②③④⑤ 已由本 change 落段）。
- 基线：`dc7e580e`（本地 main HEAD）；verdict 锚点 = 分支 tip `408efb62`（`openspec/ch-riscv-mini-soc-2026-12`）。
- verdict cache：`.rddf/state/verifier/.ac-verdict-ch-riscv-mini-soc-2026-12.json`（schema v3 · `ac_fingerprint=45e9d7a5…` · `verification_state=passed`）；`rddf rdd-verify` 聚合 exit 0，loop state route=`archive-ready`。
- 已用轮次：1（无打回）。

## 逐条判定（每条 ≥1 条新鲜工具证据 · 本会话实跑）

| AC | 判定 | 置信 | 关键证据（本会话于 tip 408efb62 新鲜执行） |
|---|---|---|---|
| A1 | pass | 0.95 | `verify_ch_riscv_soc_structure.sh` 主 + `--self-test` PASS；`.non-product-lines` 两行；common 无 `src/` |
| A2 | pass | 0.90 | `ctest -R test_ch_riscv_soc_protocols` EXIT=0（base+`verilator_e2e` 28.67s 实跑）；两 wrapper SlavePorts/`MemMappedSlaveErrGate<32,1,32,4>`/IDW `static_assert`；6 对 `DUAL_BACKEND_TEST_PAIR`（本批 +3） |
| A3 | pass | 0.95 | 全量 TB 新鲜复跑 `RESULT: checks=89 fails=0`；12 官方镜像逐 tag 日志 + sb_sh/s1_mmio/neg_tohost3/a4_reset；`prog_*`/`obs_*` 根端口建图证据 |
| A4 | pass | 0.85 | TB ⑥ A4 段实跑（a4_reset 计入 89 checks）；设计头 `core.io().rst_n <<= rst_n` + `wrapper.io().rst_n <<= rst_n`（s2 共接）；文档与测试一致（不承诺 CPU-only 复位） |
| A5 | pass | 0.90 | 缓冲/旧名号 grep 零命中；Amends ② 组装顺序钉死 |
| A6 | **partial** | 0.80 | 实现 = `REGISTERED_SOC 2→3`（恰好一行 · 与 ADR-077 dated 段/tsv 逐字一致 · coverage/budget/test_counts 护栏全绿）。**AC 文本自相矛盾**（「恰好一行」vs「2→4」）⇒ 文本订正待用户裁决（见下） |
| A7 | pass | 0.90 | `verilator_e2e` 双后端实跑 PASS；锚点 PAIRS=423 / TOTAL=82 / lib E2E=95 / `EXAMPLES_TEST_SOURCES` ch-riscv-soc=1；SoC 端到端单后端 + CHECK4 SKIP 残余风险在 tsv 行显式登记 |
| A8 | pass | 0.90 | commit gate 10 命令绿 + 本会话 13 项护栏 PASS（含 ch_cpu_no_cpu_dep、examples_ch_cpu_emit、input_port registry、rst_n_wiring、assertion_quality、test_wiring 等，主 + self-test）；保护面（ADR-098 D6 清单目录 + ADR-092..097）对 `dc7e580e` **零 diff**；Amends ②③④⑤ + ADR-077 D4′ dated 落段 |

## 失败项与路由建议

- 无 `fail`。唯一 `partial`（AC-6）属 **proposal 文本笔误**，非实现缺口 ⇒ 路由 = planner/proposal 订正（用户裁决后改 AC 文本 `2→4` 为 `2→3`），**不需要**回 builder。

## 遗留清扫结果（commit 前复核）

- TODO/FIXME/XXX/HACK：新增代码零命中。
- `std::cerr` 5 处均为 TB 有意诊断（progress/timeout/FATAL · per-image tag 日志），非调试残留。
- 临时文件：`misplaced.sv` 已删；无 `.log/.tmp/nohup.out` 残留。
- `third_party/verilator` typechange **未纳入 commit**（符号链接构建便利）。
- 保护面零 diff 已核对（vs `dc7e580e`）。

## 待用户裁决（P3 archive 前）

1. **AC-6 文本笔误**：`REGISTERED_SOC 2→4` ⇒ 订正为 `2→3`（实现与登记面已按 3 落地）。
2. **受保护面 3 个既有缺陷**是否另立项：`operators_runtime.h` bit_select × `payload_codec.h` 宽 payload 重载歧义；`verilator_backend.cpp` 扁平遗留端口面暴露 >64-bit stage payload（⇒ CHECK4 SKIP 根因）；`codegen_verilog.cpp print_reg` >64-bit 非字面 init 回落 `1'b0`（WIDTHEXPAND · 已产物侧 sanitize 精确豁免 3 条）。
3. **CI timeout 30→120min** 与 runtime budget 行（3839/4800 · review_by 2027-01-24）复核确认。
4. 预存基线红 `verify_interconnect_protocol_isolation.sh`（`mem_mapped_core.h:58` 'valid'，base 同样红）另案登记确认。

## 预存观察（非本 change 引入）

- `origin/main` 落后本地 main HEAD `dc7e580e`；合入门若要求「分支已进默认分支」，需本地 main 快进合并 + push 确认。
