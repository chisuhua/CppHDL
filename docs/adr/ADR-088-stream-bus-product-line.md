# ADR-088 —— stream-bus 产品线：legacy full SoC 冻结为 golden，新 stream SoC 独立地址语义（并行轨）

- **Status**: **Draft**（2026-12-09 起草 · **待 oracle → critic 审查**（architect 契约：新 ADR 必须双审、BLOCKER 全闭后才转 Proposed/Accepted）；**未决**）
- **Date**: 2026-12-09
- **Author**: architect（build agent 主会话）
- **Parent / 关联**: ADR-086（Accepted · D1 只管 legacy full SoC）· ADR-087（Accepted · stream 引擎 EngineMS）
- **关联 change**: `backlog: stream-interface-hw-and-soc-2026-12`（待立项 · 新会话推进）
- **AC 映射**: 待关联 change 立项后回填（每条判据标注 change AC 编号）

---

## 1. 背景与问题

ADR-087 交付的通用 stream 互连引擎 `EngineMS` 已 spec 合规并归档（change A + mapped-fixes + compliance）。价值兑现的本意是「让引擎进产品」。
但**就地替换** legacy full SoC（`rv32i_full_soc_top.h` 用 `AxiInterconnect4x4`）遇到硬冲突：

- **ADR-086 D1（Accepted）明文**：`0xF000_0000`（s2）**保持预留**（tie 0，不接设备）、`w2`/s2 **不得在本 ADR 下改作它用**、既有 **U6 判据逐字不受影响**。
  ⇒ 任何「把 s2 从预留挂死改成 DECERR」或「退役 U6」都属于**改已签批决策**，须另行修订 ADR-086。
- 同时，legacy full SoC 承担 **930 断言 DRAM + 7 L2 组件**等重回归面 —— 就地改它的爆炸半径大、且要同时动 ADR-086 + U6。

⇒ 需要一个**既不违反 ADR-086、又能让引擎进产品**的产品线决策。

## 2. 决策

### 2.1 **D1** = legacy AXI-native full SoC **冻结为 golden reference**

- `examples/riscv-full-soc/`（`AxiInterconnect4x4` 装配）**冻结**：不再新增设备 / 不改地址语义 / 不改互连；**仅接受 bugfix**。
- 它保留 **ADR-086 D1 原样**（s2 预留 tie0 · U6 不变）——**ADR-086 继续管这份 SoC**，本 ADR 不修改它。
- 冻结的 SoC 是 stream 产品线的**差分 oracle**（见 D5）。

### 2.2 **D2** = stream-bus 产品线 = **并行轨**（新装配），不就地替换 legacy

- 新建 **stream-native SoC**（新顶层 + 新地址表），与 legacy 并存；legacy 零回归。
- 装配 = 引擎 `EngineMS` + 各 IP 的 **stream 接口适配器**（见 D4）。

### 2.3 **D3** = **stream SoC 的地址语义独立于 ADR-086**

- stream SoC 的窗口表是**新决策**：`0xF000_0000`（及任何「无设备」段）**不建为预留死从口** ⇒ **未映射/ERR 档 ⇒ DECERR**（符合主 spec「未映射 MUST DECERR 且不挂死」）。
- **边界声明**：ADR-086 D1（s2 预留 tie0 · U6 不变）**只约束 legacy full SoC**，**不约束**本 ADR 的 stream SoC。两份 SoC 的「预留段行为」**故意不同**（legacy 挂死 by ADR-086；stream DECERR by 本 ADR）⇒ 差分时该段**排除在等价判据外**（见 D5）。
- stream SoC 地址表 MUST 由 `rv32i_mem_map.h` 派生 + 编译期断言（ADR-081 守卫），与 legacy 表的「故意差异」显式登记。

### 2.4 **D4** = 装配形态 = **薄 wrapper / 适配器**（不改 IP 内部）

- 符合 **ADR-087 D3.1**：产品面每 (M,S) 一个薄 wrapper；IP 通过 adapter 暴露成 `FullMasterPorts`/`FullSlavePorts` **端口结构体契约**（30 字段），**不重写** TCM/cache/core 内部为 ch_stream。
- **MUST NOT 内联**（在 SoC 顶层 describe() 内直接局部装配）：会让端口结构体脱离 `__io` ⇒ 文本护栏（端口命名 / 必需端口登记 / rst_n 接线）失明（ADR-087 明禁该形态入产品）。

### 2.5 **D5** = 验证 = **golden differential**（legacy 为 oracle）

