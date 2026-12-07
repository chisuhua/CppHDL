---
kind: backlog-registry
subject: axi-interconnect-residuals
contract: docs/adr/ADR-087-stream-bus-composition.md §6
---

# 互连层残留 backlog 登记（ADR-087 §6 的落地载体）

> **性质**：本文件是 ADR-087 §6 表中**需另立 change**的残留条目的**可执行 backlog 登记**
> （oracle H4 的 (a) backlog 分支）⇒ 每条给 component / requirement / 当前行为 / 为何本 change 不修 /
> 建议修法 / trigger / owner ⇒ **MUST NOT** 用「契约解释」含糊带过。
>
> ⚠️ 本表**不是**架构台账 §7 的残留唯一真相（那是 `.rddf/checks/arch-residual-registry.md`）；
> 本表只承接 ADR-087 §6 里尚未由本 change 修、且已有明确另立 change 路径的两条。

## 残留⑪ — `AxiLiteCrossbar` 仲裁指针在 `aw_fire`/`ar_fire` 推进

| 字段 | 内容 |
|---|---|
| **component** | `AxiLiteCrossbar`（`include/axi4/axi_lite_crossbar.h`，`aw_last_grant` / `ar_last_grant` 在 `aw_fire` / `ar_fire` 推进，约 `:800-830`） |
| **requirement** | 主 spec `openspec/specs/axi-interconnect-routing/spec.md` **`:136` 第 4 点**（读侧）**与** 收紧后的 **`:350-362` 第 2 bullet**（"只在该方向事务完成后推进"） |
| **当前行为** | 指针在 `aw_fire` / `ar_fire`（命令握手）推进，而非事务完成拍（读 = 末拍 `rvalid && rready && rlast`） |
| **为何本 change 不修** | D5 的 golden baseline —— D8 只改条款表述、不改既有实现；crossbar 的合规状态**不变，仍违规** |
| **建议修法** | 把 `s.aw_last_grant` / `s.ar_last_grant` 的推进改到完成握手（`r_fire` / `b_fire` 且 `rd_active` / `wr_active`）；补双后端用例（多拍读的下一授权顺序 = 紧随当前 master，观测"完成后的下一笔授权"，避开模数盲区） |
| **trigger** | 新引擎 Lite 回填（P4）之前，或下一次触及 `AxiLiteCrossbar` 时 |
| **owner** | 该 change 的 builder |

> ⚠️ **D8 不豁免本偏差**：第 4 条 MODIFIED 只修条款的多拍表述，不改 Lite 实现 ⇒ 闭环条件 = 本登记或 follow-up change。

## 残留⑯ — 主 spec `:148` 写侧半句的归属措辞（`grant` 指向 slave）范畴错误

| 字段 | 内容 |
|---|---|
| **component** | 主 spec `openspec/specs/axi-interconnect-routing/spec.md:148` 写侧半句「写侧 = **当前 grant 指向的**那个 slave 的 `bvalid && bready`」（仲裁器选的是 master，不是 slave） |
| **requirement** | 主 spec `:148` 写侧半句 |
| **当前行为** | 3 组件均按各自已实现的完成判据轮转：`AxiInterconnect4x4` = 任一在途 master 的 `b_hs_m0 \| … \| b_hs_m3`；`AxiLiteMatrix2x2` / `AxiLiteCrossbar` = `b_fire` |
| **为何本 change 不修** | 把写侧改为「当前获授权 master 的完成握手」是**契约收紧** —— 4×4 的 `wr_done` 是「**任一在途** master 的 B 握手」，在异 slave 并发（残留⑭）下与「当前获授权 master」**不等价** ⇒ 改写侧须补足 3 组件 + 新引擎在异 slave 并发下的合规分析 ⇒ 超出 D8 范围 |
| **建议修法** | 补足 3 组件 + 新引擎在异 slave 并发下的合规分析后再「master 化」写侧归属措辞；写作时 MUST 同时处置「与残留⑭ 的交互」 |
| **trigger** | 残留⑭ 的异 slave 并发能力落地时，或下一次触及写侧仲裁时 |
| **owner** | 该 change 的 builder |

> ⚠️ 与残留⑭ 强耦合：⑭ 是 `AxiInterconnect4x4` 的全局 grant-hold 过阻塞（`axi_interconnect_4x4.h:333-337`
> 的 `any_act`）；改写侧归属前 MUST 先让异 slave 并发成为受支持能力，否则「当前获授权 master」在并发下无定义。
