# 交接：四个 change 的推进状态（2026-12-03 · builder 会话 `ses_dc5664f76ffeTUUEXDWdtP56lh`）

> **本文件 = 上下文压缩产物**（把会话状态压成可续接的载体）⇒ ⇒ 下一轮**先读本文件**
> ⇒ ⇒ 再读 `.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md`（裁决记录）
> 与四个 change 的 `tasks.md`（进度载体）。
> **工作树状态**：本文件写入时**干净**（HEAD = `02e122ef`）⇒ ⇒ 本会话 **7** 个提交已落地
> （**本交接件自身的提交在其后** ⇒ ⇒ 落库后共 **8** 个）。
>
> ⚠️ **上一份交接** = `next-session-2026-12-03-b.md`（它的 §1 裁决与 §3 事实**仍然有效**）
> ⇒ ⇒ 本文件是它的**续篇**（§1「三个裁决」已完成落地，故不重复）。

## 0. 一页速览（本会话做了什么）

| # | 提交 | 内容 | 批次 |
|---|---|---|---|
| 1 | `c5f87ac5` | **C-B8 c2**：移除两族死端口（`TcmAxiSlave::tcm_ready` · `DCacheSync` 的 `b_resp`/`b_valid`/`b_ready`）+ 移除登记 + 4 条探针 + 锚点重算 + CHANGELOG | C-B8 |
| 2 | `c37c3a6c` | c2 的**自查补遗**：历史行指针 + **ADR 事实漂移登记**（ADR-079 / ADR-084 ⇒ 交 architect）| 文档 |
| 3 | `e21be170` | **C-D2 g2**：断言分析器修「**数字分隔符** / raw string」两种词法误判 + 2 个 fixture（预存红 ② 收口）| C-D2 |
| 4 | `e8b9a0c1` | g2 的归因订正落到 change 自己的载体（proposal / design / **spec delta**）| 文档 |
| 5 | `db833205` | 订正「78 条未登记端口**全部来自 full 线流水线头**」的错误（实测 34/29/13/2）| 文档 |
| 6 | `8e217a1c` | **C-D2 g3**：78 条未具名端口**登记**（用户裁决）+ 锚点 1354 → **1432** + 新建 `.rddf/checks/port-naming-debt.md`（预存红 ① 收口）| C-D2 |
| 7 | `02e122ef` | c2 记录补后续指针（78 条已由 g3 收口）| 文档 |

⇒ ⇒ **本会话净结果**：C-B8 **c2 完成**（c1/c2 都在位 ⇒ 只剩 c3 收口）· C-D2 **g1+g2+g3 完成**
（预存红 ①②④ 三条已闭）⇒ ⇒ **g4（运行时预算）/ g5（CI 定位与收口）待做**。

## 1. 本会话的三个决定（都有据 · 可复核）

| 项 | 决定 | 依据 / 形态 |
|---|---|---|
| **C-B8 的 R2 / R3 处置** | **甲（移除）** | `design.md §4` 的推荐（R2 死输入在当前语义下无害 ⇒ 删 = 零行为变化；「乙 扶正」会引入新语义 ⇒ 才需停下）⇒ ⇒ **未触发「停下」分支** |
| **C-D2 的 g3（78 条命名债）** | **登记**（不是具名） | ⚠️ `design.md §3 Q2` 的推荐是在「**5 条**」前提下写的 ⇒ 实测 **78 条 / 4 个文件** ⇒ ⇒ **重新确认后才执行**（用户裁决 = 登记）⇒ ⇒ 债的根因 / **失效条件** / 退出条件 = `.rddf/checks/port-naming-debt.md` |
| **g2 的真因** | **C++14 数字分隔符**（不是 raw string）| 实测：真源里 `0x1234'5000ull` 的撇号被当**字符字面量**开头 ⇒ 吞掉 `}` ⇒ brace 深度 +1/行 ⇒ 该用例的 `C` 行整条消失 ⇒ **raw string 是同批加固的真实隐患，但不是本次根因** |

## 2. 四个 change 的当前状态

