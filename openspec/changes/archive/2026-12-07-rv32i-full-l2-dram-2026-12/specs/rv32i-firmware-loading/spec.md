## ADDED Requirements

### Requirement: 本 capability 规定的是**发射期**装载；运行期装载口由各自 capability 规定（交叉指引）

本 capability 的装载链路 = **发射期**（`ch_mem::init_data` ⇒ 产物自带 `initial` ⇒ 顶层端口面
MUST 不变 ⇒ ⇒ 运行期装载口**不在**本 capability 内）⇒ ⇒ **本条不弱化上述任何一句**。

⇒ ⇒ **运行期**装载口（SoC 根的 `prog_*` · ADR-077 D3 钉住其**存在性**）的**地址语义**
由各产品线自己的 capability 规定：full 线 = capability **`rv32i-full-memory-bus`**
（`prog_addr` = **绝对字节地址** · 装载目标由**同一张地址表**译码 · 顶层端口面 MUST 不变）。

⇒ ⇒ 两条链路**并存且互不替代**：发射期装载 ≠ 运行期装载 ⇒ ⇒ 「本 capability 不管运行期装载」
这句话**不因**本条而失效 ⇒ ⇒ 交叉指引只补「谁管运行期装载」这一指路信息。

#### Scenario: 运行期装载的语义 MUST 有明确归属

- **WHEN** 一个产品线把 SoC 根的 `prog_addr` 语义从「区域内字索引」改为「绝对字节地址」
- **THEN** 该语义 MUST 由该产品线的 capability **明文规定**
- **AND** 本 capability 的**发射期**装载要求 MUST **逐字未被弱化**
- **AND** 顶层端口面 MUST **不变**（装载语义变更 **MUST NOT** 转化为新端口）
