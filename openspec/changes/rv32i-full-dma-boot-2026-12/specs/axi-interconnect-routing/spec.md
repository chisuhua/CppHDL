## MODIFIED Requirements

### Requirement: AXI4-Lite 互联的端口面 MUST 是 19 根 Lite 通道

`AxiLiteCrossbar<Map, ADDR_WIDTH = 32, DATA_WIDTH = 32>` 的**每个** master / slave 面
MUST 是 AXI4-Lite 的 **19 根**通道：

- MUST 无 ID、无 burst（`awlen` / `arlen`）、无 `last`。
- 地址 MUST 是**绝对地址**（MUST NOT 重定基）。
- 端口面固定 **2 个 master × 7 个 slave**，且每个端口 MUST **具名**（标识符 == 名字串）。
- 每个从口面 = **19 根** = 主→从 **11**（`awaddr`/`awprot`/`awvalid`/`wdata`/`wstrb`/`wvalid`/`bready`/
  `araddr`/`arprot`/`arvalid`/`rready`）+ 从→主 **8**（`awready`/`wready`/`bresp`/`bvalid`/
  `arready`/`rdata`/`rresp`/`rvalid`）。

#### Scenario: 端口面不含 Lite 之外的信号

- **WHEN** 例化 `AxiLiteCrossbar<Map>`
- **THEN** 每个 master 面与 slave 面 MUST 各为 19 根
- **AND** MUST NOT 出现 `awid` / `awlen` / `wlast` / `rlast`
- **AND** 端口命名棘轮 MUST 报 0 条新增未具名端口

#### Scenario: 第 7 个从口 MUST 可被独立路由

- **WHEN** `Map::windows` 中某个窗口的 `target` 为 `6`，且 `Map::windows` 的 `size` 为 **2 的幂**（至少 8）
- **THEN** 落在该窗口内的写 / 读事务 MUST 只被转发到 `s6_*` 面
- **AND** `s6_*` 的 `awaddr` / `araddr` MUST 等于该绝对地址
- **AND** 其余从口面在该事务期间 MUST 无 `awvalid` / `arvalid`

#### Scenario: 全部 (master, slave) 对 MUST 有行为判据

- **WHEN** 例化 2×7 的互联并对其做路由判据
- **THEN** **14** 个 (master, slave) 对 MUST 各自有写与读的行为断言
- **AND** 每条断言 MUST 落在 `wdata` / `rdata` / 地址上，MUST NOT 只比握手信号
