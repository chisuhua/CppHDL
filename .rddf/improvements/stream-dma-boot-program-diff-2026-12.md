---
name: stream-dma-boot-program-diff-2026-12
priority: P2
source: >-
  change `stream-interface-hw-and-soc-2026-12`（2026-12-11 归档）b6.5 剩余 ②（用户 2026-12-11 裁决**分期**）
  —— **DMA boot 这一条链**的**同程序**差分（stream 线 vs legacy 线）。
  ⚠️ 真目的 = **同一份固件在 stream 线整机跑通**（= 替换 legacy 的前置条件）⇒ DMA boot 只是载体。
phase: phase-6
category: axi4
type: feature
状态: "✅ **已完成并归档**（2026-12-15 归档） · 原记录：approved（planner 2026-12-14 · 原记录：draft）"
状态依据: >-
  planner 开工复核（2026-12-14）：metis 第 1 轮 22 条已逐条处置（§metis 结论）·
  本轮修正两处**不可机判**判据 —— ① 含轮询的 boot 链其 `writeback_count` 随轮询轮数漂移
  （legacy 同链判据即只取下界：`test_dma_boot.cpp:34` / `kMinWritebacks` :106-107）⇒ 终值等式
  收敛为 `store_count` 逐值相等 + `writeback_count` 逐腿下界；② 「首次轮询 not-done」
  根端口不可观测 ⇒ 改为可观测的「轮询至少完整一轮」下界。条件控制流证据改由
  **`store_count`** 承担（确定性），不再用 `writeback_count` 11 vs 10（那只适用于无轮询程序）。
  批准登记 = `.rddf/improvement-approved.md`（已批准提案表）。
created_at: 2026-12-12
evidence: unmeasured
---

# Improvement: stream 线补 **DMA boot 链**的同程序差分（与 legacy 同固件对照）

**主题**: stream-bus 产品线并行轨（ADR-088 · FullAdapter · stream SoC · golden 差分）
- **关联 ADR**: ADR-088 D5（SoC 级契约 / golden 差分）· 上游 change 的 A7
- **上游 change**: `stream-interface-hw-and-soc-2026-12`（已归档 2026-12-11 · b6.5 ② 分期）

> ⚠️ **本稿的初版口径已被 metis 复核推翻**（2026-12-12）：初版写「stream 线**没有**程序级差分」
> ⇒ **不准确** —— 既有 `examples/stream-full-soc/tests/test_stream_full_diff.cpp` 已是
> **程序级双线差分**（判据形态 = **观测矩阵 · 非逐拍** · J1–J4）。
> ⇒ ⇒ 本项的缺口 = **「DMA boot 这一条链」缺同程序差分**，不是「程序级差分」缺位。
> ⇒ ⇒ 初版的「逐拍差分 + 有界差」形态与既有口径冲突且自相矛盾（两线 DMAR 数据面不同 ⇒
> 到达拍必然不同）⇒ ⇒ 已改为**观测矩阵**口径。

## 架构依据

- **既有载体（可直接扩展）**：`examples/stream-full-soc/tests/test_stream_full_diff.cpp`
  · 判据形态 = **观测矩阵 · 非逐拍**（文件头第 3 行明写）
  · `run(WordFn word, std::vector<uint32_t> *dtcm_dump, max_cycles)`（模板吃两侧 io）
  · 观测面 = `store_count` / `writeback_count` / `line_id` / `load_clean` / `monotonic`
  · 既有判据 J1（终值逐值等 + line_id 身份差）· J2（writeback 11）· J3（AW 地址序列 + W 数据）· J4（stream 侧 DECERR 活性）
- **legacy 侧已有的同链判据**：`examples/riscv-full-soc/tests/test_dma_boot.cpp`
  · 一条链 = 一级固件经 I-TCM 装载 → 经 **MMIO** 写 DMA 4 个字（SRC / DST / LENGTH / CTRL.start）
    → DMA 搬 16 字节到 I-TCM 的 `0x100` → 轮询 `STATUS.done` → `jal` 到 `0x100`
    → 二级镜像执行 1 条 `sw` ⇒ `store_count` **+1**（`store_count` 是**承重**判据 ⇒ MMIO 写也计数）
  · 固件与装载在**该文件的匿名 namespace** 内：`level1_firmware()`（:135）· `level2_image()`（:168）·
    `load_firmware()`（:180）⇒ ⇒ **复用必然要抽头**（初版「复用而非复制」与「legacy 线任何改动
    不可改」不可同时满足 ⇒ 已改为「**允许抽头，断言与期望逐字不变**」）。
