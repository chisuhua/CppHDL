# ADR-035 v2.4 审稿记录（64-bit 端口上限只查顶层端口 · A-1/A-2）

- **审查对象**：`docs/adr/ADR-035-verilator-backend.md`（v2.4 补丁）·
  `docs/adr/ADR-105-ch-verif-stream-family-traffic-generator.md:127`（dated 措辞修订）·
  `docs/architecture/ch-verif-traffic-library-contract.md` §10.2（复位口径 bullet）
- **审查者**：oracle + critic（本会话 architect 角色）
- **日期**：2026-12-31
- **来源**：`ch-verif-stream-family-2026-12` critic 1 轮 `APPROVE_WITH_CONDITIONS` 的 SHOULD_FIX #1/#3
  + 待 architect 清单 `.rddf/checks/architect-decisions-pending-2026-12-31.md`（A-1 / A-2）

## oracle

### round 1 — REJECT（F-1..F-6）

1. **F-1（高）**：Verification 第 2 条缺 `-V`（ctest 吞 stdout ⇒ marker 恒拿不到）且 marker 阈值弱于 CI
   （EXPECT=2 + 零 WARN-skip）；第 3 条无命令载体/与第 1 条重复。
2. **F-2（高）**：A-1 漏写 consumer 清 `observed_`/`observed_count_`、未区分初始/空闲 vs 中段在途复位、
   `finalize()` 抛错被「预期行为」掩盖；契约 bullet 粗体破损（`不**由复位清`）。
3. **F-3（中）**：v2.4 自述「写进 ADR 正文 / 订正代码注释 §M1.7」失实；且 `§M1.7` 精确清单未区分
   错指（`:555,:892,tests:695`）与正确 cache-key 指向（`:127,:1154` 禁改）。
4. **F-4（中）**：「顶层端口/内部信号」口径未限定作用域；漏登 `data_map_` 观测盲区（>64 后代 `ch_out`
   不进 `port_access_` ⇒ Verilator 下 `get_port_value` 陈旧）；漏登 `build_port_access_table_from_specs` 仍照拒。
5. **F-5（中）**：`R10` 与 §5 原 R10（dlopen 符号冲突）撞号。
6. **F-6（中）**：ADR-105 已签批 Accepted 无 dated 修订注；usage_guide:140 旧口径未留痕。

### round 2（闭合复审）— APPROVE

逐条确认 F-1..F-6 闭合（核对了 `/tmp/opencode/v24_core.log`：`verilator=RAN` 计数 2、
100% passed 0 failed、WARN-skip 0 命中；`/tmp/opencode/v24_backend.log`：100% passed）。

判定: **APPROVE**

## critic

- 结论：**APPROVE** · `mergeable: yes` · `scope_exceeded: false`
- BLOCKERS：无（逐类核查：与既有 §1–§10/§5 R10/v2.2/v2.3 无正文矛盾；取舍+回滚+后果/代价齐备；决策表与代码逐条吻合；dated 补丁留痕符合 ADR-104:17 惯例）。
- SHOULD_FIX：无。
- NITS（记录，不阻断）：
  1. ADR-105:127 / 契约:348 括号枚举未显式写「已出队在途 `current_`」（规范性总述“清 BFM 在途状态”已覆盖）。
  2. ADR-105:127 “夹具 MUST `set_reset_source`” 与 :100「无 rst_n 夹具不调」表面可调和（实义 = 要触发 `notify_reset` 须登记复位源）。
  3. 审稿记录文件已在 commit 前落盘（消除悬空指针）。

## 实跑证据（V2.4 Verification）

- `ctest --test-dir build --output-on-failure --no-tests=error -R "^test_verilator_backend$"` → rc=0（181s，100% passed；含两形态 `WideSignalRejection`）。
- `ctest --test-dir build --output-on-failure --no-tests=error -V -L verilator_e2e -R "^test_ch_verif_stream_core$"` → rc=0；`DUAL_BACKEND: verilator=RAN` 计数 2（≥ ci EXPECT 2）；WARN-skip 0 命中。
