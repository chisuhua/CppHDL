---
name: stream-bus-composition-2026-12
priority: P2
source: ADR-087（`docs/adr/ADR-087-stream-bus-composition.md` · Accepted 2026-12-07）
phase: phase-5
category: axi4
type: refactor
状态依据: ADR-087 Accepted（12 BLOCKER 闭合）· 本 change **已归档**（`openspec/changes/archive/2026-12-09-stream-bus-composition-2026-12/` · 25/25 · P0–P4 · 12 切片全绿）· 收口盘点发现的 3 组义务缺口（ERR/DECERR · 复位窗口 · 护栏 4/4）已移交独立 follow-up `stream-bus-composition-compliance-2026-12`（硬前置 cutover）· V1b′ EngineMS 层轮转并入该 follow-up
状态: "✅ **已完成并归档**（2026-12-09 归档） · 原记录：in-progress"
created_at: 2026-12-07
evidence: docs/architecture/2026-12-07-stream-bus-compiler-spike-evidence.md（Spike A/B/B2/C/D）
---

# Improvement: 总线内部数据面 = ch_stream 组合 · 编译期按协议实例化路由引擎（一期 Lite + Full）

- **Date drafted**: 2026-12-07
- **Drafted by**: planner 角色（build agent）
- **来源**: ADR-087 的立项材料 ⇒ 本草案把 ADR 的 D1–D7 **落成 feature 级 AC**；
  ADR 承载"为什么这么定 + 选项 + 后果"，本草案承载"验什么算满足"。
- **设计授权**: ADR-087 已经 oracle 1 轮 + critic 5 轮（12 BLOCKER 全闭）审查链，
  设计视为已定；本草案不重新裁决架构，只做 AC 映射与实施切分。
- **metis**: gap 分析已做，18 条建议逐条处置见 §6。

## 1. Why（背景与动机）

现状**两个互连实现风格分叉**（ADR-087 事实①②）：
- AXI4-Lite 互连（`AxiLiteCrossbar`）数据面**已由 ch_stream 组合**；
- AXI4 Full 互连（`AxiInterconnect4x4`）**零 stream**：5 通道全部手写 valid/ready，116 端口 / 1104 行。

⇒ 同一条互连不变量（`axi4/AGENTS.md` 互连层 8 条）要在两份代码各自维护。

### 1.1 真实驱动力（metis：不是"未来假设"，是**已在带债**）

Full 互连的 **固定 4×4 形状已经在用 tie-off + 预留窗口硬塞**：
- `examples/riscv-full-soc/src/rv32i_full_soc_top.h:504-505`：`xbar m2 未用（b 批 L2/DRAM 预留）⇒ 输入全 tie`（m3 同型）；
- `examples/riscv-full-soc/src/full_soc_interconnect_map.h:19-21`：预留窗口 w2/w3 在表里 ⇒
  访问它们**「无响应 ⇒ 挂死，不是 DECERR」**。

⇒ 价值主张 = **M/S 可变 + 不再靠 tie-off/预留窗口**，而非"将来可能加第 4 个互连"。

### 1.2 两个结构性缺口

1. **多拍无运输格式**：`ch_stream<T>` 严格单拍（无 last/beat），Full 多拍路由必须全程锁 route，
   现有组合子默认逐拍不锁（Spike C：裸 `stream_mux` 在 stall 中改 `select` ⇒ payload 变值）；
2. **端口面无反射**：`__io` 是静态 struct，每加一种协议要复制 19–30 根具名端口。

⚠️ **价值定位（诚实）**：ADR-082 已裁「外设侧收敛收益只在内部代码质量，不改善产品面」；本项同型。
⇒ 本 change 结项时 **full SoC 零收益**（D5 把替换调用点推给另一 change）⇒ 必须显式登记
**价值兑现 follow-up**（见 §5.2）。若近期无真实触发，可"使能项先做、引擎本体待触发"分批。

## 2. What Changes（变更范围 · ADR-087 决策摘要）

