# Proposal: full SoC 切换到通用 stream 互连引擎（价值兑现 · 修预留窗口挂死）

- **Improvement**: `.rddf/improvements/stream-bus-compose-full-soc-cutover-2026-12.md`
- **架构依据**: ADR-087 D5（等价通过后替换调用点）
- **硬前置**（均已归档）：change A（引擎）+ mapped-fixes（已映射正确性）+ compliance（ERR/DECERR + 复位）

## Why

EngineMS 全链 spec 合规已就绪。full SoC 当前用 `AxiInterconnect4x4`（`rv32i_full_soc_top.h:161`），其预留窗口 w2/w3
（`full_soc_interconnect_map.h:41-42`）tie 0 ⇒ 访问 `0xF000_0000`/`0xF001_0000` **挂死（非 DECERR）= 违反主 spec**。
本 change 替换为 EngineMS 薄 wrapper 并消除该缺陷。

## What Changes

- `rv32i_full_soc_top.h`：`AxiInterconnect4x4`（ch_layer）→ EngineMS 薄 wrapper（`__io` 端口结构体 + `describe` 内 `EngineMS::build`）。
- `full_soc_interconnect_map.h`：预留 w2/w3 **移出表**（未映射 ⇒ DECERR）或改为 kErr 档（design 定；必要时扩展 FullWindowDesc 支持 kErr）。
- 端口接线：core I/D-L1（m0/m1）→ master 端口；I-TCM/D-TCM（s0/s1）← slave 端口；`rst_n ← !ext_rst`。
- 去 s2/s3 tie-off。

## 目标 / 非目标

- **目标**：full SoC 用 EngineMS；预留/未映射/MMIO → DECERR（不挂死）；已映射零回归；复位对齐。
- **非目标**：不改引擎本体（已归档）；不改主 spec；不删既有 `AxiInterconnect4x4`（保留可回滚）。

## 批次（详见 tasks.md）

- b1 wrapper + 窗口表（预留→ERR）· b2 接线 + rst_n · b3 产物面/parity + 收口

## 验证

- AC1–AC6 见 improvement §3；双后端 / Verilator parity + 现有 full SoC 测试；预留/未映射 DECERR 判别性用例。
- `verify_openspec_delta`（skip_specs）/ docs-links / 产物面护栏全绿。
