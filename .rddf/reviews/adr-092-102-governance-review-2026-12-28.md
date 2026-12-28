# ADR-092 ~ ADR-102 治理审查主审报告（2026-12-28）

> **载体**：`.rddf/reviews/`（审查记录面 · 非 ADR 正文 · 非 change 产物）
> **方法**：11 篇全文通读 + ~30 条机判（存在性 / grep / 13 护栏实跑 / `git diff` / 登记表清点）+ 2 路 explore 独立盘点 + critic arch 档独立审稿
> **结论**：**决策链闭合 · 0 BLOCKER**（critic 独立判定 `APPROVE_WITH_CONDITIONS` / `mergeable: yes` / `scope_exceeded: false`）⇒ **实施面大面积成立**，失效面集中在**文档自身的可追溯性与判据可执行性**。
> **本文件的作用**：为两份治理 improvement 提供**原始 finding 编号的权威出处**（此前该清单只存在于会话内，未落盘 ⇒ 导致下游无法独立核对覆盖完整性）。

---

## 1. 实施落地核查（成立）

13 个关键护栏**实跑 PASS**（非仅存在性）：

```
verify_interconnect_protocol_isolation  PASS   verify_ch_cpu_no_cpu_dep         PASS
verify_interconnect_field_contracts     PASS   verify_ch_cache_no_cpu_dep       PASS
verify_interconnect_fabric_boundary     PASS   verify_ch_dev_no_forbidden_dep   PASS
verify_interconnect_window_guard        PASS   verify_ch_stream_no_forbidden_dep PASS
verify_noc_boundary                     PASS   verify_noc_protocol_neutral     PASS
verify_noc_single_hop_guard             PASS   verify_noc_ready_ownership       PASS
verify_ch_riscv_soc_structure           PASS
```

**结构纪律**：`include/interconnect/core/**` 无 `__io` / `Component` / 协议字段名 ✅ · `include/ch-cpu/core/**` 无 RV32I 专有标识（`kPcReset` 只以 `Isa::kPcReset` 出现）✅ · `include/noc/**` 的 include 集符合 ADR-102 D1 ✅ · `include/ch-cpu/**` 零 `include/cpu/**` 依赖 ✅。

**交付物**：12 协议 `Ports + Adapter` 两件套 + 2 pilot ✅ · 12 个 `examples/interconnect` 示例（`grep '^int main'` = 12）✅ · `ch-cpu` = `core/`(13) + `riscv/`(8) + 14 个根转发头 ✅ · `ch-cache`/`ch-dev`/`ch-stream`/`noc`/`fabric` 全落地 ✅ · `tests/compile_fail/` **60 个**负例 TU 覆盖 6 族 ✅ · 两张登记表（161 / 201 行）✅ · 10 个 capability spec ✅ · ADR-094 §7 G5 弃用登记 V8/V9 **逐字成立** ✅ · ADR-096 的 `rv32i-canonical-home` spec delta 已落 ✅。

---

## 2. 原始 finding 清单（6 SHOULD_FIX + 4 NIT · 权威编号）

> **编号口径**：SF-1 ~ SF-6 = SHOULD_FIX；NIT-1 ~ NIT-4 = NIT。
> **「来源」列**：`critic` = critic arch 档独立审稿发现；`主审` = 主会话机判发现；`二者` = 两通道均独立发现。
> **「归属」列**：`G-n` = `adr-092-102-governance-alignment-2026-12`（architect 侧 · 载体 `docs/adr/**`）；`M-1` = `interconnect-address-map-sites-registration-2026-12`（builder 侧 · 载体 `.rddf/checks/`）。

| 原始编号 | 标题 | 来源 | 归属 | 对应 G/N 编号 |
|---|---|---|---|---|
| **SF-1** | 关联 change / AC 映射系统性陈旧（8 篇 / 9 处指针指向未归档路径或仍写「尚未立项」；3 处 AC 映射永远停在「待回填」） | 二者 | G-1a + G-1b | `G-1a` / `G-1b` |
| **SF-2** | ADR-099 D7 ⑩ 地址常量登记未履行（`address-map-sites.tsv` 全文 0 命中本批 4 个常量；且护栏对裸字面量**结构性失明** ⇒ 不会转红） | critic | `M-1` | 第二份全篇 |
| **SF-3** | ADR-099 Amends ②/③ 与 ADR-098 dated addendum 标签**指向相反条款**（内容等价 ⇒ 按编号追溯指错） | critic | G-2 | `G-2` |
| **SF-4** | ADR-098 §5 V4/V5 正文仍是 amend 前措辞（`obs_pc`/`obs_instret`、端到端固定 AXI4-Lite+APB）且**正文无 ⚠️ 指针** | critic | G-3 | `G-3` |
| **SF-5** | ADR-099 full SoC 档位缺口判据**无条件** ⇒ 恒红（`REGISTERED_SOC` 现值 3 vs 要求 4；期望源缺 `#ch-riscv-full-soc`；ADR-077 D4′ 枚举只增 1 项；`.non-product-lines` 缺行；目录不存在） | 主审 | G-4 | `G-4` |
| **SF-6** | ADR-096 D1/V1 保护面「基线 `83380118` → HEAD 零 diff」判据**口径不可持续**（实测该区间已有 **10 个文件**非空，其中 9 个是后续 change 的合法改动） | 主审 | G-5 | `G-5` |
| **NIT-1** | ADR-096 D5 L5 的双后端归位条件**至今未兑现**（`tests/test_ch_cpu.cpp` 的 `DUAL_BACKEND_TEST_PAIR(` 调用数 = **0**） | 主审 | N-1 | `N-1` |
| **NIT-2** | ADR-094 §7.1 两项**自登记残留** NIT 未处理（D1「标记弃用」字样；§7.1 表 #1 双测试文件 vs V10 最小锚点集） | 二者 | N-2 | `N-2` |
| **NIT-3** | `REGISTERED_SOC` 起点歧义（ADR-098/099 写「2 → 4」，实际现值 **3**） | critic | N-4（并入 G-4） | `N-4` |
| **NIT-4** | ADR-101 选项⑧ 引用「ADR-100 表 2」未给行号（与其余条目 `file:line` 风格不一致；对象已核实 = ADR-100:154-162） | critic | N-3 | `N-3` |

### 2.1 计数口径说明（回应 oracle 的账实质疑）

- **SF 归第一份 = 5 条**（SF-1 / SF-3 / SF-4 / SF-5 / SF-6）；**SF 归第二份 = 1 条**（SF-2）⇒ 合计 **6 SF** ✅ 与总数一致。
- **主审补的 2 条 SF** = **SF-5**（ADR-099 full 档恒红判据，critic 未做「ADR 正文 ↔ 登记表」对照）+ **SF-6**（ADR-096 保护面判据口径，critic 未做 `git diff` 对照）。
- ⚠️ **「frontmatter 计数漂移」不是独立 SF**：它指「9 篇 vs 实为 8 篇 / 9 处指针」这一**计数表述**错误 ⇒ 已由 **G-1a** 的落点表修正（逐篇逐处列名）⇒ **不单列条目**。
- **NIT 归第一份 = 4 条**（NIT-1 ~ NIT-4）；**NIT 归第二份 = 0 条**。

---

## 3. 覆盖闭环表（1:1 · 可机核 · **2026-12-28 更新为真实 AC 编号**）

> ⚠️ **本表已于 2026-12-28 按两份稿的**现行** AC 编号重写**（旧表指向 `A11`/`A12`/`A13` 等已废编号）⇒ **以本表为准**。
> **第一份（`adr-092-102-governance-alignment-2026-12`）现行 AC** = A1 验收收口 · A2 判据修订与状态标注 · A3 元数据回填 · A4 术语/编号/导航 · A5 architect 契约扩展（3 处 dated）· A6 双审 + 审稿落点 · A7 护栏 + 簿记 + 计数锚点。

| 原始编号 | 归属 improvement | 本稿 G/N | 对应 AC（**现行编号**） | 载体 | 备注 |
|---|---|---|---|---|---|
| SF-1 | 第一份 | G-1a（8 篇 / 9 处指针） | **A3①**（`- **关联 change**:` 字段行） | `docs/adr/**` | 机械 |
| SF-1 | 第一份 | G-1b（3 处映射回填 · 子项级三态） | **A3②**（`- **AC 映射**:` 字段行） | `docs/adr/**` | 判断 · 逐条证据表 = **本文件 §7** |
| SF-2 | **第二份** | M-1 全篇 | **第二份 A1–A10** | `.rddf/checks/address-map-sites.tsv` 等 | 含 R1-a / R2 两分支裁定（真源 = `.rddf/reviews/adr-099-address-map-r1-adjudication-2026-12-28.md` §5 取代段） |
| SF-3 | 第一份 | G-2 | **A4①**（Amends ②/③ 标签 ↔ 条款名绑定） | `docs/adr/**` | 只改标签 · 不动条款正文 |
| SF-4 | 第一份 | G-3 | **A4②**（`ADR-098:196/197` 行内读者导航） | `docs/adr/**` | 同行内插入 · checkbox 行数不变 |
| SF-5 | 第一份 | G-4 | **A2②**（判据修订 R-2 + **G-4 dated 载体与内容** + **G-4b 的 ADR-077 对称 dated**）+ **A6**（双审） | `docs/adr/**` | **验收范围收窄（实质变更）** ⇒ dated addendum + oracle→critic 双审 · ⚠️ **G-4 的 dated 载体归 A2②（不是 A5）** —— A5 只含 G-8/G-9/G-10 三处 dated |
| SF-6 | 第一份 | G-5 | **A2①**（判据修订 **R-1**） | `docs/adr/**` | **文本核验口径澄清**（右端点钉死为固定双端点 `83380118 → 86faeed3`）· **不扩大也不缩小** ADR-094 §7.2 已签批的实施期义务 |
| NIT-1 | 第一份 | N-1 | **A4⑤**（`ADR-096:100` D5 L5 状态标注） | `docs/adr/**` | 只写「`test_ch_cpu.cpp` 双后端配对数 = 0」 |
| NIT-2 | 第一份 | N-2 | **A4③**（`ADR-094:42` / `:308` 术语 + V10 锚点取齐） | `docs/adr/**` | 术语 + 锚点（**MUST NOT 改 V10 判据行**） |
| NIT-3 | 第一份 | N-4（并入 G-4） | **A2②**（`REGISTERED_SOC` 起点 = 3） | `docs/adr/**` | 与 G-4 同载体 |
| NIT-4 | 第一份 | N-3 | **A4④**（`ADR-101:195` 补 `ADR-100:154-162` 行号） | `docs/adr/**` | 纯格式 |

**补充条目（G-3b / G-4b / G-8 / G-9 / G-10 · 2026-12-28）**：

| 条目 | 归属 | 本稿 G/N | 对应 AC（**现行编号**） | 载体 | 备注 |
|---|---|---|---|---|---|
| SF-1 补充 | 第一份 | **G-3b**（`ADR-098:207` dated 块的失效 change 路径） | **A3③** | `docs/adr/**` | 已落笔 |
| SF-5 补充 | 第一份 | **G-4b**（`ADR-077:393` 路径修正 + dated 补充） | **A3③**（`ADR-077:393` 失效路径修正）+ **A2②**（**G-4b 的 dated 载体与内容**：① `ChRiscvMiniSocTop` 已随 mini 批落地 ② `ChRiscvFullSocTop` 未随该批纳入 ③ 增补时点 = full 档落地同批 ④ 撤销触发条件 = 与 ADR-099 侧 `Amends ⑥` 行同批撤销） | `docs/adr/**` | 已落笔 · ⚠️ **A2② 正文已真实写入 G-4b 的验收内容**（不是悬空 AC 引用） |
| SF-2 补充 | 第一份 | **G-8**（ADR-083 dated：P2′ 符号清单 4→5 组 + 探针取值源库层内扩展 + `:27` 路径修正） | **A5①** + **A3③**（`:27` 路径） | `docs/adr/**` | 已落笔 |
| SF-5 补充 | 第一份 | **G-9**（ADR-099 D1 窗口几何归属澄清） | **A5②** | `docs/adr/**` | 已落笔 |
| SF-2 补充 | 第一份 | **G-10**（ADR-099 D7 ⑩ 口径澄清） | **A5③** | `docs/adr/**` | 已落笔 |
| R-3 | 第一份 | **G-6（即 R-3）**（ADR-092 D2 跨族桥接 · **状态标注 dated 注记** · 原文保留） | **A2③** | `docs/adr/**` | 已落笔 · **不属判据修订** |

⇒ **6 SF + 4 NIT + 5 补充条目（G-3b / G-4b / G-8 / G-9 / G-10）+ R-3 全部有归属、无重复、无遗漏**（本表即闭环凭据）。
⇒ **R-1 不另立行**（它就是 **SF-6 / G-5** 的判据修订形态 ⇒ 见上方 SF-6 行 · **A2①**）⇒ **不重复计数**。
⇒ **R-3 = 本稿 G-6**（`ADR-092` D2 跨族桥接的 dated 指针回填）⇒ 见上方补充表的 R-3 行。

---

## 4. 跨稿排序依赖（两份 improvement 必须遵守）

1. **architect 的分支裁定**（第二份 M-1）**必须先于**两份的 builder P0 ⇒ 决定改哪些文件、用哪套 schema。
2. **两份对 ADR-099 的修改由同一 architect 会话串行落笔**（同 worktree 同角色租约互斥）⇒ 第一份改 D1/D7②/V1/V6/Amends⑥；第二份若涉 D7 ⑩ 口径修订也改 ADR-099 ⇒ 不得并发。
3. **`.rddf/improvements/ch-riscv-full-soc-2026-12.md` 的修订**（`REGISTERED_SOC` 3→4 · 消 Amends ⑥/②③④⑤ 内部矛盾 · 补 D7 ⑫ AC · 新增「同批撤销 ADR-099 G-4 限定」AC）**必须先于**该 improvement 的 P0，也**先于**第一份把「撤销触发点」定稿。
4. **`ch-riscv-full-soc-2026-12.md` 的 A6/A8 现状**：写 `REGISTERED_SOC` 为 `2 → 4`（现值已 3）· front-matter 与 A8 说「Amends ②③④⑤ 已与 mini 同批落地」但 A8 又要求本 change 落地之（而 `ADR-098:205-213` 已含 mini 侧 dated 段）· A1–A8 **无任何一条**要求撤销 ADR-099 的 G-4 限定 ⇒ ⇒ G-4 的撤销触发点**当前空挂**。

---

## 5. 已知盲区与未覆盖判据面（如实登记）

- ⚠️ **ADR-096 的保护面零 diff 判据不是 CI 常驻判据**：`grep -rn '83380118' scripts/ .github/ tests/` **零命中** ⇒ 它是一段**无人自动执行**的文字 ⇒ 原判据不会被 CI 训练团队忽略，但**任何执行者手工核对 V1 都会撞上**（浮动 HEAD ⇒ 必然失败）⇒ 仍需改口径。
- ⚠️ **`address_map_single_truth.py` 无 `--self-test`**：其 self-test 在 `scripts/verify_address_map_single_truth.sh` 的 `selftest()`（`:113-231`）+ 合成树在 `scripts/fixtures/address_map_single_truth/synthetic/` ⇒ 任何护栏改动必须把这三处一并纳入允许改动集。
- ⚠️ **6 个归档 proposal 的验收标准段名未逐一核实**（`## Acceptance` / `## 验收标准` / `## Acceptance Criteria` 三种可能）⇒ 执行前必须逐一核实，**不得假设段名统一**。

---

## 6. oracle 第 4 轮清单的落地状态（如实登记 · 2026-12-28）

第 4 轮判定 **REJECT**，但**方向性认可**语义转向（「消除了前三轮三类根因的机制土壤」）；余下为**文档契约缺陷**。本节登记其清单的逐项落地状态，**未落地项不掩饰**：

| # | oracle 第 4 轮清单 | 落地 |
|---|---|---|
| NB-1 | A3 补 **6 字符串 / 9 行**清单 + `ADR-098:207`（G-3b）+ `ADR-077:393`（G-4b）+ `ADR-083:27`（G-8）逐行归属 | ✅ 已落（A3 内 + G-3b/G-4b/G-8 落点） |
| NB-1 | **G-4 落点集合统一**（D1/D7②⑫⑬⑯/Amends⑥ 是「dated 注记」还是「判据行改写」，两处须取同一套） | ❌ **未落地**（稿 1 G-4 仍列这些为落点）⇒ **落笔时须先定** |
| NB-1 | **主审账本 §3 闭环表**更新为新 A1–A7 编号 + 补 G-3b/G-4b/G-8/G-9/G-10 行 | ❌ **未落地**（本表仍指旧 A1/A12/A5/A6/A8/A10）⇒ **落笔时须先更新** |
| NB-2 | `REGISTERED_SOC` mini 期统一 `== 3`（删 `3→4` 歧义） | ✅ 已落（A2 内） |
| NB-3① | A2「文本零改动」→「**判据本体**零改动」+ 三类例外 + 3 条对应 checkbox 行 | ✅ 已落 |
| NB-3② | A4③ 明写**不改 V10 判据行** | ✅ 已落（追加式） |
| NB-3③ | A6① 删条件尾巴 ⇒ **无条件双审** | ✅ 已落（前半；「若 critic 判属…」尾巴**已删**，见 grep 复核） |
| R-1 | 钉死双端点（`83380118` → `86faeed3`）+ 删「恒绿」「要检查的内容不变」不实措辞 | ✅ 已落（A1① 取证规则 + A2） |
| R-3 | 移列「状态标注（dated 注记）」+ 修正 `ADR-098:12` 反向引用对象（是 **ADR-093 V8**） | ✅ 已落 |
| 旧编号 | 稿 1 规范性段落 0 命中 `A11\|A12\|A13` | ✅ 已落（grep 复核 = 0） |
| 旧编号 | 稿 2 `:13` 的 `A11/A13` → 现行 AC | ✅ 已落 |
| BLK-4③ | 稿 2 删 `build_probe` 正面扩参 | ✅ 已落（剩余 2 处均为**否定式**表述） |
| NB-4 | 合成夹具补齐（合成 `top.h` 引用 + 合成 tsv `derived` 行）+ A4② 标注三个变异命中的检查 | ✅ 已落（A-3 / What Changes 3 / A4②） |
| A1① | 多份 verify 报告按时间序核对规则 + 历史零 diff 判据的固定双端点规则 | ✅ 已落 |

