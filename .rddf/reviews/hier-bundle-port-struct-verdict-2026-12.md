# 裁决记录 · 层次化形态下 mini 变体的行为分叉（机制已闭合 · M19）

> **角色**：architect · **日期**：2026-12-12 · **触发**：change `stream-interface-hw-and-soc-2026-12`
> 归档后遗留 **A1**（`hier-struct-port-member-direction-2026-12`）· 用户指令「切 architect 做裁决」。
> **本记录不修改任何已签批 ADR 的决策**；它给出**裁决结论 + 证据链 + 后续动作分派**。
> ⚠️ **第 1 版经 oracle 审查判 REJECT**（C3/C4 越过了证据）⇒ ⇒ 本版已**收窄**（见 §8 处置表）。

## 0. 裁决结论

| # | 结论 | 依据 |
|---|---|---|
| **C1** | **不存在** ADR-062 与 ADR-088 的**语义冲突** —— 二者说的不是同一件事（**术语混用**：ADR-062 §2.6 禁的 bundle = 成员**不是端口**；ADR-088 D4 的「端口结构体」= 成员**本身即** `ch_in`/`ch_out` 节点）⇒ ⇒ 但**叶子口径仍需 addendum 钉死**（ADR-087 D3 才是该形态的原始决策载体）| §2 证据 ① + §4-C |
| **C2** | 因此**不需要**「冲突裁决型 ADR-089」⇒ ⇒ 术语澄清走 **dated addendum**（ADR-062 / **ADR-087** / ADR-088 + 用户指南；spec 措辞须走 change + MODIFIED + archive）| C1 + §4-C |
| **C3** | ✅ **机制闭合**：层次化形态下「layered `ch_out` → 父侧 inline `ch_in`」**整类连接（19 条）全部缺失** ⇒ 父侧 inline 消费者拿不到 layered 输出 ⇒ D 侧 load 挂死（4 红）⇒ **M19 补齐后 `checks=8 fails=0`** · M18（少 WVALID 一条）= 4/8 ⇒ **成对变异自证** | §2.8 |
| **C4** | 归档 tasks ⑨ 与报告 §12.3 的**原机制归因**（回程腿被声明成 output + 无驱动 / 落点 `owner == mod_c`）**被证伪** ⇒ 已订正；⚠️ 其**症状**「D 侧读回断」成立但**成因不同**（= 整类连接缺失）⇒ **契约侧已覆盖**（ADR-060 §2.1 + ADR-066 §2.1/§2.5）⇒ **实现缺口** ⇒ **无需新 ADR** | §2.6 + §2.8 |
| **C5** | 术语澄清已落 **dated addendum**（ADR-062 §2.6 / ADR-087 D3 / ADR-088 D4 / 用户指南 D1）⇒ ⇒ **只措辞澄清**（不新增能力承诺）⇒ ⇒ 待 oracle 单审 + 用户批准 | §4-C |

## 1. 被裁决的问题

A1 草稿（planner）把遗留项定性为「ADR-062 §2.6 vs ADR-088 D4 的冲突」并列为 P1。
⇒ 本轮 architect **逐条实测复现**（不采信任何转述，含 A1 草稿与 metis 的推断）。

## 2. 实测证据链（2026-12-12 · 可复算）

**取证**：`build/examples/stream-riscv-mini/tb_stream_riscv_mini --emit-rtl --hierarchical`
⇒ `top.v` + `manifest.json`；`verilator --lint-only --top-module top`（**合法门口径**：
不加 `-Wall`、**不加** `-Wno-fatal`、查退出码 + `%Error`）；独立 SV TB
（`--binary --timing --x-assign unique`）。

| # | 事实 | 取证 |
|---|---|---|
| ① | **术语不是同一物**：`FullMasterPorts` / `FullSlavePorts` 的成员**本身就是** `ch_in`/`ch_out` 节点（`include/axi4/stream_interconnect.h:55-118`）；ADR-062 §2.6 禁的 bundle = **成员不是端口**的那种（`ch_stream<T>` / `CH_BUNDLE_FIELDS`）⇒ ⇒ **不冲突**（但叶子口径需 addendum）| 源码 + ADR-062 §2.6/§3 + ADR-087 D3 |
| ② | **契约已覆盖该形态**：ADR-060 §2.1 矩阵「**父 → 子** · 子侧端点是子端口 · 驱动节点在父模块」⇒ **复用该 `ch_in` 作为子 module 的 input 端口 · 父层驱动表达式成为实例端口连接**；「跨模块」判定用「**inline 折叠后**的 module 归属」⇒ ⇒ inline 输出驱动成层 input **本属合法形态** | ADR-060 §2.1 |
| ③ | **11 个 dtcm 回程腿的实例映射实测正确**（全部连到 inline `dslave` 的体内 wire，如 `.top_ic_dtcm_rdata(top_dslave_unnamed_output_10)`）⇒ ⇒ **推翻**旧的「声明成 output 且父层未连接」机制 ⚠️ 但**文本连接不证明值正确**，且**未覆盖**全部 60 个成员与 adapter 内部 | 产物 `top.v` 实例段 |
| ④ | **产物 lint 未报错（合法门口径）**：rc=**0** · `%Error` = **0** ⇒ ⇒ ⚠️ **只可说「该 warning 集未报错」** —— 源码自注默认 warning 集**不查 `UNDRIVEN`** ⇒ ⇒ **零驱动信号在默认 lint 下不可见**（第 1 版写「无结构缺陷」**过强**，已收窄）| `verilator --lint-only --top-module top` |
| ⑤ | **只观测到一次写回**：SV TB 层次化形态 = `checks=8 fails=4`；诊断显示写回**仅 1 次**（`rd=2 data=80010000` = word 0 的 `lui x2, 0x80010` ⇒ **值正确**）⇒ ⇒ **未观测到** word 1 的写回；拍数 400 → 1600 **无变化** ⇒ 非拍数预算问题 | SV TB 运行 + 临时诊断打印（**已还原**）|

