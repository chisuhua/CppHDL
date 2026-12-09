# Design: stream-bus-composition-compliance-2026-12

> 实现既有契约（ERR/复位），不新增架构。前置 = `stream-bus-composition-mapped-fixes-2026-12`（B1–B4）。

## 1. ERR/DECERR（per-master · 双方向 · `remaining:=len` · 不碰真实指针）

**状态**（per master `i`）：写 `err_w_busy[i]`/`err_w_remaining[i]`/`err_w_id[i]`；读 `err_r_*[i]`。

- **必须 per-master（禁全局单例）**：golden 的全局 `err_w/r_can_accept` 进入所有 master 的 AW/AR ready（`axi_interconnect_4x4.h:371-375,600-623,650-672`）
  ⇒ 一个 master 的 ERR 响应不被接受会挂住**其它** master ⇒ 违反「不挂死」。**读侧同理**。
- **计数口径 = `remaining := len`**，末拍 iff `remaining==0`（首 W/R 在 `len=0` 即末拍；`remaining>0` 才递减）。
  **理由**：`len+1` 总数在 `awlen=15`（`ch_uint<4>`）需第 5 位 ⇒ 溢出；golden 亦用此口径（`axi_interconnect_4x4.h:1019-1024`）。
- **ERR 不推进任何真实 slave 指针**：`route[i]=S` 是 ERR 哨兵；`ptr[]/busy[]` 只服务 `route<S`；无独立 ERR 仲裁指针。
- 写侧 `act` 保持到 **B 握手**才清（**不随末 W**）；读侧到末拍 R 握手才清。
- **路由锁存（防静默数据损坏）**：AW 在未映射地址握手后记 `err_w` 靶 ⇒ W 全由 ERR 收，即便 master 改了 `awaddr`（否则 W 被转发给真实 slave）。
- **复位是 `next` 最外层分支**。

## 2. 复位（wrapper 根级 rst_n · 必须对实际 wrapper 证行为）

- 引擎非组件（D5）⇒ 无引擎端口。形态 = wrapper `__io(... ch_in<ch_bool> rst_n{"rst_n"}; ...)` + `EngineMS::build(m,s,desc,rst_n)`。
- ⚠ **默认 `true` ≠ 复位安全**：wrapper 驱动 rst_n ≠ 传进 build。**产品 build MUST 显式传 rst_n**；fixture 走显式 no-reset 入口。
- 引擎把 `act/route/ptr/err_*` **以及 mapped-fixes 新增的命令锁状态 `grant_lat/locked`（每 slave 每方向）** 复位并入 rst_n（同窗口）。
  ⚠ **AW/AR stall 中途复位**：若 lock 残留，释放后可能继续选陈旧 grant，甚至因无新 `fire` 而无法解锁 ⇒ MUST 纳入复位清单。

## 3. 护栏（P0 门已过）

- `input_port_registry.py R2` 扫 `include/**/*.h`、花括号栈把 `__io(... rst_n{"rst_n"})` 归属到 **wrapper 类** ⇒ 未登记即红（P0 探针实证）。
  ⇒ 交付 wrapper 登记 `{Wrapper}.rst_n` + R3 判别性用例。R2 不扫 `examples/` ⇒ wrapper 落 `examples/` 则 design 登记缺口。
- **对实际交付 wrapper**（非仅测试专用 wrapper）做中途复位行为测试。

## 4. 已映射零扰动 + L2/L3（前置 mapped-fixes）

- V16/V1a（mapped）原样复跑逐拍全绿（AC10）——**前置 = mapped-fixes 的 B1/B2 已修**（否则此项建立在缺陷底座上）。
- **s2 澄清（oracle）**：`s2_route_1x2.cpp` 用 `Route1x2`（`stream_interconnect_s2.h`），**不是 EngineMS** ⇒ 不受本 change 影响、不需重写。
- **L2/L3**（`EngineMS<2,2>/<2,7>`）是真正的未映射探针：本 change 落地后其未映射 AW 会**真握手**进入等待 W 的在途事务；
  现有断言只看「无从口收到」⇒ **可能仍绿（假绿）** ⇒ MUST 补完整 W/B 或明确复位清理。

## 5. AC ↔ V 映射

| AC | 旧编号 |
|---|---|
| AC1 写 / AC3 Lite | V11 |
| AC2 读 | V3 |
| AC9 复位 | V17 |
| V1b/V1b′ | 移出 backlog |

## 6. 双后端边界

ERR/复位同源 ⇒ 双后端 parity 结构性失明。证据 = 手推逐拍表 + **mapped+unmapped+reset 的 single-requester golden differential** + 枚举变异。
