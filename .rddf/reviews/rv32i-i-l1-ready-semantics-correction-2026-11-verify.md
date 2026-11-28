# 验收报告 · `rv32i-i-l1-ready-semantics-correction-2026-11`（X-1）

- **验收者**：verifier 角色（build agent · 本地验收路径）
- **时间**：2026-11-29
- **被验对象**：commit `d0896bc`（`docs(spec): X-1 —— I-L1 的 ready 口径五处同批订正`）
- **判据来源**：① `openspec/changes/rv32i-i-l1-ready-semantics-correction-2026-11/proposal.md` 的 `## 验收标准`（AC1–AC6）② 母 improvement `.rddf/improvements/rv32i-i-l1-ready-semantics-correction-2026-11.md` 的 AC-X1-1..6 ③ ADR-079（Accepted）AC-13
- **分流判定**：`rdd-verifier` skill 前置**未成立**（`.rddf/state/iteration.json` 无本 change 记录 ⇒ P3 archive gate 未触发）⇒ 走「verifier 产出契约」的 **1–5 步本地验收**
- **已用轮次**：**1 / 3**

---

## 逐条判定

### AC1 五处同批落地 —— ✅ PASS

| # | 载体 | 证据（`grep` 输出要点） |
|---|---|---|
| ① | delta `specs/rv32i-i-l1-timing/spec.md` | `:21` "就绪输出 MUST 表达「**数据此刻可用**」" · `:9` `ready` 与 `data` MUST **同拍** · `:44` 完成拍同拍 |
| ② | 归档 `design.md` §7 | `:126` `## 7. dated 订正（2026-11-29 · X-1：ready 的拍序）` |
| ③ | `ADR-078` §7.2 | `:277` `### 7.2 2026-11-29 · X-1 —— I-L1 的 ready 与 data 同拍` + §7.1 原句指针 |
| ④ | `include/cpu/cache/i_cache_sync.h` | `:37`（头注释④）· `:86`（类 docblock）· `:100`（端口行尾）· `:287`（Ready-Miss-Data 段）**四处**均已改 |
| ⑤ | `include/cpu/AGENTS.md` | `:75` KEY FILES 的 I-Cache 行 = 「`ready` = 数据此刻可用（`ready` 与 `data` 同拍）· T ⇒ T+1 / T+N」 |

### AC2 无残留错口径 —— ✅ PASS（6 处命中全部归类，无未归类项）

`grep -rn "请求已被接受" openspec/specs docs/adr include AGENTS.md` ⇒ 6 条：

| # | 命中 | 类别 | 判定 |
|---|---|---|---|
| 1 | `include/cpu/cache/i_cache_sync.h:41` | ② 否定式（`**不**是「ready = 请求已被接受 ⇒ …」`）| 合规（警示旧口径）|
| 2 | `include/cpu/cache/i_cache_sync.h:290` | ② 否定式 | 合规 |
| 3 | `docs/adr/ADR-078-…md:273` | ① §7.1 **历史原文**（已加指针「该口径已由 §7.2 订正」）| 合规（dated 订正不改历史）|
| 4 | `docs/adr/ADR-078-…md:279` | ① §7.2 的**原文引用** | 合规 |
| 5 | `docs/adr/ADR-079-…md:32` | 缺陷**记载**（事实⑬ 描述错口径本身）| 合规 |
| 6 | `openspec/specs/rv32i-i-l1-timing/spec.md:67` | ③ **主 spec 旧文本** —— **归档前允许**（delta 未合并）| ⏳ 归档后 MUST 归零（见 AC6）|

### AC3 实现零改动 —— ✅ PASS

- `git diff -U0 d0896bc^ d0896bc -- include/cpu/cache/i_cache_sync.h` 的非注释行**只有 1 条**：
  `-  ch_out<ch_bool> ready;  // 就绪信号（「请求已被接受」）` / `+  … // 就绪（「数据此刻可用」· 与 data 同拍）`
  ⇒ 代码部分 `ch_out<ch_bool> ready;` **逐字不变**（只是行尾注释改写）。