**未落地 2 项**（均为「落笔前必须先定」的口径项，不影响落笔的可执行性，但**会让第 5 轮窄复审继续报 finding**）⇒ **处置**：与 architect 落笔**同批**解决（G-4 落点形态统一 + 主审账本 §3 表更新）⇒ ⇒ 建议**不再单发第 5 轮复审**，改为在 architect 落笔完成后一并复核。

### 6.1 dated 状态更新（**2026-12-28 · architect 落笔后**）

> ⚠️ **本段是 dated 追加 · 不修改上方 §6 的历史快照**（上方记录的是「第 4 轮复审当时」的落地状态）。

| # | §6 当时的未落地项 / 状态 | 本轮终态 |
|---|---|---|
| 1 | **NB-1 · G-4 落点集合统一**（D1/D7②⑫⑬⑯/Amends⑥ 是「dated 注记」还是「判据行改写」） | ⚠️ **第 6 轮 oracle 判定「未闭合」→ 已按方案甲统一**：稿 1 的 §范围 G-4 行 · §What Changes G-4 条 · §A2② 三处一致 = **判据本体改写仅 `ADR-099` 的 `V1⑤` 与 `V6` 两个 checkbox**；**D1 / D7②⑫⑬⑯ / Amends⑥ 六处的原决策文字逐字保留**，只在**标签 / 句末插入 `⚠️` dated 导航指针**（与 G-3 同类**读者导航**）⇒ ⇒ **三处口径均不再写「原文逐字不改」**（行内指针本身是对该行的追加）⇒ ADR-099 dated 段（2026-12-28 · G-4/G-9/G-10）已按此落地 |
| 2 | **NB-1 · 主审账本 §3 闭环表**更新为新 AC 编号 | ✅ **已更新**（见上方 §3 · 已改为现行 A1–A7 编号 + 补 G-3b / G-4b / G-8 / G-9 / G-10 / R-1 / R-3 行） |
| 3 | 判据修订的条数口径 | ⚠️ **已收敛为 2 条**（R-1 / R-2 = 判据本体被改）+ **1 条状态标注**（R-3）⇒ 94 − 2 = **92 条内容零改动**；「3 条」与「3 个 checkbox 行」两个计数**已解耦表述**（稿 1 §判据修订与状态标注清单 + §A2）· ⚠️ **第 6 轮 oracle：B6 要求统一 R-1 在稿与 ADR 两侧的定性** ⇒ **已按「口径甲」改为「文本核验口径澄清 · 非范围收窄」**（稿 1 §判据修订清单 R-1 · §What Changes G-5 · §A2① 三处；ADR-096 侧 dated 段与 V1 行尾**本就**写「核验口径澄清 · 不改 D1 决策原文」⇒ **两侧现已一致**）⇒ ⇒ 「10 个文件中 9 个是后续 change 的改动」**已更正为「10 个全部是 `86faeed3` 之后的改动」** |
| 4 | R-1 / R-2 的措辞真实性 | ✅ **已修**：「修订后可勾选且恒绿」「要检查的内容不变」两处不实措辞**已删** ⇒ 改为如实登记「**核验区间被收窄**」；Impact 的「恒红→恒绿」句**已改** |
| 5 | A6① 的条件尾巴（「若 critic 判属，则按双审路径处理」） | ✅ **已删** ⇒ **无条件 oracle → critic（arch 档）双审**（`build.md:593` 的豁免条件因本批改 Verification 章勾选状态而不成立） |
| 6 | 13 篇载体集口径 | ✅ **已统一为 13 篇**（`ADR-092`~`ADR-102` 11 篇 + `ADR-077` + `ADR-083`）⇒ 稿 1 的 §载体 / §In Scope 两处同步；**并显式区分「载体 13 篇」与「判据 94 条」两个分母** |
| 7 | A3 的「④」重复编号 + 残留校验自噬假红 | ✅ **已修**：编号改 ①–⑧；残留校验 MUST 用**带 `openspec/changes/` 前缀的完整旧路径**（6 个串）且**覆盖全部 9 个涉及文件** |
| 8 | 取证工具的假 PASS 族 | ✅ **已修**：`.planner-ac-verify.py` 改造为 **dry-run 候选命令建议器**（**不判定满足/未满足 · 不执行 · 不写 ADR**）⇒ 旧产物 `.planner-ac-verify-result.md` 的假 PASS 结论**已作废**（改为「作废 + 指向 §7 与新候选表」）；候选表 = `.rddf/state/.planner-ac-candidates.md`；`--self-test` 11 组判据全绿（投毒 `;` 必拒 · 投毒 `$(...)` 必拒 · 「FAIL 阈值」不误判 · 多候选不短路） |
| 9 | ADR-099 G-4 dated 段的「撤销触发点（唯一 owner）」自相矛盾 | ✅ **已修**：改为**按行分账**（9 行 → `ch-riscv-full-soc-2026-12` A9 · 1 行（V5）→ `ch-riscv-soc-multiprotocol-2026-12` A9）⇒ 两家 A9 的撤销范围**互斥且并集 = 10 行**；G4-2 的「上表 6 项」已改「10 行」；G4-3 改为「每一行在其对应承接方的 A9 落地时同批撤销该行」 |
| 10 | 承接稿的撤销 AC 空挂 | ✅ **已补**：full-soc A9 补 **9 行**明细表 + multiprotocol 补 **A9**（**1 行**明细表）⇒ 此前 multiprotocol 全文 0 命中「撤销」的空挂已消除 |
| 11 | oracle 复审轮次 | 第 1–5 轮处方**逐条落地**；**第 6 轮复审（用户 2026-12-28 明确批准）已发** ⇒ 判定行见本文件 §8 |
| 12 | critic 预算 | arch 档首次审稿**无条件**（见 §8 · 与 oracle 第 6 轮**顺序不可颠倒**：oracle 先、critic 后） |

### 6.2 dated 状态更新（**2026-12-28 · oracle 第 6 轮（arch 档 · 用户批准）的 REJECT 处置**）

> ⚠️ **本段是 dated 追加 · 不修改上方 §6 / §6.1 的历史快照**。oracle 第 6 轮判定 **REJECT**（6 BLOCKER + 6 SHOULD_FIX + 若干文档卫生项）⇒ 逐条处置如下。

| # | oracle BLOCKER | 处置 |
|---|---|---|
| **B1** | `ADR-099` V6 被误打勾 —— R-2 只收窄了 `REGISTERED_SOC`，其余子项（覆盖表 4 行 / `.non-product-lines` 3 行 / `CH_TRACKED_EXAMPLE_TARGETS` 2 TB / ADR-077 D4′ 枚举 2 项 / `address-map-sites.tsv` 4 常量）仓内**未落地** ⇒ 护栏 `exit 0` 不能代表整条被覆盖 | ✅ **已撤回勾选** → `- [ ]` + 行尾 `分期延后：ch-riscv-full-soc-2026-12`（并注明 `address-map-sites.tsv` 常量登记另由 `interconnect-address-map-sites-registration-2026-12` 承接）⇒ 台账 `99-6` 同步改写（**未扩大 R-2、不新增第 3 条判据修订**） |
| **B2** | `ADR-098` V4 被误打勾 —— mini 侧已满足，但 `ch-riscv-full-soc`（I/D cache）目录不存在 · `S=2` full SoC 微程序用例未落地 | ✅ **已撤回勾选** → `- [ ]` + 行尾 `分期延后：ch-riscv-full-soc-2026-12`（行尾列出 mini 侧已满足项与 full 侧未落地项）⇒ 台账 `98-4` 的承接方改写（去掉冒充 SoC full 证据的 CRSP `ch-dev` AC 与 CCTGC2 MemBridge A7 ⇒ full 部分标**形态②** RFS） |
| **B3** | G-4 的 6 处「原文逐字不改」与实际 diff 相反（6 行均被原地插入 `⚠️` 指针）⇒ 且 A2② 仍把 `D7②` 写进「改为」目标 | ✅ **已按方案甲统一**（稿 1 §范围 G-4 行 · §What Changes G-4 条 · §A2② · 本文件 §6.1 #1）= **判据本体改写仅 `V1⑤` / `V6`** + **原决策文字逐字保留 + 只插 `⚠️` 导航指针**（同 G-3 形态）⇒ A2② 已删去 `/ D7②` 的「改为」目标 |
| **B4** | 账本 §3 闭环表有错指 / 悬空引用 / 重复计数 | ✅ **已修**：SF-5 行去掉 `A5（dated 载体）`（G-4 的 dated 载体归 A2②）· G-4b 行改为**真实存在的 AC**（稿 1 A2② 已真实写入 G-4b 的 4 项 dated 内容）· 补充表删除重复的 R-1 行（改由 SF-6 行承载）· 「6 补充条目」改为 **5** · R-3 行的 G/N 改为 **`G-6（即 R-3）`** |
| **B5** | `ADR-098` / `ADR-099` 的 AC 映射字段行与台账及实际承接方冲突；证据表承诺的「AC 标题 / proposal 行号」列不存在；RFS 对 V4 的覆盖悬空 | ✅ **已修**：两篇的 AC 映射字段行按台账真实结论重写（ADR-098：V6 → CRMS/A5；V4 full 部分 → 形态② RFS；V5 多协议部分 → 形态② RMP；V8 → 回填已由本批 G-1b 执行）· ADR-099 的 V4 改为「RFS **仅部分覆盖** + V4②③⑥ 落点 = 待 P0 后回填」⇒ **V4 整体不可勾选**（已撤回）· 字段行的 §7 指针改为「§7.3 逐条证据表 + **§7.6 索引**（AC 标题与 proposal 行号）」· 稿 1 `:172` 与 A3② 已统一为同一粒度 · `G4-2` 措辞改为「**逐项语义一致**」+ 允许「待 P0 后回填」的落点（**禁悬空引用**）· RFS A9 的 `V4②③⑥` 行落点已改为「待 P0 后回填」 |
| **B6** | R-1 在稿里写「实质变更 / 核验区间收窄」、在 ADR 里写「口径澄清 / 不改任何条款」⇒ 定性互斥；且「10 个中 9 个」数字错 | ✅ **已按口径甲统一**：稿 1 三处（R-1 行 · §What Changes G-5 · A2①）改为「**文本核验口径澄清 · 非范围收窄**」（右端点钉死为固定双端点 `83380118 → 86faeed3` · **不扩大也不缩小** ADR-094 §7.2 已签批的实施期义务 · 同族 V4/V7/V3 未改判据本体直接打勾）⇒ 与 ADR-096 dated 段 + V1 行尾**一致** ⇒ 数字更正为「**10 个全部**是 `86faeed3` 之后的改动」 |

| # | oracle SHOULD_FIX（中 / 低影响） | 处置 |
|---|---|---|
| SF-1 | 台账 92-7 / 93-8 写「行尾注记」但 ADR-092 / ADR-093 该行无注记；ADR-092 dated 段的 `DUAL_BACKEND_TEST_PAIR` 「21 条」失实 | ✅ 台账措辞改为「该行**未附**行尾注记 ⇒ 证据只在本台账」；ADR-092 dated 段数字更正为「**宏调用 8 处**（= 16 个 dual `TEST_CASE`，另含 16 个普通 `TEST_CASE`）」 |
| SF-2 | §7.2 的 CCSN-GC / FAL 归档路径错；92-4 / 93-7 / 94-3 / 95-5 的命令写成 `<base>..HEAD`（违反 §7.1 规则 1） | ✅ 路径更正（`2026-12-21-…gap-closure` / `2026-12-27-fabric-assembly-layer`）；四条命令全部改为**固定双端点**（`<base> <归档 commit>`）并记录**今日实跑输出** |
| SF-3 | `ADR-094` V7 父项打勾但 4 个子项未勾 | ✅ 4 个子项**已勾上**（落地核对：`ADR-092:50-52` · `ADR-093:52-54` · 主题文档 `:5,:63,:79` · `README.md:14`）⇒ 并在 §7.5 写明「统计只含 11 篇**顶格** checkbox，不含缩进子项」 |
| SF-4 | 台账 101-9 写「目录不存在」失实；92-1 缺 mock 协议实例化证据 | ✅ 101-9 改为「目录**存在**（4 个 `.md`）但 `fabric`/`legacy`/`V6` **0 命中**」；92-1 补 ctest `test_interconnect_core` 证据 |
| SF-5 | `ADR-083` 新增 4 条 `G8-x` 未登记收口 | ✅ `G8-4` **勾上**（实测探针 include 列表 = `cpu/riscv/rv32i_mem_map.h` + `<cstdio>`，不含 `examples/`）+ 证据；`G8-1..G8-3` 保持未勾 + 行尾 `分期延后：interconnect-address-map-sites-registration-2026-12` ⇒ 登记见 §7.7 |
| SF-6 | V11 取证命令跨过了中间插入的提交 | ✅ 命令改为 `git diff --name-only 15e39da6~1 15e39da6 -- …`；「不可隔离」写准为「按**提交 / 区间粒度**不可隔离」 |
| 文档卫生 | 稿 1 HI-16 残留「5 MISSING → 0」；稿 1 「反向引用对象是 ADR-093 V8」略排他；RFS frontmatter 括号断裂 / 加粗嵌套 / 缺分号 / 过期句；`improvement-suggestions.md` 两行索引陈旧；`ADR-100:252` 缺空格 | ✅ 全部同批修正 |


---

## 7. 逐条验收收口（§1 的「主审账本」在语义转向后的主载体 · 2026-12-28 起）

> **语义**：ADR 的 Verification 段 = **勾选清单** —— **代码满足才打勾**；判据**内容**不因执行困难而改写。
> **本节是唯一的取证台账**：列 = `ADR / V·子项 | 承接方（G-1b 映射）| 当前代码核对结论 | 复现命令（固定双 commit）或 ctest target | 输出摘要 | 来源 verify 报告锚点 | 最终勾选 / 未满足原因`。
> **落笔顺序**：先填本表 ⇒ 再据本表改 ADR 的 `- [x]` / `- [ ]` + 行尾原因 ⇒ ADR 的 `- **AC 映射**:` 字段行只放**精简指针**（指向本节）。

### 7.1 取证规则（判据级）

1. **历史一次性「零 diff / 基线」判据** ⇒ 核验区间 = **该判据所属 change 的实施基线 commit → 实施终点 commit**，命令一律 `git diff <c1> <c2> -- <paths>`（**双 commit**）⇒ **禁止**单 commit `git diff <base>`（比的是工作区）· **禁止**拿当前 HEAD 或本批 `<BASE>` 作右端点。
2. **多份验收报告** ⇒ 同一 V 子项关联主 change + `gap-closure` / `test-gap-closure` 时 ⇒ **按时间序核对全部相关报告 + 当前代码** ⇒ 既不得只凭首份报告的 `partial` 判未满足，也不得只凭归档判满足。
3. **归档 ≠ 满足** ⇒ 每条勾选须带**命令或 ctest target 证据**。

### 7.2 承接方代号表（本表用）+ 证据源标记

| 代号 | change / improvement | 状态 | 归档路径 |
|---|---|---|---|
| **GIA** | `generic-interconnect-architecture-2026-12` | 已归档 | `openspec/changes/archive/2026-12-18-generic-interconnect-architecture-2026-12/` |
| **IRPA** | `interconnect-real-protocol-adapters-and-examples` | 已归档 | `openspec/changes/archive/2026-12-19-interconnect-real-protocol-adapters-and-examples/` |
| **ALR** | `axi4-legacy-retirement-2026-12` | 已归档 | `openspec/changes/archive/2026-12-26-axi4-legacy-retirement-2026-12/` |
| **CCSN** | `ch-cache-stream-native-2026-12` | 已归档 | `openspec/changes/archive/2026-12-22-ch-cache-stream-native-2026-12/` |
| **CCTGC** | `ch-cache-test-gap-closure-2026-12` | 已归档 | `openspec/changes/archive/2026-12-22-ch-cache-test-gap-closure-2026-12/` |
| **CCMB** | `ch-cpu-mem-bridge-2026-12` | 已归档 | `openspec/changes/archive/2026-12-21-ch-cpu-mem-bridge-2026-12/` |
| **CCSN2** | `ch-cpu-stream-native-2026-12` | 已归档 | `openspec/changes/archive/2026-12-20-ch-cpu-stream-native-2026-12/` |
| **CCSN-GC** | `ch-cpu-stream-native-gap-closure-2026-12` | 已归档 | `openspec/changes/archive/2026-12-21-ch-cpu-stream-native-gap-closure-2026-12/` |
| **CCIC** | `ch-cpu-isa-independent-core-2026-12` | 已归档 | `openspec/changes/archive/2026-12-21-ch-cpu-isa-independent-core-2026-12/` |
| **CCTGC2** | `ch-cpu-test-gap-closure` | 已归档 | `openspec/changes/archive/2026-12-23-ch-cpu-test-gap-closure/` |
| **CRMS** | `ch-riscv-mini-soc-2026-12` | 已归档 | `openspec/changes/archive/2026-12-24-ch-riscv-mini-soc-2026-12/` |
| **CRSP** | `ch-riscv-soc-product-shape-2026-12` | 已归档 | `openspec/changes/archive/2026-12-24-ch-riscv-soc-product-shape-2026-12/` |
| **SCL** | `stream-component-library-2026-12` | 已归档 | `openspec/changes/archive/2026-12-26-stream-component-library-2026-12/` |
| **FAL** | `fabric-assembly-layer` | 已归档 | `openspec/changes/archive/2026-12-27-fabric-assembly-layer/` |
| **NRL** | `noc-routing-layer` | 已归档 | `openspec/changes/archive/2026-12-27-noc-routing-layer/` |
| **RFS** | `ch-riscv-full-soc-2026-12`（improvement） | **approved（待 builder P0）· change 未 P0** | — |
| **RMP** | `ch-riscv-soc-multiprotocol-2026-12`（improvement） | **approved（待 builder P0）· change 未 P0** | — |

