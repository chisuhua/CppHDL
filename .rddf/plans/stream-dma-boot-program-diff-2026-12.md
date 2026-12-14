# stream-dma-boot-program-diff-2026-12 Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 在 stream full SoC 与 legacy full SoC 上跑**同一段 DMA boot 固件**，用确定性观测量证明「同一固件整机跑通」。

**Architecture:** 把 legacy 测试里的 `level1_firmware()` / `level2_image()` / `load_firmware()` 抽到共享头（legacy 断言/期望逐字不变）；扩 `run<Top>()` 支持构造初值（`src_init`）；新增一个差分 `TEST_CASE`：同一 level1 + 两个 level2 变体（`bne` 命中/不命中）⇒ 两线 `store_count` 逐值相等、变体差恒 1、`writeback_count` 取手推下界。

**Tech Stack:** C++23 · Catch2 · CppHDL 解释器 · legacy/stream full SoC 顶层。

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `examples/riscv-full-soc/tests/dma_boot_program.h` | **新建**：DMA boot 的 level1/level2/装载原语（从 legacy 测试逐字抽出）+ 两个 level2 分支变体 |
| `examples/riscv-full-soc/tests/test_dma_boot.cpp` | **修改**：删除本地程序定义，改为 `#include` 共享头；断言/期望逐字不变 |
| `examples/stream-full-soc/tests/test_stream_full_diff.cpp` | **修改**：`run<Top>()` 扩初值参数 + tail 观测；新增 J6 差分用例 |

### Tests

| File | Responsibility |
|---|---|
| `examples/riscv-full-soc/tests/test_dma_boot.cpp` | negative control：抽头后 legacy 5 / ≥7 / line_id 仍绿 |
| `examples/stream-full-soc/tests/test_stream_full_diff.cpp` | J6：两线同程序差分 + 条件控制流 + 轮询下界 |

---

### Task 1: 抽取共享 DMA boot 程序头（legacy negative control）

**Files:**
- Create: `examples/riscv-full-soc/tests/dma_boot_program.h`
- Modify: `examples/riscv-full-soc/tests/test_dma_boot.cpp:80-203`

- [ ] **Step 1: 记录 baseline（负对照基准）**

Run: `cmake --build build --target test_dma_boot -j$(nproc) && ./build/examples/riscv-full-soc/test_dma_boot`
Expected: PASS（抽出前 legacy 行为基线）。

- [ ] **Step 2: 先写编译期锚（会失败）**

在 `test_dma_boot.cpp` 顶部临时加入：
```cpp
#include "dma_boot_program.h"
static_assert(riscv_full_soc::dma_boot::kExpectStores == 5u);
```
Run: `cmake --build build --target test_dma_boot -j$(nproc)`
Expected: **编译失败**（`dma_boot_program.h` 不存在）。

- [ ] **Step 3: 建头并迁移**

新建 `dma_boot_program.h`（namespace `riscv_full_soc::dma_boot`），把下列符号**逐字**迁移：
`kDmaBase` / `kSrcBytes` / `kDstOffset` / `kDstItcm` / `kStoreDtcm` / `kLenBytes` /
`kL2StoreData` / `kFillWords` / `kCycles` / `kTailCycle` / `kExpectStores` / `kMinWritebacks` /
`ANDI` / `level1_firmware()` / `level2_image()` / `load_firmware()`。
再补两个**无状态**辅助：
```cpp
inline std::uint32_t level1_word(std::size_t i, std::uint32_t len_bytes = kLenBytes);
inline std::vector<std::uint32_t> level2_image_branch(bool match);   // Task 3 用
```
`level1_firmware` 增可选 `len_bytes`（默认 16 ⇒ legacy 调用不改）。
`test_dma_boot.cpp` 删除上述本地定义，改为 `#include "dma_boot_program.h"` +
`using namespace riscv_full_soc::dma_boot;`（匿名 namespace 内）⇒ 断言与期望**逐字不动**。

- [ ] **Step 4: 跑 negative control**

Run: `cmake --build build --target test_dma_boot -j$(nproc) && ./build/examples/riscv-full-soc/test_dma_boot`
Expected: PASS，`store_count=5`、`writeback_count>=7`、`line_id==2` 与抽头前逐字一致。

