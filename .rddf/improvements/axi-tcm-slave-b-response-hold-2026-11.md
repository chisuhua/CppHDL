---
name: axi-tcm-slave-b-response-hold-2026-11
priority: P0
phase: phase-6
category: axi4
type: bugfix
状态: implemented
进度: '**2026-12-01 已完成并归档**：1 批落地（C-B1′）· 验收 **PASS**（AC1–AC11 全过 · 轮次 1/3）·
  归档为 `2026-12-01-axi-tcm-slave-b-response-hold-2026-11`（delta **合并进主 spec** `axi4-full-slave-burst` · +1 requirement）。
  证据：两处代码改动（`b_valid` 保持寄存器 + `aw_ready` 的 `!b_valid` 门控）· 双后端用例（44 断言）·
  新护栏 `scripts/verify_tcm_axi_slave_bvalid.sh`（3 判据 + 自检）· mini 线/产物级回归全绿。
  硬前置 = 无。'
主题: 已知功能缺口清零
依赖: ADR-084（D3）· ADR-078 D11/D12 · capability `axi4-full-slave-burst`
来源: ADR-084 审稿（oracle 第 1 轮）挖出的**既有缺陷** —— `TcmAxiSlave.bvalid` 是**组合单拍脉冲**
  （同时违反本仓 `include/axi4/AGENTS.md` ANTI-PATTERNS 的既有禁令）
生成时间: 2026-11-30
evidence: test:tests/test_tcm_axi_slave.cpp
roadmap_ref:
  project_id: 已知功能缺口清零
  phase: phase-6
---

# Improvement: `TcmAxiSlave` 的**写响应保持**（B 通道合规修复 · D-4′ 的硬前置）

**主题**: 已知功能缺口清零

- **Status**: ✅ **已完成并归档**（2026-12-01 · change `axi-tcm-slave-b-response-hold-2026-11` 的 C-B1′ 一批落地
  ⇒ ⇒ verifier 验收 **PASS**（AC1–AC11 全过 · 轮次 1/3）⇒ ⇒ 归档为
  `openspec/changes/archive/2026-12-01-axi-tcm-slave-b-response-hold-2026-11`；delta **合并进主 spec**
  `axi4-full-slave-burst`（**+1 requirement**）⇒ ⇒ **无残余工作**（`rst_n` 缺口归 **C-B3**，不是本项））

---

## 架构依据

- **权威 = ADR-084**（`docs/adr/ADR-084-d4prime-i-tcm-port-sharing.md` · **Accepted** 2026-11-30）的 **D3**
  —— 本项是 I-TCM 从口共享（**B**：2:1 单事务串行 mux）的**硬前置批**。
- **ADR-084 D2** 已把 mux 的 grant 释放条件写死为「写 = **`bvalid & bready`**」⇒ ⇒ **slave 侧 `bvalid` 的形态
  直接决定 mux 的时序推导** ⇒ 本项 MUST 钉死实现形态（见 What Changes）。
- 上游：ADR-078 **D11**（部分取代后仍保留「DMA 目标 = I-TCM」）· **D12**（DMA 行为测试 MUST 先补）。
- 审稿记录 = `.rddf/reviews/ADR-084-d4prime-i-tcm-port-sharing.md`。

---

## Why

**缺陷（代码事实，已复核）**

| # | 事实 | 证据 |
|---|---|---|
| ① | `bvalid <<= w_active & w_fire & w_last` ⇒ **组合单拍脉冲**；下一拍 `w_active` 已清零 ⇒ 不保持 | `include/axi4/tcm_axi_slave.h:155-156,178` |
| ② | ⚠️ 该形态**已被本仓明文禁止**（不是「新契约」）：「**Combinational BVALID/RVALID**: Do NOT drive `bvalid`/`rvalid` from a combinational handshake … MUST hold until BREADY」 | `include/axi4/AGENTS.md` §ANTI-PATTERNS |
| ③ | `AxiDma.bready = is_wr_resp` ⇒ 在 `w_last` 握手**之后一拍**才置起 | `include/axi4/peripherals/axi_dma.h:135-146,168` |
| ④ | ⇒ ②③ 组合 ⇒ **任何未来的 DMA 写 I-TCM 都会死锁**（⚠️ 该路径**从未装配** ⇒ 当前**无**在跑路径受影响）| 推论 |
| ⑤ | ⚠️ **「恒 `bready=1` 掩盖」是表象**；真因 = **B 通道从未被观测**：`d_cache_sync.h` **声明了** `b_resp`/`b_valid`（`:129-130`）却**从不读**，`tests/test_tcm_axi_slave.cpp` 也**从不断言 `bvalid`**（`:146` 只置 `bready=1`）| 同左 |

