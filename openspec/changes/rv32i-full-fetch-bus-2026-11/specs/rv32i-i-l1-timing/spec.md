## MODIFIED Requirements

### Requirement: I-L1 的命中延迟 MUST 保持 1 拍

I-L1 的**命中**路径 MUST 保持 **1 拍**（寄存器读）的延迟语义：

- 以「**地址呈现拍**」为参照：地址在拍 T 呈现 ⇒ 数据在 **T+1** 可用 ⇒ 消费方 MUST 按 1 拍延迟取数。
  ⚠️ 该「1 拍」是**地址 → 数据**的延迟，**不是** `ready` → `data` 的延迟 ——
  `ready` MUST 在**地址呈现拍 T** 组合成立（= 接受），`data` 在 **T+1**（见「I-L1 的「就绪」语义 MUST 与命中延迟一致」）。
- 命中延迟是 **cache 变体维度**（同步 1 拍 / 异步 0 拍）⇒ ⇒ 本 capability 只约束
  **同步变体** ⇒ ⇒ 异步变体 MUST NOT 被当作同步变体使用。
- 大阵列（`line`）MUST 保持 `sread`（BRAM）；判定面（`tag` / `valid`）MUST 走 `aread`（见「命中判定 MUST 与当拍 `addr` 同快照」）。

#### Scenario: 命中后一拍数据可用

- **WHEN** 地址在拍 T 呈现（并在 T+1 保持）且命中
- **THEN** 数据 MUST 在 **T+1** 可用（与下级存储的同步读延迟对齐）
- **AND** 拍 T（地址呈现拍）的 `ready` MUST 为高（= 该请求被接受）

### Requirement: I-L1 的「就绪」语义 MUST 与命中延迟一致

I-L1 的就绪输出 MUST 表达「**本拍呈现的请求已被接受**」（`data` 在下一拍到），**不是**
「数据此刻可用」：

- `ready` 对**当拍 `addr`** 组合成立 ⇒ 命中时 `ready` 在**地址呈现拍 T** 为高、`data` 在 **T+1**；
- 未命中 ⇒ `ready` 保持为低直到填充完成；**填充完成拍 F** 的 `ready` 为高、`data` 在 **F+1**；
- ⇒ ⇒ **恒有 `data` = `ready` + 1**（hit 与 miss **同相位**）。
- 消费方 MUST 按 `fetch_pc_reg`（1 拍 PC 延迟寄存器，ADR-048 既有结构）对齐；MUST NOT 把 `ready` 读成「数据同拍可用」（那会多取一拍 ⇒ PC 与指令错开一个字）。
- 流水线侧契约见 capability `rv32i-full-fetch-timing`。

#### Scenario: 命中后就绪为高、数据在下一拍

- **WHEN** 地址在拍 T 呈现（并在 T+1 保持）且命中
- **THEN** 拍 T 的 `ready` MUST 为高（= 该请求被接受）
- **AND** 拍 T+1 的 `data` MUST 是该请求的指令
- **AND** MUST NOT 要求消费方等两拍才取数

#### Scenario: 未命中时就绪为低

- **WHEN** 请求未命中
- **THEN** 拍 [T, F-1] 的 `ready` MUST 保持为低（地址窗冻结 · 调用方 MUST 保持 `addr` 不变）
- **AND** 填充完成拍 F 的 `ready` MUST 为高
- **AND** 拍 F+1 的 `data` MUST 是该请求的指令

## ADDED Requirements

### Requirement: 命中判定 MUST 与当拍 `addr` 同快照（禁跨 line 假命中）

命中判定的比较操作数 MUST 与该拍呈现的 `addr` 来自**同一快照**（`tag` / `valid` 走 `aread`），
MUST NOT 用上一拍 `sread` 采到的 `tag` 与当拍 `addr` 比较（`tag` 不含 index 位 ⇒ 相邻 line 的 `tag` 恒相等 ⇒ 交叉比较必然假命中）。
`lane` MUST 与被采样那条 line 同源；`data` MUST 是接受拍锁存值（禁活 mux）；fill 完成拍的 `ready` / `data` MUST 只由 fill 路径决定。

#### Scenario: 相邻 line 的 tag 相等不得导致假命中

- **WHEN** 地址从 line A 的一个字切到**同一组相邻 line** 的首字，且 line B 尚未在 cache 中
- **THEN** 该拍 `miss` MUST 为 1 · `ready` MUST 为 0
- **AND** MUST NOT 返回 line A 的字（假命中）
- ⚠️ 激励 MUST 用**寄存器**驱动 `addr`（TB 直驱 `addr` 时沿前值 == 沿后值 ⇒ 该判据恒绿）

#### Scenario: `lane` 与被采样 line 同源

- **WHEN** 同一 line 内按 offset `0` / `4` / `8` / `12` 依次读，且每次地址间隔 ≥ 2 拍
- **THEN** 每次 `data` MUST 是该 offset 对应的字
- **AND** MUST NOT 出现「line 取自上一拍地址、lane 取自当拍地址」的混合结果
