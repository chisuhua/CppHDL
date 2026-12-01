# rv32i-full-fetch-timing Specification

## Purpose
定义 **full 线取指**（`Rv32iFullPipeline` 的 fork 取指变体）的**握手与反压契约**：
`ready` 的相位语义、真反压的三态、skid 缓冲的填充 / 排空判据，以及取指链的已知边界。

取指是「**请求 → 停顿 → 指令**」这条链上**最容易被误读的一拍**：本线的取指不连 TCM，
而是走 **AXI4-full 总线**（I-L1 ⇒ 必有 miss ⇒ 必有停顿）⇒ ⇒ 若把 `ready` 读成
「数据此刻可用」，PC 与指令就会**错开一个字** ⇒ ⇒ 这是**静默的功能错误**（不报错、
只是取到错位的指令）⇒ ⇒ 故本 capability 把「**接受拍**」与「**数据拍**」逐条钉死。

⚠️ **本 capability 只覆盖 full 线**（共享件 `stages/if_stage.h` / `rv32i_pipeline.h`
一字不改 ⇒ ⇒ mini 线的取指仍是「TCM 直连 + 零反压」⇒ ⇒ **两线的取指时序不要求等价**）。

## Requirements

### Requirement: full 线取指的 `ready` MUST 表达「请求已被接受」

full 线取指组件（fork 的取指变体）MUST 以 `ready` 表达「**本拍呈现的请求已被接受**」，而**不是**「数据此刻可用」：

- `ready` 高那拍 = **接受拍**（请求被取走）；`data` MUST 在**接受拍的下一拍**有效（`data` = `ready` + 1）。
- **hit 与 miss 同相位**：hit 的接受拍 = 地址呈现拍 T；miss 的接受拍 = 填充完成拍 F。
- 消费方 MUST NOT 把 `ready` 读成「数据已在同一拍可用」⇒ 那会多取一拍（PC 与指令错开一个字）。

#### Scenario: 命中请求在呈现拍被接受

- **WHEN** 地址在拍 T 呈现且命中
- **THEN** 拍 T 的 `ready` MUST 为高（= 该请求被接受）
- **AND** 拍 T+1 的 `data` MUST 是该请求的指令

#### Scenario: 未命中请求在填充完成拍被接受

- **WHEN** 地址在拍 T 呈现且未命中，填充在拍 F 完成
- **THEN** 拍 [T, F-1] 的 `ready` MUST 为低（地址窗冻结）
- **AND** 拍 F 的 `ready` MUST 为高
- **AND** 拍 F+1 的 `data` MUST 是该请求的指令

### Requirement: full 线取指的真反压 MUST 是三态（不得退化成丢弃）

取指的停顿 MUST NOT 复用「装气泡」语义：`fetch_stall`（≡ `¬ready`）期间

- MUST 冻结 PC（不推进）· MUST NOT 装载 IF/ID（本拍无有效指令）；
- MUST 保留 skid 里既有的指令（`fetch_stall & hazard_stall` 同拍时 `valid` **保持**，不得 kill）；
- MUST NOT 用「拉低 `instr_ready`」实现停顿（共享 `IfStage` 在该情形下是**丢弃**：PC 继续前进而指令被丢）。

#### Scenario: miss 期间 PC 冻结且 IF/ID 不装

- **WHEN** `fetch_stall` 为高（miss 窗内）连续 N 拍
- **THEN** `fetch_pc_reg` / `pc` MUST 在整个窗口内保持不变
- **AND** `if_id_valid` MUST 为低（窗口内没有任何指令被装进 IF/ID）

#### Scenario: `fetch_stall` 与 `hazard_stall` 同拍时既有指令不丢

- **WHEN** 某拍同时出现 `fetch_stall` 与 `hazard_stall`
- **THEN** IF/ID 的 `valid` MUST **保持**（不 kill）
- **AND** skid 中既有的指令 MUST 仍在（不被覆盖、不被清空）

### Requirement: skid 填充 MUST 按完整合取判据（缺一不可）

skid 的填充使能 MUST 同时满足四项：

```
skid_fill_en(X) = (hazard_stall(X) ∨ fetch_stall(X))   // 本拍 IF/ID 装不进
                ∧  advance_d1(X)                        // 到达的这一对是新鲜的（同源）
                ∧  ¬skid_valid(X)
                ∧  ¬(flush(X) ∨ flush_d1(X) ∨ trap_flush(X) ∨ trap_flush_d1(X))
```

- MUST NOT 只写 `advance_d1`（少了「本拍装不进」门 ⇒ 该装不装也装 ⇒ **重复装载**）。
- MUST NOT 保留「`io().stall` 单项」形态（mini 期 `io().stall` 恒 0 ⇒ 停顿行永不触发）。
- `advance_d1` ≡ `ready_d1 ∧ ¬stall_d1`；`ready_d1` MUST 与 `fetch_pc_reg` 同住取指组件内。

#### Scenario: miss 冻结窗首拍必填

- **WHEN** 拍 T 的命中请求被接受（PC 在 T 推进），拍 T+1 呈现新地址且未命中
- **THEN** 拍 T+1 MUST 把「T 拍到达的 `data` + `fetch_pc_reg`」装进 skid
- **AND** 该指令 MUST NOT 因为「IF/ID 本拍不装」而永久丢失（PC 已越过它）

#### Scenario: 稳态 miss 拍不填

- **WHEN** miss 窗已进入稳态（`ready` 连续为低 ⇒ `advance_d1` 为 0）
- **THEN** skid MUST NOT 被填充（`skid_valid` 保持）

### Requirement: skid 排空 MUST 独立于 `instr_ready`

排空拍（`skid_valid` ∧ 排空条件）MUST

- 把 `skid_instr` / `skid_pc` 装进 IF/ID，且 `if_id_valid` MUST 置 1；
- MUST NOT 取 `instr_ready` 作为排空条件（`fetch_stall` 期间仍需排空，否则 skid 内容滞留 ⇒ 与「在途至多一条」前提冲突）。

#### Scenario: 排空拍装载 skid 内容

- **WHEN** `skid_valid` 为高且 IF/ID 本拍可接收
- **THEN** IF/ID MUST 装载 `skid_instr` / `skid_pc`
- **AND** `if_id_valid` MUST 为 1
- **AND** 该拍的 `instr_ready` 取值 MUST NOT 影响上述结果

### Requirement: 取指契约的已知边界 MUST 显式声明

本 capability 的「停顿拍数可手推对账」**只在无并发写的场景成立**：

- 下级从设备（`TcmAxiSlave`）对读写互斥 ⇒ 有写事务在途时 `ar_ready` 可无限期延迟 ⇒ miss 延迟**无上界**。
- 因此任何逐拍期望值 MUST 显式声明「本场景无并发写」；MUST NOT 用带并发写的场景断言确定拍数。

#### Scenario: 无并发写场景下的拍数可对账

- **WHEN** 逐拍期望值用例声明「本场景无并发写」
- **THEN** `ar_ready` 的延迟 MUST 由用例显式给定（如 3 拍）
- **AND** miss 的总拍数 MUST 等于手推值
