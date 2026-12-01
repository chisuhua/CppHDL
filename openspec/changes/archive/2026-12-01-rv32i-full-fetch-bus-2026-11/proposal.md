# proposal · RV32I **full 线取指 fork**（S4c-1b 的 b1）

> **Change**：`rv32i-full-fetch-bus-2026-11`
> **母 improvement**：`.rddf/improvements/rv32i-full-fetch-bus-2026-11.md`
> ⇒ 本 change = 该 improvement 的 **b1 批**；**b2 批由后续 change 承接**（见 §范围边界）。
> **架构依据**：**ADR-079**（`docs/adr/ADR-079-full-line-fetch-bus-and-stall-semantics.md` · **Accepted rev.4**）·
> **ADR-080**（`docs/adr/ADR-080-i-l1-snapshot-consistency-and-ready-phase.md` · **Accepted rev.4 · 形态 ε**）·
> ADR-078 D14（fork · 共享件一字不改）· ADR-048（skid / `fetch_pc_reg`）
> **硬前置**：X-1 口径订正（**已归档** 2026-11-29）；S6 实测（**已由 ADR-079 §7.1 完成**）
> **零 mini 线行为改动**：共享 `IfStage` / 共享 pipeline 顶层 `src-diff == 0`，产物端口表逐字相等

---

## Why

full 线（S4c-1b → S4c-2 → S4c-3）要「总线化取指 + DMA 装载」，但取指侧现在**没有任何总线化地基**：

- mini 的取指是「IF → TCM 直连」、**零反压**（事实①）⇒ full 线接 I-L1（miss 要 4 beat burst）时，**停顿语义无处安放** ⇒ 不改取指接口，full 核在 miss 期间会**读到错误指令**或**跑飞**。
- I-L1 已在 S4c-1a 具备 **AXI4-full 读通道 11 根**（事实④意义上的协议面）⇒ **协议侧已就绪**，缺的是「**谁**驱动它 / **谁**在 miss 时拉反压 / **谁**把 AR/R 引到核外」。
- ADR-078 D14 已把机制裁死（**fork** 独立取指变体 · 共享 `IfStage` 一字不改）；ADR-079 裁完**落点 / 停顿语义 / ADR-048 重推导 / 契约载体 / 参考拓扑**；ADR-080 又裁完 I-L1 的**读口快照与 `ready`/`data` 相位**（形态 ε）⇒ ⇒ 本项**不是**设计决策批次，而是**把已裁决策落地**的批次。

⇒ ⇒ 真正的 KPI **不是**「full 线有取指总线」，而是「**第二条产品线可独立演进的证明**」⇒ ⇒ 「零影响 mini 线」MUST 落成**产物级等式**（`portset-eq` + 层次化端口表 + ctest），而不是「文件没被编辑」。

---

**权威 = ADR-079 rev.4 + ADR-080 rev.4**。本节只列**本项实施要用到的事实**；推导见 ADR 正文，**不在此复述**。

### 1.1 实测事实（可复算）

