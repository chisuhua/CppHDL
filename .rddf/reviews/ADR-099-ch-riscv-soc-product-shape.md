# ADR-099 审稿报告

- ADR: `docs/adr/ADR-099-ch-riscv-soc-product-shape-and-onchip-devices.md`
- 日期: 2026-12-23
- 角色: architect（build agent 主会话）
- 状态: **双审闭合**；ADR Status = **Accepted**（2026-12-23 用户签批）
- 审查预算: oracle 2 轮（1 轮审查 + 1 轮增量复审）· critic 2 轮（1 轮审查 + 1 轮增量复审）· metis 1 轮（架构路径的意图检查点 gap 分析）

---

## 意图检查点（oracle 调用前）

- **用户请求（2026-12-23）**：阅读 `.rddf/reviews/ch-riscv-soc-arch-conflict-options-2026-12-23.md`（builder 的冲突/选项清单）→ 切 architect → 深入调研 → 给出下一步建议。
- **意图陈述（写入 oracle 输入）**：要解决的问题 = 裁定 ch-riscv mini/full SoC 的**产品形态**与**片上从端归属**，并消除与已签批 ADR-098 D2/D3/D6/V4/V5、ADR-077 D4′ 的冲突（builder 的 6 项冲突并非独立决策：片上从端归属决定产品形态，形态再决定协议交付面与端到端归属）；范围边界 = 只管「产品形态 + 片上从端 + 装配接缝 + 端到端归属 + 登记义务」，不管 ISA 语义 / cache 内部语义 / 微架构 / Verilator 后端 / 协议适配器内部实现，不改 ADR-092..097 正文。审查域 = `其他审查`。
- **歧义 / 隐藏意图**：用户已就 4 个前提显式拍板（产品形态 = R；regblock = 原生 MemMapped；装载 = `prog_*` 根端口；落点 = 新建 `include/ch-dev/` 库）⇒ **无 ≥2 种合理解读**；但**可枚举的**歧义 / slop / 边界情况需先枚举 ⇒ 按 architect 路径的意图检查点**单独调用 metis 1 轮**（gap 分析，预算 1 轮），其输出作**材料**进 oracle/修订，**不与 oracle 并行**、不作为判定。
- **metis 结论不构成判定**：metis 输出 6 节（隐藏意图 / 歧义 / AI slop 风险 / 缺失的验收标准 / 边界情况 / 建议修改）⇒ 全部作为**材料**吸收，判定权归 oracle（先）与 critic（后）。

## 用户裁决记录（2026-12-23）

① 产品形态 = **R**（闭合单芯片 + 1 个对外扩展窗口）② 寄存器读写控制器 = **原生 MemMapped regblock**（协议无关 · 可复用）③ 固件装载 = **`prog_we`/`prog_addr`/`prog_data` 根端口** ④ 片上从端 IP 落点 = **新建 `include/ch-dev/` 库**（接受「修订 ADR-098 D3 半句 + 登记 `verify_example_only_headers.sh` 豁免 + 同步 `EXPECTED` 锚点」这串动作）。

## metis（第 1 轮 · gap 分析 · 材料）

- 输出 6 节；**不产生判定行**。已吸收要点（rev.1）：产品边界与命名映射未钉（s2 adapter 归属 / 2 个 SoC 根 / 产品面协议）· `prog_*` 寻址口径自相矛盾（绝对地址 vs 窗口内偏移 vs 字地址）· RAM slave 被绑定 SoC 专属语义（tohost / 装载）⇒ 复用性受损 · RegBlock 缺通用寄存器块抽象 · 端到端降级未在决策层点明为取舍 · 缺「请求支持集 / 复位边界 / prog 协议细则 / RegBlock 寄存器语义 / tohost 契约 / s2 外部从端 / 多主端并发」判据 · 缺「prog 直写与 cache 陈旧行 / prog 与 fabric 并发 / 窗口缝隙 / 多拍请求进入片上设备 / RegBlock 复位与非法访问 / s2 迟到响应」边界 · V1–V8 多条不可机判。
- **metis 提的 4 项「用户诉求落差」**：设备层可复用（已采纳）· core→bridge 降级为内部 helper（已显式回应，见 ADR §1.4）· `ch-dev` 与 SoC 语义解耦（已采纳：tohost 判定外置到装配层）· 端到端降级点明为取舍（已落 D6 + §4）。

## oracle（第 1 轮）

