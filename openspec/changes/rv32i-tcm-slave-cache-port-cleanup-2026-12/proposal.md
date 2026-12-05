# Proposal: TCM 从口与 D-L1 的**死端口 / 并发窗口**收口（C-B5a 残余 R1–R3）

> **母 improvement**：`.rddf/improvements/rv32i-soc-platform-2026-11.md`（残余项② 的同族 · 库层残差）
> **来源**：C-B5a 的 `design.md §9.1` **R1 / R2 / R3**（库层既有缺陷 · **改路径前后同型** ⇒ ⇒ 无回归）
> **性质**：**库层公开 API 变更**（R2 / R3 删端口）⇒ ⇒ MUST 走「移除 / 改名登记」
>   （`.rddf/checks/public-api-surface.md` + `docs/CHANGELOG.md`）⇒ ⇒ 由**架构面审稿**兜底
> **前置**：C-B5a ✅ 已归档（2026-12-03）

## Why

三条都是**「改路径前后同型」的库层既有缺陷** ⇒ ⇒ 本批**不是**回归修复，而是**清理**：

| # | 缺陷 | 位置 | 后果 |
|---|---|---|---|
| **R1** | `TcmAxiSlave` 的 **AR / W 并发窗口**：一笔 AR 落在「AW 已握手、W beat 未到」的窗口 ⇒ `r_active` 置位 ⇒ 后续 W beat 被 `!r_active` 门控**全部丢弃** | `include/axi4/tcm_axi_slave.h:117`（`ar_ready` **不看** `w_active`）+ `:186`（`tcm_wr_valid` 被 `!r_active` 门控）| **写入静默丢失**（且 B 仍回 OKAY）；`w_active` 按 `w_fire` 清零 ⇒ ⇒ **实测不死锁**（立项时的「永久卡死」已证伪）|
| **R2** | `TcmAxiSlave::tcm_ready` 是**死输入**（声明了但模块内**零读取点**）| `include/axi4/tcm_axi_slave.h:96` | 「装载期 AXI 写被背压」这个**机制不成立** ⇒ ⇒ 真实语义 = 装载的地址/数据选通赢 ⇒ ⇒ 装载期的 AXI 写被**吞掉** |
| **R3** | `DCacheSync` 的 `b_resp` / `b_valid` / `b_ready` 是**死端口** | `include/cpu/cache/d_cache_sync.h:129-131`（`b_ready` 恒真）| D-L1 是 write-through ⇒ **B 通道在核边界被丢弃** ⇒ ⇒ 留着它 ⇒ 下游按「D-L1 会等写响应」接线会踩坑 |

⇒ ⇒ 三条的共同形状 = **「契约面上存在、语义上不存在」** ⇒ ⇒ 这正是 Zero-Debt「死代码不留」的判定面
⇒ ⇒ 且 R2 / R3 属**公开 API** ⇒ ⇒ MUST 走移除登记（下游跨仓看不见仓内 grep）。

⚠️ **R1 的可达性**：C-B5a 的判据（U7）在本负载下**测不到**（D-L1 write-through + 互连串行化 ⇒
AR 与 AW/W 的相对时序被拉开）⇒ ⇒ **R1 目前是潜伏缺陷** ⇒ ⇒ 本批 MUST 用**库层级构造**来测
（直接在 `TcmAxiSlave` 上构造那个窗口）⇒ ⇒ **不能**靠 SoC 级端到端「碰巧不触发」。

## What Changes

1. **R1 修复**：让 `TcmAxiSlave` 在「W 在途」时**不接 AR**（或等价地不丢 W beat）⇒ ⇒ 候选对比见
   `design.md` §3 ⇒ ⇒ **修法 MUST 保单端口内存语义**（读与写不得同时打同一块 `ch_mem`）；
2. **R1 回归判据**：`tests/test_tcm_axi_slave.cpp` 新增「构造 AR/W 并发窗口 ⇒ 不丢 W beat ⇒
   从口不死锁」用例（**手推**期望值）+ 变异（还原缺陷 ⇒ 转红）；
3. **R2 清理**：`tcm_ready` **移除**（或改为有真实语义的端口 ⇒ 见 design §3）⇒ ⇒ 移除登记 +
   CHANGELOG + 零消费者核对；
4. **R3 清理**：`DCacheSync` 的三个 B 通道端口**移除** ⇒ ⇒ 同上；
5. **影响面核对**：两个组件都在**核内** ⇒ ⇒ 核的产品端口面 **117 不变**（R3 的 B 通道在核边界被丢弃
   ⇒ ⇒ 不是核端口）⇒ ⇒ 但**实例化点**与**测试**MUST 同步改。

## Out of Scope

