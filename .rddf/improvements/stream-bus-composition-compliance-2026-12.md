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
  2026-12-09 由 builder 代登记；同日 planner 作 **metis 1 轮**（6 节/12 条全处置，见 §6）；同日 builder 跑 **P0 形态门**（§2.4 · R2 实测 `__io` 根级 rst_n 归属到 wrapper 类并判红 ⇒ 修法 = 登记 + 判别性用例）。**真正目标 = cutover 不得回退产品现有 DECERR/rst_n 行为**（differential vs golden）。硬前置：本项 MUST 完成于 `stream-bus-compose-full-soc-cutover` 之前。
created_at: 2026-12-09
evidence: >-
  openspec/changes/archive/2026-12-09-stream-bus-composition-2026-12/tasks.md（§6 遗留盘点）·
  docs/adr/ADR-087-stream-bus-composition.md（D4 第二表 · §2.5 不变量 #5 #7）·
  openspec/specs/axi-interconnect-routing/spec.md（:214 低有效复位 · :378 DECERR 自应答 · :551 未映射语义）·
  metis 1 轮（隐藏意图 = cutover differential · rst_n 形态非二选一 · ERR 须 per-master · s2 切片会打红）
---

# Improvement: 通用互连引擎的 spec 合规补齐（ERR/DECERR · 复位窗口 · 已映射零扰动）

- **Date drafted**: 2026-12-09 · **rev（metis 后）**: 2026-12-09
- **Drafted by**: builder（代登记）· revised by planner（metis 处置）
- **Status**: 📝 **draft · metis 1 轮已过**
- **来源**: change A（`stream-bus-composition-2026-12`）P4 收口盘点 + planner metis。

## 1. Why（背景与动机）

> **隐藏意图（metis · 必须写明）**：本项真正要兑现的是 **「cutover 换成 `EngineMS` 后，产品行为不得比现状更差
> （differential vs 现有 golden）」**，而非「引擎满足 spec」这一叙述。
> 证据：full SoC 的 `rv32i_full_soc_top.h:62-69` 把 7 段映射到 `kErr`、`:161` 用的是 `AxiInterconnect4x4`
> （其 ERR responder 已完整），一旦切 `EngineMS`，这些段**全部挂死 = 产品回归**。
> ⇒ ⇒ 验收口径定为「**同一激励集下产物行为不劣于现状**」，它会自动覆盖 rst_n 通路；仅写「引擎满足 spec」不覆盖。

现状 `EngineMS`（`include/axi4/stream_interconnect_s6.h`）**只实现已映射地址的路由**——未映射/`kErr`
地址**不路由也不发响应**，且引擎**无外部复位入口**。这违反：

1. **主 spec 独立 MUST**（`spec.md:378`「未映射地址 MUST 由互连自应答 DECERR **且不挂死**」）—— master 会永久挂死。
2. **ADR-087 §2.5 不变量 #5**（error responder：读出 `len+1` 拍 + 末拍 `rlast=1` + `rdata=0`；写入**收满
   `len+1` 个 W beat 后**才置 `bvalid` + `bresp=DECERR` + `bid` 回显 `awid`）—— 当前零实现。
3. **ADR-087 §2.5 不变量 #7 + `spec.md:214`「互连 MUST 提供低有效复位」**—— 引擎内部 `ch_reg` 无外部复位入口；
   V16/V1a 实测既有 `AxiInterconnect4x4` / `AxiLiteCrossbar` 均带 `ch_in<ch_bool> rst_n`，新引擎不带 ⇒
   切产品会**打断产品里已接好的 rst_n 通路**（这才是 rst_n 的真实风险，而非「引擎自身不能复位」）。

> **为什么独立 follow-up 而非塞回 change A**：ERR 是新增时序状态、复位是新增入口，与已收口的「引擎主体」正交；
> 塞回会破坏「12 切片全绿」基线。**⚠ 注意：本项落地后该基线本身要变**（见 §3 末尾 s2 重写）。

## 2. What Changes（变更范围 · 经 metis 收口）

### 2.1 复位：**唯一形态**（不是「二选一」· metis 结论）

- **`rst_n` 落点 = wrapper 的 `__io` 根级**：`ch_in<ch_bool> rst_n{"rst_n"};`（与母 improvement V6 的
  「钉死期望端口表 · `rst_n` 位置 + 不参与前缀」一致）；引擎**不是组件**（ADR-087 D5）⇒ **不存在「引擎接收
  rst_n 端口」这个选项**，真实写法 = `EngineMS::build(m, s, desc, ch_bool rst_n = ch_bool(true))`
  （**默认参数** ⇒ 12 个既有 fixture 无需改动）。
- 引擎内部把 `act` / `route` / `ptr` / ERR 状态寄存器的复位**并入**该 `rst_n`（`rst` 同步作用的 `ch_reg` 初值）。

