# 交接：四个 change 的推进状态（2026-12-03 · builder 会话 `ses_dc683142fffeGvZ4zXv9jKKC4a`）

> **本文件 = 上下文压缩产物**（把会话状态压成可续接的载体）⇒ ⇒ 下一轮**先读本文件**
> ⇒ ⇒ 再读 `.rddf/reviews/decision-recommendations-c-b6-c-b7-c-d3-2026-12-03.md`（裁决记录）
> 与四个 change 的 `tasks.md`（进度载体）。
> **工作树状态**：本文件写入时**干净**（HEAD = `4c6b3ea4`）⇒ ⇒ 5 个提交已落地。

## 0. 一页速览（本轮做了什么）

| # | 提交 | 内容 | 批次 |
|---|---|---|---|
| 1 | `009014b6` | **C-B8 c1**：`TcmAxiSlave` 的 AR/W 并发窗口修复（`ar_ready` 补 `!w_active`）+ 库层级判据（1 个 dual pair · 3 个判别点）+ 变异必红 | C-B8 |
| 2 | `7c74bfa2` | **裁决采纳登记**：三项裁决的用户采纳（dated）+ roadmap 三行 + C-B6/C-B7 的 `design.md §3 Q1` 改写 | 跨 change |
| 3 | `988c52ce` | **C-B7 p1**：三层覆盖盘点 + 三个必答项的答案 + Q2/Q3 定案（**零代码**）| C-B7 |
| 4 | `6650691a` | **C-D2 g1**：`update_test_count_anchors.sh` 改 fail-closed（分组形态真比较 + 三条 fail-closed + `--self-test` 三份投毒）| C-D2 |
| 5 | `ecef6b89` | 订正建议书 §5 的 s2/s3 动作项（实现注释**本来就对** ⇒ 三处均无需改）| 文档 |
| 6 | `4c6b3ea4` | **ADR-077 的 D4′ dated 订正**（architect 回合 · oracle 1 轮 REJECT → 3 BLOCK 修 → critic 1 轮 APPROVE_WITH_CONDITIONS · 无 BLOCKER）| 架构 |

## 1. 三个裁决（用户 2026-12-03 采纳）· 落地位置

| 项 | 裁决 | 落地路径 | 状态 |
|---|---|---|---|
| **C-B6 的 Q1** | **①′** = full 线采用 mini 2026-11-11 的装载语义裁决（`prog_addr` = **绝对字节地址** + SoC 侧按**同一张映射表**译码装载目标 ⇒ ⇒ 根端口面 **9 不变** ⇒ ⇒ **不触** ADR-077 D3）| 建议书 §1.6（落地路径）/ §1.5（破坏面）| ✅ 已采纳 ⇒ **C-B6 的 b1 批可开工** |
| **C-B7 的 Q1** | **①** = 接受边界（根端口面 **9 不变** + 命中侧哨兵闭环 + **DECERR 活性侧 liveness** · 码值/ID/rlast 归互连层）· **读法 = 「产物面判据的边界」** | 建议书 §2.5 | ✅ 已采纳 ⇒ **Q1 降级为 builder 的判据设计项** ⇒ p1 已闭 ⇒ p2 可开工 |
| **C-D3** | **A** = 原则先行 + 盘点后改（「**恰好一行**」落 `soc` 桶 · floor/ceiling 都钉死）| 建议书 §3.5 | ✅ 已采纳 + **D4′ 已落地**（`4c6b3ea4`）⇒ ⇒ **实现层 = 独立 change C-D3（未建）** |

## 2. 四个 change 的当前状态

