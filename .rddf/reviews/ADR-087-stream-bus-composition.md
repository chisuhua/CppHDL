# ADR-087 审稿记录（oracle 1 轮 + critic 2 轮）

- **对象**: `docs/adr/ADR-087-stream-bus-composition.md`（Status 从 Draft 起）
- **证据载体**: `docs/architecture/2026-12-07-stream-bus-compiler-spike-evidence.md`
- **预算**: oracle 1 轮 + critic 1 轮 + BLOCKER 复审 1 轮（本篇用满 critic 2 轮后停止）

---

## oracle 第 1 轮（2026-12-07）— 判定 APPROVE 附阻断性条件 ①–③

oracle 的事实我逐条复核通过：
- `stream_mux` payload 是组合 `mux(payloads, select)`（`stream.h:879`）✔
- `err_w_remaining`/`err_w_id` 在 `axi_interconnect_4x4.h:219-222` ✔
- `verify_axi_window_overlap_guard.sh` G5 是 `include/axi4/**` 发现式扫描 ✔
- `stream_fifo` 只存原始位、`q_async` 是 `ch_uint<W>`、bundle 只有节点重绑定 `operator=` ✔

| finding | 处置 |
|---|---|
| ① D3 与 D4 第一行互斥（数量无法随模板参数变） | **处置后又被 critic 第 4 条推翻**：补 Spike D 证明数量**能**随 N 变 ⇒ D3.1 改写 |
| ② D4 漏 5 条时序契约 | 已补 6 行（`active`/`route` 释放 · 在途门控落点 · 仲裁轮转 · 响应载荷门控 · 未映射写 W 全收 + ID 回显 · 复位窗口）|
| ③ 证据缺口（fifo / select 在 stall 变化 / >64 位） | (a) fifo 移出一期 + §6⑦；(b) Spike C 实测 + V10；(c) §6③ 升立项前置门 |
| ④ 抽象方向应由 Full 定义 | 新增 D1.1 + 翻转 §4 顺序风险 + V1a 要求每 master 连续 ≥2 笔 |
| ⑤ D5/V1 等价判据过强 | 拆 V1a/V1b + D5 写明不判 grant 序列 |
| ⑥ 护栏不止一个 | D3 义务 1 扩为 4 护栏 + 窗口守卫登记 |
| ⑦ 事实订正 | 21 处实例 + 两个 7 项 initializer list；"10/10" 逐条列出 |
| 附 C 否决理由过时 | 换为"运行期方向 vs 建图期静态端口方向"，同族于 ADR-042 静默失效第 3 条 |
| 附 D 否决补硬证据 | `stream_fifo` 无法回写 bundle payload |

---

## critic 第 1 轮（2026-12-07）— 判定 **REJECT · 4 BLOCKER**

> critic 本会话 `shell` 被拒，全部核对改用 `read`/`grep`。以下 file:line 均已复核。

### BLOCKER（4 条）与处置

**B1 — D2 与 D4/V12 对 route-lock 给出不同更新条件（文档自相矛盾）**
- 事实：`w_demux` select = `wr_route[i]`（`axi_lite_crossbar.h:584-586`，AW 握手锁存）；`b_mux` select = `wr_route`
  （`:643-650`）；AW 平面用活 grant（`:524-543`）+ 指针在 `aw_fire`（`:805-806`）；`axi_interconnect_4x4.h:992-1003`
  的 `rd_active` 在 `r_hs & rlast` 清。⇒ 参考实现**从不**用"每 beat 都 fire 就更新 select"。
- 处置：D2 已改为**按平面分述表**（AW/AR = 活 grant + 指针 `fire`；W = AW 锁存到 B；B/R = 锁存到 B / 末拍 R）。
  删掉"统一 sel_lat"表述。Spike C 只保留"组合 select 在 stall 中会变值 ⇒ 必须寄存器化"这一半（不再声称 sel_lat 是通用机制）。
- **闭合证据**：ADR §2.2 的"平面分述表" + V12（Full 末拍释放）+ V13（写侧轮转 = B 握手）。

**B2 — ADR-082 V1③「新增第 4 个互连即 MUST 触发修订」未处置（与已签批 ADR 冲突）**
- 事实：`ADR-082:224-227` 明文当前 3 个互连、新增第 4 个 MUST 触发修订；ADR-087 自认窗口守卫会发现新引擎。
- 处置：新增 **D7 第 1 条** —— 新引擎 MUST 在 ADR-082 留修订记录（确认第 4 个 + 说明"不采纳窄总线"结论是否受影响）。
- **闭合证据**：ADR §2.7 D7 第 1 条。

**B3 — 主 spec `:305`「端口名 == 标识符」与端口结构体冲突、未登记规范面 delta**
- 事实：`spec.md:305` MUST 标识符==名字串；`:12-16` 适用对象列 3 个组件；端口结构体按构造不满足（Spike B2）。
- 处置：新增 **D7 第 2 条** —— 新引擎进适用对象段；该 Requirement 二选一处置（改写为"前缀+成员名" / 显式裁定不适用并写明管辖口径）；
  delta MUST 进立项 change 的 `specs/`。
- **闭合证据**：ADR §2.7 D7 第 2 条。

**B4 — D3.1「数量无法随模板变」未验证且实为错（未决写成已决）**
- 处置：补 **Spike D**（4 变体）：`std::array<OnePort<N>>` 能编译但名字 = `unnamed_input`；`vector<unique_ptr<port>>`
  + 循环命名 ⇒ `VecDut<3>` 得 `top_m0/m1/m2`、`ParDut<3>` 可循环驱动且生成正确 Verilog。⇒ **数量与名字都能随 N 变**。
  D3.1 已改写（数量可参数化；选具名结构体是为访问语法可读）。
- **闭合证据**：证据文档 Spike D 段 + ADR §2.3.1 + 残留⑨（完整 AXI face 未验）。

### SHOULD_FIX（记入本文件，直接放行）

- **SF1 D5 落点映射不全** → 处置：D5 补"互连 8 条不变量 → 落点"逐条 8 行表（含第 1 条 W/B/R 锁存路由的落点、第 4 条非默认映射测 DECERR、第 8 条窗口守卫）。
- **SF2 写侧轮转 = B 握手 / 复位窗口无 V 判据** → 处置：补 V13（写侧轮转）、V17（Full 复位窗口）；AW→W 相位分离补 V14。
- **SF3 D1.1 vs D5 失败模式未裁** → 处置：D5 写明"抽象优先；V1a 红时先判差异是否属旧实现非契约细节，属则按分层降级为契约判据"。
- **SF4 P1 不变式载体未点名** → 处置：登记为残留⑩（`PORT-NAMING-GUIDE.md` / `include/core/AGENTS.md` / `verify_port_naming.sh` 三处同源）。
- **SF5 引擎边界形态未裁** → 处置：D5 显式裁定"引擎 MUST NOT 产生 module 边界"（否则 D3.1 代价陈述不成立）。
- **SF6 Full 无 golden** → 处置：D5 增"Full 实例 MUST 以 `AxiInterconnect4x4` 为只读 golden"，补 V16。
- **SF7 §7 过程日志外移** → 处置：§7 压为摘要 + 指针（本文即指针落点）。

### NITS（记录，不阻塞）

- N1 spike 源未入库、复现命令当前不可执行 → 证据文档已如实登记；建议立项首批任务纳入 `docs/architecture/spikes/`。
- N2 D4 两处行号引用漂移（`:706-740` 实为响应载荷门控；`:604-644` 的未映射写实体在 `:1012-1062`）→ 已按 critic 提示修正引用指向；spec 的"引用落在符号上"纪律建议后续统一。

---

## critic 第 2 轮（复审，2026-12-07）— 判定 **REJECT**（B1–B4 闭合；新 diff 引入 B5–B7）

> 复审只验 B1–B4 闭合 + 新 diff 的新 BLOCKER。全部只读核对，未实跑构建。

### 旧 4 BLOCKER 判定

