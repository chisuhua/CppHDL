# 验收报告：`rv32i-full-fetch-bus-2026-11`（b1）

> **角色**：builder 的固定审查者 = verifier（角色内建，按「verifier 产出契约」本地验收）
> **轮次**：**1 / 3**
> **判据来源（按优先级）**：① 用户 2026-12-01 口令「继续推进 C-B2 归档和 C-B3 实施」；
> ② `proposal.md` 的 `## 验收标准`（AC-S4c1b-1..5 / 11(b1) / 12 / 13(b1) / 14）；
> ③ C1–C5 各批 commit 承诺的行为；④ `design.md` §7 的判据表。
> **未走 `rdd-verifier` skill 的原因**：分流条件 ②（P3 archive gate）要求
> `tasks_done == tasks_total`，本报告写作时 tasks 尚未全勾 ⇒ 按契约走**本地验收**。
> **BASELINE** = `d77c560db882fb5cc9c9b46687084390d856efea`（change 起点父提交 · `tasks.md §0`）。

---

## 1. 逐条判定

| AC | 判定 | 工具证据 |
|---|---|---|
| **AC-S4c1b-1** 共享件零 diff | ✅ PASS | `git diff d77c560 -- include/cpu/pipeline/stages/if_stage.h include/cpu/pipeline/rv32i_pipeline.h` **为空**；护栏 R3 逐字比 `git show $BASELINE:` 亦 PASS |
| **AC-S4c1b-2** `portset-eq` | ✅ PASS | `verify_full_fetch_isolation.sh` R1：产物 `module IfStage` 端口表 **15 项有序 `(direction,width)`** == **内嵌手推序列**；`--self-test` 投毒①（位宽 `[31:0]`→`[15:0]`）转红 |
| **AC-S4c1b-3** fork 差异白名单 | ✅ PASS | R2：full 顶层 vs 共享顶层的差异**全部落在白名单**（文件头前 60 行 / 类名构造名 / `[full-fetch]` ±3 行）；投毒②（`create_ports()` 加无标记逻辑）转红 |
| **AC-S4c1b-4** 取指真反压（三态） | ✅ PASS | `test_full_fetch_backpressure` **8 用例 / 32 断言**（A4-1 PC 冻结+valid 清零 · A4-2 `fetch_stall&hazard` 保 valid · A4-3 miss 首拍填充 · A4-4 稳态不覆盖 · A4-5 排空拍 valid=1 · A4-6 flush 与 accept 同拍不装载）；**M1 变异**（站点③ 合取退化）⇒ 2 用例红 |
| **AC-S4c1b-5** 逐拍 golden（手推） | ✅ PASS | `test_full_fetch_golden` **10 用例 / 98 断言**：A5-1 两次 miss 同为 7 拍 · A5-2 `ar_ready` 延迟 3 拍 · A5-3 `ar_addr` 序列 · A5-4 跨 line 不假命中（S6 回归）· A5-5 同 line 4 lane · A5-6 F/F+1 相位 · A5-7 无 phantom ready；**M2 变异**（判定读口退回 `sread`）⇒ 8/10 红 |
| **AC-S4c1b-11（b1）** 护栏可达 + 产品线登记 | ✅ PASS | `verify_guard_reachability` PASS（引用 **65** · 双向 1:1）· `product_line_scope.tsv` **15 行 = 13 sh + 2 py**（`gen_product_lines.py --check` 一致）· `verify_product_lines` PASS |
| **AC-S4c1b-12** capability 落库（顺序依赖） | ✅ PASS（待归档合并） | delta 三件齐：`rv32i-full-fetch-timing` **ADDED ×5**（新 capability）· `rv32i-i-l1-timing` **MODIFIED ×2 + ADDED ×1** · `cpu-cache-subsystem` **MODIFIED ×3**（含「`miss` 期间的地址稳定性」）；`openspec validate rv32i-full-fetch-bus-2026-11` ⇒ **valid**；`verify_openspec_delta.sh` R1–R4 绿 |
| **AC-S4c1b-13（b1）** 变异纪律 | ✅ PASS | M1 / M2 均**先确认编译 0 error**；还原后重建复绿；**M3 如实登记为「HEAD 上不可构造（C0 已删 `fill_done_r`）⇒ 由 M2 等价覆盖」**；**无无效变异** |
| **AC-S4c1b-14** X-1 口径订正闭合 | ✅ PASS | `grep` 「数据此刻可用 / `ready` 与 `data` 同拍」在 `i_cache_sync.h` 与 `include/cpu/AGENTS.md` 命中 **0**（C0 批落地） |