| change | roadmap | task | 状态 | 下一步 |
|---|---|---|---|---|
| `rv32i-tcm-slave-cache-port-cleanup-2026-12` | C-B8 | 0/20 → **c1 已完成** | ✅ c1 已提交（`009014b6`）| **c2 批**（R2/R3 移除 + 移除登记 + 机械探针 + CHANGELOG + 锚点重算）⇒ ⇒ 公开 API 变更 ⇒ ⇒ 走「移除 / 改名登记」形态（design §3.5 先例）|
| `guard-ci-red-debt-2026-12` | C-D2 | 2/27 → **g1 已完成** | ✅ g1 已提交（`6650691a`）| **g2 批**（`verify_example_assertion_quality.sh` 对 raw string 稳健）⇒ ⇒ 或 g3（命名债）|
| `rv32i-full-interconnect-parity-2026-12` | C-B7 | 0/15 → **p1 已完成** | ✅ p1 已提交（`988c52ce`）| **p2 批**（产物面判据：双后端逐拍等价 + 手推期望 + 变异必红 + 两种形态）⇒ ⇒ 判据设计 = 非零哨兵 write → `lw` readback 闭环 + DECERR 活性侧 liveness（mini A8 同型）⇒ ⇒ **MUST NOT 新建同型库层用例** |
| `rv32i-full-l2-dram-2026-12` | C-B6 | 0/20 | ⏸ **Q1 已闭** ⇒ ⇒ **b1 批可开工** | **b1 批**（库层地址表扩段 + 窗口表扩段 · **零行为变化**）⇒ ⇒ 前置：**T0.2 / T0.3 须先定**（Q2/Q3 = L2 形态与参数；s2/s3 段序确认）⇒ ⇒ ⚠️ 中间态必须登记（s2/s3 在表里但仍 tie 0 ⇒ 路由但无响应，**不是** DECERR）|

## 3. 本轮的关键事实（**可复核 · 下轮直接用**）

### 3.1 C-B8 c1 的实测结论（⚠️ 纠正了立项时的因果描述）

- 缺陷的真实后果 = **写入静默丢失**（AXI 侧照样回 **B = OKAY** ⇒ 零报错零告警）
  ⇒ ⇒ **不是**立项文本写的「从口永久卡死」（实测：`w_fire` 仍在 AXI 层完成 ⇒ `w_active` 照常清零 ⇒ 后续事务可继续）
  ⇒ ⇒ 判据按「**写入是否生效**」（读回**非零**哨兵 `0xDEADBEEF`）立，**不**按「是否死锁」立。
- 三个判别点（两后端各红）：① 窗口内 `ar_ready` == 0（契约面）② 窗口读回 == 哨兵（读被推迟到写之后）
  ③ 写后读回 == 哨兵（写入生效）。
- 吞吐代价 = **2 拍**（写/读交替场景：AW→窗口读回完 = 修复前 4 拍 / 修复后 6 拍）⇒ ⚠️ 修复前的 4 拍
  是**以丢失写入为代价**的 ⇒ ⇒ 两者不可比。
- 零回归证据：全量 `ctest -LE perf` = **282/286**，4 条失败**全是 TIMEOUT**（`official_suite_g1/g2/g4` +
  `verif_history_primitives`）⇒ ⇒ **单跑 4/4 全绿**（231.9 / 164.8 / 168.3 / 211.8 s）⇒ ⇒ **等效 286/286**
  ⇒ ⇒ 失败原因 = 机器负载（load 8–23），**非回归**。

### 3.2 C-B7 p1 的三个必答项答案

1. **full 核 D 侧吃 DECERR 后 = 「继续」**（不是 trap）⇒ 证据：`DCacheSync` 的 `r_resp` / `b_resp`
   **全仓零读取点**（声明在 `d_cache_sync.h:108/129`）⇒ ⇒ DECERR 码值对核不可见 ⇒ ⇒ 无 trap；
   mini **A8** 先例同型（`tb_riscv_soc.cpp:421-454`：未映射地址的 `lw` 之后 `addi`/`jal` 全部退休
   ⇒ `writeback_count == 3`）⇒ ⇒ **移植的是形状，不是数字**。
2. **`tb_riscv_full_soc` 对未知 flag = fail-closed**（`tb_riscv_full_soc.cpp:234-238`：验证模式对
   **任何**未知参数 `exit 2` + FATAL）⇒ ⇒ **不是**建议书 §3.2 担心的「静默吞掉 ⇒ 假绿」
   ⇒ ⇒ ④″ 落到该 TB ⇒ ⇒ **判红** ⇒ ⇒ C-D3 的实现层 MUST 先让 full TB 实现 `--check-products`
   （mini 的 `tb_riscv_soc` 已实现）或改 ④″ 的口径。
