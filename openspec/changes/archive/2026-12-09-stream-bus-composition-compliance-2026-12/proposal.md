# Proposal: 通用互连引擎的 ERR/DECERR + 复位合规（收窄版 · 拆分后）

- **Improvement**: `.rddf/improvements/stream-bus-composition-compliance-2026-12.md`（metis + oracle 各 1 轮已处置）
- **架构依据**: ADR-087 D4 第二表 + §2.5 不变量 #5 #7；主 spec「未映射 MUST 自应答 DECERR 且不挂死」+「互连 MUST 提供低有效复位」
- **前置**: change A 已归档；**硬前置 `stream-bus-composition-mapped-fixes-2026-12`（B1–B4）先于本 change**
- **后置**: 本 change 先于 `stream-bus-compose-full-soc-cutover`

## Why

`EngineMS` 当前「未映射不路由也不发响应」（master 挂死）+「无外部复位入口」，违反 ADR-087 不变量 #5（error responder）与 #7
（复位）+ 主 spec 两条 MUST。**真实意图 = cutover 后 `kErr` 段不挂死、rst_n 通路不断（行为不劣于现状/differential vs golden）**。

## What Changes

1. **ERR/DECERR（per-master · 双方向 · `remaining:=len` · 不碰真实指针）**：
   - 写 + 读各 per-master ERR 状态（**禁止全局 single-outstanding**：会让一个 master 不撤 B/R 挂住其它）。
   - **`remaining := len`，末拍 iff `remaining==0`**（`len+1` 总数在 `awlen=15` 需第 5 位会溢出）。
   - **ERR 不推进任何真实 slave 指针**（`ptr[]/busy[]` 只服务 `route<S`）。
   - 写侧 `act` 到 **B 握手**才清；读侧到末拍 R。
   - **路由锁存**：AW 握手后改 `awaddr` ⇒ W 仍全 ERR 收、B 仍 DECERR。
2. **复位**：wrapper `__io` 根级 `ch_in<ch_bool> rst_n{"rst_n"}` + `EngineMS::build(m,s,desc,ch_bool rst_n)`；
   **产品 build 必须显式传 rst_n**（默认 `true` ≠ 复位安全）；复位并入 `act/route/ptr/err_*`。
3. **护栏**：交付 wrapper 的 rst_n 登记 + R3 判别性用例 + **对实际 wrapper 做中途复位测试**。
4. **已映射零扰动**：V16/V1a mapped 原样复跑（前置 = mapped-fixes）。

## 目标 / 非目标

- **目标**：ERR/DECERR（不挂死 + per-master 双方向隔离）、复位入口、已映射零扰动（依赖 mapped-fixes）。
- **非目标**：B1–B4（在 mapped-fixes）；V1b/V1b′（backlog）；不新增/改主 spec（skip_specs）；不替换产品调用点（cutover 另立）。

## 批次（详见 tasks.md）

- b1 ERR/DECERR（per-master）· b2 复位 · b3 已映射零扰动 + L2/L3 未映射探针处理 + 锚点

## 验证

- AC1–AC16（improvement §3，oracle 补强后）；**恢复 mapped + unmapped + rst_n 的 single-requester golden differential**（AC16）。
- 双后端不构成 ERR 正确性证据 ⇒ 手推逐拍表 + golden differential + 枚举变异。
- s2 是 `Route1x2`（非 EngineMS）⇒ 不受影响、不重写；L2/L3 是 EngineMS 未映射探针 ⇒ 补完整 W/B 或复位清理。

## 用户可见变更

- **仅 example-only 头**（不进库公共面）：`stream_interconnect_s6.h` 增「未映射自应答 DECERR（per-master 写/读）」+「`build(...,rst_n)` 复位入口」；
  无产品调用点改动（cutover 另立 `stream-bus-compose-full-soc-cutover`）。
- **无既有互连（crossbar/matrix/4×4）行为变更**；ctest 不含 EngineMS ⇒ 计数锚点 Δ=0。
- 行为面：`EngineMS` 实例现满足主 spec「未映射 MUST 自应答 DECERR 且不挂死」+「互连 MUST 提供低有效复位」。
