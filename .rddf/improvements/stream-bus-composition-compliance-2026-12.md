---
name: stream-bus-composition-compliance-2026-12
priority: P1
source: >-
  change `stream-bus-composition-2026-12`（ADR-087 通用 stream 互连引擎）P4 收口盘点结论：引擎骨架 + 切片
  （S1–S6 / L1–L3 / V16 / V1a / V1b″）已交付，但 ADR-087 明列的 3 组义务尚未在 `EngineMS` 落地 ——
  ① 不变量 #5 = ERR/DECERR 自应答（读出 `len+1` 拍 / 写入全收 `len+1` 个 W beat 后才置 `bvalid` + ID 回显）
  ② 不变量 #7 = 复位窗口（与下游 slave 同窗口中途 `rst_n`）
  ③ D3 义务 1 的 4 个文本护栏只完成 2/4（`required_registry` 对 struct 归属错配 · `rst_n_wiring` 无 struct 自证）
phase: phase-5
category: axi4
type: refactor
状态: draft
状态依据: >-
  2026-12-09 由 builder 代登记（未过 planner 的 metis 轮）。触发 = change A 收口盘点的缺口登记
  （`openspec/changes/stream-bus-composition-2026-12/tasks.md` §6 ①②③）。证据链 = 主 spec `:378` 的
  「未映射 MUST 自应答 DECERR 且不挂死」MUST + ADR-087 D4 第二表（DECERR 拍数 / 未映射写 W beat 全收 /
  复位窗口义务）+ ADR-087 §2.5 不变量 #5 #7 明文承接。硬前置：本项 MUST 完成于
  `stream-bus-compose-full-soc-cutover`（产品调用点替换 + 去 tie-off/预留窗口）之前。
created_at: 2026-12-09
evidence: >-
  openspec/changes/stream-bus-composition-2026-12/tasks.md（§6 遗留盘点）·
  docs/adr/ADR-087-stream-bus-composition.md（D4 第二表 · §2.5 不变量 #5 #7）·
  openspec/specs/axi-interconnect-routing/spec.md（:214 低有效复位 · :378 DECERR 自应答）
---

# Improvement: 通用互连引擎的 spec 合规补齐（ERR/DECERR · 复位窗口 · 护栏 4/4 · 编号测试）

- **Date drafted**: 2026-12-09
- **Drafted by**: builder（代 planner 登记 · 待 planner 走 metis）
- **Status**: 📝 **draft**
- **来源**: change A（`stream-bus-composition-2026-12`）P4 收口盘点。change A 交付了引擎骨架 +
  全部切片，但**盘点到 3 组 ADR-087 明文义务尚未落地** ⇒ 本草案把它们收成一个**可判定的 follow-up**，
  作为产品调用点替换（`stream-bus-compose-full-soc-cutover`）的**硬前置**。

## 1. Why（背景与动机）

change A 的引擎（`EngineMS<M,S,...>` · `include/axi4/stream_interconnect_s6.h`）已通过 12 个切片的
单请求者逐拍等价（V16 Full vs `AxiInterconnect4x4` · V1a Lite vs `AxiLiteCrossbar`）与反向判据（V1b″）。
但 **`EngineMS` 当前只实现「已映射地址」的路由**——未映射/`kErr` 地址**不路由**（无真实 slave 看到），
**也不发响应**。这违反三条既有契约：

1. **主 spec 的独立 MUST**（`spec.md:378`「未映射地址 MUST 由互连自应答 DECERR **且不挂死**」）：
   当前实现下 **master 会等待响应而永久挂死**。这是**主 spec 违规**（不是"新能力未做"）。
2. **ADR-087 §2.5 不变量 #5「error responder」** 明文要求新引擎保留（D4 第二表逐条：
   读出 `len+1` 拍 DECERR + 末拍 `rlast=1` + `rdata=0`；写入**收满 `len+1` 个 W beat 后**才置 `bvalid`
   + `bresp=DECERR` + `bid` 回显 `awid`）。当前 = 零实现。
3. **ADR-087 §2.5 不变量 #7「复位（同窗口）」+ `spec.md:214`「AXI 互连层 MUST 提供低有效复位」**：
   新引擎用 `ch_reg` 初值、**无外部复位端口**（V16/V1a 实测：`AxiInterconnect4x4` 与 `AxiLiteCrossbar`
   均带 `ch_in<ch_bool> rst_n`，新引擎不带）⇒ 中途复位与下游 slave 无法同窗口 ⇒ **陈旧路由 ⇒ 永久死锁**
   风险（V17 未覆盖）。

