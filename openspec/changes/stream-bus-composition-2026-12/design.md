# Design: 通用 stream 路由引擎（推导与证据载体）

> 本文件承载**推导 / 逐文件裁决 / 悬案**，**不是**决策文档（决策在 ADR-087）。
> 正文目标 ≤ 250 行由本文件的"放过程推导"兑现；ADR 正文只留决策 + 前瞻判据。

## 1. 引擎与既有互连的边界

- 引擎 = header-only **类模板**，在宿主（薄 wrapper `Component`）的 `describe()` 内被内联组合。
  **MUST NOT** 是 `Component` / `ch_module` ⇒ 不产生 module 边界、无自己的 `__io`。
- 理由（ADR-087 D5）：若引擎自己是 `Component`，它要 O(N) 引擎端口面 + 接线，
  D3 的"19–30 根 → 1 行"代价陈述不成立；且窗口 `static_assert` 需**类作用域**（函数模板会静默失效）。
- 薄 wrapper `Component` = 持有 `__io`（端口结构体实例）+ 描述符；`describe()` 里实例化引擎并接线。

## 2. 事务抽象方向 = 由 Full 定义（D1.1）

一笔事务 = 带 `last` 的 beat 流。Lite 的打包 payload 里 `last` 恒为常量 1 ⇒ 引擎"等 `last` 才释放 active /
才轮转"对 Lite 天然退化为单拍释放。

反序（先 Lite 后 Full）的两个方向静默错（ADR-087 D1.1）：
- Lite 泄漏进 Full：`active` 首拍清 ⇒ Full 后续 R beat 被继续从从口消费并静默丢弃 ⇒ master 等 `rlast` 悬挂；
- Full 泄漏进 Lite：Lite pack 不含 `last` ⇒ 引擎"等 last 释放" ⇒ `last` 恒 0 ⇒ `wr_act` 永不清零 ⇒
  第 2 笔起 `awready` 恒 0（第一笔能过、第二笔挂死，单笔激励抓不到）。

⇒ 实施顺序机械保证：P3 交付清单文件级枚举且 MUST NOT 含 Lite 实例；P4 前置 = P3 的 V1a/V16 全绿。

## 3. route-lock 平面分述（D2）与局部推导

| 平面 | 选择信号 | 更新 / 保持 |
|---|---|---|
| AW / AR（命令，单拍） | **live-until-locked**：空闲 `live_grant`，`valid && !ready` 用 `grant_lat` | 空闲组合 0 拍；首次 `valid` 那拍写 `grant_lat`；fire 后解锁 |
| W（写数据，多拍） | AW 握手锁存的 `wr_route` | 保持到 B 握手 |
| B / R（响应，多拍） | 握手锁存 `wr_route` / `rd_route` | B 保持到 B 握手；R 保持到末拍 `rlast` |

**为什么不是 blanket "所有 select 都寄存器"**：会强加 +1 拍、破坏 V1a/V16 的逐拍等价。
**为什么不是"全程组合活 grant"**：`round_robin_selector::grant` 是 `request` 的纯组合函数
（`chlib/selector_arbiter.h`）⇒ 另一 master 在 stall 窗口加入 ⇒ grant 切换 ⇒ 从口 payload 变值（Spike C 实测 `0xA5→0x13C`）。

**trilemma（live-until-locked 同时满足三条）**：
1. 保 0 拍等价（空闲用 `live_grant`）；
2. 保 stall 稳定（`valid && !ready` 用 `grant_lat`）；
3. 不违反 spec「握手决策用当拍 grant」（首次握手决策用 `live_grant`；偏离只落在 spec 未覆盖的 stall 窗口）。

⚠️ 第 3 点是 `spec.md:93-95` 的解释——需 MODIFIED delta 登记（本 change 已承载）。

## 4. 窗口表契约二义的处理（metis 修订）

- Lite：`AxiLiteMapWindow{base, size, target}`（`include/axi4/axi_lite_crossbar.h` 读 `w.target`）。
- Full：`AxiAddrWindow{base, size}` 且**下标 == 从口下标**（`include/axi4/interconnect_common.h`；
  `examples/riscv-full-soc/src/full_soc_interconnect_map.h` 明写无 `target`）。