> **证据源标记**（两类，**不得混用**）：
> - **【新】** = **本次会话（2026-12-28）实跑**的只读命令 + 真实输出摘要。
> - **【档】** = **归档验收报告**记录的实跑输出（命令 + 观测量）⇒ ⚠️ **本次未重跑 ctest / 示例二进制**：宿主**无 `build/` 树**（`ls build` = 不存在）⇒ 属**环境信号**（非判据信号）⇒ **不得**读成「未满足」，也**不得**据此声称今日已复跑。
> - ⇒ **判据是否满足由「该判据要检查的东西是否被证据覆盖」判定**，**不是**由「脚本 exit 0」判定（治理教训 · 假 PASS 族）。

### 7.3 逐条取证台账（**94 条全覆盖** · 2026-12-28 填毕）

#### ADR-092（7 条：V1–V6 + 1 条非 V 编号）

| # | V | 承接方 · AC | 复现命令 / ctest target | 输出摘要（+ 报告锚点） | 结论 |
|---|---|---|---|---|---|
| 92-1 | V1 L1 协议无关性 | GIA · A1 | `bash scripts/verify_interconnect_protocol_isolation.sh`（+ `--self-test`） | **【新】** rc=0 `✅ interconnect protocol isolation: PASS`；**【档】** §3.3 自检（注入协议 token 必红 / 注入规范字段名必绿）PASS + **mock 协议实例化子句** = ctest `test_interconnect_core`（`tests/test_interconnect_core.cpp:14-15` 仅 include canonical + core 头 · 无 `proto/` 引用 · 直接实例化 Core） — `generic-interconnect-architecture-2026-12-verify.md` §3.3 | ✅ 满足 |
| 92-2 | V2 三家族强制 pilot | GIA · A2a–A2d | ctest `test_interconnect_dual`（3 pair）/ `test_interconnect_wide`（1 pair + emit/lint）；`ctest -R 'test_interconnect_(core\|mem_mapped\|wide)'` | **【档】** §4「3/3 PASS」；§3.1 逐拍手推表 == 观测（W-before-AW skid 深度 1 / DECERR 读 2 拍 `len+1` + 末拍 `last=1` + ID 回显）；变异 M1–M4 逐条 RED → 还原重建 GREEN — 同上 §3.1/§3.2/§4 | ✅ 满足 |
| 92-3 | V3 编译期拒收 | GIA · A3 | ctest 编译负例族（`test_interconnect_*` 共 19 个 = 7 单测/双后端 + 11 编译负例 + 1 正例对照） | **【档】** §3.4 计数一致（`CTEST_TOTAL` lib 297→316 / `VERILATOR_E2E_TOTAL` lib 89→91 / `PAIRS` 357→361）；负例 diagnostic 含固定 `static_assert` 子串 — 同上 §3.4 | ✅ 满足 |
| 92-4 | V4 既有回归零变化 | GIA · A4 | `git diff --name-only 2fbc73e6 94effb0b -- include/chlib include/core include/bundle include/axi4 src examples/stream examples/stream-full-core examples/stream-full-soc examples/spinalhdl-ported`（**固定双端点** · 基线 → GIA 归档 commit） | **【新】** 输出**为空**（0 文件）⇒ 保护面零 diff 成立；**【档】** §4 记录的同口径 diff 亦为「空」 — 同上 §4 | ✅ 满足 |
| 92-5 | V5 规范字段/表示 | GIA · A5 | `bash scripts/verify_interconnect_field_contracts.sh`（+ `--self-test`） | **【新】** rc=0 `✅ interconnect field contracts: PASS`；**【档】** §3.2 M3（丢弃 `ExtraHeader` ⇒ RED → 还原 GREEN）+ §3.1（哨兵字段跨 Core 逐位不变） — 同上 §3.2 | ✅ 满足 |
| 92-6 | V6 边界（core 无路由算法 + 护栏登记） | GIA · A7/A8 | `bash scripts/verify_interconnect_fabric_boundary.sh`（+ `--self-test`） | **【新】** rc=0 `verify_interconnect_fabric_boundary: OK`；**【档】** §3.4 新护栏已登记 `ci.yml` / `guard-reachability.md` / 根 `AGENTS.md` — 同上 §3.4 | ✅ 满足 |
| 92-7 | 跨族桥接 / WRAP / 多 outstanding（**非 V 编号** · 范围排除陈述） | 形态③（无承接 change AC） | `grep -rn 'InterconnectCrossFamilyGuard' include/` | **【新】** 禁止隐式跨族连接的类型约束在位；D2「延后另立 ADR」已被 ADR-098 `ChCpuMemBridge` 承接并落地（`include/ch-cpu/core/mem_bridge.h` + 字段契约表 29 行 + `test_ch_cpu_mem_bridge` 5/5） — `ADR-092` dated addendum（2026-12-28 · R-3 状态标注）· `ch-cpu-mem-bridge-2026-12-verify.md` AC-1..AC-6 | ✅ 满足（首期范围排除仍成立；**WRAP / 多 outstanding 仍不承诺**；⚠️ **ADR-092 该 checkbox 行未附行尾注记** ⇒ 证据与理由只在本台账 · §3 的 R-3 行 ⇒ ADR 侧**零行尾改动**） |

#### ADR-093（8 条）

| # | V | 承接方 · AC | 复现命令 / ctest target | 输出摘要（+ 报告锚点） | 结论 |
|---|---|---|---|---|---|
| 93-1 | V1 适配器交付完整性 | GIA · A2a/A2b/A2c/A6（实现面）＋ IRPA · AC-1 | `bash scripts/verify_interconnect_field_contracts.sh`（+ `--self-test`） | **【新】** rc=0 `✅ interconnect field contracts: PASS`；**【档】** 11 协议各 `Ports + Adapter`（字段契约表各 6–14 行）+ `WSkid(MP&, ch_bool rst_n)` 必填 + 变异 52 行（M1–M3 flush 红→复绿 / M4b·M6b·M8b 转红）+ `ctest -R "^test_interconnect"` 44/44 — `interconnect-real-protocol-adapters-and-examples-verify.md` AC-1 | ✅ 满足 |
| 93-2 | V2 能力编译期拒收 | GIA · A3 | ctest 编译负例族（26 个 `tests/compile_fail/interconnect_*.cpp`） | **【档】** 负例 TU 含固定 `static_assert` token + `l2_err_gate.h` 有 Master/SlaveErrGate / `wlast` 排空 / ID 回显 / 读 `len+1` 拍；ctest 44/44 — 同上 AC-2 | ✅ 满足 |
| 93-3 | V3 tie 契约可追溯 | GIA · A6 | `bash scripts/verify_interconnect_field_contracts.sh` | **【新】** rc=0 PASS（登记表 250 行 · P2′ 命中 143 个 (文件, 表达式) 对） — 同上 AC-1 / AC-6 | ✅ 满足 |
| 93-4 | V4 协议矩阵完整性 | GIA · A6（主题文档面） | `bash scripts/verify_docs_links.sh`；`bash scripts/verify_openspec_delta.sh` | **【档】** 主题文档 §4 全协议已实施 + §9 P1 交付 + ADR-094/095 关联在位 + `verify_openspec_delta` R1–R4 全绿 + `verify_docs_links` PASS — 同上 AC-7 | ✅ 满足 |
| 93-5 | V5 一致性边界与预留 | GIA · A5 | `bash scripts/verify_interconnect_protocol_isolation.sh` | **【新】** rc=0 PASS；**【档】** TL-UL/TL-UH/TL-C/CHI 字段表齐全 + canonical-fields 末尾 PacketChannel opcode 命名空间表 + 闭集拒收 + 通道独立性用例 + `ExtraHeader` 用例 + proto 无 snoop/coherency/credit/retry/CRC + 窄 config payload ≤ 64 — 同上 AC-5 | ✅ 满足 |
| 93-6 | V6 扩展头与 Core 稳定性 | GIA · A2c/A7 | ctest `test_interconnect_dual`（含 `pilot_noc` ExtraHeader 用例） | **【档】** §3.2 M3（`pilot_noc` 丢弃 `ExtraHeader` ⇒ `ch0_extra` 恒 0 ⇒ RED）→ 还原重建 GREEN — GIA 报告 §3.2 | ✅ 满足 |
| 93-7 | V7 边界保持（既有契约测试全绿 + 改动为空） | GIA · A4/A2d/A7 | `git diff --name-only 68de7fe8 612187b7 -- include/chlib include/core include/bundle include/axi4 src examples/axi4 examples/stream`（**固定双端点** · 基线 → IRPA 归档 commit）；`ctest -R "^test_interconnect"` | **【新】** 输出**为空**（0 文件）⇒ 旧面零变化成立；**【档】** `68de7fe8..e357156a` 保护路径无提交 + ctest 44/44 — IRPA 报告 AC-3 | ✅ 满足 |
| 93-8 | V8 跨族桥接 | 形态③（无承接 change AC · 范围排除陈述） | `grep -rn 'InterconnectCrossFamilyGuard' include/` | **【新】** 禁止隐式跨族连接仍生效；唯一获批的单拍桥已由 ADR-098 落地（其余跨族桥接 / WRAP / 多 outstanding 仍不承诺） — `ADR-092` dated addendum（2026-12-28） | ✅ 满足（**ADR-093 该 checkbox 行未附行尾注记** ⇒ 证据与理由只在本台账；指向 ADR-092 dated 段（2026-12-28 · R-3 状态标注）+ `InterconnectCrossFamilyGuard` 的禁止隐式跨族连接约束） |

#### ADR-094（11 条）

| # | V | 承接方 · AC | 复现命令 / ctest target | 输出摘要（+ 报告锚点） | 结论 |
|---|---|---|---|---|---|
| 94-1 | V1 协议完整性 | IRPA · AC-1 | `bash scripts/verify_interconnect_field_contracts.sh` | **【新】** rc=0 PASS；**【档】** 11 协议各 `Ports + Adapter` + 字段契约表 + 变异 52 行 — IRPA 报告 AC-1 | ✅ 满足 |
| 94-2 | V2 能力 fail-closed | IRPA · AC-2 | ctest 编译负例族 + `ctest -R "^test_interconnect"` | **【档】** 26 个负例 TU + 固定 token + `wlast` 排空 + ID 回显 + 读 `len+1` 拍 + WRAP/narrow/`len!=0`/TL Denied 运行期用例；44/44 — 同上 AC-2 | ✅ 满足 |
| 94-3 | V3 旧面零变化 | IRPA · AC-3 | `git diff --name-only 68de7fe8 612187b7 -- include/chlib include/core include/bundle include/axi4 src examples/axi4 examples/stream`（**固定双端点** · 基线 → IRPA 归档 commit） | **【新】** 输出**为空**（0 文件）；**【档】** `68de7fe8..e357156a` 保护路径无提交 — 同上 AC-3 | ✅ 满足 |
| 94-4 | V4 AXI4 Full/Lite 新层行为 + 复位 | IRPA · AC-4 | ctest `test_interconnect_*`（axi4_full 7 用例 + axi4_lite 5 用例） | **【档】** single/INCR/FIXED/W-before-AW/ID echo/runtime WRAP/narrow/slave `len!=0`/reset flush 全覆盖；M1/M2/M3 去 flush 变异红→复绿 — 同上 AC-4 | ✅ 满足 |
| 94-5 | V5 TL/CHI 边界与映射 | IRPA · AC-5 | `bash scripts/verify_interconnect_protocol_isolation.sh` | **【新】** rc=0 PASS；**【档】** TL-UL/TL-UH/TL-C/CHI 字段表 + 闭集拒收 + 通道独立性 + 无支持宣称 — 同上 AC-5 | ✅ 满足 |
| 94-6 | V6 结构与护栏 | IRPA · AC-6 | `bash scripts/verify_interconnect_protocol_isolation.sh` / `verify_interconnect_field_contracts.sh` / `verify_interconnect_window_guard.sh` / `verify_examples_interconnect_emit.sh`（各 + `--self-test`） | **【新】** 前三者 rc=0 PASS；**【档】** 4 护栏已登记 `ci.yml`（含 self-test）+ guard-reachability 双向（行 71）+ self-test rc=0 + `verify_agents_size` PASS — 同上 AC-6 | ✅ 满足（`verify_examples_interconnect_emit.sh` 今日**不可判定**：缺 12 个示例二进制 ⇒ 无 `build/` 树 ⇒ **环境信号** ⇒ 证据取归档报告 AC-10） |
| 94-7 | V7 取代/修订落盘清单 | IRPA · AC-7 | `bash scripts/verify_openspec_delta.sh`；`bash scripts/verify_docs_links.sh` | **【档】** 主题文档 §4 全协议已实施 + §9 P1 交付 + ADR-094/095 关联在位 + R1–R4 全绿 + docs_links PASS — 同上 AC-7 | ✅ 满足 |
| 94-8 | V8 弃用登记（按符号断言） | ALR · AC-1 | `bash scripts/verify_public_api_visibility.sh`；`awk '/已弃用（尚未移除）/' .rddf/checks/public-api-surface.md` | **【新】** rc=0 `✅ verify_public_api_visibility: PASS`；**【档】** 已弃用章数据行 = 6（既有 2 + 新增 4）· 4 符号命中 · 章标题等值 1 · 窗口+指引 4 · 禁粗体 0 · `EXPECTED_REMOVAL_ROWS=37` 不变 — ALR 报告 AC-1 | ✅ 满足 |
| 94-9 | V9 公开公告（CHANGELOG） | ALR · AC-8 | `grep -n 'AxiLiteSlave\|AxiToAxiLiteConverter\|AxiLiteToAxiAdapter\|AxiLiteMatrix2x2' docs/CHANGELOG.md` + 3 个短语逐字核对 | **【新】** `docs/CHANGELOG.md` `## 2026-12-25`「legacy AXI4 退役 R1 批次」条**非空**且**逐字含** 4 个符号名 + 「不建议新设计采用」+「暂无可执行替换路径」+「复审目标日 2027-06-30」 | ✅ 满足 |
| 94-10 | V10 就绪矩阵的锚点存在性 | ALR · AC-1/AC-8 | `grep -n 'axi-slave-conformance\|axi-interconnect-routing' docs/adr/ADR-094-*.md`；`grep -n 'test_axi_lite_slave_conformance\|test_axi_lite_matrix_2x2' tests/CMakeLists.txt` | **【新】** 就绪矩阵 4 行齐（`#1`/`#2` capability = `axi-slave-conformance` · `#3` 明文「⚠️ 无 capability 管辖」· `#4` = `axi-interconnect-routing`）+ `#2`/`#3`「⚠️ 仓内零库级测试」如实登记 + 两个行为测试 target **已注册** ctest（`tests/CMakeLists.txt:1097` / `:1131`） | ✅ 满足 |
| 94-11 | V11 弃用登记批的零改动面（口径限定 · 不与 byte_lane 批次冲突） | ALR · AC-3..AC-6 | `git diff --name-only 15e39da6~1 15e39da6 -- include/axi4 include/cpu openspec/specs tests`（**该 change 的实施提交窗口** · 前一提交 → `15e39da6`） | **【新】** `include/axi4/AGENTS.md` + `include/axi4/byte_lane.h` **非空** ⇒ 字面口径「`include/axi4/**` 等 diff **全为空**」**不成立**；根因 = **弃用登记批与 `byte_lane` 中立化同处一个提交**（`15e39da6`）⇒ **按提交 / 区间粒度不可隔离**（`byte_lane` 的改动虽集中在 `byte_lane.h` 与 `AGENTS.md`，但与弃用登记同提交）⇒ 判据的「口径限定」在验收时**不可机判** | ⚠️ **未满足** — 未实施：V11 的「口径限定 · 不与 byte_lane 批次冲突」不可机判（弃用登记批与 byte_lane 中立化同提交 ⇒ 无法按批隔离；字面口径不成立）⇒ 判据本体**内容零改动**（如实登记）⇒ 见 §7.4 旁项发现 P-1 |

#### ADR-095（6 条）