| 编号 | 判定 | 依据 |
|---|---|---|
| B1 | ✅ **闭合** | 平面分述表与参考实现逐条一致（`axi_lite_crossbar.h:584-586/643-657/524-543/805-806`、`axi_interconnect_4x4.h:975-982/992-1003`）；不再声称"统一 sel_lat" |
| B2 | ✅ **闭合** | D7 第 1 条对 ADR-082 V1③ 引用逐字准确、义务可执行 |
| B3 | ✅ **闭合**（但通道不可行 → B6） | D7.2 覆盖 `:12-16` 与 `:305`，给出二选一 + delta 归属 |
| B4 | ✅ **闭合**（决策段） | Spike D 4 变体实测足够支撑 D3.1 改写；完整 face 未验登记为残留⑨ |

### 新 3 BLOCKER 与处置

**B5（新）— 写/读侧仲裁指针推进条件文档内自相矛盾，且与主 spec 冲突**
- 事实：`spec.md:147-151` 明文"轮转指针 MUST 在**事务真正完成**时轮转（写=`bvalid&&bready`、读=`rvalid&&rready`）"；
  Lite 在 `aw_fire`/`ar_fire` 推进（`axi_lite_crossbar.h:805-806,823-824`）**偏差**；Full 在 `wr_done`/`rd_done`
  推进（`axi_interconnect_4x4.h:968-972,1005-1010`）**合规**。ADR 原 D2 采信了 Lite 的偏差。
- 处置：D2 表 AW/AR 行改为"指针在**事务完成**时轮转"；补残留⑪（Lite 偏差另立 change 修，不固化进新引擎）；
  V13 改写为按 spec（完成时轮转，禁 `aw_fire`/`wlast`/`awready`）。
- **闭合证据**：ADR §2.2 表 + §2.2 尾段 + 残留⑪ + V13。

**B6（新）— D7.2 把 `## Purpose` 内的适用对象段写成经 change delta 落地（不可行通道）**
- 事实：`docs/developer_guide/openspec-specs-guide.md:157-163` 明文"change 流程改不了已存在 capability 的 Purpose"；
  `verify_openspec_delta.sh:112` 判定"`## Purpose` 不会被合并 ⇒ 不算违规" ⇒ 无护栏抓落空。
- 处置：D7.2 拆两条 —— `## Purpose` 段走**归档后手工写**（`skip_specs: true`）；`spec.md:305`（在 `## Requirements` 内、
  scoped 到 `AxiLiteCrossbar`）走 MODIFIED delta，推荐 (b) 不适用裁定（低副作用）；(a) 分支副作用已登记（放松既有 3 组件）。
- **闭合证据**：ADR §2.7 第 2 条两条分述。

**B7（新）— D2 的 AW/AR「活 grant」与 V10 冲突，安全论证不成立**
- 事实：`round_robin_selector` 的 `grant` 是 `request` 的纯组合函数（`selector_arbiter.h:184-239`，只有 `ptr_reg->next`
  `:172` 是寄存器）⇒ 另一 master 在 `valid && !ready` 窗口加入会切换 grant ⇒ 从口 payload 变（违反 V10）。
- 处置：D2 命令平面改为**仲裁结果锁存进寄存器**再驱动 select；删掉"或当拍活 grant"括注，删掉"随地址稳定"的错误论证；
  补 V18（命令平面 grant 锁存 + "m1 在 m0 stall 时加入"激励的变异）。
- **闭合证据**：ADR §2.2 表 AW/AR 行 + §2.2 尾段 + V18。

### SHOULD_FIX 处置（第 2 轮新增）

- 选项 E 与 D3.1 互斥 → 选项 E 改为"仅当具名结构体不可解时启用"，不再标"数量随 N 变 = 必需"。
- §4 负面"端口面数量仍硬编码"（已被 Spike D 证伪）→ 改为"访问语法选择"。
- 引擎结构体 vs 函数模板未裁 → D5 明确引擎 MUST 是**类模板**（窗口 `static_assert` 需类作用域）。
- "与既有 crossbar 同型"措辞不准 → 已订正（引擎是 helper，不是带 `__io` 的 Component）。
- D7.1 未对 ADR-082 V1③ 实质不变量表态 → 已在 D7.1 补"确认第 4 个 + 说明结论是否受影响"。
- 行号漂移（`:706-740`/`:604-644`）→ 已把 `active` 释放证据改引 `:992-1003`；未映射写证据改引 `:219-222`。

---

## critic 第 3 轮（2026-12-07）— 判定 **REJECT**（B5–B7 闭合；新引入 B8–B11）

### 旧 3 BLOCKER 判定
- **B5 闭合**（D2 表 AW/AR「事务完成时轮转」+ 残留⑪ + V13 与 `spec.md:147-151` 逐字一致）
- **B6 闭合**（Purpose 通道 vs `## Requirements` 通道分述，各自可行）
- **B7 闭合**（`grant` 纯组合事实 + "活 grant 不可接受"，`sel_lat`/`fire` 旧表述已 grep 无命中）

### 新 4 BLOCKER 与处置

**B8 — 命令平面"不用组合活 grant"与主 spec `:93-95`「握手决策 MUST 用当拍 grant」冲突**
- 处置：D7 新增**握手决策 Requirement 的 MODIFIED delta 义务**，显式登记 live-until-locked 的必要偏离。
- 闭合证据：ADR D7 第 2 条第 1 项。

**B9 — "每个 select MUST 是寄存器" 与 "当拍地址解码" 自相矛盾，且 +1 拍破坏 V1a/V16**
- 处置：改 **live-until-locked**（空闲 `live_grant` 保 0 拍 / `valid&&!ready` `grant_lat` 保 stall 稳定 / 首次决策用当拍 grant 满足 `:95`）；
  删 blanket 规则、收窄为 W/B/R 平面。V18 改为验证 live-until-locked（含 0 拍等价）。
- 闭合证据：ADR D2 平面分述表 + §2.2 尾段 + V18。

**B10 — V10 变异基线用已删 `sel_lat` + 被 V13 禁止的 `fire`**
- 处置：V10 改按平面分变异（W/B/R = 锁存路由换活选择；AW/AR = 去 live-until-locked），补 `last_grant=0` 复位争用前置。
- 闭合证据：ADR V10。

**B11 — D7.2 的 `skip_specs:true` 与 MODIFIED delta 同 change 互斥**
- 处置：拆**两个 change**（change A = 立项 + `:83-100`/`:305` delta；change B = Purpose 专用 `skip_specs:true`）；
  登记"无护栏抓落空 ⇒ 立项后 MUST 核 change A 不带 skip_specs"；引用先例 proposal.md:29 / :177。
- 闭合证据：ADR D7 第 2 条末段。

### NITS（本轮 critic 提出，记为改进）
- V18 判别力需 `last_grant=0` 复位争用前置 → 已写入 V18。
- V13 单请求者下不可观测 → 已写入 V13 激励前提。
- V13 读侧 `&&rlast` 是对 `spec.md:149` 字面的收紧解释 → 已写入 V13 口径说明 + §7。

---

## critic 第 4 轮（2026-12-07）— 判定 **REJECT**（B8–B11 闭合；新引入 B12）

### 旧 4 BLOCKER 判定
- **B8 闭合**（D7 登记 `:83-100` MODIFIED delta + 偏离文本）
- **B9 闭合**（live-until-locked 三点 trilemma；blanket 规则已删；V18 含 0 拍等价；critic 独立验算 0 拍等价 vs V1a/V16 通过）
- **B10 闭合**（V10 按平面分变异 + `last_grant=0` 前置；critic 独立验算该激励确实切换 grant）
- **B11 闭合**（拆 change A/B；两个先例逐行核过；R1–R4 确实不检查 skip_specs 共存）

### 新 1 BLOCKER 与处置

