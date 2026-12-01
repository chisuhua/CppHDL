# tasks · `rv32i-full-fetch-bus-2026-11`（b1）

> **顺序**：C0（ε · I-L1 按形态 ε 改造 + 既有用例反转）→ C1（fork + 双变体，**含其锚点**）
> → C2（AC-4 单测，**含 `CTEST_TOTAL`**）→ C3（AC-5 golden）→ C4（护栏 + 三处登记）→ C5（变异）→ C6（收口）。
> **判据源**：`design.md`（契约）· `proposal.md`（AC 列表）。**改动面清单**见 `design.md` §2/§3/§4.3/§8。

## 0. 基线（**承重 · 判据跟着命令走**）

```
BASELINE = d77c560db882fb5cc9c9b46687084390d856efea     # change 起点的父（= 首个 change 提交 1531181^）
```

- **优先序**：本 change 声明的 `BASELINE` **优先于**验证方缺省的 `origin/main`。
  理由：归档门要求「实现分支已合入默认分支」⇒ 归档时 `origin/main ≡ HEAD` ⇒ 以它当基线，
  「共享件 `git diff` 为空」**必然空真**（出生即绿）⇒ ⇒ 判据在该时点没有内容。
- **AC-1 / AC-3 的取法**（`design.md` §8 判据 2/3）：
  ```
  git merge-base --is-ancestor "$BASELINE" HEAD            # 前置：基线是祖先
  git diff --exit-code "$BASELINE" -- include/cpu/pipeline/stages/if_stage.h \
                                       include/cpu/pipeline/rv32i_pipeline.h
  ```
  ⇒ 输出 MUST 为空（共享件零 diff）；fork 的白名单 hunk 用
  `git diff "$BASELINE" -- include/cpu/pipeline/<full pipeline 变体> ` 与共享件同名文件比对。
- ⚠️ **不得**把基线改成 `origin/main`，也不得「随 HEAD 漂移」。
- ⚠️ `BASELINE` **不**取 ε 提交：ε 只作**故障归因锚**（fork 首跑红时 `git checkout <ε> && 全量重建 && ctest`
  一条命令判定「红不在 ε」）；取 ε 会缩窗，让 ε 自身与 3 个立项提交逃出 diff。

## 1. 提交计划（每批必须是**可在该提交上站住的绿**）

| 批 | 内容 | **同批必带**（否则该提交 CI 红） |
|---|---|---|
| **C0** | ε 实现（`i_cache_sync.h`）+ `test_cache_smoke.cpp` 两处断言语义反转 + `include/cpu/AGENTS.md`（口径行 + 自述计数）+ `ADR-078 §7.3`（+ `:274` 指针 + §7.2 引用） | 自述计数（C5 判据）· 无新 target ⇒ `CTEST_TOTAL` 不变 |
| **C1** | fork：`include/cpu/pipeline/stages/<full 取指变体>.h` + `include/cpu/pipeline/<full pipeline 变体>.h` | **头必须有消费者**（ZERO-DEBT「no orphan」）⇒ 同批带最小 smoke/组件测试 |
| **C2** | AC-4 单测（`tests/test_full_fetch_*.cpp`） | `CTEST_TOTAL`（lib +N）· 若打 `verilator_e2e` 标签 ⇒ `VERILATOR_E2E_TOTAL` · 若用 dual macro ⇒ `DUAL_BACKEND_PARITY_*` |
| **C3** | AC-5 golden（同上文件或独立） | 同上（按是否新增 target/标签） |
| **C4** | `scripts/verify_full_fetch_isolation.sh` + 登记 | `guard-reachability.md` + `.github/workflows/ci.yml`（双向 1:1）· `scripts/product_line_scope.tsv`（14 → 15）|
| **C5** | 变异结论（**不改代码**：只在提交基线上做变异、还原、重建、重跑，结论落 `design.md`/AC 证据） | — |
| **C6** | 锚点终检 + 收口（P2.5 评审 → verifier → archive） | 全部锚点 |

