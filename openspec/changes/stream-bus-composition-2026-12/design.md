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

## 6. 悬案（**已裁定** · ADR-087 rev.2 / rev.3 D8）

> **状态**：已裁定（2026-12-08 · ADR-087 rev.2 D8 + rev.3 扩充）⇒ 不再是悬案。下列保留作为取舍记录。

V13 把读侧指针轮转从 `spec.md:149` 字面 `rvalid && rready` 收紧的问题，**裁定 = 第 4 条 MODIFIED**：
- **选 (i) 升为第 4 条 MODIFIED**（`spec.md:136` 第 4 点）：字面 `rvalid && rready` 在**多拍**下是**电平**
  （每个响应握手拍都成立）⇒ 指针反复推进 ⇒ **仲裁顺序 / 公平性偏差**
  （⚠️ **rev.3 订正**：原理由「违反 `:152`」**不成立** —— `:152` 约束 **grant** 非指针；既有实现用
  `select(any_act, act, rr)`（`axi_interconnect_4x4.h:333-337`）保住 grant ⇒ 指针推进**不吊销**授权。
  ⇒ **论证支点 = 条款自相矛盾（`:147` 总则 vs `:149` 展开式）+ 与同 spec `:492-493` 冲突**，
  **不是**「行为危险」⇒ ⇒ 后果仅**仲裁顺序 / 公平性偏差**，**不含**数据损坏 / 错路由 / 挂死
  （`:99-100` 的 W/B/R 锁存路由保证后续 beat 回到原 master））。
  改法 = **读侧半句**改为「当前获授权 master 的读事务在响应通道上的事务完成拍握手」，
  **写侧半句逐字保留主 spec 原文**（`bvalid && bready`；写侧归属措辞问题登记为 ADR-087 残留⑯，本 delta 不碰），
  **编号点 1/2/5 与原有 2 个 Scenario 逐字保留**，新增 1 个读侧判别 Scenario。
- **(ii) 契约解释、不改 spec**：**否决** —— 字面与 `:147`/`:492-493` 自相矛盾，"解释"只能靠读者自觉替换字面
  ⇒ 下一个实现者照字面写即指针反复推进（公平性 / 仲裁顺序偏差）。
- **(iii) ADDED 新 Requirement**：**否决** —— ADDED 只增不替 ⇒ 字面仍错 ⇒ 缺陷未消，且与 `:136` 并存冲突。
- **(iv) 第 5 条 MODIFIED（`spec.md:364`「同一 slave MUST 串行」）**：**rev.3 · 用户裁决采用** ——
  `:136` 第 3 点的「无在途事务」**未限定粒度**（字面读作**全局**在途）⇒ 与 `:369`
  「不同 slave 的并发事务 MUST NOT 被阻塞」**冲突** ⇒ 按 `:136` 第 3 点实现即得**全局串行化**
  ⇒ ⇒ 第 5 条明确粒度 MUST 是 `(master, slave, 方向)` + 新增 1 个「异 slave 并发不被阻塞」Scenario
  ⇒ ⇒ **`:369` 的既有文字逐字保留**（它是对的）⇒ 冲突方在 `:136` 第 3 点。
  ⚠️ **载体约束（实测）**：`:136` 与 `:364` 是两条不同 Requirement ⇒ MUST 落在**两个不同的 MODIFIED 块**；
  `:136` 的第 3 点粒度限定**并入第 4 条块** ⇒ ⇒ **MUST NOT** 让同一 Requirement 出现两条 MODIFIED
  （实测 `openspec validate --strict` 报 `Duplicate requirement in MODIFIED`）。
- **兄弟条款 `:350-362` 同批收紧**：其第 2 个 bullet「指针只在握手后推进」改为「只在该方向事务完成后推进
  （MUST NOT 每拍自转，MUST NOT 在每个响应握手拍都推进）」。

