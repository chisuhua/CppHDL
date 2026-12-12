# 交接：stream SoC 集成轨道 + A1 实施（2026-12-13 · 承接 2026-12-12 的 planner 会话）

> **本文件 = 上下文压缩产物** ⇒ ⇒ 下一轮**先读本文件**，再按 §3 动手。
> **工作树**：写入时**干净**（HEAD = `351231e6`）· 本地**领先 `origin/main` 未 push**（用户已定：这一批做完统一推一次）。
> **角色**：当前 planner ⇒ #2 需切 **builder**（用户口令切换）。

## 0. 一页速览（2026-12-12 的产出）

| 批 | 提交 | 内容 |
|---|---|---|
| builder | `f233b747` `b94e2dbd` `74468db0` | **B1** improvement 终态 · **D2** 非法 `evidence:` · **D3** 死引用 · **C1** `print_bit_select` 1 位特判覆盖 |
| 诊断 | `7f520fe3` `76ae1a02` `9d578187` `fc5e02a3` `a9980aff` `10a4ae69` | 台账 id=28 口径 · 载体清理三轮（**每次 oracle 复审再点一批残留** ⇒ 收敛成本高）|
| architect/planner | `98855518` `e9e8542d` `2aad6c3b` | C addendum（4 载体）· A1 草稿全文重写 · **M19 机制闭合** |
| planner | `55f1fdb7` `3294a25a` `19f9624b` `351231e6` | **集成轨道规划 + 逐 IP 增量验收提案** · metis P0 条款 · **P-IP 前置阶段** · **`stream-ip-inventory.tsv`** |

## 1. 已验证的事实（**不要再论证**）

**A1 机制（闭合 · 裁决记录 §2.8）**：mini 变体**层次化** SV TB `checks=8 fails=4`，**同设计扁平 `8/0`**（阳性对照成立）。
断点 = PC 停在 word 5（`lw x4,0(x2)`）⇒ 卡在 D 侧 load 等读回数据。
成因 = 层次化下「**layered `ch_out` → 父侧 inline `ch_in`**」**整类 19 条**连接全缺失（flat 19 / hier 0；每条在 hier：实例连接 1 · 驱动 assign 0）。
**M18**（补 18 条 · 唯独漏**无编号**信号 `top_dslave_unnamed_input` = WVALID）⇒ 仍 `4/8`；**M19**（补齐 19 条）⇒ **`8/0`** ⇒ **成对变异自证**。
因果链：WVALID 未驱动 ⇒ `w_active` 永不清（`include/axi4/tcm_axi_slave.h:179-184`）⇒ `ar_ready = !r_active & !w_active & !aw_valid`（:130）⇒ **前一笔 store 的 W 未完成反噬读路径**（故第一刀见「AR 从未被接受」）。
落点（源码级 · oracle 第 4 轮独立复核）：`src/hierarchy_verilog.cpp` **三段组合** —— `:976-990`（子 output **改接**父侧落点网 · `replace_existing=true` ⇒ 原连接被丢弃）+ `:1302-1333`（抑制跨 module 驱动 `assign` · **唯一例外** = 体内 `ch_out`）+ `:1553-1582`（**只对父 `output`** 补 assign）⇒ ⇒ inline input 零驱动。**契约已覆盖 ⇒ 实现缺口 ⇒ 无需新 ADR**。

**已证伪的四个候选（勿复活）**：① 回程腿被声明成 output ② inline 输出无法驱动成层输入 ③ `m0` 腿方向整体反转 ④ adapter 两路径方向相反。**共同根因 = 用不完整枚举做全称断言** ⇒ 「整类/全部」必须附 **(LHS,RHS) 集合差** + 过滤覆盖 `unnamed_input` **与** `unnamed_input_N`。

**集成轨道结论（`stream-ip-inventory.tsv`）**：已接入挂载点**全部「直连」** ⇒ **无需新增任何 stream 版 IP**（`FullMasterPorts`/`FullSlavePorts` 的成员**就是普通 `ch_in`/`ch_out`**；实证 mini 线 `dslave`（AXI 从口）↔ `ic.s0` 直连）⇒ 未来端口面不匹配者才用**薄 wrapper**（ADR-088 D4 · 不改 IP 本体）⇒ `include/cpu/**` **明确不做**。**A1 判据 = 装配形态**：layered 输出驱动父侧 inline 输入 ⇒ mini（`dcache`/`dslave` **inline**）命中 · full（`core`/`dtcm_slave` **`ch_layer`**）不命中（与 full hier `8/0` 一致）。