| # | 事实 | 证据 |
|---|---|---|
| ① | **mini 取指零反压**：`instr_ready` 接 `InstrTCM.ready`（**恒 true**）⇒ 取指无「等待」语义 | `examples/riscv-mini/src/rv32i_core_top.h:208-209` · `include/cpu/pipeline/rv32i_tcm.h:73` |
| ② | **共享 pipeline 顶层硬编码取指组件**：`ch_layer<IfStage>{"if_stage","IfStage"}` ⇒ 换不动 ⇒ 想换取指组件**必须 fork 顶层**（真正的约束 = mini 产物的 **module 集 / 端口表 MUST 不变**）| `include/cpu/pipeline/rv32i_pipeline.h:154` · ADR-077 D2 · ADR-079 事实② |
| ③ | **共享 `IfStage` 在 `instr_ready=0` 时是「丢弃」不是「停顿」**：`instr_ready` 只出现在 2 处（skid 填充门控 · `if_id_valid_reg` 取值）⇒ `pc_update_en` / `if_id_update_en` **都不含**它 ⇒ ⇒ 拉低它 ⇒ **PC 继续前进 + 指令被丢** | `include/cpu/pipeline/stages/if_stage.h:57,184-190,264-274,315,385` |
| ④ | **`ready` 的目标口径（X-1 订正后 · ADR-080 D3）**：`ready` = 「**该请求已被接受**」· `data` = `ready` **+ 1**（接受拍锁存 ⇒ 下一拍可用）⇒ hit 与 miss **同相位** ⇒ 取指侧的对齐靠 ADR-048 **既有**的 `fetch_pc_reg`（PC 延迟 1 拍）。⚠️ **现状实现尚未按 ε 改造**（`ready` 与 `data` 同拍于 T+1）⇒ 由本 change 修（见 §立项补遗 ①）| `docs/adr/ADR-080-…md` D3 · `include/cpu/cache/i_cache_sync.h:275-296`（现状）· `include/cpu/cache/d_cache_sync.h:320-329`（同型范式）|
| ⑤ | **`miss` 不被 `req` 门控**（`miss = !hit`，`hit` 来自每拍都发起的判定读）⇒ 自由运行、**不携带请求信息** ⇒ 推进判据**只能**是 `ready` | `include/cpu/cache/i_cache_sync.h:153-163,285` |
| ⑥ | **`req` MUST 在整个 outstanding 期间保持高**（`ar_valid = miss & req & …`）⇒ 撤 `req` ⇒ AR 被静默撤回（零报错）| `include/cpu/cache/i_cache_sync.h:205,213` |
| ⑦ | **`fill_done_r` 吞掉下一次 miss 的 AR 一拍** ⇒ 第二次及以后的 miss 拍数 **≠** 第一次 ⇒ **去留 + AR 抑制重算由 `design.md` 定**（ADR-080 的未闭项 AC-6）| `include/cpu/cache/i_cache_sync.h:213`（注释自陈）|
| ⑧ | **D 侧已有同型协议层范式**：`DCacheSync → AXI4 full → TcmAxiSlave → DataTCM`（核内实例化 + `ar_id` tie 0）⇒ full 线取指可沿用（零新协议）；⚠️ **协议层同型 ≠ `ready` 语义层同型**（D-L1 组合 `ready` / I-L1 寄存器 `ready`）| `examples/riscv-mini/src/rv32i_core_top.h:186,312-318` |
| ⑨ | **ADR-048 的三条前提依赖「imem = 1 拍 `sread`」**（skid 深度 1 · `primed` · `fetch_pc_reg` 单拍对齐）⇒ 变延迟下逐条重推：**skid 深度仍 1 · `primed` 保留 · 对齐靠 `fetch_pc_reg`** | `include/cpu/pipeline/stages/if_stage.h:252,280-298,358-399` · ADR-079 **D3/R-1·R-3** |
| ⑩ | **`TcmAxiSlave` 读写互斥**（`ar_ready <<= !r_active & !aw_valid`）⇒ ⇒ 取指 miss 延迟**无上界** ⇒ 「停顿拍数手推可对账」只在**无并发写**场景成立 | `include/axi4/tcm_axi_slave.h:44-88,113` |
| ⑪ | ⚠️ **IP 级 `examples/riscv-full/` 零构建接线**（无 `CMakeLists.txt`）⇒ 在那里新建的**测试** = 零护栏覆盖的死代码面（⇒ b2 的 AC-15）| `examples/CMakeLists.txt:125-133` |
| ⑫ | **护栏扫描面不含 full 线**：C1/C4 只扫 `include/cpu/**` × `examples/riscv-mini/src/**` ⇒ 「basename 独立」在 full 线侧**无机械判据** | `scripts/verify_no_duplicate_rv32i_headers.sh:129-130` |
| ⑬ | ✅ **X-1 已完成（2026-11-29 归档）**：`ready` 语义五处同批订正。⚠️ 但 **ADR-080 认定 X-1 选错了「以实现为准」的对象** —— 实现本身有跨 line 假命中缺陷（事实⑭）⇒ ⇒ **权威口径 = ADR-080 D3**，不是实现现状 | `openspec/changes/archive/2026-11-29-rv32i-i-l1-ready-semantics-correction-2026-11/` · `docs/adr/ADR-080-…md` 事实⑩ |
| ⑭ | ✅ **S6 已实测（2026-11-29 · 用 `ch_reg` 驱动 `addr` 规避 T2 陷阱）**：新 line 首字 `hit=1` 且 `data` = **上一条 line 的字**（`tag` 无 index 维度 ⇒ 相邻 line 的 `tag` 恒相等 ⇒ 假命中）⇒ ⇒ ADR-080 定案**形态 ε**（`tag`/`valid` 走 `aread` · `line` 保持 `sread` · `lane` 与行同源 · `data` 接受拍锁存）⇒ **跨 line 边界的期望值可按 ε 写死**（不再是「待确认形态」）| `docs/adr/ADR-079-…md` §7.1 · `docs/adr/ADR-080-…md` D1–D3 · `.rddf/reviews/ADR-079-…md` §5 |
| ⑮ | **ADR-046 D1/D2**：「**可复用的** RV32I 微架构组件 MUST 位于 `include/cpu/` 之下」+「流水线数据通路组件 → `include/cpu/pipeline/`」⇒ ⇒ pipeline 顶层 fork 落库层才是合规选项 | `docs/adr/ADR-046-rv32i-canonical-home.md:144-167` |