**B12 — live-until-locked 的 `locked`/`grant_lat` 在 `valid` 抬起那拍写入，与 `spec.md:355`「状态只在握手当拍更新」冲突**
- 事实：`spec.md:350-362` 是**另一条 Requirement**（标题 = 仲裁每方向独立轮转），`:355`「状态（在途标志/路由/响应）MUST 只在握手当拍更新」；
  两个 golden 均合规（Lite `:789-824`、4×4 `:955-1010` 全落在握手当拍），只有 live-until-locked 破它；
  MODIFIED delta 按标题合并（`verify_openspec_delta.sh:136-161` R3）⇒ 不能并入 `:83-100`。
- 处置：D7 扩为**四条义务**，新增 `:350-362` 的 MODIFIED delta（显式登记偏离 + 机制必需性）；change A 现承载 3 条 MODIFIED；
  残留⑬登记该偏离为设计接受。
- **闭合证据**：ADR §2.7 D7 第 2 条第 2 项 + change A 描述（3 条 MODIFIED）+ 残留⑬。

### NITS（本轮提出，已处置）
- 同一 slave 串行（`:364-369`）D4 缺行 → 已补（新引擎 `round_robin_selector` 无 active 入参需显式门控）。

### architect 主动性补充（避免逐轮挤牙膏）
把主 spec 全部 20 条 Requirement 逐条对过 D2/D4/D5/D7/V ⇒ 除 `:350-362` 外均已覆盖 ⇒ 判定 delta 义务穷尽
（`:83-100` / `:350-362` / `:305` 三条 MODIFIED + `## Purpose` 手工写）。

---

## critic 第 5 轮（复审，2026-12-07）— 判定 **APPROVE · mergeable: yes**

**B12 判定：闭合**。逐项核过：
1. 标题逐字一致（ADR `:259` 的标题 == `spec.md:350`）；
2. 行号区间正确（`:350-362` 是该 Requirement 完整跨度，下一条起于 `:364`）；
3. 冲突点逐字引用（`:355`），`locked`/`grant_lat` 均属登记面；
4. 单独登记必要性成立（`verify_openspec_delta.sh:155` R3 是 `grep -qxF` 逐字标题匹配 ⇒ 不能并入 `:83-100`）；
5. change A 的 3 条 MODIFIED 落在三个不同 Requirement（`:83`/`:350`/`:298`）⇒ 不重不漏；
6. 残留⑬与 D7 自洽（设计接受 vs 规范面登记 = 同一事实两面，同 §6⑪ 型）。

**critic 已排除的替代方案**（本轮专门核过、均不成立）：
- `grant_lat` 打破 `:330-349` 路由握手锁存 ⇒ 不成立（`grant_lat` 是仲裁结果，目标 slave 仍由 `wr_route`/`rd_route` 握手当拍锁存 ⇒ `:332` 未破）。
- 残留⑬与 D7 矛盾 ⇒ 不成立（同一事实两面）。
- change A 3 条 MODIFIED 有重/漏 ⇒ 不成立。

**critic 第 5 轮 NITS → 已处置**：
- N1 4×4 全局 grant-hold 过阻塞（`axi_interconnect_4x4.h:333-337` 违反 `spec.md:369`「不同 slave 并发 MUST NOT 阻塞」）⇒ 登记为 **残留⑭ / BACKLOG**（另立 change 修，不返工）；verifier 补一条反向判据（两 master 各指不同 slave ⇒ 均应在有限拍被接受）。
- N2 `:83-100` / `:305` 未逐字引标题 ⇒ 已补真标题（`AXI 互连层 MUST 锁存路由目标` / `AXI4-Lite 互联的端口面 MUST 是 19 根 Lite 通道`）。

**收口判定**：ADR-087 从 Draft → **Accepted**。全部 12 条 BLOCKER 闭合，第 5 轮无新 BLOCKER。
**证据边界（critic 自述）**：只读核对，未实跑构建/测试；未逐条独立复核全部 20 条 Requirement（抽验了高风险条目）。残留⑫/⑭ 交下游。

---

## rev.2（2026-12-08）—— D8：读侧轮转的**规范载体**裁定

> **触发**：metis gap 分析（planner 轮）发现 **V13 的读侧口径无规范承载** ⇒ 交 architect 裁定。
> **母评审记录**：本文件的 rev.1 部分（oracle 1 轮 + critic 5 轮 · B1–B12 全闭）**不动**；
> rev.2 是**新增决策面 D8** 的独立审稿链。

### rev.2 事实底座（architect 复核，可复算）

| # | 事实 | 证据 |
|---|---|---|
| ① | V13 的读侧条件落在 Requirement `:136`（真标题 `AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器`）第 4 点 `:147-151`，**不在** D7 登记的三条（`:83-100` / `:350-362` / `:305`）内 | `openspec/specs/axi-interconnect-routing/spec.md:136`、`:147-151` |
| ② | 该 Requirement 经 `## Purpose:12-16` **同时管辖 Full**（`AxiInterconnect4x4`）⇒ 对多拍读，字面 `rvalid && rready` 是**电平** ⇒ 每个响应握手拍都成立 ⇒ 指针**反复推进**（违反 `:153` 的推进语义）⇒ ⚠️ "中途换路由"**不是**必然后果（`:99-100` 锁存路由） | `spec.md:12-16`、`:136`、`:148-150`、`:153`、`:99-100` |
| ③ | 既有 4×4 **早已按末拍实现**（`rd_done = (r_hs_m0 & m0_rlast) \| …`）⇒ 既有实现对、条款错；该分叉**此前未登记** | `include/axi4/axi_interconnect_4x4.h:1005-1006` |
| ④ | Lite matrix 2×2 读侧按 `rd_active & r_hs` 推进 ⇒ 单拍 ⇒ 与字面一致（无分叉） | `include/axi4/axi4_lite_matrix.h:530-532` |
| ⑤ | Lite crossbar 读侧在 `ar_fire` 推进 ⇒ 偏离"事务完成" ⇒ 残留⑪ 已登记；D8 **不豁免** | `include/axi4/axi_lite_crossbar.h:823-824` |

### rev.2 裁定（ADR-087 §2.8）

- **采用**：**第 4 条 MODIFIED delta**（改 `:136` 第 4 点读侧半句为协议无关的「事务完成拍」措辞）。
- **否决 (ii) 契约解释**：字面与 `:147`/`:153`/`:492-493` **自相矛盾** ⇒ "解释"只能靠读者自觉替换字面 ⇒ 下一个实现者照字面写即**指针反复推进**（公平性 / `:153` 推进语义违反）；
  且既有 4×4 会一直是"已知但保留的偏离"（字面分叉，非未登记分叉 —— 已在 rev.2 §2.8.1 事实④登记） ⇒ 违反本仓「契约缺陷 MUST 显式登记」纪律。
- **否决 (iii) ADDED 新 Requirement**：ADDED **只增不替** ⇒ 字面仍错 ⇒ 缺陷未消，且与 `:136` 并存冲突。
- **对既有 3 组件零行为影响**（逐条：4×4 本就合规 · matrix 单拍一致 · crossbar 偏差不由本 delta 处理）。
- **连带**：D7 的 MODIFIED 3 → **4** 条；V13 读侧口径由"收紧解释"订正为"修订后 spec 一致"；**移出残留⑮**（改为「历史事实（非残留）」注记）+ **新增残留⑯**（写侧归属措辞的范畴错误，另立 change）。

### rev.2 交办（builder）

逐字 delta 文本 + 8 项连带同步清单落 **`docs/architecture/2026-12-08-adr-087-rev2-d8-delta-handoff.md`**
（change A 的 delta/proposal/tasks/design 与 improvement/handoff 均属 builder 写集 ⇒ architect 不代写）。

### rev.2 审稿链

- **oracle 第 1 轮**：待补。
- **critic 第 1 轮**：待补。

### rev.2 · oracle 第 1 轮（2026-12-08）—— 判定 **REJECT**（4 BLOCKER + 6 HIGH + 6 MEDIUM）