- [ ] **Step 5: 无回归自检**

Run: `bash scripts/verify_example_test_wiring.sh && bash scripts/verify_test_counts.sh`
Expected: PASS（无新增/删除测试源与 target ⇒ 锚点不变）。

---

### Task 2: 扩 `run<Top>()` 支持初值包 + tail 观测

**Files:**
- Modify: `examples/stream-full-soc/tests/test_stream_full_diff.cpp:36-76`

- [ ] **Step 1: 先写期望的新签名调用（会失败）**

在 J1 用例中临时加一行：
```cpp
auto probe = run<riscv_full_soc::Rv32iFullSocTop>(
    [](std::size_t i) { return riscv_full_soc::e2e::word(i); }, nullptr,
    riscv_full_soc::e2e::kCycles, {}, {}, {});
(void)probe;
```
Run: `cmake --build build --target test_stream_full_diff -j$(nproc)`
Expected: **编译失败**（`run` 只接受 3 个参数）。

- [ ] **Step 2: 扩 `Obs` 与 `run`**

- `Obs` 增 `std::uint64_t tail_stores = 0, tail_wbs = 0;`
- `run` 签名追加三个默认空初值：
```cpp
template <typename Top, class WordFn>
Obs run(WordFn word, std::vector<uint32_t> *dtcm_dump,
        std::size_t max_cycles = riscv_full_soc::e2e::kCycles,
        const std::vector<uint32_t> &itcm_init = {},
        const std::vector<uint32_t> &dtcm_init = {},
        const std::vector<uint32_t> &src_init = {}) {
    using Dev = ch::ch_device<Top, std::vector<uint32_t>,
                              std::vector<uint32_t>, std::vector<uint32_t>>;
    auto dev = std::make_unique<Dev>(std::vector<uint32_t>(itcm_init),
                                     std::vector<uint32_t>(dtcm_init),
                                     std::vector<uint32_t>(src_init));
```
- 循环里在 `c + 50 == max_cycles` 记录 `tail_stores/tail_wbs`（`max_cycles > 50` 时）。

- [ ] **Step 3: 跑既有 J1–J5（negative control）**

Run: `cmake --build build --target test_stream_full_diff -j$(nproc) && ./build/examples/stream-full-soc/test_stream_full_diff "[diff]"`
Expected: PASS（默认参数路径与改前完全等价）。

- [ ] **Step 4: 删除 Step 1 的临时探针**

Run: `grep -n "auto probe" examples/stream-full-soc/tests/test_stream_full_diff.cpp`
Expected: 0 命中（探针已删）。

- [ ] **Step 5: 复跑同一条命令**

Run: `cmake --build build --target test_stream_full_diff -j$(nproc) && ./build/examples/stream-full-soc/test_stream_full_diff "[diff]"`
Expected: PASS。

---

### Task 3: J6 —— DMA boot 同程序差分（命中 / 不命中两变体）

**Files:**
- Modify: `examples/riscv-full-soc/tests/dma_boot_program.h`（`level2_image_branch` + `level1_word`）
- Modify: `examples/stream-full-soc/tests/test_stream_full_diff.cpp`（新 `TEST_CASE`）

- [ ] **Step 1: 写失败测试（先定判据）**

新增 `TEST_CASE("stream diff J6: DMA boot same-program differential", "[stream][diff]")`：
- 两腿各跑 **match**（`level2_image_branch(true)`）与 **mismatch**（`false`），`src_init` = 变体，
  I-TCM 装载 = `level1_word`（LENGTH=20）。
- 断言（**手推常量**）：
  - `load_clean` 两腿同真；
  - match：`stores == 5` 且两腿相等；mismatch：`stores == 4` 且两腿相等；
  - 每条腿 `match.stores - mismatch.stores == 1`；
  - `wbs >= 9`（一级 5 + 一轮 2 + 二级 LUI/ADDI 2）；
  - `stores == tail_stores`（尾段稳定）；
  - `line_id`：legacy 2 / stream 3。

Run: `cmake --build build --target test_stream_full_diff -j$(nproc)`
Expected: **编译失败**（`level2_image_branch` / `level1_word` 未定义）。