### 2.1 最强反例（oracle 提出 · **决定下一步诊断方向**）

> 若层次化发射仅使 `dbg_wb_write_en` 在首次脉冲后失效，而流水线**继续退休** ⇒
> 现有结果会**精确表现为** `checks=8 fails=4`：V1–V4 因**日志缺项**失败、V5（`wb_cnt>0`）与
> V8（`fetch_pc[0]`）**仍通过** ⇒ ⇒ 此时「取指断」与「D 侧已证明正常」**同时错误**，
> 而**全部现有证据仍成立**。

⇒ ⇒ 因此证据⑤**不足以**支持任何机制断言 ⇒ ⇒ 下一刀必须是**区分观测面与真实退休**：

| 观测 | 判读 |
|---|---|
| `obs_perf_instructions`（真实 `commit_count`，已接在 SV TB 的 `sink32[144 +: 48]`）**> 1** 而 `wb_cnt == 1` | ⇒ **观测面 / 写回事件路径**问题 ⇒ 「核只退休一次」被证伪 |
| `obs_perf_instructions == 1` | ⇒ 核确实未继续退休 ⇒ 再按 `dbg_id_pc` / `dbg_id_instr` / `dbg_id_valid` / `dbg_illegal_reason` 分流（PC 前进但指令错 ⇒ I-TCM→IF/ID；PC 到 `mtvec` ⇒ 陷阱；PC 不动且 `illegal_reason=0` ⇒ 复位/冻结/时钟）|
| 另跑**无 load/store 的小程序** | ⇒ 仍失败 ⇒ **D 数据面被排除**；消失 ⇒ **不得**再宣称「与 D 侧无关」|

### 2.2 第一刀实测（2026-12-12 · builder · oracle §2.1 的第一把刀）⇒ **oracle 最强反例被证伪**

**诊断面**（SV TB 已连的顶层端口 ⇒ 零改动成本）：前 40 拍逐拍打印
`dbg_id_valid` / `dbg_id_pc` / `dbg_id_instr` / `dbg_illegal_reason` / `dbg_wb_write_en` /
`dbg_wb_rd_addr` / `dbg_wb_write_data`（**临时打印已按原样还原**，`git status` 干净）。

| 拍 | 观测 | 判读 |
|---|---|---|
| c=2..5 | PC `80000000 → 80000004 → 80000008 → 8000000c`，指令**逐条正确**（`lui x2` / `lui x3` / `addi x3` / `sw x3`）| ⇒ **取指正常** |
| c=6 | PC `80000010`（`addi x9`）+ **写回脉冲 1 次**（`wbrd=2`、`wbdat=80010000` = `lui x2` 结果）| ⇒ **观测面正常**（不是「只脉冲一次后失效」）|
| c=7..39 | PC **恒停在 `80000014`**（word 5 = `lw x4, 0(x2)`），`idv=1`、`ill=0`、`wbe=0` | ⇒ **核卡在 D 侧 load 上等读回数据** |

⇒ ⇒ **三条同时成立**：
1. **oracle 的最强反例（观测面只脉冲一次 ⇒ 流水线仍退休）被证伪** —— 观测面逐拍正常 ⇒
   ⇒ 「核只退休一次」不成立 ⇒ ⇒ 机制**确实在核侧**。
2. ⚠️ **本记录第 1 版的 C3（「取指路径断」）亦被本刀证伪** —— 取指逐拍正确 ⇒ ⇒
   ⇒ **C3 改为：断点 = D 侧 `lw` 等待读回数据；机制仍未定位**。
3. **归档 tasks ⑨ 的「D 侧读回断」症状成立**（断点确是 D 侧 load）⇒ ⇒ **但其机制
   （回程腿被声明成 output + 无驱动）仍不成立** ⇒ ⇒ 「症状成立 · 机制不成立」——两者须分开记。

⇒ ⇒ **下一刀（§4-A 的第 2 刀）**：沿数据路径逐段取值 —— `dcache` 侧 `arvalid`/`araddr`/`arready`
⇒ `ic.m0` 侧 `arvalid`/`arready`/`rvalid`/`rdata` ⇒ `dslave` 侧 `arready`/`rvalid`/`rdata`
⇒ 判别：**AR 未发出**（dcache/引擎侧）/ **AR 发出但无 R**（引擎路由或从口侧）/
**R 回了但值不对**（写回链）—— ⚠️ oracle 提醒：**文本连接正确不证明值正确**（证据 ③ 只到文本层）。

### 2.3 第二刀实测（2026-12-12 · builder）—— AR **从未被接受**

