# Design: full 互连的**产物面路由等价判据**

## 1. 边界

- **只加判据**：不改互连实现 / 不改窗口表 / 不改核 / 不改根端口面；
- **不重复造库层 parity**：库层互连件已有双后端覆盖 ⇒ ⇒ 本批 MUST **引用**它。

## 2. 缺口的重新界定（三层）· **p1 批盘点结论（2026-12-03）**

| 层 | 载体 | 现状（**谁覆盖什么** · 逐条点名）| 本批 |
|---|---|---|---|
| 库层互连件 | `include/axi4/axi_interconnect_4x4.h` · 判据 `tests/test_axi_interconnect_4x4.cpp` | ✅ **双后端 23 对 = 46 TEST_CASE / 474 断言**：16 对全路由 · 路由锁存 · 独立仲裁（恰一个 grant）· 在途门控 + 幻影 AW/AR · 多 beat mapped 写读 · 多 beat unmapped 写（逐 beat 收完才应答）· **DECERR + 事务 ID 回显** · rst_n 中途复位 + error responder 复位 ⇒ ⇒ **码值面（`rresp`/`bresp` = `2'b11` + ID 回显）已覆盖** | **引用**，不新建（**MUST NOT** 新建同型库层用例）|
| SoC 装配层 | `examples/riscv-full-soc/tests/test_full_interconnect.cpp`（C-B5a 的 a2 批）| ⚠️ **U1–U7**：U1/U2/U6 = 命中侧「哪一路被选中」（**互连层 test-only 探针**）· U4/U5 = **DECERR 码值 + ID 回显**（同层探针）· U7 = D 侧 store→load 读回（**核级装配** harness）⇒ ⇒ ⚠️ **全部落在互连层 / 核级** ⇒ ⇒ **SoC 的根端口面（9 根）上零路由判据** ⇒ ⇒ 根端口看不到「哪一路被选中」 | ✅ **补产物面判据**（= 根端口面可见的量）|
| 产物级 | 生成的扁平 / 层次化 Verilog（`scripts/verify_examples_rtl_sim.sh` ⑧ / ⑧′）| ⚠️ ⑧ = 端口表 == manifest · ⑧′ = ≥ 2 module 且含根 `top`（防「层次化静默退化成扁平」）⇒ ⇒ **零路由等价判据**（无逐拍可观测面全等 · 无手推期望）| ✅ **补** |

⚠️ **盘点的核心结论（**分层边界**，不是「DECERR 不可观测」）**：

| 待观测的量 | 根端口面 9 内可观测？ | 归谁 |
|---|---|---|
| 「**命中** s0（I-TCM）/ s1（D-TCM）/ s2 / s3」 | ✅（**间接**：经核的可观测行为）| **本批的产物面判据**（哨兵闭环）|
| 「DECERR 的**码值** `rresp`/`bresp` = `2'b11`」 | ❌（主口响应**不是**根端口）| **互连层**（U4/U5 探针 + 库层双后端）**已覆盖** |
| 「DECERR 的 **ID 回显** / `rlast`」 | ❌ | **互连层**（同上）**已覆盖** |
| 「DECERR 的**活性**：不挂死、程序继续」 | ✅（`writeback_count` 到达手推终值）| **本批的产物面判据**（mini **A8** 同型）|

⇒ ⇒ **MUST NOT** 把「DECERR 全面不可观测」写进任何契约面 ⇒ ⇒ 那等于给「full 线不移植 A8 同型活性判据」发许可证
⇒ ⇒ **制度化 mini → full 的覆盖倒退** = 本批要防的事。
⇒ ⇒ ⚠️ **`store_count` / `writeback_count` 只能作辅助**（**对路由盲**）：`store_event` 的事件源 =
**核提交脉冲**（`rv32i_full_soc_top.h:591`）+ D-L1 是 **write-through 且不等写响应**
⇒ ⇒ store 被译错到 s0/s2/DECERR 时 `store_count` **照样 +1** ⇒ ⇒ **不可作「命中 s1」的证据**。


