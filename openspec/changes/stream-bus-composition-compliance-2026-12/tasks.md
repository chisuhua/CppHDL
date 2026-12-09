# Tasks: stream-bus-composition-compliance-2026-12

> 判据 = improvement §3 的 AC1–AC15（按行为定义）。每批自洽可构建；b0 已过。

## b0 —— P0 形态门（已完成 · 2026-12-09）

- [x] b0.1 用 `include/axi4/` 下一个 `class … __io(… ch_in<ch_bool> rst_n{"rst_n"}; …)` 探针跑
      `python3 scripts/lib/input_port_registry.py check` ⇒ 实测 **R2 判红**（`__io` 根级 rst_n 归属到 wrapper 类、未登记）；
      删探针后复绿（21 条）。结论：修法 = 登记 + R3 判别性用例（非「struct-owner 无解」）。

## b1 —— ERR/DECERR 自应答（per-master · `len` 计数）

- [ ] b1.1 引擎新增 **per-master** ERR 状态（`err_w_busy[i]`/`err_w_remaining[i]`/`err_w_id[i]` + 读侧 `err_r_*[i]`），
      **MUST NOT** 复制 golden 全局单例。拍数用 `awlen`/`arlen`（`wlast` 早到/缺失不改拍数）。
- [ ] b1.2 ERR 写：AW 接受 ⇒ 收满 `len+1` 个 W beat 后置 `bvalid`（保持到 `bready`）+ `bresp=0b11` + `bid=awid`；
      `wready` 收满前连续 1、收满后不再吃（AC1）。
- [ ] b1.3 ERR 读：回 `len+1` 拍 `rresp=0b11` + `rdata=0` + 末拍 `rlast=1`（用 `len` 判末拍）（AC2）；Lite 1 拍（AC3）。
- [ ] b1.4 不挂死预算 `len+K`（K=8）；隔离性（AC5）；ERR 在途门控（AC6）；路由锁存防静默损坏（AC7）；
      响应载荷回零（AC8）；负向变异有限 tick 内断言失败（AC13）。
- [ ] b1.5 手推逐拍表（tick × 端口 × 期望 · `bvalid` 抬起拍 = 末 W 握手后一拍）+ 枚举变异（AC15）。

## b2 —— 复位窗口（`rst_n`）

- [ ] b2.1 wrapper `__io` 根级 `ch_in<ch_bool> rst_n{"rst_n"}`；`EngineMS::build(..., ch_bool rst_n = ch_bool(true))`
      默认参数（12 既有 fixture 零改动）；`act/route/ptr/ERR` 复位并入 `rst_n`。
- [ ] b2.2 复位清除 + 复位后可用（AC9：W 半途 / `err_w_valid=1` 且 `bready` 未来 / R 半途 三落点）；
      端口面口径（AC11）。
- [ ] b2.3 交付 wrapper 的 `rst_n` 登记进 `.rddf/checks/input-port-required-registry.md` + R3 判别性用例；
      `verify_rst_n_wiring.sh` R1/R2/R3 通过（AC12）。若 wrapper 落 `examples/`/`tests/`（R2 不扫）⇒ design 登记缺口。

## b3 —— 已映射零扰动 + s2 重写 + 收口

- [ ] b3.1 V16 / V1a（mapped）原样复跑逐拍全绿；空闲 0 拍；`awready` mapped 路径不变（AC10）。
- [ ] b3.2 `tests/fixtures/full_ic_skeleton/s2_route_1x2.cpp` 按 ERR 重写（未映射 AW 先 `awvalid=0` 或改完整 ERR 事务）。
- [ ] b3.3 计数锚点按实测更新并写期望值（AC14）；`run_all.sh` 纳入新判据；
      `verify_openspec_delta.sh` / docs-links / registry / rst_n-wiring / 头文件卫生全绿。
