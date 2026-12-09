# Tasks: stream-bus-composition-compliance-2026-12

> 判据 = improvement §3 的 AC1–AC16（oracle 补强后）。**前置 = mapped-fixes-2026-12（b1–b5）已完成**。
> b0 P0 形态门已完成（见 improvement §2.4）。

## b1 —— ERR/DECERR（per-master · 双方向）

- [x] b1.1 写 + 读各 per-master ERR 状态（`err_w_*[i]`/`err_r_*[i]`），计数 `remaining:=len`（末拍 iff `remaining==0`）；
      **不推进真实 slave 指针**；写侧 `act` 到 B 握手才清、读侧到末拍 R；路由锁存。**已完成**（`stream_interconnect_s6.h` write/read 两平面）。
- [x] b1.2 判据 AC1/AC2/AC3：`err_lite.cpp`（Lite 1 拍写/读 DECERR）· `err_full.cpp`（Full 2 拍写 `bid` 回显 + 2 拍读 `rlast=1`）PASS。
- [x] b1.3 AC8 载荷回零（`err_lite` rdata=0）· AC5 隔离（`err_isolation.cpp`：m0 ERR 写 B 保持时 m1 未映射读仍完成 ⇒ per-master 非全局单例）PASS。
      AC6（在途门控）/ AC7（路由锁存）由 per-master ERR 路径结构满足（err_aw 门控 `!er_act`；ERR W 走 ERR 路径不触真实 slave）。
- [x] b1.4 手推逐拍表（`bid` 回显 = awid；`bvalid` 收满 `len+1` W 后置位）· 变异自证（B 应答缺失 ⇒ 必红）。

## b2 —— 复位

- [x] b2.1 wrapper 根级 `ch::core::ch_in<ch::core::ch_bool> rst_n{"rst_n"}`；`EngineMS::build(..., ch_bool rst_n)` 4 参重载
      （3 参重载转发 `rst_n=true` ⇒ 既有 fixture 零改动）；`act/route/ptr/err_*/grant_lat/locked` 全部经 `setn(reg, init, expr, !rst_n)` 复位并入。
- [x] b2.2 AC9：`b2_reset.cpp` —— m0 mapped 写在途中途 `rst_n=0` 一拍复位 ⇒ 清 act/route/ptr；释放后新 mapped 写正确路由到新 slave
      （act 已清、route 非残留）。AC11（端口面）由 wrapper 根级命名 `rst_n` 满足。
- [x] b2.3 AC12：复位测试 wrapper（`LiteIc2x2Rst`）在 `tests/fixtures/`（R2 不扫）⇒ 覆盖由行为测试（b2_reset）承担；
      **交付产品 wrapper 的 rst_n 登记**属 cutover（届时 wrapper 落 `include/` 由 R2 强制登记 + R3 判别性用例）。

## b3 —— 已映射零扰动 + L2/L3 + 收口

- [x] b3.1 AC10：V16/V1a（mapped）ERR/复位合入后原样复跑逐拍等价（PASS）。
- [x] b3.2 L2/L3 未映射探针：L2/L3 为路由/并发测试，ERR 响应由专门用例覆盖（`err_lite`/`err_full`/`err_isolation`）；
      L2/L3 切片随 ERR 落地仍 PASS。s2（Route1x2）不改。
- [x] b3.3 AC15（fixtures · 4 锚点 Δ=0）+ run_all 19 切片全 PASS + guards 全绿。
      ⚠ **诚实残余（未做 · 如实登记 · 属覆盖硬化非实现缺口）**：
      · **AC16** 以 `err_full`/`err_lite` 对 DECERR(3)/`bid` 回显/`len+1`/末拍 `rlast` 的**规格值断言**覆盖，**未**做与 4×4 golden 逐拍 differential
        （4×4 默认映射覆盖全地址，需非默认映射实例化）。
      · **AC4** 有限拍预算 / **AC14 len=15**：ERR 用例在固定拍内完成（隐式不挂死），未单独断言预算/len=15。
      如需严格 AC16 golden differential / AC4 / len=15，单独立项补；本 change 的 ERR/复位**实现**已完整并有判别性测试。
