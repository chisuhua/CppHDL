---
name: stream-bus-composition-compliance-2026-12
priority: P1
source: >-
  change `stream-bus-composition-2026-12`（ADR-087 通用引擎）P4 收口盘点：引擎骨架+切片已交付，但 ADR-087 明列
  3 组义务未落 —— ① 不变量 #5 ERR/DECERR 自应答 ② 不变量 #7 + spec「互连 MUST 提供低有效复位」③ D3 义务 1 护栏。
phase: phase-5
category: axi4
type: refactor
状态: "✅ **已完成并归档**（2026-12-09 归档） · 原记录：draft"
状态依据: >-
  2026-12-09 builder 代登记 · planner metis 1 轮 · builder P0 形态门实跑 · **oracle 1 轮 REJECT**（已按 7 条处置，见 §7）。
  真实目标 = cutover 不得回退产品现有 DECERR/rst_n 行为（differential vs golden）。
  ⚠ **本 change 收窄为 ERR + 复位 + 护栏**；change A 的 mapped/命令面缺陷（live-until-locked / 空闲响应回零 /
  窗口守卫 / Lite PROT）拆到硬前置 change `stream-bus-composition-mapped-fixes-2026-12`（见 §2.3）。
  硬前置：mapped-fixes 先于本 change；本 change 先于 `stream-bus-compose-full-soc-cutover`。
created_at: 2026-12-09
evidence: probe:tests/fixtures/full_ic_skeleton/run_all.sh
参考: >-
  openspec/specs/axi-interconnect-routing/spec.md（Requirement「AXI 互连层 MUST 提供低有效复位」·「未映射地址 MUST 由互连自应答 DECERR 且不挂死」·「AXI 互连层的地址映射 MUST 可配置且能产生 DECERR」）·
  docs/adr/ADR-087-stream-bus-composition.md（D4 第二表 · §2.5 不变量 #5 #7）· golden `axi_interconnect_4x4.h` ·
  metis 1 轮 · oracle 1 轮（REJECT ⇒ 本稿处置）
---

# Improvement: 通用互连引擎的 ERR/DECERR + 复位合规（收窄版 · 拆分后）

- **Date drafted**: 2026-12-09 · **rev（metis）**: 2026-12-09 · **rev（oracle · 拆分）**: 2026-12-09
- **Status**: 📝 **draft · metis 1 轮 + oracle 1 轮（REJECT 已处置）**
- **拆分说明**：**本 change = ERR/DECERR + 复位 + 护栏**。change A 的 **mapped/命令面缺陷** 拆到硬前置
  change `stream-bus-composition-mapped-fixes-2026-12`（B1 live-until-locked · B2 空闲响应回零 · B3 窗口守卫 ·
  B4 Lite PROT）。二者都在 `stream-bus-compose-full-soc-cutover` 之前。

## 1. Why

> **真实意图**：cutover 换 `EngineMS` 后，full SoC 的 `kErr` 段**不得挂死**（主 spec「未映射 MUST 自应答 DECERR 且不挂死」）、
> rst_n 通路**不得被断**（主 spec「互连 MUST 提供低有效复位」）。验收口径 = **行为不劣于现状（differential vs golden）**。

现状 `EngineMS` 只实现已映射路由：未映射地址**不路由也不发响应**（master 挂死）、且**无外部复位入口**。违反：
① ADR-087 §2.5 不变量 #5（error responder：读 `len+1` 拍 + 末拍 `rlast=1` + `rdata=0`；写收满 `len+1` 个 W beat
后才置 `bvalid` + `bresp=DECERR` + `bid` 回显 `awid`）；② 不变量 #7 + 主 spec 低有效复位。

## 2. What Changes

### 2.1 ERR/DECERR（per-master · 双方向 · `remaining:=len` 计数 · 不碰真实指针）

- **状态 per-master**（写 + 读各一套）：`err_w_busy[i]`/`err_w_remaining[i]`/`err_w_id[i]` + 读侧 `err_r_*[i]`。
  **禁止全局 single-outstanding ERR responder**（golden 的全局 `err_w/ r_can_accept` 会让一个 master 不撤 B/R 就挂住**其它**
  master 的未映射访问 ⇒ 违反「不挂死」；**读侧同理**）。