⚠️ **V13 判别力（rev.2 订正 + rev.3 补前提 + rev.4 订正/补）**：指针**不是端口** ⇒ MUST NOT 靠「中途路由」观测（锁存路由保证，与指针无关）
⇒ MUST 观测「完成后的下一笔授权顺序」。⚠️ **模数盲区**：beat 数 ≡ 1 (mod M) 时两种实现的指针终态相同 ⇒ 变异恒绿
⇒ 判别激励 = `M = 4` · `len = 1`（2 beat）· 复位后 `start = 0` ⇒ 合规下一授权 = m1、每拍推进 = m2。
⚠️ **rev.3 补三条前提**：① **其余全部 master 的请求 MUST 均指向 m0 本次读的同一 slave**（否则 per-slave 并发引擎
会在在途期间即授权它们 ⇒「下一笔授权」无定义）；② **m0 在完成后 MUST 亦对同一 slave 重新提出请求**
（否则 `M = 2` 形态下合规与每拍推进**都授权 m1** ⇒ 恒绿）；③ **被测实现的指针表示 MUST 先钉死**
（位置型 vs one-hot —— `round_robin_selector` 的 one-hot `last_grant` 形态下「每拍推进」**幂等** ⇒ 变异恒绿）。
⚠️ **rev.4 订正（critic SF-5）**：③ 的正确表述是「**判据 MUST 与表示相容**」——**MUST NOT** 要求「指针 MUST 为位置型」
（与 D4 冲突：D4 规定新引擎走 `round_robin_selector` = **one-hot**）⇒ ⇒ one-hot 形态 MUST 改用**源码级判据**
（断言 `ch_reg->next` 的更新条件只含完成事件 + `--self-test` 投毒）。
⚠️ **rev.4 补（critic SF-6）**：MUST **另加一条判据观测「在途期间对另一 slave 的新授权顺序」** ——
抓「在**首拍**（非末拍）推进」这一最可能的 Full 误移植（终态相同、只在 burst 途中的授权决策上可观测）。

逐字 delta + **真断言**见 `docs/architecture/2026-12-08-adr-087-rev2-d8-delta-handoff.md`。完整论证见 ADR-087 §2.8。

## 7. 价值兑现 follow-up

## 7. 价值兑现 follow-up

`stream-bus-compose-full-soc-cutover`（替换 full SoC 的 `AxiInterconnect4x4` 调用点 + 去 tie-off/预留窗口）。
触发 = 本 change P3 交付 + V16 Full golden 等价通过。本 change 结项**不含**该收益。

## 6b. P3 实现记录（**切片式推进** · 2026-12-08）

> 过程日志按「三层分离」外移到本节（不进 ADR 正文）；可执行判据见 `tests/fixtures/full_ic_skeleton/`。

- **为何切片**：一次把 1104 行的 4×4 逻辑用 stream 组合重写为 M×S，会在多处 bug 交织时无法定位
  （首轮尝试 362 行写路径因 `awvalid` 门控不通回退）。⇒ 改为 7 个**独立可验证**切片。
- **切片与判据**（`bash tests/fixtures/full_ic_skeleton/run_all.sh` 一键回归，全 PASS）：
  | 切片 | 文件 | 覆盖 |
  |---|---|---|
  | S1 | `s1_pass_through.cpp` | 1×1 五平面直通（AW/W/B/AR/R 全字段 + 反向 ready）|
  | S2 | `s2_route_1x2.cpp` | 1×2 地址路由（decode 选 slave + 未映射不转发 + B/R 反查）|
  | S3 | `s3_arb_2x1.cpp` | 2×1 命令平面 round_robin 仲裁 + 争用轮转（m0wins=3/m1wins=3/switches=5）|
  | S4 | `s4_write_2x1.cpp` | 2×1 写侧完整（act + 同 slave 串行 + W 在途转发 + B 反查）|
  | S5 | `s5_full_2x1.cpp` | 2×1 完整（写+读+**完成转指针** + 读写独立并存）|
  | S6 | `s6_generic_2x2.cpp` | M×S 通用（per-slave 仲裁 + per-slave 串行）|
  | V16 | `v16_equiv_4x4.cpp` | 新引擎 4×4 vs `AxiInterconnect4x4` 单请求者逐拍等价（24 比对）|