- **两线同构性（实测）**：
  · `prog_addr` = **绝对字节地址**（`examples/stream-full-soc/src/stream_full_soc_top.h:44-46`
    与 `examples/riscv-full-soc/src/rv32i_full_soc_top.h:105-107` 同语义）
  · 构造签名同构 = `(parent, name, itcm_init, dtcm_init, src_init, dram_init)`
    （`stream_full_soc_top.h:51-59`）⇒ ⇒ **第 5 个参数 = `src` 镜像**（⚠️ 位置错 ⇒ 二级镜像缺失
    ⇒ 程序跑 traps ⇒ `store_count=4`，**红但归因误导** ⇒ 判据须显式校验装载成功）
  · ⚠️ **DMA `SRC` 是私有源存储器的本地字索引**（`stream_full_soc_top.h` 的 `SRC` 取
    `bits<kTcmAddrWidth-1,0>`）⇒ **不是全局地址** ⇒ 程序里 `SRC=0` 在两线都成立 ⇒
    ⇒ 读代码者 MUST NOT 误以为它走全局映射（登记在 §边界情况）。
- **缺口判定（可判定）**：A7 原文**未点名**程序级差分；其核心判据（轮询下界）已由 v7C 覆盖并 PASS
  ⇒ ⇒ 本项是**增强项**（把「整机跑通」放进真实固件上下文），不是 AC 缺口 ⇒ 用户 2026-12-11 裁决**分期**。

## 范围

- **In Scope**:
  - 在 **stream full SoC** 上跑与 legacy **同一段固件**的 DMA boot 链 ⇒ ⇒ 差分。
  - **抽头**：把 `level1_firmware()` / `level2_image()` / `load_firmware()` 抽到**共享头**
    （如 `examples/riscv-full-soc/tests/dma_boot_program.h`）⇒ legacy 测试只改 `#include` ⇒
    ⇒ **断言与期望值逐字不变**（negative control）。
  - **扩 `run<Top>()`**：当前 `std::make_unique<ch::ch_device<Top>>()` **不传 ctor 参数**
    ⇒ ⇒ **无法给 DMA 源存储器装初值** ⇒ ⇒ 必须扩 `run`（传 `src_init` 等初值包）。
  - **语料**：boot 语料进 `examples/stream-full-soc/tests/stream_corpus.h`（既有语料载体）。
  - **判据**：同程序差分（观测矩阵）+ 装载一致性 + 周期预算 + 条件控制流证据。
- **Out Scope**:
  - DMA 引擎内部实现（`include/axi4/axi_dma.h` 一律不改）。
  - **SV TB 层**：装载 = `prog_*` + `src_init` 构造参数，**两线同构** ⇒ 差分**不在** SV TB 层
    （初版把「SV TB 自带装载」写进 Out Scope 是**判据载体误解**，已删）。
  - 扁平 / 层次化两形态的分别判定（本项只跑**默认形态**）。
  - legacy 线的**行为与断言**：MUST 逐字不变（**允许** program 抽头 —— 仅此一项改动）。

## Why

- **现状**：stream 线能证明「MMIO 能路由到 DMA 寄存器」（v7B）与「每次轮询 ≥ 2 拍」（v7C），
  也能证明「一段固件在两线跑出相同终值」（J1–J4）⇒ ⇒ **唯独 DMA boot 这一条链没有差分** ⇒
  ⇒ 「boot 链在 stream 线整机跑通」这件事**没被证过**。
- **真目的（比初版更宽）**：要证的是「**同一份固件**在 stream 线**整机跑通**」⇒ DMA boot
  只是**载体** ⇒ ⇒ 因此**二进制 / 装载接口的 drop-in 性**本身也是判据：
  ① 同一段程序字（不是「两份看起来一样的」）② 同一 `prog_*` 语义（绝对字节地址）
  ③ 同一 `src_init` 初值供给路径 ⇒ ⇒ 「替换 legacy」的前置条件才成立。
- **为什么不是 P1**：核心判据（轮询下界）已被 v7C 覆盖 ⇒ 属覆盖面补齐 ⇒ 与
  「层次化 bundle 接口裁决」（P1 · 产物不可用）不同档。

