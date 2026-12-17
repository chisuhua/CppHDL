# stream-dma-boot-program-diff-2026-12

**ac_sharing**: full
**source_improvement**: stream-dma-boot-program-diff-2026-12
**siblings**: []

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

## What Changes

**In Scope**:

- 在 **stream full SoC** 上跑与 legacy **同一段固件**的 DMA boot 链 ⇒ ⇒ 差分。
- **抽头**：把 `level1_firmware()` / `level2_image()` / `load_firmware()` 抽到**共享头**
    （如 `examples/riscv-full-soc/tests/dma_boot_program.h`）⇒ legacy 测试只改 `#include` ⇒
    ⇒ **断言与期望值逐字不变**（negative control）。
- **扩 `run<Top>()`**：当前 `std::make_unique<ch::ch_device<Top>>()` **不传 ctor 参数**
    ⇒ ⇒ **无法给 DMA 源存储器装初值** ⇒ ⇒ 必须扩 `run`（传 `src_init` 等初值包）。
- **语料**：boot 语料进 `examples/stream-full-soc/tests/stream_corpus.h`（既有语料载体）。
- **判据**：同程序差分（观测矩阵）+ 装载一致性 + 周期预算 + 条件控制流证据。

**Out of Scope**:

- DMA 引擎内部实现（`include/axi4/axi_dma.h` 一律不改）。
- **SV TB 层**：装载 = `prog_*` + `src_init` 构造参数，**两线同构** ⇒ 差分**不在** SV TB 层
    （初版把「SV TB 自带装载」写进 Out Scope 是**判据载体误解**，已删）。
- 扁平 / 层次化两形态的分别判定（本项只跑**默认形态**）。
- legacy 线的**行为与断言**：MUST 逐字不变（**允许** program 抽头 —— 仅此一项改动）。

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

## 用户可见变更

- 无公开 API / 产品行为变更：仅补 DMA boot 同程序差分判据（抽共享 program 头 · `run<Top>()` 扩
  初值参数 · 同文件新增 `TEST_CASE`）；legacy 行为与断言逐字不变。