**观测面**：因顶层体内只有 `ic` 的**响应侧** 7 根信号（`top_ic_m0_{arready,awready,rdata,rlast,rresp,rvalid,wready}`），
请求侧（`m0_arvalid` / `m0_araddr`）**未被顶层消费 ⇒ 不在顶层** ⇒ 无法直接观测
⇒ ⇒ 采取**产物侧临时观测**：在生成的 `top.v` 的 `module top` 端口列表临时追加 3 根诊断 output
（`diag_arready` / `diag_rvalid` / `diag_rdata`）+ `assign` 接体内信号，TB 临时连这 3 根逐拍打印
（**TB 与产物均已按原样还原**，`git status` 干净；产物可由 §6 命令重新生成）。

| 拍 | `ic.m0` 响应侧 | 判读 |
|---|---|---|
| c=0..79 | `arready = 0` / `rvalid = 0` / `rdata = 0`（**恒定**） | ⇒ **`ic` 发出的 AR 从未被接受** ⇒ ⇒ 断点在 **AR 的上游** |

⇒ ⇒ **判别表推进一格**：排除「AR 发出但无 R」与「R 回了但值不对」两格 ⇒
⇒ 落在「**AR 未发出 / AR 未被接受**」格 ⇒ ⇒ 断点在 **dcache 侧**（未回 arready）或
**ic ↔ dcache 之间的连接/适配层**。

⇒ ⇒ **第 3 刀的方向（已知约束）**：需区分「AR 未发出」与「AR 发出但 dcache 不接受」⇒
⇒ 必须观测 **dcache 侧**的 AR 发出信号（`top_dcache__*` 体内信号，inline ⇒ 不在顶层）
⇒ ⇒ **需要两层改动**：① 在 `StreamMiniIc` module 内加诊断 output（观测其 `m0_arvalid` /
`m0_araddr` / `m0_arready`）② 顶层再引出该诊断 output ⇒ ⇒ 顶层端口表**临时**变化 ⇒
⇒ 诊断期间**不得**登记 `kind=hier` 行（否则期望源端口表校验会被临时端口污染）。

### 2.4 第三刀′（2026-12-12 · builder）—— ~~**机制已定位**：`ic` 的 `m0` 腿端口方向**整体反转**~~ ⚠️ **本节的机制结论已被 §2.6 证伪（保留原文作历史）**

**阳性对照（oracle 硬前置）**：同设计**扁平**产物 = `checks=8 fails=0`（正常）· **层次化**产物 =
`checks=8 fails=4`（失败签名与前两刀一致 ⇒ 本轮为**静态分析 + 产物比对**，未插探针 ⇒ 无观测者效应）。

**产物证据（`top.v` 逐行）**：

| 位置 | 事实 | 判读 |
|---|---|---|
| `module StreamMiniIc` 端口表 | `input  top_ic_m0_arvalid` | ⚠️ `arvalid` 在 `FullMasterPorts` 里是 **`ch_out`**（由 `ic` 内部引擎驱动）⇒ **应为 output** ⇒ **方向反转** |
| 同上 | `output top_ic_m0_arready` | ⚠️ `arready` 是 **`ch_in`**（来自 dcache）⇒ **应为 input** ⇒ **方向反转** |
| `ic` module 体内（:2959/:2969/:3057） | `top_ic_m0_arvalid` 被 ic **内部逻辑消费**（`mux_select` / `and_and`）| ⇒ 它在 ic 内部**是引擎产生的 AR** ⇒ 与「ic 的 input」**自相矛盾** ⇒ 反转坐实 |
| 顶层实例映射（:7074） | `.top_ic_m0_arvalid(top_dcache_unnamed_output_13)` | ⇒ 顶层把 **dcache 的 `arready`** 接到了 **ic 的 `arvalid`** ⇒ ⇒ 语义错位 ⇒ **AR 永不被接受** |
| 对照：`s0`/dtcm 腿 | `top_ic_dtcm_arready` = **input** · `top_ic_dtcm_araddr` = **output** | ⇒ **方向正确** ⇒ ⇒ **仅 `m0`（master 腿）单侧反转** |

⇒ ⇒ **因果链闭合**：方向反转 ⇒ 顶层把 `arready` 与 `arvalid` 对调 ⇒ 引擎等不到 `arready`
⇒ ⇒ AR 不被接受 ⇒ D 侧 `lw` 永挂（与第一刀的「PC 停在 word 5」+ 第二刀的「`arready` 恒 0」一致）。

⇒ ⇒ **落点（下一步）**：层次化**发射层**的「父侧落点网改接 + 跨模块驱动 `assign` 抑制」的方向判定
（`src/hierarchy_verilog.cpp`）⇒
⇒ **契约侧**：ADR-060 §2.1 矩阵「子侧端点是子端口 ⇒ 复用该 `ch_in` 作为 input 端口」**已覆盖**
⇒ ⇒ ⇒ 这是**实现缺口**，不是契约缺口 ⇒ ⇒ **无需新 ADR**（与 C1/C2 一致）。

### 2.5 第四刀（2026-12-12 · builder）—— ~~**根因候选锁定**：`m0` 腿两条 adapter 路径的方向与该腿端口语义相反~~ ⚠️ **本节根因读法建立在对 `FullMasterPorts` 方向的误读上 ⇒ 已被 §2.6 证伪（保留原文作历史）**

**只读定位**（`include/axi4/stream_interconnect_full.h`）：