3. **哨兵 MUST 非零** + `store_count` / `writeback_count` **只能作辅助**（事件源 = 核提交脉冲 +
   D-L1 write-through 不等写响应 ⇒ ⇒ **对路由盲**）。

### 3.3 C-D2 g1 的实测

- 旧实现空转机理 = 锚点解析只认标量（`grep -oE "^[-*] ${key}: [0-9]+"`）⇒ ⇒ 分组形态下五锚点全
  「没有该锚点 ⇒ 跳过」⇒ ⇒ `drift` 恒 0 ⇒ ⇒ **以绿退出** ⇒ ⇒ 假绿。
- 修后 `--check` **真比较**：297 / 87 / 73 / 339 / 32 全 ✓；`--self-test` 三份投毒
  （分组 `lib` +1 / 锚点行缺失 / 分组串非法）**各自必红** + 基线绿 ✓（⚠️ 自证慢：慢工具
  `verify_example_test_wiring.sh` ⇒ 4 次 ⇒ 实测 40 min ⇒ ⇒ 加了 `ANCHOR_ACTUALS_CACHE` 钩子
  ⇒ ⇒ **只由 `--self-test` 使用** ⇒ ⇒ 生产路径逐字不变）。

### 3.4 三个已核实的「事实订正」

- **s2/s3 归属**：实现 `full_soc_interconnect_map.h` 的 w2/w3 注释**本来就是** `s2 = L2` / `s3 = DRAM`
  ⇒ ⇒ 实现 / roadmap / design.md §2 **三处本来就一致** ⇒ ⇒ 建议书 §5 dated 段的「改实现的注释」
  **动作项不成立**（`ecef6b89` 已订正）⇒ ⇒ C-B6 的绑定 = **w2 (0xF000_0000) ↔ s2 = L2** ·
  **w3 (0xF001_0000) ↔ s3 = DRAM**。
- **`verilator-rv32i-e2e:185` 的 `prog_*` 条款 = mini 线专属**（上下文 = `Rv32iPipelineTop` 装配
  `InstrTCM`/`DataTCM`）⇒ ⇒ **非两线通用** ⇒ ⇒ ①′ 的 spec delta 面**不加**该条 ⇒ ⇒ 与 full 线的
  `prog_*` 语义变更**无碰撞** ⇒ ⇒ ⚠️ 该 spec 的 `:157/:184/:200` 仍写**旧路径**
  `examples/riscv-mini/src/rv32i_pipeline_top.h`（已改名 `rv32i_core_top.h`）⇒ ⇒ **陈旧引用**
  ⇒ ⇒ 范围外既有漂移，**只登记不改**。
- **`verify_port_naming.sh` 的预存红 = 78 条**（不是立项文本写的 5 条）⇒ ⇒ 全部来自 full 线流水线头
  （`rv32i_full_pipeline.h` / `full_if_stage.h` / `if_stage.h`）⇒ ⇒ **别的 change 的债**
  ⇒ ⇒ 本轮只登记了本批触及的 `tcm_axi_slave.h::rst_n`（79 → 78）⇒ ⇒ **不顺手清理**。

## 4. 架构面本轮产出（ADR-077 的 D4′）

- **规则**：`kind` 的产品类型语义 MUST 可查 ⇒ ⇒ 每个 SoC 层产品 MUST 在 `soc` 桶**恰好一行**
  （floor + ceiling 同时钉死；**不是**「至少一行」）。
- **解释权**（承认「桶名本身是形态负载」的张力）：**成员资格** = 本 addendum 的 SoC 级根枚举
  （`AxiSocTop`〔ADR-073〕· `Rv32iSocTop`〔D1〕· `Rv32iFullSocTop`〔S4c-3a〕）⇒ ⇒ **MUST NOT** 由
  `kind` 列判定（否则 floor 同义反复 ⇒ 恒真 ⇒ 规则失效）；**行数计数** = `kind` 列；
  **产品 → 发射器**映射 = `component` 列分组取 `emitter` 列（hier 行的 `target` 是合成标识 ⇒ 不参与）。