| # | V | 承接方 · AC | 复现命令 / ctest target | 输出摘要（+ 报告锚点） | 结论 |
|---|---|---|---|---|---|
| 95-1 | V1 目录/文件齐全 | IRPA · AC-8 | `ls examples/interconnect/*_example_top.h`；`grep -rl '^int main' examples/interconnect` | **【档】** 12 个 `*_example_top.h` + 12 个 `tb_*_example.cpp` + `AGENTS.md` + `CMakeLists.txt` 存在 + 无 `TEST_CASE` + `^int main` 仅命中 12 个 tb — IRPA 报告 AC-8 | ✅ 满足 |
| 95-2 | V2 可运行 | IRPA · AC-9 | `./run_all_ported_tests.sh`（示例子集） | **【档】** 12 示例日志全 `RESULT: checks=N fails=0`；`EXAMPLE_TIMEOUT_SECONDS=120` 下 47 PASS / 0 FAIL / 0 TIMEOUT — 同上 AC-9 | ✅ 满足 |
| 95-3 | V3 登记/守恒 | IRPA · AC-9 | `bash scripts/verify_examples_rtl_sim_coverage.sh` | **【新】** rc=0 `✅ verify_examples_rtl_sim_coverage: PASS（守恒 49 == 24 ∪ 25 · 落选登记完备 · 列纯度）`；**【档】** tracked 含 12 个 `tb_ic_*`（47 == 23 ∪ 24）— 同上 AC-9 | ✅ 满足 |
| 95-4 | V4 emit-only smoke（机器执行） | IRPA · AC-10 | `bash scripts/verify_examples_interconnect_emit.sh`（+ `--self-test`） | **【新】** 今日 rc=1 `❌ interconnect emit smoke: FAIL (12)` ⇒ **12 个示例二进制缺失**（`build/examples/interconnect/tb_ic_*`）⇒ **环境信号**（无 `build/` 树）⇒ **不判未满足**；**【档】** 正常模式 PASS + `--self-test` PASS（投毒转红→还原复绿） — IRPA 报告 AC-10 | ✅ 满足（依据归档报告实跑记录；今日重跑受阻于无 `build/` 树） |
| 95-5 | V5 既有面/簿记 | IRPA · AC-11 | `git diff --name-status e357156a 612187b7 -- examples/axi4 examples/stream tests`（**固定双端点** · 基线 → IRPA 归档 commit） | **【新】** `examples/axi4/**` 与 `examples/stream/**` **零 M 行**（既有面未动）⇒ M 行仅 `tests/CMakeLists.txt`（登记面）+ `tests/test_interconnect_dual.cpp` / `tests/test_interconnect_mem_mapped.cpp`（**本产品线首批（GIA）创建的测试源** · IRPA 在其上**追加**协议适配器用例 ⇒ 不属「仓内既有稳定面」）；**【档】** AGENTS/CMake/tsv 锚点与 47/24 计数同步 + `verify_agents_size` PASS — 同上 AC-11 | ✅ 满足 |
| 95-6 | V6 边界（示例只演示 D3 cap 内行为） | IRPA · AC-5/AC-7 | `bash scripts/verify_interconnect_protocol_isolation.sh`；`bash scripts/verify_docs_links.sh` | **【新】** rc=0 PASS（协议隔离）；**【档】** TL-C/CHI 示例为点对点独立通道链路并显式标注 + 无 snoop/coherency/credit/retry/CRC 宣称 + 主题文档 §4 在位 — IRPA 报告 AC-5/AC-7 | ✅ 满足 |

#### ADR-096（8 条）

| # | V | 承接方 · AC | 复现命令 / ctest target | 输出摘要（+ 报告锚点） | 结论 |
|---|---|---|---|---|---|
| 96-1 | V1 边界 / 零 `include/cpu` / 旧线零改动 / spec delta | CCSN2 · A1（+ CCSN-GC · A7） | `git diff --name-only 83380118 86faeed3 -- include/cpu include/axi4 include/interconnect src include/chlib include/core include/bundle include/utils`（**固定双端点**） | **【新】** 输出**为空** ⇒ 保护面零 diff 成立（这是 R-1 修订后的**可勾选**形态；原「浮动 HEAD」口径恒红）；**【档】** `verify_ch_cpu_no_cpu_dep.sh` OK + self-test PASS + `verify_openspec_delta.sh` 绿 — `ch-cpu-stream-native-2026-12-verify.md` AC-1 · `ch-cpu-stream-native-gap-closure-2026-12-verify.md` A7 | ✅ 满足（**维持已勾** · R-1 已把口径改为固定双端点） |
| 96-2 | V2 通道模型 / profile 与字段契约登记 | CCSN2 · A2 | `bash scripts/verify_interconnect_field_contracts.sh` | **【新】** rc=0 PASS；**【档】** canonical-fields 22 行 + adapter-field-contracts 14 行 + 模板参数编译负例 ×4 + 正例对照 + adapter 用例 47 + 16 断言 — CCSN2 报告 AC-2 | ✅ 满足 |
| 96-3 | V3 stream 契约与组件级判据 | CCSN2 · A3（**partial**）→ CCSN-GC · A1–A5（PASS） | ctest `test_ch_cpu`（`[ch-cpu V3 …]` 用例族） | **【档·时间序】** 主报告（2026-12-20）AC-3 = **partial**（4 项缺口：半笔写复位 / early-DW 孤儿 DW / `len!=0`·`last!=1` 运行期闭集拒收 / `valid` 不依赖 `ready` 的静态判据）⇒ **后继 gap-closure 报告（2026-12-22）A1–A5 全 PASS**（early-DW 暂存槽 + 孤儿 DW 脉冲 / 闭集拒收 / 半笔写复位 + tag 回绕 / `valid` fanin 机判 + 负例 / 共享 RAM 单拍 R 仲裁）⇒ **4 项缺口全闭合** — CCSN2 报告 AC-3 + CCSN-GC 报告 A1–A5 | ✅ 满足（多报告按时间序核对 ⇒ 不以首份 `partial` 判未满足） |
| 96-4 | V4 ISA 语义验收 | CCSN2 · A4 | ctest `test_ch_cpu`；官方 riscv-tests `rv32ui-p-*` 40 片 | **【档】** 官方 40/40 PASS（tohost=1 · 共 67407 拍 · 含 `tohost=3` 负向对照）+ `test_ch_cpu` 21 cases / 295 assertions 全过 — CCSN2 报告 AC-4 | ✅ 满足 |
| 96-5 | V5 示例 / 登记守恒 | CCSN2 · A5 | `bash scripts/verify_examples_rtl_sim_coverage.sh` | **【新】** rc=0 PASS（守恒 49 == 24 ∪ 25）；**【档】** `tb_ch_riscv_mini` `RESULT: checks=16 fails=0` + emit smoke + self-test PASS + examples/CMakeLists 47→48 + runtime budget g1–g8 登记一致 — CCSN2 报告 AC-5 | ✅ 满足 |
| 96-6 | V6 实例化点驱动完整 / 护栏登记 | CCSN2 · A6 | `bash scripts/verify_input_port_required_registry.sh` / `verify_rst_n_wiring.sh` / `verify_port_naming.sh` / `verify_no_duplicate_rv32i_headers.sh` | **【新】** `verify_no_duplicate_rv32i_headers` rc=0 `✅ PASS`；**【档】** 10 个 ch-cpu 组件 `rst_n` 登记并各有判别性实例化用例 + 4 条护栏 PASS + R8b 显式不纳入（理由落 `include/ch-cpu/AGENTS.md`） — CCSN2 报告 AC-6 | ✅ 满足 |
| 96-7 | V7 首期边界登记可见 | CCSN2 · A7（**partial**）→ CCSN-GC · A2/A3（PASS） | ctest `test_ch_cpu`（L1 负例 + 半笔写复位用例） | **【档·时间序】** 主报告 AC-7 = **partial**（L1 的 `len!=0`/`last!=1` 拒收与半笔写复位负例测试缺失）⇒ **gap-closure A2/A3 PASS**（闭集拒收 + 半笔写复位 / 复位后陈旧 R 丢弃 + tag 续号）⇒ 缺口闭合 — CCSN2 报告 AC-7 + CCSN-GC 报告 A2/A3 | ✅ 满足 |
| 96-8 | V8 文档 / 簿记与护栏 | CCSN2 · A8 | `bash scripts/verify_guard_reachability.sh` / `verify_docs_links.sh` / `verify_agents_size.sh` / `verify_openspec_delta.sh` | **【档】** 6 条护栏 PASS + `CTEST_TOTAL` 锚点一致（lib=355+3+13）+ `BUILD_DIR=… bash scripts/verify_test_counts.sh` PASS — CCSN2 报告 AC-8 | ✅ 满足 |

#### ADR-097（6 条）

| # | V | 承接方 · AC | 复现命令 / ctest target | 输出摘要（+ 报告锚点） | 结论 |
|---|---|---|---|---|---|
| 97-1 | V1 目录与依赖边界 | CCIC · A1 | `git diff --name-only ddf2aea1 46be41dd -- include/cpu include/axi4 include/interconnect src include/chlib include/core include/bundle include/utils`（**固定双端点**） | **【新】** 输出**为空** ⇒ 保护面零 diff；**【档】** `core/`(12) + `riscv/`(8) 分层 + `grep -rn 'ch-cpu/riscv\|include/cpu' include/ch-cpu/core` 无命中 + `verify_ch_cpu_no_cpu_dep.sh` PASS + self-test PASS + `verify_header_self_contained.sh` PASS（256 头中 242 可单独编译） — `ch-cpu-isa-independent-core-2026-12-verify.md` A1 | ✅ 满足（**维持已勾**） |
| 97-2 | V2 ISA 契约完备 | CCIC · A2 | ctest `test_ch_cpu_positive_control_compile_ok`（+ 3 编译负例） | **【档】** `core/isa_contract.h` 定义 traits/payload/hook + `Rv32iIsa` 全 hook + 负例 TU（`kXlen`/`wb_decode`/`SystemState`）+ 正例 ctest 368 PASS + `grep` 无 RV32I 专有标识 — CCIC 报告 A2 · CCTGC2 报告 A13 | ✅ 满足 |
| 97-3 | V3 兼容面 | CCIC · A3 | `bash scripts/verify_header_self_contained.sh` | **【新】** rc=0 `✅ verify_header_self_contained: PASS`（275 头中 261 可单独编译 · 14 分片头按设计豁免 · 豁免名单与实际失败集合完全一致）；**【档】** 14 个根转发头 + `riscv/rv32i_compat.h` 别名 + 兼容契约 ctest 364–368 全 PASS — CCIC 报告 A3 | ✅ 满足 |
| 97-4 | V4 行为不变 | CCIC · A4 | ctest `test_ch_cpu`；官方 riscv-tests 8 片 | **【档】** `All tests passed (1130 assertions in 24 test cases)`（与基线一致）+ 官方 8 片 rc=0 + 41 条 `cycles`/`retired` 逐值 diffs=0 + `RESULT: checks=16 fails=0` — CCIC 报告 A4 | ✅ 满足 |
| 97-5 | V5 ISA 无关性验证 | CCIC · A5 | `bash scripts/verify_header_self_contained.sh`；`grep -rn 'struct .*Isa\|class .*Isa' include/ch-cpu` | **【新】** header 自包含 PASS；**【档】** A1 的 C4 机判 + 自检投毒 PASS + 唯一 `Isa` 实例 = `Rv32iIsa` — CCIC 报告 A5 | ✅ 满足 |
| 97-6 | V6 文档 / 登记 / 护栏 | CCIC · A6 | `python3 scripts/lib/input_port_registry.py check`；`bash scripts/verify_input_port_required_registry.sh --self-test` | **【档】** `address-map-sites.tsv` definition 行改指 `include/ch-cpu/riscv/rv32i_mem_map.h` + 登记表 45 条全绿 + `selftest-exemption` 10/10 PASS + `openspec validate --specs` 62 passed / 0 failed + `verify_openspec_purpose.sh` PASS — CCIC 报告 A6 | ✅ 满足 |

#### ADR-098（8 条）

| # | V | 承接方 · AC | 复现命令 / ctest target | 输出摘要（+ 报告锚点） | 结论 |
|---|---|---|---|---|---|
| 98-1 | V1 ch-cache 边界 | CCSN · AC-1 | `bash scripts/verify_ch_cache_no_cpu_dep.sh`（+ `--self-test`） | **【新】** rc=0 `verify_ch_cache_no_cpu_dep: OK`；**【档】** 4 文件 + C1/C2/C3 + `.d` 闭包 + 自检投毒 PASS + 登记 `ci.yml:1614/1621` · guard-reachability:58 · AGENTS.md:418 + 保护面基线零 diff — `ch-cache-stream-native-2026-12-verify.md` AC-1 | ✅ 满足 |
| 98-2 | V2 bridge 映射与从端契约 | CCMB · AC-1..AC-6 | ctest `test_ch_cpu_mem_bridge` | **【档】** 5/5 通过 · 259 断言 · 5 个 `DUAL_BACKEND_TEST_PAIR`（读/写/norm·tag/合流/两腿装配）+ 逐字段映射表 + `norm()` 真值表 + I 腿只读特化 12 叶子 tie 0 + 字段契约表 29 行 — `ch-cpu-mem-bridge-2026-12-verify.md` AC-1..AC-6 | ✅ 满足 |
| 98-3 | V3 ChStreamCache 语义 | CCSN · AC-3..AC-5 + CCTGC · A1..A12 | ctest `test_ch_cache` | **【档·时间序】** CCSN AC-3/4/5 pass（冷 miss 恰好 `BEATS_PER_LINE` 笔 `rd_req` · 温命中 0 笔下游读 · 写穿 1+1+等 `wr_resp` · 写错误 ⇒ 失效命中行 · fill 任一拍错误 ⇒ 不提交 + 中止后续）⇒ CCTGC A1–A12 **全 PASS**（下游反压 / 单 outstanding + 读优先 / 读 fill 错误变体 / 非法请求字段完整 / I-cache 写拒收 / reset 完整 + 替换指针复位 / 双后端 parity 扩展 / 响应反压 / PutFull + wstrb 边界 / 窗口编译负例 / 窗口内低两位地址 / 全绿零回归）— CCSN AC-3..AC-5 + CCTGC A1..A12 | ✅ 满足 |
| 98-4 | V4 SoC mini/full | **mini 部分** → CRMS · A1–A5（+ CRSP · A1–A8 仅覆盖 `include/ch-dev/**` 设备库面）· **full 部分** → **形态②** RFS（approved · change 未 P0） | `bash scripts/verify_ch_riscv_soc_structure.sh`（+ `--self-test`）；`ls examples/ \| grep ch-riscv-full-soc`；`grep -n "#ch-riscv-full-soc" .rddf/checks/soc-rtl-expectations.md` | **【新】** rc=0 `verify_ch_riscv_soc_structure: OK`；**【新】** `examples/` **无** `ch-riscv-full-soc` 目录 · `soc-rtl-expectations.md` **仅** `#ch-riscv-mini-soc` 节 ⇒ V4 的 full 子句（「`ch-riscv-full-soc`（I/D cache）存在」+「`S=2` full SoC 微程序用例（MMIO 旁路 / 不分配 / 不填充 · cache 窗口 ⊂ RAM 窗口 `static_assert`）」）**无对象**；**【档】** mini 侧已满足（结构护栏主+self-test PASS · `RESULT: checks=89 fails=0` · 12 官方镜像逐 tag 日志 + `sb_sh`/`s1_mmio`/`neg_tohost3`/`a4_reset` · `prog_*`/`obs_*` 根端口建图证据 · `ctest -R test_ch_riscv_soc_protocols` EXIT=0 · 保护面零 diff）— CRMS A1–A5/A8 | ⚠️ **未满足** — 分期延后：`ch-riscv-full-soc-2026-12`（mini 侧已满足；full 侧未落地 ⇒ 整条不可勾选） |
| 98-5 | V5 多协议边界 | CRMS（仅 2/9 协议：AXI4-Lite 产品面 + APB 组件级）· RMP（其余 7 协议） | `ls examples/ch-riscv-soc-common/ \| grep wrapper` | **【新】** **仅 2 个** wrapper（`ch_riscv_soc_apb_wrapper.h` · `ch_riscv_soc_axi4_lite_wrapper.h`）⇒ 判据要求的 **9 个** MemMapped 协议薄 wrapper 装配/emit smoke + 单读写 smoke + SB/SH 判据**未齐**（其余 7 协议属 multiprotocol 批）⇒ **【档】** ADR-098 dated addendum（2026-12-24 · Amends ⑤）确认「AXI4-Lite（产品面）/ APB（组件级变体）之外为显式延后项」 — CRMS A2（两 wrapper）+ `ADR-098` dated addendum | ⚠️ **未满足** — 分期延后：`ch-riscv-soc-multiprotocol-2026-12`（首期已覆盖 AXI4-Lite + APB 两个协议面；其余 7 协议随该批落地） |
| 98-6 | V6 首期无额外缓冲 | CRMS · A5 | `grep -rn 'InstructionBuffer\|StoreBuffer\|ICachePrefetch\|DCacheWriteBuffer' include/ examples/` | **【档】** 缓冲 / 旧名号 grep **零命中** + Amends ② 组装顺序钉死（`core → bridge → (cache 接缝组件) → fabric → 从口`） — CRMS A5 + `ADR-098` dated addendum | ✅ 满足 |
| 98-7 | V7 文档 / 登记 / 护栏 | CRMS · A8 + CRSP · A6/A7 | `bash scripts/verify_agents_size.sh`；`bash scripts/verify_guard_reachability.sh` | **【档】** commit gate 10 命令绿 + 13 项护栏 PASS + 登记面锚点同步（`PAIRS=423` / `TOTAL=82` / `lib E2E=95` / `EXAMPLES_TEST_SOURCES` ch-riscv-soc=1）+ `include/ch-cache/AGENTS.md` 与 `include/ch-cpu/AGENTS.md`（bridge）在位 — CRMS A8 + CRSP A6/A7 | ✅ 满足 |
| 98-8 | V8 回填（流程门） | 本治理批 G-1b（`adr-092-102-governance-alignment-2026-12` · A3②） | `grep -n '^- \*\*AC 映射\*\*:' docs/adr/ADR-098-*.md`；`grep -n '^- \*\*关联 change\*\*:' docs/adr/ADR-098-*.md` | **【新】** AC 映射行已回填 V1–V7 的子项级三态 + 关联 change 行改指 archive 路径（5 个 change，含 2 个 gap-closure）⇒ ADR 完成标志 5 条齐备（四要素 / 双审闭合 / **Status = Accepted** / 关联 change 已落库 / 审稿指针 `.rddf/reviews/ADR-098-ch-cache-and-ch-riscv-soc.md` 在位） — 本批 A3② + ADR-098 元数据行 | ✅ 满足 |

