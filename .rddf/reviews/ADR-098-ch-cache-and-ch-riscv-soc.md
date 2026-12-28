# ADR-098 审稿报告

- ADR: `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md`
- 日期: 2026-12-21
- 角色: architect（build agent 主会话）
- 状态: 双审闭合；ADR Status = **Accepted**（2026-12-21 用户签批）

## 意图检查点（oracle 调用前）

- 用户请求：评估「借鉴 `include/ch-cpu` 思路为 `include/cpu/cache` 设计做 stream 接口版本，并与 `include/ch-cpu` 一起基于 `include/interconnect` 构建支持多种互连协议的 `ch-riscv-mini-soc` / `ch-riscv-full-soc`」；随后裁决：
  1. 新 stream cache 放独立目录 `include/ch-cache`（避免与 ch-cpu 耦合）；
  2. 首期 core 直接经 bridge 接 cache，不加 InstructionBuffer / StoreBuffer（后续若加在 CPU-profile 侧）；
  3. 其余建议（bridge 契约、mini/full 为 SoC 组合档位、多协议限于 MemMapped 家族、cache 仅覆盖 RAM 窗口/MMIO 旁路、首期单拍 fill）全部同意；
  4. 指示：切 architect 起草 ADR，后续由 planner 根据 ADR 立项。
- 意图陈述（写入 oracle 输入）：要解决的问题（为 ch-cpu 建立独立 stream-native cache 库 + CPU-profile↔canonical MemMapped 显式桥 + mini/full SoC 组合，支持 MemMapped 家族 9 协议）+ 范围边界（cache 独立目录、不动冻结面 `include/cpu/**`/`include/axi4/**`/`include/interconnect/**`/`include/chlib/**`/`include/core/**`/`src/**`/既有 examples；不改 ADR-092/093/094/095/096/097 正文；本 ADR 为 ADR-093 V8 跨族桥接延后的落实篇，仅放开 CPU-profile↔MemMapped 单拍桥；审查域 `其他审查`）。
- 歧义/隐藏意图：意图已由用户确认，无 ≥2 合理解读；按 architect 路径的意图检查点先**单独调用 metis 一轮**（gap 分析，预算 1 轮），其输出作材料进 oracle/修订，不与 oracle 并行。

## metis（第 1 轮 · gap 分析）

- 输出 6 节（隐藏意图 / 歧义 / AI slop 风险 / 缺失验收标准 / 边界情况 / 建议修改）；作为**材料**吸收，不作判定。
- 已吸收要点（P0/P1/P2）：
  - 端口视角/方向钉死（`MemMappedMasterPorts` = 面向上游 master 的宿主端口；`MemMappedSlavePorts` = 面向下游从端）；canonical MemMapped 既有承载是 ports/signals（非 `ch_stream<T>` bundle）。
  - bridge：每腿 1 实例（I 只读 / D 读写）、id 锁存并回填（不得依赖下游 id，无 ID 协议恒 0）、`norm`/`bad == (status != Okay)`、early-DW 槽 + 孤儿 DW 观测、A/DW 同 tag 齐备才发写、`opcode_err` 寄存单拍。
  - cache：write-through 命中更新/错误失效、fill 整行缓冲原子提交、victim 预失效、替换策略/位段公式、`static_assert` 固定 token + 负例 TU、窗口 ⊂ fabric 窗口 `static_assert`、`ch_mem` 不存 valid 位、单 outstanding 口径、低两位/`wstrb` 语义。
  - 验收判别性：事务计数 + 顺序（冷 miss=BEATS_PER_LINE 笔、温命中=0 笔、写穿 1 笔等）、双后端（组件级）、字段契约表协议列 `core:ch_cpu`/`core:ch_cache` + 扫描面扩展、护栏登记 `ci.yml`/`guard-reachability.md`/根 `AGENTS.md`、`rst_n` 登记口径、示例登记/计数锚点。
  - 范围边界：明确首期协议交付面（9 协议装配/smoke + 端到端 2 参考协议）、观察口/tohost、`stream_ready_ownership` R8b 结论、共享 SoC core 结构判据。

## oracle（第 1 轮）

- **第 1 轮**：**REJECT**（判定原文：`判定: REJECT`；审查域=其他审查）——方向成立，但草案在目标场景有 2 阻断 + 3 高/中 + 2 低：

