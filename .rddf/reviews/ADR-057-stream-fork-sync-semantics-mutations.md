# ADR-057 · 变异登记（dated · 2026-12-17 补录）

> 对象：`docs/adr/ADR-057-stream-fork-sync-semantics.md` §5 Verification 第 8 项
> （「变异：把 AND 改成 OR / 改回「输入侧驱动」⇒ 判据 MUST 转红」）。
> 补录原因：该项在 2026-12-17 审查回填时因「AND→OR 变异无仓内留痕」保持不勾。
> 本轮补做该变异并留痕（「投毒 → 红 → 还原 → 重编译 → 绿」闭环）。

## 变异点与判别性

- 变异源：`include/chlib/stream.h` 同步 fork 分支的 `all_ready` 归约
  `all_ready = all_ready & result.output_streams[i].ready;` → `|`（AND → OR）。
- 判别判据：`tests/test_stream_demux_fork_dual.cpp` 的 `ForkSyncDut` pair
  （`DUAL_BACKEND_TEST_PAIR`，interpreter + verilator 两后端各一 test case）。
  其 ②「r0=0 ⇒ in_ready 必须 == 0」在 OR 语义下会得到 1 ⇒ 必红。
- 编译确认：投毒后 `cmake --build build --target test_stream_demux_fork_dual -j4`
  `compile_rc=0`（编译成功 ⇒ 不是「编译失败导致跑旧二进制」的假红）。

## 实测

| 步骤 | 命令 | 结果 |
|---|---|---|
| 基线 | `./build/tests/test_stream_demux_fork_dual "[fork]"` | `All tests passed (18 assertions in 2 test cases)`（rc=0） |
| 投毒（AND→OR）+ 编译 | `cmake --build build --target test_stream_demux_fork_dual -j4` | `compile_rc=0` |
| 投毒后运行 | `./build/tests/test_stream_demux_fork_dual "[fork]"` | **rc=2** · `tests/test_stream_demux_fork_dual.cpp:209: FAILED: REQUIRE( rd(io.in_ready) == 0u )` ×2（两后端各一次）· `assertions: 8 \| 6 passed \| 2 failed` |
| 还原 + 重编译 | `cmake --build build --target test_stream_demux_fork_dual -j4` | `compile_rc=0` |
| 还原后运行 | `./build/tests/test_stream_demux_fork_dual "[fork]"` | `All tests passed (18 assertions in 2 test cases)`（rc=0）· `git diff --stat` 为空 |

## 「改回输入侧驱动」一面

由 `scripts/verify_stream_ready_ownership.sh --self-test` 的 R8/R13 投毒覆盖
（其中 `demux-fork-master-ready-operator-assign` / `demux-fork-drop-drive` 为本项专属投毒；
自检 16/16 投毒均「行为判据转红 + 对应静态判据转红」）。该自检结果已在 ADR-057 §5
回填注记中记录；本轮重跑确认见下方「本轮复核」。

## 本轮复核（2026-12-17）

- `bash scripts/verify_stream_ready_ownership.sh --self-test`：
  `✅ 自检：16 种投毒全部被抓住，且还原后复绿` · `✅ verify_stream_ready_ownership: PASS`
  （含 `demux-fork-master-ready-operator-assign` / `demux-fork-drop-drive` 两种 fork 专属投毒；
  每种均「行为用例转红 + 静态判据转红 + 还原后复绿」）。
- 结论：第 8 项两面判据均有仓内留痕 ⇒ 可勾选。
