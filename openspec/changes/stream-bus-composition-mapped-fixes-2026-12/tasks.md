# Tasks: stream-bus-composition-mapped-fixes-2026-12

> 判据 = improvement §3 的 AC1–AC6。每批自洽可构建。

## b1 —— B1 live-until-locked（命令平面）

- [ ] b1.1 AW/AR 命令面加 `grant_lat` + locked 状态（**构造初值** `locked=false`、`grant_lat=0`）：
      `select = valid_held ? grant_lat : live_grant`；`fire` 后解锁。**锁状态每 slave、每方向各一套**。
- [ ] b1.2 判据 AC1：**判别刺激** = 初值 `last_grant=0` · m0→s3 · s3 `ready=0`(stall) · m1 随后请求**同一** s3，
      **且 m0/m1 的 `awaddr`/`awid`（及 `araddr`/`arid`）至少各有一项不同**（否则从口看不到 payload 变化 ⇒ 变异恒绿）
      ⇒ 未握手 AW/AR 的 master/payload 逐拍不变；变异「全程 live_grant」必红；断言 `awready/arready` 只回有效选中者；空闲态与 golden 同拍（不 +1）。

## b2 —— B2 空闲响应载荷回零

- [ ] b2.1 `bid/bresp/rdata/rid/rresp/rlast` 按 `(~act)` 回零。判据 AC2：`act=0` 全 0；`act=1` 正确镜像；变异「去门控」必红。

## b3 —— B3 窗口重叠编译守卫（改编译期 Map 形态）

- [ ] b3.1 `FullWindowDesc<N>` → `template<typename FullMap> FullWindowDesc`（`FullMap::windows` 为 `static constexpr`）；
      类作用域 `static_assert` 复用 `interconnect_common.h` 的 `axi_window_is_valid`/`axi_window_fits`/`axi_windows_non_overlapping`
      （溢出安全，**禁**手写 `base+size`）。
- [ ] b3.2 迁移 6 个 fixture（dut_only_4x4 / l1_lite_1x1 / main / s2_route_1x2 / s6_generic_2x2 / v16_equiv_4x4）到 `Map` + `Desc<Map>`。
- [ ] b3.3 `verify_axi_window_overlap_guard.sh` 登记 `FullWindowDesc`/`LiteWindowDesc` 消费 + 正反 TU + `--self-test`。
      判据 AC3：重叠 TU 编译失败命中 token；单窗口通过；守卫可见。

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