| 腿 | adapter 路径 | 写法 | 是否产生边 | 产物方向 | 应然 |
|---|---|---|---|---|---|
| `s0`（slave）| `slave_out`（:124）| `lp.araddr <<= fs.araddr`（请求侧 `ch_out`）| ✅ 产生 ⇒ 内部驱动 | **output** | output ✓ |
| `s0` | `slave_in`（:106）| `fs.awready = lp.awready`（响应侧 `ch_in`）| ❌ `=` 本地重绑定 ⇒ **不产生边** ⇒ 无 driver | **input** | input ✓ |
| **`m0`（master）** | `master_out`（:90）| `lp.awready <<= fs.awready`（**响应侧 `ch_in`**）| ✅ 产生 ⇒ 内部驱动 | **output** | **input** ✗ |
| **`m0`** | `master_in`（:49）| `fs.araddr = lp.araddr`（**请求侧 `ch_out`**）| ❌ `=` ⇒ **无 driver** | **input** | **output** ✗ |

⇒ ⇒ **`m0` 腿的两条路径与 `FullMasterPorts` 的端口方向语义相反 ⇒ 整条腿在层次化产物中翻转**；
` s0` 腿两条路径恰好与 `FullSlavePorts` 一致 ⇒ ⇒ **s0 对 / m0 反** —— 与产物实测**完全吻合**。

⇒ ⇒ **根因假设（待一个区分实验确认）**：层次化方向的判定**依据「该端口是否被内部驱动」**，
而非**端口声明的身份**（`ch_in` / `ch_out`）⇒ ⇒ 与 **ADR-062 决策①「端口身份不随 `driver()` 改变」**
的字面要求**不一致** ⇒ ⇒ 落点 = **层次化发射层的父侧落点网改接 + 跨模块驱动 `assign` 抑制**（契约已覆盖 ⇒ 实现未兑现），
**不是** adapter 本身（改 adapter 会动**公开头**且波及扁平形态 ⇒ 不作首选）。

⇒ ⇒ **区分实验（oracle 要求的「单一缺陷 vs 两缺陷叠加」）**：临时让 `m0` 腿的**响应端口**不再由
内部驱动 ⇒ 若产物方向随之从 output 翻回 input ⇒ ⇒ **证实「方向按 driver 判」** ⇒ ⇒ 修法 =
按**端口声明身份**判方向；⇒ 若方向不变 ⇒ ⇒ 另有一因 ⇒ ⇒ 记 `INCONCLUSIVE`。

### 2.6 第五刀（2026-12-12 · builder）—— **三角核对**：撤回「方向反转」，改判「父侧 inline 输入零驱动」

**只读核对**（不采信任何一方，双方都验）：

| # | 事实 | 取证 |
|---|---|---|
| ① | `FullMasterPorts`：`arvalid` = **`ch_in`** · `arready` = **`ch_out`** | `include/axi4/stream_interconnect.h:54-55` |
| ② | 源码接线自洽：`ic.io().m0.arvalid <<= dcache.io().ar_valid`（⇒ input）· `dcache.io().ar_ready <<= ic.io().m0.arready`（⇒ output）| `examples/stream-riscv-mini/src/stream_riscv_mini_top.h:313` / `:329` |
| ③ | **flat 有** `assign top_dcache_unnamed_input_8 = top_ic_m0_arready` 与 `assign top_dslave_unnamed_input_10 = top_ic_dtcm_arvalid`；**hier 两条皆无**（只剩声明与使用）| `/tmp/opencode/hier-mini-diag3/{flat,hier}/top.v` |

⇒ ⇒ **机制已闭合（2026-12-12 · M19 补线实验）**：**父侧 inline 输入整类连接缺失（19 条）** —— 方向**无缺陷**（`m0.arvalid`=input ← `dcache.ar_valid`（源码 :313）· `m0.arready`=output → `dcache.ar_ready`（:329）· 拓扑自洽）⇒ ⇒ **层次化产物缺两条驱动**：`assign top_dcache_unnamed_input_8 = top_ic_m0_arready` 与 `assign top_dslave_unnamed_input_10 = top_ic_dtcm_arvalid` 在 **flat 存在 · hier 不存在**（只剩声明与使用）⇒ ⇒ 落点 = 层次化发射层的「父侧落点网改接 + 跨模块驱动 `assign` 抑制」组合 ⇒ ⇒ ⚠️ **已闭合**（需同拍轨迹区分「父侧连接丢失」与「第二缺陷」）

⇒ ⇒ **撤回**：§2.4 与 §2.5 的机制结论（「方向整体反转」「adapter 路径方向相反」）**均不成立** ⇒ ⇒
**不得**据此翻转 `m0` 端口方向、**不得**改 `owner == mod_c`、**不得**改 `FullAdapter::master_in/master_out`
（现有证据不支持这三个落点）⇒ ⇒ 下一刀 = oracle 要求的**两个判别实验**（最小双向 fixture +
同拍**修法二选一比较**（`src/hierarchy_verilog.cpp` 最小 fixture））⇒ ⇒ 落库 §2.6。

### 2.7 M1 产物级补线实验（2026-12-12 · builder）—— **第三个机制候选被证伪**

**完整边集复算**（不只复核两条）：`layered ch_out → 父侧 inline ch_in` 的连续赋值
（形如 `assign top_dcache_unnamed_input_N = top_ic_m0_*;`）⇒ **flat = 19 条 · hier = 0 条**
⇒ ⇒ **整类连接**在层次化产物中**全部缺失**（不止两条）；每条在 hier 侧：落点网声明 0/1 ·
实例连接 **1**（子 output 已连落点网）· 驱动 assign **0**（父侧 inline input 零驱动）。

