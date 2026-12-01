# 验收报告 · `axi-tcm-slave-b-response-hold-2026-11`

> **角色**：verifier（`role-switch.sh verifier --by user` · 2026-12-01）
> **判据来源（按优先级）**：
> ① 用户本次口令 =「批准 C-B1′，然后 builder 建 change 并实施（1 批）」⇒ 交付形态 = 1 批可站住
> ② `openspec/changes/axi-tcm-slave-b-response-hold-2026-11/proposal.md` 的 `## 验收标准`（**AC1–AC11**）
> ③ 本 change 自己声明的行为（commit `beb2465`）
> ④ **ADR-084 D3**（Accepted 2026-11-30 · 硬前置批）+ improvement `axi-tcm-slave-b-response-hold-2026-11` 的 AC1–AC11
> **结论**：✅ **PASS（AC1–AC11 全过）** ⇒ ⇒ 可归档
> **已用轮次**：**1 / 3**（`RDDF_VERIFIER_MAX_LOOPS=3`）

---

## 0. 分流判定（`rdd-verifier` skill 是否适用）

```
$ rddf rdd-verify --dry-run
No eligible changes to verify (empty queue).
   ↳ no change has all tasks checked (2 change(s) incomplete:
      axi-tcm-slave-b-response-hold-2026-11, rv32i-full-fetch-bus-2026-11)
```

⇒ **skill 的 canonical 前置不成立**（discovery 判「`tasks.md` 的 checkbox **全勾**」，而本 change 的
`tasks.md` §8 含 **「验收」「归档」** 两个**后置** checkbox ⇒ **恒不可能全勾**）⇒ ⇒ 走
**本地验收**（`verifier` 产出契约 1–5 步）。⇒ **未调用 skill**、**未写** `.rddf/state/verifier/*`
（那是 skill 的 owns 面）。

⚠️ **本地验收的额外门（`iteration.json` 的 `tasks_done == tasks_total > 0`）不可评估**：
本 change 在 `.rddf/state/iteration.json` 中**无条目**（该文件由 `rddf archive-sync` 在归档时写入）⇒ ⇒
**替代证据**：`tasks.md` 的实施类任务 **T1–T8 全部完成**（25 个 `[x]`）⇒ ⇒ 「任务没做完不判通过」的意图已满足。

---

## 1. 判据逐条判定

