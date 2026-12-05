# 两处 ADR dated 订正 —— 审查降级记录（2026-12-05）

- **对象**：
  1. `docs/adr/ADR-079-full-line-fetch-bus-and-stall-semantics.md` **§7.3**
  2. `docs/adr/ADR-084-d4prime-i-tcm-port-sharing.md` **§8.1**
- **角色**：architect（build agent）
- **结论**：两段均为**现状事实的 dated 订正**，**未触任何决策条目**；审查调用因
  `Model unavailable: opencode/minimax-m4` 失败 ⇒ 未取得独立判定，以下为内置自检结论。

## 1. 自检（逐条）

| 判据 | 结论 |
|---|---|
| 是否只改**现状陈述**、不改决策/不变量 | ✅ ADR-079 §7.3 只改「D 侧 5 通道 → 4 通道」这一事实；D1–D5 与「协议层同型 ≠ `ready` 语义层同型」的论点不变 |
| 同上（ADR-084）| ✅ §8.1 只撤回「`b_ready` 恒真驱动仍是掩盖项」这一现状；D1–D3、§7 已决项、B 保持顺序纪律均不变；并明确「移除的是 **D-L1** 的 B 面，不是 mux/I-TCM 侧的 B 面」 |
| 是否与既有 dated 记录冲突/重复 | ✅ 不重复：ADR-079 §7.2 记 D-4′ 裁决；§7.3 记通道数事实。ADR-084 §7.4 记 D11 注记；§8.1 记掩盖项失效 |
| 事实准确性（D-L1）| ✅ 4 通道（AR/R/AW/W）；核 `d_*` = **7 IN + 15 OUT = 22**，无 B；证据 = `include/cpu/cache/d_cache_sync.h` 头注释、`examples/riscv-full/AGENTS.md` 117 端口表、commit `c5f87ac5` |
| 事实准确性（掩盖项）| ✅ `d_cache_sync.h` 的 `b_ready` 端口已物理移除；`tests/test_tcm_axi_slave.cpp` 的 `bready` 恒 1 已在 `beb2465e` 改写 |
| 是否还需订正其他载体 | 头注释已随 c2 批同步；capability 描述由 C-B8 的 spec delta 承担 ⇒ 无需在本轮追加 |

## 2. 待办

- 审查通道恢复后，可把这两段并入一次轻量 oracle 复核（只判「未触决策」）。
- 在此之前，两段**保持现状**（dated 记录本身不改变任何裁决，属可追溯的事实订正）。