- 更强判据：**剥离全部注释后逐行比较** ⇒ `135 == 135` 行，**完全相等**（`norm(strip /*…*/ + //…)` 后 list 相等）。

### AC4 口径自洽（spec ↔ 实现）—— ✅ PASS

| spec 断言 | 实现证据 |
|---|---|
| `ready` 与 `data` 同拍 | `io().ready <<= select(hit, true, fill_done_r)` 与 `io().data <<= select(hit, hit_word, miss_data_r)` 由**同一组**组合信号驱动（`:292`/`:296`）|
| hit ⇒ 数据在 T+1 | `tag`/`valid`/`data` **全部** `sread(index)`（`:159-162`、`:176-177`）⇒ 地址呈现拍 T 采样 ⇒ T+1 出值 |
| miss ⇒ T+N（N ≥ 5）| `fill_done_r->next = fill_complete`（寄存器 ⇒ 完成拍之后一拍才为高）· `miss_data_r->next = select(fill_complete, fill_target, …)`（与 `fill_done_r` **同沿**装载）|
| 「1 拍」= 地址→数据，不是 `ready`→`data` | delta Req 2 已显式写明；Req 3 补句说明 Scenario 标题的「下一拍」以**地址呈现拍**为参照 |

**观察（不阻断）**：`:294` 的行内注释「数据：hit ⇒ lane 选择结果（sread ⇒ 下一拍）」仍用「下一拍」表述 —— 与同段上文「以地址呈现拍 T 为参照：数据在 T+1」一致，不构成错口径；若后续重整注释可顺手统一。

### AC5 前置顺序 —— ✅ PASS

- 本 change 的 delta 已在仓内（`d0896bc`）；`openspec/changes/` 下**无** `rv32i-full-fetch-bus*`
- `include/` / `examples/` 下**无** `full_if_stage` / `rv32i_full_pipeline` 等 b1 产物 ⇒ **X-1 先于 b1 成立**

### AC6 归档门 —— ✅ 前半 PASS / ⏳ 后半待归档

| 判据 | 结果 |
|---|---|
| `openspec validate --strict` | ✅ `Change … is valid` |
| `scripts/verify_openspec_delta.sh` | ✅ R1–R4 全绿（R3 = 两条 MODIFIED 标题与主 spec 逐字一致）|
| 归档后主 spec 不含旧口径 | ⏳ **待归档后复验** —— `openspec/specs/rv32i-i-l1-timing/spec.md:67` 现仍为旧文本（delta 未合并，属正常）|

---

## 回归证据（实现零改动下的靶子复跑）

| 靶子 | 结果 |
|---|---|
| `test_cache_sync` | ✅ 28 用例 / **126 断言** 全绿 |
| `test_cache_complete` / `test_cache_pipeline` / `riscv_mini_cache_smoke` | ✅ 通过（`ctest -R` 4/4）|
| `scripts/verify_no_duplicate_rv32i_headers.sh` | ✅ PASS（C5 曾因头文件行数 +7 报红 ⇒ 已同步 `7749` 后转绿）|
| `scripts/verify_docs_links.sh` | ✅ PASS |

## 遗留清扫

| 项 | 结果 |
|---|---|
| 本次 diff 的 `+` 行内 TODO / FIXME / XXX / TEMP / 临时调试 | ✅ **零命中** |
| tasks 完成度 | ✅ `13` 个 `[x]` / `0` 个 `[ ]` |
| 注释掉的代码 / 被 skip 的测试 / 未替换的 mock | ✅ 不涉及（零实现改动）|

---

## 判定

**AC1–AC5 PASS · AC6 前半 PASS（后半待归档后复验）⇒ 准予归档。**

- **失败项**：无。
- **路由建议**：归档由 **builder** 执行（verifier 不改仓库状态 / 不写 `openspec/specs/**`）；归档后用同一命令复验 AC6 后半（主 spec 的 `请求已被接受` 归零）。