- **CppHDL 观测纪律（踩坑固化）**：`tick()` 的 posedge 就是握手点 ⇒ 握手 / act 置位 / 指针推进 /
  多拍推进**全在同一 tick 内**发生 ⇒ tick 后读到的是「下一态」。故**任何「握手当拍的组合输出」
  （awvalid/wdata/bvalid/rlast…）MUST 在 `ready=0` 时观测**，握手单独用 `ready=1` 推进（两步分离）。
  S4/S5 早期的「awvalid=0 / rlast=0」误判皆源于此（引擎逻辑正确）。
- **`ch_reg` 初值**：无初值 ctor（`ch_reg(const std::string&)`）会让仿真初值不确定 ⇒
  状态寄存器 MUST 用带初值构造（`ch_reg<T>(0_b/0_d)`）；`std::vector<std::unique_ptr<ch_reg<T>>>` + `make_unique<T>(init)`。
- **V16 揭示的两个接口差异（非引擎 bug · 如实登记）**：
  1. **`rst_n` 端口**：`AxiInterconnect4x4` 有 `ch_in<ch_bool> rst_n`（`wr_active`/`b_hs` 受 `!rst_n` 复位），
     新引擎用 `ch_reg` 初值、**无外部 reset 端口** ⇒ ⇒ V16 MUST 驱动 ref 的 `rst_n=1`，否则其 `wr_active`
     恒复位 ⇒ 握手后仍转发一拍（与新引擎差一拍）⇒ ⇒ **切到新引擎时，产品 wrapper 的复位策略 MUST 显式对齐**
     （新引擎当前依赖 `ch_reg` 初值 + 无端口复位；若产品需要端口复位，P4/调用点替换时补）。
     ⚠️ **V1a（Lite）同源确认**（2026-12-09）：`AxiLiteCrossbar` **也有** `ch_in<ch_bool> rst_n`（`axi_lite_crossbar.h:84`，
     `:509` 用 `!rst_n` 复位）⇒ V1a MUST 同样驱动 ref 的 `rst_n=1`。⇒ ⇒ **该差异对 Full/Lite 两线都成立**
     （既有 3 互连中的 `AxiInterconnect4x4` 与 `AxiLiteCrossbar` 均带 rst_n 端口，新引擎均不带）。
  2. **无请求拍 payload**：新引擎 `pick` 无请求时默认选 m0（透传其 awaddr），4×4 无选中给默认 0
     ⇒ ⇒ 协议上 payload 仅 `valid=1` 有效 ⇒ 比对/消费者 MUST 只在 `valid=1` 时读 payload。
     ⚠️ V1a（Lite）同型：awaddr/wdata/wstrb/araddr/rdata/rresp 均只在对应 valid=1 时比对。

## 8. 正交 BACKLOG

既有 `AxiInterconnect4x4` **与** `AxiLiteMatrix2x2` 的**全局** grant-hold 过阻塞
（`axi_interconnect_4x4.h:333-337` / `axi4_lite_matrix.h:292-294` 的 `any_act`）违反
`spec.md:369`「不同 slave 的并发 MUST NOT 被阻塞」⇒ 另立 change 修（**已提级** = 紧邻 change；
载体 = `.rddf/checks/axi-interconnect-residuals-backlog.md` 的 `axi-interconnect-4x4-global-grant-hold`）；
本 change 的 V1b″ + 第 5 条 MODIFIED 新增的 Scenario 提供其反向判据。
⚠️ **`AxiLiteCrossbar` 不在此列** —— 它靠 `wr_busy[j]`（per-slave）本就合规。
