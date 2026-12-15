---
id: feat-stream-bus-product-line
kind: feature
status: completed
phase_refs: [phase-6]
主题: stream-bus 产品线并行轨（ADR-088 · FullAdapter · stream SoC · golden 差分）
---

## 概述
ADR-088（Accepted）stream-bus 产品线并行轨：legacy full SoC 冻结为 golden（manifest 化），
新建 stream-native 装配 = `EngineMS` + 逐 IP 适配器（新 `FullAdapter` + 复用 `LiteAdapter`）。
设计权威 = `docs/architecture/stream-bus-product-line-design.md`；判据 V1–V9 由关联
change `stream-interface-hw-and-soc-2026-12` 消费 ⇒ 该 change **2026-12-11 归档**
（`openspec/changes/archive/2026-12-11-stream-interface-hw-and-soc-2026-12/`）。

**口径（不静默）**：A9 记 **PARTIAL** —— 扁平形态闭合（53 根产物面 · 8/8 SV TB · 51 条核自有
端口与 C6 快照逐条相等），**层次化形态行为分叉**（⚠️ **2026-12-12 五刀实测 + 三轮 oracle 复审**定稿）：**整类连接缺失已证实**（`layered ch_out → 父侧 inline ch_in` 连续赋值：flat **18 条** / hier **0 条**）· **4 红成因已闭合**（三个机制候选逐一证伪：补齐全部 18 条后仍 `checks=8 fails=4` ⇒ 缺线影响**消费侧**、而 `ic.m0` 响应侧恒 0 是**生产侧**的值）⇒ ⇒ **判别先于修复**（下一步 = 首个分歧轨迹）⇒ **契约侧已覆盖 ⇒ 无需新 ADR**）⇒ 用户裁决 **2026-12-11 分期**，
另立独立 work item；b6.5 的 ②（DMA boot 程序级差分）与 ⑦（封装增量面三钩子）同批分期。

> **2026-12-15 更新（planner）**：分期项均已收口 —— A1 已实施（2026-12-13 · `82fc96d4` + `2e7bc5d9`，
> 两形态 `checks=8 fails=0`）；A2 / A3 已归档（2026-12-15，`stream-dma-boot-program-diff-2026-12` /
> `stream-wrapper-incremental-hooks-2026-12`）；track `stream-soc-integration-track-2026-12` 的
> P0–P4 全部关闭（P4 = 维持 ADR-088 D2 并行轨 · 2026-12-15 裁定）；A9 的 PARTIAL 随 A1 修复闭合。
> 残余仅「首次真实 stream IP 接入」未来义务。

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
- [x] ADR-088 V1–V9 逐条映射到 change AC（A1–A11）并全部通过（verifier 差分 + 产物面）
      —— 例外：**A9 记 PARTIAL**（层次化形态分期 · 见上方口径与 tasks.md ⑨）
- [x] legacy `examples/riscv-full-soc/` 对 manifest 基线三面 diff 为空（U6 所在文件 + mem_map 数值行）
- [x] `static_assert(N==Eng::kS)` 反例编译必红（V8 投毒自证 · compile_fail harness）
