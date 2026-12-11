---
name: stream-bus-composition-mapped-fixes-2026-12
priority: P1
source: >-
  oracle 审查 change A（`stream-bus-composition-2026-12`）与 compliance 立项产物时发现 EngineMS 的 **mapped/命令面
  4 项缺陷**（其中 2 项使「已映射零扰动」不成立）：B1 命令平面无 live-until-locked · B2 mapped 空闲响应载荷未按 act 回零 ·
  B3 窗口重叠编译期守卫缺失 · B4 Lite adapter 丢 PROT。均为 change A 交付物的实质缺陷，须在 cutover 前修。
phase: phase-5
category: axi4
type: refactor
状态: "✅ **已完成并归档**（2026-12-09 归档） · 原记录：draft"
状态依据: >-
  2026-12-09 由 builder 代登记（oracle 1 轮审查 change A 时挖出）。**硬前置**：本 change 先于
  `stream-bus-composition-compliance-2026-12` 与 `stream-bus-compose-full-soc-cutover`（否则 compliance 的「已映射零扰动」
  建立在缺陷底座上）。
created_at: 2026-12-09
evidence: probe:tests/fixtures/full_ic_skeleton/run_all.sh
参考: >-
  oracle 审查（change A + compliance · REJECT 报告）· openspec/specs/axi-interconnect-routing/spec.md
  （Requirement「AXI 互连层 MUST 锁存路由目标」·「AXI 互连层 MUST 提供低有效复位」）· docs/adr/ADR-087-stream-bus-composition.md
  （V18 / B8-B9 live-until-locked · 不变量 #1 路由锁存 · V5 响应载荷在途门控）· golden `axi_interconnect_4x4.h`（`wr_active` 门控）
---

# Improvement: EngineMS 的 mapped/命令面缺陷修复（change A 收口 · cutover 硬前置）

- **Date drafted**: 2026-12-09
- **Drafted by**: builder（代登记 · oracle 挖出）
- **Status**: 📝 **draft**

## 1. Why

oracle 审查 change A 时发现 `EngineMS` 的 **mapped/命令面**有 4 项实质缺陷（V16 单请求者 / S6 异 slave 激励都看不到），
其中 B1/B2 **使「已映射零扰动」不成立**——即当前引擎在**已映射**路径上也不满足 spec/ADR，cutover 会把缺陷带进产品：

- **B1 命令平面无 live-until-locked**：`stream_interconnect_s6.h:83-115` 每拍用**组合** RR grant 直接选 AW/AR payload，
  无 `grant_lat/locked`。stall 期间另一 master 加入 ⇒ 未握手 AW/AR 的 master/payload **变** ⇒ 违反 ADR-087 V18/B8-B9
  与「锁存路由目标」语义（cell 依赖 `select = locked ? grant_lat : live_grant`）。
- **B2 mapped 空闲响应载荷未按 `act` 回零**：`:174-183` 的 `bid/bresp`、`:285-300` 的 `rdata/rid/rresp` 在 `act=0` 时
  仍按旧 `route` 镜像 slave（只有 `bvalid` 被 `act` 门控）⇒ 空闲拍把别处载荷暴露给 master。golden 用 `wr_active/rd_active`
  门控到 0（`axi_interconnect_4x4.h:685-704,721-737`）；ADR V5 明列此项。
- **B3 窗口重叠编译期守卫缺失**：`FullWindowDesc` 仅 `N>=1`（`stream_interconnect.h:123-139`），无两两不重叠 `static_assert`；
  `verify_axi_window_overlap_guard.sh` 只登记旧三件 ⇒ cutover 丢编译期门。
- **B4 Lite adapter 丢 PROT**：`stream_interconnect_lite.h:148,153` 把 `awprot/arprot` 恒置 0；golden `AxiLiteCrossbar` 转发
  master PROT。V1a 全用 PROT=0 ⇒ 无法发现。

## 2. What Changes

- **B1**：命令平面（AW/AR）加 `grant_lat` 锁存 —— `select = live ? (valid? grant_lat : live_grant) : …`，即**空闲用组合当拍
  grant（保 0 拍）、stall 期用锁存值不变**；`fire` 后解锁。读/写各一套。