- **计数口径 = `remaining := len`**，末拍 iff `remaining == 0`（首 W/R 在 `len=0` 即末拍；`remaining>0` 才递减）。
  **理由**：`len+1` 总数在 `awlen=15` 需第 5 位（会溢出 `ch_uint<4>`）；golden 亦用此口径。
- **ERR 完成不推进任何真实 slave 指针**（`ptr[]`/`busy[]` 只服务 `route<S`）；ERR 无独立仲裁指针。
- 写侧 `act` 保持到 **B 握手**才清（**不随末 W**）；读侧到**末拍 R 握手**才清。
- `route[i]=S` 哨兵表示 ERR；与既有 `act[i]`/`route[i]`/`busy[]`/`ptr[]` 无死锁（ERR 不占真实 slave 资源）。
- **复位是 `next` 的最外层分支**（优先于任何事件）。

### 2.2 复位（wrapper 根级 `rst_n` · 必须对实际 wrapper 证行为）

- 引擎**不是组件**（ADR-087 D5）⇒ 无「引擎端口」。形态 = 宿主 wrapper `__io(... ch_in<ch_bool> rst_n{"rst_n"}; ...)` +
  `EngineMS::build(m, s, desc, ch_bool rst_n)`。
- ⚠ **默认 `true` 不是复位安全证据**（wrapper 驱动 rst_n ≠ 传进 build）。**产品 build MUST 显式传根级 `rst_n`**；
  fixture 走**显式命名的 no-reset 入口**（如 `build_no_reset(...)`），避免默认值静默兜底。
- 引擎把 `act/route/ptr/err_*` 寄存器的复位并入 `rst_n`（同窗口）。

### 2.3 范围切分（oracle · 拆分）

- **本 change** = ERR + 复位 + 护栏登记 + 「已映射零扰动」回归（**前置 = mapped-fixes 已完成**）。
- **硬前置 change `stream-bus-composition-mapped-fixes-2026-12`** = B1 live-until-locked · B2 空闲 B/R 载荷回零 ·
  B3 窗口重叠编译期守卫 · B4 Lite adapter PROT 透传（这些是 mapped/命令面缺陷，使「已映射零扰动」目前不成立）。
- **移出 backlog**：V1b/V1b′（EngineMS 层轮转 · 复用 `Axi4Slave` 再做）。
- **s2 澄清（oracle 纠正 metis）**：`s2_route_1x2.cpp` 用 fixture 的 `Route1x2`（`stream_interconnect_s2.h`），**不是 EngineMS**
  ⇒ **不因本 change 转红、也不需重写**。真正跑 EngineMS 的未映射探针在 **L2/L3**（`EngineMS<2,2>/<2,7>`）——本 change 落地后其
  未映射探针会**接受 AW 并进入等待 W 的在途事务**；L2/L3 现有断言只看「无从口收到」⇒ **可能仍绿（假绿，未观察被污染状态）
  ⇒ MUST 补完整 W/B 或明确复位清理**，不得把「仍绿」当零扰动。

### 2.4 P0 形态门（已过 · 2026-12-09）

- 实测：`include/axi4/` 下 `class … __io(… ch_in<ch_bool> rst_n{"rst_n"}; …)` 探针跑 `input_port_registry.py check` ⇒
  **R2 红**（`__io` 根级 rst_n 归属到 wrapper 类、未登记）。⇒ 修法 = **登记 `{Wrapper}.rst_n` + R3 判别性用例**（非死结）。
- R2 只扫 `include/`；若 wrapper 落 `examples/`/`tests/` ⇒ 登记覆盖缺口（design.md）。

## 3. Acceptance（按行为定义 · oracle 补强后）

> 双后端 parity 对 ERR/复位**同源结构性失明** ⇒ **不构成 ERR 正确性证据**。正确性 = 手推逐拍表 + **mapped+unmapped+reset 的
> single-requester golden differential** + 枚举变异（**不**删 unmapped golden 对照）。

