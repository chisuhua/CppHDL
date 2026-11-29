## ADDED Requirements

### Requirement: AXI 互连层的地址窗口表 MUST 两两不重叠

互连层的**地址窗口表**（`Map::windows[]`）MUST 是**两两不重叠**的；
MUST NOT 存在**区间相交**的两个窗口。

- **窗口语义**：窗口 `w = {base, size}` 的**有效覆盖集** = `[base, min(base + size, 2^addr_width))`
  ⇒ ⇒ **溢出部分 MUST NOT 回绕到低地址**。
- **相邻不算重叠**：前窗末地址 == 后窗首地址 ⇒ 两个窗口 MUST NOT 被判为重叠。

#### Scenario: 相邻窗口 MUST 判定为不重叠

- **WHEN** 一张窗口表含两个**相邻**窗口（如 `[0x0000,0x1000)` 与 `[0x1000,0x2000)`）
- **THEN** 这两个窗口 MUST 被判定为**不重叠**
- **AND** 实例化该互连组件 MUST 编译成功

#### Scenario: 相交窗口 MUST 判定为重叠

- **WHEN** 一张窗口表含两个**相交**窗口（如 `[0x0000,0x1000)` 与 `[0x0800,0x1800)`）
- **THEN** 这两个窗口 MUST 被判定为**重叠**
- **AND** 窗口表整体 MUST 被判定为**非两两不重叠**

### Requirement: 重叠判定 MUST 溢出安全

重叠判定 MUST **不依赖 `base + size` 的加法结果**。

- MUST NOT 用 `base + size` 与另一窗口的 `base` 直接比较 ⇒ ⇒
  MUST 用「**小数减大数 + 比 `size`**」⇒ ⇒ 该判据与「有效覆盖集不相交」**完全等价**
  （无漏判 · 无误判）。
- 等价性**仅对合法窗口**成立（`size` 为 2 的幂且 `base` 对齐）⇒ ⇒
  非法窗口 MUST 由既有的单窗口校验**先行拒收**。

#### Scenario: 溢出声 MUST 按有效覆盖集判定

- **WHEN** 两个窗口都靠近 `2^addr_width` 上界，且**较小者恰好结束于** `2^addr_width`
- **THEN** 两者 MUST 按**有效覆盖集**（截断到 `2^addr_width`）判定 ⇒ ⇒ **重叠**
- **AND** MUST NOT 因 `base + size` 在 64 位运算下回绕而误判为不重叠

#### Scenario: 非法窗口 MUST 被先行拒收

- **WHEN** 某个窗口的 `size` 非 2 的幂 或 `base` 未按 `size` 对齐
- **THEN** MUST 由既有的单窗口校验拒收
- **AND** 重叠判定 MUST NOT 对该形态给出结论

### Requirement: 互连层 MUST NOT 依赖「窗口顺序即优先级」语义

窗口表两两不重叠 ⇒ ⇒ 「窗口顺序即优先级」的解码结果 MUST NOT 被任何逻辑依赖；
MUST NOT 引入依赖它的新行为。

#### Scenario: 优先级解码结果 MUST NOT 成为可依赖的行为

- **WHEN** 两个窗口相交（即便该配置被绕过编译期校验）
- **THEN** 「窗口顺序即优先级」的解码结果 MUST NOT 成为**可依赖**的行为
- **AND** 编译期拒收 MUST 是该形态的**唯一防线**

> ⚠️ **本 Scenario 的前提（两窗口相交）已被「编译期拒收」判为不可达** ⇒ ⇒ 它是
> **设计约束（代码评审判）**，**不是可执行判据** ⇒ ⇒ verifier MUST NOT 为它构造运行期用例。

### Requirement: 重叠的地址窗口表 MUST 在编译期被拒收

窗口表相交时，实例化该互连组件的翻译单元 MUST **编译失败**。

- MUST 在**编译期**拒收 ⇒ ⇒ MUST NOT 只在运行期报错。
- 判据 MUST **唯一** ⇒ ⇒ 每个互连组件 MUST **引用**该判据 ⇒ ⇒ MUST NOT 写第二份判据。
- 守卫 MUST 位于**类作用域** ⇒ ⇒ MUST NOT 放在非 static 成员函数体内。
- MUST 覆盖**每个**互连组件 ⇒ ⇒ 新增互连组件时 MUST 在**同批**接入该判据。
- 诊断 MUST 可定位 ⇒ ⇒ 编译诊断 MUST 指向**窗口表重叠**这一事实
  ⇒ ⇒ 守卫文本 MUST 含**纯 ASCII** 的可 grep token。
- MUST 零运行期开销 ⇒ ⇒ MUST NOT 引入运行期节点。

#### Scenario: 重叠窗口 MUST 编译失败

- **WHEN** 一张窗口表含两个**相交**窗口
- **THEN** 实例化该互连组件 MUST 编译失败
- **AND** 编译诊断 MUST 指向**窗口表重叠**这一事实（MUST NOT 是无关的编译错误）

#### Scenario: 既有非重叠窗口表 MUST 零行为变化

- **WHEN** 窗口表全部两两不重叠（既有全部实例化点均属此形态）
- **THEN** 编译 MUST 通过
- **AND** 互连层的**端口面**、路由锁存、仲裁、DECERR 语义 MUST **逐位不变**
