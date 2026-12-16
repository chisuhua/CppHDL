# 验收报告 — stream-interface-gap-remediation-2026-12

- **验收角色**：verifier（source: user）
- **被验对象**：commit `955beb06`（feat(chlib): 落地 ADR-091 stream 接口组件库缺口补全）
- **判定**：**needs-revision**（1 项 AC 未满足 + 1 项护栏缺陷）
- **已用轮次**：1 / 3（`RDDF_VERIFIER_MAX_LOOPS=3`）

## 判据来源（按优先级）

1. 用户目标：推进 stream 接口组件库实施至通过 ADR-091 V1–V12 / AC A1–A12
2. `openspec/changes/stream-interface-gap-remediation-2026-12/proposal.md` `## Acceptance Criteria`（A1–A12）
3. ADR-091 `Verification` 章（AC 映射已回填：V1→A1 … V12→A12）

## 分流记录

- `rddf rdd-verify --dry-run` → `No eligible changes to verify (empty queue)`（`iteration.json` 无本 change 条目，status 非 `in_worktree/completed`）⇒ **未命中 `rdd-verifier` skill** ⇒ 走本地验收（1–5 步）。
- 本地验收的额外门说明：`.rddf/state/iteration.json` 无本 change 条目（未经 rddf 登记），以 `tasks.md` 8/8 全勾 + 本轮实现/测试证据作为「任务已完成」的证据。

## 验证执行记录（按契约顺序）

| 步 | 项 | 结果 | 证据 |
|---|---|---|---|
| 1 | 编译 / 静态检查 | ✅ | `cmake --build build -j4` rc=0（commit 前全量）；`verify_stream_ready_ownership.sh` 静态 R2–R13 全绿；`--self-test` 16/16 投毒抓住（本轮复跑 PASS） |
| 2 | 单元测试 | ✅（重建后） | `test_stream_gap` 340 assertions / 24 cases；`test_stream_gap_dual` 348 / 12；stream 相关 ctest 20/20（含 2 compile_fail 负例）。⚠️ 首次跑 2 失败 ⇒ 陈旧二进制（见 F2），重建后全绿 |
| 3 | 集成 / E2E | ✅（1 既有超时，非本 change） | `ctest -L base` 275/275（commit 前；C++ 源码与 `955beb06` 相同，仅 scripts 变化）；`run_all_samples.sh` 39/39；`run_all_ported_tests.sh` 33 PASS / 0 FAIL / 1 TIMEOUT（`tb_stream_full_soc`，空载单跑 38.4s，`RESULT: checks=8 fails=0`，与本 change 无关） |
| 4 | 边界 / 错误路径 | ✅ | `non_integer_n2w` / `non_integer_w2n` compile_fail ctest 2/2 PASS；`test_stream_gap` 内手推逐拍表（含 DEPTH=1/3/5/6、count=0、越界 select、stall） |
| 5 | 遗留清扫复核 | ✅ | 本次改动文件 grep `TODO|FIXME|XXX|SKIP\(|std::cout|printf\(` → 0 命中；无临时日志 / 未替换 mock |

## 逐条判定（A1–A12）