## 3. 未决问题（**Q1 是核心**）

| # | 问题 | 候选 | 影响 |
|---|---|---|---|
| **Q1** | 「命中哪一路」如何在**根端口面 9 不变**的前提下被观测？ | ✅ **已裁决 = ①**（2026-12-03 · 用户采纳）：**接受边界**（按「**可观测的量**」正确画界）—— 根端口面 **9 不变**；产物面判据 MUST 含 **（i）命中侧哨兵闭环**（非零哨兵 write → readback == 哨兵）+ **（ii）DECERR 活性侧 liveness**（mini **A8** 同型：未映射地址 ⇒ DECERR 且**程序继续** ⇒ `writeback_count` 到达手推终值 ⇒ ⇒ 「挂死 vs DECERR」在根端口**可区分**）；**码值 / ID 回显 / `rlast`** 归**互连层**（U4/U5 的 test-only 探针 + 库层 `test_axi_interconnect_4x4` 双后端）⇒ ⇒ 该**分层 MUST 如实登记**（**不得**写成「DECERR 不可观测」⇒ ⇒ 那等于给「full 线不移植 A8 同型活性判据」发许可证）⇒ ⇒ **读法 = 「产物面判据的边界」**（用户明确确认 ⇒ ⇒ 「含库层在内的全部 DECERR 覆盖是否充分」**不在本问范围** ⇒ ⇒ 库层已覆盖码值面 ⇒ ⇒ **无需动作**）⇒ ⇒ **候选②**（产物级观测点）与**候选③**（加根端口观测口 ⇒ **触** ADR-077 D3）**均未取** ⇒ ⇒ 落地路径 + 分层登记 = `.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md` §2.5 | 判据形状（**命中侧 + 活性侧**）· 护栏 ⑧ 不动 · **不触** ADR-077 D3 |
| **Q2** | 判据落在**扁平**还是**层次化**产物？ | 两者都要（层次化才是产品形态 ⇒ ⇒ 但层次化产物里从口是**独立 module** ⇒ ⇒ 观测点不同）| 覆盖强度 |
| **Q3** | full 线的 `verilator_e2e` 标签是否**必须**加到本用例？ | 是（否则它进不了 `VERILATOR_E2E_TOTAL` 锚点 ⇒ ⇒ 覆盖面不可见）| 锚点 |

⇒ ⇒ **Q1 已裁决 = ①**（2026-12-03 · 用户采纳）⇒ ⇒ 本批可在**不碰 architect** 的前提下开工
⇒ ⇒ ⚠️ **Q1 已从「architect 裁决项」降级为「builder 的判据设计项」**（裁决内容 = **边界**
—— 哪些量在根端口面可观测、哪些归互连层 ⇒ ⇒ **具体判据形状仍是 builder 的设计**）
⇒ ⇒ ⚠️ **裁决状态（2026-12-03 · 已裁决）**：**用户已采纳 ①**（接受边界 · 根端口面 **9 不变** ·
**命中侧哨兵闭环**（非零哨兵 write → readback）+ **DECERR 活性侧 liveness**（mini A8 同型）·
**码值 / ID 回显 / `rlast`** 归互连层）⇒ ⇒ 载体 =
`.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md` §2（oracle 2 轮：REJECT → APPROVE）
+ 该文件末尾 dated（裁决记录）⇒ ⇒ 落地路径 = 同文件 §2.5 ⇒ ⇒ ⚠️ **p1 批的三个必答项**
（同文件 §2.5 第 3 条）MUST 在 p1 答完 ⇒ ⇒ ⚠️ 本批的判据 MUST NOT 依赖 **ADR-077 的残余项**
（full 线 SoC 根的 `kind` 归属 ⇒ roadmap **C-D3**）⇒ ⇒ 判据只依赖**窗口表语义**。

### 3.1 p1 批的三个必答项（**已答** · 2026-12-03 · builder）