- stream SoC 在 legacy 已有的 DRAM/TCM 程序上，与 legacy golden **逐值一致**（`store_count` / `writeback_count` / `rdata` …），手推值对照（防 parity「两侧同错」失明）。
- **排除段**：`0xF000_0000`（legacy 挂死 / stream DECERR，故意不同）不计入等价；单独断言 stream 侧 = DECERR。
- 并发度差异（legacy 全局 grant-hold 串行化 I/D；stream per-slave 可并发）⇒ 停顿拍数会变 ⇒ 差分用「最终架构状态 + 观测面逐值」，非逐拍等价；延迟预算（`kCycles`）需实测登记。

## 3. 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **A 就地 cutover legacy**（改 `AxiInterconnect4x4` 装配 + 退役 U6 + s2→DECERR）| ❌ **拒** | 踩 **ADR-086 D1**（s2 预留 tie0 · U6 逐字不变）⇒ 须改已签批 ADR；且爆炸半径覆盖 930 断言 DRAM 重回归面 |
| **B 并行轨**（本 ADR：legacy 冻结 golden + 新 stream SoC 独立语义）| ✅ **采纳** | 无 ADR-086 冲突（新 SoC = 新决策）· legacy 零回归 · 可差分 · 增量推进 |
| **C 缩 legacy 窗口表**（4→3 窗口，让 w2 未映射→DECERR）| ❌ **拒** | `AxiInterconnect4x4` 硬编码 4 窗口（`static_assert`）⇒ 缩表破坏旧互连/探针/回滚的可编译性；且本质仍是改 legacy 语义（踩 ADR-086 精神） |

## 4. 后果 / 代价

**正面**：
- 引擎进产品且**不触碰** ADR-086 / legacy 重回归面 ⇒ 风险可控。
- legacy golden 作 oracle ⇒ stream SoC 有**独立判别力**（不是「引擎 vs 4×4」单点）。

**负面（必须正视）**：
- **重复维护**：两套 SoC 装配 + 两套地址表 + 两套 TB ⇒ 前提是 **legacy 冻结**（否则重复吃掉收益）。
- **每 IP 一个 stream 接口适配器**：TCM/cache/core/外设暴露成 `Full*Ports` 契约需 adapter；core D-L1（22 端口 · 无 id/无 B · ar_len=3/aw_len=0）的 id/len/bready **驱动源 vs tie 表**跑不掉。
- **两份路由真相**：stream 表与 legacy 表的「故意差异」须派生 + 断言钉死，否则漂移。

**风险**：
- 适配器 tie 漏（D-L1 ar_len 若误 tie 0 ⇒ 行填充退化 ⇒ 挂死）；
- 并发度变化改变停顿拍数 ⇒ 依赖时间线的判据（`kCycles`）假红/假绿；
- 「stream 接口版 IP」若被误解为「重写 IP 内部为 ch_stream」⇒ 范围失控（本 ADR D4 已钉死 = 仅适配器）。

## 5. Verification（前瞻验收判据 · 待关联 change 立项后映射 AC）

- [ ] **V1** legacy 冻结生效：`examples/riscv-full-soc/` 的地址语义 / 互连装配 / U6 判据**逐字未变**（diff 为空）。
- [ ] **V2** stream SoC 差分：DRAM/TCM 程序在 stream SoC 与 legacy golden 上 `store_count`/`writeback_count`/`rdata` **逐值一致**（手推值对照）；**排除** `0xF000_0000`。
- [ ] **V3** stream SoC 未映射段：`0xF000_0000` ⇒ **DECERR**（互连探针层观测：`bresp/rresp=DECERR`、末拍 `rlast=1`；**不是** 挂死；**不适用** legacy 的「无响应」判据）。
- [ ] **V4** 装配形态：薄 wrapper / 适配器；端口结构体在 `__io` 内（护栏可见）；**非**内联。
- [ ] **V5** rst_n：交付 wrapper 的 `rst_n` 进登记表 + R3 判别性用例（compliance AC12 的移交义务）。
- [ ] **V6** 产物面：stream SoC 的 `--emit-rtl` / `--hierarchical` 生成 + Verilator lint + 跑通；台账同步。

## 6. 已排除的替代方案

- **改 ADR-086 让 legacy s2 变 DECERR**：不采纳为本线前提（会牵动 legacy 重回归 + U6 + 930 断言）；若将来要「统一为单产品线」，那是一条**独立的 ADR-086 修订**，不是本并行轨。
- **就地 cutover + 缩表 / s2 接 DECERR 从件**：见 §3 A/C，均拒。
- **内联装配**：见 D4，护栏失明，拒。
