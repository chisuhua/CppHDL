# AGENTS.md - HDL Library Headers

Child of root `AGENTS.md`. Covers all under `include/`.

## OVERVIEW
Header-only HDL library: core primitives, AST definitions, component library, bundles, AXI, CPU.

## STRUCTURE
```
include/
├── ch.hpp              # Aggregator: core + types (use in examples/tests)
├── chlib.h             # Aggregator: chlib components (arithmetic, stream, fifo...)
├── component.h         # Component base class
├── device.h            # Device wrapper for simulation
├── simulator.h         # Simulator main interface
├── codegen_verilog.h   # Verilog code generator
├── codegen_dag.h       # DAG code generator
├── module.h            # Module template
├── core/               # Core primitives (AGENTS.md)
├── ast/                # AST nodes (AGENTS.md)
├── chlib/              # HDL components (AGENTS.md)
├── bundle/             # Bundle type defs (stream, axi, flow)
├── axi4/               # AXI4 interconnect + peripherals (AGENTS.md)
├── interconnect/       # 通用可插拔互连层（canonical/core/proto/fabric · AGENTS.md）
├── cpu/                # RV32I core, cache (AGENTS.md)
├── ch-cpu/             # stream-native RV32I 微架构（core/ ISA 无关 + riscv/ RV32I 适配 + 根转发头 · ADR-096/097 · AGENTS.md）
├── ch-cache/           # stream-native cache 库（ChStreamDCache / ChStreamICache · ADR-098 D1/D5 · AGENTS.md）
├── ch-dev/             # 片上设备库（ChMemMappedRamSlave / ChMemMappedRegBlock + 6 外设 IP + DMA IP ChDma · ADR-099 D4 / ADR-106 / ADR-107 · AGENTS.md）
├── ch-stream/          # stream 视图层（ChStreamMux<N,T> · ADR-100 · AGENTS.md）
├── ch-verif/           # 测试侧 canonical MemMapped + 边界流族流量库（MemMappedDriver/Responder · StreamProducer/StreamConsumer · ADR-104/105 · 具名例外 · AGENTS.md）
├── noc/                # NoC 多跳路由层（ADR-102 · Route 双模型/router/mesh · AGENTS.md）
├── lnode/              # Logic node impl types
├── bv/                 # Bit-vector math (gmp/mpfr)
└── utils/              # Cross-cutting helpers (logger, format, source_info, destruction_manager)
```

## CONVENTIONS
- **Public entry**: `#include "ch.hpp"` (core) or `#include "chlib.h"` (components)
- **Include guards**: `#pragma once` throughout
- **Namespace**: `ch::core` for core, `ch::chlib` for components, bare `ch` for API
- **Header-only**: All headers are self-contained; impl in `src/` for codegen/simulator

## ANTI-PATTERNS
- Include individual `include/core/*.h` from examples — use `ch.hpp` instead
- Include individual `include/chlib/*.h` from examples — use `chlib.h` or `ch.hpp`
- Define new AST nodes without registering in `create_instruction()`

## PHASE GATES
Follow root AGENTS.md: **编译通过 + 测试覆盖 + 文档同步** before any merge. New headers must be self-contained, self-testable, and have a corresponding usage example. **No orphan headers** — every `.h` must be included by at least one `.cpp` or aggregator.

## 库族分类表（ADR-101 D5 · `ch-*` 前缀语义可 grep）

| 层 | 落点 | ns | 性质 | `ch-*` 前缀 |
|---|---|---|---|---|
| L0 语义 | `include/chlib/**` | `chlib` | 行为语义唯一持有者 | — |
| L0 视图层 | `include/ch-stream/**` | `ch::ch_stream_component` | 协议无关局部接线件的 Component 化 | ✅（视图层） |
| L1 引擎 | `include/interconnect/core/**` | `ch::interconnect` | helper-only（**不得** `__io`） | — |
| L2 协议适配 | `include/interconnect/proto/*/**` | `ch::interconnect::proto::*` | 协议差异收敛 | — |
| **装配层** | `include/interconnect/fabric/**`（ADR-101） | `ch::interconnect::fabric` | L1+L2 → 有具名端口的 Component（per-profile） | ❌ 不用 |
| **多跳路由层** | `include/noc/**`（ADR-102） | `ch::noc` | NoC 多跳路由层 | ❌ 不用 |
| 领域 IP | `include/ch-{cache,cpu,dev}/**` | `ch::ch_*` | canonical profile 上的领域 IP | ✅ 用 |
| 验证库（测试侧） | `include/ch-verif/**`（ADR-104 / ADR-105） | `ch::ch_verif` | 测试侧 canonical MemMapped 流量库 + **边界流族**（`StreamProducer` / `StreamConsumer` / `StreamScoreboard` · ADR-105）（非 synthesizable · 不产生硬件节点 · 不进 RTL 产物面） | ⚠️ **具名例外**（ADR-104） |

⇒ `ch-*` 前缀 = **可复用组件库**（**唯一具名例外**：验证库 `include/ch-verif/**` · ADR-104 / ADR-105）；机器判据 = 「位于 `include/<name>/` 顶层且带 `ch-` 前缀」
（护栏 `scripts/verify_interconnect_fabric_boundary.sh` 守装配层边界与 core helper-only 纪律）。
后续非组件库不得仅凭 `ch-` 前缀自行归类（默认语义不变）。
