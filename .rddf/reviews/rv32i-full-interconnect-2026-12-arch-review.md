# 架构面审稿：`rv32i-full-interconnect-2026-12`（C-B5a · 归档前增量）

- **审查者**：`critic` subagent（第 **1** 轮 / 上限 2）· sessionID `ses_dc8720c50ffemHni19q3HAQwSr`
- **日期**：2026-12-03 · **对象**：a1 `bc98c44f` + a2 `b1f4d423` + a3 `d608bd4c`（29 文件 +1906/−354）
- **review_profile**：`build, plan, archive`（`examples/**`+`scripts/**` ⇒ build ·
  `openspec/changes/**`+`.rddf/checks/**`+根 `AGENTS.md` ⇒ plan/archive · 本批未写 ADR ⇒ 不取 arch）
- **结论原文**：`REJECT` · `mergeable: no` · `scope_exceeded: false`

## 1. BLOCKER（1 条 · 已闭合）

`specs/rv32i-full-memory-bus/spec.md:20` — Scenario 写「I 侧 MUST 出现 `awid`/`arid`/**`wid`**/`bid`」，
但 **`i_wid` 在实现中不存在**：核 `__io` 零命中（只有 `i_awid`/`i_arid`/`i_rid`/`i_bid`，各 `ch_uint<4>`）·
117 契约表无 `top_core_i_wid` · `rv32i_full_soc_top.h:417` 注释「核的 I 侧**没有 `w_id`**」⇒ `m1_wid` tie 0 ·
`design.md` F5 自陈 mux s 面「无 `w_id`」。**且与同一份 delta 的 Requirement 正文互斥**
（I 侧 29 = AR7+R6+AW7+**W5**+B4；含 `wid` 则是 30）⇒ ⇒ 归档 `openspec archive` 会**逐字并入主 spec**
⇒ 冻进一条「实现不满足 + 同 spec 自相矛盾」的假 MUST ⇒ 判 **plan 档第 4 类 / archive 档第 2 条**。
同根因第二处 = `design.md:208`（I 侧写行列了 **17** 个名字却标 **16**，多出的正是 `i_wid`）。

**闭合动作（一次修两处）**
1. spec：I 侧 ⇒ MUST 出现 `awid`/`arid`/`rid`/`bid`（各 4 位）+ 显式 **MUST NOT `wid`** + 注明
   「核 I 侧 = 共口 mux 的 s 面，不带 W 数据 ID ⇒ 互连侧 `m1_wid` MUST tie 0」；
   D 侧的 MUST-NOT 行（含 `wid`）本身正确 ⇒ 保留。
2. design：删 `i_wid` ⇒ 该行回到 16 个名字 = 7+5+4 ✔；表下补一句无 `i_wid` 的原因。

**闭合复核（工具证据）**：`verify_openspec_delta` **4/4 绿** ·
`grep -nE "\bi_(arid|rid|awid|bid|wid)\b" examples/riscv-full/src/rv32i_full_core_top.h` ⇒ **4 命中**
（`wid` 仅作为 `i_awid` 的子串出现）· 端口计数不变（117 = 框架 2 + 自有 115）· 表列数复原（3 列）·
`verify_docs_links` PASS。

## 2. SHOULD_FIX（2 条 · 记录后放行）

1. `proposal.md:56-57` 把「D11 的 dated addendum」写成本批交付项 ⇒ **已改写**为「待 architect ·
   本 change 不改 ADR · 登记于 `tasks.md §5` A1」。
2. 两条债务的**跨 change 耐久性**：① 「互连路由在 Verilog 侧是否等价」目前无判据 ② ADR-078 D11
   待补 addendum —— 两者现在只活在 change 自身文档（归档即冻结），而
   `.rddf/checks/decision-request-c-b5-s4c3-scope-2026-12.md:120` 只点名了 ADR-077 D1
   ⇒ ⇒ **T4.5 回填母 improvement 时 MUST 把这两条显式写进残余**（先例 = 该文件 `:181`）
   ⇒ 已并入 `tasks.md §4` 的 T4.5 验收项。

## 3. NIT（1 条 · 已修）

`tasks.md:243` A3 行「**a5 前** MUST 合并」是悬空批次号（本 change 只有 a1–a4）⇒ 改为「随 T4.5 归档合并」。

## 4. 三条 focus 的判定（审查者原文摘要）

1. **契约面外移不构成隐式耦合**：内存总线契约正随本 change **上移到 capability spec**（归档后进
   `openspec/specs/` = 单一真相），正是防「SoC 私有装配」的机制；117 端口表住核的家是既有形态且
   三方机械闭环（V1/V2/V3 + C6）；窗口表属 SoC 装配（G-6 分工）· 逐段 `static_assert` 钉在库层地址表
   · 依赖方向只有 SoC → 核；**ADR-077 D1/D3 · ADR-084 D1=B/Q0 全部保持**。
2. **判据层次足以支撑归档**：探针与产品**共用同一份窗口表头**；编译期 `static_assert` 的判别力由
   M1（编译失败）自证；运行期 M1′/M2 实测转红；库层互连的路由/DECERR **已有双后端覆盖**
   （`tests/CMakeLists.txt:1065` `add_dual_backend_test(test_axi_interconnect_4x4)`）；产品面 `.sv` TB
   两形态 `checks=8` 端到端走过互连（取指通 ⇒ m1→s0 在 Verilog 侧成立）；残余失明面已三处登记。
3. **spec/ADR 矛盾窗口真实但可接受**：spec 是规则 1 钦定的单一真相 · 「builder 不单方面改 ADR」是
   已签批角色边界 · D11 的**决策面**（目标 = I-TCM）不变仅拓扑限定词过期 · ADR 侧 dated 注记机制成熟
   （2026-11-30 已被 ADR-084 用过一次）⇒ 由 SHOULD_FIX 第 2 条管其耐久性。

> 审查者自述边界：除上述 1 条 BLOCKER 外核查了端口面 / 互连接线 / 装载选通 / 四个 delta 与 AC 的对应，
> **未发现其它架构级 BLOCKER —— 但这不代表没有**；执行层（真跑、护栏假绿、锚点计数）按分工归 build/verifier。