#### ADR-099（8 条）

| # | V | 承接方 · AC | 复现命令 / ctest target | 输出摘要（+ 报告锚点） | 结论 |
|---|---|---|---|---|---|
| 99-1 | V1 产品形态与拓扑 | CRMS · A1+A3 | `bash scripts/verify_ch_riscv_soc_structure.sh`（+ `--self-test`） | **【新】** rc=0 `verify_ch_riscv_soc_structure: OK`；**【档】** 反向条款 `MemMappedCore<` 命中总数 == 1（唯一处实参 `<2,3,…>`）+ `.non-product-lines` 两行 + common 无 `src/` + `RESULT: checks=89 fails=0` — CRMS A1/A3 | ✅ 满足（**首期（mini）口径**已落：V1⑤ 的双顶层比对按 G-4 dated 段限定为首期只核 mini 顶层 + `MemMappedCore<` 唯一性） |
| 99-2 | V2 `ch-dev` 库边界与新 IP 契约 | CRSP · A1–A4 | `bash scripts/verify_ch_dev_no_forbidden_dep.sh`（+ `--self-test`） | **【新】** rc=0 `verify_ch_dev_no_forbidden_dep: OK`；**【档】** `include/ch-dev/` 4 文件 / 3 头均 `ch::ch_dev` + 只含允许依赖 + ctest `test_ch_dev` 38 用例 / 1258 断言全过（19 个 `DUAL_BACKEND_TEST_PAIR`）+ 4 编译负例 + 正例 5/5 — CRSP AC-1..AC-4 | ✅ 满足 |
| 99-3 | V3 装载路径与 tohost 观测 | CRMS · A3 | ctest `test_ch_riscv_soc_protocols`；TB 激励驱动 `tb_ch_riscv_mini_soc` | **【档】** 装载期 RAM slave 总线侧请求计数 = 0 + `prog_*`/`obs_*` 根端口建图证据 + 官方镜像逐 tag 日志 + `neg_tohost3`（负向对照）+ `a4_reset` — CRMS A3 | ✅ 满足 |
| 99-4 | V4 cache 接缝（DirectPath / DCache / 窗口外旁路） | **RFS**（approved · change 未 P0） | — | **【新】** 共享 core 头当前接缝 = `ChSocDirectPath` 直通（mini 档无 cache）⇒ 判据要求的 DCache 独立判据（窗口内 miss 恰好 `BEATS_PER_LINE` 笔读 · `len=0` · `burst=INCR` · 下游 `id=0`）**无对象**；**【档】** ADR-099 G-4 dated 段未闭合子项清单第 2 行已登记（承接方 = `ch-riscv-full-soc-2026-12` · 撤销触发条件 = full 档落地后同批撤销） — `ADR-099` dated addendum（2026-12-28 · G-4） | ⚠️ **未满足** — 分期延后：`ch-riscv-full-soc-2026-12` |
| 99-5 | V5 协议表面与端到端归属 | **RMP**（approved · change 未 P0）+ CRMS · A2 | `ls examples/ch-riscv-soc-common/ \| grep wrapper` | **【新】** 仅 **2** 个 wrapper（AXI4-Lite + APB）⇒ 判据要求的 **9 协议**组件级装配 / emit smoke / 单读写 smoke / SB·SH 判据**未齐**（其余 7 协议属 multiprotocol 批） — `ADR-099` G-4 dated 段未闭合子项清单第 3 行（承接方 = `ch-riscv-soc-multiprotocol-2026-12` · 撤销触发条件 = multiprotocol 落地后逐项撤销） | ⚠️ **未满足** — 分期延后：`ch-riscv-soc-multiprotocol-2026-12` |
| 99-6 | V6 登记与护栏同步 | CRMS · A6 + CRSP · A5（**仅覆盖 `REGISTERED_SOC` 一项**）· 其余子项 → **形态②** RFS（覆盖表 4 行 / `.non-product-lines` / `CH_TRACKED_EXAMPLE_TARGETS` / ADR-077 D4′ 枚举）· `address-map-sites.tsv` 4 常量 → **形态②** `interconnect-address-map-sites-registration-2026-12`（R2 支） | `bash scripts/verify_examples_rtl_sim_coverage.sh`；`grep -n "REGISTERED_SOC" .rddf/checks/examples-rtl-sim-targets.tsv`；`grep -c "ch-riscv-full-soc" examples/.non-product-lines examples/CMakeLists.txt` | **【新】** rc=0 `✅ verify_examples_rtl_sim_coverage: PASS（守恒 49 == 24 ∪ 25 · 落选登记完备 · 列纯度）` + 锚点 `# REGISTERED_SOC: 3` ⇒ **首期（mini）判据成立**；**【新】** 但 V6 的**其余子项未落地**（`.non-product-lines` 仅 common + mini-soc 两行 ⇒ 无 full-soc 行 · `CH_TRACKED_EXAMPLE_TARGETS` 仅 mini-soc 一个 TB · ADR-077 D4′ 枚举仅 mini 一项 · `address-map-sites.tsv` 对 3 个窗口 base **0 命中** ⇒ G10-1 同样未履行）⇒ **护栏 rc=0 只覆盖「首期断言」一项，不能代表整条 V6 被覆盖** | ⚠️ **未满足** — 分期延后：`ch-riscv-full-soc-2026-12`（另：`address-map-sites.tsv` 常量登记由 `interconnect-address-map-sites-registration-2026-12` 承接）。⚠️ 注（2026-12-28 critic 第 1 轮 SHOULD_FIX-2 处置）：历史 AC `ch-riscv-mini-soc-2026-12` **A6** 仍写 `REGISTERED_SOC 2 → 4` = 起点歧义缺陷（G-4/N-4 已在 ADR/RFS 侧修正 · 历史稿不回改） |
| 99-7 | V7 文档与已签批 ADR 的同步 | CRSP · A6 + CRMS · A8 | `grep -n 'Amends' docs/adr/ADR-098-*.md`；`bash scripts/verify_docs_links.sh` | **【档】** Amends ①–⑦ 的 dated 段落全部落地（含实质变更者**未**标「无决策变更」）+ `include/ch-dev/AGENTS.md` 在位 + `include/AGENTS.md` / 主题文档同步 + 根 `AGENTS.md` 锚点同步 — CRSP A6 + CRMS A8 | ✅ 满足 |
| 99-8 | V8 回填（流程门） | 本治理批 G-1b（A3②） | `grep -n '^- \*\*AC 映射\*\*:' docs/adr/ADR-099-*.md` | **【新】** AC 映射行已回填 V1–V7 的子项级三态（含 V4/V5 的**形态②** = approved improvement 的 A + 「change AC 待 P0 后回填」· V8 的**形态③**）+ 关联 change 行改指 archive 路径（product-shape + mini 回写记录 + 2 份 approved improvement）⇒ ADR 完成标志 5 条齐备（Status = Accepted / 审稿指针 `.rddf/reviews/ADR-099-ch-riscv-soc-product-shape.md` 在位） — 本批 A3② + ADR-099 元数据行 | ✅ 满足（**V8 的 AC 归属仍为形态③**（流程门非机器判据）· 但「回填」动作本批已完成 ⇒ 详见 §7.4 P-2） |

#### ADR-100（8 条）

| # | V | 承接方 · AC | 复现命令 / ctest target | 输出摘要（+ 报告锚点） | 结论 |
|---|---|---|---|---|---|
| 100-1 | V1 库 / 边界 / 调用面白名单 | SCL · A1 | `bash scripts/verify_ch_stream_no_forbidden_dep.sh`（+ `--self-test`） | **【新】** rc=0 `verify_ch_stream_no_forbidden_dep: OK`；**【档】** `include/ch-stream/`（`AGENTS.md` + `ch_stream_mux.h`）+ `include/ch-stream.h` 存在 + self-test PASS — `stream-component-library-2026-12-verify.md` AC-1 | ✅ 满足 |
| 100-2 | V2 探针先行 | 形态③（**一次性 task 证据** · 无独立 AC） | `grep -n '^- \[x\] ### Task 1' openspec/changes/archive/2026-12-26-stream-component-library-2026-12/tasks.md.archived-snapshot`；`sed -n '1,12p' .../design.md` | **【新】** Task 1 = 「形态 A 可行性探针」**已勾**；change `design.md §1` 有结论（形态 A 不可行 ⇒ 采用形态 B）；**【新】** ⚠️ **结论未回写 ADR-100 正文**（全篇仅 10 处「探针」提及，**无结论回写段**）⇒ 且探针源 `tests/fixtures/ch_stream_ports/ch_stream_ports_probe.h` **已不在仓内**（该目录仅剩 `consumer_tu.cpp`）⇒ 一次性证据**不可复现** — SCL 报告 AC-2（探针用例在 `tests/test_ch_stream_mux.cpp` 的 `[ch-stream][probe]`） | ⚠️ **未满足** — 未实施：探针结论未回写 ADR-100 正文（结论现存于 change `design.md §1`；探针源文件已不在仓内 ⇒ 一次性证据不可复现）⇒ 判据本体**内容零改动** |
| 100-3 | V3 端口面（产物面 + C++ 访问形态） | SCL · A3 | ctest `test_ch_stream_mux` | **【档】** 1/1 通过；断言 `top_in0_payload..top_out_ready` 具名端口 + 无 `unnamed_` + `data_ports == 16` — SCL 报告 AC-3 | ✅ 满足 |
| 100-4 | V4 行为等价 + 越界（含 N=3） | SCL · A4 | ctest `test_ch_stream_mux`（+ `-L verilator_e2e`） | **【档】** 1/1 双后端；N=3 select=3 ⇒ `out_valid == 0` 且全 `in[i]_ready == 0`（**手推期望**） — SCL 报告 AC-4 | ✅ 满足 |
| 100-5 | V5 select 稳定性义务 + 判别用例 | SCL · A5 | `grep -n 'MUST 保持' docs/usage_guide/07-stream-components.md` | **【档】** `docs/usage_guide/07-stream-components.md:681` 写明调用方 MUST 保持 select / 被选中上游稳定 + 「stall 期改 select ⇒ 按组合语义改选」判别用例在 `test_ch_stream_mux.cpp` — SCL 报告 AC-5 | ✅ 满足 |
| 100-6 | V6 边界与守卫 | SCL · A6 | ctest `ch_stream.*compile`（4/4） | **【档】** 4 个 `DUAL_BACKEND_TEST_PAIR`（N=2/3/4/8 各 1）+ 3 负例 TU（N=1/N=5/T=int）+ 1 正例对照；compile 4/4 — SCL 报告 AC-6 | ✅ 满足 |
| 100-7 | V7 仓外可消费（真实嵌套装配） | SCL · A8 | `cmake --install build --prefix <prefix>` + consumer TU | **【档】** 安装树含 `ch-stream.h` + `ch-stream/ch_stream_mux.h`；consumer TU（父 `describe()` 内 `ch_module<ChStreamMux<4,ch_uint<8>>>`）运行 `RESULT: PASS` — SCL 报告 AC-8 | ✅ 满足 |
| 100-8 | V8 登记面 / 计数 / 护栏 | SCL · A9 | `bash scripts/verify_test_counts.sh`；`bash scripts/verify_public_api_visibility.sh` | **【新】** 后者 rc=0 `✅ verify_public_api_visibility: PASS`；**【档】** 活账「登记清单」+「新增公开符号」2 命中 + `CHANGELOG ## 2026-12-25` + `example-only-headers.tsv`（EXPECTED 70）+ `ctest -N` = 401（385+3+13）+ `-L verilator_e2e` = 98（96+1+1）+ `verify_test_counts` / `verify_example_only_headers` / `verify_hierarchical_p8` / `verify_rst_n_wiring` 绿 — SCL 报告 AC-9 | ✅ 满足 |

#### ADR-101（10 条）

| # | V | 承接方 · AC | 复现命令 / ctest target | 输出摘要（+ 报告锚点） | 结论 |
|---|---|---|---|---|---|
| 101-1 | V1 目录与命名族 | FAL · A1（`=V1`） | `test -d include/interconnect/fabric`；`grep -rn 'ch::interconnect::fabric' include/interconnect/fabric/AGENTS.md` | **【档】** 目录 + ns + 族分类表在位 + `docs/CHANGELOG.md ## 2026-12-26` — `fabric-assembly-layer-verify.md` A1 | ✅ 满足（**维持已勾**） |
| 101-2 | V2 ADR-092 dated addendum | FAL · A2（`=V2`） | `grep -n '2026-12-25 dated 修订' docs/adr/ADR-092-*.md`；`git diff --stat -- docs/adr/ADR-092-*.md` | **【档】** 命中 + diff 空 — FAL 报告 A2 | ✅ 满足（**维持已勾**） |
| 101-3 | V3 `core/` helper-only 纪律 | FAL · A3（`=V3`） | `bash scripts/verify_interconnect_fabric_boundary.sh --self-test` | **【新】** rc=0 `verify_interconnect_fabric_boundary: OK`；**【档】** self-test PASS + `grep -rnE '__io[(]' include/interconnect/core` + `grep -rnE 'public[[:space:]]+ch::Component' include/interconnect/core` 空 + ci.yml/guard-reachability/AGENTS 索引已登记 — FAL 报告 A3 | ✅ 满足（**维持已勾**） |
| 101-4 | V4 `noc/` 的协议无关性 | NRL · A3（ADR-102 V3） | `bash scripts/verify_noc_protocol_neutral.sh`（+ `--self-test`） | **【新】** rc=0 `verify_noc_protocol_neutral: OK` — NRL 报告 A3 | ✅ 满足（**维持已勾**） |
| 101-5 | V5 依赖栈单向无环 | FAL · A4（`=V5`） | `bash scripts/verify_interconnect_fabric_boundary.sh` | **【新】** rc=0 OK（denylist / 反向 / `.d` 闭包 · 扫描面只含 `include/**`） — FAL 报告 A4 | ✅ 满足（**维持已勾**） |
| 101-6 | V6 装配层的功能等价性（★ 核心 AC） | FAL · A5–A7（`=V6①`–`=V6④`） | ctest `test_interconnect_fabric`（+ `-L verilator_e2e`） | **【档】** `All tests passed (5876 assertions in 16 test cases)`（Lite 2×2 vs `AxiLiteMatrix2x2` · Full 4×4 vs `AxiInterconnect4x4` 同 TEST_CASE 双跑 · 手推期望）+ `[contract]`/`[non-equivalent]`/`[boundary]` 16/16 + 变异 M1–M6 逐条 RED → 还原+重建 GREEN — FAL 报告 A5–A7 | ✅ 满足（**维持已勾**） |
| 101-7 | V7 legacy 移除的前置链 | FAL · A8（`=V7`） | `grep -n 'V6 证据表' openspec/changes/archive/2026-12-27-fabric-assembly-layer/design.md` | **【档】** 命中 + 固定证据载体 `.rddf/reviews/fabric-assembly-layer-verify.md` 在位 + ADR-094/100/101/102 决策正文零 diff — FAL 报告 A8 | ✅ 满足（**维持已勾**） |
| 101-8 | V8 `noc/` 的边界（定位级） | NRL · A4（ADR-102 V4） | `bash scripts/verify_noc_single_hop_guard.sh`（+ `--self-test`） | **【新】** rc=0 `verify_noc_single_hop_guard: OK` — NRL 报告 A4 | ✅ 满足（**维持已勾**） |
| 101-9 | V9 顺序门控 | FAL · A8（`=V9`） | `ls .rddf/roadmap/objectives/` | **【新】** `.rddf/roadmap/objectives/` 目录**存在**（4 个 `.md`）但其中 `fabric` / `legacy` / `V6` **0 命中** ⇒ 顺序门控**无载体**（门控只留在 fabric 自身归档的 `design.md`） | ⚠️ **未满足** — 未实施：顺序门控未落 `.rddf/roadmap/objectives/`（**行尾已标 ⛔ 未满足** · 维持未勾） |
| 101-10 | V10 架构全家族 / 实施分批 | FAL · A9（`=V10`） | `grep -rn 'PacketChannel' include/interconnect/fabric/` | **【档】** 仅 `fabric_assembly.h` 头部注释约束 + 无占位实现 + 两几何真实例化 + `-Wall -Wextra` 无未使用模板参数告警 + `test_interconnect_fabric` 绿 — FAL 报告 A9 | ✅ 满足（**维持已勾**） |

#### ADR-102（14 条）