⚠️ **禁止**「先红后补锚点」（把测试与锚点拆成两个提交）—— 中间态 CI 红。
⚠️ **禁止**在**未提交**的树上做变异（「还原源码 ≠ 复原」；误 checkout 会丢 ε 的唯一副本）。

## 2. T0 —— ε（C0 批）

- [x] T0.1 判定读口：`tag`/`valid` → `aread`；`line` 保持 `sread`
- [x] T0.2 控制信号锁存：`hit_r` / `hit_way1_r` / `lane_sel_r`（**不**寄存 32-bit word）
- [x] T0.3 AR 载荷在 `ar_valid` **断言拍**锁存（`fill_index`/`fill_tag`/`fill_lane`/`fill_way1`/`ar_addr_r` + `ar_active`）
- [x] T0.4 删 `fill_done_r`；`ar_valid = ar_issue \| ar_active`；`ready = (fill_complete & match) \| (!fill_active & hit)`；`miss = req & !ready`
- [x] T0.5 F 拍屏蔽 `hit`（`hit_r->next = hit & !fill_complete` ⇒ 同时让 `data(F+1)` 取 `miss_data_r`）
- [x] T0.6 既有用例反转（`test_cache_smoke.cpp`：在途 AR 地址 MUST 稳定）+ 注释历史化
- [x] T0.7 口径载体（`i_cache_sync.h` 头注释 · `include/cpu/AGENTS.md` KEY FILES 行 + 自述计数 7775）
- [x] T0.8 `ADR-078 §7.3`（dated 订正 · 决策条目不动）+ `:274` 指针补「并由 §7.3 取代」
- [x] T0.9 全量 `ctest -L base` 绿（**250/250** · 含 `verilator_e2e` 81 项）+ `verify_no_duplicate_rv32i_headers` 绿
- [x] T0.10 提交 C0（`91daeac` · 6 个显式路径）· 另 `4f0fe9e` = P0 实测结论（`design.md §13`）

## 3. T1 —— fork（C1 批）

- [x] T1.1 `P0-1（D-6）` 结论落 `design.md §13`：模板参数化必须改共享件 ⇒ 与 AC-1 互斥 ⇒ **只能复制**（`4f0fe9e`）
- [x] T1.2 取指变体：`include/cpu/pipeline/stages/full_if_stage.h` 的 `FullIfStage`
      （类名 ≠ `IfStage` · 端口面 9 入 / 4 出**逐字相同**）；8 处 `// [full-fetch]` 锚点
- [x] T1.3 pipeline 变体：`include/cpu/pipeline/rv32i_full_pipeline.h` 的 `Rv32iFullPipeline`
      ⇒ 7 个 `ch_layer` 成员与类型名**逐字保留**，仅取指换 `ch_layer<FullIfStage>{"if_stage","IfStage"}`
      ⚠️ **实现口径偏差（详见 design.md §13 的 C1 记账）**：ADR-079 D1② 的「inline」字面与
      capability `rtl-hierarchical-output` 的「产物 MUST **含 `IfStage`** 且 8 个 module」互斥
      ⇒ 按**目标**解实现（模块名复用 `"IfStage"` ⇒ 8 module ✓；不保留共享 `IfStage` ⇒ 无第 9 个）
- [x] T1.4 五个站点全部落地（①`if_id_update_en`+`fetch_stall` ②清零**不变** ③完整合取 ④**条件式** kill
      `(fetch_stall & !hazard_stall)` ⑤`pc_update_en`+`fetch_stall`（redirect 仍压过））
- [x] T1.5 `skid_drain_en` **独立表达**（只排除 hazard stall + flush 域，**不含** `fetch_stall`）；
      排空拍 `valid` 由**外层** `skid_drain_en → true` 直接置 1（不再走 `instr_ready`）
- [x] T1.6 `ready_d1` / `stall_d1` 两个 1 拍延迟寄存器住 `FullIfStage` 内 + `advance_d1 = ready_d1 & !stall_d1`
      ⇒ **零新增端口**