- **D1**：新增**通用路由引擎**（header-only **类模板**、`describe()` 内组合 stream，
  **MUST NOT** 是 `Component`/`ch_module`、**MUST NOT** 产生 module 边界），一期**同时**实例化 Lite 与 Full。
  事务抽象**由 Full 定义**（一笔 = 带 `last` 的 beat 流），Lite 的 `last` 恒 1（退化实例）。
  **实施顺序：先 Full 抽象、后回填 Lite**（D1.1）。
- **D2**：多拍运输 = **打包宽 `ch_uint`**（MSB = last）；**不改** chlib 组合子；burst route-lock
  **MUST 在 stream 之外**，按平面分述：AW/AR = **live-until-locked**；W = AW 锁存 `wr_route` 保持到 B；
  B/R = 握手锁存路由，R 保持到末拍 `rlast`。仲裁指针 **MUST 事务完成时轮转**。
- **D3**：外部端口面 = **端口结构体（真 `ch_in`/`ch_out`）+ 每实例前缀**（`__io(LiteM m0{"m0_"}; …)`）；
  master/slave 两份结构体；每实例唯一前缀。**不改 ADR-042 D5**。
  ⚠️ **端口面持有者 = 薄 wrapper `Component`**（引擎本身不是 Component、无 `__io`）——
  wrapper 的 `__io` 里放端口结构体实例，并在 `describe()` 里实例化引擎并接线。
- **D4**：泛化边界 —— 数量/类型参数可泛化；**时序契约（active 释放 / 仲裁轮转 / 在途门控落点 /
  DECERR 拍数）必须每协议显式写**（判据 = 是否改变可观测协议行为）。
- **D5**：新引擎新头 + golden 对照；Lite 以 `AxiLiteCrossbar` 为 golden，Full 以 `AxiInterconnect4x4`
  为**只读** golden；**MUST NOT** 同一 change 重写两个产品互连。
- **D6**：不做自动地址分配 / 协议自动转换 / >64 位数据面 / 改 chlib multi-beat / 改 ADR-042 D5。
- **D7（硬前置 · 规范面）**：ADR-082 留修订记录；主 spec `axi-interconnect-routing` 的
  **5 条 MODIFIED delta**（`:83-100` / `:350-362` / `:305` / `:136` / `:364`）+ **`## Purpose:12-16` 手工写**；
  **MUST 拆两个 change**（A 不带 `skip_specs`；B 为 `skip_specs:true` 的 Purpose 专用载体）。
  ⚠️ **窗口表契约二义（metis，MUST 钉死）**：Lite 用 `AxiLiteMapWindow{base,size,target}`
  （`axi_lite_crossbar.h:296,338` 读 `w.target`），Full 用 `AxiAddrWindow{base,size}` 且
  **下标 == 从口下标**（`interconnect_common.h:34-37`；`full_soc_interconnect_map.h:10-13` 明写无 `target`）。
  ⇒ 通用引擎 MUST **以描述符提供"地址→路由档"映射函数**，两种 Map 由各自描述符适配，
  **MUST NOT** 强求统一成某一种结构（否则 `FullSocInterconnectMap` 不兼容 ⇒ 违反 V9）。
  V15 的"非默认映射"须指明是哪一种结构（Lite/Full 各一个）。

### 2.1 实施切分（建议 · 每批自洽可构建；P5 已移出到 §5.3）

| 批 | 内容 | 依赖 | 每批完成判据 |
|---|---|---|---|
| **P0** | **Spike「live-until-locked」**（残留⑫）→ **机判**（见 §6-10） | 无 | 可执行自检 PASS/FAIL + 非 0 退码；观察协议写死（端口/拍/期望值） |
| **P1** | **4 文本护栏扩展** + 窗口守卫（G1/G4/G5）+ P1 不变式改口径 + `.verif` 用端口名 | 无 | 见 V7（逐护栏 poison 表） |
| **P2** | spike 源码入库 `docs/architecture/spikes/`；73 位 payload + 端口结构体形态产物面前置门 | P0/P1 | 复现命令 + 期望输出入库；`--emit-rtl --hierarchical` + R8′ + Verilator lint + 双后端 |
| **P3** | 通用引擎 + **Full 描述符** + 薄 wrapper（Full）+ change A（5 条 MODIFIED） | P0–P2 | **交付清单 MUST NOT 含 Lite 实例**；V2/V16 全绿 |
| **P4** | **Lite 回填** + 薄 wrapper（Lite）+ change B（`skip_specs:true`） | P3 | **前置 = P3 的 V1a/V16 全绿** |