此外 **ADR-087 D3 义务 1「4 个文本护栏先扩展」只完成 2/4**：`verify_port_naming` /
`verify_input_port_additions` 已支持端口结构体（D3）形态；但 `verify_input_port_required_registry`
把 **struct 内 `ch_in<ch_bool> rst_n` 归属记成结构体本身**（实测 `struct SP{…rst_n…}` ⇒ 归属 = `SP`）
而**不是使用该结构体的组件** ⇒ 对 D3 形态**错配**；`verify_rst_n_wiring` 的 `--self-test` **无 struct 用例**。
⇒ ⇒ 取代 `AxiInterconnect4x4`（屏蔽其 116 端口手写面）时，新组件形态的 `rst_n` 接线**将无护栏**。

> **为什么这不是 change A 内顺手补**：ERR/复位各是一个**状态机**（4×4 的 `err_w_busy/err_w_remaining/err_w_id`
   共 ~50 行 + 读侧流式），与 change A 已收口的「引擎主体」是**正交增量**；塞回 change A 会破坏其
   「12 切片全绿」的稳定基线。⇒ 独立 follow-up 才是最小、可回滚的载体。

## 2. What Changes（变更范围）

**① ERR/DECERR 自应答（不变量 #5 · 每协议显式写）**

- Full：新增写侧 ERR 状态机（`err_w_busy` / `err_w_remaining` / `err_w_id`）——AW 命中未映射/`kErr`
  ⇒ 接受并记 `awid`、收满 `len+1` 个 W beat 后置 `bvalid`（**寄存器保持到 `bready`**）+ `bresp=DECERR(0b11)`
  + `bid=awid`；读侧按 `len+1` 拍流式回 `rresp=DECERR` + `rdata=0` + 末拍 `rlast=1`。
- Lite：读/写各 **1 拍** DECERR（`rid`/`bid` 回显，`rlast=1`）。
- ERR 档的**触发/拍数/门控**进协议描述符或每协议显式实现（不得运行时分支 —— 反 slop，见 ADR-087 D4 + V8′）。

**② 复位窗口（不变量 #7）**

- 引擎增加**复位入口**（使中途 `rst_n` 与下游 slave 同窗口）：可选 = 引擎接收 `rst_n` 信号并把内部
  `ch_reg`（`act`/`route`/`ptr`/ERR 状态）的复位纳入其中；或明确「wrapper 级复位策略」并由 V17 判据钉死。
  两种都 MUST 让「中途复位后 1 笔事务正常完成且无陈旧路由」。

**③ 4 个文本护栏补齐（D3 义务 1 = 4/4）**

- `verify_input_port_required_registry`：端口结构体（D3）成员归属必须记到**持有该结构体实例的组件**
  （而非结构体本身）——修正模板/struct 花括号栈的归属判定。
- `verify_rst_n_wiring`：`--self-test` 增加端口结构体形态用例（struct 内 `rst_n` 经组件实例被驱动才绿）。
- 两护栏 `--self-test` 均加「struct 形态」正反用例（投毒 ⇒ 必红 ⇒ 还原复绿）。

**④ 编号化验证（补 tasks.md §6 ③ 的「真正未覆盖」项）**

- V3（未映射 burst：Full `len+1` 拍 DECERR / Lite 1 拍）· V11（未映射写 W beat 全收 + ID 回显）·
  V17（复位窗口中途）—— 均按 §3 判据。
- V1b/V1b′（EngineMS 层轮转 / 反固定优先）：需**状态机式 slave 模型**（收 W → 回 B 推进 `act`/指针），
  使完整事务可跑（CLI 层轮转已由 S3 验证，EngineMS 层未测）。

## 3. Acceptance（验收标准 · 可判定）

> 双后端总则：下列行为判据 MUST 在 interpreter + verilator 各跑一遍。手推纪律：ERR 拍数 / 复位后状态
> 的期望值 MUST 有独立推导记录，禁抄仿真输出。DECERR 用例 MUST 用**非默认映射**（V15 前提）。