- [x] T1.7 全量重建 **0 error**（新头 0 warning）；`git diff d77c560 -- stages/if_stage.h rv32i_pipeline.h`
      **为空**（AC-1 ✓）；新 target `test_full_fetch_smoke` **5 用例 / 13 断言**手推期望全绿；
      `ctest -R 'rv32i|pipeline|full_fetch'` ⇒ **34/34**（含 dual 的 `test_rv32i_pipeline_behavior`）；
      `CTEST_TOTAL` lib 284 → **285**；`verify_no_duplicate_rv32i_headers` / `verify_test_counts` /
      `verify_header_self_contained` 全 PASS

## 4. T2/T3 —— AC-4 单测 · AC-5 golden

- [x] T2.1 A4-1..A4-6 全部落地（`tests/test_full_fetch_backpressure.cpp` · **4 个 dual pair / 8 用例 / 32 断言**）：
      A4-1 PC 冻结 + valid 清零 · A4-2 `fetch_stall&hazard` 保 valid · A4-3 miss 首拍填充 ·
      A4-4 稳态不重复覆盖 · A4-5 排空拍 valid=1 · A4-6 flush 与 accept 同拍不装载
      ⇒ ⇒ **判据抓出实现缺陷 1 处**（已修）：排空时 `if_id_pc/instr` 的装载使能仍是
      `if_id_update_en`（含 `!fetch_stall`）⇒ `valid` 被置 1 而数据不装 ⇒ **有效位与数据错配**
      ⇒ 改为 `if_id_load_en = if_id_update_en | skid_drain_en`
- [x] T2.2 每条用例的头注释写明「期望值由哪张拍表推出」（design.md §4.2/§4.4/§5.2）；
      激励 = TB 直驱输入端口（与既有 `test_rv32i_pipeline_behavior` 的 IfStage 用例同型）。
      ⚠️ §7.1 的「MUST 用 `ch_reg` 驱动 `addr`」约束的是 **AC-5 的 I-L1 级**（0 拍/1 拍
      读口不可判别 ⇒ 直驱恒绿）；AC-4 的判据全是**寄存器状态**（pc/valid/instruction）
      ⇒ 直驱不构成恒绿 ⇒ 判别力自证 = 本批**抓到排空装载缺陷** + 两处手推错误。AC-5 按 §7.1 执行。
- [x] T3.1 A5-1..A5-7 全部落地（`tests/test_full_fetch_golden.cpp` · **5 个 dual pair / 10 用例 / 98 断言**）：
      A5-1 两次不同 line 的 miss **同为 7 拍**（`fill_done_r` 已删）· A5-2 `ar_ready` 延迟 3 拍保持
      · A5-3 三次 line 的 `ar_addr` 序列 · A5-4 冷 miss 不假命中（S6 回归）· A5-5 同 line 4 lane
      · A5-6 F/F+1 相位（`data` = `ready` + 1）· A5-7 换 line 后无 phantom `ready`
      ⚠️ 调试期如实登记三处**测试自身**的错误（非实现缺陷）：① 首拍就拉 `req` ⇒ AR 在旧地址上断言；
      ② 在 `tick()` 前读端口 ⇒ AR 握手被从端模型漏看（须 `set → eval() → 读 → tick`）；
      ③ 一次 miss 是 **7** 拍（1 装载 + 1 判定 + 1 握手 + 4 beat），不是 5 拍
- [x] T3.2 文件头与用例注释显式声明「无并发写」（只连 ICache · 从端是测试自己的**只读**内存模型）；
      `addr` 由 wrapper 里的 `ch_reg` 驱动（§7.1）

## 5. T4 —— 护栏（C4 批）

- [x] T4.1 `scripts/verify_full_fetch_isolation.sh` 三条判据全落地：
      R1 `portset-eq`（解析产物 `module IfStage` 的**有序 (direction,width)** 15 项 vs **内嵌手推序列**）·
      R2 白名单（full 顶层 vs 共享顶层的 diff 只允许 文件头前 60 行 / 类名构造名 / `[full-fetch]` ±3 行窗口）·
      R3 共享件零 diff（`git show $BASELINE:` 逐字比）