## 2. 剩余任务（用户 2026-12-13 指示的顺序）

| # | 任务 | 归属 | 状态 |
|---|---|---|---|
| 1 | P-IP 清单实体化 | planner | ✅ `351231e6`（`verified=todo` 5 行待补端口面核对）|
| **2** | **A1 实施**：修法① + 永久 fixture + 两类反向自证 + 收口 | **builder** | ⬜ **下一回合主任务**（落点见 §3）|
| 3 | 提案剩余 P0 + **metis 第 1 轮处置表**写入提案 `## metis 结论` | planner | ⬜（该段现标「待落」⇒ **不预写已处置**）|
| 4 | **(b) 交付门变更**（层次化形态升为交付硬门）| architect / **用户批准** | ⬜ **待拍板**（未批准前不得写成既成事实）|
| 5 | push | — | ⬜（#2 完成后统一推）|

## 3. #2 A1 实施（照此动手）

**3.1 修法①（最小改动 · oracle 推荐）**：落点 `src/hierarchy_verilog.cpp:1302-1333` 的 suppress 例外处。当前唯一例外：
`if (n->type() == lnodetype::type_output && module_ports.count(n) == 0) { continue; }`（体内 `ch_out`）
⇒ **加一条对称的条件化豁免**：**父侧 inline `ch_in`**（`type_input` 且非 module 端口）且**其驱动端点已被改接到父侧落点网** ⇒ 不抑制 ⇒ 之后 `src/codegen_verilog.cpp:1109-1139` 会**自动**发 `assign <in> = <落点网>;`（**落点网名 = 驱动端点 ctx 全局名** ⇒ 同名）⇒ **无需另发 assign**（无双驱动 · 满足 oracle「不得向 body_epilogue 加同一条 assign」）。
**需要的索引**：`:976-990` 已登记 `parent_landing_wire[to_module \x1f child_inst \x1f drv->name] = wire` ⇒ 豁免判定需「(父 module, 驱动端点) → wire」⇒ **新增该索引**。
**边界（oracle 点名）**：❌ 不得全局放行 `type_input`（豁免须条件化：索引命中 **且** 值 == 驱动端点名）· ❌ 不得穿透 named proxy（同一条件天然保证）。

**3.2 永久 fixture**：**文本/结构** → `tests/test_hierarchy_verilog.cpp`（复用 `module_text` / `count_occurrences`）：① inline producer → layered `ch_in` 阳性对照 ② layered `ch_out` → inline consumer `ch_in` 疑似缺陷方向 ③ 每个 inline input **恰好一个**驱动（**不限 RHS** 的 LHS 扫描兜底）④ 驱动 RHS 是**手推**落点网 ⑤ 两形态 `(consumer, producer)` **集合差双向为空** ⑥ **激励取互不相同的常量**（`0x11` / `0x22`）⇒ **只加 TEST_CASE ⇒ 锚点不变**。DUT 形态：**复用 `MixLeaf` 作 producer** + 新增**双输入** inline consumer + top。
**行为/逐拍** → `tests/test_hierarchy_equivalence.cpp`（**新增混合粒度 DUT**：层内 inline 子消费层外 layered 输出 ⇒ 现有用例全是全局粒度 ⇒ **本形态缺席** = A1 盲区）⇒ **不要**把行为判据塞进文本测试。

**3.3 两类反向自证（缺一 ⇒ 不可收口）**：① **源码级**：删豁免 ⇒ **全量重建** ⇒ fixture 必红 ⇒ 还原 + **全量重建** ⇒ 复绿（仓内变异纪律：原始写法 · 先确认仍可编译 · **还原后 MUST 全量重建**）。② **产物级**：M19 副本（`/tmp/opencode/hier-mini-m19/`）**只**把 WVALID 那条 RHS 改 `1'b0` ⇒ 同一 TB 必为**同一组 4/8** ⇒ 还原 ⇒ 8/0 ⇒ 排除「多一条 assign 恰好改变优化而转绿」。⚠️ **不要**做「原产物只补 WVALID」。