## What Changes

1. **同程序差分（观测矩阵 · 非逐拍）**：**同一 `word(i)` 谓词**跑两腿 ⇒
   ① **终值等式**：`store_count` **逐值相等**且 == 手推常量（确定性：轮询循环无 store）·
      `writeback_count` **逐腿取手推下界**（⚠️ **不判逐值相等** —— 轮询轮数由 DMA 完成时刻决定
      ⇒ 不可预定；legacy 同链判据即如此：`test_dma_boot.cpp:34` / `kMinWritebacks` :106-107）
   ② `load_clean` / `monotonic` 两腿**同真值**
   ③ **条件控制流证据（用 `store_count`）**：**同一 level1** + **两个 level2 变体**
      （命中 / 不命中 ⇒ `bne` 决定是否执行一条 `sw`）⇒ ⇒ 每条腿内 `store_count` 两变体差 **1**，
      且**两腿的该差值相等**（`store_count` 不含轮询事件 ⇒ 确定性；**不复用** `stream_corpus.h`
      的 `wb 11 vs 10` —— 那属于**无轮询**程序）⇒ ⇒ ⚠️ **不改** legacy 的原 `level2_image()`；
      变体只进共享头 / 差分测试（legacy 测试仍调原名 ⇒ 断言与期望逐字不变）
   ④ `dtcm_dump` 逐字节相等（**可选加强**：`run()` 已有该出参，当前调用点丢弃 ⇒ 接上即可）
   ⇒ ⇒ ⚠️ **不采用「逐拍差分」**（两线 DMAR 数据面不同 ⇒ 到达拍必然不同 ⇒ 逐拍比 + 有界差
   自相矛盾）⇒ ⇒ **不采用「done 到达拍有界差」**（初版措辞**不可机判**：有界没界、「有解释」
   是人的判断）⇒ ⇒ 改用既有口径：**手推 `max_cycles` 上界 + `tail_cycle` 稳定 + 上述终值判据**。
2. **轮询「至少完整一轮」的可判别形态**：判据 = `writeback_count` **≥ 手推下界**（一级
   `x5..x9` 5 次 + 一轮 `lw`/`andi` 2 次 = **7**，沿用 legacy 口径）—— 循环被跳过 ⇒ 只剩 5 ⇒ 红。
   ⚠️ **不判「首次轮询观察到 done == 0」**：`done` 不是根端口 ⇒ **不可观测**（初稿的该条
   无法机判，已删）；也不复用 v7C 的「≥2 拍」数字（对缺陷零判别力）。
3. **抽头**：程序与装载抽到共享头；legacy 测试只改 `#include` ⇒ ⇒ **断言与期望逐字不变**。
4. **扩 `run<Top>()`**：支持传初值包（当前**不传** ctor 参数 ⇒ 无法装 `src_init`）。
5. **判据落点**：**同文件** `examples/stream-full-soc/tests/test_stream_full_diff.cpp`
   新增 `TEST_CASE` + `stream_corpus.h` 增 boot 语料 ⇒ ⇒ **不新增源文件** ⇒ ⇒
   `CTEST_TOTAL` / `EXAMPLES_TEST_SOURCES` **均不变**（⚠️ 若改判新增源文件 ⇒
   `EXAMPLES_TEST_SOURCES` riscv-full 12→13 + CMake + `CTEST_TOTAL` ⇒ **二选一，本项选前者**）。

## Acceptance

- [ ] **同程序机械证明**：两腿用**同一个** `word(i)` 谓词 / 同一个 `constexpr` 程序数组
      （⚠️ 「同一段固件」不能只是注释 ⇒ 判据 = 两腿引用**同一符号**）。
- [ ] **装载一致性**：两腿 `load_clean` 同真值 + `src_init` 初值**确实**装入
      （⚠️ ctor 第 5 个参数 = `src` 镜像 ⇒ 位置错 ⇒ 归因误导 ⇒ 判据须显式校验）。
- [ ] **终值等式**：`store_count` **逐值相等**且 == 手推常量；`writeback_count` **逐腿 ≥ 手推下界**
      （⚠️ **不判** `writeback_count` 逐值相等 —— 轮询轮数不可预定，见 §What Changes ①）。
