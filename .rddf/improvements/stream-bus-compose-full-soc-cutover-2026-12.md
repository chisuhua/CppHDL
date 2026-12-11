---
name: stream-bus-compose-full-soc-cutover-2026-12
priority: P1
source: >-
  ADR-087 D5「引擎等价通过后替换调用点」+ change A §5.2 命名 follow-up。full SoC 用
  `AxiInterconnect4x4<32,32,4,FullSocInterconnectMap>`（`rv32i_full_soc_top.h:161`）。**真实缺口仅 w2**
  （`kReserved`→s2 tie 0 · `0xF000_0000` 4KiB ⇒ 挂死而非 DECERR）；w3 = `kDram`→s3 = **L2 活主存**（非预留）。
phase: phase-5
category: axi4
type: refactor
状态: superseded（已被 ADR-088 并行轨取代 · 本 change 不实施）
状态依据: >-
  ⚠️ **2026-12-09 已被 ADR-088（并行轨）取代**：就地替换 legacy full SoC 踩 ADR-086 D1（s2 预留 tie0 · U6 逐字不变）
  ⇒ 放弃改走「legacy 冻结 golden + 新 stream SoC 独立地址语义」。本文保留作决策演进记录。原记录见下。
状态依据: >-
  2026-12-09 builder 代登记 + **metis 1 轮**（16+ 条，含关键事实纠错：w3 是主存不是预留 · MMIO 不进 full xbar ·
  真实缺口仅 w2）。硬前置 change A + mapped-fixes + compliance 均已归档。主目标 = 产品化兑现 ADR-087 D5 + 退役「挂死判据」U6。
created_at: 2026-12-09
evidence: unmeasured
参考: >-
  examples/riscv-full-soc/src/full_soc_interconnect_map.h（4 窗口 · w2=kReserved · w3=kDram→s3=L2）
  · rv32i_full_soc_top.h（xbar m0=D-L1/m1=I-L1 · s3→L2 · s2/s3 预留接线）
  · examples/riscv-full-soc/tests/test_full_interconnect.cpp（U6 把「0xF000_0000→s2 无响应」固化为判据）
  · 归档：stream-bus-composition / mapped-fixes / compliance
---

# Improvement: full SoC 切换到通用 stream 互连引擎（价值兑现 · 退役「挂死判据」）

> **metis 纠错（务必按此，勿沿用初稿的错误事实）**：
> · **w3 = `kDram` → s3 = L2 = 活的主存段**（`full_soc_interconnect_map.h:43` · `rv32i_full_soc_top.h:626+` 已接 L2）≠ 预留。
> · **MMIO（`0x8010_0000`）根本不进 full xbar**（核内 pre-cache 改道）⇒ 与本 change 无关；`0x9000_0000` 类未映射**今天已是 DECERR**。
> · **真实缺口 = 仅 w2**（`kReserved`→s2 tie 0 · `0xF000_0000..0xF000_0FFF` 4KiB ⇒ 挂死）。缺陷面积是「1 个 4KiB 窗口」，不是「预留×2 + MMIO」。

## 1. Why

主目标 = **产品化兑现 ADR-087 D5**（把 full SoC 的 116 端口手写 `AxiInterconnect4x4` 换成 EngineMS，使引擎从「已归档的库」变为「产品在用」）。附带修复一个**真实缺陷**：

- **w2 挂死**：`FullSocInterconnectMap.windows[2] = {kReserved, …}` → s2（tie 0）⇒ 访问 `0xF000_0000..0xF000_0FFF` 被路由到死从口 ⇒ **无响应挂死**（主 spec「未映射 MUST 自应答 DECERR 且不挂死」被违反）。
- **「挂死」被固化成判据**：`test_full_interconnect.cpp` 的 **U6** 断言「`0xF000_0000` ⇒ s2 无响应（**不是** DECERR）」——这才是「违反主 spec」的载体，cutover MUST **退役 U6**。