- [ ] **AC1 ERR 写（Full）**：AW 接受（`awready=1`）；收满 `len+1` 个 W（`remaining:=len`，末拍=`remaining==0`）；
      **末 W 握手后一拍**置 `bvalid`、`bresp=0b11`、`bid=awid`；`bvalid` 保持到 `bready`；写侧 `act` 到 **B 握手**才清；
      `wready` 收满前恒 1、收满后不再吃。断言无真实 slave 看到该写。
- [ ] **AC2 ERR 读（Full）**：AR 接受；`len+1` 拍 `rresp=0b11`、`rdata=0`、末拍 `rlast=1`（用 `remaining` 判，**禁用下游 `rlast`**）；
      `rready` 抖动下拍数/末拍稳定；读侧 `act` 到末拍 R 才清。
- [ ] **AC3 ERR（Lite）**：写/读各恰 1 拍 `bresp/rresp=0b11`（**不判** id/`rlast`——Lite 边界不可观测）。
- [ ] **AC4 不挂死**：每笔 `len + K` 拍（K=8）内响应；超预算 MUST 以断言失败（exit≠0）收场，非 ctest 超时。
- [ ] **AC5 隔离（写 + 读 · 双方向）**：m0 未映射写 `bready=0` 在途 ⇒ m1 未映射写仍 `len+K` 内响应；**且** m0 未映射读
      `rready=0` 在途 ⇒ m1 未映射读仍完成。
- [ ] **AC6 ERR 在途门控**：ERR 写未完成 ⇒ 该 master 第二笔 AW `awready=0`；ERR 读在途 ⇒ 第二笔 AR `arready=0`。
- [ ] **AC7 路由锁存**：AW 在未映射地址握手后改 `awaddr` ⇒ W 仍全由 ERR 收、B 仍 DECERR（**不**被转给真实 slave）。
- [ ] **AC8 载荷回零**：ERR 完成后 `bvalid=0,bresp=0,bid=0,rvalid=0,rdata=0,rid=0,rresp=0,rlast=0`（含 **`rid=0`**）。
- [ ] **AC9 复位**：`rst_n` 拉低 1 拍清空 `act/route(ERR)/ptr/err_*` **以及 mapped-fixes 的命令锁 `grant_lat/locked`**（`bvalid`/`rvalid` 不残留）；
      释放后 mapped+unmapped 各一笔完成、时序不含 +N；**复位后 `ptr`/仲裁回初值**（需已知争用顺序判）；覆盖复位与末 W/末 R **同沿**的优先级；
      **并加「AW/AR stall 中途复位 ⇒ 复位后不同 master/目标重新请求，不沿用陈旧 grant」判据**。
- [ ] **AC10 已映射零扰动（前置 = mapped-fixes 完成）**：V16/V1a（mapped）原样复跑逐拍全绿；空闲 0 拍；mapped `awready` 不变。
- [ ] **AC11 端口面**：wrapper `rst_n` 名字/位置/不参与前缀（V6）；结构体端口名 == 前缀+成员名。
- [ ] **AC12 护栏 + 复位证行为**：交付 wrapper 的 `rst_n` 登记 + R3 判别性用例；**对实际交付 wrapper 做中途复位测试**
      （不只测试专用 wrapper）；产品 `build` 显式传 `rst_n`（或显式 no-reset fixture 入口）。
- [ ] **AC13 负向失败形态**：必红变异——「提前清 `act`」「任一 R 拍即清读 `act`」「误用下游 `rlast`」「无握手也递减
      `remaining`」「握手后改用活 `awid/arid/awlen/arlen`」——均在有限 tick 内断言失败。
- [ ] **AC14 边界**：`len=0/1/15`；同 master 连续第二笔事务；B/R stall 下载荷与 `rlast` 稳定。
- [ ] **AC15 计数锚点（已定形）**：本 change 的行为判据走 `tests/fixtures/full_ic_skeleton/`（`run_all.sh` · **不进 ctest**，
      与 change A 切片一致的手写 trace 对比）⇒ **4 锚点 Δ=0**：`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` /
      `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` 均**不变**；**不新增** Catch2 target / dual-pair / `verilator_e2e` 标签。
