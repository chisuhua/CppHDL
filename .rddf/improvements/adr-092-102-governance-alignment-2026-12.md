---
name: adr-092-102-governance-alignment-2026-12
priority: P2
source: "ADR-092 ~ ADR-102 治理审查（2026-12-28 · build agent 主会话机判 + 2 路 explore + critic arch 档独立审稿）· critic 独立判定 APPROVE_WITH_CONDITIONS（mergeable: yes · scope_exceeded: false · 0 BLOCKER · 4 SHOULD_FIX + 3 NIT）· 主审口径 6 SHOULD_FIX + 4 NIT（原始编号与闭环账本见 .rddf/reviews/adr-092-102-governance-review-2026-12-28.md）· oracle arch 档复审第 1 轮 REJECT（7 条阻断项）+ 第 4 轮 REJECT（文档契约缺陷）· 逐条已处置 · **第 6 轮复审（用户 2026-12-28 明确批准）待跑**；用户 2026-12-28 裁决「拆成 2 份 improvement」"
phase: phase-6
category: interconnect
type: chore
状态: "✅ **已完成并归档**（2026-12-28 归档） · 原记录：approved（planner 2026-12-28 批准 · metis 第 1 轮 22 条已处置 · architect 落笔 + oracle 第 6 轮 REJECT 的 6 条 BLOCKER 已同批处置 + critic 第 1 轮 APPROVE_WITH_CONDITIONS（0 BLOCKER）已闭合 · 交付提交 34f223ad · 待 builder P0）"
状态依据: planner 2026-12-28 起草（原始 finding 账本落 `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md`；载体在 `docs/adr/**` 的 5 SF + 4 NIT 归本稿；载体在 `.rddf/checks/` 的 1 SF 归 `interconnect-address-map-sites-registration-2026-12`）；metis 第 1 轮 P0 6 / P1 7 / P2 5 + 边界 3 已处置；oracle 第 1 轮 REJECT 的 7 条阻断项 + 5 条高影响项已处置；oracle 第 4 轮 REJECT 的 2 项未落地口径项（G-4 落点形态 / 主审账本 §3 表）已于 2026-12-28 同批解决；**oracle 第 6 轮（arch 档 · 用户批准）REJECT 的 6 条 BLOCKER：B1（撤回 `ADR-099` V6 勾选）/ B2（撤回 `ADR-098` V4 勾选）/ B3（G-4 落点口径改为「原决策文字逐字保留 + 只加 `⚠️` 导航指针」）/ B4（§3 闭环表去悬空与重复）/ B5（AC 映射字段行 + §7 证据表 + 承接方覆盖缺口对齐）/ B6（R-1 定性改为「文本核验口径澄清 · 非范围收窄」）已于同批处置** · planner 2026-12-28 批准：architect 落笔（13 篇 ADR 收口 + 账本 §7/§8 + 审稿记录追加 + 护栏实跑）已提交 34f223ad；critic 第 1 轮 APPROVE_WITH_CONDITIONS（mergeable=yes · 0 BLOCKER）⇒ 无阻塞 ⇒ 待 builder P0
created_at: 2026-12-28
evidence: unmeasured
依赖: ADR-092, ADR-093, ADR-094, ADR-095, ADR-096, ADR-097, ADR-098, ADR-099, ADR-100, ADR-101, ADR-102, ADR-077
上游依赖: "**排序依赖（oracle 阻断项 2/3/5 · 替换原「无」）**：① **第二份（地址常量登记）的 P0 前置 = 本稿交付的 G-8（ADR-083 dated：P2′ 符号清单 4→5 组 + 探针取值源范围 + 「探针不得成为任意装配层取值源」边界）+ G-10（ADR-099 D7 ⑩：头部台账具名登记亦算「登记」的口径）** ⇒ ⇒ **本稿认领这两处 dated 修订**（ADR-083 纳入本稿 **A5（architect 契约扩展）** 的落点与 **A6（双审）** 范围）⇒ **不再存在「推给对方、对方又推回来」的互推真空**（oracle 第 2 轮 BLK-3）；② **本稿与第二份对 ADR-099 的修改由同一 architect 会话串行落笔**（同 worktree 同角色租约互斥）⇒ 不得并发编辑 ADR-099；③ **`.rddf/improvements/ch-riscv-full-soc-2026-12.md` 的修订**（`REGISTERED_SOC` 3→4 · 消 Amends ⑥/②③④⑤ 矛盾 · 补 D7 ⑫ AC · 新增 A9「同批撤销 ADR-099 G-4 限定」AC）**必须先于**本稿把 G-4 的「撤销触发点」定稿（**该修订已于 2026-12-28 由 planner 完成**）"
roadmap_ref:
  project_id: 通用可插拔互连（协议可插拔互连 + 自定义 NoC 接口协议）
  phase: phase-6
---

# Improvement: ADR-092 ~ ADR-102 治理对齐批（元数据回填 + dated 修订口径统一 + 判据可持续化）

**主题**: 通用可插拔互连（协议可插拔互连 + 自定义 NoC 接口协议）

- **关联 ADR**: ADR-092 / ADR-093 / ADR-094 / ADR-095 / ADR-096 / ADR-097 / ADR-098 / ADR-099 / ADR-100 / ADR-101 / ADR-102（全部 **Accepted**）· ADR-077 D4′（SoC 级根枚举 · Amends ⑥ 的承接物）· ADR-083 D1-a / D3 / D5（地址映射单一真相 · G-8 的落点）
- **原始 finding 账本（权威出处）**: `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md`（6 SF + 4 NIT 的原始编号、闭环表、排序依赖、已知盲区登记）
- **关联 change**: `openspec/changes/adr-092-102-governance-alignment-2026-12/`（**外部仅作簿记追踪** · 见下方「执行机制」）
- **载体**: `docs/adr/**` **13 篇** = `ADR-092` ~ `ADR-102`（**11 篇**）+ `ADR-077`（Amends ⑥ 同步）+ `ADR-083`（G-8 dated）⇒ ⚠️ **载体篇数（13）与判据条数（94）的分母不同**：**94 条**只数 `ADR-092`~`ADR-102` 这 **11 篇**的 Verification 段；`ADR-077` / `ADR-083` 只贡献落点与 dated 段，**其 checkbox 不计入 94**
- **审稿指针**: 各受影响 ADR **既有** 的 `.rddf/reviews/ADR-*.md`（**追加**本批记录 · 不回改既有行）
- **不在本稿范围**: 载体在 `.rddf/checks/` 的地址常量登记缺口 ⇒ 归 `interconnect-address-map-sites-registration-2026-12`（builder 侧）

## 执行机制（oracle 阻断项 2 · 本稿最关键的结构修正）

⚠️ **前稿的「change 由 builder P0 生成、但 change 不代改 `docs/adr/**`」是三难死局**（builder 改则越权 / 不改则无事可做且 AC 全红 / 交 architect 则 architect 建不了 change）⇒ **本稿改为**：

| 角色 | 职责 | 载体 |
|---|---|---|
| **architect session**（用户口令切至 architect） | **产出全部 ADR diff**（`docs/adr/**`）+ 走 **oracle → critic 双审** + 落审稿记录 | `docs/adr/**` + 各 ADR 既有 `.rddf/reviews/ADR-*.md`（**追加**） |
| **planner**（本稿作者） | 产出 improvement + 锁定判据 + 回填 AC 映射证据表 | `.rddf/improvements/**` + 本 change 的 `design.md` 附录 |
| **builder**（含被派发 builder 后端） | **只做簿记与执行跟踪**：建 change 的 `proposal/tasks` · `tasks.md` 中「ADR 编辑与审稿」步骤**显式标注 `owner: architect session`** · 在 architect 交付 commit 后勾选 | `openspec/changes/**` 的 `tasks.md` |

⇒ ⇒ **builder 与被派发 builder 后端 MUST NOT 代写 `docs/adr/**`**（与「builder 不得单方面改已签批 ADR 决策内容」一致）；⇒ ⇒ 本 change 是**簿记外壳**，其 `tasks.md` 的 ADR 编辑项**不在 builder 的可执行范围**（标注 owner + 前置）。

## metis 结论

> metis 输出 = **材料**，不构成判定（判定权归 oracle）。本节记录第 1 轮（2026-12-28）的逐条处置 + oracle 第 1 轮的处置。