> oracle 的事实我逐条复核通过：`:99-100`（W/B/R 用锁存路由）· `:147`/`:153`（同 Requirement 内自相矛盾）·
> `:492-493`（**同 spec 已有的**读方向完成握手 = `r_valid & r_ready & r_last`）· `4x4:1005-1006`（末拍实现）·
> `:353`（兄弟条款只说"只在握手后"）· `:139-141`（仲裁器选的是 **master**，非 slave）。

#### BLOCKER（4）

| # | finding | 处置 |
|---|---|---|
| **B1** | **文首 Status 双值 + §7/§2.7 仍写「3 条 MODIFIED」⇒ D8 可能静默不落地**（按 §7 立项的人只做 3 条 ⇒ 主 spec `:149` 仍错 ⇒ V13 回到"无规范承载"的空白）| ✅ 已改：文首拆 `Accepted（rev.1）` / `Draft（rev.2 · 送审中）`；§2.7「三条分通道」→「五条义务 + 4 条 MODIFIED」；§7「3 条」→「rev.1 的 3 条 + rev.2 增至 4 条」；文首「关联 change」与 `.openspec.yaml` 注释同步为 4 条 |
| **B2** | **把「中途换路由」当必然后果，论证不成立** —— `:99-100` 要求 W/B/R 用锁存路由 ⇒ 指针中途转**不会**把后续 beat 送到别的 master ⇒ 批评者可用一句话推翻整个 D8；且会诱导 V13 去测"中途路由" ⇒ **变异恒绿** | ✅ 已改：§2.8.1 结论**重排为三层**（① 与 `:147`/`:153` 自相矛盾 → ② 与 `:492-493` 既有定义冲突 → ③ 行为后果 = **指针反复推进 / 公平性违反**）；「中途换路由」**降级为条件性后果**（仅当实现同时违反 `:99-100` 时出现）；§2.8.2 (ii) 的否决理由同步改写；handoff §2 同步 |
| **B3** | **实际 delta 越出 §2.8.3 授权**：handoff 加了 `**MODIFIED**` 过程注释、一条与 `:99-100` 冲突的 **错误 normative 因果句**、一个**端口不可观测**的 Scenario ⇒ 三者都会**逐字进入主 spec** | ✅ 已改：handoff §3 删 `**MODIFIED**` 注释、删错误因果句、第 3 个 Scenario **重写**为「完成后的下一笔授权顺序」；§2.8.3 **新增授权边界**（MODIFIED 块 MUST 只含规范条款与 Scenario）|
| **B4** | **V13 无读侧变异 + 模数盲区** ⇒ 现行判据对 D8 的目标行为**无判别力**（指针不是端口 ⇒ 只能靠"下一笔授权顺序"观测；且 beat 数 ≡ 1 (mod M) 时两种实现指针终态相同 ⇒ 恒绿）| ✅ 已改：V13 新增读侧变异 + **判别力激励表**（`M=4` · `len=1`（2 beat）· 复位后 `start=0` · m1/m2/m3 同时请求 ⇒ 合规下一授权 = **m1** / 每拍推进 ⇒ **m2** ⇒ 必红）；写明「MUST NOT 选 beat 数 ≡ 1 (mod M)」「MUST 观测完成后的下一笔授权，**不**观测中途路由」；写侧补「B 晚于末拍 `wlast`」前提 |

#### HIGH（6）

| # | finding | 处置 |
|---|---|---|
| **H1** | 「载体唯一」不准确 —— `:353` 的「只在握手后推进」不覆盖"每 beat 握手都推进" ⇒ 只改 `:136` 仍留一条可字面满足而行为错的条款 | ✅ 已改：§2.8.2 改为「唯一**逐字承载读侧完成判据**的 Requirement」；**§2.8.3 新增兄弟条款同批收紧义务**（`:350-362` 的 bullet 收紧措辞，逐字文本见 handoff §4b）|
| **H2** | 「当前 grant 指向的那个 slave」是**范畴错误** —— 仲裁器选的是 **master** | ✅ 已改：§2.8.3 新写措辞改为「**当前获授权 master** 的…（其**锁存路由目标** slave 的…）」；handoff §3 同步 |
| **H3** | `MUST NOT` 写 `rlast` 过严 ⇒ 「事务完成拍」不可判（Lite 无末拍；未来无界流协议更不可判） | ✅ 已改：§2.8.3 加 **协议 mapping**（AXI4 Full = 末拍 / AXI4-Lite = 唯一响应拍 / 其它协议 MUST 提供等价结束判据否则本 Requirement 不适用）；禁令改为「MUST NOT 只写 `rlast` 而漏 Lite 的对应判据」 |
| **H4** | `AxiLiteCrossbar` 仍是已知 MUST 违规实现，但"另立 change"**无闭环载体**（无 slug/trigger/owner ⇒ 纸面承诺）| ✅ 已改：残留⑪ **新增闭环条件** —— (a) `.rddf/checks/` 建 backlog 登记（component / requirement / 当前行为 / 为何本 change 不修 / 建议修法 / **trigger** / owner）或 (b) follow-up change；**MUST NOT** 再用「契约解释」含糊带过；handoff §5 第 9 项落成交办 |
| **H5** | §6⑮ 放进「已知残留」是**分区错误**（⑮ 不是债，是条款缺陷的历史事实）⇒ 可能掩盖 ⑭ | ✅ 已改：⑮ **移出残留区**（事实已在 §2.8.1 事实④登记）+ 加边界声明「本条只覆盖读侧轮转 ⇒ 4×4 **仍违反** `:369`（⑭）⇒ MUST NOT 据此认为其全面合规」 |
| **H6** | change A 仍停在 3 条，且**现有护栏抓不到第 4 条缺失**（R3 只比标题存在性 ⇒ 3 条也全绿）| ✅ 已改：handoff 新增 §4c **机械断言**（`grep -c '^### Requirement:' == 4` + 4 条标题逐字 + **body-diff 断言**〔编号点/原 Scenario 漏失的兜底，`validate` 抓不到的那些〕）；交办清单第 3 项要求落进 `tasks.md` |

#### MEDIUM（6）

| # | finding | 处置 |
|---|---|---|
| **M1** | `validate --strict` 只保护 Scenario，**编号点 1/2/3/5 无任何检查** | ✅ 已改：§2.8.4 副作用表新增「编号点漏失**无机械门** ⇒ 由 change A 的 body-diff 断言承担」；handoff §4 补同口径 + §4c 断言 |
| **M2** | §2.8.2(ii) 的「未登记分叉」与 ⑮ 自相矛盾 | ✅ 已改：措辞改为「会一直是**已知但保留**的偏离」（而非"未登记"）|
| **M3** | 「每个 beat」不精确（`rready` 常高时是**每个时钟沿**） | ✅ 已改：§2.8.1 事实③ 与 §2.8.2 (ii) 均改为「**每个响应握手拍**（`rready` 常高时每个时钟沿）」；V13 同步按 per-beat / per-cycle 两形态表述 |
| **M4** | §6⑪ 的「契约解释」与 D8 否决 (ii) 的立场冲突 | ✅ 已改：残留⑪ 改为「该偏差**不被** V1a 的等价判据覆盖（V1a 是单请求者、指针时机本就不可观测；V1b 不判 grant 序列）⇒ **由 V13 单独判**」|
| **M5** | 零影响表措辞会被读成「零问题」 | ✅ 已改：§2.8.3 表拆成「行为」与「合规状态」两列（crossbar = 行为不变 / **仍违规**；4×4 = 对本条合规 / **仍违反 `:369`**（⑭））|
| **M6** | ADR 与 handoff 是两个载体，已出现"授权范围 vs 实际文本"分歧 | ✅ 已改：§2.8.3 末尾加「逐字文本载体 = handoff §3；**不一致时以本节授权范围为准**，且 MUST **先修 handoff** 再落 change A」；handoff §3 顶部加同口径互指 |

#### oracle 已排除的替代方案（记录，不阻塞）

