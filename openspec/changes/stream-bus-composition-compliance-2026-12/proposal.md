# Proposal: 通用互连引擎的 spec 合规补齐（ERR/DECERR · 复位窗口 · 已映射零扰动）

- **Improvement**: `.rddf/improvements/stream-bus-composition-compliance-2026-12.md`（metis 1 轮已过 · P0 形态门已过）
- **架构依据**: ADR-087 D4 第二表 + §2.5 不变量 #5 #7（**已签批，本 change 不改架构**）
- **前置**: change A（`stream-bus-composition-2026-12`）已归档（`archive/2026-12-09-…` · EngineMS + Lite adapter 已交付）
- **后置**: 本 change 是 `stream-bus-compose-full-soc-cutover` 的**硬前置**

## Why

`EngineMS`（`include/axi4/stream_interconnect_s6.h`）当前「未映射地址不路由也不发响应」+「无外部复位入口」，违反：

- 主 spec `:378`「未映射地址 MUST 由互连自应答 DECERR **且不挂死**」—— master 会永久挂死。
- ADR-087 §2.5 不变量 #5（error responder：读出 `len+1` 拍 + 末拍 `rlast=1` + `rdata=0`；写入收满 `len+1` 个 W beat 后才置 `bvalid` + `bresp=DECERR` + `bid` 回显 `awid`）。
- ADR-087 §2.5 不变量 #7 + 主 spec `:214`（互连 MUST 提供低有效复位）—— 引擎无复位入口；既有 `AxiInterconnect4x4`/`AxiLiteCrossbar` 均带 `ch_in<ch_bool> rst_n`，切产品会**打断已接好的 rst_n 通路**。

> **真实意图（metis）**：cutover 换成 `EngineMS` 后，full SoC 的 7 个 `kErr` 段**不得挂死**、rst_n 通路**不得被断**
> ⇒ 验收口径 = **行为不劣于现状（differential vs golden）**，非「引擎满足 spec」。

## What Changes

1. **ERR/DECERR（per-master · 单一实现 · `len` 计数）**：`err_w_busy[i]`/`err_w_remaining[i]`/`err_w_id[i]` +
   读侧 `err_r_*[i]`。**MUST NOT** 复制 golden 的全局单例（会令某 master 不 `bready` 时阻滞其它 master 的未映射响应）。
   拍数用 `awlen`/`arlen`（LiteAdapter `len≡0` ⇒ 天然 1 拍）。ERR 事务内 W/B 锁存路由（防把后续 W 转发给真实 slave）。
2. **复位**：wrapper `__io` **根级** `ch_in<ch_bool> rst_n{"rst_n"}`（V6 口径）+ `EngineMS::build(m, s, desc, ch_bool rst_n = ch_bool(true))`
   （默认参数 ⇒ 12 既有 fixture 零改动）；引擎内部 `act/route/ptr/ERR` 寄存器复位并入 `rst_n`。
3. **护栏**：交付 wrapper 的 `rst_n` 登记 + R3 判别性用例（P0 形态门已证 R2 会对 `include/` 下的 wrapper 判红）。
4. **已映射零扰动 + s2 重写**：V16/V1a（mapped）原样复跑；`tests/fixtures/full_ic_skeleton/s2_route_1x2.cpp` 按 ERR 重写
   （其未映射 AW 会真握手 ⇒ 原期望必红）。

## 目标 / 非目标

- **目标**：ERR/DECERR 自应答（不挂死 + per-master 隔离）、根治复位入口、已映射零扰动、s2 重写、护栏登记。
- **非目标**：V1b/V1b′（EngineMS 层轮转 · 移出，见 improvement §2.3/§5 backlog）；不新增/修改主 spec；不替换产品调用点（cutover 另立）。

## 实施批次（详见 tasks.md）

- b0 P0 形态门（**已完成** · §2.4）
- b1 ERR/DECERR（per-master · 写状态机 + 读流式）
- b2 复位窗口（`rst_n` 参数 + 复位并入 + 登记 + 判别性用例）
- b3 已映射零扰动 + s2 重写 + 计数锚点 + 手推逐拍表

## 验证

- 行为判据 AC1–AC15 见 improvement §3（按行为定义、去重；V3/V11/V17 为映射表）。
- **双后端不构成 ERR 正确性证据**（同源结构性失明）⇒ 正确性靠「手推逐拍表 + golden 单请求者 mapped 对照 + 枚举变异」。
- `verify_openspec_delta.sh`（skip_specs 一致性）/ docs-links / registry / rst_n-wiring 全绿。