- [ ] **条件控制流证据**：同一 level1 + 两个 level2 变体（`bne` 命中 / 不命中）⇒ 每条腿的
      **`store_count` 差 1**，且**两腿差值相等**（手推）⇒ ⇒ 「固件真的跑了预期的分支」可证
      （不是「跑完了」）· ⚠️ legacy 原 `level2_image()` 不改（变体只在共享头 / 差分测试里）。
- [ ] **周期预算**：手推 `max_cycles` 上界（⚠️ 默认 `e2e::kCycles`（300）**不够** ——
      legacy boot 用 500/400 ⇒ stream 线 MMIO 每次 ≥2 拍 + DMA 写走共口 mux ⇒ 总拍数更高）
      + **`tail_cycle` 稳定**判据（`done` 到达拍不可预定 ⇒ MUST 用稳定窗口，不得用「到达拍 == N」）。
- [ ] **轮询至少完整一轮**：`writeback_count` ≥ 手推下界（7 = 一级 5 + 一轮 2；循环被跳过 ⇒ 5 ⇒ 红）。
      ⚠️ **不要求**「首次轮询观测到 done == 0」（`done` 非根端口 ⇒ 不可观测）。
- [ ] **negative control**：legacy 侧抽头后**行为与断言逐字不变**（`store_count` 期望值 /
      `writeback_count` 下界 7 / 断言集合**逐字**不变 ⇒ 抽头不得改期望）。
- [ ] **手推期望**：所有期望值**手推**（禁抄仿真输出）⇒ 期望表与断言分离。
- [ ] **变异自证**：**在程序侧**变异（改 `jal` 目标 / `LENGTH` / `DST` / `bne` 目标）⇒
      判据 MUST 变红 ⇒ 还原后复绿（⚠️ 还原源码 MUST **重建**）。
      ⚠️ 优先**程序侧**变异（避免改库层 ⇒ 无需重建库）。
- [ ] **不回归**：既有 J1–J4 + D1–D5 + v7A/B/C 零回归；`ctest -L base` 全绿。
- [ ] **锚点**：**不变**（同文件新增 `TEST_CASE` ⇒ `CTEST_TOTAL` / `EXAMPLES_TEST_SOURCES` 不变）。

## Capabilities

- **既有 capability 扩面**：`stream-bus-product-line` —— A7 从「轮询下界」扩到
  「**DMA boot 链的同程序差分**」（**不改** A7 原文，只增判据面）。
- **不新增 capability**：只补判据，不引入新的对外能力面。

## Impact

- **影响面**：**测试侧为主**（不改库层 ⇒ 无产品行为风险）；改动 = 共享头抽取（legacy 只改 include）
  + `run<Top>()` 扩初值参数 + 同文件新增 `TEST_CASE`。
- **风险**：低。① 抽头若改了 legacy 期望 ⇒ 基准被污染 ⇒ ⇒ **negative control** 专门堵这一格；
  ② `max_cycles` 若沿用默认 300 ⇒ 可能假红（⇒ 判据里写死手推上界）。
- **收益**：① 「同一份固件在 stream 线整机跑通」被证 ⇒ 「替换 legacy」的前置条件推进一格
  ② 两线的**能力差距**从「产品面」下沉到「程序级」的可观测对照
  ③ 装载接口的 **drop-in 性**（`prog_*` 绝对地址 + `src_init`）成为**显式判据**而非假设。
- **不做会怎样**：stream 线永远只能证明「零件可用」，证不了「**这条链**整机可用」⇒
  替换 legacy 的前置条件长期缺一块。

## 边界情况（登记 · 实施时逐条核对）

- **DMA `SRC` = 私有源存储器的本地字索引**（**非全局地址**）⇒ 读代码者易误解 ⇒ 判据注释 MUST 写明。
- **`src_init` 是 ctor 第 5 个参数** ⇒ 位置错 ⇒ 二级镜像缺失 ⇒ `store_count=4`（红但归因误导）。
- **地址段差异**：legacy `kReserved` = 挂死 · stream = DECERR ⇒ boot 程序**不访问**该段 ⇒
  ⇒ 若将来扩展语料 MUST 显式排除该段（否则差分因「挂死 vs DECERR」而红，归因误导）。
- **两腿同进程**：2× `ch_device`（各自组件树 + 各自 context）在同一 `TEST_CASE` 内可行
  ⇒ 耗时翻倍（该 target 的 `TIMEOUT 1800` 尚可）。