- **本轮覆盖清单**：`adr-092-102-governance-alignment-2026-12`（本稿）。
- **两套 finding 计数的口径关系**：**critic 独立审稿 = 4 SF + 3 NIT**；**主审 = 6 SF + 4 NIT**；差集来源 = critic 未做 `git diff` 对照（故未提 SF-6）与未核对计数口径（故未提 NIT-3）⇒ **以主审 6 SF + 4 NIT 为全集**（原始编号见 `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §2）⇒ **下游不得把两个数字并列使用**。

| # | metis 建议 | 处置 | 落点 |
|---|---|---|---|
| **P0-1** | 第二份 `kind` 默认 (b) 在现有护栏下**不可行**（`none` 要求期望值列留空 + 锚点限谓词集；`literal` 走 P1/P1-b 要求第 5 列可 `resolve()`） | ✅ **已采纳并加重**（主会话实测）：`strip_code` 把 `'` 当**字符串引号** ⇒ 实测 4 个待登记站点中 **`0x1000'0000ull`（s1 base）被拼成 `0x10001000ull`、`0x8001'0000ull`（tohost）被截断** ⇒ 二者在 `code_of()` 中**根本不存在** ⇒ 连 (a) 也落不了表 | 第二份 §范围 |
| **P0-2** | 第二份 A4「护栏绿」无判别力 | ✅ **已采纳** | 第二份 A4 |
| **P0-3** | 第一份计数口径：`9 篇` → 实际 **8 篇 / 9 处指针**；「50+ 条映射」高估约 3 倍 | ✅ **已采纳**：拆 **G-1a（机械）** / **G-1b（判断）** | §范围 |
| **P0-4** | G-5 例外清单实际 **10 个文件** | ✅ **已采纳**：逐文件 10 项 + 可执行命令 | §范围 / A6 |
| **P0-5** | G-4 落点与定性：落点应是 **D7 ② + V6**；「首期仅 mini」是**验收范围收窄** ⇒ 需 dated addendum + critic | ✅ **已采纳**：落点补全 D7 ②/⑫/⑬/⑯ + V1⑤ + ADR-077；定性 = 实质变更 ⇒ 双审 | §范围 G-4 / A5 / A13 |
| **P0-6** | A11 / A12 / A13 三处不自洽 | ✅ **已采纳**（oracle 进一步收紧为「文件 + 改前行锚」归属断言） | A11 / A12 / A13 |
| **P1-7** | A2 缺「谁验证映射正确 / 怎么证明没臆造」 | ✅ **已采纳**：证据表 + 三种编号形态 + change 名限定 + oracle 抽核 | A2 |
| **P1-8** | G-1 的「关联 change」是否含 gap-closure change 未定 | ✅ **已采纳**：显式含 3 个 gap-closure change | §范围 G-1a |
| **P1-9** | G-2 历史引用面未声明 | ✅ **已采纳**：历史记录不回改 + 补 `ADR-099:80` 核对点 | §范围 G-2 / A3 |
| **P1-10** | A1「无残留字样」须限定到元数据字段行 | ✅ **已采纳** | A1 |
| **P1-11** | 第二份 A1 覆盖范围与「恰好 4 条」不自洽 | ✅ **已采纳** | 第二份 A1 |
| **P1-12** | 第二份 A7 的 doctor 判据在基线就红 | ✅ **已采纳**：改为「不新增计数」 | 第二份 A7 |
| **P1-13** | 第一份体量陈述虚高 | ✅ **已采纳** | §Why / §Impact |
| **P2-14** | N-3 引用对象已核实准确 ⇒ 只补行号 | ✅ **已采纳** | N-3 / A10 |
| **P2-15** | G-6 的反向引用措辞不准（`ADR-098:12` 未提 ADR-092 D2d） | ✅ **已采纳** + **oracle 追加**：ADR-092 的 `D2d` 实为「物理表示」⇒ G-6 落点改称 **D2「跨族转换」条（`:128`）** | G-6 / A7 |
| **P2-16** | N-1 标注应带日期 | ✅ **已采纳** | A8 |
| **P2-17** | G-3 的指针 MUST **行内联** | ✅ **已采纳** + **oracle 追加**：须在 `**V4 …**：` / `**V5 …**：` **前缀之后**插入（保持 `- [ ]` 行首不动） | A4 |
| **P2-18** | frontmatter 计数两套口径未说明关系 | ✅ **已采纳** | frontmatter |
| **边界-1** | ADR-098/096/097 另有 3 个 gap-closure change 引其 V 子项 | ✅ **已采纳** | §范围 G-1a |
| **边界-2** | 延后目标名无对应 improvement 文件 ⇒ 口径待明确 | ✅ **已采纳**：判据 = 「文本具名 + doctor 命中数不新增」 | §Impact |
| **边界-3** | `另案（已登记：…）` 可能被误读为已 approved | ✅ **已采纳** | §Impact |

### oracle 第 1 轮（REJECT）的处置（7 阻断 + 5 高影响）

| # | oracle finding | 处置 |
|---|---|---|
| **BLK-1** | A11 与 A12/A10/G-2/N-2 **多重互斥恒红**；裸 `git diff` 无基线 ref / 无路径过滤 ⇒ 中途 commit 后恒绿假过、并行会话改动 ⇒ 误红；`re.match` vs `re.search` 未定义 | ✅ **已采纳并改写为「文件 + 改前行锚」归属断言**：A11① = **显式 9 篇路径白名单**（+ ADR-077）+ **显式基线 SHA** + **文件集过滤**；A11② = **12 个精确锚点**（文件 + 改前原文精确匹配），**弃用关键词正则** ⇒ 消除 G-2/N-2/N-3 行的正则漏杀与 hunk 粒度歧义 |
| **BLK-2** | 角色/载体边界未闭合（builder 无人合法执行 ADR 修改）；「只 oracle」豁免**违反 `build.md:593`**（豁免要求「不增删 bullet、不改表格行、不动 Verification 章」，而本批改的正是这些）；审稿指针断链 | ✅ **已采纳**：新增「执行机制」表（architect 落笔 / planner 判据 / builder 簿记）；**A13 改为整批 patch 统一 oracle → critic 双审**（不整批豁免）；**审稿记录追加到各 ADR 既有 `.rddf/reviews/ADR-*.md`**（不改既有行） |
| **BLK-3** | 第二份三选一留到执行期 ⇒ A1 在 (c′)/(d) 下恒红 + A2/A6 互斥 + D7 ⑩/ADR-083 两份互推真空 | ✅ **已采纳**：第二份改为 **R1 / R2 两分支并列**（各自 AC 无条件化且互斥可判）+ 排序依赖写明 ⇒ architect 勾选一支后删另一支 |
| **BLK-4** | 第二份 (a′) 判别力链断裂（`check_p1` 对未识别 kind 静默 `continue`；P1 值来自表内 `int(anchor)` 自比；`0x1000'0000` 一文两处无法消歧；`strip_code` 坏选项；self-test 在 `.sh` + `fixtures` ⇒ A3/A6 互斥；`kToHostAddr` 已存在 ⇒ 「tohost 无库层表达式」不精确） | ✅ **已采纳**：第二份**排除 (a′)/(d)** ⇒ 只留 **R1**（源码引用具名常量 + 既有 `kind=derived`）/ **R2**（头部盲区具名登记 + ADR-099 D7 ⑩ dated 修订）；R1 分支的 A1 放宽「恰好 4 条」（P2′ 命中扩散须逐处登记） |
| **BLK-5** | G-4 撤销触发点**空挂**（`ch-riscv-full-soc` 的 A1–A8 无一条要求撤销限定语，且其 A8 与 Amends ②③④⑤ 矛盾）+ 漏落点（D7 ⑫/⑬/⑯、V1⑤）+ ADR-077 未同步 | ✅ **已采纳**：① `ch-riscv-full-soc` improvement **已于 2026-12-28 修订**（`REGISTERED_SOC` 3→4 · 消 Amends 矛盾 · 补 D7 ⑫ AC · **新增 A9「同批撤销 ADR-099 G-4 限定」AC** · A10 撤销动作的审稿）；② G-4 落点补 D7 ⑫/⑬/⑯ + V1⑤；③ ADR-077 纳入白名单与审稿范围 |
| **BLK-6** | G-5 改「浮动 HEAD + 10 文件例外 + 后续 change 维护例外」不可持续；且**非** ADR-094 §7.2 真义（§7.2 = 时效截止于本 change 实施期、不继承、也不授予新例外）；`83380118` 在 CI 里**零命中**（非常驻判据）；A6 命令含未展开占位符 + 多余 `--` | ✅ **已采纳**：**放弃 10 文件例外清单法** ⇒ 改按 §7.2 真义改写 ADR-096 D1/V1（**该承诺是 ADR-096 关联 change 自身实施/验收期的历史承诺，相对其实施基线核验，不被后续 change 继承，也不授予后续 change 修改这些路径的许可**；后续 change 在各自 proposal/design 声明自己的 protected diff）；**10 文件归因表只作为「修订原因举证」写入 dated addendum**，不作判据；A6 命令改为**固定右端点**（实施终点归档 commit）+ 去掉占位符与多余 `--` |
| **BLK-7** | 10 条 finding 覆盖账本不自洽（声称 5+1=6 SF，实列 6 G + 1 = 7）；「frontmatter 计数漂移」无落点；主审清单未落盘 | ✅ **已采纳**：**原始清单已落盘** `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md`（6 SF + 4 NIT 原始编号 + 1:1 闭环表 + 「计数漂移非独立 SF」的说明 + 排序依赖 + 已知盲区登记） |
| **HI-8** | G-1b/A2 把「approved improvement 已承接但 change 未 P0」误写为「improvement 未立项暂缺」；整条 V 一刀切标暂缺会抹掉 mini 已承接映射；完成标志第 4 条被不必要牵扯 | ✅ **已采纳**：**明确不修订完成标志第 4 条**（写明理由）；G-1b/A2 改**子项级三态**（① 归档 change 覆盖 → 映射 `change/AC`；② approved improvement 覆盖但 change 未 P0 → 引用 improvement 的 `## Acceptance` 条目 + 「change AC 待 P0 后回填」；③ 连 improvement 的 A 都不覆盖 → 「暂缺（未承接）」+ 延后登记）；A2③ 的「段标题行」改为「**该 proposal 实际的验收标准段名**内对应 AC 条目的首行」+ **执行前必须逐一核实段名**（三种可能：`## Acceptance` / `## 验收标准` / `## Acceptance Criteria`） |
| **HI-9** | A1 与 A7 在 5 篇既有 AC 映射行上冲突；A7「另记 finding」恒绿 | ✅ **已采纳**：A1 拆两句（① `- **关联 change**:` 行改指 archive 路径且行内无「尚未立项/（草案）/（已立项）」字样；② `- **AC 映射**:` 行**仅 ADR-094/098/099 三篇**按 A2 回填，其余 5 篇内容保持不动）；A7 给可机判断言 + 「另记发现」落点写死为审稿报告的「旁项发现（不在本批修改）」清单（为空则写「无」） |
| **HI-10** | A13①「只 oracle」豁免范围错误；A3/A4/A9 判据文本需修正 | ✅ **已采纳**：A13 改双审（见 BLK-2）；A3 改「**标签↔条款名绑定一致**」（**删掉「条款正文逐字等价」** —— ADR-099 表行与 ADR-098 bullet 文字本就不逐字相同）；A4 明确插入位置（`**V4 …**：` 之后）+ **V5 只标 Amends ⑤** + checkbox 行数断言；A9 补 `ADR-094:308` 落点 + **删掉「或显式声明」放水分支** |
| **HI-11** | N-1/A8 写入错误对比数字（注释提及当调用数）；G-6 落点 `D2d` 编号错位；第二份 A5/A7/A8 恒红/恒绿/串稿 | ✅ **已采纳**：N-1/A8 **只写 `test_ch_cpu.cpp` 的 `DUAL_BACKEND_TEST_PAIR(` 调用数 = 0**（对比数字移出 ADR 正文，防漂移）；G-6 落点改 **ADR-092 D2「跨族转换」条（`:128`）** 并注明「既有 `ADR-096:201` 误称其为 D2d」；第二份 A5 删串话与伪因果 · A7 按实际延后条数 · A8 删「从 git diff 看手写」的伪判据 |
| **HI-12** | A5 / A14 的引用精度 | ✅ **已采纳**：A5 改为「与 `.rddf/checks/examples-rtl-sim-targets.tsv` 的 `# REGISTERED_SOC:` 锚点**及** `kind=soc` 实际数据行数一致」+ 跑 `verify_examples_rtl_sim_coverage.sh`；A14 的零 diff 写明相对 `<本批基线 SHA>` |
| **HI-13**（主会话追加） | **A6 的 `git diff` 命令有两个 `--`** ⇒ pathspec 只允许一个 ⇒ 排除失效 ⇒ 判据假红 | ✅ **已采纳**：改 `':(exclude)'` 形态（并实测通过）；oracle 追加的「放弃例外清单法」进一步简化了本条 |
| **HI-14**（主会话追加） | **A11 的「每个 hunk」粒度会漏判**（hunk 头不含内容）；`re.match`/`re.search` 未定义 | ✅ **已采纳**：改为「行」粒度；oracle 追加的「文件 + 改前行锚」方案**彻底弃用正则** |
| **HI-15**（主会话追加） | **本稿自身新增 3 条 `deferral-registration` WARNING**（doctor 逐行判定：小节标题也会触发） | ✅ **已采纳**：标题改「延后项登记」· 描述性引用改措辞 · 保留的原文引用**同行补目标标记** · **实测 doctor 11 → 4（纯基线）** ⇒ A7「不新增计数」真成立 |
| **HI-16**（主会话追加） | **A12 的路径提取正则实测有效**：基线缺失路径清单 ⇒ 即 G-1a / G-3b / G-4b / G-8 的可机判工作清单 | ✅ **已采纳**：写入 A12；⚠️ **基线数字已于 oracle 第 3 轮按 ADR-083 / ADR-077 纳入后复算更新（= 6 个不同缺失路径字符串 / 9 行发生位置）⇒ 以 A12 当前口径为准** 的基线数据（修复后 MUST 由 **6 MISSING → 0**） |