⚠️ 三个必答项来自 architect 建议书 §2.5 第 3 条 ⇒ ⇒ **MUST 先答再动判据**。

| # | 必答项 | 答案 | 证据（可复核）|
|---|---|---|---|
| ① | **full 核 D 侧吃 DECERR 后是「继续」还是「trap」**（决定 liveness 判据的**手推终值**）| **「继续」**（与 mini 先例同型）| ① `include/cpu/cache/d_cache_sync.h` 声明了 `r_resp`（:108）/ `b_resp`（:129）⇒ ⇒ **全仓零读取点**（`grep -rn 'io()\.r_resp\|io()\.b_resp' include/cpu/cache/` 只命中**接线**侧，零**消费**侧）⇒ ⇒ **DECERR 码值对核不可见** ⇒ ⇒ 读返回互连给的 DECERR 数据（0）· 缓存照填 ⇒ ⇒ **无 trap**；② `examples/riscv-full/src/rv32i_full_core_top.h:436` 把 `d_rresp` 接进 D-L1 · `:459` 把 `b_resp` **tie 0**（注释已写明 D-L1「从不读」`b_resp`/`b_valid`）⇒ ⇒ 与 ① 同向；③ mini **A8** 先例（`examples/riscv-soc/tb_riscv_soc.cpp:421-454`）：未映射地址的 `lw` 之后 `addi`/`jal` **全部退休** ⇒ `writeback_count == 3` ⇒ ⇒ 同一形状 ⇒ ⇒ **「继续」** |
| ② | `tb_riscv_full_soc` 对**未知 CLI flag** 的解析行为（决定护栏 ④″ 是 fail-open 还是 fail-closed）| **fail-closed**（exit 2 + FATAL）| `examples/riscv-full-soc/tb_riscv_full_soc.cpp:234-238`：「验证模式 fail-closed：收到**任何**未知参数 ⇒ exit 2」⇒ ⇒ ④″ 若把 `--check-products` 落到该 TB ⇒ ⇒ **退出码非零 ⇒ 护栏判红** ⇒ ⇒ ⚠️ **不是**建议书 §3.2 担心的「静默吞掉 ⇒ 假绿」⇒ ⇒ **C-D3 的实现层** MUST 先让 full TB **实现** `--check-products`（mini 的 `tb_riscv_soc` 已实现：`strip_mode_flags(rest, {"--emit-rtl", "--check-products"})` + `rtl_emit::check_products(...)`）⇒ ⇒ 否则改 ④″ 的口径 ⇒ ⇒ **两者都属「盘点后改」的范围** |
| ③ | **哨兵值 MUST 非零**（0 时「正确值」与「DECERR 应答数据」不可区分）· 且 `store_count` / `writeback_count` **只能作辅助**（对路由盲）| 哨兵 = **非零**（判据设计项 ⇒ 本批的产物面判据取 `0xDEADBEEF` 之类）· 计数只作**辅助**（不作「命中某路」的证据）| 见 §2 的「`store_count` 对路由盲」论证（事件源 = 核提交脉冲 + D-L1 write-through 不等写响应）⇒ ⇒ **主判据 = 哨兵 write → `lw` readback == 哨兵** 的闭环 |

⇒ ⇒ **对 liveness 判据的直接影响**：手推终值 = 「该小程序的后续指令**全部退休** ⇒ `writeback_count` 到达手推终值」
⇒ ⇒ 与 mini A8 **同型**（⇒ ⇒ 移植的不是数字，而是**形状**）。

### 3.2 Q2 / Q3 定案（**builder 的判据设计项** · 2026-12-03）

⚠️ Q1 已裁决 ⇒ ⇒ 「判据落在哪 / 标签怎么打」**不再是 architect 裁决面** ⇒ ⇒ 归 builder 的设计裁量
⇒ ⇒ 理由与载体：`design.md` §3 的 Q2/Q3 行（推荐值）+ 建议书 §2.4 末句（「剩下的 = **判据设计** ⇒ ⇒
**Q1 从 architect 裁决项降级为 builder 的判据设计项**」）。

