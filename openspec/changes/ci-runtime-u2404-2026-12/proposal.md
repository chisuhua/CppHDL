# Change: CI 运行时收口 + runner 迁移到 Ubuntu 24.04

> **立项**：2026-12-04（内置流程 · `rdd-builder` 前置不成立：无该 change 的 improvement 草稿）
> **前序**：`guard-ci-red-debt-2026-12`（已归档 · ccache 修好后 Debug `Run tests` 成为唯一关键路径）
> **roadmap**：C-D2 的后续项

## Why

三件事都指向「CI 每轮耗时 + 稳定性」，且互相咬合：

1. **Debug leg 是关键路径**（`guard-ci-red-debt` 收口后实测）：
   Debug `Run tests` **32.5 min**（Release 同项 5.8 min），其中几乎全部是
   **4 条 RV32I official suite**（各 ~30 min，`-j4` 并行才压到 32.5 min）。
2. **Debug 有边际超时**：2026-12-04 一轮 CI（run `47311840577`）Debug 翻红 ——
   `test_rv32i_stall_integrity` / `test_full_mmio` **Timeout 300 s**。同两条在上一轮
   （run `47293835928` attempt 2）是 **153.3 s / 172.7 s**（占预算 51% / 58%）。
   查下来是**整机慢 2.15×**（同一批测试：official_suite_g1 1136→2442 s ·
   `csr_instructions` 335→677 s · `pipeline_exec` 5.8→10.9 s）⇒ ⇒ 这两条本来就贴边。
3. **runner 镜像落后**：22.04 的 ccache 是 **4.5.1**，它把 `-MT` 算进哈希 ⇒
   同 run 内的 233 次 `catch_amalgamated.cpp` 编译互不命中（CI 实测 `Hits: 0/658`）。
   本项目已用「钉死 4.14.4」绕过；而 **24.04 自带 4.9.1**（本机实测）。
   另外：本机开发环境就是 **24.04.4 LTS**，CI 跟着走可减少「本地过 / CI 红」漂移；
   22.04 的 GitHub 镜像迟早退役。

## 判据依据（实测，不是推断）

**断言覆盖**（`-O0 --coverage` · `g++-13`/`gcov-13` 同版本 · **无 `NDEBUG`** ⇒ `assert()` 真实 armed）：

| 语料 | 执行到的库内断言 |
|---|---|
| official suite g1 / g2 / g4 | **0 / 55**（这三组 `bitvector.h` 有 26 行、`bv_copy.h` 有 10 行非零，但**不含断言行**）|
| 非官方 10 个 target（含**全部** >64 位使用者）| **5 / 55** |

前提：`include/cpu/**` 与 `src/**` 内**没有任何 `assert()`**，55 条全在 `include/bv/**`。
⇒ **Debug 排除 official suite 的 assert 覆盖损失 = 0**。

**Debug 测试耗时**（run `47293835928` attempt 2 / 慢机 run `47311840577`）：

| 测试 | 快机 | 慢机(2.15×) | 旧预算 | 结论 |
|---|---|---|---|---|
| `test_rv32i_stall_integrity` | 153.3 s | **Timeout 300** | 300（无登记）| 抬到 600 |
| `test_full_mmio` | 172.7 s | **Timeout 300** | 300（无登记）| 抬到 600 |
| `test_rv32i_mem_backpressure` | 125.0 s | 240 s（80% 预算）| 300（无登记）| 抬到 600 |
| `test_rv32i_csr_instructions` | 335 s | 677 s ✅ | 1000（已登记）| 不动（对照组）|
| `test_rv32i_trap_entry` | 559 s | 1072 s ✅ | 1500（已登记）| 不动（对照组）|

## What Changes

### A. Debug leg 不再跑 RV32I official suite

`.github/workflows/ci.yml` · `build-and-test` · `Run tests`：`-E` 改为按 matrix 分支
—— 仅 Debug 追加 `test_rv32i_official_suite_`；Release 逐字保留原值。判据逻辑一字未改。

### B. 三条边际测试的 Debug 预算登记（300 → 600 s）

`.rddf/checks/runtime-budget-registry.tsv` 增 3 行（`ctest` / `Debug` / `measured` /
`raise-with-registration` / `review_by=2026-12-24`），并接进 `ch_apply_test_budget()`：
`examples/riscv-mini/CMakeLists.txt`（`stall_integrity`）· `tests/CMakeLists.txt`
（`mem_backpressure`）· `examples/riscv-full/CMakeLists.txt`（`full_mmio`）。

### C. runner 22.04 → **24.04**

| 项 | 改动 |
|---|---|
| matrix + `runs-on` | `ubuntu-22.04` → `ubuntu-24.04`（8 处）|
| LLVM 源 | `apt.llvm.org/jammy` → `noble`（6 处 · noble main 只有 llvm-18）|
| `zlibc` | **删除**（noble **无此包** ⇒ 原 install 行会直接失败；且它不提供 zlib 头）|
| g++ fallback | `g++-12` → **`g++-14`**（noble main 有 13/14；g++-12 已不在 main）|
| ccache cache key | 加 `u2404` 段（`runner.os` 两版都是 `Linux` ⇒ 不分桶会白恢复旧镜像的条目）|

## 验收标准

- [ ] **AC1** Debug leg 的 `Run tests` MUST NOT 执行 `test_rv32i_official_suite_g1..g4`；
      Release leg MUST 仍然执行全部 4 条
- [ ] **AC2** 排除集合 MUST **恰好**是这 4 条（`ctest -N` 差集 == 4，逐名列出）
- [ ] **AC3** MUST NOT 用「让用例 SKIP / 放松判定」实现 —— 只改跑什么，不改判定强度
- [ ] **AC4** 计数锚点与护栏全绿：`verify_test_counts` / `verify_guard_reachability` /
      `verify_roadmap_fragments` / `verify_openspec_delta`
- [ ] **AC5** CI 证据：Debug leg 的 `Run tests` 相对 32.5 min **显著下降**，且该轮 run 绿
- [ ] **AC6** 代价 MUST 登记：RV32I 一致性测试不再以 `-O0` 跑（Release `-O2` 仍全量）
- [ ] **AC7** 三条预算：`verify_runtime_budget_registry.sh --check` 在 `build`（Release）与
      `build-debug`（Debug）**两个目录**都 MUST 绿；且 Debug 下这 3 条的 ctest `TIMEOUT`
      MUST **逐条** == 600（配置日志逐行核对，不是看表）
- [ ] **AC8** OS 迁移：所有 job MUST 跑在 `ubuntu-24.04`；`grep -c jammy` == **0**；
      `grep -c zlibc` == **0**；YAML 可解析且 step 数不变
- [ ] **AC9** 迁移后的 CI MUST 至少有一轮**整轮绿**；且 `nightly-verilator`
      **手动 dispatch 一次成功**（它是唯一覆盖 Verilator 冷构建的 job ⇒ noble 上的
      flex/bison/autoconf 组合只能在那里验证）

## Out of Scope

- **「只保留 1 组」的中间档**：4 组并行，单组仍 ~30 min ⇒ 省不到时间（全有或全无）
- **55 条断言里从未执行的 50 条**（12 条无仓内调用点）⇒ 独立 change（Zero-Debt 清算）
- **C3（`Verify example test wiring`）并行化**：Release 侧 ~15 min，另一项
- 任何产品代码 / 测试源改动