- [x] T4.2 判据 1 的基线 = **内嵌手推序列**（脚本内 `want` 元组 · 15 项）；不解析同一产物、不写快照文件
- [x] T4.3 缺发射器 ⇒ **exit 2** 并打印 `cmake --build build --target tb_rv32i_soc`；`RV32I_HIER_EMITTER` 可覆盖
- [x] T4.4 `--self-test` 三投毒全部转红（① 产物端口位宽改 `[31:0]`→`[15:0]` ⇒ R1 红；
      ② 在 `create_ports()` 里加**无标记**逻辑 ⇒ R2 红（放在远离 `[full-fetch]` 处，避免被 ±3 行窗口吞掉）；
      ③ 共享件副本加一行 ⇒ R3 红）· 基线复绿
- [x] T4.5 三处登记：`ci.yml` 两个 step（`build-and-test` · 该 job 构建全部 examples）·
      `guard-reachability.md` 由 `--render` 重生成（引用 64 → **65**）·
      `product_line_scope.tsv` **15 行 = 13 sh + 2 py**（`gen_product_lines.py --check` 一致）

## 6. T5 —— 变异（AC-13 · 在提交基线上做）

- [x] T5.1 **M1**（站点③ 合取退化成 `advance_d1` 单项，删掉「本拍装不进」门）⇒
      `test_full_fetch_backpressure` **2 用例红**（8 中 6 过 · 红在 A4-6 的
      `instruction == 0x22222222` 实得 `0x11111111` = 正常流被重复装载）⇒ 判别力成立
      ⚠️ 变异前确认编译 0 error；还原后重建复绿（32 断言 / 8 用例）
- [x] T5.2 **M2**（`tag`/`valid` 的判定读口 `aread` → `sread`，4 处）⇒
      `test_full_fetch_golden` **8/10 红**（每后端 4 条：A5-4 冷 miss 假命中、A5-1、A5-2、A5-7）
      ⇒ 判别力成立；还原后重建复绿（98 断言 / 10 用例）
- [x] T5.3 **M3 = 不适用（等效于 M2）**：C0 批已删 `fill_done_r` ⇒ 「删 `fill_done_r` 但
      `hit` 留 `sread`」这一形态在 HEAD 上无法再构造（删无可删）⇒ ⇒ 其判据由 **M2** 覆盖
      （M2 = 判定读口退回 `sread`，正是该形态的等价物）⇒ **如实登记为「按等价形态执行」**
- [x] T5.4 两条（M1 / M2）均先确认编译 0 error；还原后重建被观测 target 复绿；
      **无无效变异**（两条都转红）。全量重建 + `ctest -LE perf` 在 C6 收口时执行

## 7. T6 —— 收口（C6）

- [x] T6.1 锚点终检：`CTEST_TOTAL lib=287` · `VERILATOR_E2E_TOTAL lib=83` · `PARITY_TOTAL 70`
      · `PARITY_PAIRS 320` · `EXAMPLES_TEST_SOURCES 26/1`（不变）⇒ 与 analyzer 全匹配
- [x] T6.2 AC-14 残留 grep ⇒ `i_cache_sync.h` 与 `include/cpu/AGENTS.md` 命中 **0**（缺陷记载/dated 已排除）
- [x] T6.3 遗留清扫 6 类全为空（详见验收报告 §4）；范围外三项只登记不清理
- [x] T6.4 **P2.5 用户裁决 = 继续归档**（2026-12-01 口令「继续推进 C-B2 归档和 C-B3 实施」）
- [x] T6.5 走**本地验收**（`rdd-verifier` 分流条件 ② 未满足：P3 gate 要求 tasks 全勾而报告写作时未全勾）
      ⇒ 报告 PASS（轮次 1/3）⇒ `openspec archive rv32i-full-fetch-bus-2026-11`