| # | 问题 | 定案 | 理由 |
|---|---|---|---|
| **Q2** | 判据落在**扁平**还是**层次化**产物？| **两者都要** | 层次化才是**产品形态**（且层次化产物里从口是**独立 module** ⇒ ⇒ 观测点不同 ⇒ ⇒ 只判扁平 ⇒ ⇒ 层次化侧零覆盖）⇒ ⇒ 两种形态的**顶层端口表同源**（共用同一份手写 TB）⇒ ⇒ 可复用同一组期望值 ⇒ ⇒ 代价 = 两套产物各跑一遍 |
| **Q3** | full 线的 `verilator_e2e` 标签是否**必须**加到本用例？| **是** | 否则它进不了 `VERILATOR_E2E_TOTAL` 锚点 ⇒ ⇒ **覆盖面不可见**（= 「静默缩面」面）⇒ ⇒ 标签口径 = **双后端 parity 覆盖**（根 `AGENTS.md` 的锚点注记）⇒ ⇒ ⚠️ 该标签是 **ctest target 级** ⇒ ⇒ 同批 MUST 重算 `VERILATOR_E2E_TOTAL`（T3.1）|

## 4. 判据口径

- **分层（MUST 如实登记）**：
  - **产物面（本批）** 只用根端口可观测的量 ⇒ 命中侧 = 哨兵 write → `lw` → **控制流判别**（两条路径的
    `store_count` / `writeback_count` 差值手推）；未映射侧 = DECERR **活性**（程序继续 ⇒ 终值）；
  - **互连层（已覆盖，引用不重复）**：`rresp` / `bresp` = `2'b11` + ID 回显 + `rlast` ⇒ 归 U4/U5 +
    `test_axi_interconnect_4x4`（库层双后端 23 对）。
- **等价面 = 根端口可变量逐拍一致**（本线只有 `store_count` / `writeback_count` 两个可变量）⇒ ⇒
  **强度弱于** mini 的 39 端口面（同名用例 `test_rv32i_soc_dual_parity`）⇒ ⇒ **不得**声称与 mini 等价。
- **载体**：hand-crafted dual（2×`ch_device` + 2×`Simulator`）；`DUAL_BACKEND_TEST_PAIR` 宏不支持跨后端逐拍 diff。
- 期望值 MUST 手推 ⇒ ⇒ **双后端一致 ≠ 正确**（同源 ⇒ 同构缺陷一致地错）。

> **p2 落地（2026-12-05 · builder）**：上面四条已实现 —— 载体 =
> `examples/riscv-full-soc/tests/test_full_soc_dual_parity.cpp`（比对 `store_count` /
> `writeback_count` / `line_id`，其中 `line_id` 为常量）；手推期望 =
> `tests/full_soc_program.h` 的 **13 字固件**（命中侧：哨兵 `0xDEADB5A5` 写 → `lw` 读回 →
> `bne` 判别 ⇒ 写回 **9** / 读回错 **8**；未映射侧：`0x9000_0000` 的 DECERR ⇒ 程序继续 ⇒
> 第二条 store ⇒ **2** / 挂死 **1**）；变异 = 窗口表 base 错开 / 段序错位（见
> `.rddf/checks/examples-rtl-expectations.md#riscv-full-rv32i-soc` 的变异表）。


## 5. 批次草案

| 批 | 内容 | 判据 |
|---|---|---|
| **p1** | 缺口盘点（§2）+ Q1/Q2/Q3 定案 + 观测方案落地 | 盘点表 + design 留痕 |
| **p2** | 产物面判据（等价 + 手推期望 + 变异必红）| AC3 / AC4 / AC5 ⇒ ✅ **done**（2026-12-05）|
| **p3** | 收口（锚点重算 + 期望源 + 验收报告 + 归档）| AC1 / AC6 / AC7 |