## 架构依据

2026-12-28 对 ADR-092 ~ ADR-102（11 篇，全部 Accepted）做治理审查。结论：**决策链闭合、无 BLOCKER**（critic `APPROVE_WITH_CONDITIONS` / `mergeable: yes`），实施落地大面积成立（13 个关键护栏实跑全 PASS、12 协议适配器 + 12 示例 + 6 族 60 个编译负例 TU 齐备）。但暴露 **5 条载体在 `docs/adr/**` 的 SHOULD_FIX** 与 **4 条 NIT**（原始编号与闭环账本见 `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md`）。

根因不是「实现违约」，而是**决策文档在多 change 并行推进后失去了可追溯性与可执行性**：

1. **溯源链断裂**（SF-1）：ADR-092 ~ ADR-099 共 **8 篇 / 9 处指针**的「关联 change」仍指向**未归档路径**或**仍写「backlog 尚未立项」** ⇒ 3 处 AC 映射永远停在「待回填」⇒ **ADR 与实施之间失去可验收的绑定**。⚠️ **工作量实测**：5 篇的 AC 映射**本就存在且形态正确**（092/093 的 `A2a`–`A2d` 子编号 · 095 的 `AC-8`–`AC-11` · 096 的 `A1`–`A8`（change 侧标题与 ADR 的 `V1`–`V8` **逐字同标题**）· 097 的 `A1`–`A6`）⇒ ⇒ **G-1 必须拆成 G-1a（9 处指针改写 · 机械）与 G-1b（3 处映射裁决 · 判断）**。
2. **跨文档编号互换**（SF-3）：ADR-099 Amends 表的 ②/③ 与 ADR-098 dated addendum 的标签**指向相反条款**（内容等价）⇒ 按编号追溯会指错条目。
3. **正文与 dated addendum 脱钩**（SF-4）：ADR-098 §5 V4/V5 仍是 amend 前措辞，修订只落在文末 dated addendum 且正文**无 ⚠️ 指针** ⇒ ADR-098 §5 正是**验收判据段** ⇒ 被取代的判据留在原地 = 一份会误导实施的验收清单。
4. **判据无条件 ⇒ 恒红**（SF-5）：ADR-099 的 D1 / D7 ② / V1 / V6 无条件写「两个 SoC 级根」「`REGISTERED_SOC` 2 → 4」，而 full 档**已登记为分期延后** ⇒ 在 full 落地前这些判据**恒不成立** ⇒ 无法区分「分期延后」与「静默未做」。⚠️ **定性 = 验收范围收窄（实质变更）** ⇒ 走 dated addendum + **oracle → critic 双审**。
5. **保护面零 diff 判据口径不可持续**（SF-6）：ADR-096 D1/V1 用「基线 `83380118` → HEAD」口径断言零 diff ⇒ 实测该区间已有 **10 个文件**非空（9 个是后续 change 的合法改动）⇒ **不是违约，是判据口径缺陷**。⚠️ **且该判据在 CI 里零命中**（`grep -rn '83380118' scripts/ .github/ tests/` = 0）⇒ 它不是常驻门禁，但**任何执行者手工核对 V1 都会撞上**（浮动 HEAD ⇒ 必然失败）⇒ 仍需改口径（照 ADR-094 §7.2 的**时效口径**改写）。

## 范围

- **In Scope**（**载体 = `docs/adr/**`（13 篇 = `ADR-092`~`ADR-102` 11 篇 + `ADR-077` + `ADR-083`）**）：

  | # | 修复项 | 落点（**文件 + 改前原文锚**） | 性质 |
  |---|---|---|---|
  | **G-1a** | **8 篇 / 9 处「关联 change」指针改写** | 8 篇的 `- **关联 change**:` 字段行 + ADR-094 的 `backlog:` 指针 | 机械 |
  | **G-1b** | **3 处「AC 映射」回填**（子项级三态） | ADR-094 / ADR-098 / ADR-099 的 `- **AC 映射**:` 字段行 | 判断 |
  | **G-2** | **Amends ②/③ 标签统一**（改 ADR-098 对齐 ADR-099） | `ADR-098:210` · `ADR-098:211` | 编号互换 |
  | **G-3** | **ADR-098 §5 V4/V5 行内联指针** | `ADR-098:196` · `ADR-098:197` | 正文指针 |
  | **G-3b** | **ADR-098 dated addendum 块的失效 change 路径修正** | `ADR-098:207` | 路径（**A3 互斥的解**） |
  | **G-4** | **ADR-099 full 档分期限定 + `REGISTERED_SOC` 起点改写** | ⚠️ **两类落点形态不同，不得混写**：**① 判据行改写（Verification checkbox 正文）** = `V1⑤`（`:243`）· `V6`（`:248`）——**只有这 2 个 checkbox 行**的**判据本体**被改写；**② 决策行 / 元数据行** = D1（`:86`）· D7 ②（`:159`）· D7 ⑫（`:169`）· D7 ⑬（`:170`）· D7 ⑯（`:173`）· Amends ⑥ 行（`:16`）—— **原决策文字逐字保留**（D1 的「两个 SoC 级根」仍是**目标态**，不是首期判据）· 只在**标签 / 句末插入 `⚠️` dated 导航指针**（与 G-3 同类**读者导航** · 指向文末 dated 段）⇒ ⇒ **本批不得写成「原文逐字不改」**（行内指针本身是对该行的追加 ⇒ 那是**导航**、不是**判据本体**改动） | **验收范围收窄 ⇒ 实质变更**（两类落点均须 oracle → critic 双审） |
  | **G-4b** | **ADR-077 侧同步**（`ChRiscvFullSocTop` 延后说明）**+ `:393` 的失效 change 路径修正** | `ADR-077:393`（路径修正 · A3 的第 8 行）+ `ADR-077:388-393`（dated 补充） | dated 补充 + 路径 |
  | **G-5** | **ADR-096 保护面零 diff 判据改口径**（ADR-094 §7.2 时效口径） | `ADR-096:32`（D1）· `ADR-096:220`（V1） | 判据口径 |
  | **G-6** | **ADR-092 跨族桥接延后已解除的 dated 指针** | `ADR-092:128`（D2「跨族转换」条 · ⚠️ **不称 D2d** —— ADR-092 选项表的 `D2d` = 「物理表示」） | 指针回填 |
  | **N-1** | ADR-096 D5 L5 双后端归位状态标注 | `ADR-096:100`（D5 表 L5 行） | 状态标注 |
  | **N-2** | ADR-094 §7.1 两项自登记残留收口 | `ADR-094:42`（D1）· `ADR-094:308`（§7.1）· `ADR-094:400` 附近的 V10 | 术语 + 锚点 |
  | **N-3** | ADR-101 选项⑧ 补行号 | `ADR-101:195` | 格式 |
  | **N-4** | `REGISTERED_SOC` 起点歧义 | 已并入 G-4 | 措辞 |
  | **G-8**（裁定依据 = `.rddf/reviews/adr-099-address-map-r1-adjudication-2026-12-28.md` §5 取代段）| **ADR-083 dated 修订**：P2′ 符号清单「4 组」→ **新增第 5 组**（`ch::ch_cpu::kToHostAddr`）· `normalize()` 的命名空间归一 · **探针取值源在「库层内」扩展**（探针新增 `include/ch-cpu/riscv/rv32i_mem_map.h` 的 `kToHostAddr` 取值 ⇒ **库层内扩展**，**禁**扩为装配层取值源 · **禁** include 扩到 `examples/` 整体）· **同批原地修正 `ADR-083:27` 的失效 change 路径**（走 A5② 的 ⑩ 锚点） | `docs/adr/ADR-083-axi-address-map-single-truth-closure.md`（新增 dated 段） | **契约扩展（实质）⇒ 双审** |
  | **G-9** | **ADR-099 D1 窗口几何归属澄清**：三个 SoC 窗口 base/size 是 **SoC 产品形态的载体** ⇒ 归属**装配层**（`examples/ch-riscv-soc-common/`）⇒ **不是库层表** ⇒ 且**不得**下沉到 `ch-dev`（D4「通用性原则」明确排除） | `docs/adr/ADR-099-...md` D1 段（dated 补充） | 归属澄清 |
  | **G-10**（裁定依据同上）| **ADR-099 D7 ⑩ 口径修订**：「登记」明确为「**在 `address-map-sites.tsv` 头部盲区台账具名登记亦算登记**（并注明取值由既有 SoC 端到端 / 窗口几何判据守护）」⇒ 使第二份的 **R2 支**（三个窗口 base）可闭合 | `docs/adr/ADR-099-...md` D7 ⑩（dated 补充） | 口径澄清 |