- (iv) MODIFIED 但**只删除读侧枚举**、保留「事务真正完成」并引用 `:492-493` —— 更省，但不如显式 mapping 清楚（次优回退）；
- (v) MODIFIED 单拍 + ADDED 多拍 —— churn 更大、旧字面仍服务单拍；
- (vi) RENAMED + ADDED —— 丢标题连续性；
- (vii) 只修 `AxiLiteCrossbar` 的 `ar_fire` 不改 spec —— 不能修 Full 的字面、也不能给 V13 承载（**只能**作 H4 的 follow-up）；
- (viii) 让新引擎照 4×4 实现、保留 spec 字面 —— 4×4 仍是"已知但保留"的偏离，下一个实现者仍会照字面写。

#### 「自证循环」阻断（oracle Q7）

D8 **不是**"为让新引擎合法化而改契约" ⇒ 阻断依据 = **五条与新引擎无关的既有事实**：
① `:147` 总则「事务真正完成」；② `:153`「在途 master 保持授权直到事务完成」；
③ `:492-493` **同 spec 已有**的完成握手定义；④ 既有 `AxiInterconnect4x4` 早已按末拍实现（与新引擎无关）；
⑤ ADR-087 D4「`active` 释放判据 MUST 每协议显式写」⇒ D8 **收紧**了"照字面写"这个选项，**不是**为新引擎放宽。

### rev.2 · critic 第 1 轮（2026-12-08）—— 判定 **REJECT**（2 BLOCKER + 8 SHOULD_FIX + 5 NITS · mergeable: no · scope_exceeded: true）

> critic 核对：8 条事实全部成立；4 条 MODIFIED 标题与主 spec 逐字一致（`:83`/`:298`/`:350`/`:136`）✓；
> handoff §3 保留原 2 Scenario 与编号点 1/2/3/5 ✓；D8 五层论证与自证阻断依据在正文 ✓；双 change 拆分仍成立 ✓。
> ⇒ ⇒ **方向成立**，但两处自相矛盾未闭合。

#### BLOCKER（2）

| # | finding | 处置 |
|---|---|---|
| **B1** | **§2.7（`:287`）仍把「中途换路由」当必然后果** ⇒ 与 §2.8.1（`:329`）的明文禁令**自相矛盾** ⇒ oracle B2 **未闭合**（B2 处置只覆盖 §2.8.1/§2.8.2(ii)/handoff，漏了 §2.7）；连带审稿记录 `:223`/`:231` 仍有被撤回表述 | ✅ 已改：§2.7 `:287` 改为与 §2.8.1 同口径（**指针反复推进** / 违反 `:153` 推进语义；"中途换路由"降级为条件性后果并指向 §2.8.1）；审稿记录事实底座② 与「否决 (ii)」同步订正 |
| **B2** | **§2.8.3 授权范围（"只改读侧那半句"）与同节归属修正（"写侧也是范畴错误 ⇒ MUST NOT 沿用"）及 handoff §3 逐字文本三处互斥** ⇒ 实施方无法判断写侧改不改；且写侧从 `bvalid && bready` 改为"获授权 master 的完成握手"是**契约收紧**（4×4 `wr_done` = 任一在途 master 的 B 握手，异 slave 并发下不等价），而 §2.8.3 表/§2.8.4 **只分析读侧** | ✅ 已改：**裁定 (b)** —— 归属修正**只限读侧半句**；**写侧半句保持主 spec 原文 `bvalid && bready`**（不引入未分析的契约收紧）；handoff §3 写侧恢复原文；**新增残留⑯**（写侧归属范畴错误另立 change，trigger = 残留⑭ 异 slave 并发落地时）；§2.8.3 **授权边界收窄**（diff 只允许 ①读侧半句 ②新增 Scenario）|

#### SHOULD_FIX（8）

| # | finding | 处置 |
|---|---|---|
| **SF1** | handoff body-diff 的 `sed -n '1,/^### Requirement:/p'` 抽取伪影 ⇒ 主 spec 侧会带下一条标题、delta 侧打到 EOF ⇒ **"其它行无差异"永不成立**（M1 唯一兜底失效） | ✅ 已改：改用 `block_of()`（`awk 'NR>1 && /^### Requirement:/{exit}'`）⇒ **已实测主 spec 侧 31 行、不误带下一条标题** |
| **SF2** | 协议 mapping 逃生口作用域过宽（豁免除第 4 点外的整条 Requirement）、无裁决者 | ✅ 已改：改为「**否则本点对其不适用**，并在本 capability **另行登记其完成判据**」（ADR §2.8.3 + handoff 同步）|
| **SF3** | 第 3 个 Scenario 用 m1/m2/m3（4 master）⇒ 2-master 组件无法例化 | ✅ 已改：「其余**全部** master」（按 master 数参数化，2/4 均可用）|
| **SF4** | 残留⑮ 谓"移出残留区"但仍在 §6 表内 | ✅ 已改：**物理移出** §6 表 ⇒ 改为表后「历史事实（非残留）」注记 |
| **SF5** | "兄弟条款收紧不影响既有组件"对 `AxiLiteCrossbar` 不成立；残留⑪ 的 requirement 字段只写 `:136` | ✅ 已改：§2.8.4 拆明「不影响 4×4/matrix 行为，但 crossbar 仍违规」；残留⑪ 闭环登记的 requirement 字段 = **`:136` 第 4 点 与 收紧后的 `:350-362` 第 2 bullet 两条** |
| **SF6** | handoff §5 第 5 项锚点 design.md §5 错（V13 在 §6） | ✅ 已改：锚点改 **§6**（`design.md:62-67`）、显式注「非 §5（§5 是端口面形态）」 |
| **SF7** | D4 第二表 `:200` 的 "select 在 stall 中变化" 与 D2 live-until-locked 不符 | ⚠️ **scope_exceeded（rev.1 既有、rev.2 未触及）** ⇒ 记入 backlog，**不返工本轮**（见下「scope_exceeded 登记」）|
| **SF8** | 回滚只覆盖新引擎头，未覆盖 D8 的 spec delta | ✅ 已改：§4「回滚」加「**D8 的 delta 无回滚路径**（archive 后不可撤销）；若被判错只能另立 change 再改条款」|

#### NITS（5）

| # | finding | 处置 |
|---|---|---|
| N1 | `:368` "已知偏离" 与事实④"从未被登记"措辞不一致 | ✅ 改为「未登记的字面分叉」|
| N2 | 残留⑪(a) "当前行为 = ar_fire 推进" 与标题 "aw_fire/ar_fire" 不一致 | ✅ 已随 SF5 改为 `aw_fire`/`ar_fire` |
| N3 | `:374` 引用更新只点名 V13，漏 D2/D4 | ✅ 已改为「D2 + D4 + V13 均引用该区间，全部 MUST 更新」|
| N4 | handoff `:91` validate 未提示「> 500 字符」预存红类 | ✅ 已在 handoff §4 提示（见改写）|
| N5 | `grep -c '^### Requirement:' = 4` 对未来 ADDED 不健壮 | 登记（当前 delta 无 ADDED，暂成立）|

#### scope_exceeded 登记（不返工本轮，记 backlog）

- **SF7**：`ADR-087:200`（D4 第二表「仲裁指针轮转条件」行）仍写「指针在 `valid`（而非事务完成）推进 ⇒ select 在 stall 中变化 ⇒ 从口接受另一 master 的载荷」——
  与 D2 的 live-until-locked（stall 窗口用 `grant_lat`）不符、与 §2.8.1 对响应平面的撤回不符，且未按平面限定。
  ⇒ **rev.1 既有、rev.2 未触及** ⇒ 记入 backlog（下一次触及 D4 时一并修；不影响 D8 的正确性）。

### rev.2 · critic 第 2 轮（复审 · 2026-12-08）—— 判定 **REJECT**（1 BLOCKER + 1 SHOULD_FIX + 2 NITS · mergeable: no · scope_exceeded: false）