| AC | 判定 | 证据（工具） |
|---|---|---|
| A1=V1 | ✅ | `include/bundle/stream_bundle.h:50` `isFree()` = `!(valid) \| ready`；`stream_bundle_member_inlines.h:56` `queue<DEPTH>()` 返回 `StreamFifoResult<T,DEPTH>`；`test_stream_gap` `[v1]` 2 用例 |
| A2=V2 | ✅ | `include/chlib/fifo.h` `sync_fifo` 显式 `DEPTH` + 末尾 `flush`；`test_stream_gap` `[v2]` 5 用例（DEPTH=1 容量 1 / 3 / 5 / 6 + flush 真值表）；既有 `test_stream_fifo_dual` / `test_stream_builder` 通过 |
| A3=V3 | ✅ | `include/chlib/stream.h:49-63` `stream_payload_traits`（Bundle: `serialize`→`ch_uint<W>`→`deserialize`；`#`普通 C++ struct 不在支持面` 注释 + `is_bundle_v` 判定）；全仓 `ch_reg<Bundle>` 零命中（仅注释）；`[v3]` 4 用例 |
| A4=V4 | ✅ | `stream_arbiter_engine`（`stream.h:428`）策略×锁；非法矩阵 `static_assert`（`stream.h:431-434`）；`stream_arbiter_sequence` 全 include 无符号（仅注释 `stream.h:596`）；`[v4]` 4 用例；`test_stream_arbiter_dual` 192 / `_lock_dual` 184；护栏自测 16/16 绿 |
| **A5=V5** | ❌ **部分** | spec MODIFIED 落地 ✅（`openspec/changes/.../specs/chlib-stream-ready-ownership/spec.md` 的 fork scenario 带 dated 订正）；`[v5]` 1 用例 + dual pair3 ✅。**但 AC 明写「ADR-057 D2 dated 订正」未做**：`docs/adr/ADR-057-stream-fork-sync-semantics.md:65-74` D2 仍为「`synchronous=false` MUST 在建图期响亮拒绝（`CHFATAL_EXCEPTION`）」，全文 `grep ADR-091` 零命中；`git show 955beb06 --name-only \| grep adr` 仅 ADR-045/087/091（无 ADR-057） |
| A6=V6 | ✅ | `stream.h:1247` `stream_mux_with_select` / `:1312` `stream_demux_with_select`；`[v6]` 2 用例（含 out-of-range） |
| A7=V7 | ✅ | `include/chlib/stream_transaction.h` `stream_transaction_extender` / `stream_transaction_counter`；`[v7]` 2 用例；`noDelay=true` 仅注释（未引入） |
| A8=V8 | ✅ | `stream_width_adapter.h:41` `stream_width_order`；`static_assert(PADDING \|\| ...)`（:74/:158）；`[v8]` 3 用例（HIGHER_FIRST / padding=true / 大位宽）；compile_fail 负例 2 ctest；输出寄存 +1 拍（ADR-064 D3 头注释）；`test_stream_width_adapter` / `_dual` 通过 |
| A9=V9 | ✅ | `stream.h:958` `stream_join`（`others_valid` 门控）；`stream_join_combine`（`drive_master_ready` :841）；`[v9]` 1 用例 + `[v3]` join_combine；`stream_combine_with` 既有回归通过 |
| A10=V10 | ✅ | `stream_pipeline.h:186-217` `skid_valid` / `skid_payload` / `capture`；`test_stream_pipeline_dual` 144 / 6 用例通过（含 s2m dual tag）；登记表 `stream_s2m_pipe` 行已订正（`.rddf/checks/chlib-naming-honesty-registry.md:33`）；m2s/half 回归通过 |
| A11=V11 | ✅ | `docs/usage_guide/06-spinalhdl-comparison.md`（现行 API / 工具清单 / §8.5 Dispatcher 替代范式 :361-375）；3 份 spec delta 存在；登记表 +10 新登记 + 4 行订正（:66）；proposal `touched-components` 在（:3）；锚点 `verify_test_counts.sh` / `verify_product_lines.sh` PASS |
| A12=V12 | ✅ | 无 CDC / 无 `ch_stream<ch_fragment` 组合子（grep 0）；`stream_arbiter_sequence` 无符号；`git show 955beb06 --name-only` 无 `axi4/stream_interconnect*` / stream-bus 路径；`include/chlib/selector_arbiter.h` 保留；`ctest -L base` + samples + ported 通过（1 既有 timeout 除外，见上） |

## 失败项与路由

### F1（A5 未满足）— 缺 `ADR-057 D2` dated 订正

- **分类**：`implementation_gap`（文档/登记缺失）
- **路由**：回 **build**（描述性措辞修订，参照 `ADR-045` / `ADR-087` 已有的同款 dated 注记；按「Accepted ADR 的描述性措辞修订」判例走只 oracle 豁免路径）
- **复现**：
  ```bash
  grep -n "ADR-091" docs/adr/ADR-057-stream-fork-sync-semantics.md   # 无输出
  sed -n 65,74p docs/adr/ADR-057-stream-fork-sync-semantics.md       # D2 仍写"建图期响亮拒绝"
  ```
- **建议修**：在 D2 段追加 dated 注记（ADR-091 D3.6 取代：`synchronous=false` 已按 `consumed[i]` 方程实现真异步，不再建图期拒绝）。

### F2（非 AC 违背 · 护栏脚本缺陷）— 自检残留投毒二进制

- **分类**：`implementation_gap`（`scripts/verify_stream_ready_ownership.sh` 自检缺陷）
- **现象**：`--self-test` PASS 后，`ctest -R test_stream` 假红 2 个（`test_stream_arbiter_dual` / `test_stream_arbiter_lock_dual`）。
- **根因**：`self_test()` 里「仅行为判据」类（`drop-multidrive-guard` / `rr-feedback-const` / `arbiter-*`）走 `case ... continue`，**跳过**了后面的 `restore_stream` + `rebuild_for "$c"` ⇒ 被投毒 target 的二进制残留。下一轮只 `restore_stream`（还原源码）并重建**下一轮自己的** target，不会重建上一轮 target ⇒ 残留投毒二进制。本轮 `arbiter-*` 新分支把 target 分到 `test_stream_arbiter_lock_dual` 后暴露该既有结构缺陷。
- **复现**：
  ```bash
  bash scripts/verify_stream_ready_ownership.sh --self-test   # PASS
  ctest --test-dir build -R 'test_stream_arbiter_dual|test_stream_arbiter_lock_dual' --output-on-failure  # 假红 2 failed
  cmake --build build --target test_stream_arbiter_dual test_stream_arbiter_lock_dual -j4
  ctest --test-dir build -R 'test_stream_arbiter_dual|test_stream_arbiter_lock_dual'  # 全绿（192 / 184 断言）
  ```
- **建议修**：`case` 的三个 `continue` 类分支改为先 `restore_stream` + `rebuild_for "$c"` + 复绿检查（与其余类一致），再 `continue`。

## 既有债（范围外 · 只记录，不趁本次清理）

- `verify_chlib_naming_honesty` R3 红：最近归档 chlib change `2026-12-13-hier-delivery-evidence-2026-12` 的 proposal 缺 `<!-- touched-components: ... -->`。
- `verify_public_api_visibility` R1×6 红：6 个 2026-12-1x 归档 change 缺「## 用户可见变更」段。
- `tb_stream_full_soc` 护栏单测超时：空载单跑 38.4s > 30s 阈值（`RESULT: checks=8 fails=0`）—— 环境性能/既有产物耗时问题，与本 change 无关。

## 轮次 1 结论（历史）

**needs-revision** —— 路由回 **build** 修 F1（ADR-057 dated 订正，AC A5）与 F2（护栏自检 continue 类重建）；修后复验（轮次 2/3）。

---

## 轮次 2（复验 · 只验闭合 + 新 diff 无新 BLOCKER）

- **对象**：commit `894ed408`（fix(chlib): 闭合 verifier F1/F2）
- **已用轮次**：2 / 3

### F1 闭合证据

- `docs/adr/ADR-057-stream-fork-sync-semantics.md:74-82` 新增 dated 订正 blockquote（`grep -n ADR-091` 命中 :74/:76）；`git show 894ed408 --stat` 显示 ADR 文件 **10 insertions / 0 deletions**（只追加，未改 D1–D5 / 表格 / Status / Verification 原文）。
- 审稿链：oracle 第 1 轮 **REJECT**（注记末句误指「Verification 表第 3 行」）→ 修正条目指针（§5 第 4 项「响亮拒绝」+ 第 8 项变异 + 第 9 项表述 + §4 风险表第 3 行；第 3 项「默认语义」仍有效）→ oracle 窄复审 **APPROVE**（BLOCKER 闭合、无新矛盾）。
- **A5 现已满足**（spec MODIFIED 落地 + ADR-057 D2 dated 订正）。

### F2 闭合证据

- `scripts/verify_stream_ready_ownership.sh`：`self_test()` 的 `continue` 类（`drop-multidrive-guard` / `rr-feedback-const` / `arbiter-*`）改为设 `need_static_red=0`，统一走 `restore_stream` + `rebuild_for "$c"` + 行为复绿检查；静态判据检查按 `need_static_red` 条件化。
- `bash -n scripts/verify_stream_ready_ownership.sh` → syntax OK。
- `bash scripts/verify_stream_ready_ownership.sh --self-test` → **PASS**（16/16 投毒抓住 + 还原复绿）。
- **自检后不手动重建**直接 `ctest -R 'test_stream_arbiter_dual|test_stream_arbiter_lock_dual|test_stream_gap|test_stream_pipeline_dual'` → **100% tests passed (5/5)**（轮次 1 的 2 个假红已消失）。

### 新 diff 复核

`git show 894ed408 --stat` = 3 files：ADR-057（+10）· `scripts/verify_stream_ready_ownership.sh`（+20/−15）· 本验收报告（+81）。无新 BLOCKER。

## 最终结论

**通过（AC A1–A12 全部满足）** —— 轮次 2/3；F1/F2 均已闭合。可进入归档（`openspec archive` 两个 change + Purpose 同步）。