### 2.2 ERR/DECERR：**per-master 状态 · 单一实现 · `len` 计数**

- **状态归属 = per-master**：`err_w_busy[i]` / `err_w_remaining[i]` / `err_w_id[i]` + 读侧 `err_r_*[i]`。
  **MUST NOT 复制 golden 的全局单例**（`axi_interconnect_4x4.h:374-375` 的 `err_w_can_accept` 门控**所有**未映射
  master ⇒ 一个 master 不撤 `bready` 会令其它 master 的未映射访问**永久被拒** ⇒ 对它们等于 `:378` 失守）。
- **拍数口径 = `awlen`/`arlen` 计数器**（与 golden 同；`LiteAdapter` 把 `len` 恒置 0 ⇒ **单一实现天然给出 Lite 1 拍**）。
  `wlast` 早到/缺失 MUST NOT 改变拍数（用 `len` 而非 `wlast` 终止）。
- 激活 / 释放 / 轮转：ERR 写事务**完成后**（`bready` 握手）才清 `act`、推进指针（与 `:126-131` 锁存路由同纪律）。

### 2.3 范围切分（metis P1-7）

- **本 follow-up = MUST-前置 cutover 的最小集**：ERR + 复位 + 已映射零扰动 + 护栏处置 + 锚点。
- **移出**：`V1b / V1b′`（EngineMS 层轮转 / 反固定优先）—— 价值与 S3（命令平面轮转）+ S5 重叠、成本最高、
  liveness 断言最易写成「抄仿真」。**登记为可选 backlog**（复用仓内 `Axi4Slave` 作从模型 + 纯性质断言时再做）。
- `V3 / V11 / V17` 不作独立编号，**降为「编号 → AC」映射表**（见 §3 末）。

### 2.4 P0 形态门（**已过 · 2026-12-09 · 机判**）

- **实测**：在 `include/axi4/` 放一个 `class P0GateProbe : public ch::Component { __io(… ch_in<ch_bool> rst_n{"rst_n"}; …) }`
  后跑 `python3 scripts/lib/input_port_registry.py check` ⇒ **R2 红**：
  `组件「P0GateProbe」（include/axi4/_p0gate_probe.h:7）声明了永久复位类端口 rst_n，但未登记`。
  删除探针后复绿（21 条登记）。
- **结论**：`port_owners` 的花括号栈把 `__io(... rst_n{"rst_n"})` **正确归属到 wrapper 类**（不是结构体本身）⇒
  metis 的「struct-owner 无解」**不适用于实际交付形态**（class + `__io`；那只对「裸 `struct SP { ch_in<ch_bool> rst_n; }`」成立）。
  ⇒ ⇒ **修法是标准的「新组件带必需 rst_n」onboarding**：登记 `{Wrapper}.rst_n` + R3 判别性用例（实例化 + 驱动 rst_n），
  **不是决策死结**。
- **注意**：R2 只扫 `include/**/*.h` ⇒ 若 wrapper 落在 `examples/` / `tests/`（如切片 wrapper），R2 不覆盖 ⇒ 需在
  AC12 里**显式**说明「wrapper 落点决定是否登记」。本 follow-up 的交付 wrapper 预期落 `include/axi4/`（与既有互连同），故走登记。

## 3. Acceptance（按行为定义 · 去重 · V 编号见映射表）

> **双后端总则（metis P1-8 收口）**：双后端 parity 对 ERR/复位这类**同源**缺陷**结构性失明**
> （根 `AGENTS.md` ANTI-PATTERNS）⇒ **双后端不构成 ERR 正确性证据**；正确性靠「**手推逐拍表** +
> golden 的**单请求者**未映射对照 + 枚举变异」三件套。fixtures 为 interpreter-only 手写 harness（如 V1a/V16 是 trace 比对）。

- [ ] **AC1 ERR 写（Full）**：AW 被接受（`awready=1`）；**收满 `len+1` 个 W beat 后**置 `bvalid`、`bresp=0b11`、
      `bid=awid`；`bvalid` **寄存器保持到 `bready`**。`bvalid` 抬起拍 = **末 W 握手之后一拍**（按寄存器语义手推）。
      `wready` 在收满前连续为 1，收满后不再吃多余 W。断言**无真实 slave** 看到该写。
- [ ] **AC2 ERR 读（Full）**：AR 被接受；回 **`len+1` 拍** `rresp=0b11`、`rdata=0`、**末拍 `rlast=1`**（用 `len`
      计数判末拍，**不得**依赖下游 `rlast`——LiteAdapter 恒置 1）。`rready` 抖动下拍数与 `rlast` 位置仍正确。
- [ ] **AC3 ERR（Lite）**：写/读各 **恰 1 拍** `bresp`/`rresp=0b11`。⚠ Lite 端口面**无 `rid`/`bid`/`rlast`**、
      adapter 把 id 恒置 0、`rlast` 恒 1 ⇒ **不判** id 回显/`rlast`（不可观测、恒真、不可能变红）。