- **G-1a 的逐条落点（8 篇 / 9 处指针 · 全部已核实存在）**：

  | ADR | 现值（`- **关联 change**:` 字段行） | 应改为 |
  |---|---|---|
  | ADR-092 | `openspec/changes/generic-interconnect-architecture-2026-12/`（P0；P1/P2 另立 change —— 原文 · 本稿改写见 G-1a · 另案（已登记：adr-092-102-governance-alignment-2026-12）） | `openspec/changes/archive/2026-12-18-generic-interconnect-architecture-2026-12/`（已归档） |
  | ADR-093 | 同上 | 同上 |
  | ADR-094 | ① `openspec/changes/interconnect-real-protocol-adapters-and-examples/`（已立项）② `backlog: axi4-legacy-retirement-2026-12`（未立项） | ① `openspec/changes/archive/2026-12-19-interconnect-real-protocol-adapters-and-examples/` ② `openspec/changes/archive/2026-12-26-axi4-legacy-retirement-2026-12/` |
  | ADR-095 | `openspec/changes/interconnect-real-protocol-adapters-and-examples/`（已立项） | `openspec/changes/archive/2026-12-19-interconnect-real-protocol-adapters-and-examples/` |
  | ADR-096 | `openspec/changes/ch-cpu-stream-native-2026-12/` | `openspec/changes/archive/2026-12-20-ch-cpu-stream-native-2026-12/` **+ gap-closure**：`openspec/changes/archive/2026-12-21-ch-cpu-stream-native-gap-closure-2026-12/`（引 ADR-096 V3/V7 子项） |
  | ADR-097 | `openspec/changes/ch-cpu-isa-independent-core-2026-12/`（**草案**） | `openspec/changes/archive/2026-12-21-ch-cpu-isa-independent-core-2026-12/`（**去「（草案）」**） |
  | ADR-098 | `backlog: ch-cache-and-ch-riscv-soc-2026-12`（尚未立项） | **5 个**归档 change：`archive/2026-12-22-ch-cache-stream-native-2026-12/` · `archive/2026-12-22-ch-cpu-mem-bridge-2026-12/` · `archive/2026-12-24-ch-riscv-mini-soc-2026-12/` · **gap-closure** `archive/2026-12-22-ch-cache-test-gap-closure-2026-12/`（引 ADR-098 D1/D5/V1/V3）· `archive/2026-12-23-ch-cpu-test-gap-closure/`（引 ADR-098 D2/V2） |
  | ADR-099 | `backlog: ch-riscv-soc-product-shape-2026-12`（尚未立项） | `openspec/changes/archive/2026-12-24-ch-riscv-soc-product-shape-2026-12/` **+ mini 回写记录指针** `openspec/changes/archive/2026-12-24-ch-riscv-mini-soc-2026-12/` |

- **Out of Scope**:
  - **ADR 正文之外的任何载体**（`.rddf/checks/**` · `scripts/**` · `tests/**` · `src/**` · `include/**`）⇒ **本稿零改动**。
  - **ADR-099 D7 ⑩ 地址常量登记的「实现」** ⇒ 归 `interconnect-address-map-sites-registration-2026-12`（builder 侧）⇒ **但其两处 dated 修订（G-8 / G-10）由本稿执行**（architect 落笔）⇒ 第二份的 P0 前置由本稿交付（见 §上游依赖 ①）。
  - **ADR 决策内容变更**（Option 结论 / 取舍理由）⇒ 本稿只改**措辞 / 编号 / 指针 / 判据口径 / 验收范围限定** ⇒ **G-4 因属「验收范围收窄（实质变更）」⇒ oracle → critic 双审**；其余项**同批 patch 一并双审**（不整批豁免 —— `build.md:593` 的豁免要求「不增删 bullet / 不改表格行 / 不动 Verification 章」，本批改的正是这些 ⇒ 不满足豁免）。
  - **full SoC 档位的实现** ⇒ 归既有 improvement `ch-riscv-full-soc-2026-12`（`approved（待 builder P0）`）⇒ 本稿**只登记分期事实 + 定义撤销触发点**。
  - **ADR-096 D5 L5 的双后端归位本身** ⇒ 延后登记（`另案（backlog：ch-cpu-dual-backend-parity-2026-12）`）⇒ 本稿只做**状态标注**。
  - **既有 AC 映射的「顺带纠错」** ⇒ 本稿**不擅自改** ⇒ 若顺带发现，**另记**（落点见 A7）。

## Why

11 篇 ADR 是本仓「通用可插拔互连」产品线的**唯一架构权威载体**，其下已有 6+ 个归档 change、2 个待立项 improvement、13 条常驻护栏、两张字段登记表、10 个 capability spec。体量越大，权威载体与实施事实之间的**漂移**就越贵。

三条独立通道交叉验证后确认：**决策本身是对的**（无 BLOCKER、无自相矛盾、无与已签批 ADR 冲突），**实现也是对的**（护栏实跑全绿）。唯一的失效面是**文档自身的可执行性**：

- **G-1（溯源）**：验收时无法从 ADR 找到「这次改动要满足哪条 AC」⇒ ADR 的 Verification 段退化为装饰。
- **G-2 / G-3（可追溯 / 可读）**：编号互换 + 正文无指针 ⇒ 按编号或按阅读顺序都会拿到**已被取代的规格** —— ADR-098 §5 V4/V5 正是**验收判据段**。
- **G-4（判据修订 R-2）**：判据无条件 ⇒ 在 full 落地前**恒不成立 ⇒ 无法勾选** ⇒ 「分期延后」与「静默未做」不可区分 ⇒ 违反 Zero-Debt 的「如实登记」纪律。
- **G-5（可持续）**：判据用「基线 → 浮动 HEAD」⇒ 任何后续 change 合法改动都会让它再次不成立 ⇒ **恒红的判据等于没有判据**。

为什么是**现在**：① 这批修复**零实现依赖**（全部是文档面），不占实现带宽；② 它们是**后续 2 个待立项 improvement 的上游**（full-soc / multiprotocol 会引用 ADR-098/099 的 V 面 ⇒ 判据不修则那两份的 AC 继承一个恒红项）；③ 根 `AGENTS.md` 逼近体积上限 ⇒ 文档面债不清理会持续挤占后续变更的上下文预算。

## What Changes

- **G-1a（指针改写 · 机械）**：按上表逐处把「关联 change」改指 `openspec/changes/archive/<date>-<name>/` 路径（**8 篇 / 9 处**）⇒ 路径必须**实际存在**（`test -e` 逐条可验）⇒ ⇒ **A3 的基线（6 个不同缺失路径字符串 / 9 行发生位置）见 A3 ⇒ 修复后 MUST 为 0**。
- **G-1b（映射回填 · 子项级三态 · oracle HI-8）**：对 ADR-094 的 V8–V11、ADR-098 的 V1–V7、ADR-099 的 V1–V7 **逐个 V 子项**建立映射，产出**证据表**（列：V + 子项号 | 承接形态 | 承接方全名 | AC 编号 | AC 条目首行原文片段 | proposal 行号）：
  - **形态 ①** = 已被**归档 change** 的某条 AC 覆盖 ⇒ 记 `change全名/AC-id` + 该 AC 首行原文片段 + proposal 行号；
  - **形态 ②** = 已被 **approved improvement** 覆盖但其 change 未 P0 ⇒ 记 `improvement <slug>` + 该 improvement 的 `## Acceptance` 条目编号 + 「**change AC 待 P0 后回填**」；
  - **形态 ③** = **连既有 improvement 的 A 都不覆盖** ⇒ 记「暂缺（未承接）」+ 延后登记（`另案（backlog：<slug>）`）。
  - ⚠️ **AC 编号形态不统一**：`A1` / `A2a`–`A2d` / `A9`（092/093 对应 change）· `AC-1`–`AC-11`（094/095）· `A1`–`A8`（096/097）· **098 的 5 个 change 各自**都有 `A1`–`A8` ⇒ ⇒ **AC 编号 MUST 带承接方全名限定**。
  - ⚠️ **验收标准段名未统一**（`## Acceptance` / `## 验收标准` / `## Acceptance Criteria`）⇒ ⇒ **执行前 MUST 逐一核实**每个来源 proposal 的实际段名，**不得假设统一**。
  - ⚠️ **证据表落点** = 本 change 的 `design.md` 附录 + **主审账本 §7**（`.rddf/reviews/adr-092-102-governance-review-2026-12-28.md`）：`- **AC 映射**:` 字段行只写**精简指针** `V…→承接方/AC-id`（+ 子项级三态标记）+ 「**AC 标题与 proposal 行号见 §7.6 索引 · 逐条取证见 §7.3**」⇒ ⇒ **字段行不内联 AC 条目首行原文与行号**（那两项在 §7.6 索引里，避免字段行超长与双份真相）。
  - ⚠️ **不修订「ADR 完成标志第 4 条」**：该条原文为「关联 change **已落库或已登记**」⇒ 「approved improvement 已承接但 change 未 P0」**恰好满足「已登记」分支** ⇒ 合规状态 ⇒ ⇒ **不修**（避免下游误以为该条有缺陷）。
