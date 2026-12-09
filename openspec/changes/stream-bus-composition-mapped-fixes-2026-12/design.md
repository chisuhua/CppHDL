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

## 3. B3 窗口重叠编译守卫（改为编译期 Map 形态）

- **现状阻碍**：`FullWindowDesc<N>` 的 `windows[N]` 是**运行期非静态成员**（`stream_interconnect.h:123`）⇒ 类作用域 `static_assert` **没有编译期对象可判**。
- **改法（镜像 `LiteWindowDesc<LiteMap,S>`）**：`FullWindowDesc` 改为 `template<typename FullMap> struct FullWindowDesc`，从 `FullMap::windows`（`static constexpr AxiAddrWindow windows[]`）取表；
  类作用域 `static_assert` 复用 `interconnect_common.h` 的 **`axi_window_is_valid` / `axi_window_fits` / `axi_windows_non_overlapping`**（constexpr 泛型 · **溢出安全**）。
  **MUST NOT** 手写 `base + size` 判重叠（`addr_width==64` 会回绕 ⇒ 判据不可靠）。
- **迁移**：6 个 fixture（`dut_only_4x4` / `l1_lite_1x1` / `main` / `s2_route_1x2` / `s6_generic_2x2` / `v16_equiv_4x4`）由 `Desc{{win,...}}` 改为各自 `struct Map { static constexpr windows[] }` + `Desc<Map>`。
- `verify_axi_window_overlap_guard.sh`：登记 `FullWindowDesc` + `LiteWindowDesc` 的窗口表消费（使 `LiteMap::windows`/`FullMap::windows` 静态可判），并加正反 TU + `--self-test`（不只是 grep 登记）。
  ⚠ 给 `LiteWindowDesc` 接单窗口守卫时，`AxiLiteMapWindow` MUST 转换为 `AxiAddrWindow{w.base,w.size}`（既有 golden 同做法）；
  ⚠ 守卫的投毒替换（`:213-219`）目前只认字面 `Map::windows` ⇒ 引入 `FullMap/LiteMap` 后 MUST 同步泛化，否则 `--self-test` 会因「投毒未生效」正确转红。

## 4. B4 Lite PROT 透传（Option X · 架构一致）

- **内部信号建模 AXI sideband**：`FullMasterSignals`/`FullSlaveSignals` 新增 `ch_uint<3> awprot/arprot`。
- **引擎转发**：AW/AR 命令选择的 payload **一并转发 prot**（选中 master 的 prot → 选中 slave 的 prot，**随 effective command grant**
  （`valid_held ? grant_lat : live_grant`）选择并在 stall 锁存 —— **不是** per-master `route`，后者是握手后 W/B/R 路由状态）。
- **Lite adapter 端到端**：`master_in` 采集 `fs.awprot=lp.awprot`（3 位）/`fs.arprot=lp.arprot`；`slave_out` `lp.awprot<<=fs.awprot` / `lp.arprot<<=fs.arprot`（取代现 `<<= ch_uint<3>(0_d)`）。
- **Full 端口面保持不暴露 PROT**：Full 端口结构体无 `awprot/arprot`（V16 直接传 ports）⇒ 引擎用 **编译期 `if constexpr`/`requires`** 检测成员：
   master 缺失 prot ⇒ 输入置 0；slave 缺失 ⇒ **不发射**赋值（V16 全量编译即抓误写成的无条件成员访问）。**无需 signals 中间层、不改 Full 端口面**。**Full 不做 PROT differential**。
- **Lite differential 边界**：golden `AxiLiteCrossbar` 是 **2 位** PROT ⇒ 只比**低 2 位**；AC4 增 `0x5`（3 位）手推期望；golden 比对激励限 `0..3` 并显式登记 golden 2 位边界。

## 5. 回归与判别力

- **AC1 判别刺激（否则变异恒绿）**：初值 `last_grant=0`、m0 指向某一 slave（如 s3）、该 slave `ready=0`（stall）、**m1 随后请求同一 s3** ⇒ 只有此时「另一 master 加入」才会改 live grant，变异才可判别（依据 ADR-087 V18 `:595-599`）。锁状态**每 slave、每方向各一套**；并断言 `awready/arready` 只回到**有效选中者**。
- V16（Full vs 4×4）/ V1a（Lite vs crossbar）mapped 逐拍复跑；AC1 变异「全程 live_grant」、AC2 变异「去响应门控」、AC3「重叠 TU 编译失败」、AC4「非零 PROT（含 `0x5`）」均必红。
- 双后端 parity 对同源缺陷失明 ⇒ 手推期望 + golden 对照。