- **`checks` 数字口径**：mini 线 / 产品线的 `checks` 数量不同 ⇒ 差分判据 MUST NOT 复用错口径。
- **`tail_cycle` 稳定 ≠ 到达拍确定**：`done` 到达拍不可预定 ⇒ MUST 用稳定窗口判据。

## metis 结论

> **planner 的固定审查者** = `metis`（新建 improvement ⇒ 1 轮）⇒ 下表**逐条**应答
> （每条要么已落进本草案，要么写明「不采 + 理由」）⇒ ⇒ **无一条「只列不改」**。
> ⚠️ **本轮 metis 的最重要产出 = 推翻本稿初版的两个前提**（见 #13 / #20）⇒ ⇒ 本稿已重写。

### metis 第 1 轮处置记录（2026-12-12 · 22 条 finding 全处置）

> ⚠️ **本轮 metis 的最重要产出 = 推翻本稿初版的两个前提**：
> ① 「stream 线**没有**程序级差分」⇒ **不准确**（既有 `test_stream_full_diff.cpp` 已是程序级双线差分）
> ② 「逐拍差分 + 有界差」⇒ **自相矛盾且不可机判**（两线 DMAR 数据面不同 ⇒ 到达拍必然不同）。

| # | finding（metis） | 处置 |
|---|---|---|
| 13 | **P0** 删掉「逐拍差分」与「有界差」⇒ 改「**同程序差分（观测矩阵 · 非逐拍）**」：同一 `word(i)` 谓词跑两腿 ⇒ 终值等式 + `tail_cycle` 稳定 + 手推 `max_cycles` 上界 | **采**：What Changes 第 1 条整体重写 + 头部提示；已核对既有载体 `test_stream_full_diff.cpp` 的文件头第 3 行明写「判据形态（观测矩阵 · 非逐拍）」⇒ 与既有口径对齐 |
| 14 | **P0** 「搬运目标内存内容逐字节相等」**不可观测** ⇒ 改条件控制流证据（`bne` 跳过多一条写回 ⇒ `writeback_count` 11 vs 10） | **采（并纠正 metis 的一处事实）**：实测 `run(WordFn, std::vector<uint32_t> *dtcm_dump, max_cycles)` **有** `dtcm_dump` 出参 ⇒ 「不可观测」不成立（是**当前调用点丢弃**）⇒ ⇒ 处置 = 主判据改**条件控制流证据**（`bne` 范式 · `stream_corpus.h:38-50` 的 bne 表）+ **逐字节相等**保留为**可选加强**（接上出参即可）|
| 15 | **P0** 「复用而非复制」与「legacy 线任何改动」不可同时满足 ⇒ 裁定：抽共享头 + legacy 只改 `#include` + **断言与期望逐字不变** | **采**：What Changes 第 3 条 + Out Scope 改为「legacy 线的**行为与断言** MUST 逐字不变（**允许** program 抽头 —— 仅此一项改动）」；已核对 `level1_firmware()`(:135) / `level2_image()`(:168) / `load_firmware()`(:180) 确在 legacy 文件内 ⇒ 抽头是**唯一可行**路径 |
| 16 | **P0** 判据落点改**扩展既有载体**（`test_stream_full_diff.cpp` + `stream_corpus.h`），并扩 `run<Top>()` 支持构造初值（当前不传 ctor 参数） | **采**：已改；**实测确认** `run()` 内 `std::make_unique<ch::ch_device<Top>>()` **不传 ctor 参数** ⇒ ⇒ 无法给 `src_init` 装初值 ⇒ ⇒ 扩 `run` 是**必需**项，已写进 In Scope |
| 17 | **P1** 锚点口径二选一（新增源文件 ⇒ `EXAMPLES_TEST_SOURCES` riscv-full 12→13 + `CTEST_TOTAL`；同文件 ⇒ 均不变） | **采**：**写死为前者之外** —— 本项选「**同文件新增 `TEST_CASE`**」⇒ ⇒ `CTEST_TOTAL` / `EXAMPLES_TEST_SOURCES` **均不变**；并在 What Changes 第 5 条写明「若改判新增源文件 ⇒ 二选一」|
| 18 | **P1** 「轮询下界 ≥ v7C」是**同义反复**（零判别力）⇒ 改「首次轮询 MUST 观测到 not-done」+「循环至少完整一轮」 | **采**：What Changes 第 2 条重写 + 明确**不复用** v7C 的数字口径 |
| 19 | **P1** 删「stream 线 SV TB 自带装载」句（与本题无关，差分不在 SV TB 层）+ 补「DMA `SRC` = 私有源存储器的**本地索引**（非全局地址）」 | **采**：Out Scope 已改 + 架构依据 + 边界情况节各登记一条；**已核对** `stream_full_soc_top.h:51-59` 的 ctor 签名与 `prog_addr` 绝对字节地址语义 |
| 20 | **P1** 「现状：没有程序级差分」**不准确** ⇒ 缺口 = **DMA boot 这一条链** | **采**：头部提示 + 架构依据改写（既有 J1–J4 已是程序级双线差分 ⇒ 本项只补 DMA boot 链）|
| 21 | **P2** Acceptance 增 ① 同程序**机械证明** ② 周期预算（`max_cycles` + `tail_cycle`）③ legacy 抽头后**零行为变化**（negative control） | **采**：三条新增 Acceptance；`max_cycles` 已写明**默认 300 不够**（legacy boot 用 500/400）⇒ 须手推上界 |
| 22 | **P2** 变异自证改到**程序侧**（改 `jal` 目标 / `LENGTH` / `DST`），避免改库层 | **采**：已改 + 注明「优先程序侧（避免改库 ⇒ 无需重建库）」+ 仍保留「还原源码 MUST 重建」|
| 隐藏意图 | 真目的 = 「**同一份固件在 stream 线整机跑通**」（替换 legacy 的前置条件）⇒ DMA boot 只是载体 ⇒ 漏了「二进制 / 装载接口的 **drop-in 性**」 | **采**：Why 段重写 + 新增 drop-in 三条（同程序字 / 同 `prog_*` 语义 / 同 `src_init` 供给路径）⇒ ⇒ 且 In Scope 含「扩 `run<Top>()`」正是 drop-in 性的载体 |
| 边界 1 | `SRC` 是**本地索引**（读者易误解） | **采**：边界情况节第 1 条|
| 边界 2 | `src_init` 参数位置（两侧 ctor 第 5 参 = src 镜像）⇒ 位置错 ⇒ 归因误导 | **采**：边界情况节第 2 条 + Acceptance「装载一致性」条 |
| 边界 3 | 地址段差异（legacy `kReserved` 挂死 vs stream DECERR）⇒ 扩展语料须显式排除 | **采**：边界情况节第 3 条|
| 边界 4 | 两腿同进程可行但耗时翻倍 | **采**：边界情况节第 4 条（并记 `TIMEOUT 1800` 尚可）|
| 边界 5 | `checks` 数字口径（mini 线 / 产品线不同） | **采**：边界情况节第 5 条|
| 边界 6 | `tail_cycle` 稳定 ≠ 到达拍确定 | **采**：边界情况节第 6 条 + Acceptance「周期预算」条 |