- **判定: REJECT**（审查域 = 其他审查）—— 方向成立，但草案在目标场景有 **3 阻断 + 3 高**（+ 若干中低）。

| ID | 摘要 | 处置 |
|---|---|---|
| **B1 阻断** | **V4 与已交付 cache 的既定行为直接矛盾**：草案要求 DirectPath 与窗口内 miss 的 DCache 在下游看到「逐字相同」的请求字段；但 DCache miss 发 `BEATS_PER_LINE` 笔读（地址 `line_base + 4k`、下游 `id = 0`），DirectPath 逐字透传 ⇒ 请求笔数/地址/ID 都不可能相同 ⇒ **正确的 cache 反而无法通过** | **已修**（rev.2 §5 V4 重写）：拆成 **DirectPath 独立全字段透传用例** + **DCache 独立手推序列用例**（恰好 `BEATS_PER_LINE` 笔 / `line_base+4k` / `len=0` / `burst=INCR` / `size=2` / 下游 `id=0`）+ **等价性只在上游语义层**（最终数据 / 最终响应 / 错误传播，**明确不比较拍数**）+ **窗口外旁路独立用例** ⇒ **未改 cache 既有契约** |
| **B2 阻断** | **对 ADR-098 的修订范围与同步判据自相矛盾**：声明修订 D3/V4/V5，D7 却只登记 D3 半句，V7 反而要求其余零 diff ⇒ 实施后留下两套权威；且实际变化不止半句（D3 的 `S=1/S=2`、每从口各自 adapter/从端；D2 的组装顺序） | **已修**（rev.2）：重构为 **Amends 修订矩阵**（rev.3 扩到 7 行，含 D6「允许」清单），逐行标注「无决策变更 / **含实质变更**」；V7 的零 diff 判据改为「ADR-092..097 全空 + ADR-077/098 的 diff 只落在 Amends 表列出的 dated 段落」并给基准 |
| **B3 阻断** | **D5 的根观测口与声明保持不变的 ADR-077 D1 冲突**：ADR-077 D1 禁止把核的 `dbg_*`/`obs_*` 上抬为根端口（要求根自有语义），草案却直接暴露 `obs_pc`/`obs_instret` ⇒ 该产品端口面在「ADR-077 D1 不修改」前提下不可签批 | **已修**（rev.2 + rev.3）：删 `obs_pc`/`obs_instret` ⇒ 改为 **根自有**形态（`obs_retire_count` = 核 `obs_instret` 的**拍间差分**累计；3 个错误口 = **SoC 自有粘滞错误态**（清除仅由 `rst_n`）；`obs_tohost_*` = SoC 级事件）⇒ 根自有 11 根 ⇒ 产品端口面 **34 根**；ADR-098 D3/V4 的观察口条款列入 Amends ④ |
| **H4 高** | **`ch-dev` 事务契约不足以避免死锁与并发串扰**：未要求正常响应在反压下保持；未定义 outstanding 纪律（core 读写**按方向**在途 ⇒ I 读 + D 写可同达）；`SlaveErr` 与 Core `DecErr` 分层错（ADR-094 §6.4 规定不支持 opcode 由 Core 回 `DecErr`）；RAM 窗口外地址可能低位截断别名 | **已修**（rev.2 D4 事务契约 6 条 + rev.3 追加 1 条）：正常响应**保持 `valid` + payload** / **合计单 outstanding** / 错误分层（未映射 + 不支持 `opcode` ⇒ **Core 回 `DecErr` 不到设备**；设备窗口内 size/len/burst 非法 + 非法寄存器偏移 + 窗口外直驱 ⇒ 设备 `SlaveErr`）/ 首期只支持单拍全字 / `wr_obs_*` 语义 / 复位边界（控制状态清空 vs 字节银行内容保持） / **direct 写 × 总线写并发 = 库级未定义 + SoC 侧不重叠** |
| **H5 高** | **否决字节道实现的论证不成立**：草案以「字节寻址必 4 拍」否决更简单的方案；实际可用 **4 个 `ch_mem<ch_uint<8>, Depth>` 字节银行**：四银行并行 `sread` 仍 1 拍，按 `wstrb[i]` 选银行写，**无需 RMW**，且不修改冻结的 `include/core/**` | **已修**（rev.2）：采纳 **4 字节银行** ⇒ 删除 RMW 与「上游写串行化」前提；并登记「窄读 = 后续泛化项」（rev.3） |
| **H6 高** | **D7 登记与护栏清单不闭合**：结构护栏未登记 / `ch-cpu` 护栏未扩扫 / 两个 TB 未进 `CH_TRACKED_EXAMPLE_TARGETS` / `rst_n` 预设 4 行 / `ch-dev` 护栏缺反向规则与扫描面 | **已修**（rev.2 D7 扩到 ⑰ + rev.3 增 ⑱⑲）：结构护栏 CI 登记 / `verify_ch_cpu_no_cpu_dep.sh` 扩扫 / `CH_TRACKED_EXAMPLE_TARGETS` / `rst_n` **全量盘点不预设行数** / `ch-dev` 护栏正反向 + 测试/编译负例/`.d` 扫描面 / **⑱ 3 份 improvement 的 AC 回写逐份清单** / **⑲ 8 个组件级协议变体的载体与登记面** |

