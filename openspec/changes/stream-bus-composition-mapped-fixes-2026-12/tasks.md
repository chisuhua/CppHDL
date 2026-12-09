# Tasks: stream-bus-composition-mapped-fixes-2026-12

> 判据 = improvement §3 的 AC1–AC6。每批自洽可构建。

## b1 —— B1 live-until-locked（命令平面）

- [ ] b1.1 AW/AR 命令面加 `grant_lat` 锁存：`select = valid_held ? grant_lat : live_grant`；`fire` 后解锁（读/写各一套）。
- [ ] b1.2 判据 AC1：stall 中另一 master 加入 ⇒ 未握手 AW/AR 的 master/payload 逐拍不变；变异「全程 live_grant」必红；
      空闲态与 golden 同拍（不 +1）。

## b2 —— B2 空闲响应载荷回零

- [ ] b2.1 `bid/bresp/rdata/rid/rresp/rlast` 按 `(~act)` 回零。判据 AC2：`act=0` 全 0；`act=1` 正确镜像；变异「去门控」必红。

## b3 —— B3 窗口重叠编译守卫

- [ ] b3.1 `FullWindowDesc` 加两两不重叠类作用域 `static_assert`；登记进 `verify_axi_window_overlap_guard.sh`（含 `LiteWindowDesc`）。
- [ ] b3.2 判据 AC3：重叠 TU 编译失败命中 token；单窗口通过；守卫对新窗口表可见。

## b4 —— B4 Lite PROT 透传

- [ ] b4.1 `stream_interconnect_lite.h` `slave_out` 透传 `awprot/arprot`。判据 AC4：非零 PROT 透传。

## b5 —— 回归 + 收口

- [ ] b5.1 V16/V1a mapped 复跑全绿 + 既有 3 互连零回归（AC5）。
- [ ] b5.2 每条变异有限 tick 内断言失败 + golden mapped 逐拍对照记录（AC6）；锚点按实测更新。
      `verify_axi_window_overlap_guard.sh` / `verify_openspec_delta.sh`（skip_specs）/ docs-links 全绿。