- [ ] **AC1（未映射写 · Full）**：AW 被接受（`awready=1`）、**收满 `len+1` 个 W beat 后**才置 `bvalid`、
      `bresp=0b11`、`bid=awid`；`bvalid` 保持到 `bready`。变异「只回 1 拍 B（早于 W 结束）」必红。
      断言**无真实 slave 看到该访问**。
- [ ] **AC2（未映射读 · Full）**：AR 被接受、回 **`len+1` 拍** `rresp=0b11`、`rdata=0`、末拍 `rlast=1`。
      变异「Full 只回 1 拍」⇒ master 等 `rlast` 挂死 ⇒ 必红。
- [ ] **AC3（未映射 · Lite）**：读/写各 **1 拍** DECERR（`rid`/`bid` 回显、`rlast=1`）。
- [ ] **AC4（不挂死）**：所有 ERR 访问 MUST 在**有限拍预算**（如 ≤ 200 tick）内收到响应 ⇒ 变异「不发响应」
      （= 当前实现）必红。**这条是区分「现有切片只验不转发」与「真合规」的关键**。
- [ ] **AC5（复位窗口 · V17）**：中途 `rst_n` 与下游 slave **同窗口**拉低 N 拍；复位后 1 笔事务正常完成且
      **无陈旧路由**。变异「只复位 DUT、slave 不复位」⇒ 挂死/错路由 ⇒ 必红（Full 与 Lite 各一）。
- [ ] **AC6（护栏 4/4）**：`required_registry` 把 struct 内 `rst_n` 归属到**持有它的组件**（实测反例：
      归属 = 结构体本身 ⇒ 红）；`rst_n_wiring` 有 struct `--self-test`；两护栏投毒 ⇒ 必红 ⇒ 还原复绿。
- [ ] **AC7（编号测试）**：V3 · V11 · V17 各自独立可跑；V1b/V1b′ 用状态机式 slave 模型在 EngineMS 层断言
      「任一拍至多一 grant / 每请求有限拍内被服务 / 连续争用下两 master 均至少获授权 1 次（反固定优先）」。
- [ ] **AC8（零回归）**：既有 3 互连测试（crossbar 560/20 · matrix 340/34 · 4×4 948/46）+ change A 的
      12 切片全绿不回退；4 计数锚点按实测更新（若新增 ctest target）。
- [ ] **AC9（硬前置）**：`stream-bus-compose-full-soc-cutover` 的开工 MUST 以本项 AC1–AC8 全绿为前提
      （在 cutover 草案里显式登记该依赖）。

## 4. Capabilities（能力面）

- `axi-interconnect-error-responder`：未映射/`kErr` 访问由互连自应答 DECERR（按协议拍数 + W beat 全收 + ID 回显），不挂死。
- `axi-interconnect-reset-window`：引擎复位与下游 slave 同窗口，复位后无陈旧路由。
- `guard-struct-port-forms`：4 个文本护栏对端口结构体（D3）形态的归属/接线判定正确（不再是 2/4）。

## 5. Impact（影响面）

- **改动面**：`include/axi4/stream_interconnect_s6.h`（ERR 状态机 + 复位入口）· `stream_interconnect*.h`
  （描述符/口径）· `scripts/lib/input_port_registry.py` + `scripts/verify_rst_n_wiring.sh`（struct 归属/自证）·
  新增测试源（V3/V11/V17/V1b′，进 ctest ⇒ 动计数锚点）。
- **风险**：中 —— ERR 状态机是**新增时序状态**（`bvalid` 保持语义、读 `len+1` 拍流式），复位窗口不同步
  ⇒ 死锁；靠 V3/V11/V17 + 手推期望值 + 双后端。
- **收益**：把 `EngineMS` 从「只对已映射地址等价」提升到「**满足主 spec `:378` 与 ADR-087 不变量 #5 #7**」
  ⇒ 解除 cutover 的硬前置。
- **不做的话**：`EngineMS` 切到产品调用点后，未映射访问**挂死**（spec 违规）、中途复位无门控（死锁风险），
  且 D3 形态 `rst_n` 接线无护栏 ⇒ 回归会静默漏过。
- **回滚**：ERR/复位是引擎内新增分支 + 新测试 ⇒ 撤回新增分支 + 删新测试即可；既有 12 切片基线不受影响。