## oracle 增量复审（第 2 轮 · 只验闭合 + 新 diff）

- **判定: APPROVE**（审查域 = 其他审查）—— 上一轮 **3 阻断 + 3 高 + 中低项全部闭合**；rev.2/rev.3 新增内容**未出现**四类新 BLOCKER。
- 逐条闭合判定（B1 / B2 / B3 / H4 / H5 / H6 / 中低项）全部「已闭合」，每条附草案位置与代码事实对照（含 `ch_stream_d_cache.h:363-392`、`ADR-098:110-114`、`ADR-094:261-275`、`include/core/mem.h:153-233`、`pipeline_core.h:194-203`）。
- **唯一 NIT**：§4 的「无死锁 / 无饥饿」是绝对表述，未含「下游最终会响应」的活锁前提 ⇒ **已修**（改为「**在『下游最终会响应』且仲裁公平的前提下**无死锁 / 无饥饿」）。
- 明确「本轮可通过 rev.3，无需再进行 oracle 全量重审」。

## critic（arch 档 · 第 1 轮）

- **判定: REJECT** · `mergeable: no` · `scope_exceeded: false` —— **1 BLOCKER + 6 SHOULD_FIX + 5 NIT**。

| ID | 摘要 | 处置 |
|---|---|---|
| **B1 阻断** | **V1 ⑤ 与 D2 自相矛盾且判据空洞**：D2 钉死「唯一共享 SoC core 定义 = 单文件 · 不复制」，V1 ⑤ 却写「mini/full **两份共享 core 头**的差异归类」⇒ 单文件设计下该判据恒绿、可被平凡满足、失去判别力；两份头设计则违反 D2 | **已修**（rev.3）：V1 ⑤ 改为「**两个产品顶层头**中共享 core 的**实例化段**差异白名单（接缝类型实参 + 窗口几何实参 + 片上从端类型实参）+ **共享 core 头自身零差异**」+ 判别力自证（投毒 full 顶层白名单外实参 ⇒ 必红） |
| **S1** | 三个错误口写成核 io 输出的组合 OR ⇒ 与 ADR-077 D1「不是内部信号直通」的边界未论证；锁存形态未定义 | **已修**（rev.3）：改为 **SoC 自有粘滞错误态**（置位 = 对应源本拍报错；**清除仅由 `rst_n`**）+ V3 判据（不复位保持 1 / 复位清 0） |
| **S2** | `obs_retire_count` 的事件源**不存在**（核 io 面无独立退休事件输出） | **已修**（rev.3）：事件源 = **核 `obs_instret` 的拍间差分**（SoC 自持 `prev_instret`）⇒ 不新增核输出 ⇒ 不动 ADR-096/097 |
| **S3** | direct 写口 × 总线写的同拍同址并发未定义（`ch_mem` 每次 `write()` 新建独立写端口 ⇒ 结构上可同拍双写） | **已修**（rev.3 D4 + V2）：库级 = **未定义 · 调用方 MUST NOT 依赖**；SoC 侧 MUST 保证不重叠（装载仅 `rst_n == 0`）⇒ 写入 `ch-dev` AGENTS.md + 补判据 |
| **S4** | 3 份 improvement 的 AC 回写未进 D7 承重清单 | **已修**（rev.3 D7 ⑱）：逐份 7 项 AC 面清单 |
| **S5** | 8 个组件级协议变体的载体与登记面未指定 | **已修**（rev.3 D7 ⑲）：载体 = `examples/ch-riscv-soc-common/tests/test_ch_riscv_soc_protocols.cpp` ⇒ `CTEST_TOTAL` +1 / `EXAMPLES_TEST_SOURCES` +1；不是 example TB / 不是 SoC 级根 |
| **S6** | V1 缺反向条款（不同模板实参的 `MemMappedCore` 不被断言） | **已修**（rev.3 V1 ①）：`MemMappedCore<` **命中总数 == 1** 且唯一处实参为 `<2,3,...>` |
| **N1–N5** | 窄读后续泛化登记 / 吞吐代价入 §4 / tohost 脉冲 ≠ 粘滞 / 首期 RegSpec 无 DMA 消费者 / ADR-098 D6 允许清单 | **全部已修**：D4「后续泛化项」· §4 吞吐代价行 · D5「脉冲 ⇒ 非粘滞」· D4「SoC 内首期无 DMA 主端消费者 ⇒ 写副作用仅组件级可观测」· **Amends ⑦**（ADR-098 D6「允许」清单增 `include/ch-dev/**`）+ 「不修改」清单去掉 D6 + D7 ① 改 ①–⑦ + §4 计数改 7 处 / 5 处实质变更 |

