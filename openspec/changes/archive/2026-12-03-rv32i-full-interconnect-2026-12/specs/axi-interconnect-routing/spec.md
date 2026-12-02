## ADDED Requirements

### Requirement: AXI4-full 互连的窗口表 MUST **按下标**对应从口，且 MUST 派生自地址表

`AxiInterconnect4x4<Map>` 的 `Map::windows` MUST 是 **4** 个 `AxiAddrWindow{base, size}` 元素
（**MUST NOT** 有 `target` 字段）⇒ ⇒ **窗口下标 MUST 等于从口下标**（`h0 → s0` … `h3 → s3`）
⇒ ⇒ 窗口的 `base` / `size` MUST **派生自库层地址表**（`rv32i_mem_map.h`）⇒ ⇒ MUST NOT 手写第二份基址。

#### Scenario: 窗口下标即从口下标

- **WHEN** SoC 用一张自绘窗口表例化 `AxiInterconnect4x4`
- **THEN** 落在窗口 *i* 内的事务 MUST 只被转发到 `s<i>_*` 面
- **AND** 其余从口面在该事务期间 MUST 无 `awvalid` / `arvalid`

#### Scenario: 窗口的编译期约束

- **WHEN** 窗口表被例化
- **THEN** 窗口 MUST 两两不重叠、`size` MUST 非 0 且为 **2 的幂**、`base` MUST 按 `size` 对齐
  ⇒ ⇒ 由 `axi_windows_non_overlapping` / `axi_window_is_valid` 承担（ADR-081）
- **AND** 每段 MUST 有一条 `static_assert` 把 `base` / `size` 钉死到库层地址表
- **AND** 库层地址表改动时编译 MUST 失败

#### Scenario: 未映射地址由互连自应答 DECERR

- **WHEN** 访问一个**不在**窗口表内的地址
- **THEN** MUST 收到 `rresp` / `bresp` = **DECERR**
- **AND** MUST NOT 无响应（挂死）
- **AND** 被访问的从口 MUST NOT 看到该笔事务