### 1.2 裁决已落盘（**不再是待裁决项**）

| 原编号 | 问题 | 裁决 | 落点 |
|---|---|---|---|
| D-1 | fork 落点 + 停顿语义 + ADR-048 重推导 | ✅ **库层 `include/cpu/pipeline/`** · 局部 `fetch_stall` 三态 · 两相协议 · skid 深度仍 1 / `primed` 保留 / 对齐靠 `fetch_pc_reg` | ADR-079 **D1 / D2 / D2′ / D3** |
| D-2 | S4c-1b 是否再拆 | ✅ **拆两批**（b1 / b2 · 本 change = b1）| 用户 2026-11-29 裁决 |
| D-3 | capability 归属 | ✅ **新建** `rv32i-full-fetch-timing`（组件级 capability 不扩张）+ `rv32i-i-l1-timing` 适用对象收窄为 full 线 + `cpu-cache-subsystem` 的地址稳定性 Requirement 改为「**outstanding 期间**」（**+ 重定向例外**）| ADR-079 **D4** · ADR-080 **D6** |
| D-4 | 取指的下级从设备 | ✅ **核内实例化 `TcmAxiSlave`**（对齐 D 侧先例 · 零新协议）⇒ 本批不落（b2）| ADR-079 **D5** |
| D-5 | 逐线 scope 标注 | ✅ 排在 capability 落库**之后**（否则把未定语义写成权威）| 本文 AC-12 的 ④ ⇒ **b2** |
| D-7（本篇）| I-L1 读口快照与输出相位 | ✅ **形态 ε**：`tag`/`valid` = `aread`（组合 · 与当拍 `addr` 同快照）· `line` = `sread`（保 BRAM）· `lane` 与行同源 · `ready` **组合** · `data` **接受拍锁存** | ADR-080 **D1–D4** |

### 1.3 仍未决（**不属本 change 的决策面**）