- critic **已核实无需重验的事实基础**：D4 错误分层与 core 实际行为一致（未映射/非法 opcode 被 `req[]` 过滤 + `kRespDecErr` 自应答 ⇒ 请求确实不到设备，`mem_mapped_core.h:131,239`）· 21 根 AXI4-Lite 端口面与 `Axi4LiteSlavePorts` 成员数**逐字一致**（5+4+3+5+4 = 21）⇒ 34 根产品端口面算术成立 · `EXPECTED=44` 与违规判据核实 · **Amends ①–⑥ 与 ADR-098 D2:74 / D3:79-83,101 / V4:196 / V5:197、ADR-077 D4′:300-315 的实际文本逐一对照，未发现未声明的实质修订点**（含 D1 cache 契约 / D4 无缓冲 / D6 边界 / D7 复位契约 / ADR-092 D1 / ADR-094 §6.4 均无冲突）· 11 组选项对比均有备选 + 理由 · 回滚路径存在。

## critic 增量复审（第 2 轮 · 只验闭合 + 新 diff）

- **判定: APPROVE**（`review_profile: arch`）· `mergeable: yes` · `scope_exceeded: false` —— 上一轮 **1 BLOCKER + 6 SHOULD_FIX + 5 NIT 全部闭合**；rev.2 → rev.3 新增 diff **未引入新 BLOCKER**。
- 逐条闭合判定见下表：

| # | critic 第 1 轮问题 | rev.3 闭合判定 | 证据（草案位置） |
|---|---|---|---|
| B1 阻断 | V1 ⑤ 与 D2 矛盾 / 判据空洞 | **已闭合** | §5 V1 ⑤ 重写 + 判别力自证（投毒 ⇒ 必红） |
| S1 | 错误口 = 核 io 组合 OR | **已闭合** | §2.5 观测口表第 2 行（粘滞错误态，置位/清除条件）· §5 V3 |
| S2 | `obs_retire_count` 事件源不存在 | **已闭合** | §2.5 观测口表第 1 行（`obs_instret` 拍间差分）· §5 V3 |
| S3 | direct 写 × 总线写并发未定义 | **已闭合** | §2.4 事务契约新增条（库级未定义 + SoC 侧不重叠）· §5 V2 |
| S4 | 3 份 improvement 的 AC 回写未进 D7 | **已闭合** | §2.7 D7 ⑱（逐份 7 项 AC 面清单） |
| S5 | 8 个组件级协议变体的载体/登记面 | **已闭合** | §2.7 D7 ⑲（载体 + 登记面 + 非 SoC 级根） |
| S6 | V1 缺反向条款 | **已闭合** | §5 V1 ①（`MemMappedCore<` 命中总数 == 1） |
| N1–N5 | 窄读泛化 / 吞吐代价 / 脉冲≠粘滞 / RegSpec 无 DMA 消费者 / D6 允许清单 | **已闭合** | §2.4 + §4 + Amends ⑦ + §2.7 ① + §5 V7 |

- **critic 第 2 轮提出的 3 条残留项（非阻断）⇒ 已顺修**（未另起一轮评审）：
  1. **SHOULD_FIX**：V1 ⑤ 白名单第二项「窗口几何实参」会弱化护栏（两个产品窗口实参若不同也放过）⇒ 已加「**白名单只放宽『差异的允许范围』，不放宽『值的唯一性』**；三窗口 base/size 在两个产品间**必须逐字相同**，窗口几何实参出现差异**即为违规**」。
  2. **NIT**：「共享 core 头自身零差异」是恒真句 ⇒ 已删除该句，**防复制的牙齿保留在 V1 ①**（`MemMappedCore<` 命中总数 == 1）。
  3. **NIT**：§4 的「修订面 N 处」计数口径不明 ⇒ 已改为「**7 条（按 Amends 条目计）**」并逐条列出。