- **互连 / SoC 装配 / 窗口表**（本批只碰库层两个组件）；
- **写回通道的引入**（若将来 D-L1 改成 write-back ⇒ ⇒ B 通道就**不再是死端口** ⇒ ⇒ 那是另一个 change）；
- **任何 ADR 决策**（本批不改决策面 ⇒ ⇒ 若 R3 的清理被判定为「改变 D-L1 的对外语义」⇒ ⇒ 交 architect）。

> **登记形态先例（可直接复用）**：C-B5a 的 a3 批已走过一遍「移除 / 改名登记」的完整形态 ⇒ ⇒
> `public-api-surface.md` 的「已移除 / 已改名的公开符号」节 + `.rddf/checks/public-api-removals.tsv`
> 的**机械探针** + `scripts/verify_public_api_visibility.sh` 的**两个棘轮锚点**
> （`EXPECTED_PROBES` / `EXPECTED_REMOVAL_ROWS`）⇒ ⇒ 本批 MUST 沿用该形态 ⇒ ⇒ 且
> **新增登记 MUST 自行把护栏推红一次**（棘轮的有效性证据）。
> ⚠️ **与 ADR-085 无关**（那是护栏预算口径）⇒ ⇒ 本批**不引用** ADR-085。

## 验收标准

- [ ] **AC1（R1 修复 · 可判）** MUST 存在**库层级**用例构造「AW 已握手、W beat 未到」窗口并发起 AR
  ⇒ ⇒ 断言：W beat MUST **不被丢弃**（写入 MUST 生效）⇒ ⇒ 且从口 MUST **不死锁**（后续事务可继续）
  ⇒ ⇒ ⚠️ **「不死锁」是附加不变量、无判别力**（缺陷形态也满足）⇒ ⇒ **判别判据 = 写入生效（读回哨兵）**
- [ ] **AC2（R1 变异必红）** 把修复还原为缺陷形态 ⇒ ⇒ AC1 的用例 MUST **转红** ⇒ ⇒ 还原 + 重建 ⇒ 复绿
- [ ] **AC3（R2 清理 · 公开面）** `tcm_ready` MUST 被**移除**，或 MUST 有**真实语义**并被**驱动**
  ⇒ ⇒ 若移除 ⇒ ⇒ `.rddf/checks/public-api-surface.md` 的「已移除 / 已改名的公开符号」MUST 有该行
  + `docs/CHANGELOG.md` MUST 有对应条目 ⇒ ⇒ 机械探针 MUST 覆盖（`removed` / `re` 型）
  ⇒ ⇒ 护栏锚点（`EXPECTED_PROBES` / `EXPECTED_REMOVAL_ROWS`）MUST 同批重算
- [ ] **AC4（R3 清理 · 公开面）** `DCacheSync` 的 `b_resp` / `b_valid` / `b_ready` MUST 被**移除**
  ⇒ ⇒ 同 AC3 的登记与探针要求 ⇒ ⇒ **核的产品端口面 MUST 逐字不变（117）**
- [ ] **AC5（零回归）** 既有判据 MUST 逐字仍绿（`test_cache_sync` · `test_cache_pipeline_integration` ·
  `riscv_mini_cache_smoke` · 核级三条 · `test_dma_boot`）⇒ ⇒ 双后端覆盖 MUST **不缩面**
  ⇒ ⇒ **锚点期望值（本批终态）**：`CTEST_TOTAL` = lib 289 / mini 2 / full 6 · `VERILATOR_E2E_TOTAL` = lib 86 / mini 1 / full 0 ·
  `DUAL_BACKEND_PARITY_TOTAL` = mini 73 · `DUAL_BACKEND_PARITY_PAIRS` = **339**
  （= 基线 338 + c1 批新增的 **1** 对；其余分量逐字不变）
- [ ] **AC6（治理面 + 遗留清扫）** 全部受影响锚点 / 期望源 / 登记面 MUST 同批重算且全绿
  ⇒ ⇒ 遗留清扫（死端口 / 死输入 / 半截实现 / 临时日志 / 被 skip 的测试）逐条闭合

## 用户可见变更

**移除 / 改名的公开符号**（**下游 MUST 迁移** ⇒ ⇒ 登记在 `public-api-surface.md`）：

| 符号 | 变更 | 迁移指引 |
|---|---|---|
| `axi4::TcmAxiSlave::tcm_ready` | **移除**（或改语义，见 design §3）| 下游若连了这根线 ⇒ ⇒ **删掉**（它当前**无任何效果** ⇒ ⇒ 删除是**零行为变化**）|
| `cpu::DCacheSync` 的 `b_resp` / `b_valid` / `b_ready` | **移除** | 下游若等 D-L1 的写响应 ⇒ ⇒ **那等不到**（write-through ⇒ B 在核边界被丢弃）⇒ ⇒ 改为「写必达下一级」语义 |

⚠️ 两项的**移除** MUST 在同一批内完成「登记 + 探针 + CHANGELOG」，否则下游在**跨仓**场景下
只会在编译失败时才发现（仓内 grep 对跨仓结构性失明）。
