# ADR-101 审稿报告

- **对象**: `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md`（互联组件库的装配层 `include/interconnect/fabric/` + `ch-stream` 视图层定位；NoC 路由层另立 ADR-102）
- **轮次**: oracle **2 轮**（第 1 轮 + 增量复审）· critic **1 轮**（arch 档）
- **结论**: **双审闭合** ⇒ ADR Status = **Proposed**（待用户签批转 Accepted）· `mergeable: yes` · `scope_exceeded: false` · **无 BLOCKER**
- **日期**: 2026-12-25

---

## 1. 背景

用户 2026-12-25 诉求：把仓内互联能力整理成**边界清晰、可分层复用**的组件库族，并让 legacy AXI4/stream-bus 资产在有可验证替代品之后才退役（用户明示倾向：先建新装配层并实现和验证了能替代 legacy 后，再退役 legacy）。

用户 3 项裁决（ADR §6）：① 装配层落 `include/interconnect/fabric/`（ns `ch::interconnect::fabric`）；② 命名族维持 `include/ch-stream/`（`include/stream/` 与 `include/chlib/` 子目录两选项均未采纳）；③ 架构覆盖 per-profile 全家族（MemMapped + PacketChannel）、实施首批仅 MemMapped。

**意图检查点处置**：意图已定（要解决的问题 + 范围边界由用户 3 项裁决给齐）⇒ 未触发 `question`，未调 metis；直接送 oracle。

---

## 2. oracle（第 1 轮 + 增量复审）

### 2.1 第 1 轮：**REJECT**（4 BLOCKER）

- **B1｜D3 与已 Accepted 的 ADR-100 直接冲突**：ADR-101 允许 `fabric` 复用 `ch-stream`，但 ADR-100 表 2 明确禁止 `include/interconnect/**` include `ch-stream/**`（`docs/adr/ADR-100-ch-stream-component-library.md:155-164`）。
- **B2｜D4/V6 把「满足同一互连契约」误写成「与 legacy 全场景逐拍一致」**：legacy crossbar 用全局 `any_act` grant-hold（`include/axi4/axi_interconnect_4x4.h:332-337` · `include/axi4/axi4_lite_matrix.h:291-295`）⇒ 异 slave 也串行化；新 L1 是 per-slave 并发（ADR-092:129-136 要求）；端口面不同构（`prot` 丢弃 / `wid` 消失 / `len` 4→8 bit / W-before-AW）；ADR-087:248-253 已裁定多 master 只判契约不判 grant 序列；ADR-088:80-87 明确不用逐拍等价。
- **B3｜D4 错标 ADR-094 §7 G5 的适用范围**：G5 原子退役单元只有 4 个符号（`AxiLiteSlave` / `AxiToAxiLiteConverter` / `AxiLiteToAxiAdapter` / `AxiLiteMatrix2x2`，`docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md:304-316`）；`AxiInterconnect4x4` 与 `EngineMS` 属类 2/3 冻结、**不是** G5 矩阵行。
- **B4｜NoC 责任边界与协议中立接口未闭合**：依赖文字自相矛盾（`noc → fabric → proto` vs「noc 禁依赖 proto」）；`PacketChannelCore` 只有单通道 1 深 FIFO（`include/interconnect/core/packet_channel_core.h:26-38`）无 M×S 交换；「路径计算/自适应/VC 分配」不足以枚举能力面。

### 2.2 第 1 轮修订（已落地）