| AC | 判定 | 工具证据 |
|---|---|---|
| **AC1**（保持本体）| ✅ | 新用例：`bready` 连续为 0 的 **K=2 拍**内**每拍**断言 `bvalid == 1`（`test_tcm_axi_slave.cpp:236-239`，两后端各 2 次 ⇒ 8 次 PASSED）；实测 `./build/tests/test_tcm_axi_slave` ⇒ **44 断言 / 4 用例全过**。实现侧：`io().bvalid <<= b_valid`（`include/axi4/tcm_axi_slave.h`）+ `b_valid` 寄存器（置 1 优先于清 0） |
| **AC2**（撤销时机 + 恰好一个 B）| ✅ | 用例断言「`bready` 拉高那拍 `bvalid==1` ⇒ **下一拍** `bvalid==0`」+「B 握手计数 == 1」（`:245-247`）+ 第二笔写后计数 == 2（`:272-274`）⇒ 8 次 PASSED |
| **AC3**（单 outstanding 跨 B + `bid` 稳定）| ✅ | 用例在保持期断言 `aw_ready == 0`、`b_id == 0`、`b_resp == 0`（`:237-239`）；实现侧 `io().aw_ready <<= !r_active & !w_active & !b_valid;` |
| **AC4**（`bresp` 稳定 + 禁 early-BVALID）| ✅ | 测试 DUT wrapper 补 `b_id` / `b_resp` 探针端口（**仅测试文件**）；保持期断言 `b_resp == 0`（OKAY）恒定（`:239`）。「禁 early-BVALID」由实现的**置位条件**保证（`b_set = w_active & w_fire & w_last` ⇒ 必须 W 被接受）|
| **AC5**（DMA 形态兼容）| ✅ | 用例构造「`bready` 在 `w_last` 后**一拍**才拉高」（`:250-270`）⇒ 握手成功、`bvalid` 下一拍撤销；修复前该形态**死锁**（M-a/M-b 变异即证） |
| **AC6**（spec 门）| ✅ | `bash scripts/verify_openspec_delta.sh` ⇒ **OpenSpec delta 自检通过（4 条全绿）**；`openspec validate axi-tcm-slave-b-response-hold-2026-11` ⇒ **Change is valid**；`openspec validate --specs` ⇒ **56 passed, 0 failed**。⚠️ **1 条非阻断 WARNING**（本批 ADDED 的 Requirement 正文 >500 字符，CLI 建议把举例挪进 Scenario）—— 与主 spec 同 capability 既有 **6 条**同型 WARNING 一致（见 §4 登记）|
| **AC7**（锚点）| ✅ | `verify_test_counts.sh` ⇒ `CTEST_TOTAL (lib=284, riscv-mini=2, riscv-full=1 = 287) matches ctest -N (287) ✓` · `VERILATOR_E2E_TOTAL (lib=81, riscv-mini=1, riscv-full=0 = 82) matches ✓`；`verify_dual_backend_parity.sh` ⇒ `DUAL_BACKEND_PARITY_TOTAL (68) ✓` + `DUAL_BACKEND_PARITY_PAIRS (310) ✓` |
| **AC8**（mini 线 / 产物级回归）| ✅ | ① `ctest -R test_rv32i_soc_dual_parity` ⇒ **Passed 392.50 s**（`store_cycles == 5u` 金丝雀**未漂移** ⇒ AC11② 的风险未发生）② `build/examples/riscv-mini/tb_rv32i_soc` ⇒ `RESULT: checks=24 fails=0`（exit 0）③ `bash scripts/rv32i_rtl_sim_env.sh` ⇒ **✅ PASS**（exit 0）④ `scripts/verify_rv32i_official_rtl.sh` ⇒ **PASS=10 FAIL=0**（exit 0）|
| **AC9**（判别力自证）| ✅ | **verifier 独立复现**（非转述 builder 结论）：M-a（恢复组合 `bvalid`）⇒ 编译 0 error + **2 用例 failed（18/20 断言）**；M-b（去掉 `!b_valid` 门控）⇒ 编译 0 error + **2 用例 failed（20/22 断言）**；**两条变异同时让新护栏转红**（R1 / R3）⇒ ⇒ 判据非恒绿。还原 ⇒ **全量重建 exit 0 · 0 error** ⇒ 护栏 PASS ⇒ **44 断言全绿** |
| **AC10**（护栏）| ✅ | `bash scripts/verify_tcm_axi_slave_bvalid.sh` ⇒ **PASS**（R1 保持驱动 / R2 寄存器本体 / R3 aw_ready 门控）；`--self-test` ⇒ **三份投毒各自转红 + 基线绿**（PASS）；`verify_guard_reachability.sh` ⇒ **PASS**（**63** 个被引用脚本 · 登记表双向 1:1 · 排除类型逐字派生一致）；`ci.yml` 两个 step **无 `if:` 条件** ⇒ 恒执行 |
| **AC11**（诚实边界）| ✅ | ① `rst_n` 缺失已登记：`design.md §4` + `proposal.md` AC11① ⇒ **C-B3 的前置缺口**（保持态只能由框架 `default_reset` 清除）；② `store_cycles` **未漂移** ⇒ 无需停批；`proposal.md` 的「不重基线」禁令在实施中**未被触碰**（`git show beb2465 -- examples/riscv-mini/tests/` 为空）|

### 附：ADR-084 **D3** 的三项要求逐条

| D3 要求 | 判定 | 证据 |
|---|---|---|
| 修 `bvalid` 保持到 `bready` | ✅ | `b_valid` 寄存器 + `io().bvalid <<= b_valid`（AC1/AC2）|
| 补 `axi-slave-conformance` 的 full-slave Requirement | ✅（**归属修正**）| 实测主 spec 的 `axi4-full-slave-burst:59` **已含**「`bvalid` MUST 保持到 `bready`」+ Scenario「BVALID 保持到 BREADY」⇒ ⇒ delta 改为 **ADDED 一条适用对象扩展**（把 `TcmAxiSlave` 纳入该契约），**不是**新契约 ⇒ 与 improvement 原本预判的「进 `axi-slave-conformance`」**不同**（后者与该 capability 的 Purpose 限定 Lite 冲突）—— 已如实登记 |
| 让 `tests/test_tcm_axi_slave.cpp` 在「`bready` 延迟 1–2 拍」下设防 | ✅ | 新用例即该形态（AC5），**修复前必红**（M-a/M-b 实测）|

---

## 2. 编译 / 测试 / 边界（`verifier` 产出契约 1–5 步）