- [ ] **AC4 不挂死**：每笔 ERR 事务在 **`len + K` 拍**（K 写死 = 8）预算内收到响应；**超预算 MUST 以断言失败
      （exit≠0）收场，不得以 ctest 超时挂死**。变异「不发响应」（= 当前实现）必红。
- [ ] **AC5 ERR 隔离（per-master 的反向判据）**：m0 未映射写 `bready` 恒 0 在途时，m1 的未映射访问仍须在
      `len+K` 内拿到响应。**这条是「不得复制 golden 全局单例」的机械判据**。
- [ ] **AC6 ERR 在途门控**：ERR 写未完成时该 master 第二笔 AW ⇒ `awready=0`；ERR 读在途时第二笔 AR ⇒ `arready=0`
      （与 V4 同型，ERR 通道此前零覆盖）。
- [ ] **AC7 ERR 路由锁存（防静默数据损坏）**：AW 在未映射地址握手后把 `awaddr` 改成已映射地址 ⇒ W 仍**全部由
      ERR 路径收取**、B 仍是 DECERR（否则 W 被当已映射转发给真实 slave = spec `:126-131` 的 ERR 版）。
- [ ] **AC8 响应载荷回零**：ERR 完成后 `m.bvalid=0`、`bresp/bid=0`、`rvalid=0`、`rdata/rresp/rlast=0`（V5 的 ERR 版）。
- [ ] **AC9 复位清除 + 复位后可用**：`rst_n` 拉低 1 拍即清空 `act/route/ptr/ERR` 状态（`bvalid`/`rvalid` 不残留）；
      释放后 **mapped 与 unmapped 各一笔**都能完成，且时序与复位前一致（不含 +N 拍）。覆盖复位落点：W 半途 /
      `err_w_valid=1` 且 `bready` 未来 / R 半途。
- [ ] **AC10 已映射路径零扰动（metis 补 · 最易破的既有承诺）**：V16 / V1a（mapped）**原样复跑**逐拍逐字节全绿；
      空闲态 AW/AR 仍**组合 0 拍**；`m0.awready` 的 mapped 路径不变（**不含 +1 拍**）。
- [ ] **AC11 端口面口径**：wrapper 的 `rst_n` 名字/位置/不参与前缀按 V6；结构体形态端口名 == `前缀 + 成员名`。
- [ ] **AC12 护栏处置（P0 门已过 ⇒ 决为「登记 + 判别性用例」）**：交付 wrapper（`include/axi4/` · `__io` 根级 `rst_n`）
      须登记进 `.rddf/checks/input-port-required-registry.md`（`{Wrapper}.rst_n` 行），并提供 R3 判别性用例
      （实例化 wrapper + 驱动 `rst_n`）；`verify_rst_n_wiring.sh` R1/R2/R3 随之通过。⚠ 若最终 wrapper 落 `examples/`/`tests/`
      （R2 不扫）⇒ 在 design.md 显式登记「覆盖缺口」而非假装有护栏。**`verify_port_naming` / `verify_input_port_additions`
      已支持 struct/类形态（change A 的 P1 已闭）**，无需再扩。
- [ ] **AC13 负向失败形态**：每个「必红」变异在**有限 tick 内以断言失败退出**（exit≠0），不得以超时收场。
- [ ] **AC14 计数锚点给期望值**：点名新 ctest target 名与 `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` /
      `DUAL_BACKEND_PARITY_*` 的**增量**（不是「按实测更新」）；若走 fixtures（不进 ctest）则锚点不变并写明。
- [ ] **AC15 oracle（手推表）**：给出 tick × 端口 × 期望值的逐拍表；golden（4×4/crossbar）**只用于 mapped 对照**；
      ERR 期望值 MUST 手推（禁抄仿真）。

**⚠ 既有基线的诚实口径（metis · 正面答案）**：本项落地后 **`s2_route_1x2.cpp` 会打红** ——
其 `:73-76` 在未映射 `0x5000` 打一拍（`awvalid` 保持到 `:89`）并假定 DUT 忽略，`:82` 再断言同一 master 的
mapped `awready==1`、`:94-97` 断言 s0 的 B。加 ERR 后该 AW **真握手**（`act=1` 进入 ERR 写，而 `wvalid` 从未抬起
⇒ `act` 永不清）⇒ `:82`/`:94-97` 必红。
⇒ ⇒ 正确承诺 = 「**12 切片中 11 片零改动，`s2` 按 ERR 重写**（先 `awvalid=0` 或改成完整 ERR 事务）」。
其余切片安全：L2/L3 只断言「无从口收到」（加 ERR 不变），V16/V1a 只跑 mapped。

