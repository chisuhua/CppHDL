# Proposal: 通用 stream 路由引擎（一期 Lite + Full）+ 5 条互连 spec 的 MODIFIED delta

> **母 improvement**：`.rddf/improvements/stream-bus-composition-2026-12.md`
> **架构依据**：`docs/adr/ADR-087-stream-bus-composition.md`（Accepted 2026-12-07 · oracle 1 + critic 5 · 12 BLOCKER 闭合）
> **证据**：`docs/architecture/2026-12-07-stream-bus-compiler-spike-evidence.md`（Spike A/B/B2/C/D）
> **配套 change**：`stream-bus-composition-purpose-2026-12`（change B · `skip_specs:true` · 只承载 `## Purpose:12-16` 的手工补写）

## Why

现状两个互连实现风格分叉（ADR-087 事实①②）：

- AXI4-Lite 互连（`AxiLiteCrossbar`）的数据面**已由 `chlib` stream 组合子拼接**；
- AXI4 Full 互连（`AxiInterconnect4x4`）**零 stream**：5 通道全部手写 `valid/ready`，
  116 个端口声明、1104 行。

⇒ 同一条互连不变量（`include/axi4/AGENTS.md` 互连层 8 条）要在两份代码里各自维护，
且 full SoC 当前正用 **tie-off + 预留窗口** 硬塞固定的 4×4（`examples/riscv-full-soc/src/rv32i_full_soc_top.h:504-505`、
`full_soc_interconnect_map.h:19-21`：预留窗口「无响应 ⇒ 挂死，不是 DECERR」）。

⇒ 本 change 引入**一个通用路由引擎**（header-only 类模板，`describe()` 内组合 stream），
一期**同时**实例化 Lite 与 Full；并承载与之冲突的 5 条主 spec Requirement 的 MODIFIED delta。

⚠️ **价值定位（诚实，同 ADR-082）**：收益 = 互连不变量**单一实现** + Full 样板收敛，
**不是产品面改善**；本 change 结项时 full SoC 零收益（替换调用点属命名 follow-up
`stream-bus-compose-full-soc-cutover`，触发 = 本 change 的 Full golden 等价通过）。

## What Changes

1. **新增通用引擎**（`include/axi4/` 新头 · 类模板）：`stream_mux`/`stream_demux` 组合的 5 平面路由，
   **MUST NOT** 是 `Component`、**MUST NOT** 产生 module 边界（ADR-087 D5）。
2. **多拍运输 = 打包宽 `ch_uint`**（MSB = last），**不改** chlib 组合子；burst route-lock 在 stream 之外，
   按平面分述（AW/AR = live-until-locked；W/B/R = 握手锁存路由）（ADR-087 D2）。
3. **外部端口面 = 端口结构体（真 `ch_in`/`ch_out`）+ 每实例前缀 + 薄 wrapper Component**（ADR-087 D3/D5）。
4. **Full 抽象先行、Lite 回填在后**（ADR-087 D1.1）。
5. **5 条 MODIFIED delta**（本 change 的 `specs/axi-interconnect-routing/spec.md`）：
   - `AXI 互连层 MUST 锁存路由目标`：登记 live-until-locked 在 `valid && !ready` 窗口用锁存 grant 的偏离；
   - `仲裁 MUST 每方向独立轮转且未获授权的请求 MUST 保持`：登记 `locked`/`grant_lat` 在 `valid` 抬起那拍写入的偏离
     （并同批把「指针只在握手后推进」收紧为「只在该方向事务完成后推进」）；
   - `AXI4-Lite 互联的端口面 MUST 是 19 根 Lite 通道`：显式裁定新引擎（端口结构体形态）**不在该 Requirement 的适用范围**，
     并写明管辖新引擎端口面的口径（`prefix+ident` + 哪条护栏承重）；
   - `AXI 互连层 MUST 为写通道与读通道提供独立的仲裁器`（**第 4 条 · ADR-087 rev.2 D8**）：把第 4 点**读侧半句**
     的字面 `rvalid && rready`（在多拍下是电平 ⇒ 指针反复推进）修正为「事务完成拍握手」，写侧半句逐字保留原文，
     并新增 1 个读侧判别 Scenario；**rev.3 追加**编号点 3 的「在途」粒度限定（`(master, slave, 方向)`）；
   - `同一 slave MUST 串行（写与读各自一套）`（**第 5 条 · ADR-087 rev.3 · 用户裁决**）：明确该限制的粒度 MUST 是
     `(master, slave, 方向)` ⇒ 不同 slave 的在途事务 MUST NOT 阻塞其它 master 对其它 slave 的授权，
     并新增 1 个「异 slave 并发不被阻塞」Scenario ⇒ 消解 `:136` 第 3 点与 `:369` 的冲突。