| 步 | 结果 | 证据 |
|---|---|---|
| ① 编译 / 静态检查 | ✅ | `cmake --build build -j$(nproc)` ⇒ **exit 0** · `error:` 计数 **0**（verifier 在变异还原后**全量重建**）|
| ② 单元测试 | ✅ | `ctest -LE perf --output-on-failure` ⇒ **exit 0** ⇒ **276/276 全过**（**2430.68 s**；含 `verilator_e2e` **82** 项）|
| ③ 集成 / E2E（**真跑**）| ✅ | `tb_rv32i_soc` = `checks=24 fails=0` · `rv32i_rtl_sim_env.sh` = PASS · `verify_rv32i_official_rtl.sh` = PASS=10 · `ctest -R 'tcm\|axi4\|dcache\|axi_lite\|axi_dma'` = **13/13**（builder 侧实测，verifier 侧全量 ctest 覆盖同集）|
| ④ 边界与错误路径 | ✅ | fail-closed 面：护栏 `--self-test` 三投毒全红；行为面：M-a/M-b 两条变异各自转红；**DMA 形态**（`bready` 晚一拍）被显式覆盖 |
| ⑤ 遗留清扫复核 | ✅ | 本 change 范围 `grep -rnE 'TODO\|FIXME\|XXX\|HACK'` ⇒ 无命中；**无**被 skip 的测试、**无**未替换的 mock、**无**临时 fallback；`git status --porcelain` ⇒ **干净**（无游离文件）|

### 顺带核的护栏（全绿）

`verify_tcm_axi_slave_bvalid`（+ `--self-test`）· `verify_guard_reachability` · `verify_public_api_visibility` ·
`verify_docs_links` · `verify_test_counts` · `verify_dual_backend_parity` · `verify_openspec_delta` ·
`verify_agents_size` —— **全部 PASS**。

---

## 3. 结论与路由

- **判定**：✅ **PASS** —— **AC1–AC11 全过**；无失败项 ⇒ **无** `implementation_gap` / **无** `proposal_drift`。
- **归档放行**：可执行 `openspec archive axi-tcm-slave-b-response-hold-2026-11`
  （⚠️ **归档目录名会带当天日期 `2026-12-01`** —— 本 change 在 12-01 归档，而 ADR-084 的指针用
  「`<归档日>-<change 名>`」**命名规则**而非预测日期 ⇒ ⇒ 指针仍成立，无需改 ADR）。
- **归档后（planner）**：improvement → 终态 + 索引同步 + `improvement-approved.md` 迁「已实施」段；
  roadmap 的 **C-B1′** → 已归档，并登记 **C-B3 的前置缺口**（`TcmAxiSlave` 无 `rst_n`）。
- **已用轮次**：**1 / 3**。

---

## 4. 如实登记（**不判 fail**，但必须随交付带走）

1. ⚠️ **非阻断 WARNING**：本批 ADDED 的 Requirement 正文 **>500 字符**（CLI 建议把举例挪进 Scenario）
   ⇒ 与主 spec 同 capability 既有 **6 条**同型 WARNING 一致；**未**在本批改写（属文案形态，非判据）。
2. ⚠️ **`DUAL_BACKEND_PARITY_PAIRS` 307 → 310** 中有 **+2 是既有漂移**：verifier 在**本批之前**的 HEAD 上
   实测 analyzer 已报 **309** 而锚点是 **307** ⇒ 那 2 条**不是本批引入**（来源未查）⇒ 本批只 +1。
3. ⚠️ **TIMEOUT 600 → 900**（`examples/riscv-mini/CMakeLists.txt` 的 `test_rv32i_soc_dual_parity`）：
   实测暖缓存 **388 s**（改前 344 s —— 每笔写多 1 拍的代价）+ 冷缓存编译 **~108 s** ⇒ **496 s** 已逼平 600
   ⇒ 抬到 900（**只改时限、判据不变**；同目录 hier 测试本就是 900）。
4. ⚠️ **`TcmAxiSlave` 无 `rst_n`** ⇒ 保持态只能由框架 `default_reset` 清除 ⇒ 与 ADR-084 §2.2
   「与下游 slave 同窗口复位」对不上 ⇒ **C-B3 的前置缺口**（改它 = 公开端口面变更 ⇒ 触发
   `public-api-surface.md` 登记 + `verify_rst_n_wiring.sh` 的 `COMPONENTS_W_RST_N` + 全部实例化点核对）。
5. ⚠️ **仓库里有另一会话的 `stash@{0}`**（Verilator `std::expected` 重构，自述「broke build」）——
   **verifier 未触碰**，仅登记。
6. ℹ️ **spec 归属与 improvement 的预判不同**：improvement 写「进 `axi-slave-conformance`」，
   实测该 capability 的 Purpose 明文限定 Lite ⇒ 实施改为 **进 `axi4-full-slave-burst` 的 ADDED**
   （适用对象扩展）⇒ **不是** `proposal_drift`（需求未变，只是承载位置更正确）。