> 复审范围：只验第 1 轮 B1/B2 是否闭合 + 本轮新增 diff 是否引入新 BLOCKER。
> 结论：**B1 闭合**（§2.7:289 / §2.8.1:330-332 / V13:500-501 / handoff:28 / 审稿记录 :223/:231 全部同口径）；
> **B2 的三处互斥本身已一致**（§2.8.3 / 归属修正 / handoff §3 写侧均为主 spec 原文），**但残留缺口在 V13**。

#### BLOCKER（1）

| # | finding | 处置 |
|---|---|---|
| **B2′** | `ADR-087:491-492`（V13 写侧）用**master 化**措辞（「当前获授权 master 的写事务完成握手」），与 `:359-364`（§2.8.3 写侧保持原文）及 `:545`（⑯ 判「master 化是契约收紧 / 超出范围 / 另立 change」）**自相矛盾** ⇒ 实施方无法判断新引擎写侧按 spec 原文还是按 V13 收紧（arch BLOCKER 第 3 类：二义）。证据：`D2:115`、`§2.8.3:348/359`、`handoff §3:52` 三处写侧均为主 spec 原文，唯 `V13:491` 例外 | ✅ 已改（critic 方案①）：V13 写侧恢复**主 spec `:148` 原文口径** —— 「当前 grant 指向的 slave（该 grant 的锁存路由目标）的 `bvalid` 与 master 的 `bready` 同时为 1 时轮转」，并明写「写侧口径 = 主 spec `:148` 原文，D8 不改它；归属措辞问题另见残留⑯，不属于本 V13 的判据收紧」。**五处写侧口径现在唯一**（D2:115 / §2.8.3:348,359 / V13:491 / handoff:52 / ⑯:545 全为主 spec 原文）|

#### SHOULD_FIX（1）

| # | finding | 处置 |
|---|---|---|
| **SF9** | 残留⑯（`:545`）的闭环载体弱于⑪（`:541`）：⑪ 有 component/requirement/行为/为何不修/修法/trigger/owner，⑯ 只有「另立 change + trigger」，无 slug/owner ⇒ 易成纸面承诺 | ✅ 已改：⑯ 补同口径登记 —— `slug = axi-write-side-arbitration-attribution` · requirement · 当前行为（3 组件各自完成判据）· 为何不修 · 修法 · trigger · owner · (b) follow-up change 分支 |

#### NITS（2）

| # | finding | 处置 |
|---|---|---|
| N6 | 审稿记录 `:235` 写「新增残留⑮」、`:232` 写「未登记分叉」—— 与 H5（⑮ 移出、实际新增⑯）/ M2（改为「已知但保留的偏离」）不符 | ✅ 已改：`:235` → 「移出残留⑮（改为历史事实注记）+ 新增残留⑯」；`:232` → 「已知但保留的偏离（非未登记分叉）」|
| N7 | `ADR-087:556`「Status = Accepted」未标 rev.1，与文首 `:3-5`「rev.2 Draft」并列易误读 | ✅ 已改：改为 `Status = Accepted（rev.1）` |

#### 仍挂 backlog（不属本轮闭合条件）

- **SF7**：`ADR-087:200`（D4 第二表「仲裁指针轮转条件」行）的「select 在 stall 中变化」与 D2 live-until-locked 不符 ⇒ rev.1 既有、rev.2 未触及 ⇒ 记 backlog（下一次触及 D4 时一并修）。

### rev.3 · oracle **独立审查**（2026-12-08）—— 判定 **REJECT**（1 BLOCKER + 1 SHOULD_FIX + 6 类缺口 · 审查域 = 其他审查）

> **背景**：rev.2 的 critic 两轮已跑满（预算 = 每 change 2 轮）⇒ ⇒ 需**独立**审查信号 ⇒ 调 **oracle**
> （oracle 未前置要求；critic 已前置且已用满）。oracle 审查范围 = 「D8 裁定 + change A 的 delta 落盘
> 是否可被签字」；范围边界：只审 rev.2/rev.3 的产物 + 残留登记，不重开 D1–D6、不审实施面。
> ⚠️ **oracle 的执行受限**：其 shell 被权限层拒绝（`Permission denied`）⇒ 未实跑
> `verify_openspec_delta.sh` / `openspec validate` ⇒ ⇒ 其结论由 architect **逐条独立复核**（见下「独立复核」列）。

#### oracle 的 6 类缺口 + 处置（**全部已闭合**）

| # | oracle finding | 独立复核 | 处置 |
|---|---|---|---|
| **H1** | §4c / tasks.md 的「断言」**不是断言** —— `diff` 两侧必然不同 ⇒ 退出码恒 1 ⇒ "期望输出 = 仅读侧半句"靠**人眼**；且兄弟条款 `:350-362` 的收紧**完全没有 body-diff 门**（R3 只比标题存在性） | ✅ 实测 `diff` 退出码 = 1；读 `verify_openspec_delta.sh:136-161` 确认 R3 只比标题 | ✅ 已改为**退出码驱动**的真断言：删除行数 + 逐字匹配（读侧半句 / 写侧半句 / 编号点 1/2/3/5 / 兄弟条款 bullet / 第 5 条原 3 bullet）+ 禁 ADDED 段 + 条数 == 5。**判别力自证：4/4 变异全部报红 ⇒ 还原复绿**（编号点压缩 / 写侧被改 / 兄弟条款漏改 / 第 5 条原 bullet 被删）。已落 tasks.md T0.3 + handoff §4c（并从 tasks.md **抽出实跑通过**）|
| **H2** | **V13 的「必红」无成立依据** —— 指针表示未被任何条款钉死；按 D4 指定的 `round_robin_selector` 形态（one-hot `last_grant`，`selector_arbiter.h:194-197`），`last_grant := 完成该事务的 master` 每拍重写是**同一个值** ⇒ 「每拍推进」**幂等** ⇒ **变异恒绿**，且该形态下「指针反复推进」本身也无可观测后果 | ✅ 已用模拟复现：one-hot 形态 legal→m1 / every→m1（**恒绿**）；位置型 legal→m1 / every→m2（可判别） | ✅ V13 增「**指针表示 MUST 先钉死**」（位置型 vs one-hot）+ one-hot 时**改用源码级判据**（断言 `ch_reg->next` 的更新条件只含完成事件 + `--self-test` 投毒）+ MUST NOT 在未钉死表示时宣称「必红」。同步 improvement V13 |
| **H3** | 新 Scenario 的 3 个前提缺失：① 其余 master 指向哪个 slave 未写 ⇒ per-slave 并发引擎会在途即授权 ⇒「下一笔授权」**无定义** ② `M = 2` 形态下「其余全部 master」只剩 m1 ⇒ 合规与每拍推进**都授权 m1** ⇒ **恒绿** ③ 最后一条 AND「MUST NOT 在非完成拍推进」**不可观测**（指针非端口）⇒ 零判别力 | ✅ 已用模拟复现 M=2 恒绿；并验证补两条前提后 **M=2 也可判别** | ✅ Scenario 加两条前提（**均指向同一 slave** + **m0 完成后亦重新请求**）+ **删掉**不可观测的 AND 子句。同步 design.md §6 + improvement |
| **M1** | **`:153` 的推导不成立** —— `:153` 约束 **grant**（在途 master 保持授权）**不是**指针；既有实现用 `select(any_act, act, rr)`（`axi_interconnect_4x4.h:333-337`）保住 grant ⇒ 指针推进**不吊销**授权 ⇒ 论证循环 | ✅ 已读 `:333-337` 确认 | ✅ 删/改 **6 处**（ADR `:299-301` §2.7 · `:348-359` §2.8.1 结论第 3 层 · `:369` §2.8.2 (ii) · `:551` V13 · design.md:69 · handoff）⇒ 论证支点改为「**条款自相矛盾 + 与 `:492-493` 不可实施**」，后果收窄为「**仲裁顺序 / 公平性偏差**（不含数据损坏 / 错路由 / 挂死）」 |
| **M2** | `§2.8.3:384-385` 明文 MUST 更新 `:147-151` 的引用（点名 D2/D4/V13），但 **D2 `:115-117` 未动** —— 仍写「读侧 = `rvalid && rready && rlast` …… **这是已签批主 spec 的 MUST**」⇒ 归档前是**假句**，且会让 builder 认为读侧**无需** delta | ✅ 已核对 `:115-117` | ✅ D2 改为「读侧 = **修订后** `:136` 第 4 点（`&& rlast` 是其 AXI4 Full mapping）」+ 明写「归档前主 spec 字面仍是 `rvalid && rready`」 |
| **M3** | `ADR:121` 仍写「V1a 的"Lite 逐拍等价"对该格作**契约解释**」⇒ 与 §6⑪ 的 rev.2 订正（"该偏差**不被** V1a 覆盖"）**直接矛盾**（critic B1 同型漏扫） | ✅ 已核对 | ✅ 改为「V1a 的"Lite 逐拍等价"**不覆盖**该格（单请求者、指针时机不可观测）⇒ 由 V13 单独判」 |
| **M4** | 残留⑭ **无 backlog 登记**（`.rddf/checks/` 只登记了⑪/⑯）⇒ 一条**现存代码的实况 spec 违规**载体最弱；且其影响面未评估 | ✅ 确认 backlog 无⑭条目 | ✅ **⑭ 已提级**（用户裁决 2026-12-08）= 紧邻 change + 同口径登记（slug / component / requirement / 当前行为 / 为何不修 / 修法 / trigger / owner）+ 影响面评估（**非死锁**；= **全局串行化**（吞吐 1 txn/方向）+ **单点故障放大**（无 watchdog ⇒ 单 slave 故障 → 方向级停摆））|
| **L1** | `ADR:200`（D4 第二表）被误判为「与 D8 冲突」⇒ 应**就地**加平面限定，不留 backlog | ✅ 确认该行描述的是**命令平面**的 select 失效，与 D8 的**响应平面**结论不矛盾 | ✅ 就地加平面限定行（命令平面 AW/AR vs 响应平面，指向 §2.8.1 的 rev.3 订正）⇒ **不再**记 backlog |
| **Q1–Q6** | oracle 逐条回答（判定 REJECT 的依据） | ✅ 逐条独立复核 | 见下「复核结论」|