- critic 第 2 轮明确：**未发现新 BLOCKER**（四类口径逐项核对：无 ADR/契约冲突 / 无缺备选、理由、回滚路径 / 无文档内矛盾 / 无伪决策），并交叉核对了 V1 ⑤ 与 D2/D3 的自洽性、`rst_n` 边界在 D4/D5/V2/V3 四处的口径一致性、V7 零 diff 正则的不漏不重、端口面 2+11+21=34 的全文一致性。

## 收口

- **四要素齐备**：元数据（Status / Date / Author / Parent / **Amends 修订矩阵** / 关联 change / AC 映射 / 审稿指针 / 用户裁决记录 / rev.2·rev.3 修订说明）· 选项对比表（**11 组**，每组含结论 + 理由）· 独立「后果 / 代价」章（正面 / 负面与风险 / 回滚路径）· Verification（**V1–V8**，前瞻可勾选，每条给可执行命令或 ctest target + 可观测信号 + 负向对照）。
- **双审闭合**：oracle 第 1 轮 REJECT → rev.2 → oracle 第 2 轮 **APPROVE**；critic 第 1 轮 REJECT → rev.3 → critic 第 2 轮 **APPROVE**。
- **Status**: Draft → Proposed（2026-12-23 双审闭合）→ **Accepted**（2026-12-23 用户签批）。
- **关联 change**: `backlog: ch-riscv-soc-product-shape-2026-12`（尚未立项；由 planner 依据本 ADR 立项；**并回写**既有 `ch-riscv-mini-soc-2026-12` / `ch-riscv-full-soc-2026-12` / `ch-riscv-soc-multiprotocol-2026-12` 三份 improvement ⇒ 回写清单见 D7 ⑱）。**AC 映射**（V1–V7 ↔ change AC 编号）待立项后回填（V8 = 流程门）。
- **修订面（须由 planner 逐处回写，不得只改 D3 半句）**：ADR-098 的 **D2 / D3 / D6 / V4 / V5**（其中 D3 拓扑、D2 组装顺序、D3·V4 观察口、D6 允许清单、V4/V5 共 5 处**含实质变更**）+ ADR-077 **D4′** 的 SoC 级根枚举（无决策变更）。
- **保护面**：本回合**只新增 1 个 ADR 文件 + 1 份审稿报告**；**未修改**任何既有代码 / 已签批 ADR 正文 / 登记面文件（ADR-098 / ADR-077 的 dated 修订是**本 ADR 声明的待执行动作**，由 planner 在立项时落地）。
- **后续（交 planner）**：① 依本 ADR 立项 `ch-riscv-soc-product-shape-2026-12`；② 逐处回写 3 份既有 improvement（D7 ⑱ 的 7 项 AC 面）；③ 落地 Amends ①–⑦ 的 dated 段落；④ 实施顺序建议 = **`ch-dev` 组件级判据 → 共享 core → 两个 SoC 产品面**（**不要**先按 V4 改 cache —— V4 已改为「不改 cache 既有契约」）。


## 2026-12-28 治理对齐批复审（oracle 第 6 轮 + critic 第 1 轮）

- **批次**：`adr-092-102-governance-alignment-2026-12`（主审账本 = `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7–§8）。
- **oracle（arch 档 · 第 6 轮 · 用户 2026-12-28 明确批准）**：判定 **REJECT**（6 BLOCKER B1–B6 + 6 SHOULD_FIX + 文档卫生项）⇒ 已同批处置（账本 §6.2）。
- **critic（arch 档 · 第 1 轮）**：**APPROVE_WITH_CONDITIONS**（`mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER** · 2 SHOULD_FIX（均范围外，登记 backlog）+ 2 NIT）⇒ 判定与处置见账本 §8。
- **本 ADR 本批落笔**：G-4 / G-9 / G-10 dated 段（10 行未闭合子项清单 + 按行分账撤销触发点）+ 6 处决策行 `⚠️` 导航指针 + 8 条 checkbox 收口（**V4 / V5 / V6 撤回勾选**）+ AC 映射字段行重写。