> **N1**：= 证据文档 §「关于 spike 源码」的"4 个 spike 源码未入库、`/tmp` 下跑、当前不可执行"。
> P2 入库对象 = Spike A / B / B2 / C / D **+** P0 的 live-until-locked spike。

## 3. Acceptance（验收标准 · 映射 ADR-087 §5 + metis 补强）

> **双后端总则**：V1a–V18 的每条行为判据 MUST 在 interpreter + verilator 各跑一遍
> （`axi-interconnect-routing/spec.md:22-23` 要求新增行为引入双后端覆盖）。
> **手推纪律**：V2/V3/V11/V13 的期望值 MUST 有独立推导记录（禁抄仿真输出），落 `.rddf/reviews/<change>-verify.md`。

- [ ] **V1a** Lite 等价 · 单请求者 · 逐拍+载荷精确（2×7 全路由 / DECERR / `rst_n` 中途复位），
      且**每 master 连续 ≥2 笔**（专抓 `active` 永不清零）；**并断言 Lite pack 的 `last` 位恒 1**。
      变异「路由档差一 / owner 反查错 / `active` 释放条件错」必红。
- [ ] **V1b** Lite 争用 · 契约判据（任一拍至多一 grant / 每请求最终被服务（**有限拍预算 ≤ 200 tick**）/
      单 slave 不并发 / 无 beat 丢失；**不**判拍级 grant 序列）。
- [ ] **V1b′（metis 新增）** 轮转/反固定优先（对齐 `spec.md:361`）：连续 2M 次同 slave 请求、有限拍预算内
      **每个 master MUST 至少获授权 1 次**（仍不判拍级序列）；**固定优先 m0 的实现 MUST 红**。
- [ ] **V1b″（metis 新增 · 反向判据）**：① 一读一写到**同一** slave 可并存（对齐 `spec.md:161-165`）；
      ② 两 master 各指向**不同** slave ⇒ 双方均在有限拍内被接受、互不阻塞（对齐 `spec.md:368-369`；
      这条同时是 ADR 残留⑭ 的反向判据）。
- [ ] **V2** Full 多拍路由：`len ≥ 1` INCR burst 全程路由锁不变，`rlast`/`bid`/`rid` 与手推一致；
      ⚠️ **激励前提（metis，否则变异恒绿）**：MUST 用**稀疏映射使窗口边界落在 burst 跨度内**
      （如 16/32B 窗口，或 burst 起点 = 窗口末 beat），断言全部 beat 仍打向首 beat 的 slave。
      变异「中途按 beat 重算 route」必红。
- [ ] **V3** 未映射 burst：Full 读回 `len+1` 拍 DECERR（末拍 `rlast=1`）；Lite 恒 1 拍。
- [ ] **V4** 在途门控/幻影拒绝：在途期间举下一笔 AW/AR 不被转发、`awready`/`arready`=0；
      **且**断言该第二笔最终**被接受**（只断言"不被转发"会漏永不被接受）。
- [ ] **V5** 响应载荷门控：**串线激励** —— m1 的响应正在从口总线上、m0 无在途时，
      `m0.bresp/rdata/rresp`（Full 另含 `bid`/`rid`/`rlast`）=0；去掉响应门控的变异必红。
- [ ] **V6** 端口面：**钉死期望端口表**（数量 + 名字集合 + 顺序 + `rst_n` 位置 + `rst_n` 不参与前缀）；
      结构体形态端口名 == 手写形态；`manifest` 一致；`.verif` 按端口名解析；
      变异「前缀缺失/两实例同前缀」必红。⚠️ 若实现无法复现 golden 顺序 ⇒ 改为"名字集合相同 +
      顺序差异显式登记"，**不得**用有歧义的数字（文档间 114/153/172 不一致，MUST 以实测 2×7=172 为准）。