## 8. 交接（2026-11-29 · 会话状态）

**已完成（全部已提交，工作树干净）**

| 提交 | 内容 |
|---|---|
| `1531181` | 立项（proposal + 3 份 delta） |
| `9539b0a` | 立项补遗反馈（`rddf feedback noted`） |
| `be67c76` | `design.md`（契约 + 判据形态 + 12 条失败模式） |
| `91daeac` | **C0 = ε 实现** + 既有用例反转 + 口径载体 + `tasks.md` |
| `4f0fe9e` | P0 实测结论（`design.md §13`） |

**下一入口（C1 · fork）**

1. `cp include/cpu/pipeline/stages/if_stage.h → if_stage_full.h`：类名 `IfStage` → `IfStageFull`
   （**模块名字符串保持 `"IfStage"`** · 与 `ch_layer<T>{"if_stage","IfStage"}` 对齐 ⇒ AC-2 比的是端口集）；
   加 `ready_d1` / `stall_d1`（与 `fetch_pc_reg` 同住）；按 `design.md §4.3` 改**五个站点**
   （每处打 `// [full-fetch]` 锚定）。
2. `cp include/cpu/pipeline/rv32i_pipeline.h → rv32i_pipeline_full.h`：类名改 `Rv32iFullPipeline`；
   `#include` 指向 `if_stage_full.h`；取指成员改 `ch_layer<IfStageFull>`；**其余逐字不动**。
3. **同批**加最小消费者（新头不得孤儿）：`tests/test_full_fetch_*.cpp` 里 `ch_device<Rv32iFullPipeline>`
   建图 + `ch_device<IfStageFull>` 的 AC-4 用例；**同批**更新 `CTEST_TOTAL`。
4. 判据：`git diff "$BASELINE" -- include/cpu/pipeline/stages/if_stage.h include/cpu/pipeline/rv32i_pipeline.h`
   为空（共享件零 diff）；`diff -u` 两个 fork 文件只见白名单 hunk。

⚠️ **动工前先读** `design.md §4.3`（五站点）与 `§6`（白名单四要素）**原文** —— 凭记忆写会把
站点④ 退化成 `fetch_stall`（应为 `fetch_stall & !hazard_stall`）或漏掉站点⑤ 的 `pc_update_en`。

## 10. T7 —— 收口（C6 批）

- [x] T7.1 全量重建 **0 error** · 本 change 头/测试 **0 warning**
- [x] T7.2 `ctest -LE perf` ⇒ **279/279 全绿**（含 84 项 `verilator_e2e`，无 timeout）
- [x] T7.3 mini 零回归：`tb_rv32i_soc` `checks=24 fails=0` · `rv32i_rtl_sim_env.sh` PASS（flat+hier）
      · `verify_rv32i_official_rtl.sh` PASS=10 · `verify_full_fetch_isolation.sh` PASS
- [x] T7.4 护栏组：`verify_test_counts` / `verify_dual_backend_parity` / `verify_public_api_visibility`
      / `verify_docs_links` / `verify_roadmap_fragments` / `verify_no_duplicate_rv32i_headers`
      / `verify_agents_size` / `verify_openspec_delta` / `verify_openspec_purpose`
      / `verify_product_lines` / `verify_guard_reachability` ⇒ **全部 PASS**
- [x] T7.5 **验收 PASS（轮次 1/3）** · 报告落 `.rddf/reviews/rv32i-full-fetch-bus-2026-11-verify.md`
      ⇒ AC-S4c1b-1..5 / 11(b1) / 12 / 13(b1) / 14 全过；§3 登记 ADR-079 D1② 的实现口径偏差
- [x] T7.6 **归档**（delta 合并：`rv32i-full-fetch-timing` 新建 + `rv32i-i-l1-timing` / `cpu-cache-subsystem` MODIFIED）
- [x] T7.7 回填：improvement 终态 + roadmap C-B2 → 「✅ 已归档」+ C-B3 前置解除
