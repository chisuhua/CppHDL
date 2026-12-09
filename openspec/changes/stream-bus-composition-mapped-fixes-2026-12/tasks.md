# Tasks: stream-bus-composition-mapped-fixes-2026-12

> 判据 = improvement §3 的 AC1–AC6。每批自洽可构建。

## b1 —— B1 live-until-locked（命令平面）

- [x] b1.1 AW/AR 命令面加 `grant_lat` + locked 状态（构造初值 `locked=false`、`grant_lat=0`）：
      `select = valid_held ? grant_lat : live_grant`；`fire` 后解锁；**被锁 master 撤销 `awvalid` 亦解锁**（转发其 live `awvalid`，
      非强置 valid）。锁状态每 slave、每方向各一套。**已完成**（`stream_interconnect_s6.h` write/read 两平面）。
- [x] b1.2 判据 AC1：`b1_live_lock.cpp` 判别刺激（`last_grant=0` · m0→s0(0x100) · s0 ready=0 · m1 加同一 s0(0x200)）
      ⇒ s0 仍选 m0(0x100)、不泄漏 m1(0x200)。**变异自证**：全 live ⇒ 必红（实测 FAIL）；还原 ⇒ PASS。
      l2/l3 原用「保持 awvalid + 改 awaddr」非法激励 ⇒ 已改为「探测后撤销 awvalid 释放锁」的合法序列，全 PASS。

## b2 —— B2 空闲响应载荷回零

- [x] b2.1 `bid/bresp/rdata/rid/rresp/rlast` 按 `(~act)` 回零。判据 AC2：`b2_idle_payload.cpp` —— 空闲时从口驱动非零
      bresp/rdata/rresp，master 侧仍须 0；**变异自证**：去门控 ⇒ 镜像 s0 ⇒ 必红（实测 FAIL）；还原 ⇒ PASS。

## b3 —— B3 窗口重叠编译守卫（改编译期 Map 形态）

- [x] b3.1 `FullWindowDesc<N>` → `template<typename FullMap> FullWindowDesc`（`FullMap::windows` 为 `static constexpr`）；
      类作用域 `static_assert` 复用 `interconnect_common.h` 的 `axi_window_is_valid`/`axi_window_fits`/`axi_windows_non_overlapping`
      （溢出安全，**禁**手写 `base+size`）。另给 `LiteWindowDesc` 补同型守卫（`AxiLiteMapWindow`→`AxiAddrWindow` 转换）。
- [x] b3.2 迁移 6 个 fixture（dut_only_4x4 / l1_lite_1x1 / main / s2_route_1x2 / s6_generic_2x2 / v16_equiv_4x4）到 `Map` + `Desc<Map>`。
- [x] b3.3 `verify_axi_window_overlap_guard.sh` 登记 `stream_interconnect.h`/`_lite`（→ 5 消费者）；投毒 sed 泛化 `[A-Za-z0-9_]*Map::windows`；
      新增 6 夹具（ok/bad/single_bad × stream_full/lite）。判据 AC3：**重叠 TU 编译失败命中 token（实测）**；单窗口生效；守卫 `--self-test` PASS。

## b4 —— B4 Lite PROT 透传（Option X）

- [ ] b4.1 `FullMasterSignals`/`FullSlaveSignals` 增 `ch_uint<3> awprot/arprot`；引擎 AW/AR **随 effective command grant
      （`valid_held ? grant_lat : live_grant`）选择 prot 并在 stall 锁存**（**非** per-master `route`——route 是握手后 W/B/R 路由状态）。
- [ ] b4.2 Lite adapter `master_in` 采集 prot、`slave_out` 透传（取代 `<<= 0`）。**Full 无 PROT 成员 ⇒ 用 `if constexpr`/`requires`
      检测**：master 缺失 prot ⇒ 输入置 0；slave 缺失 ⇒ **不发射**赋值（V16 全量编译即抓无条件成员访问）。Full 端口面不变。
- [ ] b4.3 判据 AC4：Lite 非零 PROT（含 `0x5` 第三位）手推透传；golden crossbar 2 位 ⇒ differential 只比低 2 位并登记该边界。

## b5 —— 回归 + 收口

- [ ] b5.1 V16/V1a mapped 复跑全绿 + 既有 3 互连零回归（AC5）。
- [ ] b5.2 AC6：运行期变异有限 tick 内断言失败（编译期变异=B3 编译失败）；golden mapped 逐拍对照记录；锚点按实测更新。
      `verify_axi_window_overlap_guard.sh` / `verify_openspec_delta.sh`（skip_specs）/ docs-links 全绿。