- [ ] **V7（metis 重写 · 逐护栏 poison 表）**：
      - `verify_port_naming.sh`：结构体形态下端口名 MUST == `prefix + "ident"`（单次拼接、后缀 == 标识符）；
        `--self-test` 加 struct fixture（前缀不符 / 未具名各转红）；**存量棘轮条目逐条不变**（先统一 1432/1452 数字）。
      - `verify_input_port_additions.sh`：**不判红**（脚本设计为"只列不判"）⇒ 判据 = 增量报告在结构体形态下
        MUST **非零**列出新增 `ch_in` 与各实例化点；`--self-test` 加 struct fixture。
      - `verify_input_port_required_registry.sh` / `verify_rst_n_wiring.sh`：各自 registry/驱动维度投毒转红。
      - 窗口守卫：**G1**（源码含 `axi_windows_non_overlapping(` 调用点）+ **G4**（重叠 TU 编译失败命中 token）
        + **G5**（`grep -rl 'Map::windows' include/axi4` 能扫到引擎/描述符头 ⇒ 其文本 MUST 含 `Map::windows`）。
- [ ] **V8** 泛化边界：D4"必须显式写"各项在代码中各自独立（改 Lite DECERR 拍数不影响 Full，反之亦然；
      `active` 释放判据两侧可独立替换）。
- [ ] **V8′（metis 新增 · 反 slop）**：`describe()` 内 **MUST NOT** 按协议 ID 运行时分支
      （禁 `if (is_full)` / 协议枚举 switch）；协议差异 MUST 落在类型 / 模板参数 / 描述符常量。
- [ ] **V9** 既有面零回归：既有 **3 个互连**测试全绿 + 护栏基线（含棘轮条目）零重写。
      （⚠️ 删掉"产品端口面逐字节不变"——本 change 不改产品，该句为零判别力。）
- [ ] **V10** stall 期间选择信号稳定：W/B/R 变异「锁存路由换活选择」、AW/AR 变异「去 live-until-locked」
      ⇒ 从口 payload 变化 ⇒ 必红；⚠️ 激励 = 第二个 master 在 stall 窗口内举**不同 payload** 的请求；
      含 `last_grant=0` 复位争用前置。
- [ ] **V11** 未映射写：收满 `len+1` W beat **后**才置 `bvalid`，`bid` 回显 `awid`。
- [ ] **V12** `active` 释放（Full 侧）：变异「`rd_active` 从**末拍**改**任一 `r_fire`**」⇒ 后续 R beat 丢弃+挂死
      ⇒ 必红（同一变异对 Lite **不**变红 ⇒ 证明按协议分离）；**并**加"去掉 Lite pack 的 last 位 ⇒ 第 2 笔挂死"变异（D1.1 反向泄漏）。
- [ ] **V13** 仲裁指针轮转=事务完成（写=当前 grant 指向的 slave 的 `bvalid && bready`（主 spec 原文）；
      读=**事务完成拍**握手：单拍 = 该拍 `rvalid && rready`，多拍 = 末拍），禁 `aw_fire`/`ar_fire`/`wlast`/`awready`；
      变异必红（须争用+依赖指针顺序激励）。⚠️ **读侧口径（rev.2 订正）**：不再称「`&&rlast` 契约解释」——
      字面 `rvalid && rready` 在多拍下是电平 ⇒ 指针反复推进 ⇒ 属条款缺陷 ⇒ 由 **ADR-087 rev.2 D8 的第 4 条 MODIFIED** 修正。
      ⚠️ **rev.3 订正**：原判据「违反 `:152`」**不成立**（`:152` 约束 grant 非指针）⇒ 后果 = **仲裁顺序/公平性偏差**
      （不含数据损坏/错路由/挂死）⇒ 论证支点 = 条款自相矛盾 + 与 `:492-493` 冲突。
      **读侧变异**：变异「读指针在**每个响应握手拍**推进」⇒ 必红；⚠️ 指针不是端口 ⇒ MUST 观测「完成后的下一笔授权顺序」，
      **模数盲区**：beat 数 ≡ 1 (mod M) 时变异恒绿 ⇒ 判别激励 `M=4` · `len=1`（2 beat）· 复位后 start=0 ⇒ 合规=m1 / 每拍推进=m2。
      ⚠️ **rev.3 补三条前提**：① 其余全部 master 的请求 MUST 均指向 m0 本次读的同一 slave（否则「下一笔授权」无定义）；
      ② m0 在完成后 MUST 亦对同一 slave 重新提出请求（否则 `M=2` 形态合规与变异**都授权 m1** ⇒ 恒绿）；
      ③ **被测实现的指针表示 MUST 先钉死**（位置型 vs one-hot —— `round_robin_selector` 的 one-hot `last_grant`
      形态下「每拍推进」**幂等** ⇒ 变异恒绿；此时改用源码级判据 + `--self-test` 投毒）。
      ⚠️ **rev.4 订正（critic SF-5）**：③ MUST NOT 写成「指针 MUST 为位置型」（与 D4 冲突 —— D4 选 one-hot）
      ⇒ ⇒ 正确表述 = **判据 MUST 与表示相容**：位置型 ⇒ 观测「下一笔授权」；one-hot ⇒ **源码级判据**。
      ⚠️ **rev.4 补（critic SF-6 · ADR `:582-583` 明令但此前未进 AC 载体）**：MUST **另加一条判据观测
      「在途期间对另一 slave 的新授权顺序」** —— 用于抓「在**首拍**（非末拍）推进」这一最可能的 Full 误移植
      （终态相同、只在 burst 途中的授权决策上可观测 ⇒ 只观测「完成后的下一笔」会漏掉它）。