| change | roadmap | task | 状态 | 下一步 |
|---|---|---|---|---|
| `rv32i-tcm-slave-cache-port-cleanup-2026-12` | C-B8 | **c1 + c2 已完成** | ✅ `c5f87ac5` | **c3 收口**：零回归复核 + **验收报告（verifier 出）** + 归档 + 回填母 improvement / roadmap 行 |
| `guard-ci-red-debt-2026-12` | C-D2 | **g1 + g2 + g3 已完成** | ✅ `e21be170` / `8e217a1c` | **g4**（运行时预算口径 = ADR-085 D1–D4 + V1–V7/V11/V12）⇒ ⇒ **g5**（CI 定位 + 收口 + 归档）|
| `rv32i-full-interconnect-parity-2026-12` | C-B7 | p1 已完成 | ✅ `988c52ce`（上一会话）| **p2 批**（产物面判据：非零哨兵 write → `lw` readback 闭环 + DECERR **活性侧** liveness + 两种形态 + `verilator_e2e` 标签）⇒ ⇒ **MUST NOT 新建同型库层用例** |
| `rv32i-full-l2-dram-2026-12` | C-B6 | 0/20 | ⏸ Q1 已闭 | **b1 批**（库层地址表 + 窗口表扩段 · **零行为变化**）⇒ ⇒ 前置 **T0.2 / T0.3 须先定**（Q2/Q3 = L2 形态与参数）⇒ ⇒ ⚠️ 中间态必须登记（s2/s3 在表里但仍 tie 0 ⇒ **路由但无响应**，不是 DECERR）|

## 3. 本会话的关键事实（**可复核 · 下轮直接用**）

### 3.1 C-B8 c2：最易踩的坑是 **`bready` 不能跟着删**

- 删 `DCacheSync` 的 B 通道三根端口 ⇒ ⇒ mini 核里 `dslave`（`TcmAxiSlave`）的 `bready`
  **失去驱动**（原由 `dcache.io().b_ready` 恒真驱动）⇒ ⇒ 读 0 ⇒ ⇒ `b_valid` 永不清
  ⇒ ⇒ `aw_ready` 被 `!b_valid` 永久挡住 ⇒ ⇒ **从口写方向死锁**（制造真回归）。
  ⇒ ⇒ **处置 = `dslave.io().bready <<= ch_bool(true)`**（与删前逐拍等价）。
- 零行为变化的依据：`tcm_ready` / `b_resp` / `b_valid` 在各自组件内**零读取点**；`b_ready` 恒真。
- **核端口面 117 逐字不变**（两族都在核内部 / 从口侧，不是核端口）⇒ 全量 `ctest -LE perf`
  **286/286** · `verify_examples_rtl_sim` PASS（20 项）· **官方 RTL 门禁 PASS=42 FAIL=0**
  （40 flat + 2 hier）⇒ ⇒ 这是「删除 = 行为零变化」的**端到端证据**。

### 3.2 C-D2 g2：护栏分析器两种词法误判（**都已修**）

| 误判 | 形态 | 后果 |
|---|---|---|
| **C++14 数字分隔符** | `{1, 0x1234<撇号>5000ull},` 的撇号被当字符字面量开头 | `}` 被吞 ⇒ brace 深度 +1/行 ⇒ 该用例 `C` 行**整条消失**（14≠15 的真因）|
| **raw string** | `R"<delim>( ... )<delim>"` 内容里的裸 `"` / `}` | 旧扫描器只认 `"..."` ⇒ 提前收尾 ⇒ 用例体提前闭合 ⇒ 断言落在体外（`C 0`）|

⇒ ⇒ 修法在 `scripts/lib/assertion_quality.sh`（**数字分隔符判据** + **raw string 跨行状态机**）
⇒ ⇒ 规格 = 2 个新 fixture（`digit_separator.cpp` / `raw_string.cpp`）⇒ ⇒ 判别力：旧 lib 下
前者**零 `C` 行**、后者 `C 0`；新 lib 下都是 `C 2`。
⇒ ⇒ **T2.4（覆盖扩大 ⇒ 无新违规）**：32 个源里**只有 1 个**计数变化（`C` 14 → 15 · `A` 恒 208）
⇒ ⇒ `CH4_ANCHOR` 的 25 条下限**逐字不动**。

### 3.3 C-D2 g3：78 条未登记端口的**真实分布**（⚠️ 订正了此前的错误说法）

| 文件 | 条数 | 引入方 |
|---|---:|---|
| `include/cpu/pipeline/rv32i_full_pipeline.h` | **34** | full 线取指总装 |
| `include/axi4/peripherals/axi_dma_lite_regs.h` | **29** | **C-B4 C3**（`297cb875`）|
| `include/cpu/pipeline/stages/full_if_stage.h` | **13** | full 线取指变体 |
| `include/cpu/pipeline/stages/if_stage.h` | **2** | P6-3/P6-4（该文件另有 11 条已登记）|