| ID | 摘要 | 处置 |
|---|---|---|
| B1 | **复位后迟到响应与 `MemMappedCore` 语义 / 保护面零 diff 不能同时成立**：Core 复位清 `act/route`、响应只按 route 选不按 id；无 ID 协议响应 id 恒 0 ⇒ 旧响应会被当新事务响应或永远排不掉 | **已修**：新增 **D7 显式裁决 = 系统级同步复位**（SoC 顶层 `rst_n` 与外部从端共享；复位时全部端点放弃在途事务、从端不得复位后补送旧响应）；显式说明与 ADR-096 D4 的关系（内核契约不变，独立 ch-cpu 仍按 D4 测陈旧 R；SoC 装配加更严前提）；选项表列 3 案与取舍；D1/D2/V2/V3/V4 删去「跨复位在途区分」承诺、统一为「空闲 stray 响应排空 + D7 系统复位契约」；D6 非承诺列 CPU-only 复位 |
| B2 | **AHB-Lite 无字节写选通**：适配器丢弃 `wstrb`（字段契约表登记）、仅全宽写 ⇒ RV32I SB/SH 整字覆盖、cache/RAM 分叉 | **已修**：D3 增加 9 协议能力矩阵（IDW/wstrb/首期能力）；AHB-Lite = 受限「仅全宽写」，`PutPartial`/非全 1 `wstrb` 在**协议薄 wrapper 的协议专属能力门**（不改 `include/interconnect/**`、不进共享 SoC core）拦截 ⇒ 按 ADR-094 §6.4 保持型 `SlaveErr`、排空 W、id 回显、零 AHB 总线事务；SB/SH 显式失败；选项表 3 案 + V5 每协议 SB/SH 判据 |
| 3 | **cache 错误路径未封闭旧有效行/混合行** | **已修**：D1 写命中遇非 Okay/corrupt ⇒ **失效命中行**；读 miss fill 整行临时缓冲、开始即标记 victim 无效、全 beat 成功才原子提交、任一拍错误中止后续 + 不提交 + victim 保持无效；V3 增两个判别用例（写错误后不得温命中旧值；旧 victim 部分 fill 失败不得新旧混合） |
| 4 | **参数/装配未闭合**：位段固定 `addr[..:2]` 仅适用 DW=32；per-protocol IDW（1/4）未钉；I 腿 bridge 端口/tie 未钉、`opcode_err` 汇总未定 | **已修**：D1 `static_assert(DW==32 && SW==4)` + `ch_cache_width_violation`；D3 per-protocol IDW（能力矩阵）+ `ChCpuCoreT<Rv32iIsa,AW,IDW,DW,SW>` 共享参数面 + 装配 `static_assert` + IDW=1 回绕用例；D2 端口方向、I 腿只读特化（`kWriteCapable=false` + tie 表）、`opcode_err` 汇总（core \| I-bridge \| D-bridge） |
| 5 | **验收面缺口**：单读写 smoke 未要求部分写；无 S=2（RAM+MMIO）用例 | **已修**：V5 每协议 SB/SH 判据（8 协议读回+邻字节保持；AHB 显式 SlaveErr + 零总线写）；D3 拓扑 + V4 增加 S=2（RAM+MMIO）full SoC 微程序用例 |
| 6（低） | `core:ch_cache` 复用现有 `core:*` 类别，不建 `proto/ch_cache`；反向零依赖扫描别误伤 SoC/示例；examples 目录形态 / C1b 处置入 V7 | **已修**：V1 反向扫描限定 `include/ch-cpu/**`；D6 协议列 `core:ch_cpu`/`core:ch_cache`；V7 补 examples 目录形态处置 |

## oracle 增量复审（只验闭合）

- **第 2 轮**（只验上一轮闭合 + 是否引入新 BLOCKER）：**判定: APPROVE**（审查域=其他审查）。
  - 上一轮 1–5 全闭；无剩余 BLOCKER。
  - 唯一低优先措辞建议（行 79「共享 SoC core … adapter 实例化」与 adapter 位于协议薄 wrapper 保持字面一致）——**已采纳修入**（rev.3+：「共享 SoC core（ch-cpu 核 + 同参 bridge/cache/MemMappedCore）… 协议薄 wrapper 内的 adapter 亦按同一组 AW/IDW/DW/SW 实例化」）。

## critic（arch 档 · 第 1 轮）