- **G-2（编号统一）**：ADR-099:12-13 与 ADR-098:210-211 的 ②/③ 标签指向相反条款 ⇒ **统一一侧**（改 **ADR-098** 的标签以对齐 ADR-099 的 Amends 表 —— ADR-099 是**上位**修订文档，其编号为准）⇒ **不改任何条款内容**。
  - ⚠️ **历史引用面**：**归档 change 与历史 review 文件为历史记录，不回改**（只允许在 ADR 既有 review 文件**末尾追加**本批记录）；`ADR-099:80`（「对 ADR-098 D2 的适用范围修订见 Amends ③」）在 ADR-099 表不动的前提下**本就正确** ⇒ **不改**。
- **G-3（行内联指针）**：`ADR-098:196`（V4）与 `:197`（V5）在**同一 `- [ ]` 行内**、**紧跟 `**V4 …**：` / `**V5 …**：` 前缀之后**插入 ⚠️ 片段 ⇒ **保持 `- [ ]` 行首不动**（不新增行 · 不改 checkbox 行数）⇒ V4 标「Amends ④/⑤」· **V5 只标「Amends ⑤」**。
- **G-3b（dated addendum 块的失效路径）**：`ADR-098:207` 的 dated addendum 块引用 `openspec/changes/ch-riscv-mini-soc-2026-12/`（已随归档消失）⇒ **一并改指 archive 路径** ⇒ ⇒ **这是 A3 与 A5 互斥的解**（A3 断言「全部提取路径存在」必须包含此处被修正）。
- **G-4（判据修订 R-2 · 验收范围收窄 · dated addendum）**：⚠️ **落点形态先定（两类，不得混写）**：
  - **① 判据行改写 = 只有 ADR-099 的 `V1⑤` 与 `V6` 两个 Verification checkbox 的正文**（加「**首期仅 mini 档**；full 档随 `ch-riscv-full-soc-2026-12`（approved · 待 builder P0）落地后补齐」）。
  - **② 决策行 / 元数据行 = D1 / D7 ② / D7 ⑫ / D7 ⑬ / D7 ⑯ / Amends ⑥ —— 原决策文字逐字保留**（D1 的「两个 SoC 级根」仍是目标态，不是首期判据）· 只在**标签 / 句末插入 `⚠️` dated 导航指针**（与 G-3 同类**读者导航** · 指向文末 dated 段）⇒ ⇒ 限定语本体只在**文末 dated addendum** 记录（写明「首期（mini）验收范围」+ 未闭合子项清单 + 撤销触发点）⇒ ⇒ **不得**把这 6 处写成「原文逐字不改」（行内指针是**追加**，但**不是判据本体改动**）。
  ⇒ 两类落点共附**未闭合子项清单（逐项对应 V 编号 + 子项号 → 当前缺口 → 承接方 → 撤销触发条件）** + 承接 owner + 撤销触发点；**首期（mini）判据断言 `REGISTERED_SOC == 3`**（当前锚点实测 = 3）⇒ ⚠️ **「3 → 4」仅是 full 批次落地时的增量描述，不是 mini 期的判据右端**（mini 期写 `3→4` ⇒ 右端 4 在 mini 期仍不成立 ⇒ 又造恒红）。
  - ⚠️ **V1⑤ 的口径**：「两个产品顶层头」在 full 未落地期间**不成立** ⇒ 须写明「full 产品顶层头存在时比对双顶层；未落地期间仅核 mini 顶层并核 `MemMappedCore<` 唯一性」（与 `scripts/verify_ch_riscv_soc_structure.sh:176-178,191` 现行 `if not tf.is_file(): continue` 跳过行为一致）。
  - ⚠️ **不得是软话术**：限定语 MUST 逐条点名「哪几条 V 子项尚未满足、由谁在何时补齐」⇒ 否则会被读成「把恒红判据糊过去」。
  - ⚠️ **撤销触发点必须落到 AC**：`ch-riscv-full-soc-2026-12` 的 **A9**（已于 2026-12-28 由 planner 补入）= 「本 change 归档**同批**以 dated addendum 撤销 ADR-099 的『首期仅 mini』限定 + 恢复 `REGISTERED_SOC` 终态表述 + 逐项核销未闭合子项清单」⇒ ⇒ **撤销不再空挂**。
- **G-4b（ADR-077 同步）**：`ADR-077:388-393` 追加 dated 补充，说明 `ChRiscvFullSocTop` **未随 2026-12-24 的 mini 批纳入枚举**、随 full 档落地增补 ⇒ ⇒ **Amends ⑥ 两侧同步**（消除「只改了 ADR-099 一侧」的不对称）。
- **G-5（判据修订 R-1 · 文本核验口径澄清 · 对齐 ADR-094 §7.2 已签批时效口径）**：ADR-096 **V1（`:220`）** 的保护面零 diff 承诺改写为（**D1 `:32` 的同口径表述原文保留** · **理由见 §判据修订与状态标注清单 R-1**）：
  - 该承诺是 **ADR-096 关联 change `ch-cpu-stream-native-2026-12`（及其直接收口 change）自身实施/验收期的历史承诺**，**相对其实施基线核验** ⇒ ⇒ **这正是 ADR-094 §7.2（`:376-378`）已签批的口径**（该条明文「限**自身 change 的实施 / 验收范围** · 不被后续 change 继承 · 不授予新例外」）⇒ ⇒ **本修订只把右端点钉死，不扩大也不缩小既有义务**；
  - **右端点钉死为固定双端点**：`git diff 83380118 86faeed3 -- include/cpu include/axi4 include/interconnect src include/chlib include/core include/bundle include/utils`（实施基线 → 实施终点，**实测为空**）⇒ ⇒ **禁止**单 commit `git diff <base>`（比的是工作区）· **禁止**拿 HEAD 或后续 change 的基线作右端点；
  - **不被后续 change 继承**，**也不授予后续 change 修改这些路径的许可**；
  - 后续触碰这些路径的 change **按 ADR-094 §7.2 在各自 proposal/design 声明自己的 protected diff**（基准 = 各自实施起点 commit）；
  - 长期机器守护锚定常驻护栏 `verify_ch_cpu_no_cpu_dep.sh` 与各 change 自身 protected-diff 门；
  - **10 文件归因表只作为「修订原因举证」写入 dated addendum**（供读者理解为何改口径），**不作判据排除项**；⚠️ **数字更正（2026-12-28 实测）**：`83380118..86faeed3` 保护面 diff = **空**，而 `83380118..HEAD` 保护面 **10 个文件**非空 ⇒ ⇒ **10 个全部**是 `86faeed3` **之后**的改动（**不是**「10 个中 9 个」）。
- **G-6（指针回填）**：ADR-092 D2「跨族转换」条（`:128`）加 dated addendum，指向 ADR-098 的 `ChCpuMemBridge` 落地 ⇒ **不新增决策**，只把「延后」改为「已由 ADR-098 承接并落地」。⚠️ **落点不称 `D2d`** —— ADR-092 选项表的 `D2d` = 「物理表示」；且**不声称** `ADR-098:12` 已反向引用它（该行只提 ADR-093 V8 / ADR-094 D3）⇒ 由 ADR-092 **自行**追加。⚠️ `ADR-092:219` 的「跨族桥接不在首期验收」**不必改**（首期 = ch-cpu 首期，`ChCpuMemBridge` 属 ADR-098 的后续批次 ⇒ 该句仍成立）⇒ **须在 dated addendum 写明此理由**，防执行者误改。
- **N-1（状态标注）**：ADR-096 D5 L5 加「归位条件（`add_dual_backend_test` + `verilator_e2e` 标签）**至今未兑现**（**2026-12-28 实测** `tests/test_ch_cpu.cpp` 的 `DUAL_BACKEND_TEST_PAIR(` 调用数 = **0**）」⇒ **只写这一个必要事实**（对比数字不进 ADR 正文，防漂移）。
- **N-2（ADR-094 残留）**：① `ADR-094:42`（D1）与 `ADR-094:308`（§7.1）的「标记弃用」字样 → 与元数据 §7.1「公开弃用 + 就绪矩阵」**两处一起**统一为「公开弃用」；② §7.1 表 #1 的测试文件清单与 V10 的最小锚点集**取齐**（把 `test_axi_lite_verilator_e2e.cpp` 纳入覆盖说明）⇒ **无「或显式声明」的放水分支**。
- **N-3（格式）**：ADR-101 选项⑧（`:195`）补 `ADR-100:154-162` 行号引用（对象已核实 = ADR-100 表 2「反向禁止」）。

## 判据修订与状态标注清单（**3 条修订条目 = 2 条判据修订（R-1 / R-2）+ 1 条状态标注（R-3）** · 用户 2026-12-28 语义澄清：判据 = 勾选清单，代码满足才能打勾）

> **判定原则**：**ADR 的 Verification 段是「勾选清单」** —— 每条判据只有在**代码实际满足**时才可打勾；判据**内容**（要检查什么）属已签批决策，**不因执行困难而改写**；只有在「判据不可执行 / 与其它已签批 ADR 矛盾 / 与实施事实不符」三种情形下才修订，且**必须逐条给出理由**。
> ⇒ 经审查，11 篇共 **94 条**判据中**仅 2 条判据本体被修订**（R-1 / R-2）；**另 1 条为状态标注**（R-3 · 背景陈述的时效修正 · 落点 `ADR-092:128` · **该处是决策表行、不是 Verification checkbox ⇒ 不占用 94 条分母**）；其余 **92 条**判据**内容零改动**，处置方式是**验收收口**（打勾 / 标注未满足原因）或**元数据 / 状态 / 导航**修正。

