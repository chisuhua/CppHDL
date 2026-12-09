# Design: stream-bus-composition-mapped-fixes-2026-12

> 修复 EngineMS 使其符合既有 spec/ADR；不新增架构。

## 1. B1 live-until-locked（命令平面 AW/AR）

- 现状：`stream_interconnect_s6.h:83-115` 每拍组合 RR grant 直接选 payload ⇒ stall 中另一 master 加入会改未握手 AW/AR。
- 目标形态（ADR V18）：`select = valid_held ? grant_lat : live_grant`
  - `live_grant` = `round_robin_selector` 当拍组合输出（**空闲时用，保 0 拍**）。
  - `grant_lat` = 首次 `valid=1` 且 `ready=0`（stall）那拍锁存的仲裁结果（**stall 期间不变**）；`fire`（`valid&ready`）后解锁。
  - 读/写各一套（AW 用写仲裁、AR 用读仲裁）。
- 约束：**空闲态 MUST 与 golden 同拍（不引入 +1 拍）**（AC1 后半）。

## 2. B2 空闲响应载荷回零

- 现状：`bid/bresp`（`:174-183`）、`rdata/rid/rresp`（`:285-300`）在 `act=0` 时仍按 `route` 镜像 slave。
- 目标：`bid=act? mirrored_bid:0`、`bresp=act? …:0`、`rdata/rid/rresp=act? …:0`、`rlast=act? …:0`（`bvalid/rvalid` 已按 act 门控，补齐其余）。
- 依据：golden `axi_interconnect_4x4.h:685-704,721-737`（`select(wr_active, …, 0_d)`）；ADR V5。

## 3. B3 窗口重叠编译守卫

- `FullWindowDesc` 加类作用域 `static_assert`：所有窗口 `base+size` 两两不重叠（类模板作用域 ⇒ 不用才 odr-use 的缺陷，见 ADR-087 D2）。
- `verify_axi_window_overlap_guard.sh`：登记 `FullWindowDesc` + `LiteWindowDesc` 的窗口表（使 `LiteMap::windows` 静态可判），发现规则补齐。

## 4. B4 Lite PROT 透传

- `stream_interconnect_lite.h:148,153`：`awprot/arprot` 由 `ch_uint<3>(0_d)` 改为 `fs.awprot.impl()` / `fs.arprot.impl()`（与 golden `AxiLiteCrossbar` 一致）。

## 5. 回归与判别力

- V16（Full vs 4×4）/ V1a（Lite vs crossbar）mapped 逐拍复跑；AC1 变异「全程 live_grant」、AC2 变异「去响应门控」、
  AC3「重叠 TU 编译失败」、AC4「非零 PROT 透传」均必红。
- 双后端 parity 对同源缺陷失明 ⇒ 手推期望 + golden 对照。