- **审稿**：oracle 1 轮 **REJECT**（3 BLOCK：floor 同义反复 / 双权威冲突 / 引用悬空 ⇒ 逐条修）
  → critic 1 轮 **APPROVE_WITH_CONDITIONS · 无 BLOCKER**（3 SHOULD_FIX + 4 NIT 同批修）
  ⇒ ⇒ 记录 = `.rddf/reviews/ADR-077-D4prime-kind-bucket-floor-ceiling.md`（ADR 正文只留指针）。
- ⚠️ **V-D4′-1 在 C-D3 落地前对 full 线「预期为红」**（`Rv32iFullSocTop` 当前 0 行 `soc`）
  ⇒ ⇒ 这是规则**有判别力**的证据 ⇒ ⇒ **不是**误报 ⇒ ⇒ C-D3 的 AC MUST 含「V-D4′-1 转绿」。
- ⚠️ D4′ 的 V 项**不进 CI 门**（C-D3 前）⇒ ⇒ 窗口期的执法 = 人工核对 + C-D3 验收（判据的命令形态
  已写进 ADR）⇒ ⇒ **窗口有界**（roadmap 已登记 C-D3 两行 + D4′ 是 C-D3 的启动前置）。

## 5. 下一轮的候选顺序（按依赖）

1. **C-B8 c2**（R2/R3 移除 + 移除登记 + 机械探针 + 锚点重算 + CHANGELOG）⇒ ⇒ 独立 ⇒ ⇒ 可直接开工。
2. **C-D2 g2**（raw string 稳健）⇒ ⇒ 独立 ⇒ ⇒ 可直接开工。
3. **C-B6 b1**（表扩段 · 零行为变化）⇒ ⇒ **前置**：T0.2 / T0.3 定案（Q2/Q3 = L2 形态与参数；
   s2/s3 段序确认）。
4. **C-B7 p2**（产物面判据）⇒ ⇒ 判据设计 = 非零哨兵闭环 + DECERR 活性侧 liveness + 两种形态
   ⇒ ⇒ 同批加 `verilator_e2e` 标签 ⇒ ⇒ p3 重算 `VERILATOR_E2E_TOTAL`。
5. **C-D3**（实现层）⇒ ⇒ **前置 = D4′ 已落地 ✓** ⇒ ⇒ 盘点三桶消费面 + 三个必答项 ⇒ ⇒ 一次性改
   登记面 + 三锚点 + 护栏期望 ⇒ ⇒ 投毒自证。

## 6. 本轮的机器纪律（**下轮照做**）

- 改 `include/**` / `src/**` ⇒ ⇒ **全量重建**再跑 ctest（ctest 不会自动重建 ⇒ ⇒ 旧二进制假绿）。
- **期望值 MUST 手推**（禁抄仿真输出）；「两后端一致」**不是**正确性证据。
- 变异：先确认**可编译** ⇒ ⇒ 跑判据 ⇒ ⇒ 还原 ⇒ ⇒ **重建** ⇒ ⇒ 复绿；**无效变异如实登记**。
- ⚠️ **本机 4 核 · load 常在 8–23** ⇒ ⇒ **计时类证据不可信** ⇒ ⇒ 单跑复核超时用例 ⇒ ⇒ 判定只认正确性。
  ⇒ ⇒ 全量 `ctest -LE perf` 单次实测 ≈ **48 min**（load 高时更久）⇒ ⇒ **必须**后台跑 + 放宽超时。
- `git add` **逐条显式路径**（禁 `git add -A`）；`git commit` **单独成一次 shell 调用**
  （禁 `cd … &&` 前缀 / 合段 ⇒ ⇒ 工具层 commit-gate 会拒）。
- 测试文件注释里**不得**提及带 `rst_n` 的组件类名（`verify_rst_n_wiring` 按**文本提及**判定）。
- ⚠️ **CHANGELOG.md 是单文件** ⇒ ⇒ 多个 change 的条目**无法分批提交** ⇒ ⇒ 做法：临时摘出他批条目 ⇒ ⇒
  先提交本批 ⇒ ⇒ 再摘回（见本轮 `009014b6` / `6650691a` 的做法）。
