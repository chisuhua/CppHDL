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