- ⇒ 通用引擎 **MUST 由描述符提供「地址 → 路由档」映射函数**，两种 Map 各自由描述符适配，
  **MUST NOT** 强行统一成某一种结构（否则 `FullSocInterconnectMap` 不兼容 ⇒ 违反 V9）。
- V15（DECERR 用非默认映射）须 Lite / Full **各一个**非默认 Map。

## 5. 端口面形态与已知代价

- 形态：端口结构体（成员真 `ch_in`/`ch_out`，构造时 `prefix + "name"`）+ 薄 wrapper `__io`。
- 代价（Spike B2 实测）：`cpp_member = 前缀 + 成员名`（不是 C++ 路径 `io().m.a`）；
  4 个文本护栏对结构体形态失明 ⇒ P1 必须先扩展。
- 数量随 N 变已有解（Spike D：`vector<unique_ptr<port>>` + 循环命名），但访问语法变索引式；
  本 change 选具名结构体实例（每实例一行）是为可读性，不是被迫。

## 6. 悬案（**已裁定** · ADR-087 rev.2 D8）

> **状态**：已裁定（2026-12-08 · ADR-087 rev.2 D8）⇒ 不再是悬案。下列保留作为取舍记录。

V13 把读侧指针轮转从 `spec.md:149` 字面 `rvalid && rready` 收紧的问题，**裁定 = 第 4 条 MODIFIED**：
- **选 (i) 升为第 4 条 MODIFIED**（`spec.md:136` 第 4 点）：字面 `rvalid && rready` 在**多拍**下是**电平**
  （每个响应握手拍都成立）⇒ 指针反复推进 ⇒ 违反 `spec.md:153`「在途 master 保持授权直到事务完成」
  与同 spec `:492-493`「读方向完成握手 = `r_valid & r_ready & r_last`」⇒ 属**条款缺陷**（不是可两解措辞）。
  改法 = **读侧半句**改为「当前获授权 master 的读事务在响应通道上的事务完成拍握手」，
  **写侧半句逐字保留主 spec 原文**（`bvalid && bready`；写侧归属措辞问题登记为 ADR-087 残留⑯，本 delta 不碰），
  **编号点 1/2/3/5 与原有 2 个 Scenario 逐字保留**，新增 1 个读侧判别 Scenario。
- **(ii) 契约解释、不改 spec**：**否决** —— 字面与 `:147`/`:153`/`:492-493` 自相矛盾，"解释"只能靠读者自觉替换字面
  ⇒ 下一个实现者照字面写即指针反复推进（公平性 / 推进语义违反）。
- **(iii) ADDED 新 Requirement**：**否决** —— ADDED 只增不替 ⇒ 字面仍错 ⇒ 缺陷未消，且与 `:136` 并存冲突。
- **兄弟条款 `:350-362` 同批收紧**：其第 2 个 bullet「指针只在握手后推进」改为「只在该方向事务完成后推进
  （MUST NOT 每拍自转，MUST NOT 在每个响应握手拍都推进）」。

⚠️ **V13 判别力（rev.2 订正）**：指针**不是端口** ⇒ MUST NOT 靠「中途路由」观测（锁存路由保证，与指针无关）
⇒ MUST 观测「完成后的下一笔授权顺序」。⚠️ **模数盲区**：beat 数 ≡ 1 (mod M) 时两种实现的指针终态相同 ⇒ 变异恒绿
⇒ 判别激励 = `M = 4` · `len = 1`（2 beat）· 复位后 `start = 0` ⇒ 合规下一授权 = m1、每拍推进 = m2。

逐字 delta + 机械断言见 `docs/architecture/2026-12-08-adr-087-rev2-d8-delta-handoff.md`。完整论证见 ADR-087 §2.8。

## 7. 价值兑现 follow-up

`stream-bus-compose-full-soc-cutover`（替换 full SoC 的 `AxiInterconnect4x4` 调用点 + 去 tie-off/预留窗口）。
触发 = 本 change P3 交付 + V16 Full golden 等价通过。本 change 结项**不含**该收益。

## 8. 正交 BACKLOG

既有 `AxiInterconnect4x4` 全局 grant-hold 过阻塞（`axi_interconnect_4x4.h` 的 `any_act`）违反
`spec.md:369`「不同 slave 的并发 MUST NOT 被阻塞」⇒ 另立 change 修；本 change 的 V1b″ 提供其反向判据。