- [ ] **V14** AW→W 相位分离：W 晚到（含同拍 AW+W 时该拍 W 不被接受）；写路由用 AW 锁存地址，禁活 `awaddr`；
      **反向**：W 先于 AW 到达 ⇒ AW 未握手前 `wready=0`、不吞 beat、不误路由 ⇒ 变异必红。
- [ ] **V15** V3 的 DECERR 用例 MUST 用**非默认映射**实例化（Lite / Full 各自的非默认 Map）。
- [ ] **V16** Full golden 等价：新引擎 Full 实例 vs `AxiInterconnect4x4`（只读）单请求者逐拍+载荷精确；争用按 V1b。
- [ ] **V17** 复位窗口 · Full：中途 `rst_n` 与下游 slave 同窗口拉低 N 拍；复位后 1 笔事务正常完成且无陈旧路由；
      变异「只复位 DUT、slave 不复位」⇒ 挂死/错路由 ⇒ 必红。
- [ ] **V18** 命令平面 live-until-locked：AW/AR select = 空闲 `live_grant` / stall `grant_lat`；
      变异「全程 live_grant」+ 复位争用激励必红；**且**验 0 拍等价（空闲态与 golden 同拍）。
- [ ] **V19（metis 新增 · 参数化判别力）** **非 golden 形状实例**：Full 3×2、Lite 2×5 各一个
      ⇒ 路由档位宽随 M/S 变（3⇒2 位、5⇒3 位），天然抓"位宽按 4/7 写死"。
- [ ] **V20（metis 新增 · 边界）**：`len = 0`（单拍 burst = Lite 退化等价点）/ `len = 15`（16 beat · `awlen` 4 位满值 ·
      route/beat 计数器位宽边界）均覆盖。
- [ ] **V21（metis 新增 · 头文件卫生）**：新头落 `include/axi4/` ⇒ `verify_header_self_contained.sh` +
      `verify_header_odr.sh` + 无 orphan header + 公开符号面登记（`.rddf/checks/public-api-surface.md` + `verify_public_api_visibility.sh`）。
- [ ] **前置门**（P2）：73 位内部 payload + 端口结构体形态 DUT 先过 `--emit-rtl --hierarchical` +
      `verify_hierarchical_rtl.sh` R8′ + Verilator lint + 双后端。
- [ ] **规范面**（D7）：change A 承载 5 条 MODIFIED delta（标题逐字对齐主 spec、不带 `skip_specs`）；
      change B `skip_specs:true` 且归档后手工补 `## Purpose:12-16`；
      ADR-082 留**可 grep** 的修订记录（⚠️ 无机械门 ⇒ AC 只要求"文档存在该记录"，不得声称脚本会拦）。