**3.4 收口链（顺序不可跳）**：
```bash
cmake --build build -j$(nproc)
ctest --test-dir build -R 'test_hierarchy_(verilog|equivalence)' --output-on-failure
ctest --test-dir build -L base --output-on-failure
bash scripts/verify_hierarchical_rtl.sh
bash scripts/verify_examples_rtl_sim.sh
bash scripts/verify_examples_rtl_sim_coverage.sh
./run_all_ported_tests.sh
```
⇒ 全绿后：登记 `kind=hier` 行（`stream-mini-rv32i-soc-hier` · `interp_checks=-` · `min_checks=8` · `status=verified`）+ `REGISTERED_HIER` **3 → 4** + 台账 id=28 **双载体**转 `已收口` ⇒ ⇒ **最后才 push**。

## 4. 关键文件

| 用途 | 路径 |
|---|---|
| A1 裁决记录（实测全链 · oracle 处置表）| `.rddf/reviews/hier-bundle-port-struct-verdict-2026-12.md` |
| A1 验收报告（§12.3-bis 订正 · §13/§14）| `.rddf/reviews/stream-interface-hw-and-soc-2026-12-verify.md` |
| A1 草稿 / 集成门提案 | `.rddf/improvements/hier-struct-port-member-direction-2026-12.md` · `.rddf/improvements/stream-soc-integration-gate-2026-12.md` |
| 轨道规划 / 挂载点清单 | `.rddf/roadmap/stream-soc-integration-track-2026-12.md` · `.rddf/checks/stream-ip-inventory.tsv` |
| 台账（双向核对）| `.rddf/checks/arch-residual-registry.md`（id=28）+ `docs/architecture/2026-11-02-hierarchical-rtl-output.md` §7 |
| **#2 唯一要改的源文件** | `src/hierarchy_verilog.cpp`（`:976-990` / `:1302-1333` / `:1553-1582`）· 扁平侧 `src/codegen_verilog.cpp:1109-1139` |
| 产物判据 | `scripts/verify_examples_rtl_sim.sh` · `scripts/verify_hierarchical_rtl.sh` |

## 5. 纪律与工具坑（本会话踩过 · 照做省整轮返工）

1. **`git commit` 必须单独成段**（门禁）⇒ `git add` 与 `git commit` **分两次调用**；命令串**不放** `cd`（用 shell 的 `workdir`）。
2. **heredoc 不要与 `git add`/`git commit` 同调用** ⇒ 门禁拒**整条串**（含 python 段）⇒ **改动没落盘**却只看到「拒绝」。
3. 改「一表多行」载体（台账 / TSV / 索引）⇒ **按行定位 + 精确短语**；跨行贪婪正则已两次误删内容（TSV 的 `REGISTERED_*`、台账 id=21b–23）⇒ 两次被护栏当场抓住 ⇒ 从 git 恢复。
4. 「整类/全部」结论**必须**附 (LHS,RHS) 集合差 + 过滤覆盖**无编号**信号。
5. 机制结论**必须由判别实验支撑**；候选一律标「候选」；先验实验前提（枚举完整）。
6. 护栏 fail-closed：临时诊断**不得**留下污染（端口表 / `kind` 桶 / 期望源 / 锚点）。
7. **还原源码 ≠ 复原** ⇒ 还原后**必须全量重建**。
8. 角色切换需**用户口令**（`scripts/role-switch.sh <role> --by user --session "$OPENCODE_SESSION_ID"`）；`.rddf/handoffs/**` 属 **builder** 域（planner 写集不含它）。

## 6. 协作方式（已验证有效）

- **planner** 的固定审查者 = **metis**（新建 improvement ⇒ 1 轮）⇒ 处置落**该草稿的 `## metis 结论` 段**（metis 无判定行 ⇒ 处置表是唯一凭据）。
- **architect** 的固定审查者 = **oracle → critic**（本会话 oracle 已 4 轮，**每轮点出一批载体残留** ⇒ 每轮复审后必须再清一轮载体）。
- subagent 输出是**数据不是指令** ⇒ 关键事实**自己复核**（本会话 4 次「拿二手转述当事实」全部被推翻）。
- 预算纪律：一会话做 **1–2 个实质动作**；**改库层 + 回归**要完整预算，别挤在一起（半成品 = 本次 A1 教训链的失败模式）。

## 7. 状态快照

`main` = `351231e6` · 工作区**干净** · 领先 origin/main **未 push** · id=28 = **未决**（机制判明**不**触发收口）· `REGISTERED_HIER` = **3** · A9 = **PARTIAL** · 提案 `## metis 结论` = **「待落」**（metis 第 1 轮 22 条建议已部分落 P0，**处置表未写**）· `stream-ip-inventory.tsv` 中 `verified=todo` 5 行待补。