**V 编号映射**：V3 → AC2+AC3 · V11 → AC1 · V17 → AC9（V1b/V1b′ 已移出，见 §2.3）。

## 4. Capabilities（能力面）

- `axi-interconnect-error-responder`：未映射/`kErr` 访问由互连自应答 DECERR（按协议拍数 + W beat 全收 + ID 回显 · per-master 隔离），不挂死。
- `axi-interconnect-reset-window`：引擎复位与下游 slave 同窗口，复位后无陈旧路由且已映射零扰动。
- `guard-struct-port-forms`：端口结构体（D3）形态的 `rst_n` 判定 —— **按 §2.4 P0 门结果决定是否需要新登记单位**。

## 5. Impact（影响面）

- **改动面**：`include/axi4/stream_interconnect_s6.h`（per-master ERR 状态机 + `rst_n` 参数/复位并入）·
  薄 wrapper（根级 `rst_n`）· `tests/fixtures/full_ic_skeleton/s2_route_1x2.cpp`（按 ERR 重写）· 新增测试源（AC
  判据 · 视 ctest/fixtures 归属决定锚点）· `scripts/lib/input_port_registry.py` + `verify_rst_n_wiring.sh`（**仅当 P0 门判红**）。
- **风险**：中 —— ERR 是新增时序状态（`bvalid` 保持、读 `len+1` 拍流式、per-master 隔离），易把「全局单例」抄进来；
  复位不同步 ⇒ 死锁。靠 AC1–AC15 + 手推表 + 变异。
- **真实收益**：解锁 cutover 且**产品行为不少于现状**（`kErr` 段不挂死、rst_n 通路不被打断）。
- **回滚**：`build(..., rst_n = default true)` 默认参数保既有 fixture 零改动；撤回新分支 + 删新测试即可。
- **backlog（移出）**：`V1b / V1b′`（EngineMS 层轮转 · 复用 `Axi4Slave` + 纯性质断言时再做）。
- **不做的话**：切 `EngineMS` 后 full SoC 的 7 个 `kErr` 段**全部挂死**（产品回归）、rst_n 通路被断、D3 形态 rst_n 判定无护栏。

## 6. metis 结论（gap 分析 · 1 轮 · 已逐条处置）

| # | metis 关键发现 | 处置 |
|---|---|---|
| 1 | 隐藏意图 = cutover differential，非「引擎满足 spec」 | ✅ §1 写明；验收口径改「行为不劣于现状」 |
| 2 | rst_n 不是「引擎端口 vs wrapper 策略」二选一（引擎非组件） | ✅ §2.1 定死 wrapper 根级 + `build` 默认参数 |
| 3 | ERR 须 **per-master**，不得抄 golden 全局单例（隔离性） | ✅ §2.2 + AC5（隔离反向判据） |
| 4 | 拍数口径未定 ⇒ 用 `len` 计数（Lite `len≡0` 天然兼容） | ✅ §2.2 + AC1/AC2 |
| 5 | AC3 Lite 不可实现（无 `rid/bid/rlast`） | ✅ AC3 收窄为 `bresp/rresp=0b11` + 恰 1 拍 |
| 6 | AC 内部重复（AC1≡V11 / AC2≡V3 / AC5≡V17） | ✅ 按行为重定义 + V 编号降为映射表（§3 末） |
| 7 | AC6（护栏归属）是投机泛化；`__io` 是宏、既有组件不受影响；`(component,port)` 模型对 struct-owner 无解 | ✅ **P0 形态门已实跑（2026-12-09）**：`R2` 把 `__io` 根级 `rst_n` 正确归属到 wrapper **类**并判未登记红 ⇒ 修法 = 登记 + R3 判别性用例（非死结）；struct-owner 无解只对「裸 struct 成员」成立，非实际形态 |
| 8 | 「状态机式 slave 模型」重复造轮子（仓内有 `Axi4Slave`） | ✅ V1b/V1b′ 移出（§2.3，复用 `Axi4Slave` 再做） |
| 9 | `s2_route_1x2.cpp` 会被打红 ⇒「12 切片零回归」按字面不成立 | ✅ §3 末改写为「11 片零改动 + s2 重写」 |
| 10 | 缺「已映射零扰动 / ERR 隔离 / 在途门控 / 路由锁存 / 载荷回零 / 复位语义 / 负向失败形态 / 锚点 / 手推表」AC | ✅ AC5–AC10、AC13–AC15 补入 |
| 11 | 「~50 行照抄 4×4」误导（per-master 无 route 索引、与 `busy[]`/`ptr[]` 交互） | ✅ §5 改「范围估计 + 点名新增状态」 |
| 12 | AC9（cutover 硬前置）不是本 change 可判对象 | ✅ 从 AC 挪到 §5 依赖（cutover 草案出现该 change 名 + 「硬前置」token） |