- [ ] **计数锚点（metis 修正）**：新增测试必然新增 ctest target ⇒ **MUST 按实测更新并写期望值**：
      `CTEST_TOTAL`（分组 `lib`）· 带 `verilator_e2e` 标签则 `VERILATOR_E2E_TOTAL` ·
      双后端 pair 则 `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` ·
      examples 下新增测试源才动 `EXAMPLES_TEST_SOURCES`。**不是**"锚点不变"。
- [ ] **顺序机械保证（metis）**：P3 交付物清单**文件级枚举**且 MUST NOT 含 Lite 实例；P4 的 AC 前置 = P3 的 V1a/V16 全绿。

## 4. Capabilities

- **MODIFIED** capability `axi-interconnect-routing`：
  - `:83-100`（握手决策 = 当拍 grant）→ 登记 live-until-locked 偏离；
  - `:350-362`（状态只在握手当拍更新）→ 登记 `locked`/`grant_lat` 在 `valid` 抬起那拍写入的偏离；
  - `:305`（AXI4-Lite 端口面 19 根 / 标识符==名字串，scoped 到 `AxiLiteCrossbar`）→ **必须选一个**：
    推荐 **(b)** 显式裁定新引擎**不在**适用范围，**并写明管辖新引擎端口面的口径**
    （前缀规则 `prefix+ident` + 由哪个护栏承重），否则 (b) 等于规范空白；(a) 改写为"前缀+成员名"须登记放松既有 3 组件的副作用。
- **`## Purpose:12-16` 适用对象段**：走 change B（`skip_specs:true`）⇒ 归档**后**手工写（无护栏抓落空 ⇒ 立项后 MUST 核 change A 不带 `skip_specs`）。
- **ADR-082**：新增第 4 个互连 ⇒ MUST 留可 grep 修订记录。
- ✅ **悬案已裁定（ADR-087 rev.2 / rev.3 D8，2026-12-08）**：V13 读侧轮转的规范载体定为**第 4 条 MODIFIED**
  （`spec.md:136` 第 4 点）。理由：字面 `rvalid && rready` 在**多拍**下是**电平**（每个响应握手拍都成立）
  ⇒ 指针反复推进 ⇒ **条款缺陷**（非可两解措辞）——论证支点 = 条款自相矛盾（`:147` 总则 vs `:149` 展开式）
  + 与同 spec `:492-493`（读方向完成握手 = `r_valid & r_ready & r_last`）冲突
  （⚠️ **rev.3 订正**：原「违反 `:152`」**不成立** —— `:152` 约束 grant 非指针 ⇒ 后果仅**仲裁顺序/公平性偏差**）。
  改法 = 读侧半句改为「事务完成拍握手」，**写侧半句逐字保留原文**（写侧归属措辞问题登记为 ADR-087 残留⑯，
  本 delta 不碰），编号点 1/2/5 + 原 2 Scenario 逐字保留 + 新增 1 读侧判别 Scenario。
  否决 (ii) 契约解释（字面自相矛盾、靠读者自觉替换）与 (iii) ADDED（只增不替、与 `:136` 并存冲突）。
- ✅ **rev.3 追加（用户裁决 2026-12-08）**：**⑰ 提升为第 5 条 MODIFIED** —— `:136` 第 3 点的「无在途事务」
  **未限定粒度**（字面读作**全局**在途）⇒ 与 `:369`「不同 slave 的并发事务 MUST NOT 被阻塞」**冲突**
  ⇒ 按 `:136` 第 3 点实现即得**全局串行化** ⇒ ⇒ 第 5 条改 `:364`「同一 slave MUST 串行」明确粒度
  MUST 是 `(master, slave, 方向)` + 新增 1 个「异 slave 并发不被阻塞」Scenario；
  `:136` 第 3 点的粒度限定**并入第 4 条块**（同标题 MUST NOT 出现两条 MODIFIED —— 实测 `validate --strict` 报
  `Duplicate requirement in MODIFIED`）⇒ ⇒ delta 由 4 条增至 **5 条**。
  逐字 delta + **真断言**见 `docs/architecture/2026-12-08-adr-087-rev2-d8-delta-handoff.md`。

## 5. Impact（影响面）

### 5.1 改动面
- **新增文件**：通用引擎头（`include/axi4/` 新头，类模板）；**薄 wrapper Component**（持有 `__io` + 端口结构体实例，
  Full 一份、Lite 一份）；端口结构体（master/slave 各一）；`docs/architecture/spikes/*.cpp`；新测试（引擎 Lite/Full 双后端 + 非 golden 形状）。