#### 复核结论（oracle 的 Q1–Q6 → architect 独立复核）

- **Q1（论证正确性）**：**部分通过** —— 「条款缺陷」结论成立，但第 3 层（`:153`）不成立 ⇒ 已删（M1）。
  可观测后果 = **仅**仲裁顺序/公平性偏差（因 `:99-100` 锁存路由）⇒ **仍足以**支撑「条款缺陷」，
  但理由只能是「条款自相矛盾 + 与同 spec 既有定义冲突」，**不是**「行为危险」。
- **Q2（判别力真实性）**：**不通过**（原状）⇒ 算式本身**正确**（已验算：M=4 / beats=2 位置型 legal→m1、every→m2），
  `len=1` = 2 beat 成立（AXI4 `arlen` 编码为 beats−1）⇒ 但两处前提缺失 ⇒ 已由 H2/H3 补齐。
- **Q3（写侧口径）**：**通过** —— 五处逐字核对为**同一字面**；`当前获授权 master` 全仓出现处**无一处**被用作写侧规范判据；
  推迟到⑯ **可接受**（有 slug / requirement / 行为 / 修法 / trigger / owner）；「读侧 master 化 / 写侧 slave 化」的
  **不对称本身不算缺陷**（写侧未被削弱，只是措辞未修）；真实风险 = 读者顺手改写侧 ⇒ 已被⑯ 的 trigger 覆盖。
- **Q4（残留⑭ 严重度）**：**通过（可推迟）**，但登记载体弱 ⇒ 已补（M4 + 提级）。
- **Q5（SF7 搁置是否成立）**：**通过**，但建议就地一行限定 ⇒ 已做（L1）。
- **Q6（机械门是否护得住）**：**不通过**（原状）⇒ 已由 H1 修成真断言 + 覆盖兄弟条款。

#### 用户裁决（2026-12-08）

- **⑰ 提升为本 change 的第 5 条 MODIFIED**（改 `:364`「同一 slave MUST 串行」⇒ 明确粒度 MUST 是 `(master, slave, 方向)`
  + 新增 1 个「异 slave 并发不被阻塞」Scenario；`:136` 第 3 点的粒度限定**并入第 4 条块**）。
  ⚠️ **载体约束（实测）**：`:136` 与 `:364` 是**两条不同 Requirement** ⇒ MUST 落在**两个不同的 MODIFIED 块**；
  **MUST NOT** 让同一 Requirement 出现两条 MODIFIED —— 实测 `openspec validate --strict` 直接报
  `✗ [ERROR] Duplicate requirement in MODIFIED`（退出码 1）⇒ ⇒ `:136` 的第 3 点限定**并入第 4 条块**。
- **⑭ 提级** = 紧邻 change + 同口径 backlog 登记。
- **顺序 (D) → (A)** ⇒ 先答裁决点，再按 (A) 全量修 H1/H2/H3 + M1–M4 + L1，**不再开 critic**。

#### 新增残留⑱（oracle (C) 的未覆盖部分）

「**同拍多笔事务完成时，轮转指针 MUST 推进几次**」= **规范面空白**（第 5 条 MODIFIED 引入异 slave 并发后，
两笔不同 slave 的事务可同拍完成 ⇒ 位置型指针 +1 还是 +2 **两种都是合理设计**）⇒ ⇒ 这是**需要决策**的空白
（不是措辞修正）⇒ ⇒ **MUST NOT** 顺手塞进本次 delta ⇒ 登记为**残留⑱**，trigger = 新引擎 P2 实现 per-slave 门控**之前**。

### rev.3 · critic 第 1 轮（2026-12-08 · **用户批准突破「每 change 2 轮」预算**）—— 判定 **APPROVE_WITH_CONDITIONS**（无 BLOCKER · 6 SHOULD_FIX + 4 NITS · mergeable: yes · scope_exceeded: false）

> **审查对象**：rev.2 → rev.3 增量（commit `495aaf55..0eec1f3a`，10 文件 +582/−97）。
> **审查域**：`arch, plan`（`docs/adr/**`+`docs/architecture/**` = arch；`openspec/changes/**` = plan）。
> **critic 的执行边界**：只读核对（read/grep/git diff），**未实跑**任何命令；其 `sed` 管道被权限层拒绝 ⇒ 逐行 read + 手工复算。
> ⚠️ **oracle 那轮的 REJECT 已由 rev.3 处置**（见上一节）⇒ 本轮 critic 独立核验其闭合性。

#### SHOULD_FIX（6）—— **rev.4 已全部处置**