> ⚠️ **两个「3」不是同一个 3（必须解耦读）**：
> - **「3 条修订条目」** = 本表的**行数**（R-1 / R-2 / R-3）⇒ 三行的**类型不同**：R-1 / R-2 = **判据修订**（判据本体被改）· R-3 = **状态标注**（事实性陈述的时效修正 · 原文保留）。
> - **「3 个 checkbox 行」** = 承载修订后判据本体的 **Verification checkbox 行**（`ADR-096` V1 · `ADR-099` V1 · `ADR-099` V6）⇒ **与上表的行集合不是一一对应**：R-1 覆盖 **1** 行 + R-2 覆盖 **2** 行 = **3** 行 · **R-3 覆盖 0 行**。
> - ⇒ ⇒ **不得**把「3 条修订条目」与「3 个 checkbox 行」当作同一个集合来核覆盖。

| # | 类型 | 判据（文件 · 位置） | 现状 | 修订后 | 修订理由 |
|---|---|---|---|---|---|
| **R-1** | **判据修订**（**文本核验口径澄清** · 非范围收窄） | **ADR-096** V1「以基线 `83380118` 为基准 … diff 为空」（D1 `:32` 的同口径表述**原文保留**） | **右端点未钉死** ⇒ 可被读成「对浮动 HEAD 的永久断言」 | 「**固定双端点**核验 `git diff 83380118 86faeed3 -- <保护路径>`（该 change 实施基线 → 实施终点）+ 长期守护归常驻护栏 `verify_ch_cpu_no_cpu_dep.sh`」 | ① **该判据不由任何 CI 门执行**（`grep -rn '83380118' scripts/ .github/ tests/` = **0 命中**）⇒ 属**一次性历史承诺**而非常驻门禁；② **右端点未钉死 ⇒ 存在「浮动 HEAD 永久断言」的读法** ⇒ 该读法在多 change 并行推进下**必然失败**（实测 `83380118..86faeed3` 保护面 diff = **空**；`83380118..HEAD` 保护面 **10 个文件**非空 ⇒ **10 个全部**是 `86faeed3` 之后的改动）⇒ ⇒ **恒红的判据无法勾选**；③ **性质 = 文本核验口径修订（口径澄清 · 非范围收窄）**：修订只把右端点**钉死为固定双端点**，**不扩大也不缩小** **ADR-094 §7.2**（`:376-378`）**已签批**的实施期义务（该条本就明文「这类 protected diff 限**自身 change 的实施 / 验收范围** · 不被后续 change 继承 · 不授予新例外」）⇒ ⇒ **既不扩大也不缩小既有义务**；④ **同族处理**：`ADR-092` V4 / `ADR-093` V7 / `ADR-094` V3 **未改判据本体**，按同一实施期承诺**直接打勾**；⑤ **仍须 dated addendum + oracle → critic 双审**（本批改的是 **Verification 段文本** ⇒ 不满足 `build.md:593` 的豁免条件）；⑥ **不新增决策**（D1 的保护面清单与范围一字未动）。 |
| **R-2** | **判据修订** | **ADR-099** V1⑤ · V6 · D7②（两个 SoC 级根 / 每个 SoC 级根恰好一行 / `REGISTERED_SOC` 2→4） | 无条件要求 4 行 | 「**首期仅 mini**；full 档随 `ch-riscv-full-soc-2026-12` 落地后补齐」 | ① full 档**已正式登记为分期延后**（状态 `approved（待 builder P0）`，其 `:50` 自认覆盖 ADR-098 V4/V6/V7 的 full 部分）⇒ ⇒ 判据**无条件** ⇒ full 落地前**恒不成立、无法勾选**；② 无条件判据无法区分「按计划分期」与「静默未做」⇒ 违反 Zero-Debt 的「如实登记」纪律；③ **核验区间被收窄（如实登记 · 不是纯措辞改写）**：修订后首期只核「**mini** 档恰好一行 + `REGISTERED_SOC` == 3」⇒ ⇒ **full 档的核验义务被移出首期**（原判据要求的「两个 SoC 级根 / 4 行」不再在首期核）；④ 性质 = **验收范围收窄（实质变更）** ⇒ **须 dated addendum + oracle → critic 双审**。 |
| **R-3** | **状态标注**（**不属判据修订**） | **ADR-092** D2「跨族转换…首期无桥接消费者 ⇒ 只保留禁止隐式跨族连接…**延后另立 ADR**」（`:128`） | 写「延后」 | 「**已由 ADR-098 承接并落地**（`ChCpuMemBridge`）」+ 注明 ADR-098:12 的反向引用 | ① 该前提**已被满足**（`include/ch-cpu/core/mem_bridge.h` + 字段契约表 29 行 + `test_ch_cpu_mem_bridge` 双后端验收通过）⇒ 继续写「延后」= **与实施事实不符**；② 它**不是判据**而是**背景陈述** ⇒ 处置形态 = **状态标注（dated 注记）** ⇒ **原文逐字保留**（照仓内 `ADR-092:42,50` 的 dated 体例）⇒ ⇒ **不占用 94 条分母**、**不计入 2 条判据修订**；③ **不改任何决策条款**（跨族桥接仍只开放 CPU-profile ↔ MemMapped 单拍这一条）。 |

### 不属「判据修订」的其余处置（**判据内容零改动**）

| 类别 | 条目 | 处置 |
|---|---|---|
| **验收收口（主体工作量）** | 11 篇 **94 条**判据的勾选状态 | 逐条核对代码 + 已落盘的 12 份验收报告（`.rddf/reviews/<change>-verify.md`）⇒ 满足者**打勾 `- [x]`**（须带命令 / ctest target 证据，**不得**凭「change 已归档」推断）⇒ 未满足者**保持未勾 + 逐条标注真实原因**（分期 / 未实施 / 已知缺口） |
| **元数据** | G-1a 关联 change 指针（8 篇 / 9 处）· G-1b AC 映射回填（3 篇 / 子项级三态） | 字段行改写 + 证据表（**不得**臆造编号；无承接者转延后登记） |
| **编号 / 术语 / 格式** | G-2 Amends ②③ 标签互换 · N-2 「标记弃用」术语 + V10 锚点取齐 · N-3 行号引用 | 逐处定点修正，**不动判据内容** |
| **读者导航** | G-3 ADR-098 V4/V5 | 加**导航片段**（告知这两条已被 ADR-099 Amends ④/⑤ 改写）⇒ **不改判据内容、不改 checkbox 行数** |
| **状态标注** | N-1 ADR-096 D5 L5 归位条件未兑现 | 加实测标注（只写 `test_ch_cpu.cpp` 的双后端配对数 = 0） |
| **architect 契约扩展** | G-8 ADR-083 · G-9 ADR-099 D1 · G-10 ADR-099 D7 ⑩ | 3 处 dated（**新决策** ⇒ 双审） |
| **实施缺口** | ADR-099 D7 ⑩ 地址常量登记 | 判据写得清楚 ⇒ 是**未履行** ⇒ 第二份 R1-a / R2 落地（**不改判据**） |

## 关键场景

- **GIVEN** 任一已签批 ADR 的 Verification 段存在一条**判据** · **WHEN** 实施完成并有可复现证据（命令 / ctest target / 已落盘的验收报告） · **THEN** 该判据被打勾 `- [x]` 并附证据出处 ⇒ ⇒ **未打勾 ⇒ 未满足**（不得凭「change 已归档」推断）。
- **GIVEN** 某条判据**无法执行**（如浮动基线恒红）或**与其它已签批 ADR 矛盾** · **WHEN** 审查该判据 · **THEN** 才修订判据，且**必须逐条给出理由** ⇒ ⇒ 本稿**判据修订仅 2 条**（§判据修订与状态标注清单 R-1 / R-2）· **另 1 条为状态标注**（R-3 · 背景陈述的时效修正 · 落点 `ADR-092:128` · 非 Verification checkbox）⇒ 其余 **92 条判据内容零改动**。
- **GIVEN** 某条判据对应的实现**按计划分期延后**（有具名 improvement / change 承接） · **WHEN** 收口该判据 · **THEN** 保持未勾 + **逐条标注真实原因** ⇒ ⇒ 不得为「看起来已完成」而打勾。
- **GIVEN** 用户问「这批 ADR 的判据到底做完了没有」 · **WHEN** 查本稿的验收报告 · **THEN** 能逐条看到每条判据的**最终状态 + 证据或未满足原因** ⇒ ⇒ 而非只看 change 是否归档。

## Acceptance

> **执行前置**：本批由 **architect session** 落笔（见「执行机制」）。**基线 SHA 由派发/执行前记录**（`<BASE>` 占位，执行时填入实测值并写入验收报告）⇒ **所有 diff 判据 MUST 以 `<BASE>` 为左端点**，**不得**用浮动 HEAD。

- [ ] **A1（验收收口 · 逐条核对 + 勾选 · 用户 2026-12-28 语义澄清后的核心判据）** 对本稿涉及的 **11 篇 ADR 的 Verification 段全部 94 条判据**（ADR-092 7 · 093 8 · 094 11 · 095 6 · 096 8 · 097 6 · 098 8 · 099 8 · 100 8 · 101 10 · 102 14）逐条执行：
  ① **代码满足 ⇒ 打勾 `- [x]`** ⇒ 证据 = 可复现命令或 ctest target 名（**优先引用该 V 子项映射到的 change / improvement 的验收报告**：`.rddf/reviews/<change>-verify.md`）⇒ **不得**凭「change 已归档」推断（归档 ≠ 判据满足）⇒ ⚠️ **多报告核对规则**：同一 V 子项有多份关联验收报告（主 change + `gap-closure` / `test-gap-closure`）时 ⇒ **按时间序核对全部相关报告 + 当前代码** ⇒ **既不得只凭首份报告的 `partial` 判未满足**，**也不得只凭归档判满足**；⚠️ **历史零 diff 判据的取证规则**：核验区间 = 该判据所属 change 的**实施基线 commit → 实施终点 commit**，命令一律 `git diff <c1> <c2> -- <paths>`（**双 commit**）⇒ **禁止**单 commit `git diff <base>`（比的是工作区）· **禁止**拿当前 HEAD 或本批 `<BASE>` 当右端点；
  ② **未满足 ⇒ 保持未勾** 且在该条**末尾追加**真实原因（`分期延后：<improvement/change>` / `未实施：<缺口>` / `已知缺口：<登记出处>`）⇒ **禁止**把未满足写成满足；⇒ ⚠️ **两类信息必须分流，不得混写进 ADR**：**代码状态**（判据是否被代码满足）⇒ **进 ADR**（满足 ⇒ `- [x]`；未满足 ⇒ `- [ ]` + 行尾**三态之一**的原因后缀 ⇒ **不得**出现「审稿中 / 待复核 / 取证中 / 部分满足」等**进度语**）；**审稿进度**（取证到哪一步 / 证据链状态 / 复审轮次 / 审稿结论）⇒ **只进账本 §7**（`.rddf/reviews/adr-092-102-governance-review-2026-12-28.md`）⇒ ⇒ **ADR 正文零进度语**；
  ③ **判据本身不可执行 / 与其它已签批 ADR 矛盾 ⇒ 才修订判据**，且**必须逐条给出理由**（见 §判据修订与状态标注清单：**判据修订 2 条**（R-1 / R-2）· **状态标注 1 条**（R-3））；
  ④ **收口产出**：每条判据的最终状态（`- [x]` / `- [ ]` + 原因）**逐条可复核** ⇒ 验收报告落 `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` 的「逐条验收收口」节。