- **改动文件**：4 文本护栏（P1）+ 窗口守卫登记 + `PORT-NAMING-GUIDE.md`/`include/core/AGENTS.md` 的 P1 不变式口径；
  主 spec 的 5 条 MODIFIED + Purpose（经 change A/B）。
- **爆炸半径**：**中** —— 不改既有产品互连（D5）；但端口面形态 + P1 不变式改口径触及所有按 `cpp_member` 反查的工具/文档
  （Spike B2：`cpp_member = 前缀+成员名`）。
- **P1 工作量订正（metis）**：`scripts/lib/port_naming.py:158-205` 只解析 `__io` 内 `ch_in<T> ident{"literal"}`；
  结构体成员写 `{p+"awaddr"}` ⇒ 正则匹配不到 ⇒ 不是"扩展 4 处小改"，而是**新增提取模式 + 跨文件类型/前缀解析 + 登记表身份方案迁移**。

### 5.2 价值兑现 follow-up（metis）
- **命名 follow-up：`stream-bus-compose-full-soc-cutover`**（替换 full SoC 的 `AxiInterconnect4x4` 调用点 + 去 tie-off/预留窗口）。
  **触发条件**：本 change P3 交付 + V16 Full golden 等价通过。本 change 结项**不含**该收益。

### 5.3 Out of Scope / BACKLOG（P5 移出实施表）
- **既有 `AxiInterconnect4x4` 全局 grant-hold 过阻塞**（`axi_interconnect_4x4.h:333-337`，违反 `spec.md:369`）⇒
  **另立 change 修**；新引擎 MUST 按 per-slave 门控实现，不得固化。本 change 的 V1b″ 提供了该缺陷的反向判据（可作为那条 change 的验收）。

### 5.4 风险
- 误泛化协议时序差异 ⇒ 静默错路由，双后端同源 ⇒ parity 失明 ⇒ 靠 V8/V8′/V19 + 手推期望值；
- 先 Lite 后 Full ⇒ 两个方向静默错 ⇒ 靠 P3/P4 顺序机械保证 + V12；
- 端口结构体不扩护栏就引入 ⇒ 命名债无护栏增长 ⇒ P1 必须先于 P3；
- 73 位内部 payload 本仓无实测先例 ⇒ P2 前置门。

### 5.5 回滚
新引擎是新头 + 不动既有互连 ⇒ 删新头 + 撤回调用点即可；产品端口面零变化。

## 6. metis 结论（gap 分析 · 已逐条处置）

metis 子会话 `ses_daec2d5baffe3refKSTnr9nxvP` 输出 6 节。逐条处置（§编号见上）：