## 目标 / 非目标

**目标**：引擎本体 + Full 描述符 + 薄 wrapper（Full）落地；5 条 MODIFIED delta；既有 3 互连零回归。

**非目标**（ADR-087 D6 + §5.3）：不做自动地址分配；不做协议自动转换；不泛化 >64 位数据面；
不改 chlib multi-beat 能力；不改 ADR-042 D5；**本 change 不替换** full SoC 的调用点（另立 follow-up）。

## 实施批次（详见 tasks.md）

- **P0** live-until-locked spike（机判：PASS/FAIL + 非 0 退码）—— 未过不得宣称 D2 形态成立；
- **P1** 4 个文本护栏扩展 + 窗口守卫 G1/G4/G5（**先于**引入端口结构体到 product 面）；
- **P2** spike 源码入库 + 73 位 payload/端口结构体形态的产物面前置门；
- **P3** 通用引擎 + Full 描述符 + 薄 wrapper（Full）+ 本 change 的 5 条 MODIFIED；
- **P4** Lite 回填 + 薄 wrapper（Lite）（前置 = P3 的 V1a/V16 全绿）。

## 验证

按 `.rddf/improvements/stream-bus-composition-2026-12.md` §3 的 V1a–V21 + 前置门 + 规范面，
双后端 + 手推期望值；实测证据落 `.rddf/reviews/stream-bus-composition-2026-12-verify.md`。

## 已裁定（ADR-087 rev.2 / rev.3 D8，不阻塞本 change 立项）

V13 把**读侧指针轮转**从 `spec.md:149` 字面 `rvalid && rready` 收紧的问题，**已由 ADR-087 rev.2 D8 裁定**：
字面 `rvalid && rready` 在**多拍**下是电平（每个响应握手拍都成立）⇒ 指针反复推进 ⇒ 属**条款缺陷**
（不是可两解措辞）⇒ 走**第 4 条 MODIFIED delta**（读侧半句改为「事务完成拍握手」，写侧保持原文）
+ 新增 1 个读侧判别 Scenario。

⚠️ **rev.3 扩充**（用户裁决 2026-12-08）：**⑰ 提升为第 5 条 MODIFIED** —— `:136` 第 3 点的「无在途事务」
未限定粒度（字面读作**全局**在途）⇒ 与 `:369`「不同 slave 的并发事务 MUST NOT 被阻塞」**冲突**
⇒ 按 `:136` 第 3 点实现即得**全局串行化** ⇒ ⇒ 第 5 条改 `:364`「同一 slave MUST 串行」明确粒度 +
第 4 条块内给 `:136` 第 3 点补粒度限定 ⇒ ⇒ delta 由 4 条增至 **5 条**。
⚠️ **rev.3 同时订正**：`:152` 的推导不成立（`:152` 约束 grant 非指针）⇒ 论证支点改为「条款自相矛盾 + 不可实施」。

详见 `docs/adr/ADR-087-stream-bus-composition.md` §2.8 与 `design.md` §6；
逐字 delta + **真断言**见 `docs/architecture/2026-12-08-adr-087-rev2-d8-delta-handoff.md`。

## 用户可见变更

- **新增头（example-only，不进库公共面）**：`include/axi4/stream_interconnect.h`（Full 端口结构体 + 窗口描述符）、
  `stream_interconnect_s6.h`（通用引擎 `EngineMS`）、`stream_interconnect_lite.h`（Lite adapter）。均已登记
  `example-only-headers` + 公开符号面；**无产品调用点改动**（cutover 另立 `stream-bus-compose-full-soc-cutover`）。
- **主 spec 变更**：归档时把 **5 条 MODIFIED** 合并进 `openspec/specs/axi-interconnect-routing/spec.md`
  （路由锁存 / 在途门控 / 独立仲裁 / 地址映射 / error responder 等口径按 ADR-087 rev.4 收敛）。
- **无既有互连行为变更**（D5：只新增引擎 + golden 对照，不重写 `AxiInterconnect4x4` / `AxiLiteCrossbar`）。
