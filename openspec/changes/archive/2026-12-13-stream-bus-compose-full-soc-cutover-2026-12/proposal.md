# Proposal: full SoC 切换到通用 stream 互连引擎（价值兑现 · 退役「挂死判据」）

> ⚠️ **已被 ADR-088（并行轨）取代 · 本 change 不再实施**（2026-12-09）：
> 本「就地替换 legacy full SoC」方案踩 **ADR-086 D1**（s2 预留 tie0 · U6 逐字不变）⇒ 放弃；
> 改走 `docs/adr/ADR-088-stream-bus-product-line.md` 的**并行轨**（legacy 冻结 golden + 新 stream SoC 独立地址语义）。
> 本文保留作**决策演进记录**（metis/critic 的纠错见 improvement §6）。后续见 `.rddf/handoffs/next-session-2026-12-09-stream-bus.md`。
>
> **归档口径（2026-12-13）**：本 change **从未实施**（tasks 0/10）⇒ 按「被取代 ⇒ 归档留存」处置
> （仓内先例 `2026-10-15-2026-10-16-deprecate-hdl-logical-operators-redo`）⇒ 移入
> `openspec/changes/archive/2026-12-13-stream-bus-compose-full-soc-cutover-2026-12/`；
> **无 `specs/` delta ⇒ 未合并任何规格**（`--skip-specs`）⇒ 主 spec 不受本 change 影响。

- **Improvement**: `.rddf/improvements/stream-bus-compose-full-soc-cutover-2026-12.md`（metis 1 轮已处置）
- **架构依据**: ADR-087 D5（等价通过后替换调用点）
- **硬前置**（均已归档）：change A（引擎）+ mapped-fixes（已映射正确性）+ compliance（ERR/DECERR + 复位）

## Why

主目标 = **产品化兑现 ADR-087 D5**（full SoC 的 xbar 换 EngineMS）。附带修**唯一真实缺陷**：

- `FullSocInterconnectMap` 4 窗口：w0=I-TCM · w1=D-TCM · **w2=kReserved→s2（tie 0）· w3=kDram→s3=L2（活主存）**。
- **真实缺口仅 w2**：`0xF000_0000..0xF000_0FFF` → s2（死从口）⇒ 挂死（非 DECERR）。
- **「挂死」被固化成判据**：`test_full_interconnect.cpp` 的 U6 断言「`0xF000_0000` ⇒ s2 无响应（不是 DECERR）」⇒ 本 change 退役它。
- （**metis 纠错**：w3 是主存段不是预留 · MMIO 不进 full xbar · `0x9000_0000` 类未映射今天已 DECERR ⇒ 均与本 change 无关。）

## What Changes（方案 c · 保 4 窗口 + s2 DECERR 从件）

- `Rv32iFullSocTop::describe()`：`AxiInterconnect4x4`（ch_layer）→ EngineMS（内联 `FullMasterSignals` + `Eng::build(...)`，倾向；或薄 wrapper）。
- **表不动**（`FullSocInterconnectMap` 保持 4 窗口，S=4）；**s2 接 ~20 行 DECERR 应答从件** ⇒ `0xF000_0000` 由挂死变 DECERR。
- 退役 U6（→DECERR + 零 slave）、修 U8（`0xF001_0000` →L2）。
- `rst_n ← !ext_rst`（单次取反）。

## 目标 / 非目标

- **目标**：full SoC 用 EngineMS；w2 由挂死变 DECERR；主存/已映射零回归；复位对齐。
- **非目标**：不改引擎 `mapped` 判据 / 不改主 spec / 不删旧 `AxiInterconnect4x4`（保回滚）/ 不做 ISA 级 trap（DECERR 不到 ISA）。

## 批次（详见 tasks.md）

- b1 装配 + s2 DECERR 从件 + U6/U8 · b2 接线 + rst_n + bready/延迟 · b3 产物面 + 930 断言 DRAM 回归 + 锚点

## 验证

- AC1–AC6 见 improvement §3；`test_full_soc_dual_parity`（930 断言 DRAM）+ `test_full_soc_l2`(7) + `test_rv32i_full_soc` + `test_dma_boot` + 双后端 parity + Verilator 产物面。
- `verify_openspec_delta`（skip_specs）/ docs-links / 产物面护栏全绿。

## 用户可见变更

- 无（本 change 从未实施，已被 ADR-088 并行轨方案取代并归档留存；无代码 / 公开 API / 行为 / spec 变化）。