⚠️ 此前「**全部来自 full 线流水线头**」**不成立**（29 条来自另一条产品线的文件）。
⚠️ 这 78 条**全是「未具名」**（`__io` 里没有 `{"name"}` 串）⇒ ⇒ 「还债」= 补名字串，**不是**改名。
⇒ ⇒ **登记 ≠ 藏债**：棘轮身份 = 逐端口声明文本 ⇒ 端口被删 / 改名 / **被具名** ⇒ 该行 stale ⇒ 红
⇒ ⇒ `--self-test` 的 M3 / M4 在 78 行登记**之后**仍各自必红。

### 3.4 g4（运行时预算）的两条实测事实 —— **下一轮直接用**

- ⚠️ **事实 ①**：ADR-085 现象⑥ 的 **9 条超时用例全部是 `base` 标签**（**不依赖 verilator**）
  ⇒ ⇒ **本地可测 Debug 耗时**：`-DCMAKE_BUILD_TYPE=Debug -DBUILD_VERILATOR=OFF` 的独立树
  `build-debug/`（**已建好 · 被 `.gitignore` 的 `build*/` 覆盖**）
  ⇒ ⇒ D4 的「按配置分别定值」**可实测**，不必猜。
- ⚠️ **事实 ②**：`test_rv32i_official_suite_g3` **已经**是 `TIMEOUT 600`
  （`examples/riscv-mini/CMakeLists.txt:155` · 2026-12-01 改的）⇒ ⇒ **无任何登记**
  ⇒ ⇒ **正是 V11 要治的形态** ⇒ g4 MUST 把它纳入新登记载体。
- ⚠️ **计时纪律**：本机 **4 核 · load 常在 8–25** ⇒ ⇒ 计时类证据**不可跨机比较**
  ⇒ ⇒ 登记 MUST 带机器条件（D4 明文）⇒ ⇒ 「实测」只作**预算依据**，不作正确性证据。
- g4 的**落地清单**已写在 `openspec/changes/guard-ci-red-debt-2026-12/tasks.md` 的 §4 dated 段
  （① 超时/失败分开计数 + 实测耗时 + 超时仍判红 · ② wiring 护栏同口径 · ③ 脚本可读的登记载体
  + 复核期 fail-closed · ④ ctest TIMEOUT 按配置定值 · ⑤ spec delta 同步「报告类目单列 ·
  门内仍判红」· ⑥ V3/V4）。
- **重测配方**（本会话起过一次，但**机器 load ≈ 13–25** ⇒ 数字被抬高 ⇒ **不可直接当预算依据**
  ⇒ 下轮 MUST 在低负载下重测；⚠️ 该次实测**已中止**（避免污染下一会话的机器负载））：
  ```bash
  # Debug 树（已建好 · 被 .gitignore 的 build*/ 覆盖）
  cmake -B build-debug -DCMAKE_BUILD_TYPE=Debug -DBUILD_VERILATOR=OFF
  cmake --build build-debug -j4 --target test_rv32i_official_suite_g1   # …等 9 条
  # 逐条计时（每条记 config / test / 秒 / 退出码 / 当时的 load）
  ```
  ⇒ ⇒ **每行都要记机器条件**（核数 4 / load）⇒ ⇒ 否则「实测」不可复算（ADR-085 D4 明文）。
  ⚠️ **中止前只拿到 3 行（Release · load 13–25 · 判定为不可用，仅留作「机器很忙」的佐证）**：
  `test_rv32i_core_mmio` 382 s（load 24.57）· `test_rv32i_csr_instructions` 65 s（22.58）·
  `test_rv32i_trap_entry` 105 s（13.01）⇒ ⇒ **下轮 MUST 重测**，MUST NOT 引用这三行定预算。

### 3.5 ADR 事实漂移（**只登记 · 交 architect** · 本会话未改 ADR）

| 载体 | 陈述 | 现状 |
|---|---|---|
| `docs/adr/ADR-079-...md:28`（事实 ⑨）| 「D 侧是 D-L1（组合 `ready` + 读写 **5 通道**）」 | c2 后 = **4 通道**（B 已移除）⇒ **决策面零影响**（该事实只服务「协议层同型」的类比）|
| `docs/adr/ADR-084-...md:42`（事实 ⑨）/ `:106`（§3 共性必修表）| 引用 `d_cache_sync.h:314` 的 `b_ready <<= true` 为「掩盖项」，要求「至少登记为已知前提」 | 该行代码**已不存在**（掩盖项被**消除**，超出 ADR 的最低要求）|