⇒ ⇒ **为什么要修**：ADR-084 裁决后「DMA 装载镜像进 I-TCM」是**已签批**路径 ⇒ 不修则装上即死锁，
且现有测试**结构性看不见**（无人观测 B 通道）。

---

## What Changes

| 面 | 内容 |
|---|---|
| **修复（1 个文件 · 2 处）** | `include/axi4/tcm_axi_slave.h`：① **新增 `b_valid` 寄存器**（置位 = 最后一拍 W **被接受**；清除 = `b_valid & bready`；**置 1 优先于清 0**）；② **`aw_ready` 增加 `!b_valid` 门控**（写方向单 outstanding **跨 B 握手**）。<br>⚠️ **形态 MUST = 寄存器形态**（与 `axi4_full.h:286-288` / `axi4_lite_slave.h:201-203` 同形）：B 在最后一拍 W 的**下一拍**拉高 —— 与 `AxiDma` 的 `bready` 相位**天然对齐**（`is_wr_resp` 自 N+1 起为 1）。 |
| **spec 载体** | **`openspec/specs/axi4-full-slave-burst/spec.md`**（**ADDED** 一条新 Requirement）<br>⚠️ **不进 `axi-slave-conformance`** —— 该 capability 的 Purpose 明文把 `Axi4Slave`（Full）**转交本 capability**；进去就等于改它自己的适用对象（那需要另一次 Purpose 载体型 change，先例 C-A1′）。<br>⚠️ **不可用 MODIFIED**：MODIFIED 要求标题与主 spec 逐字一致（`docs/developer_guide/openspec-specs-guide.md` 规则 3），而现有那条是 **Lite 专属**（`busy`/`aw_done`/`b_valid`/`r_valid` + 4 寄存器窗口 + `rst_n`）⇒ `TcmAxiSlave` 一条都不满足。 |
| **测试（1 个文件）** | `tests/test_tcm_axi_slave.cpp`：补 AC-A…AC-G 的用例（含「`bready` 延迟 1–2 拍」与「B 握手计数 == 1」）；保留恒 `bready=1` 用例作对照。|
| **锚点** | `CTEST_TOTAL` **不变**（复用既有 target）；⚠️ **`DUAL_BACKEND_PARITY_PAIRS` +1**（新增 `DUAL_BACKEND_TEST_PAIR(` 调用）⇒ 根 `AGENTS.md` 该锚点 MUST 同步；`VERILATOR_E2E_TOTAL` 若打标签同步。|
| **文档/登记** | `include/axi4/AGENTS.md` 的 STRUCTURE/KEY FILES **补 `tcm_axi_slave.h`**（当前零条目）· `.rddf/checks/public-api-surface.md` 的「行为变更」节加一行（引 `ADR-084`）· `docs/CHANGELOG.md` 一行。|
| **护栏** | 新增机械护栏：**`TcmAxiSlave` MUST NOT 组合驱动 `bvalid`**（+ 反向自证：投毒成组合 ⇒ 必红）⇒ 同步 `.rddf/checks/guard-reachability.md`（`--render`）与 `ci.yml` 双向 1:1。|
| **⛔ 禁止项（越界即返工）** | ① 不改 `d_cache_sync.h`（:129-130/:314）② 不改 `axi_dma.h:168` ③ **不给 `TcmAxiSlave` 加 `rst_n`**（公开端口面变更 ⇒ 另立项）④ 不加 ID 路由 / burst 长度校验（ADR-084 已否决 A 案）⑤ **不重基线** mini 线 golden（漂移须先如实登记再交用户裁）⑥ 不改读侧 `r_pending`（已是保持形态）|

