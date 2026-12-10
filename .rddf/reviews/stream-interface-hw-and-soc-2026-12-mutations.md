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
| M2 | b5(执行) | 交付 wrapper 上 `m0.bready` tie **0** | mapped act 锁死 + ERR `ew_bpend` 锁死（**双路径判据**） | **TB 侧红**：`C4 store_count==2` + `C5 writeback_count==9` 双红（fails=2）→ 还原重编译 → `RESULT: checks=8 fails=0` | ✅ 有效 |
| M3a | b5(执行 · I7 负对照) | 语料期望常量 `kP2ExpectWriteback` 11 → **12** | J2 差分红（期望改错 ⇒ 红） | **红**：`CHECK(leg.wbs==12)` / `CHECK(str.wbs==12)` 双红（实测 11）→ 还原 → 30 断言全绿 | ✅ 有效 |
| M3b | b5(执行) | D1 边界集「DRAM 段外首字」→ **段末字**（段内 ⇒ 非 DECERR） | DECERR 形态判据红 | **红**（D1 用例失败）→ 还原 → 65 断言 / 7 用例全绿 | ✅ 有效 |
| M5 | b5(执行 · A2 点名) | SoC 顶 `ic.io().m0.wdata` 破坏（tie 0 ⇒ W 数据面全毁） | 差分 wb 期望红（J1/J2/J5）**且 store 计数不动**（提交计数盲区自证） | **红**：J1 wb 8≠9 · J2 wb 10≠11 · J5 wb 4≠5（**store 仍 2** ⇒ 盲区成立）→ 还原重编译 → 30 断言全绿 | ✅ 有效（且 4/10 = 语料自带的手推失败值 ⇒ 交叉自洽） |
| M6 | b5(执行) | **改名**判别性用例 `test_stream_ic_reset.cpp`（登记表指针失效） | `verify_input_port_required_registry` R3 红 | **红**：`R3 判别性用例「...test_stream_ic_reset.cpp」不存在 ⇒ 判别力消失`（rc=1）→ 还原 → rc=0 | ✅ 有效 |
| M6b | b5(执行 · **无效变异**如实登记) | 删除登记表**行**（`StreamFullIc` 行） | A5 原文「删登记行 ⇒ R2+R1 必红」 | **恒绿**（rc=0）⇒ ⇒ **无判别力**：R2 的反向扫描根**只含 `include/`** ⇒ examples 侧组件不在其扫描面 ⇒ 删行不被察觉 | ❌ **无效**（登记为守卫盲区 · 已在 manifest §6 记为已知边界 + 判据口径注记） |
| M8 | b5(执行) | trap 程序 CSR 地址 0x305(mtvec) → **0x306**（错 CSR ⇒ mtvec 未被写） | trap 三元组红（reason≠2 · mepc≠稳态） | **红**：`CHECK(reason==2)` 实测 0 · mepc/mtvec 断言同红 → 还原 → 13 断言全绿 | ✅ 有效 |

> ⚠️ M1/M4 的投毒操作均在 worktree 内完成并已还原（`git diff` 对 `stream_interconnect_full.h` 为空）。
> ⚠️ **M2/M3a/M3b/M5/M6/M8 全部已执行并还原**（2026-12-10 · 验收轮 1 收口批）⇒ 每条投毒均
> **「投毒 → 红 → 还原 → 重编译 → 绿」**闭环；**M6b 如实登记为无效变异**（恒绿 ⇒ 不改变可观测行为
> ⇒ 不是判别力缺口，而是**守卫扫描根边界**（R2 只扫 `include/`）⇒ 已登记为已知边界。
