---
id: feat-stream-bus-product-line
kind: feature
status: active
phase_refs: [phase-6]
主题: stream-bus 产品线并行轨（ADR-088 · FullAdapter · stream SoC · golden 差分）
---

## 概述
ADR-088（Accepted）stream-bus 产品线并行轨：legacy full SoC 冻结为 golden（manifest 化），
新建 stream-native 装配 = `EngineMS` + 逐 IP 适配器（新 `FullAdapter` + 复用 `LiteAdapter`）。
设计权威 = `docs/architecture/stream-bus-product-line-design.md`；判据 V1–V9 由关联
change `stream-interface-hw-and-soc-2026-12` 消费。

## 跨阶段拆分

### phase-6
- `FullAdapter`（`include/axi4/stream_interconnect_full.h` · D/I 腿逐字段契约 + prot tie + example-only 登记）
- `StreamFullIc` 薄 wrapper（D3.1 形态 · `__io` 端口结构体 · build 显式传 rst_n）+ stream 地址表头（N==S 断言 + 反例 ×2）
- `StreamFullSocTop`（对齐 legacy 9 根 · DMA 腿不上引擎）+ TB 四模式 + 独立 SV TB
- golden manifest（`.rddf/checks/stream-golden-manifest.md`）+ 差分判据（读回哨兵 + 末 store 变异）
- DECERR 穿透判据 + trap-loop 联动（ADR-071 v1.3 口径）
- `StreamRiscvMini`（C6 快照 51/产物 53 drop-in · M=1,S=1 表 `{kDtcm}` · 同 change 后置批）
- builder 移交项 ×5（陈旧注释 / mem_map dated 订正 / AGENTS 须知 / handoff 勘误 / example-only 锚点）

## 验收标准
- [ ] ADR-088 V1–V9 逐条映射到 change AC（A1–A11）并全部通过（verifier 差分 + 产物面）
- [ ] legacy `examples/riscv-full-soc/` 对 manifest 基线三面 diff 为空（U6 所在文件 + mem_map 数值行）
- [ ] `static_assert(N==Eng::kS)` 反例编译必红（V8 投毒自证 · compile_fail harness）
