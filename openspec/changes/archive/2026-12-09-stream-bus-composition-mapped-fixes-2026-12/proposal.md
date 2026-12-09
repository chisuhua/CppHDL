# Proposal: EngineMS 的 mapped/命令面缺陷修复（cutover 硬前置）

- **Improvement**: `.rddf/improvements/stream-bus-composition-mapped-fixes-2026-12.md`
- **架构依据**: ADR-087 V18/B8-B9（live-until-locked）· 不变量 #1（路由锁存）· V5（响应载荷在途门控）· 主 spec「AXI 互连层 MUST 锁存路由目标」
- **前置**: change A（`stream-bus-composition-2026-12`）已归档（EngineMS 已交付）
- **后置**: 本 change 先于 `stream-bus-composition-compliance-2026-12`（ERR/复位）与 `stream-bus-compose-full-soc-cutover`

## Why

oracle 审查发现 `EngineMS` 的 **mapped/命令面**有 4 项缺陷（V16 单请求者 / S6 异 slave 看不到），其中 B1/B2 **使「已映射零扰动」
不成立**——引擎在已映射路径上也不满足 spec/ADR，cutover 会把缺陷带进产品：

- **B1** 命令平面无 live-until-locked（`stream_interconnect_s6.h:83-115` 组合 grant 每拍选 payload ⇒ stall 中 master/payload 会变）。
- **B2** mapped 空闲响应载荷未按 `act` 回零（`:174-183` / `:285-300`；golden 用 `wr_active/rd_active` 门控）。
- **B3** `FullWindowDesc` 无窗口重叠 `static_assert`；窗口守卫只登记旧三件。
- **B4** Lite adapter `awprot/arprot` 恒置 0（`stream_interconnect_lite.h:148,153`；golden 转发 PROT）。

## What Changes

- **B1**：AW/AR 命令面加 `grant_lat` 锁存（空闲用组合当拍 grant 保 0 拍；stall 期用锁存值不变；`fire` 后解锁）。
- **B2**：`bid/bresp/rdata/rid/rresp/rlast` 按 `(~act)` 回零。
- **B3**：`FullWindowDesc` 加两两不重叠类作用域 `static_assert`；新描述符/窗口表登记进窗口守卫。
- **B4**：Lite adapter `slave_out` 透传 `awprot/arprot`。

## 目标 / 非目标

- **目标**：使 EngineMS 在 mapped/命令面**符合**既有 spec/ADR（B1–B4）+ 判别性用例。
- **非目标**：ERR/DECERR 与复位（在 compliance change）；不新增/修改主 spec；不替换产品调用点（cutover 另立）。

## 批次（详见 tasks.md）

- b1 B1 live-until-locked · b2 B2 空闲响应回零 · b3 B3 窗口守卫 · b4 B4 Lite PROT · b5 回归 + 收口

## 验证

- AC1–AC6 见 improvement §3；双后端不构成正确性证据 ⇒ 手推 + golden 对照 + 枚举变异。
- V16/V1a mapped 复跑 + 既有 3 互连零回归；`verify_axi_window_overlap_guard.sh` / `verify_openspec_delta.sh`（skip_specs）全绿。

## 用户可见变更

- **仅 example-only 头（不进库公共面）**：`stream_interconnect_s6.h`（命令面 live-until-locked · 空闲响应载荷回零 · AW/AR PROT 转发）、
  `stream_interconnect.h`（`FullWindowDesc` 由运行期 `windows[N]` 改为编译期 `Map` 形态，接入窗口重叠守卫）、
  `stream_interconnect_lite.h`（`LiteWindowDesc` 守卫 + 内部 signals 增 3 位 `awprot/arprot` + adapter 透传）。
- **无产品调用点改动 / 无新公开库 API**（这些头是 ADR-087 引擎的 example-only 交付物，cutover 另立）。
- **无既有互连（crossbar/matrix/4x4）行为变更**；ctest 不含 EngineMS ⇒ 计数锚点不变。