| # | finding | 处置 |
|---|---|---|
| **SF-1**（**事实错误**） | `AxiLiteMatrix2x2` 与 4×4 是**同族**全局 grant-hold（`axi4_lite_matrix.h:292-294` 的 `any_act` + `:387-391` 的 `m1_awready` 门控 ⇒ m0 在途时 m1 的 `awready` 恒 0，无论目标 slave）⇒ ADR 却断言「Lite 的 `wr_busy[j]` 是 per-slave，合规」并只把 4×4 登记为残留⑭。`wr_busy[j]` 只存在于 **crossbar**（`axi_lite_crossbar.h:552-559`） | ✅ 已修（**rev.4**）：① ADR §2.8.4 改为「4×4 **与 matrix** 都违反 `:369`；crossbar 合规」② §6⑭ **扩范围**到 matrix ③ backlog 条目扩范围（含 `:387-391` 的修法）④ D4 `:213` 行订正（三选一：crossbar 合规 / 4×4+matrix 违规）⑤ design.md §8 同步。**delta 未动**（delta 文本正确，错在台账）|
| **SF-2** | delta 第 4 条块的**编号点 5** 未随点 3 加粒度限定 ⇒ 归档后主 spec 内点 3（已限定）与点 5（无限定）并列 ⇒ 点 5 可被字面误读为全局 grant-hold | ✅ §2.8.4 补登记：**点 5 MUST 按点 3 的粒度理解**（点 3 管饿死/让位、点 5 管在途保持，是同一约束的两面）。⚠️ **delta 未动**（授权边界要求点 5 逐字保留）|
| **SF-3** | 「第 5 点要求事务完成」仍被当作「条款自相矛盾」的**共同论据**（3 处：ADR 事实⑧ / 选项 (iii) / handoff 事实表）⇒ 与 rev.3 自己的订正冲突 | ✅ 3 处全部移除该论据 ⇒ 事实⑧ 改为「**仅凭第 4 点自身**（总则 `:147` vs 同点字面展开式 `:148-150`）即成立」；选项 (iii) 与 handoff 同步。**结论不受影响**（critic 已验证）|
| **SF-4** | T0.3 断言只钉**删除行数**（`<`）⇒ delta **独有**的新增行被删**不产生 `<`** ⇒ 断言仍绿（尤其 V13 前提②「m0 完成后亦重新请求」被删也不红）；且「块内新增非规范内容」无护栏 | ✅ 两条修法：① **逐字钉住 19 条实质新增内容**（点3 粒度 3 行 / 读侧改写 4 行 / 新 Scenario 5 条 / 第5条 新 bullet 3 行 + 新 Scenario 4 行）② **禁块内非规范内容**（`<!--` / `**MODIFIED**` / TODO / FIXME / XXX）。⚠️ **不钉新增行数**（避免对未来合法增补误红）。**判别力实测**：删前提② ⇒ 红；加过程注释（第4条/第5条）⇒ 红；还原复绿 |
| **SF-5** | V13 要求「被测实现的指针 **MUST 为位置型**」与 D4/D1/D5 冲突（D4 规定新引擎走 `round_robin_selector` = **one-hot**）⇒ 该要求对 D4 形态**不可满足** | ✅ 改为「**判据 MUST 与表示相容**」：位置型 ⇒ 观测下一笔授权；**one-hot ⇒ 源码级判据**（`ch_reg->next` 更新条件只含完成事件 + `--self-test` 投毒）⇒ ⇒ **D4 选了 one-hot ⇒ 新引擎默认走源码级判据**；§2.8.4 的「判别力同时改善」也订正（仅对位置型成立）|
| **SF-6** | ADR `:582-583` 明令的「另加一条判据观测**在途期间对另一 slave 的新授权顺序**」（补首拍推进变异）未进 AC 载体（improvement V13 / design / tasks 均无）| ✅ 已补：improvement §3 的 V13 + design.md §6 的 V13 判别力段 |

#### NITS（4）—— rev.4 已处置

| # | finding | 处置 |
|---|---|---|
| **N1** | 第 5 点在主 spec 是 **`:152`**（`:153` 是空行），全文误引为 `:153` | ✅ 5 个文件全局 `:153` → `:152`（grep 确认零残留）|
| **N2** | §7 写「critic 未再开轮 … 用户明示『不再开 critic』」⇒ 与本轮（critic 已实际开轮）**矛盾** | ✅ §7 与文首 Status 同步为 rev.4 的真实审查链（oracle REJECT → critic 第 1 轮 APPROVE_WITH_CONDITIONS，经用户批准突破预算）|
| **N3** | design.md 只写「指针表示 MUST 先钉死」，未带「one-hot ⇒ 源码级判据」的处理（与 ADR / improvement 口径不齐）| ✅ design.md §6 补全（含 SF-5 的订正）|
| **N4** | T0.3 的删除计数对「主 spec 同一 Requirement 被其它 change 先归档改动」敏感（归档顺序变化会漂移）| ✅ **记录**（不改断言 —— 属执行层已知边界）|

#### critic 的 F1/F2/F3 判定

- **F1 通过**：删掉 `:152` 第 3 层后，剩余两层仍足以支撑「条款缺陷 ⇒ 只能走 MODIFIED」——
  点 4 **自身**的总则（`:147`）与字面展开式（`:149`）在同一条款内直接冲突，且「契约解释」要求读者
  自觉覆盖一条**明示的规范公式** ⇒ 不是可两解措辞；`:492-493` 给出同 capability 的另一答案。
  ⇒ 后果收窄为「公平性偏差」**不削弱**正当性（论证支点是自相矛盾与不可实施，不是「行为危险」）。
  `:152` 在修订后仍自洽（约束 grant / 新点 4 约束指针，**二者正交**）。
- **F2 部分通过**：delta 与授权**逐项对齐、不越界**（第 5 条 = 原 3 bullet 逐字 + 1 新 bullet + 1 新 Scenario；
  `:369` 未被改；第 4 条点 3 = 原 5 行 + 追加 3 行）—— 但「既有 3 组件合规状态不变」**不准确**（SF-1）⇒ 已修。
- **F3 部分通过**：期望值与实际 diff **一致**（critic 独立复算 1/15、1、0/8）；oracle 列举的三类漏失**已被兜住**
  （它们都改动 main-spec 内容 ⇒ 产生 `<` 行）；但**新增内容**无护栏（SF-4）⇒ 已修。
  V13 三条前提**自洽、不冗余**，`M=2` 可判性成立（critic 独立复算通过）；被删的 AND 判「不可观测」**成立**。
- **签字意见**：**rev.3 可签字（无架构级 BLOCKER）**；建议先落 SF-1 / SF-3（会随文档被下游当既成事实使用）。

#### rev.4 的处置范围声明

6 条 SF + 4 条 NITS **全部处置**，且**不改 D8 的裁定面**：
- **未动**：第 4 条 / 第 5 条 MODIFIED 的**条款文本**（逐字未动 —— 断言复跑仍 PASS 可证）；
- **改动面**：台账（§2.8.4 / §6 / backlog / D4 行）· 论证残留（3 处）· 护栏（tasks/handoff 断言）·
  AC 载体（improvement/design）· 引用行号（`:153`→`:152`）· 审查状态。
⇒ ⇒ 因此 rev.4 **不需要**新的裁定级复审；但 **rev.4 的处置本身未经 critic 复审**（预算耗尽）⇒ **以人工审阅为准**。

### rev.4 · 转正裁决（2026-12-08 · **Accepted**）

- **转正动作**：ADR-087 文首 `Status` 由「Accepted（rev.1）」+ rev.2/3/4 Draft ⇒ **「Accepted（rev.4）」**（覆盖 D1–D8）。
- **转正依据**：
  1. **critic 第 1 轮（rev.3）无 BLOCKER**（判 APPROVE_WITH_CONDITIONS · mergeable: yes）⇒ 按 `build.md` 评审规则
     「无 BLOCKERS + 有 SHOULD_FIX → **记录后放行**」；
  2. **ADR 完成标志第 2 条**（「若 critic 报过 BLOCKER，则 BLOCKER 全部闭合并经 1 次复审确认闭合」）**不触发**
     —— rev.3 的 critic **无 BLOCKER**；rev.2 的 critic 报过 BLOCKER（B2′）但已在**上一轮复审中确认闭合**。
  3. **四要素齐**（元数据 / 选项对比表 ≥3 行 / 独立「后果·代价」章 / Verification 前瞻章）· **关联 change 已落库**
     （change A + change B）· **审稿报告已落本文件** ⇒ 完成标志第 1/4/5 条满足。
- **用户裁决**：用户明确要求「按 QC 结论把 ADR Status 转正（Accepted，rev.4）并提交」⇒ rev.4 的 6 SF 处置
  **经用户人工审阅接受**（SHOULD_FIX 不要求复审 ⇒ 未再开 critic）。
- ⚠️ **残留的诚实边界**：rev.4 的 6 SF 处置**未经 critic 复审**——这**合规**（SHOULD_FIX 非 BLOCKER），
  但记录在此，避免未来把「rev.4 已 Accepted」误读为「6 SF 经 critic 复核」。