**产物级补线实验**（只改 `/tmp` 副本 · **不改端口方向 / 不改 adapter / 不改产品源码**）：
把 hier 的 `top.v` 复制到 `/tmp/opencode/hier-mini-m1/` ⇒ 补齐**全部 18 条**缺失 assign
（声明 0 条 ⇒ 所有 RHS net 已在）⇒ ⇒ 用**同一独立 SV TB** 复跑：

> **结果 = `RESULT: checks=8 fails=4` —— 与补线前完全相同**。

⇒ ⇒ **M19 补齐全部 19 条后 `checks=8 fails=0` ⇒「父侧 inline 输入整类连接缺失」被确认为 4 红的成因**（M18 唯独漏 WVALID 一条 = 4/8 ⇒ 成对变异自证）（它影响**消费侧**；
`ic.m0` 响应侧恒 0 是**生产侧**的值）⇒ ⇒ 机制**已闭合** ⇒ ⇒ 下一个动作 = **修法二选一比较**
（`dcache.ar_valid → ic.m0.arvalid → ic.m0.arready → dcache.ar_ready` 同拍逐项）⇒
⇒ **明确禁止**在此之前动代码。

⇒ ⇒ 但那 **18 条缺线本身是独立的真实缺陷**（父侧 inline 消费者拿不到 layered 输出）
⇒ ⇒ 值得**单独修复 + 单独回归**（它不解释本次 4 红，但同样让层次化形态不可用）⇒
⇒ 建议**独立立项**（或作为 A1 的独立子项，但判据与本次 4 红**分开**）。

### 2.8 M19（2026-12-12 · builder）—— **机制闭合**：父侧 inline 输入整类连接缺失（19 条）= 4 红的成因

**前一轮（M18）的实验前提不成立**：边集枚举**漏了无编号信号** `top_dslave_unnamed_input`
（= WVALID）⇒ ⇒ 真实缺线为 **19 条**（dcache 侧 6 + dslave 侧 13）⇒ ⇒ 「补 18 条后仍 4/8」
**没有**所宣称的因果判别力（补线集合不完整时，失败结果不可解读）⇒ ⇒ M18 结论**撤回**。

**完整边集复算**（过滤口径含 `unnamed_input` 与 `unnamed_input_N`）：
`flat = 19` · `M18 = 18` · **唯一缺** = `assign top_dslave_unnamed_input = top_ic_dtcm_wvalid;`（WVALID）。

**M19 产物级补线**（`/tmp/opencode/hier-mini-m19/` · 只改副本 · 不改端口方向 / adapter / 产品源码）：

| 变体 | 补线集合 | 结果 |
|---|---|---|
| 原产物 | — | `checks=8 fails=4` |
| **M18** | 18 条（**唯独漏 WVALID**）| `checks=8 fails=4` ⇒ **正是「删掉 WVALID 这一条」的负向对照** |
| **M19** | **全部 19 条** | **`checks=8 fails=0`** ⇒ ⇒ **转绿** |

⇒ ⇒ **机制闭合**：层次化形态下「layered `ch_out` → 父侧 inline `ch_in`」**整类连接（19 条）全部缺失**
⇒ ⇒ 父侧 inline 消费者**拿不到** layered 输出 ⇒ ⇒ D 侧 load 挂死（4 红）。

⇒ ⇒ **成对变异自证成立**（M18 vs M19 只差 WVALID 一条 ⇒ 红 ↔ 绿）⇒ ⇒ 判别力闭环。

⇒ ⇒ **因果链（与第一刀观测一致）**：WVALID 未驱动 ⇒ 从机 `w_active` 在 AW 握手后永不清
（`include/axi4/tcm_axi_slave.h:179-184`）⇒ ⇒ `ar_ready = !r_active & !w_active & !aw_valid`
（同文件 :130）⇒ ⇒ 后续 ARREADY 恒 0 ⇒ ⇒ **前一笔 store（word 3 · AW/W）未完成反噬了读路径**
⇒ ⇒ 解释了第一刀「`ic.m0` 的 AR 从未被接受」（不是 AR 路径缺陷 ⇒ 是前一笔写的 W 未到）。

⇒ ⇒ **落点 = 层次化发射层的「父侧落点网改接 + 跨模块驱动 `assign` 抑制」组合**
（`src/hierarchy_verilog.cpp` 候选 `:1302-1333` / `:1553-1582`）⇒ ⇒ 契约侧已覆盖 ⇒ **实现缺口**
⇒ ⇒ **无需新 ADR**；⇒ ⇒ **修法两条候选**（保留补偿 `assign` vs 直接 `.port(inline_input_net)`）**待最小 fixture 上比较**。

## 3. 对既有记录的订正（**只订正被证伪的部分**）

| 位置 | 处理 |
|---|---|
| 归档 `tasks.md` ⑨ | **不改**（归档产物逐字保留）⇒ 订正记于本记录 + 报告 §12.3-bis |
| 验收报告 §12.3 | 「方向声明错 + 无驱动 + D 侧读回断 + 落点 `owner == mod_c`」**四项被证伪** ⇒ §12.3-bis 订正（⚠️ §12.3-bis **自身**的第 4 行也须收窄，见 §8-4）|
| A1 草稿 | **只能**删「ADR 冲突」定性 ⇒ **不得**写入新机制 ⇒ §4-B（且以 §4-A 为硬前置）|

