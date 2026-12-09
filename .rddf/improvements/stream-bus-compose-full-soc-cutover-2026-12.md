---
name: stream-bus-compose-full-soc-cutover-2026-12
priority: P1
source: >-
  ADR-087 D5「引擎等价通过后替换调用点，替换本身另立 change」+ change A 的 design/improvement §5.2 命名的价值兑现 follow-up。
  full SoC 当前用 `AxiInterconnect4x4<32,32,4,FullSocInterconnectMap>`（`examples/riscv-full-soc/src/rv32i_full_soc_top.h:161`），
  其预留窗口 w2/w3（`full_soc_interconnect_map.h:41-42`）tie 0 ⇒ 访问 `0xF000_0000`/`0xF001_0000` 挂死（非 DECERR）。
phase: phase-5
category: axi4
type: refactor
状态: draft
状态依据: >-
  2026-12-09 由 builder 代登记（oracle/compliance 收口后）。硬前置 = engine 已 spec 合规：
  change A（引擎）+ mapped-fixes（已映射正确性）+ compliance（ERR/DECERR + 复位）**均已归档**。
  本 change 只替换 full SoC 的互连调用点 + 修预留窗口挂死，不改引擎本体。
created_at: 2026-12-09
evidence: >-
  examples/riscv-full-soc/src/rv32i_full_soc_top.h（xbar 接线 m0=I/D-L1 → s0/s1 + s2/s3 预留 tie）
  · examples/riscv-full-soc/src/full_soc_interconnect_map.h（4 窗口 · w2/w3 预留）
  · openspec/changes/archive/2026-12-09-stream-bus-composition-2026-12/（引擎）
  · .../2026-12-09-stream-bus-composition-compliance-2026-12/（ERR/复位）
---

# Improvement: full SoC 切换到通用 stream 互连引擎（价值兑现 · 修预留窗口挂死）

## 1. Why

EngineMS 全链已就绪并归档（change A + mapped-fixes + compliance）：已映射正确（live-until-locked · 空闲载荷回零 ·
窗口守卫 · Lite PROT）、未映射自应答 DECERR 不挂死、有复位入口。ADR-087 D5 的价值兑现 = **把 full SoC 的
手写 `AxiInterconnect4x4`（116 端口）替换为 EngineMS 薄 wrapper**。当前 full SoC 的两个缺陷：

1. **预留窗口挂死**：`FullSocInterconnectMap` 的 w2/w3（`full_soc_interconnect_map.h:41-42`）在表里 ⇒ 访问
   `0xF000_0000`/`0xF001_0000` 被路由到 s2/s3（tie 0）⇒ **无响应 ⇒ 挂死**，**不是** DECERR
   （主 spec「未映射 MUST 自应答 DECERR 且不挂死」被违反）。
2. **维护面**：116 端口手写 vs EngineMS 1 行装配。

## 2. What Changes

- **替换调用点**：`examples/riscv-full-soc/src/rv32i_full_soc_top.h` 的 `AxiInterconnect4x4`（`ch_layer`）→
  EngineMS 薄 wrapper（`__io` 端口结构体 + `describe` 内 `EngineMS<M,S,…>::build`）。
- **窗口表 → ERR 语义**：预留 w2/w3 **移出表**（未映射 ⇒ ERR DECERR）或改成 kErr 档 ⇒ 消除「挂死」缺陷。
  ⚠ FullWindowDesc 是「下标 == 从口」（无 target）；若需保留 w2/w3 为显式 ERR 档，扩展 FullWindowDesc 支持 kErr（design 定）。
- **端口接线**：core I/D-L1（m0/m1）→ 对应 slave 端口结构体；I-TCM/D-TCM（s0/s1）← 从口；`rst_n` 接线（低有效）。
- **去 tie-off**：移除 s2/s3 的 tie 0（改为 ERR 档 / 不路由）。

## 3. Acceptance

- [ ] **AC1 替换**：full SoC 顶层用 EngineMS 装配；不再实例化 `AxiInterconnect4x4`。
- [ ] **AC2 预留/未映射 → DECERR**：访问 `0xF000_0000`/`0xF001_0000`/MMIO/未映射地址 ⇒ AW/AR 被接受 + DECERR（非挂死）；MUST NOT 有真实 slave 看到。
- [ ] **AC3 已映射零回归**：I-TCM/D-TCM 读写的 full SoC RTL 行为与替换前一致（双后端 / Verilator parity + 现有 full SoC 测试）。
- [ ] **AC4 复位**：`ext_rst` → 互连 rst_n（低有效）与下游 slave 同窗口；复位后事务正常。
- [ ] **AC5 产物面**：`tb_riscv_full_soc`（`--emit-rtl` / `--hierarchical`）生成 + Verilator lint + 跑通（checks 不降）。
- [ ] **AC6 计数锚点**：按实测更新（若新增 ctest target / dual-pair）。

## 4. Capabilities

- 复用 `axi-interconnect-error-responder` / `axi-interconnect-reset-window` / `axi-interconnect-command-lock`（引擎能力），
  在 full SoC 产品面兑现（预留/未映射不挂死 + 复位 + 已映射正确）。

## 5. Impact

- **改动面**：`examples/riscv-full-soc/src/rv32i_full_soc_top.h`（xbar → EngineMS wrapper）· `full_soc_interconnect_map.h`
  （预留窗口 → ERR / 移出表）· 可能扩展 `FullWindowDesc`（kErr 档）· full SoC parity 测试。
- **硬前置**：change A + mapped-fixes + compliance 已归档（引擎 spec 合规）。
- **风险**：中高 —— 产品 RTL 接线面（116 端口 → 30 字段 + adapter）+ 预留窗口语义变化；靠双后端 parity + 产物面 + 现有 full SoC 测试。
- **回滚**：新 wrapper 是新增头/装配 ⇒ 撤回调用点 + 保留 AxiInterconnect4x4 路径即可（不删旧互连）。
- **不做**：full SoC 仍用 116 端口手写互连；预留窗口访问继续挂死（违反 spec）。