| # | V | 承接方 · AC | 复现命令 / ctest target | 输出摘要（+ 报告锚点） | 结论 |
|---|---|---|---|---|---|
| 102-1 | V1 目录 / 命名 / 文档 / 公共面 | NRL · A1（`=V1`） | `ls include/noc include/noc.h include/noc/AGENTS.md`；`bash scripts/verify_header_self_contained.sh` | **【新】** header 自包含 PASS（275 头中 261）；**【档】** ns `ch::noc` + public-api-surface + example-only-headers.tsv:84 + 两独立 TU 同 include `noc.h` 链接运行 `EMIT=OK ROUTE=1 RESULT: PASS` + 安装树编译 + `toVerilogHierarchical` 发射 `consumer.v` 326825B `EMIT=OK` — `noc-routing-layer-verify.md` A1 | ✅ 满足（**维持已勾**） |
| 102-2 | V2 依赖边界（正反 + `.d` 闭包） | NRL · A2（`=V2`） | `bash scripts/verify_noc_boundary.sh`（+ `--self-test`） | **【新】** rc=0 `verify_noc_boundary: OK`；**【档】** self-test PASS（投毒 proto/fabric/core/canonical/bundle/axi/cpu/ch-* + 反向 + `.d` 闭包转红）+ guard-reachability PASS — NRL 报告 A2 | ✅ 满足（**维持已勾**） |
| 102-3 | V3 协议中立（两条） | NRL · A3（`=V3`） | `bash scripts/verify_noc_protocol_neutral.sh`（+ `--self-test`）；ctest `test_noc_router` | **【新】** rc=0 OK；**【档】** self-test PASS + 行为不透明性 16 opcode × 非零 fields / extra 哨兵 · 多拍 + 反压逐拍逐位一致 + 变异自证 — NRL 报告 A3 | ✅ 满足（**维持已勾**） |
| 102-4 | V4 不重复单跳交换 | NRL · A4（`=V4`） | `bash scripts/verify_noc_single_hop_guard.sh`（+ `--self-test`） | **【新】** rc=0 OK；**【档】** self-test PASS（白名单 {NocRouter,NocMesh2D} · 投毒新增单跳交换类必红） — NRL 报告 A4 | ✅ 满足（**维持已勾**） |
| 102-5 | V5 通用 router 可插拔 | NRL · A5（`=V5`） | ctest `test_noc_router` | **【档】** toy Route DEG=3 / kLocalPort=2 / 端口置换 / `node_id≠0` / kDropPort + `node_id` 边界（kNodeCount-1 合法 / kNodeCount throws）+ 变异 M6/M7 RED — NRL 报告 A5 | ✅ 满足（**维持已勾**） |
| 102-6 | V6 单跳接口契约 + 产物端口表 | NRL · A6（`=V6`） | ctest `noc.*compile` | **【档】** 4/4 passed（3 负例 token `W_TOTAL_GT_64`/`DST_WIDTH_MISMATCH`/`NODE_COUNT_EXCEEDS_DST_W` + 正例对照含 `W_total==64`）+ 端口名集/位宽 == 手推集 · 无 `unnamed_*` + Verilator `--lint-only --top-module top` exit 0 — NRL 报告 A6 | ✅ 满足（**维持已勾**） |
| 102-7 | V7 2D mesh XY + 边界 + `Route` 穷举等价 | NRL · A7（`=V7`） | ctest `test_noc_router` | **【档】** `[equiv][noc][route]` 全 dst 穷举 · 几何 1×1/1×2/2×1/2×2/3×2/4×4 + `[drop][mesh][noc]` 越界 drain + `[degen]` + XY 维序 + 边界不 wrap — NRL 报告 A7 | ✅ 满足（**维持已勾**） |
| 102-8 | V8 wormhole 锁 / 全驱动 / 复位 | NRL · A8（`=V8`） | ctest `test_noc_router` | **【档】** contract suite（单拍/背靠背包/全双工/复位中途丢包/无效拍清零/三判别场景）+ 变异 M1/M2/M3 RED — NRL 报告 A8 | ✅ 满足（**维持已勾**） |
| 102-9 | V9 hop-local 公平性 | NRL · A9（`=V9`） | ctest `test_noc_router` | **【档】** `ΔC_o ≤ kDEG=5` + 指针空闲不空转 + 变异 M4/M5 RED — NRL 报告 A9 | ✅ 满足（**维持已勾**） |
| 102-10 | V10 死锁自由（可机判） | NRL · A10（`=V10`） | ctest `test_noc_router` | **【档】** 方向级 CDG 无环（2×2/3×2/1×2/2×1/1×1）+ 边界口无非法出边 + 毒化 `CyclicRoute`/`BoundaryBadRoute` 必红 — NRL 报告 A10 | ✅ 满足（**维持已勾**） |
| 102-11 | V11 首期范围边界 | NRL · A11（`=V11`） | `grep -rEc 'vc_id\|credit\|qos\|adaptive' include/noc/*.h include/noc.h` | **【档】** `files=6 hits=0 []` + 无空模板参数 / 空 Trait / 未使用字段 — NRL 报告 A11 | ✅ 满足（**维持已勾**） |
| 102-12 | V12 capability + 判据 + 锚点 | NRL · A12（`=V12`） | `bash scripts/verify_test_counts.sh`；`bash scripts/verify_rst_n_wiring.sh` | **【档】** `CTEST_TOTAL lib=391` · `VERILATOR_E2E_TOTAL lib=98` · `DUAL_BACKEND_PARITY_TOTAL 85` · `PAIRS 444` · non-perf 396 · `tests/test_*.cpp 202` + 7 个 `DUAL_BACKEND_TEST_PAIR`（`add_dual_backend_test` · `verilator_e2e` · `TIMEOUT 600`）+ runtime-budget 行（budget 600 == TIMEOUT，实测 228s） — NRL 报告 A12 | ✅ 满足（**维持已勾**） |
| 102-13 | V13 既有面零影响（白名单） | NRL · A13（`=V13`） | `git status --short`（逐路径核对白名单） | **【档】** 显式零 diff（`include/core\|chlib\|bundle\|utils\|interconnect\|ch-stream\|axi4\|cpu\|ch-cpu\|ch-cache\|ch-dev/**` · `src/**` · `docs/architecture/generic-interconnect-architecture.md`）；`docs/adr/ADR-102-noc-routing-layer.md` 仅 2 行（关联 change / AC 映射） — NRL 报告 A13 | ✅ 满足（**维持已勾**） |
| 102-14 | V14 门控与夹具 | NRL · A14（`=V14`） | `grep -n '^- \*\*Status\*\*' docs/adr/ADR-102-*.md` | **【档】** ADR-102 **Accepted**（2026-12-26）⇒ 开工门控满足 + 夹具 = TB 直驱 `p{kLocalPort}_in` / 观测 `p{kLocalPort}_out`（其余口 tie-off） — NRL 报告 A14 | ✅ 满足（**维持已勾**） |

### 7.4 逐条收口结论汇总 + 本轮新增发现（**如实登记 · 不在本批修改**）

| 结论 | 条数 | 清单 |
|---|---:|---|
| ✅ **满足**（⇒ ADR 打勾 `- [x]`） | **86** | ADR-092 ×7 · ADR-093 ×8 · ADR-094 ×10（V1–V10）· ADR-095 ×6 · ADR-096 ×8 · ADR-097 ×6 · ADR-098 ×6（V1–V3 · V6–V8）· ADR-099 ×5（V1–V3 · V7–V8）· ADR-100 ×7（V1 · V3–V8）· ADR-101 ×9（V1–V8 · V10）· ADR-102 ×14 |
| ⚠️ **未满足 · 分期延后**（`- [ ]` + 行尾 `分期延后：<slug>`） | **5** | ADR-098 V4（`ch-riscv-full-soc-2026-12`）· ADR-098 V5（`ch-riscv-soc-multiprotocol-2026-12`）· ADR-099 V4（`ch-riscv-full-soc-2026-12`）· ADR-099 V5（`ch-riscv-soc-multiprotocol-2026-12`）· ADR-099 V6（`ch-riscv-full-soc-2026-12`；另 `address-map-sites.tsv` 常量登记由 `interconnect-address-map-sites-registration-2026-12` 承接） |
| ⚠️ **未满足 · 未实施**（`- [ ]` + 行尾 `未实施：<缺口>`） | **3** | ADR-094 V11（口径不可机判 · 见 P-1）· ADR-100 V2（探针结论未回写 ADR · 见 P-2）· ADR-101 V9（顺序门控未落 `.rddf/roadmap/objectives/`） |
| ⚠️ **未满足 · 已知缺口** | **0** | — |
| **合计** | **94** | ✅ 86 + ⚠️ 5 + ⚠️ 3 = **94** ✓ |

**勾选状态变化**：本批前 = 已勾 **25** · 未勾 **69** ⇒ 本批后 = 已勾 **86** · 未勾 **8** ⇒ **新增勾选 61 条** · **保留未勾 8 条**（全部带三态之一的行尾原因）。
⚠️ 其中 ADR-092 的「跨族桥接 / WRAP / 多 outstanding」是**非 V 编号**的 checkbox（计入 94 条分母）⇒ 满足侧的 86 条含它。
⚠️ **oracle 第 6 轮 B1/B2 的撤回**：`ADR-099` V6 与 `ADR-098` V4 曾被误判为满足（**护栏 `exit 0` 只覆盖了其中一项子句**，其余子句仓内未落地）⇒ 已撤回勾选并补三态原因 ⇒ **满足数由 88 降为 86**。

**本轮新增发现（`proposal_drift` 候选 · **不在本批修改** ⇒ 登记待下一批裁决）**：

| # | 发现 | 涉及 | 性质 | 建议处置 |
|---|---|---|---|---|
| **P-1** | V11 的「口径限定 · 不与 byte_lane 批次冲突」**不可机判** —— 弃用登记批与 `byte_lane` 中立化**同处一个提交**（`15e39da6`）⇒ 字面口径「`include/axi4/**` 等 diff 全为空」不成立 | ADR-094 V11 | 判据口径缺陷（**判据本体内容零改动**） | **下一批**新增第 3 条判据修订（R-4）：把口径改写为「除 `byte_lane` 中立化批次（`15e39da6`）外为空」的**显式例外集** ⇒ 属实质变更 ⇒ 须 dated addendum + oracle → critic 双审 ⇒ **本批不做**（oracle 第 6 轮已复核确认「保持 `- [ ]` + 判据本体一字未改」是合规的最小动作） |
| **P-2** | ADR-100 V2 要求「探针结论**回写本 ADR** 与 change design」，实际只回写了 change `design.md §1` ⇒ ADR-100 正文**无结论回写段**；且探针源 `tests/fixtures/ch_stream_ports/ch_stream_ports_probe.h` **已不在仓内**（一次性证据不可复现） | ADR-100 V2 | 流程门未闭合（**判据本体内容零改动**） | **下一批**：把 `design.md §1` 的探针结论**追加**为 ADR-100 的 dated 段（**状态标注**类 · 非判据修订）⇒ 并在仓内保留探针源或登记其已退役 |
| **P-3** | ADR-099 V8 的 AC 映射行仍写「**形态③ 暂缺（未承接）** ⇒ 另案（backlog：`adr-098-099-ac-mapping-backfill-2026-12`）」，而**回填动作本批已完成** ⇒ 该 backlog 指针**已过期** | ADR-099 元数据行 | 元数据陈旧（本批 G-1b 遗留） | ✅ **已同批修正**（2026-12-28）= 「形态③（**无承接 change AC** · 流程门非机器判据）· **回填动作已由本治理批 G-1b 执行** ⇒ 不再需要 backlog 延后」；**ADR-098 的同款措辞**亦于 oracle 第 6 轮 B5 **同批修正**（V8 → 「回填已由本治理批 G-1b 执行」） |
| **P-4** | ADR-094 的 AC 映射行称「V9 的 CHANGELOG 短语断言与 V11 的「不含 byte_lane 批」限定**未被该 change 的任一 AC 覆盖** ⇒ 待补」—— 实测 **V9 有直接证据**（CHANGELOG 逐字含 4 符号名 + 3 个短语）且 **V11 不可机判**（P-1） ⇒ 该 caveat 的表述已不准确 | ADR-094 元数据行 | 元数据陈旧（本批 G-1b 遗留） | ✅ **已同批修正**（2026-12-28）= 「V9 已由 AC-8 + `docs/CHANGELOG.md` **直接核对覆盖** ⇒ 不再列为待补；**V11 因 P-1 不可机判** ⇒ 其 AC 归属**仍待补**」 |

⚠️ **P-3 / P-4 的处置（不静默）**：二者都只改**元数据字段行**（属本批 G-1b / A3② 的落点面）⇒ **本批同批修正**，不留过期指针。

⚠️ **oracle 第 6 轮新增的登记项**（B5 相关 · 已处置，登记在此以便追溯）：

| # | 发现 | 涉及 | 性质 | 处置 |
|---|---|---|---|---|
| **P-5** | `ADR-098` / `ADR-099` 的 AC 映射字段行承诺「§7 有「V 子项 / AC 编号 / AC 标题 / proposal 行号」逐条证据表」，而 §7.3 的列里**没有**「AC 标题 / proposal 行号」 | 两篇元数据行 | 证据表**承诺与实有列不符** | ✅ **已处置**：§7.3 保持 6 列（承接方·AC / 复现命令 / 输出摘要 / 结论）⇒ **新增 §7.6 索引**（承接方 / AC 编号 / AC 标题 / proposal 行号）⇒ 字段行指针改为「§7.3 逐条证据表 + §7.6 索引」⇒ 稿 1 `:172` 与 A3② 统一为同一粒度 |
| **P-7** | `ADR-100` §3「选项对比表」的 **⑥ 行**（`让 chlib 的 functional 组合子一并「Component 化」`）的**理由单元格跨两行**，但续行**不以 `|` 起头** ⇒ 渲染时该行被**截断**、续行变成独立段落 | `docs/adr/ADR-100-ch-stream-component-library.md:206-207` | **markdown 渲染缺陷**（**HEAD 已存在** · 非本批引入） | **本批不动**（范围外历史遗留）⇒ 下一批顺手修：把续行并回同一行（或给续行补 `|`） |
| **P-6** | RFS（`ch-riscv-full-soc-2026-12`）对 `ADR-098` / `ADR-099` 的 V4②③⑥ **无具名 AC 覆盖** ⇒ 其 A9 明细表的「闭合证据落点」列指向**不存在的 AC** = 悬空引用 | RFS A9 表 · `ADR-099` AC 映射行 | 承接方覆盖缺口 | ✅ **已处置（选项二 · 不扩 RFS 的已批准 AC 集）**：RFS A9 该行落点改为「**待本 change P0 时由 change AC 具名承接（编号待 P0 后回填）**」⇒ `ADR-099` 的 AC 映射行写明「RFS **仅部分覆盖**」⇒ `G4-2` 措辞改为「**逐项语义一致**」⇒ **`ADR-099` V4 / `ADR-098` V4 撤回勾选**（整条不可勾选）⇒ 扩 RFS 的 AC 集**留待下一批**（需 planner 立项裁决） |

### 7.5 补充：本批新增的 dated 段判据（**5 条 · 不计入 94 分母**）

> ⚠️ **口径**：ADR-099 的 dated addendum（2026-12-28 · G-4 / G-9 / G-10）**新引入了 5 条前瞻判据**（`G4-1` / `G4-2` / `G4-3` / `G9-1` / `G10-1`）⇒ 它们**不在** A1 的「94 条」分母里（94 = 11 篇既有 Verification 判据）⇒ 单列本节 ⇒ ⇒ **ADR 文件内的 checkbox 行总数 = 99（94 + 5）**。

| # | 判据 | 复现命令 | 输出摘要 | 结论 |
|---|---|---|---|---|
| G4-1 | 首期（mini）判据断言 `REGISTERED_SOC == 3` 且 `kind=soc` 实际行数 = 3 | `bash scripts/verify_examples_rtl_sim_coverage.sh` | **【新】** rc=0 `✅ verify_examples_rtl_sim_coverage: PASS（守恒 49 == 24 ∪ 25 · 落选登记完备 · 列纯度）`；tsv 锚点 `# REGISTERED_SOC: 3`（`examples-rtl-sim-targets.tsv:50`） | ✅ 满足 |
| G4-2 | 上表 **10** 行未闭合子项逐行在 ADR-099 与**对应承接方** improvement 中一致登记 | `grep -n 'A9' .rddf/improvements/ch-riscv-full-soc-2026-12.md .rddf/improvements/ch-riscv-soc-multiprotocol-2026-12.md` | **【新】** full-soc A9 = **9 行**明细表 + multiprotocol A9 = **1 行**明细表 ⇒ 两边行集**互斥且并集 = ADR-099 的 10 行**（逐行逐列一致：V·子项 / 当前缺口 / 承接方 / 撤销触发条件） | ✅ 满足 |
| G4-3 | 本表每一行在其对应承接方的 A9 落地时**同批**撤销该行限定 | — | **【新】** 两家承接方（A9）**尚未落地**（RFS / RMP 均 `approved（待 builder P0）`）⇒ 撤销动作**未发生** ⇒ 按子项具名的延期限定**继续生效**（这是 G-4 的**设计意图**，不是缺陷） | ⚠️ **未满足** — 分期延后：`ch-riscv-full-soc-2026-12` / `ch-riscv-soc-multiprotocol-2026-12` |
| G9-1 | SoC s0/s1/s2 窗口三元组在 `ch_riscv_soc_win_map.h` 内**唯一定义**；`include/ch-dev/**` 与 `include/cpu/**` 内不得新增/定义该三元组表或引用 `ChRiscvSocWinMap` | `grep -rn "0x8000\|0x1000\|0x4000" examples/ch-riscv-soc-common/ch_riscv_soc_win_map.h`；`grep -rn "ChRiscvSocWinMap\|kSocWindow" include/ch-dev/ include/cpu/` | **【新】** 三元组唯一定义于 `ch_riscv_soc_win_map.h:14-16`（s0/s1/s2 各一行）+ `include/ch-dev/**` 与 `include/cpu/**` 内 **0 命中** ⇒ 旧线 TCM 常量（`kItcm`/`kDtcm`）语义域不同，**不在本条断言内**（口径已在 dated 段写明） | ✅ 满足 |
| G10-1 | `address-map-sites.tsv` 头部盲区台账含 3 个窗口 base 的具名条目；tohost 以 `kind=derived` **进数据行**且 P1 + P1-b 闭合 | `grep -n "0x8000\|0x1000\|0x4000" .rddf/checks/address-map-sites.tsv`；`grep -n "kToHostAddr" .rddf/checks/address-map-sites.tsv`；`bash scripts/verify_address_map_single_truth.sh --self-test` | **【新（收尾复核批 · 2026-12-28）】** 承接方 `interconnect-address-map-sites-registration-2026-12` **已归档**（`4776312d` / `72ea08c4`）· 验收报告 A1–A10 **全 pass** ⇒ tsv 头部台账 **3 条具名条目**（`ch_riscv_soc_win_map.h:14/15/16` = `0x8000_0000` / `0x1000_0000` / `0x4000_0000` + 取值依据 + 守护来源）· tohost 数据行 = `derived | examples/ch-riscv-soc-common/ch_riscv_soc_core.h | kToHostAddr | 0x80010000 | ch::ch_cpu::kToHostAddr`（按 tab 切分逐列核对）⇒ P1 + P1-b 闭合（M5 改定义值 ⇒ 双红） | ✅ **满足**（**收尾复核批改判**：原「尚未落地」的理由已过期 ⇒ ADR 侧同步改勾，见 §9） |

