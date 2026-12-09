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

- [ ] b2.1 wrapper 根级 `ch_in<ch_bool> rst_n{"rst_n"}`；`EngineMS::build(..., rst_n)`（产品强制传参 / fixture 显式 no-reset）；
      `act/route/ptr/err_*` 复位并入。
- [ ] b2.2 AC9 复位清除+复用（含 `grant_lat/locked` 命令锁 · 复位后 ptr/仲裁回初值 · 复位与末 W/末 R 同沿优先级 ·
      **AW/AR stall 中途复位后不沿用陈旧 grant**）· AC11 端口面。
- [ ] b2.3 AC12：交付 wrapper 登记 `.rddf/checks/input-port-required-registry.md` + R3 判别性用例 + **实际 wrapper 中途复位测试**。

## b3 —— 已映射零扰动 + L2/L3 + 收口

- [ ] b3.1 AC10：V16/V1a（mapped）原样复跑全绿；空闲 0 拍；mapped awready 不变。
- [ ] b3.2 L2/L3 未映射探针：**逐地址独立**确认 AW 握手并完成 W/B（或复位清理）后再发下一地址（L3 连发 `0x7100`+`0x8000`，
      末尾清理不够 —— 第一笔 ERR 在途会阻第二笔 ⇒ 假绿）。s2（Route1x2）不改。
- [ ] b3.3 AC15 **已定形**：行为判据走 `tests/fixtures/full_ic_skeleton/`（`run_all.sh` · 不进 ctest）⇒ **4 锚点 Δ=0**
      （`CTEST_TOTAL`/`VERILATOR_E2E_TOTAL`/`DUAL_BACKEND_PARITY_TOTAL`/`DUAL_BACKEND_PARITY_PAIRS` 均不变；不新增 Catch2 target/dual-pair/e2e 标签）；
      AC16 恢复 Full/Lite 的 mapped+unmapped+rst_n single-requester golden differential；`run_all.sh` 纳入新判据；
      `verify_openspec_delta.sh`（skip_specs）/ docs-links / registry / rst_n-wiring / 头文件卫生全绿。
