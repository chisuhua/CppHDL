# stream-interface-hw-and-soc-2026-12 · 变异登记表

> 纪律：每条判别性判据配变异（投毒必红 → 还原 → **全量重建** → 复绿）；无效变异如实登记。
> 本表随批推进；verifier 复核时以本表 + 对应判据文件为输入。

| M# | 批次 | 变异点 | 期望红点 | 实测 | 有效性 |
|---|---|---|---|---|---|
| M1 | b1 | `FullAdapter::master_in` 的 `arlen` 由转接改**恒 tie 0**（ADR-088 钉死的最高频陷阱） | `test_full_adapter_fields` F1/F2 `p_arlen==3` | **2 断言红**（23/25）→ 还原重编译 → 25 全绿 | ✅ 有效 |
| M4 | b1 | 删 `master_in` 中 `awid` 的 `if constexpr (requires)` 守卫 | `test_full_adapter_fields` 对 DLeg（无 `awid` 字段）**编译失败** | **编译红**（1 error）→ 还原 → 0 error | ✅ 有效 |
| M7 | b2 | P1 `compile_fail/stream_ic_n_lt_s.cpp` 断言条件改恒真（N==S 守卫绕过） | `verify_stream_ic_compile_guards.sh` 报「反例竟然编译成功」 | **红**（--self-test 检出 ✓）→ 还原复绿 | ✅ 有效 |
| M7b | b2 | P2 反例 token 抹为 `zzz-absent`（断言仍恒假） | 同脚本报「失败但无专属 token」（防任意编译错误假绿） | **红**（--self-test 检出 ✓）→ 还原复绿 | ✅ 有效 |
| M6 | b3(改定) | R3 判别力：删除/改名 `test_stream_ic_reset.cpp` | `verify_input_port_required_registry` R3 红 | **b5 收口批执行**（计划项） | 待登记 |
| M2 | b4(计划) | 交付 wrapper 上 `m0.bready` tie **0** | mapped act 锁死 + ERR `ew_bpend` 锁死（**双路径判据**） | 待执行 | 计划 |
| M3 | b4(计划) | manifest 期望值故意改错 / 边界地址段末字 vs 段外首字对调 | 差分红（I7 负对照）/ DECERR 形态判据红 | 待执行 | 计划 |
| M5 | b4(计划) | 删除共享语料「末 store 读回」的 W 拍（监视面） | 差分落点证据红（store_count 不动 ⇒ 证明提交计数盲区的判据有效性） | 待执行 | 计划 |

> ⚠️ M1/M4 的投毒操作均在 worktree 内完成并已还原（`git diff` 对 `stream_interconnect_full.h` 为空）。
> M2–M5 属 b4 交付面（差分/DECERR），执行后回填本表。