### 3.1 分派状态快照（2026-12-12）

| # | 动作 | 状态 |
|---|---|---|
⚠️ **2026-12-12 M19 已闭合机制**（§2.8：19 条整类缺失 · 补齐即 `checks=8 fails=0`）⇒ ⇒ 现行结论取代本行旧表述 | 机制定位（五刀：逐拍观测 → 响应侧观测 → 产物静态比对 + 扁平阳性对照 → **三角核对** → **产物级补线实验**）| ⚠️ **已闭合**：**整类连接缺失已证实**（18/0）· **4 红成因已闭合**（三候选已证伪）⇒ 下一步 = 首个分歧轨迹 |
| B | A1 草稿修订（planner）| ✅ **已全文重写**（三层分离 · 修法候选已明确 · 明确禁止清单）⇒ ⬜ 随首个分歧轨迹结论再更新 |
| C | 术语 addendum（4 处载体）| ✅ **已落**（dated · 只澄清）⇒ ⬜ 待 oracle 单审 + 用户批准 |
| D | spec 措辞（`rtl-hierarchical-output`）| ⬜ **归 A1 的实施 change 吸收**（若该 change 本就要 MODIFIED 同一 Requirement ⇒ 不另起 spec-only change）|
| E | 过期定位清理 | ✅ **全部四侧已清**（架构侧：设计文档 + 报告 + 裁决记录 + 台账 · planner 侧：`phase-6` / feature / 索引 / A1 草稿 · builder 侧：登记表 + TSV）|
| F | 台账未决登记（双载体）+ 口径拆分 + TSV 订正 | ✅ **完成**（id=28 · 状态保持 `未决`）|
| G | A2 / A3 | ⬜ 可并行（`stream-full` 线 · 纯测试侧）|
| — | **修复实施 + 回归 + `kind=hier` 登记 + id=28 转 `已收口`** | ✅ **已完成（2026-12-13 · builder）**：修法①落地（`src/hierarchy_verilog.cpp` 抑制段的**对称豁免**）· 永久 fixture 两侧（`tests/test_hierarchy_verilog.cpp` 结构级 + `tests/test_hierarchy_equivalence.cpp` 混合粒度逐拍）· 两类反向自证（源码级：删豁免 ⇒ 双 fixture 红 ⇒ 原样+全量重建复绿；产物级：M19 副本仅改 WVALID 的 RHS ⇒ 同一组 4/8 ⇒ 还原 8/0）· mini **扁平/层次化均 `checks=8 fails=0`** · 端口表 **53** · `kind=hier` 行 `stream-mini-rv32i-soc-hier` 登记 + `REGISTERED_HIER` 3 → 4 · 台账 id=28 **双载体**转 `已收口` |

## 4. 后续动作分派

| # | 动作 | 归属 | 载体 | 前置 |
|---|---|---|---|---|
| **A** | **修法二选一比较**（判别轮 · 只读）：同拍逐项 `dcache.ar_valid → ic.m0.arvalid → ic.m0.arready → dcache.ar_ready` + `ic.dtcm.*` + dslave + 引擎在途状态 ⇒ ⇒ **判读**：`ic.m0.arready=1` 而 `dcache.ar_ready=0` ⇒ 父侧连接丢失；`ic.m0.arready=0` 且内部就绪条件成立 ⇒ 另有引擎侧缺陷或观测口径问题 ⇒ ⇒ **机制结论 MUST 由该轨迹支撑** | **builder**（诊断）+ architect（复核归因）| 新 improvement（planner 立项）| — |
| **B** | **A1 草稿修订**（全文重写 · 三层分离）| ✅ **已完成**（planner）| `.rddf/improvements/hier-struct-port-member-direction-2026-12.md` | **A** |
| **C** | **术语 addendum（dated）**：钉「接口白名单按**递归叶子端口节点**判定；聚合容器本身不是 bundle proxy；凡叶子为 `ch_in`/`ch_out` 的聚合适用同一端口规则」⇒ 载体 = ADR-062 §2.6 + **ADR-087 D3** + ADR-088 D4 + 用户指南 `HIERARCHICAL-RTL-AUTHORING-GUIDE.md`（⚠️ **不要只改 ADR-062/088**）| **architect** | ADR addendum（oracle 单审 + 用户批准）| 独立于 A（不阻塞）|
| **D** | **spec 措辞**：`openspec/specs/rtl-hierarchical-output/spec.md` 的「接口端口类型」措辞 ⇒ **MUST 走 change + MODIFIED + archive**（禁直接编辑主 spec）| planner → builder | openspec change | C |
| **E** | **同步清理过期定位**：设计文档 `stream-bus-product-line-design.md`（D 侧方向归因）· `.rddf/improvement-suggestions.md` · `feat-stream-bus-product-line.md` · `phase-6.md` P17 · 报告 §12.3-bis | **architect**（设计文档 / roadmap / 报告）+ **planner**（索引）| 各原载体 | 与 C 同批 |
| **F** | **台账登记（未决残留）**：`.rddf/checks/arch-residual-registry.md` 增一行（`台账=docs/architecture/2026-11-02-hierarchical-rtl-output.md` · `section=7` · `id=28` · 状态=`未决`）+ **架构台账 §7** 增对应行（⚠️ 登记表与台账**双载体**）| **architect** | 登记表 + 台账 | — |
| **H** | **修复实施 → 回归 → `kind=hier` 登记 → id=28 收口**（缺它 ⇒ 只能宣称「诊断与文档清理完成」，**不能**宣称 A1 闭合）| **builder**（实施 + 回归）→ verifier | 实现 change + `openspec/specs/rtl-hierarchical-output` delta（若涉及）+ `kind=hier` 行 + `REGISTERED_HIER` 3 → 4 + id=28 转 `已收口` | **M19 已闭合机制**（§2.8）⇒ 修法二选一比较通过 |
| **G** | **A2 / A3**：载体在 `stream-full` 线 ⇒ **可并行**；⚠️ 但若修复触碰共享的 `src/hierarchy_analysis.cpp` / `src/hierarchy_verilog.cpp` ⇒ **仍有 full 线层次化回归耦合** ⇒ 保留「若 A1 改 mini 变体接口形态 ⇒ 复查载体」的条件 | **planner** | 既有草稿 | — |