- **B2**：`bid/bresp/rdata/rid/rresp/rlast` 按 `(~act)` 回零（`bvalid`/`rvalid` 已按 `act` 门控，补齐其余载荷）。
- **B3**：`FullWindowDesc` 由运行期成员 `windows[N]` 改为**编译期 Map 形态**（`template<typename FullMap>` 取 `FullMap::windows`），
  类作用域 `static_assert` 复用 `interconnect_common.h` 的溢出安全重叠判据（**禁**手写 `base+size`）；迁移 6 个 fixture；窗口守卫登记 + `--self-test`。
- **B4（Option X）**：内部 `FullMasterSignals/FullSlaveSignals` 增 `ch_uint<3> awprot/arprot`；引擎 AW/AR payload 随 route 转发 prot；
  Lite adapter 端到端透传；Full 端口面不暴露 PROT（经 signals 中间层或 trait）。Lite differential 只比低 2 位（golden 2 位）。

## 3. Acceptance

> 双后端 parity 对这些（同源）缺陷**结构性失明** ⇒ 正确性靠手推期望 + golden 对照 + 枚举变异。

- [ ] **AC1 live-until-locked（A1）**：stall 窗口内另一 master 加入 ⇒ 被 stall 的 AW/AR 的 master/payload **逐拍不变**
      （从口继续看到首拍锁存的 master）；变异「全程 live_grant」必红。**空闲态 AW/AR 转发 MUST 仍与 golden 同拍（0 拍，不 +1）**。
- [ ] **AC2 空闲响应回零（A2）**：`act=0`（无在途）时 `bid/bresp/rdata/rid/rresp/rlast = 0`；`act=1` 时正确镜像。
      变异「去响应门控」⇒ 空闲拍镜像别处载荷 ⇒ 必红。
- [ ] **AC3 窗口重叠编译守卫（A3）**：`FullWindowDesc` 改编译期 Map 形态后，重叠窗口 TU **编译失败**命中 `static_assert` token；
      单窗口通过；`verify_axi_window_overlap_guard.sh` 对新窗口表**可见**（含 `--self-test` 正反）。
- [ ] **AC4 Lite PROT 透传（A4 · Option X）**：内部 signals 建模 prot + 引擎随 route 转发 + Lite adapter 端到端；Lite 非零 PROT
      （含 `0x5` 第三位）手推透传；golden crossbar 2 位 ⇒ differential 只比低 2 位并登记该边界。
- [ ] **AC5 回归**：V16（Full vs 4×4）/ V1a（Lite vs crossbar）mapped 全绿；既有 3 互连测试零回归（含 `rst_n` 分支）。
- [ ] **AC6 判别性**：每条变异在有限 tick 内以**断言失败**收场（非超时）；给出与 golden 的 mapped 逐拍对照记录。
      判据走 `tests/fixtures/full_ic_skeleton/`（`run_all.sh` · **不进 ctest**）⇒ **4 锚点 Δ=0**（同 compliance AC15 口径）。

## 4. Capabilities

- `axi-interconnect-command-lock`：命令平面 live-until-locked（空闲 0 拍、stall 锁存稳定）。
- `axi-interconnect-idle-gating`：响应载荷在无在途时回零（防串线）。
- `axi-window-overlap-compile-guard`：窗口表两两不重叠在编译期拒收（含新描述符）。
- `axi-lite-prot-passthrough`：Lite adapter 转发 PROT。

## 5. Impact

- **改动面**：`include/axi4/stream_interconnect_s6.h`（B1/B2）· `include/axi4/stream_interconnect.h` + 描述符（B3）·
  `include/axi4/stream_interconnect_lite.h`（B4）· `scripts/verify_axi_window_overlap_guard.sh`（登记）· 新增判据测试。
- **硬前置**：本 change 先于 `stream-bus-composition-compliance-2026-12`（ERR/复位）与 cutover。理由：compliance 的
  「已映射零扰动」需要 mapped 面先正确。
- **风险**：B1 引入 `grant_lat` 状态（须保空闲 0 拍）；B2 门控须与 `act` 时序严格对齐（否则 mapped 也错）。
- **不做**：cutover 后 full SoC 在 stall/空闲拍出现错路由/串线；窗口重叠丢失编译期门；Lite PROT 静默丢。