---

## Acceptance

- [ ] **AC1（保持本体）**：`bready` 连续为 0 的 K 拍（K ≥ 2）内**每拍**断言 `bvalid == 1`。⚠️ 观测点 = tick 边沿后；
      循环 MUST **有界**（超时显式 FAIL，禁挂死 —— 先例：`examples-rtl-expectations.md:878` 的 M5）。
- [ ] **AC2（撤销时机 + 恰好一个 B）**：`bready` 拉高后**下一拍** `bvalid == 0`；同一笔写**B 握手计数 == 1**。
- [ ] **AC3（写方向单 outstanding）**：`bvalid == 1` 期间 `aw_ready == 0`，且 `bid` 逐拍不变
      —— ⇒ 抓「只改 bvalid、不改 aw_ready」这个最高概率的实现走偏。
- [ ] **AC4（`bresp` 稳定 + 禁 early-BVALID）**：保持期 `bresp` 恒 OKAY；`bvalid` MUST NOT 在 W 收完前拉高
      （测试 DUT wrapper 补 `bresp`/`bid` 探针端口，**仅测试文件**，不动公开面）。
- [ ] **AC5（DMA 相位兼容）**：构造「`bready` 在 `w_last` 后**一拍**才拉高」的写事务 ⇒ 握手成功、`bresp` 正确
      （修复前**必红**）。⚠️ 载体 = TB 代理（**不是**真 `AxiDma` 端到端 —— 后者零行为覆盖，成本另计；真端到端归 ADR-078 D12）。
- [ ] **AC6（spec 门）**：delta = **ADDED** 进 `axi4-full-slave-burst`；门 = `scripts/verify_openspec_delta.sh`（R1–R4）+
      `openspec validate --specs`（**非 strict**）不新增红项。⚠️ **不是** CI 门、**不是** strict。
- [ ] **AC7（锚点）**：`CTEST_TOTAL` 不变 · `DUAL_BACKEND_PARITY_PAIRS` **+1** 且根 `AGENTS.md` 已同步 ·
      `verify_test_counts.sh` / `verify_dual_backend_parity.sh` 绿。
- [ ] **AC8（mini 线回归 · 不用 `ctest -LE perf`）**：`ctest -R test_rv32i_soc_dual_parity`（`store_cycles == 5u` 是金丝雀）·
      `build/examples/riscv-mini/tb_rv32i_soc` · `bash scripts/rv32i_rtl_sim_env.sh` · `scripts/verify_rv32i_official_rtl.sh`。
      ⚠️ **perf 基准不装配 `Rv32iCoreTop` ⇒ `ctest -LE perf` 对本项近乎空转**，不能当回归证据。
- [ ] **AC9（判别力自证 · 含重建）**：变异 ①逐字恢复原始写法 `io().bvalid <<= w_active & w_fire & io().w_last;`
      ②去掉 `aw_ready` 的 `!b_valid` 门控 ⇒ ⇒ 各自 **AC1/AC2/AC3 必红**。
      ⚠️ 每条变异 MUST 先确认可编译、**MUST 全量重建后**再跑（`ctest` 不自动重建 ⇒ 假绿）、还原后重建复绿；无效变异如实登记。
- [ ] **AC10（护栏）**：新护栏锁「组合驱动 `bvalid` ⇒ 红」；`verify_guard_reachability.sh` 绿（登记表双向 1:1）。
- [ ] **AC11（诚实边界）**：如实登记两条 —— ① `TcmAxiSlave` **无 `rst_n`** ⇒ 保持态只能被框架 `default_reset` 清除
      （与 ADR-084 §2.2「与下游 slave 同窗口复位」对不上 ⇒ 登记为 C-B3 的前置缺口；`w_active`/`r_active` 同样无 `rst_n`，属既有边界）；
      ② mini 线 D 路径（`rv32i_core_top.h:186`）的 **store 拍位可能漂移 1 拍**（`!b_valid` 门控后下一笔 AW 晚一拍）
      ⇒ **实测后如实登记**；若 `store_cycles` 变化 ⇒ **停批交用户裁**，**MUST NOT** 重基线掩盖。