- [ ] **A2（判据修订 2 条 + 状态标注 1 条 · 逐条带理由 · 见 §判据修订与状态标注清单）** **判据本体（要检查的条件）被改的仅 2 条**（R-1 / R-2），**其余 92 条的判据本体零改动** —— 仅允许三类非本体改动：① `- [x]`/`- [ ]` **勾选状态**变更 ② 未勾行**行尾原因后缀**（A1②）③ **G-3 指定位置**（`ADR-098:196/197`）的**读者导航片段**插入（该两条属 92 条之内，但插入的不是判据本体）⇒ ⚠️ **G-4 在 6 处决策行 / 元数据行插入的 `⚠️` dated 导航指针不属本条三类** —— 那些行**不在 94 条判据之内**（是决策条款 / 元数据行）⇒ 其允许形态见 §范围 G-4 的落点形态（**原决策文字逐字保留 + 只加导航指针**）⇒ ⇒ **两个「3」必须解耦读**：**修订条目 = 3 条**（R-1 / R-2 / R-3 · 其中 **R-3 是状态标注**）· **承载修订后判据本体的 checkbox 行 = 3 个**（`ADR-096` V1 · `ADR-099` V1 · `ADR-099` V6）⇒ **两者不是一一对应**（R-1 覆盖 1 行 + R-2 覆盖 2 行 + **R-3 覆盖 0 行**）⇒ ⇒ **不得**混为一谈；附带的 D1 / D7② / `ADR-092:128` **不是 94 条之一** ⇒ 不计入 2/92 分母：
  ① **【判据修订 · R-1 · 文本核验口径澄清】ADR-096 V1**「以基线 `83380118` 为基准 … diff 为空」（**D1 `:32` 的同口径表述原文保留** ⇒ 其口径由 dated 段澄清）⇒ 改为「**固定双端点**核验 `git diff 83380118 86faeed3 -- <保护路径>`（该 change 实施基线 → 实施终点）+ 长期守护归常驻护栏 `verify_ch_cpu_no_cpu_dep.sh`」⇒ **理由**：该判据不由任何 CI 门执行（`grep -rn '83380118' scripts/ .github/ tests/` = 0 命中）⇒ 是**一次性历史承诺**；其**右端点未钉死** ⇒ 存在「对浮动 HEAD 的永久断言」的读法 ⇒ 该读法在多 change 并行推进下**必然失败**（实测 `83380118..86faeed3` 保护面 diff = **空**；`83380118..HEAD` 保护面 **10 个文件**非空 ⇒ **10 个全部**是 `86faeed3` 之后的改动）⇒ **恒红的判据无法勾选**；⚠️ **性质 = 文本核验口径修订（口径澄清 · 非范围收窄）**：只把右端点**钉死为固定双端点**，**不扩大也不缩小** **ADR-094 §7.2**（`:376-378`）**已签批**的实施期义务（该条本就明文「限**自身 change 的实施 / 验收范围** · 不被后续 change 继承 · 不授予新例外」）⇒ ⇒ **同族处理**：`ADR-092` V4 / `ADR-093` V7 / `ADR-094` V3 **未改判据本体**、按同一实施期承诺**直接打勾**；⇒ **仍须 dated addendum + oracle → critic 双审**（本批改的是 **Verification 段文本** ⇒ 不满足 `build.md:593` 豁免条件）；**不新增决策**（D1 的保护面清单与范围一字未动）。
  ② **【判据修订 · R-2 · 验收范围收窄（实质变更）】ADR-099 V1⑤ / V6**（两个 SoC 级根 / 每个 SoC 级根恰好一行 / `REGISTERED_SOC` 2→4）⇒ 改为「**首期仅 mini**；full 档随 `ch-riscv-full-soc-2026-12` 落地后补齐」⇒ **理由**：full 档**已正式登记为分期延后**（状态 `approved（待 builder P0）`）⇒ 判据无条件 ⇒ 恒不成立、无法勾选，且无法区分「按计划分期」与「静默未做」；⚠️ **核验区间被收窄**（首期只核 mini 档恰好一行 + `REGISTERED_SOC` == 3 ⇒ **full 档的核验义务被移出首期**）⇒ ⇒ **不是纯措辞改写**；性质 = **验收范围收窄（实质变更）** ⇒ **须 dated addendum + oracle → critic 双审**。⇒ ⚠️ **D7 ② 不是判据行**（决策表行）⇒ **不在本条的「改为」目标内** ⇒ 它的口径修订 = **文末 dated 注记 + 行内 `⚠️` 导航指针**（同 §范围 G-4 的落点形态）⇒ **不得**在本条把它写成「改为」；⇒ ⚠️ **V6 的「首期口径」只解决 `REGISTERED_SOC` 一项** —— V6 的其余子项（覆盖表 `soc` 桶 4 行 · `.non-product-lines` 增 3 行 · `CH_TRACKED_EXAMPLE_TARGETS` 增 2 个 TB · ADR-077 D4′ 枚举增 2 项 · `address-map-sites.tsv` 增 4 个地址常量）**未随首期落地** ⇒ ⇒ **V6 整体仍不可勾选**（⇒ 落笔时 V6 保持 `- [ ]` + 行尾三态原因 · 见 §7.3 `99-6`）；⇒ ⚠️ **G-4b（`ADR-077` 侧对称 dated 补充）** = 本条的**载体面之一**：G-4b 的 dated 段 MUST 写明 ① `ChRiscvMiniSocTop` **已随 mini 批落地**（2026-12-24）② `ChRiscvFullSocTop` **未随该批纳入**（延后）③ **增补时点** = full 档落地**同批** ④ **撤销触发条件** = 与 ADR-099 侧 G-4 清单的 `Amends ⑥` 行**同批撤销** ⇒ ⇒ **两侧口径必须一致**（同批双审）⇒ **G-4b 的落点 = 本条 A2②（dated 载体与内容）+ A3③（`ADR-077:393` 失效路径修正）**。
  ③ **【状态标注 · R-3 · 不属判据修订】ADR-092 D2「跨族转换…延后另立 ADR」** ⇒ 它是**背景陈述**、落点在**决策表行**（`ADR-092:128`）⇒ **不是 94 条之一** ⇒ 处置 = 加 dated 注记说明「**已由 ADR-098 承接并落地**（`ChCpuMemBridge`）」，**`ADR-092:128` 原文逐字保留**（照仓内 `ADR-092:42,50` 的 dated 体例）⇒ **理由**：该前提已被满足（`include/ch-cpu/core/mem_bridge.h` + 字段契约表 29 行 + `test_ch_cpu_mem_bridge` 双后端验收通过）⇒ 继续写「延后」= **与实施事实不符**；**不改任何决策条款**。⚠️ dated 注记**不得**冒称 `ADR-098:12` 反向引用了 ADR-092 D2（实测 `ADR-098:12` 的反向引用对象**含 ADR-093 V8**（另有 ADR-094 D3））⇒ 由 ADR-092 **自行**注记。
