---
id: feat-ch-cache-stream-soc
kind: feature
status: active
phase_refs: [phase-6]
主题: stream-native cache 与 ch-riscv SoC 组合（ADR-098）
---

## 概述

`include/ch-cache` 独立 stream-native cache 库 + `ChCpuMemBridge`（CPU-profile ↔ canonical MemMapped 单拍桥）
+ 基于通用互连（`include/interconnect`：`MemMappedCore` + L2 真实协议适配器）的
`ch-riscv-mini-soc`（无 cache）与 `ch-riscv-full-soc`（I/D cache）SoC 组合档位；
支持 9 个 MemMapped 协议薄 wrapper（首期端到端参考协议 = AXI4-Lite + APB）。
设计权威 = `docs/adr/ADR-098-ch-cache-and-ch-riscv-soc.md`（Accepted · 2026-12-21）。

实施载体（5 个 improvement，planner 2026-12-21 批准，待 builder P0）：
- `ch-cpu-mem-bridge-2026-12`（`include/ch-cpu` 的 `ChCpuMemBridge`）
- `ch-cache-stream-native-2026-12`（`include/ch-cache` 独立 cache 库）
- `ch-riscv-mini-soc-2026-12`（共享 SoC core 落点 `examples/ch-riscv-soc-common/` + mini SoC + AXI4-Lite/APB 端到端）
- `ch-riscv-full-soc-2026-12`（I/D cache + S=2 RAM/MMIO 窗口 + full 端到端）
- `ch-riscv-soc-multiprotocol-2026-12`（其余 7 协议薄 wrapper + AHB-Lite 能力门 + 9 协议 smoke）

依赖顺序：bridge ∥ cache → mini-soc → full-soc；多协议 wrapper 依赖 mini-soc 的共享 core/wrapper 框架
+ `ch-cache-stream-native-2026-12`（cache×9 兼容 smoke）；建议实施顺序 mini → full → multiprotocol
（后合入者统一刷新共享登记/锚点）。

## 跨阶段拆分

### phase-6
- `ch-cpu-mem-bridge-2026-12`：D2/V2 —— `ChCpuMemBridge`（每腿 1 实例、I 只读特化、映射真值表、tag 锁存回填、从端契约、字段契约 `core:ch_cpu`、双后端）
- `ch-cache-stream-native-2026-12`：D1/D5/V1/V3 —— `include/ch-cache`（I/D 组件、canonical MemMapped 双边、write-through、fill 原子提交、窗口旁路、单拍 fill、双向零依赖护栏、字段契约 `core:ch_cache`、双后端）
- `ch-riscv-mini-soc-2026-12`：D3/D6/D7/V4(mini) —— 共享 SoC core + mini SoC + AXI4-Lite/APB 薄 wrapper + 端到端 + 系统复位契约 + 结构判据
- `ch-riscv-full-soc-2026-12`：D1/D3/D7/V4(full) —— 共享 core cache 配置 + I/D cache + S=1/S=2（RAM+MMIO）用例 + 带 cache 端到端 + 窗口子集 `static_assert`
- `ch-riscv-soc-multiprotocol-2026-12`：D3/D5/V5 —— 其余 7 协议薄 wrapper + AHB-Lite 能力门（仅全宽写；SB/SH 显式 `SlaveErr` 零总线写）+ 9 协议装配/单读写 smoke + cache↔9 协议兼容 smoke（硬依赖 mini-soc + ch-cache-stream-native）

## 验收标准
- [ ] ADR-098 V1–V8 逐项映射到 5 个 change 的 Acceptance（V8 回填：立项后 AC 映射 + 关联 change 指针）
- [ ] `ch-cpu-mem-bridge-2026-12` 通过其 Acceptance（含字段契约 `core:ch_cpu` 行、双后端 parity）
- [ ] `ch-cache-stream-native-2026-12` 通过其 Acceptance（含事务计数判别性判据、双向零依赖护栏、`core:ch_cache` 行）
- [ ] `ch-riscv-mini-soc-2026-12` 通过其 Acceptance（共享 core 唯一、AXI4-Lite/APB 端到端、D7 系统复位）
- [ ] `ch-riscv-full-soc-2026-12` 通过其 Acceptance（S=1/S=2、窗口子集断言、带 cache 端到端）
- [ ] `ch-riscv-soc-multiprotocol-2026-12` 通过其 Acceptance（7 wrapper + AHB 能力门 + SB/SH 判据 + 显式延后登记）
- [ ] 保护面零 diff（`include/cpu/**`、`include/axi4/**`、`include/interconnect/**`、`include/chlib/**`、`include/core/**`、`src/**`、既有 examples、ADR-092..097 正文）