- **B1**：D3 改为 `fabric` **MUST NOT 依赖 `ch-stream`**（引 ADR-100 表 2）；`noc` 可依赖 `fabric` 的协议中立单跳接口 + `ch-stream`；选项表新增 ⑧ 明确否决「让 fabric 复用 ch-stream」。
- **B2**：D4 新增 §2.4.1 等价判据**分层**（单请求者逐拍+载荷精确；多 master 契约判据、不比较 grant 序列；写明 legacy 全局 `any_act` vs fabric per-slave 并发是刻意差异）+ §2.4.2 **差异表**（`prot` / `wid` / `len` / W-before-AW / 非法 size/burst / 仲裁并发）+ 手推期望 + 判别变异 + ADR-088 D5 观测矩阵格式；V6 同步重写。
- **B3**：D4 表改为「本 ADR 指定的继任者，**不是** ADR-094 §7 G5 的矩阵行」，逐行标注 ADR-094 归类；明写「不得把本 ADR 三类继任者验证通过写成 G5 四行全部就绪」；V7 同步。
- **B4**：D2 改为「**只定定位与依赖方向**；详细设计（拓扑/路由算法/VC/缓冲 credit/死锁/公平性/首期范围/单跳接口契约/PacketChannel M×S 交换 owner）**另立 ADR-102**，ADR-102 签批前 `noc/` 不得开工」；V8 改为定位级并明写「本 ADR 不声称该边界已闭合」；V9 门控加「ADR-102 签批后」。
- 中/低项：D5 领域 IP 改为「canonical profile 上的领域 IP」（`ch-cpu` 原生 PacketChannel + MemMapped 桥接面）；V10 注明 StreamLink 不属 fabric 全家族；V2 改「除本 dated addendum 指定句外，ADR-092 其余正文逐字未变」；§4 增回滚路径；V4 改为「本 ADR 只定 noc 不得直接 include proto，详细判据由 ADR-102 定（另建 noc 扫描 profile）」。

### 2.3 第 2 轮（增量复审）：**REJECT**（B1/B3/B4 闭合 · B2 残余）

- **B1｜闭合**：D3 已明确 `fabric` MUST NOT 依赖 `ch-stream`，引 ADR-100 表 2；选项⑧ 否决修订 ADR-100；V5 同步。
- **B3｜闭合**：G5 仅含 4 符号、`AxiInterconnect4x4`/`EngineMS` 属类 2/3 非 G5 行已写明；「不得把三类继任者验证通过写成 G5 四行全部就绪」在位。
- **B4｜闭合**：D2 只定定位与依赖方向，详细设计全部交 ADR-102，签批前禁止开工；V8 不声称闭合；V9 加 ADR-102 门控。
- **B2｜未闭合（多 master 部分已闭合，非等价行的通过判据未闭合）**：§2.4.1 仍无条件要求单请求者「逐拍 + 载荷精确」，而 §2.4.2 把 `prot`/`wid`/W-before-AW 列为「显式非等价」⇒ 若纳入激励逐拍判据应红、若排除则与「不得靠缩小激励掩掉」冲突；差异表未规定非等价行各自如何算「验证通过」；「仅登记差异」不得计为 V6 通过。

### 2.4 第 2 轮修订（已落地）

- §2.4.1 首条改为「**公共可等价子集**（单请求者 · 端口映射与观测面/拍点已定义 · **不含** §2.4.2 的非等价行）⇒ 逐拍 + 载荷精确」+ 明写「非等价行**不是不测** —— 而是『逐拍相同』这一关系对该差异**不适用**」。
- §2.4.2 差异表新增两列「**验证关系**」与「**移除前通过条件**」：`prot`/`wid`/W-before-AW ⇒ 事务级 scoreboard + 消费者迁移验证（或迁移 shim）；`len` 宽度 ⇒ 映射表 + 映射后逐拍；非法 size/burst ⇒ 事务级判据；仲裁并发 ⇒ 契约判据。
- 新增**总规则**：非等价行可以验证其声明的行为与迁移结果，但**不得**用逐拍差分判，也**不得**仅凭「登记差异」放行 legacy 移除（V6 通过 = 公共可等价子集逐拍绿 + 非等价行各自的事务级判据/迁移验证绿）。
- V6 同步逐字引用上述分类。

> oracle 预算（1 轮 + 1 次复审）已用尽 ⇒ B2 残余修订后由 critic 复核闭合。

---

## 3. critic（第 1 轮 · arch 档）

**结论：APPROVE_WITH_CONDITIONS** · `mergeable: yes` · `scope_exceeded: false` · **无 BLOCKER**。

### 3.1 BLOCKER

无。逐项核对：与既有 ADR 冲突闭合（ADR-100 表 2 / ADR-092 D1 dated addendum / ADR-094 §7 G5 范围 / ADR-087:248-253 / ADR-088:87）；未决写法正确（D2 未决清单 + V9 门控 + V8 不声称闭合）；备选/取舍/回滚齐备（§3 8 行选项表 + §2.5 命名权衡 + §4 回滚路径）。