- **第 1 轮**：**APPROVE_WITH_CONDITIONS**（`mergeable: yes`、`scope_exceeded: false`；**0 BLOCKER**；profile: arch）。
  - 核对通过：D7 vs ADR-096 D4（SoC 装配更严前提，非修改内核契约；替代方案入选项表）、V8 跨族桥落实篇无越权、AHB 能力门落 wrapper 与 ADR-094 §6.4 一致、字段契约表 `core:*` 类别与协议隔离护栏无冲突、代码事实抽查（ports 方向、fields、window_desc、core 复位、ch-cpu IDW/RspFields、scripts）一致；无自相矛盾/伪决策。
  - **SHOULD_FIX（3 条，均已修入草案）**：
    1. **共享 SoC core 没有合法落点**（D1 双向禁 include + D6 允许清单交集为空）⇒ 已钉死落点 **`examples/ch-riscv-soc-common/`**（非产品线目录、登记 `.non-product-lines`、不建 `src/` 避开 C1b；两示例相对 include 或 CMake include 路径引入；跨示例相对 include 已有先例；不建 `include/` 新库目录避 `verify_example_only_headers`）；D3 新增「共享 SoC core 落点（钉死）」条 + V4 同步。
    2. **D3 能力矩阵 TL-UH（及 AXI4-Full）行与「首期全为单拍」列口径二义** ⇒ 已改写为「adapter 上限 = 多拍 Get/Put / 单拍 + INCR/FIXED burst；**首期 SoC 仅发单拍（`len=0`）**」。
    3. **D2 `norm` 对 `ExOkay` 的处置** ⇒ 已补一句边界说明：`ExOkay` 按非 Okay 处置（保守；当前 interconnect 无生产者/消费者；不得另写分支当 Okay）。
  - **NIT（2 条，均已修入）**：
    1. 缺口 ④ 中「D3 括号文字漏列」过程性备注已删，正文只留事实（单拍协议对 `len!=0` 有显式拒收）。
    2. 审稿指针文件本回合已落盘（本文件）。
  - 验证建议（交 planner/change）：ch-cache 双向零依赖护栏原型（`.d` 闭包 + `--self-test` 正反例：ch-cache include ch-cpu 红 / ch-cpu include ch-cache 红 / SoC 同时 include 两者绿）；`interconnect_field_contracts.py` 扫描面扩展 + `--self-test`；`interconnect_protocol_isolation.py` 的 `core:ch_cache` 类别补投毒用例；语义冒烟前置（mini + AXI4-Lite 从端 mock 验 id=0 / early-DW / 孤儿 DW，再上 cache fill 原子提交判据，手推期望禁抄仿真输出）。
  - 无 BLOCKER ⇒ 按评审规则不触发第 2 轮 critic 复审（本 ADR critic 轮次 1/2 已用）；SHOULD_FIX/NIT 已逐条修入草案。

## 收口

- 四要素：元数据 / 选项对比表（≥3 行）/ 独立「后果 / 代价」章 / Verification（前瞻可勾选 V1–V8）齐。
- 双审闭合：oracle 第 1 轮 REJECT → 修订 rev.3 → 增量复审 APPROVE；critic 第 1 轮 APPROVE_WITH_CONDITIONS（0 BLOCKER；3 SHOULD_FIX + 2 NIT 已修入草案）。
- `Status`: Draft → Proposed（2026-12-21 起草）→ **Accepted**（2026-12-21 用户签批）。
- 关联 change：`backlog: ch-cache-and-ch-riscv-soc-2026-12`（尚未立项；由 planner 依据本 ADR 立项；AC 映射 V1–V7 ↔ change AC 编号待立项后回填）。
- 与既有 ADR：不修改 ADR-092/093/094/095/096/097 正文；本 ADR 为 ADR-093 V8 跨族桥接延后的落实篇（仅 CPU-profile ↔ MemMapped 单拍桥，`InterconnectCrossFamilyGuard` 不变）。
- 保护面：`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`include/chlib/**`、`include/core/**`、`src/**`、既有 examples 零改动（本回合仅新增 ADR + 本报告）。
- 后续：用户签批后由 planner 立项（可拆 change：ch-cache 库 / bridge / mini-soc / full-soc / 多协议 wrapper）；实施前回填 AC 映射与关联 change 指针。


## 2026-12-28 治理对齐批复审（oracle 第 6 轮 + critic 第 1 轮）

- **批次**：`adr-092-102-governance-alignment-2026-12`（主审账本 = `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7–§8）。
- **oracle（arch 档 · 第 6 轮 · 用户 2026-12-28 明确批准）**：判定 **REJECT**（6 BLOCKER B1–B6 + 6 SHOULD_FIX + 文档卫生项）⇒ 已同批处置（账本 §6.2）。
- **critic（arch 档 · 第 1 轮）**：**APPROVE_WITH_CONDITIONS**（`mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER** · 2 SHOULD_FIX（均范围外，登记 backlog）+ 2 NIT）⇒ 判定与处置见账本 §8。
- **本 ADR 本批落笔**：G-3 / G-3b 导航与路径修正 + 8 条 checkbox 收口（**V4 撤回勾选**）+ AC 映射字段行重写。