## 2. 回归与零影响（mini 线）

| 判据 | 结果 |
|---|---|
| 全量重建 | **0 error**；本 change 新增/改动的头与测试 **0 warning** |
| `ctest -LE perf`（279 项） | **279/279 全绿**（含 **84** 项 `verilator_e2e`，本次无 timeout） |
| `tb_rv32i_soc` | `RESULT: checks=24 fails=0` |
| `rv32i_rtl_sim_env.sh` | **PASS**（flat + hier 各 24/0） |
| `verify_rv32i_official_rtl.sh` | **PASS=10 FAIL=0**（flat 8 + hier 2） |
| `verify_full_fetch_isolation.sh` | **PASS**（R1/R2/R3） |
| 锚点 | `CTEST_TOTAL lib=287` · `VERILATOR_E2E_TOTAL lib=83` · `PARITY_TOTAL 70` · `PARITY_PAIRS 320` —— 全部与 analyzer 匹配 |

## 3. 实现口径偏差（**如实登记 · 交 architect 裁决是否订正 ADR**）

**ADR-079 D1① 与 D1② 字面互斥**：

- D1① 要求 full 线 fork **保留相同的 7 个 `ch_layer` 成员与同一批类型名**；
- D1② 要求「新增的取指组件 MUST **inline**」，给出的理由是「否则产物 = **9** 个 module」；
- 而 capability `rtl-hierarchical-output` 的 Scenario 要求交付产物 **含 `IfStage`** 且**恰 8 个 module**。

**实现选择**（按两条判据的**目标**而非字面）：取指用
`ch::ch_layer<FullIfStage>{"if_stage", "IfStage"}` —— 模块类型名**复用 `"IfStage"`**
（capability 明文「模块类型名不是契约」，ADR-077 D2）⇒ ⇒

- module 数 = 7 stage + top = **8** ✓（不保留共享 `IfStage` ⇒ 不会出现第 9 个，D1② 的**理由**得到满足）
- 产物**含 `IfStage`** ✓
- 7 个 `ch_layer` 与类型名逐字保留 ✓

⚠️ 与 D1② 的「inline」**字面**不同。**未改 ADR**（那是 architect 的职责）；
建议后续以 dated addendum 把 D1② 的措辞改为「MUST NOT 新增第 8 个 stage 层（module 数必须仍为 8）」。

## 4. 遗留清扫（本 change 范围内 6 类）

| 类别 | 结果 | 取证 |
|---|---|---|
| TODO / FIXME / 半截实现 | **无** | `git diff BASELINE..HEAD` 的 `+` 行里 `TODO|FIXME|XXX|HACK` 仅命中 `mktemp … XXXXXX` 模板 |
| 注释掉的代码 | **无** | 唯一命中是**复制过来的英文注释**（full 顶层头的 `create_ports` 段），非被注释的代码 |
| 临时调试日志 | **无** | 本 change 的测试文件里无 `printf`/`cout`（调试期探针已全部移除） |
| 被 skip 的测试 | **无** | `SKIP` / `.skip` = 0 行 |
| 未替换的 mock / stub | **无** | `mock|Mock|fake|Fake|stub|Stub` = 0 行 |
| 临时 fallback 分支 | **无** | — |

**范围外（只记录、不清理）**：
1. ADR-079 D1② 措辞与 capability Scenario 的冲突（见 §3）。
2. `test_rv32i_official_suite_g3` 的 TIMEOUT 已由 `f5e7723` 单独抬到 600（不属本 change）。
3. full 线**核装配**（`ICacheSync` + `TcmAxiSlave` + 两级顶层 + mux）属 **b2 = C-B3**，本 change 不含。

## 5. 结论

**PASS（轮次 1/3）** —— AC-S4c1b-1..5 / 11(b1) / 12 / 13(b1) / 14 **全部满足**；
无失败项需要路由回 build。§3 的实现口径偏差已登记，交 architect 决定是否补 ADR addendum。