## 5. 术语澄清句（建议逐字 · 待 C 步落库）

> **「端口结构体」** = 成员**本身即** `ch_in` / `ch_out` **节点**的聚合结构
> （本仓实例：`axi4::FullMasterPorts` / `FullSlavePorts` · ADR-087 D3 / ADR-088 D4 所指）。
> **「bundle」**（ADR-042 / ADR-062 §2.6 所指）= 成员**不是端口**的字段聚合
> （`ch_stream<T>` / `CH_BUNDLE_FIELDS`）⇒ ⇒ 成员跨层走 **ADR-060 §2.1 的隐式端口 + `CHWARN`**。
> ⇒ ⇒ **接口白名单 MUST 按递归叶子端口节点判定**：聚合容器本身**不是** bundle proxy；
> 凡**叶子为 `ch_in`/`ch_out`** 的聚合，均适用同一端口规则 ⇒ ⇒
> 「端口结构体作成层组件接口」**不违反** ADR-062（其叶子即端口 ⇒ 满足 ADR-062 决策①）。

## 6. 复算路径（可复现）

```bash
OUT=/tmp/opencode/hier-mini; mkdir -p "$OUT"
./build/examples/stream-riscv-mini/tb_stream_riscv_mini --emit-rtl --hierarchical --out "$OUT"
# 合法 lint 门（不加 -Wall · 不加 -Wno-fatal · 查 rc 与 %Error）⇒ 期望 rc=0 且 0 个 %Error
build/verilator-install/bin/verilator --lint-only --top-module top "$OUT/top.v"; echo "rc=$?"
# 实例映射（期望：ic 的 11 个 dtcm 回程腿均连到 top_dslave_* 体内 wire）
grep -A80 'StreamMiniIc ic (' "$OUT/top.v" | grep dtcm_
# SV TB（历史：期望 checks=8 fails=4 ⇒ 仅观测到一次写回 ⇒ 行为分叉；**机制已于 §2.8 闭合**）
build/verilator-install/bin/verilator --binary --timing -CFLAGS -fcoroutines \
  --x-assign unique --top-module tb_stream_riscv_mini -Mdir "$OUT/obj" \
  examples/stream-riscv-mini/tb_stream_riscv_mini.sv "$OUT/top.v" -o sim
"$OUT/obj/sim" | tail -3
```

## 7. 边界

- **未修改**任何已签批 ADR / spec / 产品代码 / 测试代码（诊断用临时打印**已还原**，`git status` 干净）· M1 补线实验只发生在 `/tmp` 副本。
- **机制仍未闭合**：整类连接缺失已证实（§2.6）· **4 红成因未定位**（§2.7 补线实验证伪第三候选）⇒ ⇒ §4-A 待办。
  ⚠️ **2026-12-13 订正**：本条已被 §2.8（M19 补线实验）取代 —— 机制**已闭合**且**修复已落地**（见 §3.1 末行与台账 id=28 `已收口`）。保留原文作**历史**（记录当时的认知边界）。
- **第 1 版被 oracle 判 REJECT** ⇒ ⇒ 本版已按其意见收窄（§8）⇒ ⇒ **复审未做**（预算）⇒
  ⇒ 「审查通过」**不可宣称**。

## 8. oracle 第 1 轮处置（判定 REJECT · 逐条应答）

