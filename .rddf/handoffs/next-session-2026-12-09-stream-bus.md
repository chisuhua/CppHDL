# 新一轮会话提示词 —— stream 产品线（并行轨）硬件模块 + stream 接口版 IP/SoC 设计

> ⚠️ **勘误（2026-12-10 · ADR-088 双审后）**：本文件 §2「未映射取指 ⇒ 译成未知 opcode **冻结**」
> 的表述**过时** —— 权威 = **ADR-071 v1.3（Accepted）**：`illegal_reason ∈ {2,3}` ⇒ **陷入**
> （写 `mepc`/`mcause=2` + PC→`mtvec`）⇒ 终态 = handler 执行或 **trap loop**（非挂死、非冻结）。
> 同文件「IP 级 = 核复合体 · 34 端口」的 mini 口径亦已被 S4a G-9 取代（51 自有 / 产物 53）。
> 决策与设计权威：`docs/adr/ADR-088-stream-bus-product-line.md`（Accepted）+
> `docs/architecture/stream-bus-product-line-design.md`（rev b/c）。

> 粘贴给新会话的开场任务。**先读本文件 + `docs/adr/ADR-088-stream-bus-product-line.md`（Draft）+ `include/axi4/AGENTS.md` 的「stream 产品线开发须知」段 + 归档的 change A/mapped-fixes/compliance。**

## 0. 已定型（勿重新推翻）

- ADR-087 通用 stream 互连引擎 `EngineMS` 已 spec 合规并归档（change A + mapped-fixes + compliance）。
- 就地替换 legacy full SoC 被 **ADR-086 D1（Accepted）** 挡住（s2 预留 tie0 · U6 逐字不变）⇒ **走并行轨**：legacy full SoC **冻结为 golden reference**，新建独立 **stream-bus 产品线**（新 SoC + 独立地址语义）。
- 路线已由 **ADR-088（Draft）** 立项，**尚未过 oracle→critic**。

## 1. 本会话目标（按顺序）

1. **architect**：`oracle → critic` 审 ADR-088（oracle 先行），逐条处置，BLOCKER 全闭后 Status 由 Draft 转 Proposed/Accepted；审稿报告落 `.rddf/reviews/ADR-088-*.md`；关联 change 用 `backlog:` 占位。
2. **architect**：出 stream 产品线设计 —— 逐 IP 的 stream 接口适配器契约（TCM / D-cache / I-cache / core D-L1 22端口 / I-L1 / 外设 → `FullMasterPorts`/`FullSlavePorts` 30 字段）+ stream SoC 地址表（派生自 `rv32i_mem_map.h`，`0xF000_0000` 未映射/ERR→DECERR）+ 装配（薄 wrapper，非内联）。
3. **planner**：metis + 立项 change `stream-interface-hw-and-soc-2026-12`。
4. **builder**：实现 `FullAdapter`（照 `LiteAdapter` 模式：input build 前 `fs.x=lp.x.impl()` / output build 后 `lp.x<<=fs.x.impl()`）+ stream 接口版 TCM/cache/core 适配 + `StreamRiscvMini` / `StreamFullSoc` IP/SoC。
5. **verifier**：差分（vs legacy 930 断言 DRAM/TCM 逐值 + 手推）+ 未映射 DECERR + 产物面。

## 2. 硬事实与陷阱（metis/critic 核验过 · 勿再踩）

