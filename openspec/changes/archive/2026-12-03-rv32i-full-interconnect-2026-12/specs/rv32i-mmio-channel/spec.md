## MODIFIED Requirements

### Requirement: 核 MUST 以 AXI4-Lite 主口作为 MMIO 通道

RV32I 核复合体 MUST 暴露一条 **AXI4-Lite 主口**（19 根）作为它的 **MMIO 通道**：

- 端口集合 MUST 是 AXI4-Lite 的 **m0 面**（与 `AxiLiteMatrix2x2` 的 `m0_*` 同型）
  ⇒ ⇒ `awaddr` / `awprot` / `awvalid` / `awready` · `wdata` / `wstrb` / `wvalid` / `wready`
  · `bresp` / `bvalid` / `bready` · `araddr` / `arprot` / `arvalid` / `arready`
  · `rdata` / `rresp` / `rvalid` / `rready`
- MUST **无 ID**（Lite 无 ID）· MUST **无 `awlen` / `arlen`**（Lite 无 burst）
  · MUST **无 `rlast` / `wlast`**（Lite 无）
- `awprot` / `arprot` MUST **恒为 0**（平台无特权区分）
- `bready` / `rready` MUST **恒为高**（核侧 master 无背压需求）
  ⇒ ⇒ **无背压**是**契约面**（不是实现细节）⇒ ⇒ 若平台将来要背压
  ⇒ ⇒ MUST 改核侧 master 的 `ready` 语义
- 端口名 MUST 带 `axil_` 前缀（`axil_awaddr` …）⇒ ⇒ 产物名 = `top_core_axil_*`

#### Scenario: 核端口面随通道一起纳入契约

- **WHEN** 核暴露 MMIO 通道
- **THEN** 核的产品端口面 MUST 从 **34** 变为 **53**（框架 2 + 核自有 51 = 12 IN + 39 OUT）
  ⇒ ⇒ 该数字是「**MMIO 通道引入后**」的**里程碑值**；后续批次（DMA 写通道 · 对外内存总线面）
  继续**累加**（⇒ ⇒ 契约表、C6 快照、护栏期望表 MUST **同批**重算，且三者**逐字一致**）
- **AND** 该端口面 MUST 由核侧的**端口契约表**钉住
  （⇒ ⇒ 契约表、C6 快照、护栏期望表 MUST **同批**重算）

#### Scenario: 通道地址 MUST 是**绝对地址**（不重定基）

- **WHEN** 核发起 MMIO 访问
- **THEN** `axil_awaddr` / `axil_araddr` MUST 是**绝对字节地址**
- **AND** 外设看到的 MUST 是同一地址（⇒ ⇒ 与 Lite 互联的「不重定基」语义一致
  ⇒ ⇒ 与外设自身的低位译码兼容）