- [ ] **AC16 golden differential（恢复 unmapped）**：Full/Lite 各自 **mapped + unmapped + rst_n** 的 single-requester
      逐拍/载荷精确 golden 对照；多 master 用契约判据（不复制 golden 全局阻塞）；手推表（`bvalid` 抬起拍 = 末 W 握手后一拍）。

## 4. Capabilities

- `axi-interconnect-error-responder`：未映射/`kErr` 自应答 DECERR（按协议拍数 + W beat 全收 + ID 回显 · **per-master 双方向隔离**），不挂死。
- `axi-interconnect-reset-window`：引擎复位与下游 slave 同窗口，复位后无陈旧路由且已映射零扰动（依赖 mapped-fixes）。
- `guard-struct-port-forms`：wrapper `rst_n` 登记 + R3 判别性用例（P0 门已证 R2 适用 class+`__io` 形态）。

## 5. Impact

- **改动面**：`include/axi4/stream_interconnect_s6.h`（per-master ERR + `rst_n` 参数）· 薄 wrapper（根级 `rst_n`）·
  新增测试（AC + golden differential，全部走 `tests/fixtures/full_ic_skeleton/` + `run_all.sh` ⇒ 四锚点 Δ=0）· registry 登记。
- **硬前置**：`stream-bus-composition-mapped-fixes-2026-12`（B1–B4）先于本 change。
- **风险**：ERR 新增时序状态 + per-master 交互；复位不同步死锁。靠 AC1–AC16 + 手推表 + golden differential + 变异。
- **不做**：切 `EngineMS` 后 `kErr` 段挂死（产品回归）、rst_n 通路被断。
- **回滚**：撤回 ERR/复位新分支 + 删新测试；mapped-fixes 独立可回滚。

## 6. metis 结论（1 轮 · 已处置）

metis 12 条已处置（rst_n 形态定死 = wrapper 根级 · ERR per-master · 拍数用 `len` · AC 去重 · V1b/V1b′ 移出 · 护栏降为
P0 门/AC12）。⚠ 其中「s2 会被打红」一条 **被 oracle 纠正**（s2 是 `Route1x2` 非 EngineMS）→ 见 §7 #1。

## 7. oracle 结论（1 轮 · REJECT · 逐条处置）

| # | oracle 发现 | 处置 |
|---|---|---|
| 1 | **s2 是 `Route1x2` 不是 EngineMS ⇒「s2必红」错** | ✅ §2.3 更正；真正未映射探针在 L2/L3 ⇒ 补完整 W/B 或复位清理，勿把「仍绿」当零扰动 |
| 2 | ERR 计数须 `remaining:=len`（否则 `awlen=15` 溢出） | ✅ §2.1 + AC1/AC2 |
| 3 | ERR 不推进任何真实 slave 指针（我原写「推进指针」未定义） | ✅ §2.1 明确不碰 `ptr[]/busy[]` |
| 4 | 写侧 `act` 到 B 握手才清 | ✅ AC1 |
| 5 | 读侧 per-master 隔离（我原只写侧） | ✅ AC5 双方向 |
| 6 | 恢复 unmapped/rst_n golden differential（我原写 golden 只 mapped，且与总则矛盾） | ✅ AC16 |
| 7 | 默认 `true` ≠ 复位安全（wrapper 驱动≠传进 build） | ✅ §2.2 + AC12（实际 wrapper 中途复位测试 + 显式传参） |
| 8 | change A 的 4 缺陷（B1–B4）使「已映射零扰动」不成立 | ✅ 拆到硬前置 `mapped-fixes`（§2.3） |
| 9 | spec 行号漂移（`:378/:214` → 现 Requirement 标题） | ✅ front-matter evidence 改用 Requirement 标题 |
| 10 | `skip_specs` 可保留（per-master 是实现形态） | ✅ 保留 skip_specs |
