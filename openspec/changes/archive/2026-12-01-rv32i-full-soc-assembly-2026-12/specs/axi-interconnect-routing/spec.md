## ADDED Requirements

### Requirement: 共享 AXI4 从口的 **2:1 单事务串行 mux** MUST 持 grant 到完成握手

当一个 AXI4 从口被**两个** master 共享、且**不要求并发**时（例：RV32I 的 I-TCM 被取指与 DMA 共用），
MUST 用**单事务串行 mux**（`axi4::TcmAxiPortMux`）而不是 ID 路由或双实例：

- **grant 区间 = 首个有效握手 → 完成握手**：
  读方向的完成握手 = `r_valid & r_ready & r_last`；写方向的完成握手 = `bvalid & bready`。
  ⚠️ MUST NOT 用 `w_last` 当代替完成条件 —— 那会在 B 响应之前释放 grant，
  让另一侧插入请求 ⇒ 丢响应 / `bid` 中途变化。
- **未授予侧 MUST 双向 mask**：既不得把其 `*_valid` 转发到共享侧，
  也不得把共享侧 `*_ready` 回送给它（只做单向 mask ⇒ 会出现**双 master 幻影握手**）。
- **每 burst 轮转**：完成握手后，grant MUST 转向另一侧（若其有请求）；两侧都有请求时 MUST NOT 饿死任一侧。
- **停摆上界 = 1 个 burst**：被饿死的一侧最多等对面**一个完整 burst**。
  ⇒ 共享侧 MUST 在有限拍内完成（burst 长度有限）；**MUST NOT** 依赖总线超时/watchdog（仓内无该设施）。
- **复位**：暴露 `ch_in<ch_bool> rst_n`（低有效，**在时钟沿生效**），全部状态寄存器
  （grant / 在途标志）MUST 带 `select(!io().rst_n, <init>, ...)` 复位 pattern，
  且 MUST 与**下游从口**（被共享的 slave）**同窗口**复位（否则在途标志与路由锁存不一致 ⇒ 永久死锁）。

#### Scenario: 两个 master 同时请求时 grant 交替

- **WHEN** fetch 侧与 DMA 侧在同一拍都拉高 `arvalid`，且共享侧 `arready` 为 1
- **THEN** 该拍 MUST **恰好一个** master 的 `arvalid` 被转发到共享侧
- **AND** 另一侧的 `arready` MUST 为 0（不得出现双握手）
- **AND** 第一笔 burst 完成后，grant MUST 转向另一侧

#### Scenario: 写方向 grant 持有到 B 握手

- **WHEN** DMA 侧完成 `aw` 握手并逐拍发出 `wvalid`，但 `bready` 直到 `w_last` 之后才拉高
- **THEN** grant MUST 在 `bvalid & bready` 之前保持不变
- **AND** 用 `w_last` 判完成的实现 MUST 被判为缺陷（该拍之后另一侧即可插队）

#### Scenario: 复位中途清零 grant 与在途标志

- **WHEN** 一笔 burst 在途时 `rst_n` 被拉低并经至少 1 个时钟沿
- **THEN** grant 与在途标志 MUST 清零
- **AND** `rst_n` 释放后 mux MUST 能重新接受请求（不是永久卡死）