| 项 | 内容 | 归属 / 时点 |
|---|---|---|
| **D-6** | fork **实现方式**：复制 pipeline 顶层（≈1.2k 行）vs 模板参数化 ⇒ **不改变 D1 落点** | **本 change 的 P0-1 实测**（探针：模板参数化是否保持 mini 产物逐字节不变）|
| **AC-6**（ADR-080）| `fill_done_r` 去留 + AR 抑制重算（事实⑦）| 本 change 的 **`design.md`** 定 |
| **D-4′** | fetch / DMA **是否共从口** ⇒ I-L1 是否需 ID（11 → 13）⇒ ADR-078 §7.1 与 D11 是否复议 | **b2 的前置用户裁决**（不在本 change）|

---

## What Changes

### IN（b1 的全部改动面）

| 组 | 文件 / 对象 | 动作 | 关联 AC |
|---|---|---|---|
| I-L1 实现 | `include/cpu/cache/i_cache_sync.h` | **改**（按形态 ε：`tag`/`valid` 改 `aread` · `line` 保持 `sread` · `lane` 与行同源 · `ready` 组合 · `data` 接受拍锁存 · `lane`/`data` 同源）| AC-5 / AC-9 |
| 取指实现 | `include/cpu/pipeline/stages/<full 取指变体>.h` | **新增**（C++ 类名 MUST 与 `IfStage` 不同 ⇒ ODR）| AC-1 / AC-2 / AC-4 |
| | `include/cpu/pipeline/<full pipeline 变体>.h` | **新增**（保留 7 个 `ch_layer` 成员 + 同一批类型名；新增取指组件 **MUST inline**）| AC-2 / AC-3 |
| 契约 | `openspec/changes/rv32i-full-fetch-bus-2026-11/design.md` | **新写**（三态表 + 排空路径 `valid` 规则 + 推进判据 + `req` 保持 + `fill_done_r` 去留 + 拍约定）| AC-4 / AC-5 |
| 判据 | `tests/test_full_fetch_*.cpp`（库层组件测试，**见 §立项补遗 ②**）| **新增** | AC-4 / AC-5 |
| 护栏 | `scripts/verify_full_fetch_isolation.sh` | **新建**（`portset-eq` + `--self-test` 投毒）| AC-1 / AC-2 |
| 登记 | `scripts/product_line_scope.tsv` | **改**（+1 行 ⇒ 15 行 = 13 sh + 2 py）| AC-11（b1 部分）|
| 登记 | `.rddf/checks/guard-reachability.md` + `.github/workflows/ci.yml` | **改**（新护栏双向 1:1）| AC-11（b1 部分）|
| 口径 | X-1 五处载体的「与实现修复同批」部分（ADR-080 D5/**R1**）| **改**（`ready` = 请求已被接受 ⇒ 数据下一拍 · 与上面的 I-L1 改造同批）| AC-14 |
| capability | `openspec/changes/<本 change>/specs/rv32i-full-fetch-timing/spec.md`（新建）+ `rv32i-i-l1-timing`（收窄 + 订正）+ `cpu-cache-subsystem`（地址稳定性 ⇒ outstanding 期间 **+ 重定向例外**）| **走 delta** | AC-12（①②③）|

### 立项补遗（**与 improvement 的偏差 · 逐条登记，不静默扩范围**）

| # | 偏差 | 依据 | 处置 |
|---|---|---|---|
| ① | **I-L1 的 ε 改造纳入本 change**（improvement 的 b1 表未列）| ADR-080 **D5/R1** 明文「与实现修复**同批**」；且 AC-5 的 `ar_*` / `ready` / `miss` 全由 I-L1 产生 ⇒ **不含 ε 则 golden 只能把缺陷编码成期望值**（事实⑭）| 纳入 IN；同时向 planner 报 `noted`（improvement 的 b1 表需回填）|
| ② | **b1 的逐拍 golden 落 `tests/`**（improvement 的 b1 表写 `examples/riscv-full/tests/*.cpp`）| 事实⑪ + AC-15：`examples/riscv-full/` 在 b2 之前**没有构建面** ⇒ 放那里 = 零护栏覆盖的死代码（正是根 `AGENTS.md` 禁止的形态）| 落 `tests/`（库层组件测试）；b2 再决定是否迁 |
| ③ | **AC-11 的 b1 部分纳入本 change**（该 AC 行尾标 `b2`）| 本 change 新建护栏 ⇒ 登记面不登记 = 登记面与真相不一致（AC-11 原文已注明「行数 14 → 15 由 b1 新建护栏时同批完成」）| 纳入 IN |

### b2（**不在本 change**）

核装配（`ICacheSync` + `TcmAxiSlave` 核内实例化）· 两级顶层接线 · `examples/riscv-full` 进入构建面 ·
per-line 护栏参数化 · 产物面与锚点重算 · D-4′ 共口裁决 ⇒ **由后续 change 承接**，
细节见 improvement 的「✅ b2」表与 AC-6..11 / 15。本 change **不得**触碰 `examples/riscv-full/**` 的构建面与核顶层。

---

## Out of Scope

- **DMA boot 闭环**（S4c-2）· **full 互连 + L2/DRAM**（S4c-3）。
- **mini 线的任何行为改动**（共享 `IfStage` / 共享 pipeline 顶层 / mini 核顶层 `src-diff == 0`）。
- 取指的**写**通道 · I-L1 的 ID 通道（ADR-078 §7.1 已裁「无 ID」；若 D-4′ 裁共口则反转 ⇒ b2）。
- **`IfStage` 的模板化重构**（ADR-078 D14 已裁）· **ADR-048 的 skid 结构改动**（ADR-079 D3：结构不变）。
- **产物字节级 golden 基线**（仓内无基线 ⇒ 同一次构建比两次 ⇒ 恒绿 ⇒ 零判别力）⇒ **如实登记为未覆盖**。
- **b2 的全部条目**（见上 §b2）。

---

## Capabilities

| capability | 动作 | 本 change 承接 |
|---|---|---|
| **`rv32i-full-fetch-timing`** | **ADDED**（新建）| ✅ 本 change（AC-12 ①）。仓载体：full 线取指的**流水线侧契约**：`ready`/`data` 相位 · 停顿拍数与恢复条件 · 三态反压 · **已知边界**（从设备读写互斥 ⇒ miss 延迟无上界）。口径 **MUST 逐字引 ADR-080 D3**，拍约定引 ADR-079 rev.4 |
| `rv32i-i-l1-timing` | MODIFIED | ✅ 本 change（AC-12 ②）：Req 2/3 相位订正（X-1 + ε）+ **适用对象收窄为 full 线**（mini 线不实例化 I-L1）|
| `cpu-cache-subsystem` | MODIFIED | ✅ 本 change（AC-12 ③）：Sync Scenario 改为**快照口径**（判定操作数与当拍地址同快照 · `lane` 与 line 同源）+ 地址稳定性 Requirement 改「**outstanding 期间**保持 `addr`」+ **重定向例外**（ADR-079 §6 能力面 ③ · ADR-080 D6）|
| `rv32i-data-forwarding` | MODIFIED（仅标注）| ❌ **b2**（AC-12 ④：取指时序矩阵标注「mini 线专属」）|
| `rtl-hierarchical-output` | **不动** | — （模块类型名非契约 + 「MUST 含 8 个 module」Scenario ⇒ 靠 D1 的两条硬约束「7 个 `ch_layer` + 取指组件 inline」天然满足 ⇒ 零 delta）|

---

## Impact

- **对 mini 线**：**零行为变化**（`src-diff == 0` + `portset-eq` + 既有测试零 diff 全绿 + 端口表逐字相等）⇒ ⚠️ 但**仓级 diff ≠ 0**（新增 full 线文件 + 登记面 + 新护栏）⇒「零影响」指**行为与产物面**，不是 diff 为空。
- **对 I-L1**：读口快照与输出相位按 ε 改造 ⇒ **可观测延迟不变**（`data` 仍是 1 拍 `sread`）· `ready` 提前 1 拍变为组合 ⇒ **mini 线不实例化 I-L1 ⇒ 零影响**。
- **对护栏面**：新增 1 个护栏（`scripts/verify_full_fetch_isolation.sh`）⇒ 权威登记面 = `.rddf/checks/guard-reachability.md`（根 `AGENTS.md` 的「护栏索引」是**标题**不是权威源）。
- **对 CI 锚点**：新增测试 ⇒ `CTEST_TOTAL` + `EXAMPLES_TEST_SOURCES` 需要重算（`VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` 视是否带标签）。
- **风险**：① 手推 golden 若抄仿真输出 ⇒ 双后端一致性会**掩盖**同构缺陷；② `TcmAxiSlave` 读写互斥 ⇒ miss 延迟无上界 ⇒ golden 必须显式声明「无并发写」；③ ε 改造若只改 `aread` 而不改 `data` 的活 mux ⇒ 假命中换个形态复现（ADR-080 D2 / D4 的禁形态清单）；④ fork 变体与共享 `IfStage` **行为分叉**是预期（b2 的 AC-10 把它变成可观测判据）。

---

## 验收标准

> 编号沿用 `AC-S4c1b-N`（与 improvement 对齐，便于跨批追溯）。**本 change 只承接 b1 的条目**；b2 的条目在 §验收标准（b2 · 不在本 change）里逐条列出编号与摘要，**不静默丢**。
> ⚠️ **期望值 MUST 手推**（禁抄仿真输出）；⚠️ 每条变异 MUST 先确认**编译通过**；还原源码后 MUST **全量重建**再跑 `ctest`。

- [ ] **AC-S4c1b-1 共享件零 diff（源码）**：共享 `IfStage` / 共享 pipeline 顶层的 `git diff` 为空 ⇒ 载体 = 共享件的既有组件测试**零 diff 且全绿**（`tests/test_rv32i_pipeline_behavior.cpp`）
- [ ] **AC-S4c1b-2 共享件端口集合等式（`portset-eq`）**：`scripts/verify_full_fetch_isolation.sh` 解析 **mini 层次化产物里的 `module IfStage` 端口表**为基线（**不得**同批新写快照 ⇒ 否则出生即绿）⇒ 判「端口集合相等」+ `--self-test` 投毒（改端口集合 ⇒ 必红）
- [ ] **AC-S4c1b-3 fork 差异白名单**：full 线 pipeline 顶层与共享顶层的差异**仅限白名单 hunk**，白名单按**枚举式四要素**登记（**条目** = ① `ready_d1` 声明 + 1 拍延迟接线 ② 站点③ 的填充判据改写 ③ `fetch_stall ≡ ¬ready` 的驱动源接线〔若与共享件不同〕· **期望条数 ≥ 2**〔① + ② 为必然，③ 视实现〕· **理由** = ε 的相位与填充判据必然改动 fork 的取指组件 · **失效条件** = 白名单条目变化 MUST 走 dated ADR；**具体条数以本 change 的真实 diff 为准**）⇒ 投毒「共享件加一行白名单类改动而 fork 未同步 ⇒ 必红」
- [ ] **AC-S4c1b-4 取指真反压（三态）**：`fetch_stall`（≡ `¬ready`）期间 ⇒ **PC 冻结 + IF/ID 不装**；`fetch_stall & hazard_stall` 同拍 ⇒ `valid` **保持**（不丢指令）；**排空拍**（`skid_valid` ∧ 排空）⇒ IF/ID 装 `skid_instr`/`skid_pc` 且 **`valid` 置 1**（**不取** `instr_ready`）；**skid 填充** MUST 按 ADR-079 §2 D2 **站点③ 的完整合取**（`(hazard_stall ∨ fetch_stall) ∧ advance_d1 ∧ ¬skid_valid ∧ ¬(flush ∨ flush_d1 ∨ trap_flush ∨ trap_flush_d1)`）⇒ ⇒ **miss 冻结窗首拍必填**（ADR-079 §5 观测口径表）
- [ ] **AC-S4c1b-5 逐拍 golden（手推）**：期望值由 **X-1 订正后的拍序表（ADR-080 D3 的 ε 相位）+ 本 change 的 `design.md` 握手契约**派生（周期 / `ar_valid` / `ar_addr` / 4 beat / `ready` / `miss` / `if_id_valid` / `pc` / 退休数）⇒ **禁从实现反推** ⇒ MUST 覆盖 ① 连续两次不同 line 的 miss（拍数差异 · 事实⑦）② `ar_ready` 延迟 3 拍（`ar_valid` 连续保持）③ 连续 3 个不同地址（`ar_addr` 序列 == PC 序列）④ 场景显式声明「**无并发写**」（事实⑩）⑤ **跨 line 边界：新 line 首字 MUST 不假命中**（事实⑭ 已实测 ⇒ 期望值按 ε 写死：`data` = `ready` + 1 · `lane` 与行同源）；⚠️ **激励 MUST 用寄存器驱动 `addr`**（ADR-080 D1 的可观测性前提 · 直驱 `addr` 恒绿）
- [ ] **AC-S4c1b-11（b1 部分）新护栏可达性 + 产品线登记**：`scripts/verify_full_fetch_isolation.sh` 在 `.rddf/checks/guard-reachability.md` 与 `.github/workflows/ci.yml` **双向 1:1**（`scripts/verify_guard_reachability.sh` 绿）+ `scripts/product_line_scope.tsv` 行数 **14 → 15**（13 sh + 2 py）
- [ ] **AC-S4c1b-12（①②③）capability 落库（**顺序依赖**）**：① 新建 `rv32i-full-fetch-timing`（口径**逐字引 ADR-080 D3** + 已知边界）② `rv32i-i-l1-timing` 适用对象收窄为 full 线 + Req 2/3 相位订正 ③ `cpu-cache-subsystem` 的「地址稳定性」改「**outstanding 期间**」**+ 重定向例外** ⇒ ⚠️ ③ 与 ① **MUST 同一 delta、同批落地**（ADR-080 D6 的协调条款）
- [ ] **AC-S4c1b-13（b1 部分）变异纪律**：≥ **2 条**变异 + 逐条判别力归属 + **无效变异如实登记**；每条变异 MUST 先确认**编译通过**；还原后 MUST **全量重建**再跑 ctest ⇒ **b1 的必备变异**：① 把站点③ 的合取退化成单项（`advance_d1` 单独）⇒ AC-4 的「miss 窗首拍必填」必红 ② 把判定读口退回 `sread`（或把 `data` 退回活 mux）⇒ AC-5 的形态⑤ 必红
- [ ] **AC-S4c1b-14 X-1 口径订正闭合（硬前置 · 与实现修复同批）**：ADR-080 **D5/R1** 的五处载体里**与实现修复同批**的部分（`i_cache_sync.h` 头注释 `:37-41,80,278-296` · `include/cpu/AGENTS.md` 的 I-Cache 行 · `rv32i-i-l1-timing` 的 Req 2/3 措辞）⇒ 订正为「`ready` = 请求已被接受 ⇒ 数据下一拍」⇒ ⇒ 改后 `grep` 不到「数据此刻可用 / `ready` 与 `data` 同拍」类残留（**缺陷记载 / 原句 / dated 标注**形态除外）

### 验收标准（b2 · **不在本 change** · 逐条列出，交后续 change）

> 转载自 improvement 以保住编号连续性与追溯；**本 change 不判**、不勾。

- **AC-S4c1b-6** 核的 AXI4-full 取指主口（11 根只读通道 · `ar_len=3` / `ar_size=2` / `ar_burst=INCR` · `ar_id` tie 0）
- **AC-S4c1b-7** 新增输入端口全驱动（5 根 AXI 输入显式接线或 tie + 后果写明 + `verify_input_port_additions.sh` 留痕）
- **AC-S4c1b-8** mini 线零回归（产物级等式：`verify_riscv_soc_core_ports` V1/V2 + 层次化 R1–R8 + 全量 ctest）
- **AC-S4c1b-9** 双后端 + 期望值单一真相源（`.rddf/checks/examples-rtl-expectations.md` 的 full 线小节）
- **AC-S4c1b-10** 两线行为分叉可观测（同一固件的取指停顿拍数差异手推且可观测）
- **AC-S4c1b-11（b2 部分）** per-line 护栏参数化（`verify_no_duplicate_rv32i_headers` 的 C1/C4/C6 分组 · `verify_riscv_soc_core_ports --line`）
- **AC-S4c1b-12（④）** 根 / 库层 `AGENTS.md` 的 imem-`sread` 红线与停顿矩阵标注「mini 线专属」（**MUST 在 ①②③ 之后**）
- **AC-S4c1b-13（b2 部分）** 变异纪律（b2 的变异集）
- **AC-S4c1b-15** full 线进入构建面（`examples/riscv-full/CMakeLists.txt` + `add_subdirectory`）

### P0 实测任务（**产出事实，不是勾选项**）

- [ ] **P0-1（D-6）**：探针实测「模板参数化是否保持 mini 产物逐字节不变」⇒ 是 ⇒ 采模板参数化（复制方案可消除）；否 ⇒ 复制 ⇒ 结论写进本 change 的 `design.md` 并据此定 fork 的**实现方式**（**不改 D1 落点**）
- [x] **P0-2（S6）**：**已完成**（ADR-079 §7.1 · 2026-11-29）⇒ 结论 = 跨 line 边界假命中确认 ⇒ ADR-080 形态 ε ⇒ 本 proposal 的 AC-5 形态⑤ 已按 ε 写死

---

## 风险

- **期望值来源**：手推 golden 若抄仿真输出 ⇒ 双后端一致性会**掩盖**同构缺陷（根 `AGENTS.md` ANTI-PATTERNS）⇒ 判别力靠 AC-S4c1b-13 的变异自证。
- **ε 改造的半途**：只改判定读口而不改 `data` 的活 mux ⇒ 假命中换形态复现 ⇒ ADR-080 D2/D4 的禁形态清单是验收面。
- **fork 分叉风险**：白名单之外的差异 = 缺陷；AC-3 的四要素登记是唯一判据。
- **登记面漂移**：新护栏必须同批进 `guard-reachability.md` + `ci.yml` + `product_line_scope.tsv`，否则护栏存在但不可达（AC-11 b1 部分）。

## 用户可见变更

**新增公开符号（非破坏性）**：

- `riscv::FullIfStage`（`include/cpu/pipeline/stages/full_if_stage.h`）—— full 线取指变体，
  端口面与 `riscv::IfStage` **逐字相同**（9 入 / 4 出）；`instr_ready` 在此组件内表示
  「请求已被接受」（`data` = `ready` + 1）。
- `riscv::Rv32iFullPipeline`（`include/cpu/pipeline/rv32i_full_pipeline.h`）—— full 线流水线顶层，
  7 个 `ch_layer` 成员与类型名与共享顶层相同；取指换成 `FullIfStage`。

**行为变更（`chlib::ICacheSync` · 形态 ε）**：`ready` = 「本拍请求已被接受」·`data` = `ready` + 1；
命中判定改 `aread`（与当拍 `addr` 同快照）；AR 载荷在**断言拍**锁存；`miss ≡ req & ¬ready`。
⇒ 修「跨 line 边界首字假命中」（旧实现用上一拍的 `sread` tag/valid 判定）。

**共享件零 diff**：`stages/if_stage.h` 与 `rv32i_pipeline.h` **逐字未变** ⇒ mini 线行为与产物面不受影响
（`tb_rv32i_soc` `checks=24 fails=0` · `verify_full_fetch_isolation.sh` R3）。