- [ ] **A3（元数据回填 · 非判据）** ① 8 篇 ADR 的 `- **关联 change**:` 字段行改指**实际存在**的 `openspec/changes/archive/<date>-<name>/` 路径（**8 篇 / 9 处指针**；逐条 `test -e`）② ADR-094 / 098 / 099 的 `- **AC 映射**:` 字段行按**子项级三态**回填（① 已被归档 change 的某条 AC 覆盖 ⇒ **精简指针** `承接方全名/AC-id`（**AC 标题与 proposal 行号不在字段行内联** ⇒ 统一见主审账本 **§7.6 索引**）· 逐条取证见 **§7.3**）；② 已被 approved improvement 覆盖但其 change 未 P0 ⇒ 引用该 improvement 的 `## Acceptance` 条目 + 「change AC 待 P0 后回填」；③ 连既有 improvement 的 A 都不覆盖 ⇒ 「暂缺（未承接）」+ 延后登记③ **9 行失效路径清单（6 个不同缺失路径字符串 / 9 行发生位置 · 2026-12-28 实测）**：`ADR-092:7` · `ADR-093:7`（`generic-interconnect-architecture-2026-12/`）· `ADR-094:7` · `ADR-095:7`（`interconnect-real-protocol-adapters-and-examples/`）· `ADR-096:7`（`ch-cpu-stream-native-2026-12/`）· `ADR-097:7`（`ch-cpu-isa-independent-core-2026-12/`）· **`ADR-098:207`**（`ch-riscv-mini-soc-2026-12/` ⇒ **G-3b** ⇒ 改指 `openspec/changes/archive/2026-12-24-ch-riscv-mini-soc-2026-12/`）· **`ADR-077:393`**（同串 ⇒ **G-4b** ⇒ 改指同一 archive 路径）· **`ADR-083:27`**（`axi-address-map-single-truth-closure-2026-11/design.md` ⇒ **G-8** ⇒ 改指 `openspec/changes/archive/2026-11-30-axi-address-map-single-truth-closure-2026-11/design.md`）④ **残留校验 MUST 用「带 `openspec/changes/` 前缀的完整旧路径」**（**不得**用裸目录名）—— 原因：新的 archive 路径**以旧目录名作子串**（`openspec/changes/archive/2026-12-24-ch-riscv-mini-soc-2026-12/` 内含 `ch-riscv-mini-soc-2026-12/`）⇒ 用裸串 grep 会**自噬假红**；⇒ 校验式 = 对下列 **6 个完整旧路径串**逐条 `grep -rnF -- '<完整串>' <文件>` **命中数 = 0**：`openspec/changes/generic-interconnect-architecture-2026-12/` · `openspec/changes/interconnect-real-protocol-adapters-and-examples/` · `openspec/changes/ch-cpu-stream-native-2026-12/` · `openspec/changes/ch-cpu-isa-independent-core-2026-12/` · `openspec/changes/ch-riscv-mini-soc-2026-12/` · `openspec/changes/axi-address-map-single-truth-closure-2026-11/design.md`；⇒ 且**必须覆盖全部 9 个涉及文件**（`ADR-077` · `ADR-083` · `ADR-092` · `ADR-093` · `ADR-094` · `ADR-095` · `ADR-096` · `ADR-097` · `ADR-098`）⇒ **不得**只查其中一部分（漏查 = 判据形同虚设）⑤ 改后 9 处指针路径**逐条 `test -e` 存在** ⑥ **AC 编号 MUST 带承接方全名限定**（因 ADR-098 的 5 个 change 同用 `A1`–`A8`）⑦ **执行前 MUST 逐一核实**每个来源 proposal 的**实际验收标准段名**（`## Acceptance` / `## 验收标准` / `## Acceptance Criteria` 三种可能）**不得假设统一** ⑧ **不修订「ADR 完成标志第 4 条」**（形态 ② 恰好满足其「已登记」分支）。
- [ ] **A4（术语 / 编号 / 导航 · 非判据）** ① **G-2**：ADR-098:210-211 的 Amends ②/③ 标签与 ADR-099:12-13 对齐（**改标签，不动条款正文**）② **G-3**：ADR-098:196（V4）/ :197（V5）各加**读者导航**片段（在**同一 `- [ ]` 行内**、紧跟 `**V4 …**：` / `**V5 …**：` 前缀之后；V4 → 「Amends ④/⑤」、**V5 → 只标「Amends ⑤」**；**checkbox 行数不变**）③ **N-2**：ADR-094:42 与 :308 两处「标记弃用」→「公开弃用」+ §7.1 表 #1 与 V10 锚点**取齐**（`test_axi_lite_verilator_e2e.cpp` 的覆盖被显式说明）④ **N-3**：ADR-101:195 补 `ADR-100:154-162` 行号 ⑤ **N-1**：ADR-096:100（D5 L5）加「归位条件**至今未兑现**（**2026-12-28 实测** `tests/test_ch_cpu.cpp` 的 `DUAL_BACKEND_TEST_PAIR(` 调用数 = **0**）」——**只写这一个必要事实**，对比数字不进 ADR 正文（防漂移）。 ⚠️ **MUST NOT 修改 V10 判据行**（`ADR-094:400-405` 属 92 条之一，「机判口径唯一」是判据本体）⇒ 只在 §7.1 表 #1 **或说明文字**中注明 `test_axi_lite_verilator_e2e.cpp` 为**补充证据** ⇒ **不构成第 3 处判据修订**。
- [ ] **A5（architect 契约扩展 · 3 处 dated · 归本稿执行）** ① **G-8**（ADR-083 dated）：P2′ 符号清单「4 组」→ **新增第 5 组**（`ch::ch_cpu::kToHostAddr`）· `normalize()` 的命名空间归一 · **探针取值源仅在「库层内」扩展**（新增 `include/ch-cpu/riscv/rv32i_mem_map.h` 的 `kToHostAddr`）⇒ **硬禁止**：探针 include 扩到 `examples/` 整体 / 成为**任意装配层取值源** / 以 glob 扩展符号集 · **同批原地修正 `ADR-083:27`** 的失效 change 路径（改指已实测存在的 `openspec/changes/archive/2026-11-30-axi-address-map-single-truth-closure-2026-11/design.md`）② **G-9**（ADR-099 D1 dated）：三个 SoC 窗口 base/size 属 **SoC 产品形态载体** ⇒ 归**装配层**（`examples/ch-riscv-soc-common/`）⇒ **不是库层表** ⇒ 且**不得**下沉到 `ch-dev`（D4 通用性原则明确排除）③ **G-10**（ADR-099 D7 ⑩ dated）：「登记」口径明确为「**在 `address-map-sites.tsv` 头部盲区台账具名登记亦算登记**（并注明取值由既有 SoC 端到端 / 窗口几何判据守护）」⇒ 使第二份的 R2 支可闭合。
- [ ] **A6（双审 + 审稿落点）** ① 本批 **oracle → critic（arch 档）双审**（**无条件双审 · 不整批豁免 · 无分支** —— `build.md:593` 的豁免要求「不增删 bullet / 不改表格行 / 不动章节标题 / 决策条目 / 选项对比表 / 后果章 / **Verification 章** / Status 行」，而本批**改 Verification 章的勾选状态**（判据**内容**未改、仅**勾选状态**变更）⇒ ⇒ **豁免条件不成立 ⇒ 一律走 oracle → critic 双审路径**；批内随审稿材料逐条说明「判据**内容**未改、仅**勾选状态**变更」即可，**不得**再把「是否属豁免」作为分支留给 critic）② 审稿记录**追加**到各 ADR **既有** `.rddf/reviews/ADR-*.md` 末尾（既有行零删改）③ ADR-077 的元数据字段名为 `- **审稿记录**:`（**不是** `- **审稿指针**:`）⇒ 若需追加指针则该字段行属本稿的改动面。
- [ ] **A7（护栏 + 簿记 + 计数锚点）** `bash scripts/verify_docs_links.sh` 绿 · `bash scripts/verify_agents_size.sh` 绿 · `bash scripts/verify_guard_reachability.sh` 绿 · `bash scripts/verify_examples_rtl_sim_coverage.sh` 绿；**本稿不新增护栏、不新增测试** ⇒ 根 `AGENTS.md` 四个 CI 锚点（`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES`）**零 diff**。


## Capabilities

- **不改任何 capability spec**：11 篇 ADR 的**决策内容**不变（G-4 改的是**验收范围限定**，并在 ADR 侧以 dated addendum 标注「含实质变更」；**不改任何 capability 的 Requirements**）⇒ `openspec/specs/**` **零 delta** ⇒ **不写** `**delta**` / `**语义要求**` 头行（P0 按 opt-in 跳过 delta，不是失败）。
- **既有 capability 的可执行性提升**（**间接**）：`generic-interconnect-contract` · `ch-cpu-isa-contract` · `ch-cpu-mem-bridge` · `ch-cache-stream-semantics` · `ch-memmapped-device` · `ch-riscv-soc-mini` · `interconnect-fabric-assembly` · `noc-routing-contract` · `ch-stream-component-contract` 这 9 个 spec 的**上游 ADR** 的验收判据从「恒红 / 悬空」恢复为可执行 ⇒ **spec 内容不变**，可验收性提升。
- **新增 capability**：**无**。

## Impact

- **正面**：
  - 8 篇 ADR 恢复「可追溯 + 可执行」⇒ 后续 2 个待立项 improvement 继承的 AC 面不再是恒红项。
  - 验收判据从「**无条件 ⇒ 恒红、不可勾选**」转为「**有条件且可执行 ⇒ 可勾选，或如实标注未满足原因**」⇒ 护栏纪律恢复可信度。
  - 零实现改动 ⇒ 零回归风险；零 spec delta ⇒ 无 openspec 合并面。
- **负面 / 风险**：
  - **G-1b 的映射裁决不是抄写**（3 处 · 约 18 条 V）⇒ 需要人工判断「哪个承接方的哪条 A 覆盖 ADR 的哪个 V 子项」，且**可能发现「某些 V 从未被任何 A 承接」**（已知：ADR-098 的 V4/V6/V7 full 部分 + ADR-099 的 V4）⇒ 这些按**形态 ③** 转延后登记，**不得**硬凑 ⇒ 本 change 的产出**包含一条新发现**（`proposal_drift` 口径）。
  - **G-4 的「首期仅 mini」限定语会被 full 档落地时的 dated 修订撤销** ⇒ 撤销触发点已落到 `ch-riscv-full-soc-2026-12` 的 **A9**（同批撤销）⇒ **不再空挂** ⇒ 但**该撤销义务落在另一份 improvement 上** ⇒ 跨 improvement 的原子性风险（须靠 A9 + A5 双向指向 + full 归档批次的验收报告三方对齐）。
  - **G-5 的历史承诺核验需固定右端点**（该 change 实施终点归档 commit）⇒ 需在执行时记录该 commit SHA。
- **延后项登记**（deferral 登记约定 · 无目标的延后不算立项）：
  - **ADR-096 D5 L5 的双后端归位实施** ⇒ `另案（backlog：ch-cpu-dual-backend-parity-2026-12）`。
  - **full SoC 档位的实现** ⇒ `另案（已登记：ch-riscv-full-soc-2026-12）`。
  - **ADR-099 D7 ⑩ 地址常量登记** ⇒ `另案（已登记：interconnect-address-map-sites-registration-2026-12）`。
  - ⚠️ **延后目标的判据口径**：「具名」= **文本具名**（`另案（backlog：<slug>）` 形态可 grep）⇒ **不要求**同名 improvement 文件已存在；`rddf doctor --category deferral-registration` 的命中数是**已知警告类别**（基线 57 条）⇒ 本稿判据 = 「**不新增**计数」（**已实测：doctor 11 → 4，纯基线**）。
  - ⚠️ **`另案（已登记：…）` 只表示 improvement 文件存在，**不代表已 approved**（两份 improvement 可并行 attach，但批准状态须分别核对）。
