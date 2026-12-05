# Design: TCM 从口与 D-L1 的死端口 / 并发窗口收口

## 1. 三条的形状与处置原则

| # | 形状 | 处置原则 |
|---|---|---|
| R1 | **行为缺陷**（会丢 beat ⇒ **写入静默丢失**）| 修行为 + **库层级**回归判据 + 变异必红 |
| R2 | **死输入**（声明了 · 零读取）| 公开 API 面 ⇒ ⇒ **移除或给真实语义**（二选一，见 §3）⇒ ⇒ 走移除登记 |
| R3 | **死端口**（B 通道 · write-through ⇒ 核边界丢弃）| 同上 |

## 2. R1 的成因（精确到行）

`include/axi4/tcm_axi_slave.h`：

- `:117` `ar_ready <<= !r_active & !aw_valid`
  ⇒ ⇒ 已有「AW 在途时不接 AR」的**保守意图**，但**漏了 W 在途**这一路；
- `:186` `tcm_wr_valid = w_active & w_fire & !r_active`
  ⇒ ⇒ W beat 的落地**被 `r_active` 反向门控** ⇒ ⇒ AR 一旦进来，W 就再也落不下去。

⇒ ⇒ 两个条件合起来 = 「AR 可以插进 AW 与 W 之间」⇒ ⇒ **W 被吞** ⇒ ⇒ `w_active` 仍按 `w_fire` 清零
⇒ ⇒ **不死锁**，但该笔写入**静默丢失**（B 仍回 OKAY）。
⚠️ **实测订正（2026-12-05 · c1 批）**：立项时写「`w_active` 永不清 ⇒ 永久卡死」**已被证伪**；
判别判据按「写入是否生效」立，不按「是否死锁」立（见 `tasks.md §1.1` 的变异证据表）。

⚠️ **单端口约束**：TCM 内部是**一块** `ch_mem` ⇒ ⇒ 读与写**不得**同时打上去 ⇒ ⇒
修法 MUST 保这条 ⇒ ⇒ **不能**简单地让 W 与 R 并行。

## 3. R1 的三个候选（**实施前 MUST 定案**）

| 候选 | 做法 | 优点 | 代价 |
|---|---|---|---|
| **① `ar_ready` 补 `!w_active`** | W 在途时不接 AR（与既有的 `!aw_valid` 同一意图）| 改动**最小**（一个条件）· 保单端口语义 · 与现有握手风格一致 | 引入「W 在途 ⇒ AR 退避」⇒ ⇒ **吞吐**略降（AR 多等几拍）|
| ② W 落地不再被 `!r_active` 门控 | 允许 W 与 R 并存 | 吞吐最好 | ❌ **违反单端口语义**（读与写同时打同一块 `ch_mem`）⇒ ⇒ 不可选 |
| ③ 引入内部仲裁器 | 读/写请求排队 | 语义最完整 | 改动面大 ⇒ ⇒ 与「本批只做清理」的定位不符 |

⇒ ⇒ **推荐 ①**（最小改动 + 保语义）⇒ ⇒ 代价是吞吐 ⇒ ⇒ **吞吐影响 MUST 在验收报告里量化**
（写/读交替场景的**拍数**变化 ⇒ ⇒ 手推 + 实测双记）。

## 3.5 登记形态先例（**直接复用**）

C-B5a 的 a3 批已走过一遍「移除 / 改名登记」的完整形态 ⇒ ⇒ 本批 MUST 沿用：

| 环节 | 载体 | 先例（C-B5a a3）|
|---|---|---|
| 迁移指引 | `.rddf/checks/public-api-surface.md` 的「已移除 / 已改名的公开符号」节 | 移除 1 行（`Rv32iFullCoreTop::prog_*`）|
| 机械探针 | `.rddf/checks/public-api-removals.tsv` | 1 个 `re` 型探针 |
| 棘轮锚点 | `scripts/verify_public_api_visibility.sh` 的 `EXPECTED_PROBES` / `EXPECTED_REMOVAL_ROWS` | 51 → 52 · 34 → 35 |
| 用户可见变更 | `docs/CHANGELOG.md` | 置顶本批条目 |

⇒ ⇒ ⚠️ **新增登记 MUST 自行把护栏推红一次**（棘轮的有效性证据 · 先例同）。

## 4. R2 / R3 的两个候选

| 候选 | R2（`tcm_ready`）| R3（`b_resp`/`b_valid`/`b_ready`）|
|---|---|---|
| **甲 移除** | 删端口 + 移除登记 + CHANGELOG + 机械探针 | 同 |
| **乙 给真实语义** | 让它真的**背压**（装载期 AXI 写被挡）⇒ ⇒ 需要与装载选通交互 ⇒ ⇒ 改**行为** | 让 B 通道真的回写响应 ⇒ ⇒ 需要 D-L1 有写响应 ⇒ ⇒ **等于改成 write-back** ⇒ ⇒ 那是另一个 change |

⇒ ⇒ **推荐甲（移除）** ⇒ ⇒ 理由：R2 的「死输入」在**当前语义下**无害（无效果 ⇒ 删除是零行为变化），
把它「扶正」会引入新语义（新行为 + 新契约 + 新判据）⇒ ⇒ 与本批「清理」定位不符
⇒ ⇒ ⚠️ **若选乙** ⇒ ⇒ 本批的定位必须改 ⇒ ⇒ **交 architect / planner 决策**。

## 5. 影响面核对（先算后改）

| 组件 | 实例化点 | 端口面影响 | 测试影响 |
|---|---|---|---|
| `TcmAxiSlave` | `examples/riscv-full-soc/src/rv32i_full_soc_top.h`（2 处）· `examples/riscv-mini/...`（SoC 级）| `tcm_ready` 是**从设备侧输入** ⇒ ⇒ **不改变核端口面** ⇒ ⇒ 但**实例化点**的 tie 必须同步 | `tests/test_tcm_axi_slave.cpp`（AC1/AC2 的落点）|
| `DCacheSync` | `include/cpu/cache/` 的 wrapper（`d_cache_prefetch.h`）· 核内 | B 通道在**核边界**被丢弃 ⇒ ⇒ **核端口面 117 不变** ⇒ ⇒ 组件自身端口面变 | `tests/test_cache_sync.cpp` · `test_cache_pipeline_integration.cpp` |

⇒ ⇒ **核端口面 117 MUST 逐字不变**（C-B5a 的契约）⇒ ⇒ 护栏
`verify_riscv_soc_core_ports.sh --line riscv-full` MUST 仍绿 ⇒ ⇒ 任何「顺手改核」都判违规。

## 6. 批次草案

| 批 | 内容 | 判据 |
|---|---|---|
| **c1** | **R1** 修复 + 库层级回归判据 + 变异必红 | AC1 / AC2 |
| **c2** | **R2 / R3** 移除 + 移除登记 + 探针 + CHANGELOG + 锚点重算 | AC3 / AC4 |
| **c3** | 收口（零回归 + 期望源 + 验收报告 + 归档 + 回填）| AC5 / AC6 |