⇒ ⇒ 处置建议：**一次 architect 回合**做两处 dated 订正（只改事实行 + 指向 c2 批）⇒ ⇒
**不需要**重开决策；**builder 不改已签批 ADR 的表格行**。

## 4. 本会话的机器纪律（**下轮照做**）

- 改 `include/**` / `src/**` ⇒ ⇒ **全量重建**再跑 ctest（ctest 不会自动重建 ⇒ ⇒ 旧二进制假绿）。
- 期望值 MUST 手推（禁抄仿真输出）；「两后端一致」**不是**正确性证据。
- 变异：先确认**可编译** ⇒ ⇒ 跑判据 ⇒ ⇒ 还原 ⇒ ⇒ **重建** ⇒ ⇒ 复绿；**无效变异如实登记**。
- ⚠️ **计时类证据不可信**（4 核 · load 8–25）⇒ ⇒ 单跑复核超时用例 ⇒ ⇒ 判定只认正确性。
- `git add` **逐条显式路径**（禁 `git add -A`）；`git commit` **单独成一次 shell 调用**
  （禁 `cd … &&` 前缀 / 合段 ⇒ ⇒ 工具层 commit-gate 会拒；`git commit -F <file>` 也可，
  但**命令串必须是单段**）。
- 测试文件注释里**不得**提及带 `rst_n` 的组件类名（`verify_rst_n_wiring` 按**文本提及**判定）。
- ⚠️ **CHANGELOG.md 是单文件** ⇒ ⇒ 多个 change 的条目**无法分批提交** ⇒ ⇒ 做法：临时摘出他批条目
  ⇒ ⇒ 先提交本批 ⇒ ⇒ 再摘回（见 `009014b6` / `6650691a` 的做法）。
- ⚠️ **护栏的自证形态**：改「护栏的判据逻辑」⇒ ⇒ MUST 有 `--self-test` 或**投毒自证**
  （改一处 ⇒ ⇒ 必红 ⇒ ⇒ 还原复绿）⇒ ⇒ 本会话已用它证明：g3 的 78 行登记**没有**稀释棘轮。

## 5. 下一轮的候选顺序（按依赖）

1. **C-D2 g4**（运行时预算口径 · ADR-085 D1–D4 + V1–V7 / V11 / V12）
   ⇒ ⇒ 入口 = `run_all_ported_tests.sh`（超时/失败分开计数 + 实测耗时 + 仍判红）·
   `scripts/verify_example_test_wiring.sh`（同口径）· 新登记载体（脚本可读 + 复核期 fail-closed）·
   ctest `TIMEOUT` 按配置定值（含事实② 的 600）· spec delta 同步措辞。
2. **C-D2 g5**（⑤ CI 定位与处置 + 收口 + 验收报告 + 归档）⇒ ⇒ 承 **V6**（CI `Examples Runtime Guard`
   全绿或逐条登记）/ **V7**（known-failing 表 MUST 空 + STALE 绿）/ **V10**（三条失败原因各自结论）·
   ⚠️ **V10 ③**（Release job 的 `verify_address_map_single_truth` 20 项违规）**不属 ADR-085 决策面**
   ⇒ ⇒ 只作登记（真实漂移 + 护栏自检输出混入 ⇒ 两者分别处置）。
3. **C-B8 c3**（收口：零回归复核 + **验收报告由 verifier 出** + 归档 + 回填 improvement / roadmap）
   ⇒ ⇒ ⚠️ 验收报告归 **verifier** 角色 ⇒ ⇒ builder 不代写。
4. **C-B7 p2**（产物面判据：非零哨兵 write → `lw` readback 闭环 + DECERR **活性侧** liveness
   + 扁平/层次化两种形态 + `verilator_e2e` 标签 ⇒ ⇒ p3 重算 `VERILATOR_E2E_TOTAL`）
5. **C-B6 b1**（库层地址表 + 窗口表扩段 · **零行为变化**）⇒ ⇒ 前置 **T0.2 / T0.3 定案**（Q2/Q3）。
6. **C-D3**（实现层 · 未建 change）⇒ ⇒ 前置 = ADR-077 **D4′ 已落地 ✓** ⇒ ⇒ 盘点三桶消费面
   ⇒ ⇒ 一次性改登记面 + 三锚点 + 护栏期望 ⇒ ⇒ 投毒自证。