**ADR 文件内 checkbox 终态（复核用）**：**99** 行（11 篇顶格）= 已勾 **90** · 未勾 **9**
⇒ 已勾 90 = 94 条既有判据中的 **86** + 本批新增 5 条中的 **4**
⇒ 未勾 9 = 94 条既有判据中的 **8** + 本批新增 5 条中的 **1**
⇒ **每条未勾行都带三态之一的行尾原因**（见上表 + §7.4）
⇒ ⚠️ **统计口径**：本计数**只统计 11 篇的顶格 checkbox**（94 + 5）⇒ **不含** `ADR-094` V7 的 4 个**缩进子项**（本批已一并勾上，见 §7.4）与 `ADR-083` 的 4 条 `G8-x`（不在 11 篇内 ⇒ 单独计：已勾 4 · 未勾 0，见 §7.7）。
⇒ ⚠️ **终态较 §7.4 的 94 条分母口径有 1 条漂移**：G10-1 在**收尾复核批**（§9）由未满足改为满足 ⇒ 故 99 行口径 = 90 / 9（**不是** §7.4 的 86 / 8 口径的延伸）。

### 7.6 AC 标题与 proposal 行号索引（**15 个承接方 · 142 条 AC** · 2026-12-28 机器提取）

> **用途**：`ADR-094` / `ADR-098` / `ADR-099` 的 `- **AC 映射**:` 字段行只写**精简指针**（`V…→承接方/AC-id`）⇒ 「AC 标题」与「proposal 行号」两项**统一在本索引**查 ⇒ 避免字段行超长与双份真相。
> **提取口径**：对每个归档 change 的 `proposal.md` 的 `## Acceptance` 段，抽取 `- [ ] **<AC-id> <标题>**` 条目及其**行号**（脚本化 · 2026-12-28 实跑）。

| 承接方 | AC 编号 | AC 标题 | proposal 行号 |
|---|---|---|---:|
| GIA | A1 | [P0] L1 协议无关性 | 113 |
| GIA | A2 | a [P0] MemMapped pilot (`pilot_mem`) | 118 |
| GIA | A2 | b [P0] StreamLink pilot（AXI4-Stream） | 125 |
| GIA | A2 | c [P0] PacketChannel pilot（自定义 NoC `pilot_noc`） | 127 |
| GIA | A2 | d [P0] 宽 payload | 131 |
| GIA | A3 | [P0] 编译期拒收负例 TU（具名清单 + 正例对照） | 133 |
| GIA | A4 | [P0] 既有回归零变化 | 137 |
| GIA | A5 | [P0] 规范字段/表示与预留 | 141 |
| GIA | A6 | [P0] 登记表与矩阵完整性 | 145 |
| GIA | A7 | [P0] 护栏与 Core 稳定性 | 150 |
| GIA | A8 | [P0] 边界与零债务 | 155 |
| GIA | A9 | [P0] 公共面与文档/构建登记 | 158 |
| IRPA | AC-1 | （ADR-094 V1）协议完整性 | 127 |
| IRPA | AC-2 | （ADR-094 V2）能力 fail-closed 与运行期非法应答 | 132 |
| IRPA | AC-3 | （ADR-094 V3）旧面零变化 | 137 |
| IRPA | AC-4 | （ADR-094 V4）AXI4 Full/Lite 行为 + 复位 | 139 |
| IRPA | AC-5 | （ADR-094 V5 + §6.1/§6.3）TL/CHI 边界与映射 | 144 |
| IRPA | AC-6 | （ADR-094 V6 + 簿记）结构与护栏 | 149 |
| IRPA | AC-7 | （ADR-094 V7 + 文档/映射） | 154 |
| IRPA | AC-8 | （ADR-095 V1）示例目录/文件齐全 | 158 |
| IRPA | AC-9 | （ADR-095 V2/V3）示例可运行与守恒 | 161 |
| IRPA | AC-10 | （ADR-095 V4）emit-only smoke | 166 |
| IRPA | AC-11 | （ADR-095 V5/V6）簿记与边界 | 170 |
| ALR | AC-1 | 弃用登记（章内断言 · 可机判） | 220 |
| ALR | AC-2 | 前置 gate（ADR-094 §7 G5） | 231 |
| ALR | AC-3 | `byte_lane` 中立化（三符号全量 + 编译探针） | 239 |
| ALR | AC-4 | 零物理移动 | 250 |
| ALR | AC-5 | 零 spec delta / 零测试变动 | 256 |
| ALR | AC-6 | 计数锚点零变动 + 既有护栏全绿 | 259 |
| ALR | AC-7 | 回归面零影响（含全量重建） | 268 |
| ALR | AC-8 | 归档 / 治理连带义务 + 资产矩阵留档 | 276 |
| CCSN | A1 | 目录/依赖/护栏 | 134 |
| CCSN | A2 | 组件与端口面 | 139 |
| CCSN | A3 | 判别性语义（事务计数 + 顺序） | 144 |
| CCSN | A4 | 错误/原子性/边界 | 148 |
| CCSN | A5 | 复位/流纪律 | 153 |
| CCSN | A6 | 字段契约表 / 扫描面 | 157 |
| CCSN | A7 | 双后端与锚点 | 161 |
| CCSN | A8 | 文档/登记/全绿 | 164 |
| CCTGC | A1 | 下游反压 | 114 |
| CCTGC | A2 | 单 outstanding / 读优先 | 119 |
| CCTGC | A3 | 读 fill 错误变体 | 122 |
| CCTGC | A4 | 非法请求字段完整 | 126 |
| CCTGC | A5 | I-cache 写拒收完整 | 131 |
| CCTGC | A6 | reset 完整 | 135 |
| CCTGC | A7 | 双后端 parity 扩展 | 139 |
| CCTGC | A8 | 正常路径响应反压 | 144 |
| CCTGC | A9 | PutFull / wstrb 边界 | 147 |
| CCTGC | A10 | 窗口编译负例 | 149 |
| CCTGC | A11 | 窗口内低两位地址 | 153 |
| CCTGC | A12 | 全绿/零回归/清洁 | 156 |
| CCMB | （归档路径不存在） |  |  |
| CCSN2 | A1 | 边界 / 零 `include/cpu` / 旧线零改动 / spec delta | 97 |
| CCSN2 | A2 | 通道模型 / profile 与字段契约登记 | 106 |
| CCSN2 | A3 | stream 契约与组件级判据 | 117 |
| CCSN2 | A4 | ISA 语义验收 | 132 |
| CCSN2 | A5 | 示例 / 登记守恒 | 141 |
| CCSN2 | A6 | 实例化点驱动完整 / 护栏登记 | 151 |
| CCSN2 | A7 | 首期边界登记可见 | 157 |
| CCSN2 | A8 | 文档 / 簿记与护栏 | 162 |
| CCSN-GC | A1 | early-DW 暂存槽 + 孤儿 DW 观测脉冲（D7 R6 / R-A1） | 100 |
| CCSN-GC | A2 | `len!=0` / `last!=1` 运行期闭集拒收（D5 L1 / R-A2） | 105 |
| CCSN-GC | A3 | 半笔写 + 复位 / tag 回绕上界用例（D4/R3 / R-A3） | 112 |
| CCSN-GC | A4 | `valid` 不组合依赖 `ready` 的机判（D3/V3 / R-A4） | 118 |
| CCSN-GC | A5 | R7 共享 RAM 单拍 R 仲裁（D7 R7 / R-A5） | 122 |
| CCSN-GC | A6 | 登记 / 文档收口（R-A6） | 126 |
| CCSN-GC | A7 | 行为零变化 / 保护面零 diff（R-A7） | 132 |
| CCSN-GC | A8 | 构建与护栏绿 | 139 |
| CCIC | A1 | 目录与依赖边界 | 121 |
| CCIC | A2 | ISA 契约完备 | 134 |
| CCIC | A3 | 兼容面 | 145 |
| CCIC | A4 | 行为不变 | 153 |
| CCIC | A5 | ISA 无关性验证（不含第二 ISA 落地） | 159 |
| CCIC | A6 | 文档 / 登记 / 护栏 | 165 |
| CCTGC2 | A1 | 反压与握手保持（P1-1） | 107 |
| CCTGC2 | A2 | 控制面 kill 域与 trap/branch 优先级（P1-2） | 110 |
| CCTGC2 | A3 | ExceptionUnit 逐拍（P1-3a） | 116 |
| CCTGC2 | A4 | SystemState 映射（P1-3b） | 120 |
| CCTGC2 | A5 | CSR 覆盖（P1-4） | 123 |
| CCTGC2 | A6 | JALR 微程序（P1-5） | 128 |
| CCTGC2 | A7 | MemBridge 反压与单 outstanding（P1-6） | 130 |
| CCTGC2 | A8 | Decoder/ALU 表（P2-7/8） | 134 |
| CCTGC2 | A9 | 访存字节道与事务字段（P2-9） | 138 |
| CCTGC2 | A10 | Fetch/Data 直测（P2-10） | 141 |
| CCTGC2 | A11 | Stage 级直测（P2-11） | 146 |
| CCTGC2 | A12 | Adapter helper 与 size_log2（P2-12） | 151 |
| CCTGC2 | A13 | Isa 编译负例与正例（P2-13） | 154 |
| CCTGC2 | A14 | 错误路径与复位（P2-14） | 159 |
| CCTGC2 | A15 | 判别力自证 | 164 |
| CCTGC2 | A16 | 全绿/零回归/清洁/锚点 | 168 |
| CCTGC2 | A17 | 可达性记录与范围收敛 | 178 |
| CRMS | A1 | 共享 SoC core 落点与结构判据（ADR-099 D2 + V1） | 158 |
| CRMS | A2 | 协议薄 wrapper（AXI4-Lite + APB） | 159 |
| CRMS | A3 | mini SoC 端到端（ADR-099 D5 + D6 · 走片上 RAM 路径） | 164 |
| CRMS | A4 | D7 系统复位契约（ADR-098 D7 + ADR-099 D6 · 含 s2 外部从端） | 165 |
| CRMS | A5 | 无额外缓冲 | 166 |
| CRMS | A6 | 示例登记与守恒（ADR-099 D7 ②③⑤⑬⑭⑯） | 168 |
| CRMS | A7 | 双后端/残余风险 | 169 |
| CRMS | A8 | 文档/护栏/保护面 | 173 |
| CRSP | A1 | 库边界与依赖方向 | 81 |
| CRSP | A2 | `ChMemMappedRamSlave` 组件级判据 | 82 |
| CRSP | A3 | `ChMemMappedRegBlock` 组件级判据 | 83 |
| CRSP | A4 | 编译期守卫（token ↔ 约束映射 · 每类至少 1 负例 TU + 1 正例对照） | 84 |
| CRSP | A5 | 登记与豁免 | 94 |
| CRSP | A6 | 文档与已签批 ADR 的同步 | 95 |
| CRSP | A7 | 双后端与计数锚点 | 96 |
| CRSP | A8 | 回归与构建 | 97 |
| SCL | A1 | 库 / 边界 / 白名单（可机判） | 109 |
| SCL | A2 | 组件形态 + 公开几何 | 111 |
| SCL | A3 | 端口面（产物面 + 平铺访问形态） | 113 |
| SCL | A4 | 行为等价 + 越界（含 `N=3`） | 116 |
| SCL | A5 | 普通 select 的稳定性义务 + 判别用例 | 118 |
| SCL | A6 | 边界与守卫 | 120 |
| SCL | A7 | `chlib` 与既有面零改动 | 122 |
| SCL | A8 | 仓外可消费（真实嵌套装配） | 124 |
| SCL | A9 | 登记面与计数（按注册机制推导） | 126 |
| SCL | A10 | capability | 128 |
| FAL | A1 | =V1 目录 / 命名 / 库族分类表（含 V1 剩余实体工作） | 130 |
| FAL | A2 | =V2 ADR-092 dated addendum 基线断言 | 138 |
| FAL | A3 | =V3 `core/` helper-only 纪律可机判 | 141 |
| FAL | A4 | =V5 依赖栈单向无环（三条边） | 146 |
| FAL | A5 | =V6① 公共可等价子集（逐拍 + 载荷精确 · 手推期望） | 151 |
| FAL | A6 | =V6②③ 多 master 契约判据 + 非等价行 scoreboard | 158 |
| FAL | A7 | =V6④ 判别变异自证 | 167 |
| FAL | A8 | =V7/V9 继任者与门控（固定证据载体） | 171 |
| FAL | A9 | =V10 架构全家族 / 实施分批（可机判） | 177 |
| FAL | A10 | 全量护栏与 capability/锚点 | 183 |
| FAL | A11 | 新组件 `rst_n` 登记义务 | 193 |
| NRL | A1 | =V1 目录 / 命名 / 文档 / 公共面 | 120 |
| NRL | A2 | =V2 依赖边界（正反 + `.d` 闭包） | 125 |
| NRL | A3 | =V3 协议中立（两条） | 130 |
| NRL | A4 | =V4 不重复单跳交换（可机判） | 134 |
| NRL | A5 | =V5 通用 router 可插拔（含自证 + 变异 + `node_id` 边界） | 137 |
| NRL | A6 | =V6 单跳接口契约 + 产物端口表 | 142 |
| NRL | A7 | =V7 2D mesh XY + 边界 + `Route` 穷举等价 | 148 |
| NRL | A8 | =V8 wormhole 锁 / 全驱动 / 复位（状态方程 + 判别变异） | 157 |
| NRL | A9 | =V9 hop-local 公平性 | 164 |
| NRL | A10 | =V10 死锁自由（测试级可机判） | 167 |
| NRL | A11 | =V11 首期范围边界 | 171 |
| NRL | A12 | =V12 capability + 判据 + 锚点 | 174 |
| NRL | A13 | =V13 既有面零影响（白名单） | 184 |
| NRL | A14 | =V14 门控与夹具 | 192 |

### 7.7 `ADR-083` 的 4 条 dated 段判据收口（**不在 94 条分母内**）

> ⚠️ `ADR-083` **不属**本批 11 篇（ADR-092~102）⇒ 其 dated addendum 的 4 条 `G8-x` **不计入 94 条分母**，但**必须收口**（不留无解释的未勾行）。

| # | 判据 | 复现命令 | 输出摘要 | 结论 |
|---|---|---|---|---|
| G8-1 | P2′ **命中集**（`Analyzer.scan()` 的实际命中 · 含 `ch::ch_cpu::kToHostAddr`） | `python3 scripts/lib/address_map_single_truth.py --repo . --list-sites`；`bash scripts/verify_address_map_single_truth.sh` | **【新（收尾复核批 · 2026-12-28）】** P2′ 命中集**已含** `kToHostAddr` ⇒ 命中 **1 对**（`examples/ch-riscv-soc-common/ch_riscv_soc_core.h` · `kToHostAddr`）· 对应登记行 **1 条** ⇒ **R-a 双向 1:1 成立**；主检查 rc=0 `✅ PASS（登记 251 行 · P2′ 命中 144 个 (文件, 表达式) 对）` | ✅ **满足**（**收尾复核批改判** · 见 §9） |
| G8-2 | tsv 中该符号的 `kind=derived` 登记行（第 3 列 = 归一锚 `kToHostAddr` · 第 4 列 = `0x80010000` · 第 5 列 = `ch::ch_cpu::kToHostAddr`） | `awk -F'\t' '$1=="derived" && $3=="kToHostAddr"' .rddf/checks/address-map-sites.tsv` | **【新（收尾复核批）】** 按 tab 切分逐列核对 = `derived \| examples/ch-riscv-soc-common/ch_riscv_soc_core.h \| kToHostAddr \| 0x80010000 \| ch::ch_cpu::kToHostAddr`；同文件 `kind=definition include/ch-cpu/riscv/rv32i_mem_map.h` 行**恰 1 条** | ✅ **满足**（**收尾复核批改判** · 见 §9） |
| G8-3 | 护栏主检查 + `--self-test` 绿（**含新符号的投毒夹具**） | `bash scripts/verify_address_map_single_truth.sh --self-test` | **【新（收尾复核批）】** 主检查 rc=0 PASS；`--self-test` rc=0 `✅ PASS（表 A 9 项投毒全红 + 基线/还原全绿）`；**新符号 4 项夹具逐条转红**：M5 改 `kToHostAddr` 定义值 ⇒ P1/P1-b 红 · M6 删引用 ⇒ R-a② 红 · M7 换未登记符号 ⇒ R-a② 红 · M8 新符号未登记下游 ⇒ R-a① 红 | ✅ **满足**（**收尾复核批改判** · 见 §9） |
| G8-4 | 探针 include 路径**未扩到 `examples/`** | `grep -n "#include" scripts/fixtures/address_map_single_truth/table_values.cpp` | **【新】** include 列表 = `cpu/riscv/rv32i_mem_map.h` + `<cstdio>` ⇒ **不含** `examples/` 路径 ⇒ 满足（裁定真源 = `.rddf/reviews/adr-099-address-map-r1-adjudication-2026-12-28.md` §5.2 · 裁定「**不扩** `-I`」） | ✅ 满足 |