- [ ] **Step 2: 实现变体（共享头）**

```cpp
inline std::uint32_t level1_word(std::size_t i, std::uint32_t len_bytes) {
    const auto p = level1_firmware(len_bytes);
    return i < p.size() ? p[i] : riscv::NOP;
}
inline std::vector<std::uint32_t> level2_image_branch(bool match) {
    std::vector<std::uint32_t> img(5, riscv::NOP);
    img[0] = riscv::LUI(12, kStoreDtcm >> 12);          // x12 = D-TCM 基
    img[1] = riscv::ADDI(13, 0, match ? 1 : 2);         // x13 == x9(=1) 或不等
    img[2] = riscv::BNE(13, 9, 8);                      // 不等 ⇒ 跳过 word 3
    img[3] = riscv::SW(9, 12, kDstOffset);              // 二级唯一 store
    img[4] = riscv::JAL(0, 0);
    return img;
}
```
`level1_firmware(len_bytes)` 把 `ADDI(8, 0, len_bytes)` 用于 LENGTH（默认 `kLenBytes`）。

- [ ] **Step 3: 跑 J6（先量周期）**

Run: `cmake --build build --target test_stream_full_diff -j$(nproc) && ./build/examples/stream-full-soc/test_stream_full_diff "[diff]" -s`
Expected: PASS；记录实际结束拍 ⇒ 把 `max_cycles` 定为「手推上界 + ≥2× 余量」（预期 ≤ 700）。
若 `stores == tail_stores` 失败 ⇒ 加预算（**不得**改为不判稳定）。

- [ ] **Step 4: 变异自证（3 条，全部在程序侧）**

1. `match` 的 `ADDI(13,0,1)` → `ADDI(13,0,2)` ⇒ `stores` 5→4 ⇒ **J6 红**。
2. `BNE(...,8)` → `BNE(...,4)` ⇒ 分支目标落到 `SW` 上 ⇒ **J6 红**。
3. 把 `src_init` 误传到 `dtcm_init` 位置 ⇒ 二级镜像缺失 ⇒ `stores==4` ⇒ **J6 红**。
每条：重建 → 跑 → 确认红 → 还原 → **重建** → 复绿（二进制也是状态）。

Run: `cmake --build build --target test_stream_full_diff -j$(nproc) && ./build/examples/stream-full-soc/test_stream_full_diff "[diff]"`

- [ ] **Step 5: 复跑 J1–J6 全绿**

Run: `./build/examples/stream-full-soc/test_stream_full_diff`
Expected: PASS（J1–J6 全部）。

---

### Task 4: 回归 / 锚点 / 文档收口

**Files:**
- Modify: `openspec/changes/stream-dma-boot-program-diff-2026-12/tasks.md`
- Modify: `openspec/changes/stream-dma-boot-program-diff-2026-12/design.md`（若创建）

- [ ] **Step 1: 目标 target 双跑**

Run: `ctest --test-dir build -R 'test_dma_boot|test_stream_full_diff' --output-on-failure`
Expected: 2/2 PASS。

- [ ] **Step 2: 护栏（不新增 target ⇒ 锚点必须不变）**

Run: `bash scripts/verify_test_counts.sh && bash scripts/verify_example_test_wiring.sh && bash scripts/verify_example_assertion_quality.sh`
Expected: PASS。

- [ ] **Step 3: 记录变异结果**

在 `tasks.md` 的 Task 3 备注写明 3 条变异各自的红/绿与还原重建。
Run: 检查 `grep -c "变异" openspec/changes/stream-dma-boot-program-diff-2026-12/tasks.md`
Expected: ≥ 1。

- [ ] **Step 4: 勾选 tasks**

把本文件与 `tasks.md` 的 `- [ ]` 全部改成 `- [x]`（除明确登记为不做者）。
Run: `grep -c '^- \[ \]' openspec/changes/stream-dma-boot-program-diff-2026-12/tasks.md`
Expected: 0。

- [ ] **Step 5: 归档前提交**

在 worktree 内按路径 `git add` 上述 4 个文件 + 计划/tasks，`git commit -F <msg-file>`（一次 shell 调用一条命令）。随后交 P3/verifier。