### 3.2 SHOULD_FIX（4 条 · 已全部修）

1. **§2.3 D3 依赖栈图与正文矛盾**：图呈线性链 `chlib ↑ ch-stream ↑ fabric ↑ noc` ⇒ 推出 `fabric → ch-stream` 边，与 D3 正文冲突；且漏 `noc → ch-stream` 边。⇒ **已改**：重画为 DAG 依赖边清单（`ch-stream → chlib` · `fabric → interconnect/{core,proto,canonical} + chlib`（**fabric ↛ ch-stream**）· `noc → fabric 的协议中立单跳接口 + ch-stream`）。
2. **§1.2 现状表把不存在的库写成「实测现状」**：`include/ch-stream/` 当前不存在（`ls include/` 无该目录；`grep -rn ChStreamMux include/` 命中 0），`stream-component-library-2026-12` 仍是 backlog 未立项。⇒ **已改**：标注「ADR-100 已签批 · **未立项** ⇒ **设计态**（目录尚未落盘）」。
3. **§2.4.2「非法 size/burst」行内容空洞且循环**（两列均为 `—`）。⇒ **已改**：填已签批事实 —— legacy Lite `LiteAdapter` 硬编码 `size=3` 方言（ADR-094 D1 禁止照抄）；新 Lite `size != log2(DW/8) ⇒ SlaveErr`；新 Full 运行期 `WRAP(2)`/非法 burst ⇒ `SlaveErr`（ADR-094 D2）。
4. **V5 允许集与 D3 漂移**：V5 写 `fabric ⇒ 依赖 interconnect/{core,proto} + chlib`，漏 `canonical`。⇒ **已改**：补 `interconnect/{core,proto,canonical}`。

### 3.3 NITS（2 条 · 已全部修）

1. §2.5 表 `chlib` 行「`ch-*` 前缀」列写「（既有）」易误读 ⇒ **已改**「—（不属 `ch-` 前缀判据）」。
2. D4 表未点明「本 ADR 只指定继任者，淘汰与否的最终决策仍按 ADR-094 D1:45 另立」⇒ **已改**：补该句。

### 3.4 验证建议（交 change / verifier）

- V3 机判预演：`grep -rn "__io(" include/interconnect/core/`（当前 0）+ `grep -rn "public ch::Component" include/interconnect/core/`（应 0）。
- V2 逐字校验：addendum 落地后 `git diff docs/adr/ADR-092-*.md` 逐句核对「除指定句外逐字未变」。
- V6 判别变异可执行性：把 fabric 仲裁变异成全局 `any_act` grant-hold 形态 ⇒ 「异 slave 可并发」契约用例必红；删 live-lock ⇒ stall 判据必红（先确认变异后仍能编译且重建二进制）。
- D5 机器判据实测：`ls -d include/ch-*/` 提取顶层目录集，核对 == `{ch-cache, ch-cpu, ch-dev}`（`ch-stream` 建成后 +1）；`interconnect/fabric` 与 `noc` 建成后**不**出现在该集合。

---

## 4. 收口

- ADR-101 Status：`Draft` → **`Proposed`**（双审闭合后）→ **`Accepted`**（**2026-12-26 用户签批** · 无新增 finding）。
- 关联 change：`openspec/changes/stream-component-library-2026-12/`（已批准 · P1）· `openspec/changes/axi4-legacy-retirement-2026-12/`（已批准 · P1）· fabric 装配层 change = `backlog: fabric-assembly-layer`（待立项）· noc 路由层 change = 待 ADR-102 签批后立项。
- AC 映射：V1–V10 → 暂缺（关联 change 未全部立项 ⇒ 立项后回填）。
- 审稿指针：本文件。


## 2026-12-28 治理对齐批复审（oracle 第 6 轮 + critic 第 1 轮）