**`ADR-083` 终态**：4 条 = 已勾 **4**（G8-1..G8-4）· 未勾 **0**（**收尾复核批 · 2026-12-28** 改判：G8-1..G8-3 的承接方 `interconnect-address-map-sites-registration-2026-12` 已归档且 A1–A10 全 pass ⇒ 原「分期延后」行尾理由过期 ⇒ ADR 侧同步改勾，见 §9）。

---

## 8. 审稿判定行与处置（2026-12-28 · 本批）

> 本节是 §6.1 #11/#12 所引用的「§8」。判定行以审稿者输出为准；本节记录判定与处置。

### 8.1 oracle（arch 档 · 第 6 轮 · 用户 2026-12-28 明确批准）

- 形态：复审（增量，只核 B1–B6 闭合）
- **判定：REJECT**（6 BLOCKER B1–B6 + 6 SHOULD_FIX SF-1..SF-6 + 文档卫生项）
- 处置：逐条见 §6.2（B1–B6 同批处置；SF-1..SF-6 与文档卫生项同批修正）

### 8.2 critic（arch 档 · 第 1 轮 · 本批首次）

- 形态：完整审查（非增量）；profile = plan, arch（13 篇 ADR diff + 3 篇 improvement + 2 篇 review 作支撑材料）
- **审查结论：APPROVE_WITH_CONDITIONS**；`mergeable: yes`；`scope_exceeded: true`；**0 BLOCKER**
- 轮次口径：上一会话派出的首个子会话（`ses_d450540f5ffeavOSiJwt8vJRKu`）04:59 中断且无任何判定输出 ⇒ 不计一轮；本会话重发同 7 字段 prompt 完成第 1 轮（`ses_d44f98374ffe55R5i2L4IUnC76`）⇒ 预算 2 轮内已用 1 轮。
- critic 逐条结论（摘要）：
  1. 证据诚实（B1/B2 闭合核验）：✅ —— `ADR-099` V6 / `ADR-098` V4 已撤回勾选 + 行尾三态；§7.3 `99-6` 明写「护栏 rc=0 只覆盖首期断言一项，不能代表整条 V6」；独立复跑 `git diff --name-only 83380118 86faeed3 -- <保护面>` = 空 · `83380118..HEAD` 同保护面 = 10 文件 · `git diff --name-only 2fbc73e6 94effb0b -- …` = 空。
  2. 未勾原因属实：✅ —— 10 条未勾逐一核到仓内事实。
  3. 修订不偷换实质：✅ —— R-1 只动 `ADR-096` V1 行尾 + dated 段（D1 未动）；R-2 判据本体改写仅 `V1⑤`/`V6` 两个 checkbox；六处决策行原句保留 + 仅 `⚠️` 导航指针；全批无第 3 处判据本体改写 ⇒「只保留 2 条判据修订」成立。
  4. dated 段 × 元数据三方一致：✅ —— G-4 10 行 × RFS A9（9 行）× RMP A9（1 行）逐行核对：行集互斥、并集 = 10、四列逐项语义一致；RMP A9 引用的 A1/A2/A3 实际存在（`:175/:180/:183`）。
  5. 没有把未实现写成已实现：✅ —— 独立复算 11 篇顶格 checkbox = 99（92:7 / 93:8 / 94:11 / 95:6 / 96:8 / 97:6 / 98:8 / 99:8+5 / 100:8 / 101:10 / 102:14）= 已勾 89 / 未勾 10；ADR-083 `G8-x` 4 条单列（1 勾 / 3 未勾）与 §7.7 一致；§7.6 索引抽核 1 条命中。 ⇒ ⚠️ **（2026-12-28 收尾复核批补注）此处计数为**本轮 critic 审稿时点**的快照**（89 / 10 · ADR-083 1 / 3）⇒ 收尾复核批后终态 = **90 / 9 · ADR-083 4 / 0**（见 §9.2）⇒ **未勾构成不变**（9 条仍全部带三态原因）⇒ 本轮「没有把未实现写成已实现」的结论**不受影响**。
- **SHOULD_FIX（2 条 · 均 critic 标注范围外 ⇒ 按预算规则不进入返工队列，登记 backlog）**：
  - **SF-1（范围外 · 既有遗留）**：`docs/adr/ADR-083` V1–V10 与 `docs/adr/ADR-077` V1–V12 主判据段仍为未收口态（`- [ ]` 无三态注记）；分母 94 刻意排除它们是已声明的范围决策 ⇒ 建议下一批按 P-1/P-2 同款模式登记（含勾选/三态收口）。**登记：不本批返工，交下一批治理。**
  - **SF-2（范围外 · 历史稿注记缺失）**：`.rddf/improvements/ch-riscv-mini-soc-2026-12.md:215`（A6）仍写 `REGISTERED_SOC 2 → 4`，与首期断言 `== 3` 冲突；历史稿不回改正确 ⇒ **已在本节 §7.3 `99-6` 行补注记**（消解记录留在可查处）。
- **NITS（2 条 · 不阻断 · 记录 backlog，本批不改）**：
  - **NIT-1**：`docs/adr/ADR-099` `:307`（G4-2）「本表」自指歧义（G-4 的 10 行表无「闭合证据落点」列，该列在 RFS A9 表）⇒ 建议改「`ch-riscv-full-soc-2026-12` A9 表」⇒ **本批不改**（避免在 critic 审后移动被审对象）⇒ 记下一批。
  - **NIT-2**：第一份 improvement frontmatter 时态滞后（「第 6 轮复审待跑」/「6 BLOCKER 正在同批处置」）⇒ 属 planner 写集，本批不改 ⇒ 记下一批（change P0 时对齐）。
- **机械复核（本会话实跑 · 2026-12-28）**：
  - 账本 §7.3 的 8 条【新】护栏复跑全 rc=0：`verify_docs_links` · `verify_agents_size` · `verify_guard_reachability` · `verify_public_api_visibility` · `verify_arch_ledger_residuals` · `verify_examples_rtl_sim_coverage` · `verify_address_map_single_truth` · `verify_ch_riscv_soc_structure`。
  - A3④ 残留路径校验：6 个完整旧路径串 × 9 个文件 = **0 命中**。
  - 提交门复核（`commit-gate.json` 全量验证命令）：首跑发现 2 份新 improvement frontmatter YAML 非法 / 状态词无法提取（`source:` 含 `: ` 未加引号 · `上游依赖:` 以 `**` 开头 · `状态:` 以 `"📝 **draft**` 开头）⇒ 由用户口令切 `planner` 仅修 frontmatter 形态（整值加双引号 + `状态: draft（…）`，契约内容零改动）后复跑转绿；再切回 `architect` 提交。
- **审稿预算**：oracle 第 6 轮（用户批准）1 轮 + critic 第 1 轮（本批首次）；**0 BLOCKER ⇒ 不触发复审**。`scope_exceeded: true` 的条目（SF-1/SF-2）不进返工队列，已登记 backlog。
- **审稿记录落点**：13 篇 ADR 既有 `.rddf/reviews/ADR-*.md` 末尾已追加本批结论（既有行零删改 · 见提交 diff）。

---

## 9. 收尾复核批（**2026-12-28 · 独立复审后**）

> **触发**：本台账落盘（14:24）之后，仓内又发生 **2 次归档提交**（`3252397c` 14:58 · `4776312d` 15:18 / `72ea08c4` 15:21）⇒ ⇒ 台账 §1/§7.3 记录的部分【新】证据**已过期**。
> **本节是 dated 追加** ⇒ 不修改上方 §1–§8 的历史快照（其记录的是「本台账落盘时」的终态）。

### 9.1 两处 CI 回归（台账未收录 · 本批修复）

| 护栏（CI 门） | 台账落盘时 | 本批复核时 | 引入提交 | 根因 | 本批处置 |
|---|---|---|---|---|---|
| `verify_public_api_visibility.sh`（`ci.yml:972/979`） | rc=0（§7.3 `94-8` / `100-8` 引为证据） | **rc=1**（2 处 R1 违规） | `3252397c` + `4776312d`/`72ea08c4` | 两个 **2026-12-28** 归档 change 的 proposal **缺 `## 用户可见变更` 段** ⇒ R1「归档 change MUST 携带非空用户可见变更段」红 | **补该段**（2 个 proposal · 位置与体例照 `2026-12-26-axi4-legacy-retirement-2026-12` 样板）⇒ rc=0 复绿；`--self-test` rc=0（M1–M5 判别力在） |
| `verify_chlib_naming_honesty.sh`（`ci.yml:1388/1396`） | 未收录 | **rc=1**（R3 红） | `2026-12-26-stream-component-library-2026-12` 归档起（`fabric-assembly-layer` / `noc-routing-layer` 同缺） | R3「**最近的**、proposal 提到 `include/chlib/` 的归档 change MUST 带 `<!-- touched-components: ... -->` 标记」⇒ 这 3 个 change 的 proposal 提到 `include/chlib/**` 却**未带标记** | **补空标记**（3 个 proposal · `<!-- touched-components: -->`）⇒ rc=0 复绿；`--self-test` rc=0（3 种投毒全被抓住）⇒ R3 现报「18 个归档 change 声明的组件全部已登记」 |

- ⚠️ **空标记的如实性**：补标记前已核实 —— `git log --since=2026-12-19 -- include/chlib/` 在该区间**只有** `15e39da6`（ALR 批 · 其 proposal **本就带标记**）⇒ 这 3 个 change 对 `include/chlib/**` **零 diff** ⇒ **空标记**（`<!-- touched-components: -->`）是**如实声明**，非「以空标记掩盖改动」。
- ⚠️ **R3 的机械义务只在「最近的那个」** ⇒ 必须**连着补到上一个已带标记的 change 为止**（本批 = 3 个：`stream-component-library` → `fabric-assembly-layer` → `noc-routing-layer`）⇒ 只补 1 个仍红。

### 9.2 4 条 checkbox 改勾（承接方已落地 ⇒ 原「分期延后」理由过期）

| ADR | 判据 | 原行尾理由 | 现判定 | 依据 |
|---|---|---|---|---|
| ADR-099 | **G10-1** | `分期延后：interconnect-address-map-sites-registration-2026-12（… · 尚未落地）` | ✅ **满足** | 该 change **已归档**（`4776312d` / `72ea08c4`）+ 验收报告 A1–A10 **全 pass**；tsv 头部台账 3 条窗口 base 具名条目 + tohost `kind=derived` 数据行（按 tab 切分逐列核对）⇒ P1 + P1-b 闭合 |
| ADR-083 | **G8-1** | `分期延后：…（R1-a 支 · P2′ 扫描面扩到 … 后才有对应命中集）` | ✅ **满足** | P2′ 命中集已含 `kToHostAddr`（**1 对**）· 对应登记行 **1 条** ⇒ R-a 双向 1:1 |
| ADR-083 | **G8-2** | `分期延后：…（R1-a 支 · tsv 的 kind=derived 行尚未新增）` | ✅ **满足** | 数据行已存在且 5 列逐字核对通过 |
| ADR-083 | **G8-3** | `分期延后：…（护栏主检查 + --self-test 的新符号投毒夹具尚未落地）` | ✅ **满足** | 主检查绿 + `--self-test` 表 A 9 项投毒全红（含新符号 4 项 M5/M6/M7/M8） |

- ⇒ **终态变化**：11 篇顶格 checkbox **99** 行 = 已勾 **90** · 未勾 **9**（原 89 / 10）⇒ §7.5 的终态计数行**已同步**；`ADR-083` 的 4 条 `G8-x` = 已勾 **4** · 未勾 **0** ⇒ §7.7 终态行**已同步**。
- ⇒ **未勾的 9 条构成不变**（分期延后 6：ADR-098 V4/V5 · ADR-099 V4/V5/V6 · G4-3；未实施 3：ADR-094 V11 · ADR-100 V2 · ADR-101 V9）⇒ **无「把未实现写成已实现」**。

### 9.3 本批改动清单（7 个文件）

| 文件 | 改动 | 性质 |
|---|---|---|
| `openspec/changes/archive/2026-12-28-adr-092-102-governance-alignment-2026-12/proposal.md` | 补 `## 用户可见变更` 段 | 归档载体补全（护栏 R1 要求） |
| `openspec/changes/archive/2026-12-28-interconnect-address-map-sites-registration-2026-12/proposal.md` | 补 `## 用户可见变更` 段 | 同上 |
| `openspec/changes/archive/2026-12-26-stream-component-library-2026-12/proposal.md` | 补 `<!-- touched-components: -->` | 护栏 R3 要求（如实空标记） |
| `openspec/changes/archive/2026-12-27-fabric-assembly-layer/proposal.md` | 同上 | 同上 |
| `openspec/changes/archive/2026-12-27-noc-routing-layer/proposal.md` | 同上 | 同上 |
| `docs/adr/ADR-099-ch-riscv-soc-product-shape-and-onchip-devices.md` | G10-1 `- [ ]` → `- [x]` + 证据行 | **勾选状态变更**（判据本体零改动） |
| `docs/adr/ADR-083-axi-address-map-single-truth-closure.md` | G8-1/G8-2/G8-3 `- [ ]` → `- [x]` + 证据行 | 同上 |
| `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` | §7.5 / §7.7 终态同步 + 本节 §9 | 台账如实化 |

### 9.4 本批复核的复跑结果（机器证据）

- **护栏 24 个全绿**（本次收尾复核实跑）：`verify_interconnect_protocol_isolation` · `verify_interconnect_field_contracts` · `verify_interconnect_fabric_boundary` · `verify_interconnect_window_guard` · `verify_ch_cpu_no_cpu_dep` · `verify_ch_cache_no_cpu_dep` · `verify_ch_dev_no_forbidden_dep` · `verify_ch_stream_no_forbidden_dep` · `verify_noc_boundary` · `verify_noc_protocol_neutral` · `verify_noc_single_hop_guard` · `verify_noc_ready_ownership` · `verify_ch_riscv_soc_structure` · `verify_examples_rtl_sim_coverage` · `verify_header_self_contained` · `verify_docs_links` · `verify_guard_reachability` · `verify_agents_size` · `verify_address_map_single_truth` · `verify_input_port_required_registry` · `verify_rst_n_wiring` · `verify_no_duplicate_rv32i_headers` · `verify_example_only_headers` · `verify_public_api_visibility` · `verify_chlib_naming_honesty` ⇒ **全部 rc=0**。
- **commit-gate 10 条全绿**：`verify_docs_links` · `verify_guard_reachability` · `verify_openspec_delta` · `verify_openspec_purpose` · `verify_improvement_index` · `verify_improvement_status_truth` · `verify_arch_ledger_residuals` · `verify_product_lines` · `verify_roadmap_fragments` · `verify_test_counts`。
- **保护面零 diff 4 条复跑**（固定双端点）= **0 文件**：`2fbc73e6..94effb0b`（GIA）· `68de7fe8..612187b7`（IRPA）· `83380118..86faeed3`（CCSN2）· `ddf2aea1..46be41dd`（CCIC）。
- ⚠️ **未能复跑**：宿主**无 `build/` 树** ⇒ 依赖 ctest / 示例二进制的判据（约 35 条）**今日无法复跑** ⇒ 其证据仍落在 15 份归档验收报告上 ⇒ **属环境信号（非判据信号）** ⇒ **不得**读成「未满足」，亦**不得**宣称今日已复跑。

---

## 10. 治理后续批（dated 追加 · 2026-12-28 晚）

> **性质**：本节是 dated 追加 ⇒ **不修改** §1–§9 的历史快照。明细见 `.rddf/reviews/adr-092-102-governance-followup-2026-12-28.md`。

- **4 条 `governance_tasks` 已全部落地**：
  - ADR-100 V7 / ADR-102 V1 安装树长期载体 = `tests/fixtures/noc_consumer/noc_consumer_tu.cpp` + `tests/fixtures/install_tree_consumer/CMakeLists.txt` + `scripts/verify_downstream_consumer.sh` **R7/R8**（+ `--self-test` M3a/M3b）⇒ 仅单一 `-I<prefix>/include/cpp-hdl` 编译 + 链接 + 运行 ⇒ `RESULT: PASS`。
  - ADR-094 V11 判据修订 **R-4**（显式例外集 `{include/axi4/AGENTS.md, include/axi4/byte_lane.h}` · 固定双端点 `15e39da6~1 → 15e39da6`）⇒ V11 改勾 + AC 映射回填（AC-3 + AC-4 + AC-5 + AC-6）。
  - ADR-100 V2 dated 回写（探针结论：形态 A 不可行 ⇒ 形态 B；探针源退役登记）⇒ V2 改勾。
  - ADR-101 V9 门控载体 = `.rddf/roadmap/objectives/objective-interconnect-sequence-gate.md` ⇒ V9 改勾。
- **审稿**：oracle（arch 档 · 本批第 1 轮）**APPROVE**；critic（arch, plan, build 档 · 本批第 1 轮）**APPROVE**（`mergeable: yes` · `scope_exceeded: false` · 0 BLOCKER · 0 SHOULD_FIX · 1 NIT）。
- **终态计数（11 篇顶格 checkbox）**：99 行 = 已勾 **93** / 未勾 **6**（原 90 / 9；本批改勾 3）⇒ 剩余 6 条全部为分期延后（ADR-098 V4/V5 · ADR-099 V4/V5/V6 · G4-3）· **未实施 0 条**；ADR-083 `G8-x` 保持 4/0。