---

## Capabilities

| capability | 变更 |
|---|---|
| **`axi4-full-slave-burst`** | **ADDED**：新增「AXI4 Full slave 的写响应 MUST 保持到 BREADY」Requirement（TcmAxiSlave 为其一实现）|

⚠️ **不动** `axi-slave-conformance`（其 Purpose 明文限定 Lite）· **不新增** capability。

---

## Impact

| 面 | 影响 |
|---|---|
| 公开 API / 端口面 | **逐字不变**（不加 `rst_n`、不加 ID）|
| 运行期行为（三条，可核） | ① B 响应：**最后一拍 W 同拍脉冲** → **下一拍拉高并保持到 `bready`**；② 恒 `bready=1` 的消费方**感知 B 晚 1 拍**；③ 因 `!b_valid` 门控，**下一次 AW 的接受窗口后移 1 拍** |
| mini 线 D 路径 | ③ 可能让 store 拍位漂移（AC11② 实测项）；`store_cycles == 5u` 是金丝雀 |
| 读侧 | **零改动**（`r_pending` 已是保持形态）|
| 锚点 | `CTEST_TOTAL` 不变 · `DUAL_BACKEND_PARITY_PAIRS` +1 · `VERILATOR_E2E_TOTAL` 视标签 |
| 下游 | 无破坏面（端口面不变；对恒 `bready=1` 的消费方仅 B 相位后移 1 拍，语义不变）|
| 与其它项 | **C-B3 的硬前置**；与 ADR-078 **D12**（DMA 行为测试）同批更省 |

---

## metis 结论

**第 1 轮（2026-11-30）· 已闭** —— 14 条 finding 的处置：

| # | metis finding | 处置 |
|---|---|---|
| 1 | 真实目标 = 让 C-B3 可装配，不是「bvalid 变电平」| §Why 已改口径（「任何**未来的** DMA 写 I-TCM」）|
| 2 | 仓内 `include/axi4/AGENTS.md` **已明文禁止**组合 `bvalid`｜Why 事实 ② 已引；`type: bugfix` 据此正当 |
| 3 | 「恒 `bready=1` 掩盖」表述不准，真因 = **B 通道从未被观测** | Why 事实 ⑤ 已重写 |
| 4 | **必须同时改 `aw_ready`**（否则新 AW 插进未取的 B ⇒ 响应丢失 + `bid` 变化）| What Changes 第 ② 处 + **AC3** |
| 5 | 形态 R vs H 的歧义 | 钉死 **形态 R（寄存器）** + 理由（与 `AxiDma` 相位对齐）|
| 6 | 「逐拍等价」不可判定 | Impact 改为三条可核行为 |
| 7 | AC4 锚点不全（`DUAL_BACKEND_PARITY_PAIRS` +1）| **AC7** |
| 8 | AC3 用错门（strict validate 不在 CI）| **AC6** 改为 `verify_openspec_delta.sh` + 非 strict |
| 9 | capability 归属与 Purpose 冲突 | **Capabilities** 改 `axi4-full-slave-burst`（ADDED）|
| 10 | `ctest -LE perf` 对本项空转 | **AC8** 换 mini 线/产物级四条命令 |
| 11 | 缺 AC-A…AC-H | 已并入 **AC1–AC5 / AC9** |
| 12 | AI slop 禁止项 | 表格「⛔ 禁止项」6 条 |
| 13 | `rst_n` 缺失属既有边界，须登记 | **AC11①** |
| 14 | 「DMA 兼容」载体未定义 | **AC5** 明确 = TB 代理（真端到端归 D12）|
