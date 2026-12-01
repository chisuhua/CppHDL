## ADDED Requirements

### Requirement: AXI4 Full 的存储包装从口（`TcmAxiSlave`）MUST 提供低有效复位

`axi4::TcmAxiSlave` MUST 暴露 `ch_in<ch_bool> rst_n` 端口（低有效，**在时钟沿生效**），
且其**全部**状态寄存器（读侧 `r_active` / `r_pending` / `r_addr` / `r_left` / `r_id_reg`，
写侧 `w_active` / `w_addr` / `w_id_reg` / `b_valid`）MUST 使用
`select(!io().rst_n, <init_val>, ...)` 复位 pattern，`<init_val>` MUST 携带该寄存器的显式位宽。

**复位分支 MUST 是最外层**：`select(!io().rst_n, <init_val>, <原表达式>)`。
MUST NOT 把复位条件塞进内层分支 —— 否则「置 1 优先于清 0」（`b_valid` 的既有契约）会在复位同拍压过复位，
`b_valid` 在复位窗口内仍可能被置 1。

**适用范围与措辞说明（契约的一部分）**：

1. 本 Requirement 管辖 `axi4::TcmAxiSlave`（`include/axi4/tcm_axi_slave.h`）。
   通用 `Axi4Slave` 由本 capability 的「通用 AXI4 Full slave MUST 提供低有效复位」管辖，
   `AxiLiteSlave` 由 `axi-slave-conformance` 管辖；三者形态 MUST NOT 出现分歧。
2. 复位 MUST 作用在**组件级端口**上，MUST NOT 仅依赖框架 `default_reset` ——
   否则上游互连 / mux 无法与它**同窗口**复位（同窗口需求见 `axi-interconnect-routing` 的互连层复位条）。
3. 复位措辞 MUST 用「**低有效，在时钟沿生效**」，MUST NOT 写「低有效**异步**复位」。
4. 复位 MUST NOT 清除被包装的 TCM 存储内容 —— 存储不是 AXI 状态。

#### Scenario: 写事务中途复位 ⇒ 保持态与在途标志全部清除

- **WHEN** 一笔写事务已收完末拍 W（`b_valid` 已置起）且 master 尚未拉高 `bready` 时 `rst_n` 被拉低，
  并经过至少 1 个时钟沿
- **THEN** `bvalid` MUST 撤销
- **AND** `aw_ready` MUST 恢复为 1（写方向单 outstanding 已释放）
- **AND** 该笔写 MUST NOT 在下一次事务中产生重复的 B 响应

#### Scenario: 复位释放后能重新接受事务

- **WHEN** `rst_n` 从 0 回到 1 并经过至少 1 个时钟沿
- **THEN** 新的 AW MUST 能被接受（`aw_ready == 1`）
- **AND** `w_ready` MUST 随 AW 握手拉高（写通路未被复位钉死）

#### Scenario: 未接线的 rst_n 恒为永久复位

- **WHEN** 某实例化点未驱动 `rst_n`
- **THEN** 该实例的 AXI 侧状态寄存器恒为初值（读不出、写不进）
- **AND** 该陷阱 MUST 在 `include/axi4/AGENTS.md` 与 `.rddf/checks/input-port-required-registry.md` 登记
- **AND** 全仓 `TcmAxiSlave` 的实例化点 MUST 逐个核查并接线

#### Scenario: 非复位期的逐拍行为不变

- **WHEN** `rst_n` 恒为 1
- **THEN** 该组件的 AXI 侧逐拍行为 MUST 与未引入 `rst_n` 时完全一致
- **AND** 复位分支 MUST NOT 引入新的组合路径（组合输出仍只由状态寄存器派生）