> **收益表述纠正（metis）**：新 wrapper 端口面 ≈ 121 根（2×30 master + 2×30 slave + rst_n），SoC 侧接线不减反增 ⇒ **收益是「1094 行手写互连 → ~426 行引擎」，不是「接线行数下降」**。AC 不得以「端口/接线变少」为判据。

## 2. What Changes（方案 c · metis 推荐：保 4 窗口 + s2 → DECERR 应答从件）

- **表形态 = 保 4 窗口不动**（`FullSocInterconnectMap` 不变 ⇒ 旧互连 / 探针 / 回滚全部成立）：
  w0=I-TCM→s0 · w1=D-TCM→s1 · w2=kReserved→s2 · w3=kDram→s3=L2 ⇒ `S = 4`（**≥3**：含 L2）。
- **s2 接一个 ~20 行 DECERR 应答从件**（AW/AR 接受 + W 收 + B/R = DECERR）：`0xF000_0000` → **DECERR**（不再挂死）。
  （备选 a「缩表为 3 窗口」会把 `0xF000_0000` 变未映射 → 引擎 ERR；但会破坏旧 4×4 互连与探针的可编译性 ⇒ 回滚不再成立；备选 b「kErr 档」要改引擎 `mapped` 判据（`tgt < S`）⇒ 与本 change「不改引擎」冲突。**取 c**。）
- **替换调用点**：`rv32i_full_soc_top.h` 的 `AxiInterconnect4x4`（ch_layer）→ EngineMS wrapper 或**直接内联**（见 design §1：inline `FullMasterSignals` + `Eng::build` 更省，零新增 module/端口）。`Eng::build(..., rst_n)` 接 `!ext_rst`。
- **退役 U6**：`0xF000_0000` 判据从「→s2 无响应」改为「**→ DECERR + 零 `s*_awvalid/arvalid`**」。**修 U8**：`0xF001_0000` 现断言「→s3 无响应」**已过时**（L2 已在 b2/b3 接上）⇒ 改为「**→ 路由到 L2 从口**」。

## 3. Acceptance（metis 补强后可判定）

- [ ] **AC1 替换**：**产品头** `rv32i_full_soc_top.h` 内 `AxiInterconnect4x4` == 0（探针 `full_interconnect_probe.h` 若保留则显式豁免，否则随 U6 同批退役）；full SoC 用 EngineMS 装配。
- [ ] **AC2 预留 w2 → DECERR（不挂死）**：写 = AW + `awlen+1` 个 W ⇒ `bresp=DECERR`；读 = AR + `arlen+1` 拍、每拍 `rresp=DECERR`、**末拍 rlast=1**；观测层 = **互连探针**（`s*_awvalid/arvalid==0` + `m0_bresp/rresp`），**非** ISA 层（D-L1/I-L1 的 `r_resp` 无消费者 ⇒ DECERR 不到 ISA = 已知边界）。刺激含 `0xF000_0FFF`（段末，今天挂死）。
- [ ] **AC3 主存/已映射零回归（点名清单）**：`test_full_soc_dual_parity`（DRAM 读 / DRAM 写两个 TEST_CASE · 930 断言）· `test_full_soc_l2`（7 用例）· `test_rv32i_full_soc` · `test_dma_boot` 全绿；改前/改后 `store_count`/`writeback_count` 逐值相同（手推不变）。
- [ ] **AC4 复位**：`rst_n ← !ext_rst`（单次取反）；新 wrapper/内联组件 `rst_n` 进 `scripts/verify_rst_n_wiring.sh` 的 `COMPONENTS_W_RST_N`；复位后事务正常。
- [ ] **AC5 产物面**：`tb_riscv_full_soc`（`--emit-rtl` / `--hierarchical`）生成 + Verilator lint + 跑通；module 名变更（`AxiInterconnect4x4`→引擎）同步两处人工台账（`examples-rtl-expectations.md` / `examples-rtl-sim-targets.tsv`，顺手修 17 vs 18 漂移）。
- [ ] **AC6 约束**：`m0_bready` tie 1 的承重（引擎写侧 `act` 只在 `b_fire` 清）加断言/判据；**延迟预算** —— 引擎 W 通道比旧互连晚 1 拍，改后实测 DRAM 程序完成拍 ≤ `kCycles`（否则 `kExpectStores` 假红）；计数锚点按实测更新。