| # | metis 建议 | 处置 |
|---|---|---|
| 1 | §1 真实驱动力 = full SoC tie-off/预留窗口带债 | ✅ §1.1 补事实引用 |
| 2 | 价值兑现时点（本 change 零产品收益） | ✅ §5.2 命名 follow-up |
| 3 | spike 入库后须撤回证据文档"未入库"结论 | ✅ §2.1 P2 完成判据 |
| 4 | ADR-082"发现式扫描"无脚本载体 | ✅ §3 规范面注"无机械门" |
| 5 | 窗口表 Lite target 式 vs Full 下标式二义 | ✅ §2.0 D7 段钉死"描述符提供映射函数"，V15 指明各结构 |
| 6 | 端口面归属 = 薄 wrapper Component 缺失 | ✅ §2 D3 + §5.1 + P3/P4 |
| 7 | V6"逐字逐序"基准未钉（rst_n 位置/前缀） | ✅ V6 钉期望表 + rst_n 规则 |
| 8 | V6 数字不一致（114/153/172） | ✅ V6 以实测 2×7=172 为准 |
| 9 | P0 三项结论式无观测协议 | ✅ §6-10 → §2.1 P0 机判 |
| 10 | N1 悬空 | ✅ §2.1 定义 N1 |
| 11 | 批号与 AC 无映射 | ✅ §2.1 加"每批完成判据"列 |
| 12 | "参数化"不可证（V1a/V2 与 golden 同形） | ✅ V19 非 golden 形状 |
| 13 | 策略对象退化为运行时分支 | ✅ V8′ 禁运行时协议分支 |
| 14 | P5 在实施表内 | ✅ 移到 §5.3 |
| 15 | V9 一半空判据 | ✅ V9 删空半边 |
| 16 | P1 工作量被低估 | ✅ §5.1 订正 |
| 17 | V7 对 input_port_additions 不可实现（只列不判） | ✅ V7 重写为逐护栏 poison 表（该护栏判"非零报告"） |
| 18 | V7 端口命名缺可判形态 / 数字不一致 | ✅ V7 钉 `prefix+ident` + 统一棘轮数字 |
| 19 | 窗口守卫不止 G5（G1/G4/G5 + 文本含 Map::windows） | ✅ V7 |
| 20 | 规格面漏 `:147-151`（读侧 rlast 收紧无承载）+ "§7"悬空指针 | ✅ 已由 **ADR-087 rev.2 D8 裁定**（第 4 条 MODIFIED）：读侧半句改为事务完成拍握手，写侧保留原文，+ 新增 1 读侧判别 Scenario（详见 §4 已裁定段） |
| 35 | **rev.3 新增（oracle 独立审查 REJECT）**：① `:152` 推导不成立（约束 grant 非指针）② one-hot `last_grant` 形态下 V13 变异**恒绿** ③ `M=2` 形态下 Scenario **恒绿** ④ `:136` 第 3 点与 `:369` 冲突（`:136` 第 3 点「无在途事务」未限定粒度 ⇒ 字面 = 全局在途 ⇒ 实现即全局串行化）⑤ 「断言」实为打印（diff 退出码恒 1）⑥ 兄弟条款收紧**无门** | ✅ 全部处置：① 论证支点改为「条款自相矛盾 + 不可实施」，后果收窄为公平性偏差（§2.8.1 第 3 层 rev.3 订正，6 处同步）② V13 增「指针表示 MUST 先钉死」+ one-hot 时改源码级判据 ③ Scenario 增两条前提（同一 slave + m0 重新请求）④ **⑰ 提升为第 5 条 MODIFIED**（改 `:364` + `:136` 第 3 点粒度限定，用户裁决）⑤ 断言改**退出码驱动**（删除行数 + 逐字匹配），判别力 4/4 变异实测 ⑥ 断言覆盖兄弟条款 |
| 21 | `:361` 轮转/反固定优先没判 | ✅ V1b′ |
| 22 | 读写独立/异 slave 不阻塞缺 AC | ✅ V1b″ |
| 23 | 双后端口径缺总则 | ✅ §3 总则 |
| 24 | 手推期望值纪律缺载体 | ✅ §3 手推纪律 + V13 |
| 25 | 锚点 AC 写反（应更新非不变） | ✅ 计数锚点条 |
| 26 | 头文件卫生缺 AC | ✅ V21 |
| 27 | P0/P2 无机械载体（仓外 g++-14 绝对路径） | ✅ P0 机判 + P2 复现入库 + 换仓内说明 |
| 28 | V17 不可判（同窗口复位无观测点） | ✅ V17 |
| 29 | burst 跨窗口激励（V2 变异恒绿） | ✅ V2 激励前提 |
| 30 | len=0 / len=15 / W-先于-AW 未覆盖 | ✅ V20 / V14 反向 |
| 31 | V5/V10 激励不足 | ✅ V5 串线 / V10 不同 payload |
| 32 | V1b"最终被服务"无界 | ✅ 有限拍预算 ≤200 |
| 33 | 复位只覆盖一侧 | ✅ V17 变异 |
| 34 | 同拍 AW+下一笔需断言最终被接受 | ✅ V4 |
| 35 | 顺序保证无机判 | ✅ §3 顺序机械保证 + P3/P4 |
| 36 | `:305` 二选一必须选一个 | ✅ §4 选 (b)+口径 |

> **未采纳 / 待上游**：#20 的 `:147-151` **已裁定为第 4 条 MODIFIED**（ADR-087 rev.2 D8，2026-12-08）⇒ 不再是待上游项；见 §4 已裁定段。
