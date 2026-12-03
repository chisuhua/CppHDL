# 端口命名债的登记（根因 / 失效条件 / 退出条件）

> **载体作用**：`scripts/verify_port_naming.sh` 的豁免表
> （`.rddf/checks/port-naming-exempt.tsv` · **机器生成** · 每行只有
> 「既有债·基线豁免」这一句理由）**装不下根因与失效条件** ⇒ ⇒ 本文件是那份
> 人读的补充登记（2026-12-03 · change `guard-ci-red-debt-2026-12` 的 **g3** 批 ·
> **用户裁决 = 登记**）。
>
> ⚠️ **本文件不改变任何判定**：判定只看 tsv + `EXPECTED_EXEMPT_PORTS`。
> 这里只回答三个问题：**为什么有这 78 条 / 什么情况下它们会自动失效 / 谁来还**。

## 1. 判据（护栏认什么）

`verify_port_naming.sh` 扫 **product 侧**（`include/**` + `examples/**`）的 `__io(...)`
块 ⇒ ⇒ **未具名**（`ch_in<T> ident;`，无 `{"name"}` 串）与**名字串 ≠ 标识符**都算不合规
⇒ ⇒ 不合规的 MUST 逐条登记在 tsv 里（身份 = `<文件>\t<__io 块序号>\t<声明文本>`）。

⇒ ⇒ 本文件的 78 条**全部是「未具名」**（不是改错名）⇒ ⇒ 「还债」= 给这些端口补
`{"<ident>"}` 串（**不是**改名）。

## 2. 78 条的分布与根因（2026-12-03 实测）

| 文件 | 条数 | 根因（引入批） | 备注 |
|---|---:|---|---|
| `include/cpu/pipeline/rv32i_full_pipeline.h` | **34** | full 线取指总装（`rv32i-full-fetch-bus-2026-11` 的 b1 批起 · 后续批次继续加端口） | 该头是 full 线的**流水线层**（层次化产物里的一个 module） |
| `include/axi4/peripherals/axi_dma_lite_regs.h` | **29** | **C-B4 C3**（`297cb875` · `AxiDmaLiteRegs`） | 该文件延续了 `axi_*` 族的旧风格（沿用 AXI 端口名，未加名字串） |
| `include/cpu/pipeline/stages/full_if_stage.h` | **13** | full 线取指变体（同 b1 批） | 与 `if_stage.h` 的共享侧同名端口风格一致 |
| `include/cpu/pipeline/stages/if_stage.h` | **2** | P6-3 / P6-4 追加的 `trap_target` / `trap_flush`（该文件**另有 11 条已登记**） | 本批只补这 2 条 ⇒ 该文件共 13 条豁免 |

合计 **78**（= 1354 → 1432 的差额）。⚠️ 早期记录写「全部来自 full 线流水线头」**不成立**：
其中 **29 条**来自 `axi_dma_lite_regs.h`（另一条产品线的文件）。

## 3. 失效条件（**自动**转红，不需要有人记得）

棘轮的身份是**逐端口声明文本** ⇒ ⇒ 下列任一发生，该行 **stale ⇒ 红**：

1. 端口**被删除**（声明文本从树里消失）；
2. 端口**被改名或改类型/位宽**（声明文本变了 ⇒ 旧条目对不上 ⇒ 反向判红）；
3. 端口**被具名**（`ident{"name"}`）⇒ ⇒ 它不再不合规 ⇒ ⇒ 旧条目成为「表有 · 树无」⇒ 红
   （**这正是还债的正常路径**：具名之后 MUST 删掉对应豁免行）。

⇒ ⇒ 因此「登记」**不是**把债藏起来：债务总量只能**减少**，新增未具名端口仍立刻红。

## 4. 退出条件与归属（谁来还）

| 文件 | 归属 | 还债动作 |
|---|---|---|
| `rv32i_full_pipeline.h` · `stages/full_if_stage.h` | **full 线**（C-B6 / C-B7 之后的产品线批次） | 给 34 + 13 个端口补名字串 ⇒ 删对应豁免行 ⇒ `EXPECTED_EXEMPT_PORTS` 同步 |
| `axi4/peripherals/axi_dma_lite_regs.h` | **C-B4 的后续批次**（DMA 线） | 同上（29 条） |
| `stages/if_stage.h`（2 条） | 共享件（P6 系列之后的批次） | 同上（2 条） |

⚠️ **本批不具名**（用户裁决 = 登记）⇒ ⇒ 原因：具名会改变这些**子模块**在层次化产物里的
端口名（顶层端口面不变，但产物差异需要整轮 RTL 面复核），而它们分属三条不同的变更线
⇒ ⇒ 放在各自的产品线批次里做，改动面与复核面才自洽。

⚠️ **正式立项**（若要把还债排进排期）⇒ ⇒ 交 **planner**（improvement 5 段草稿）；
本文件只做**技术债登记**，不产生排期承诺。

## 5. 复核命令

```bash
bash scripts/verify_port_naming.sh              # R1 双向一致 + R2 计数锚点（应全绿）
bash scripts/verify_port_naming.sh --self-test  # 投毒 ⇒ 必红 ⇒ 还原（棘轮仍有判别力）
```