## 4. Capabilities

- 复用引擎能力（`axi-interconnect-error-responder` / `-reset-window` / `-command-lock`），在 full SoC 产品面兑现；新增 `full-soc-decerr-responder`（s2 的 DECERR 从件）。

## 5. Impact

- **改动面**：`rv32i_full_soc_top.h`（xbar → EngineMS）/ s2 DECERR 从件 / `test_full_interconnect.cpp`（U6 改判据、U8 修）/ 两处产物台账 / rst_n 登记。
- **硬前置**：change A + mapped-fixes + compliance 已归档。
- **风险**：中高 —— 产品 RTL + **930 断言 DRAM 用例** + 7 L2 组件用例回归；parity 抓不到「两侧同错」（靠手推 store_count 对照）。**表/旧互连/探针保持不动**（方案 c）⇒ 回滚 = 撤回调用点成立。
- **不做**：不改引擎 `mapped` 判据；不改主 spec；不删旧 `AxiInterconnect4x4`；引擎对违约 master（`awlen` 与 W 拍数不符）无超时 = 已知边界。
- **已知边界（metis）**：DECERR 在 ISA 层不可见（静默脏数据）· I-L1 取指未映射 → 冻结（非 trap）· 违约 master 无超时 · 复位拍 slave 侧 B 在途（引擎只清自己状态）。

## 6. metis 结论（1 轮 · 已处置 · 关键纠错）

| # | metis 发现 | 处置 |
|---|---|---|
| 1 | **w3 = kDram→s3=L2 = 活主存（非预留）** | ✅ §1/§2 重写；S≥3（实取 4）；**MUST NOT 缩为 2 窗口**（否则主存 DECERR 全挂） |
| 2 | MMIO 不进 full xbar（pre-cache 改道）；`0x9000_0000` 今天已 DECERR | ✅ §1 移除 MMIO 论述；真实缺口仅 w2 |
| 3 | 「挂死」被 U6 固化为判据 | ✅ §2 退役 U6（→DECERR+零 slave）+ 修 U8（→L2） |
| 4 | 缩表破坏旧 4×4 互连/探针可编译性 ⇒ 回滚不成立 | ✅ 取方案 c（保 4 窗口 + s2 DECERR 从件） |
| 5 | kErr 档要改引擎 `mapped` 判据（tgt<S） | ✅ 降为备选并注明冲突 |
| 6 | N==S 哨兵不变量 | ✅ 方案 c 下 N=S=4 自然成立（design 加 static_assert） |
| 7 | D-L1 无 B ⇒ bready tie 1 承重（bready=0 写平面永久锁死） | ✅ AC6 加断言/判据 |
| 8 | 116→121 端口，「1 行装配」是话术 | ✅ §1 收益表述纠正，禁止以接线行数为判据 |
| 9 | wrapper Component vs 内联 signals | ✅ design §1 论证（倾向内联） |
| 10 | AC3 需点名测试（930 断言 DRAM / 7 L2） | ✅ AC3 列清单 |
| 11 | rst_n 进 COMPONENTS_W_RST_N + 单次取反 | ✅ AC4 |
| 12 | 延迟预算（引擎 W 晚 1 拍 vs kCycles=300） | ✅ AC6 |
| 13 | DECERR 不到 ISA / 违约 master 无超时 / 复位拍 B 在途 | ✅ §5 已知边界 |