| # | finding | 处置 |
|---|---|---|
| 1 | **C3 不成立为「已定位」**：`wb_cnt==1` 无法区分「核只退休一次」与「观测面只脉冲一次」；「程序在 word 1 之后卡住」越过证据 | **采**：C3 收窄为「仅观测到一次写回 · 机制未定位」；证据⑤ 改写为「未观测到 word 1 的写回」；新增 §2.1 最强反例 + 三把刀 |
| 2 | **C4 应缩窄**：「旧归因不成立」成立，但「D 侧读回断不成立 / 断点就是取指」不成立 | **采**：C4 改为「**机制归因**被证伪 · 新机制未定」；§3 表格同步收窄 |
| 3 | **证据④ 不承重**（用了 `-Wno-fatal`，违 ADR-060 lint 门禁令） | **采**：按**合法门口径**重跑（`--lint-only --top-module top` ⇒ rc=0 · 0 个 `%Error`）⇒ 该条在合法口径下仍成立 |
| 4 | **报告 §12.3-bis 自身也须收窄**（我第 1 版写了同样的过强「取指」结论） | **采**：§12.3-bis 第 4 行改为「机制未定位 · 首选诊断假设 = 观测面（§2.1 最强反例）」 |
| 5 | **§4-A 必须是 §4-B 的硬前置**；planner 只能删定性、不得写新机制 | **采**：§4 前置列已加；B 行明写「只能删『ADR 冲突』定性 · **不得**写入新机制」|
| 6 | **术语澄清用 dated addendum，不开 ADR-089**；且**不要只改 ADR-062/088** ⇒ **ADR-087 D3 才是原始决策载体**；用户指南也要同步 | **采**：C2 + §4-C 已改为 addendum 形态 + 明列 ADR-062 / **ADR-087 D3** / ADR-088 / 用户指南四处载体 |
| 7 | **spec 措辞**（`rtl-hierarchical-output`）**MUST 走 change + MODIFIED + archive** | **采**：新增 §4-D |
| 8 | **同步清理过期定位**（设计文档 + 索引 + feature + phase-6 + 报告） | **采**：新增 §4-E |
| 9 | **台账载体**：登记表 + 架构台账 §7 **双载体**（`section=7` / `id=28` / `未决`）；⚠️ 不是给登记表自身加「§7」 | **采**：新增 §4-F |
| 10 | **§4-E「A2/A3 无耦合」过强**（共享 `hierarchy_analysis.cpp` / `hierarchy_verilog.cpp` ⇒ full 线回归耦合） | **采**：§4-G 改为「可并行 + **条件耦合**」|
| 11 | 可复核性：附确切失败的四条 check / 前若干拍 trace / 原始 lint 输出；复算目录改 `/tmp/opencode/hier-mini` 且去 `-Wno-fatal` | **采（部分）**：§6 已改路径与 lint 命令；⚠️ **trace 与原始 lint 输出未附**（诊断产物在 session 内且临时打印已还原 ⇒ 复算命令可重得 ⇒ 登记为**可复算**而非**已附**）|
| 12 | 「最强反例」本身（观测面只脉冲一次） | **采**：写入 §2.1 ⇒ 并成为 §4-A 的首选诊断假设 |

### 8.1 oracle 第 2 轮处置（复审 REJECT · 逐条应答）

| # | finding | 处置 |
|---|---|---|
| 1 | **C3/§2.4 的「方向整体反转」被源码证伪** | **采**：C3 **撤回**（改「机制已闭合（§2.8 · M19 补线实验） · 已确认一类父侧连接丢失」）+ 新增 **§2.6**（三角核对）⇒ §2.4/§2.5 保留原文并标作废 |
| 2 | C1/C2 在「只澄清既有端口结构体」的限缩下可保留 | **采**：保留；addendum 已按 #4 限缩 |
| 3 | lint 结论只能写「该 warning 集未报错」，**不能**写「无结构缺陷」（源码自注默认 warning 集不查 `UNDRIVEN`）| **采**：§2 证据 ④ 已收窄 ⇒ ⇒ **零驱动信号在默认 lint 下不可见** —— 恰与 §2.6 的机制候选一致 |
| 4 | 4 处 addendum **不能**整体认定为「只措辞澄清」 | **采**：统一为同一句（「**全部**递归叶子均为 `ch_in`/`ch_out` 节点」· 混合叶子聚合不在范围 · **不新增**任意嵌套聚合的发射能力承诺）· 指南「后者照常可用」→「**不因本条被当作 bundle 禁止**；其层次化产物的可发射性与行为正确性**由独立判据证明**」· 补「方向以**持有该 `__io` 的 wrapper** 为参照 · `FullSlavePorts` 为 `FullMasterPorts` 的**镜像**」· 补**四载体互相引用** |
| 5 | C4 须补引 ADR-066 §2.1/§2.5 的父侧落点网契约 | **采**：C4 已补引 |
| 6 | C5 须待 addendum 修订后重审 | **采**：本轮即交第二轮复审 |
| 7 | §3.1 的 A/B/E 状态与 §4/§5/§7 过期 | **采**：§3.1 按第五刀更新（A = 机制**部分**闭合）· §4/§5/§7 同步 |
| 8 | §8 保留第一轮历史 + **新增第二轮处置表**；#1 重新打开 | **采**：本表即第二轮处置表；第一轮历史逐字保留 |
| 9 | 「缺失 assign 是唯一根因」**不可**宣称 | **采**：§2.6 明写「机制已闭合（§2.8 · M19 补线实验）」+ M1-b 同拍轨迹判别（`ic.m0.arready=1` 而 `dcache.ar_ready=0` ⇒ 父侧连接丢失；否则另有缺陷）|
| 10 | 禁止翻转方向 / 改 `owner == mod_c` / 改 `FullAdapter::master_in/master_out` | **采**：写入裁决记录 §2.6 + A1 草稿（明确禁止清单）|
| 11 | §4 需有真正可执行的 **H** 行（修复实施 → 回归 → 登记 → 收口）| **采**：§4 已增 H 行（归属 builder→verifier · 前置 = M1 通过）|
| 12 | 最小 fixture 的永久判据应含「每个父层 inline 输入**恰好一个驱动**」 | **采**：写入 A1 草稿 Acceptance（新增「父侧 inline 输入驱动守恒」条 · 含命令/期望/变异方向）|