- **legacy 冻结**：`examples/riscv-full-soc/`（`AxiInterconnect4x4`）**只 bugfix、不改地址语义/互连/U6**；它是差分 oracle。
- **ADR-086 只管 legacy**：stream SoC 的 `0xF000_0000` = **DECERR**（非挂死），与 legacy **故意不同** ⇒ 差分时该段**排除**、单独断言 DECERR。
- **EngineMS 契约**：消费 `FullMasterSignals/FullSlaveSignals`（30 字段）；`FullWindowDesc<Map>` 是「**下标 == 从口**」（无 target），`decode` 未命中返回 N ⇒ 引擎 `mapped=(tgt!=S)` ⇒ **MUST `static_assert(N==S)`**（否则未命中哨兵错位 ⇒ 主存被判未映射 ⇒ 全挂）。
- **FullAdapter 缺失**：只有 `LiteAdapter`；Full 侧要写对称 adapter。signals 的 `=` 是**节点 rebind**（非端口驱动）⇒ input 侧 build 前、output 侧 build 后。
- **core D-L1（22 端口）**：**无 B** ⇒ `bready` tie **1**（引擎写侧 `act` 只在 `b_fire=act&bvalid&bready` 清 ⇒ bready=0 永久锁死）；**无 id** ⇒ `awid/wid=0`；但 **`ar_len=3`（4 beat）/`aw_len=0`/size/burst 是 D-L1 驱动的输出 ⇒ 转接不是 tie**（误 tie `ar_len=0` ⇒ 行填充退化 ⇒ 挂死）。I-L1：4 位 ID、无 w 数据 ID ⇒ `wid=0`。
- **装配 = 薄 wrapper**（ADR-087 D3.1 · 端口结构体在 `__io` 内，护栏可见）；**禁内联**（脱离 `__io` ⇒ 4 个文本护栏失明）。
- **rst_n**：低有效；SoC 侧 `rst_n <<= !ext_rst`（单次取反，wrapper 内勿再取反）；交付 wrapper 的 `rst_n` **进 `.rddf/checks/input-port-required-registry.md`** + R3 判别性用例（`COMPONENTS_W_RST_N` 是**派生**的、不能手加）。
- **并发度变化**：legacy 4×4 全局 grant-hold（`any_act`）串行化 I/D 跨 slave；EngineMS per-slave ⇒ 切 stream 后 **I 取指与 D 访问可并发** ⇒ 停顿拍数会变（差分用「最终状态逐值 + 观测面」，非逐拍；延迟预算 `kCycles` 需实测登记）。
- **DECERR 不到 ISA**：core 的 `r_resp` 无消费者 ⇒ DECERR 在 ISA 层**不可见**（静默脏数据，不 trap）= 已知边界。
- **未映射读/取指**：流式 DECERR 填垃圾 ⇒ 取指会译成未知 opcode 冻结（与 legacy「挂死」的差异 = 挂死→冻结）。

## 3. 门禁与纪律

- **ADR-088 必须先过 oracle→critic** 再据此设计（architect 契约：新 ADR 双审、BLOCKER 全闭才转 Status）。
- 立项走 **planner（过 metis）**；实施走 **builder**；验收走 **verifier**（差分逐值 + 未映射 DECERR + 产物面）。
- 每条判别性用例 MUST 有**变异自证**（投毒必红、还原复绿）+ **手推期望**（禁抄仿真）。
- commit 按路径显式 `git add`；`git push` 等用户确认。
- 复用已归档基础设施：`EngineMS`（含 ERR/复位/live-lock）、`FullWindowDesc`、`LiteAdapter`（FullAdapter 照此写）、`tests/fixtures/full_ic_skeleton/` 的 b1..b4/err_*/b2_reset 判别范式。

## 4. 参考锚点（事实源）

- 引擎：`include/axi4/stream_interconnect_s6.h`（EngineMS）· `stream_interconnect.h`（FullWindowDesc/FullMasterPorts）· `stream_interconnect_lite.h`（LiteAdapter/FullSignals）
- legacy SoC：`examples/riscv-full-soc/src/rv32i_full_soc_top.h`（xbar 接线）· `full_soc_interconnect_map.h`（4 窗口）
- core：`include/cpu/.../d_cache_sync.h`（D-L1 端口/len）· `i_cache_sync.h`
- 归档：`openspec/changes/archive/2026-12-09-stream-bus-composition-2026-12/` · `...-mapped-fixes-2026-12/` · `...-compliance-2026-12/`
- 决策：`docs/adr/ADR-086`（legacy 地址语义）· `ADR-087`（引擎）· **`ADR-088`（本线 · Draft）**