- **批次**：`adr-092-102-governance-alignment-2026-12`（主审账本 = `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7–§8）。
- **oracle（arch 档 · 第 6 轮 · 用户 2026-12-28 明确批准）**：判定 **REJECT**（6 BLOCKER B1–B6 + 6 SHOULD_FIX + 文档卫生项）⇒ 已同批处置（账本 §6.2）。
- **critic（arch 档 · 第 1 轮）**：**APPROVE_WITH_CONDITIONS**（`mergeable: yes` · `scope_exceeded: true` · **0 BLOCKER** · 2 SHOULD_FIX（均范围外，登记 backlog）+ 2 NIT）⇒ 判定与处置见账本 §8。
- **本 ADR 本批落笔**：10 条 checkbox 收口（V9 保持未勾）+ AC 映射字段行。

---

## 2026-12-28 治理后续批复审（oracle 第 1 轮 + critic 第 1 轮 · 本批）

- **批次**：`governance_tasks` 落地批（同日 follow-up；台账 = `.rddf/reviews/adr-092-102-governance-followup-2026-12-28.md`）· 上承主审账本 `adr-092-102-governance-review-2026-12-28.md` §8.2。
- **oracle（arch 档 · 本批第 1 轮）**：判定 **APPROVE**（objective 逐环事实核实为真 · 2026-12-26 订正映射一致 · V9 打勾合法（判的是门控落载体，不要求未来 legacy 移除已完成））。
- **critic（arch, plan, build 档 · 本批第 1 轮）**：**APPROVE**（`mergeable: yes` · `scope_exceeded: false` · 0 BLOCKER · 0 SHOULD_FIX · 1 NIT（`verify_downstream_consumer.sh:236` 报错路径指向已删 `$WORK` —— 记录，不阻断））。
- **本 ADR 本批落笔**：V9 `- [ ]` → `- [x]`（门控载体 = `.rddf/roadmap/objectives/objective-interconnect-sequence-gate.md`：门控链 + 逐环状态 + Go/No-Go + 订正映射锚定；判据正文的 2026-12-26 订正映射保留、判据本体零改动）。

---

## 2026-12-29 §7 dated addendum 审稿记录（Accepted · 2026-12-29 用户签批）

- **批次**：`fabric-window-target-2026-12`（Q5 · 片 2 前置）· 主审记录 = `.rddf/reviews/ADR-103-window-routing-target-and-kerr.md`。
- **oracle 第 1 轮**：`REJECT`（R1–R7，含 §7 的 D4 第 4 行须真落 §2.4 表体 / 类 3 门径 / 片 2 端口差异）⇒ 已逐条修订（§2.4 表新增第 4 行 + §7 改写）。
- **oracle 第 2 轮**：`REJECT`（F1–F4；F1 §2.4 越界改既有句且回滚不完整 · F2 V13 端口类型/方向/期望载体错误）⇒ 已逐条修订（恢复既有句 + 新增 Draft 注记块；V13 按侧重写）。
- **oracle 第 3 轮**（用户批准）：`REJECT`（N2/N3/N4/N5；回滚须点名元数据 5 行还原 · V13 判据扩全表与 module 名集核对 · `examples/*/AGENTS.md` 一处为历史叙事保留）⇒ 已逐条修订。
- **critic（arch 档）**：待执行。**用户签批**：待签批（未签批则 §2.4 第 4 行不生效）。
- **oracle 第 4 轮**（用户批准）：`REJECT`（唯一阻断在 ADR-094 §8.4 回滚坐标；ADR-101 侧回滚闭包与 V13 判据已闭合）⇒ ADR-094 已修；ADR-101 文件尾空行已清。
- **oracle 第 5 轮**（用户批准 · 极窄复核）：`APPROVE`（ADR-094 §8.4 回滚坐标闭合，ADR-101 侧无遗留）；待 critic（arch 档）+ 用户签批。
- **critic 第 1 轮（arch 档 · 2026-12-29）**：`APPROVE_WITH_CONDITIONS` · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**（§2.4 既有 3 行与原句未动；§7 只登记不越界）⇒ §7 待用户签批。
- **用户签批（2026-12-29）**：§7 转 **Accepted 并生效**（§2.4 表第 4 行自签批日生效；仍仅登记继任者、不授权物理移除）。