> ⚠️ **2026-12-14 planner 开工复核订正（#14 / #18 的执行形态）**：
> metis #14 给的「`writeback_count` **11 vs 10**」与 #18 的「首次轮询 not-done」在本链**不可机判**：
> · **#14**：`11 vs 10` 成立的前提是「程序无轮询」（`stream_corpus.h` 的 P2 正是无轮询语料）。
>   DMA boot 链含轮询循环 ⇒ `writeback_count` 随**轮询轮数**变化，而轮数由 DMA 完成时刻决定
>   ⇒ legacy 同链判据也只取下界（`test_dma_boot.cpp:34` · `kMinWritebacks` :106-107）
>   ⇒ ⇒ 条件控制流证据改用 **`store_count`**（轮询无 store ⇒ 确定性），判「执行 / 跳过两形态差 1」。
> · **#18**：`done` 不是根端口 ⇒ 根端口面**不可观测** ⇒ 改为「轮询至少完整一轮」的
>   `writeback_count` 下界（跳过循环 ⇒ 只剩一级 5 次 ⇒ 红）。
> ⇒ ⇒ 两条均**保留 metis 的原意（证明分支真实执行 / 循环真实进入）**，只把**观测载体**
> 换成确定可观测的量；What Changes 与 Acceptance 已同步（本稿不再保留旧措辞）。
