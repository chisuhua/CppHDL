# Design: CI 运行时收口 + runner 迁移到 Ubuntu 24.04

## 一、Debug 排除 official suite

### 决策

`Run tests` 的 `-E` 由常量改为按 matrix 分支：

```yaml
      env:
        CTEST_EXCLUDE: ${{ matrix.build_type == 'Debug'
          && 'test_mem_port_arg_cross_layer_values|test_rv32i_official_suite_'
          || 'test_mem_port_arg_cross_layer_values' }}
      run: >
        ctest --test-dir build --output-on-failure -j$(nproc 2>/dev/null || echo 4)
        -LE 'perf|verilator_e2e' -E "$CTEST_EXCLUDE"
```

用 `env` + `"$CTEST_EXCLUDE"`（而不是把表达式直接写进 `run:`）—— 后者在 `run: >`
折叠标量里会与 shell 引号打架，失败时日志也更难读。

### 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **A. 仅 Debug 排除 4 组** | **选中** | 每轮省 ~30 min；Release `-O2` 仍全量跑同一套；assert 覆盖实测损失 **0** |
| B. 整个 Debug leg 移除 | 否 | 丢的是**全量** `-O0` 行为覆盖（55 个 `assert()` + 所有非 official 用例的 `-O0` 执行）|
| C. 只保留 1 组 | 否 | 4 组**并行**，单组本身 ~30 min ⇒ Debug 仍是 ~30 min，等于没省 |
| D. Debug 下让这 4 条 SKIP | 否 | 「永远跳过 ⇒ 恒绿」是本仓最警惕的形态；且 Catch2「全部跳过」返回退出码 4 |

### 为什么不改测试

`-E` 是 ctest 的**选择器**：它决定「跑不跑」，不改任何用例的通过条件、超时或断言。
给测试加 `#ifdef NDEBUG` 或让它早退，都会**改判定语义**，并把「两个配置跑不同代码」
引入测试源（更难审计）。

## 二、三条边际测试的预算（300 → 600 s · Debug）

### 为什么是「登记抬预算」而不是「优化用例」

ADR-085 D2 的处置顺序是「先优化，再登记抬预算」。这里选后者的理由（可点数）：

1. 这三条的耗时是**模拟拍数**决定的（`-O0` 下 Debug/Release ≈ 6.4×），不是低效算法 ⇒
   优化要减用例覆盖（删 ISA 用例）⇒ 触 D3「不得为了让护栏绿而弱化判据」。
2. 它们**已经在跑**，且 Release 侧都有充足余量（28 / 16 / ? s 级）⇒ 抬的是
   **Debug 配置**的预算，不影响 Release 的判定。
3. 实证：同一天两轮 CI，同一批二进制，耗时差 **2.15×**（整机差异，不是代码）⇒
   「按快机实测值卡 300 s」本身就不可靠。

### 值为什么是 600

`600 / 153.3 ≈ 3.9×`（快机）·`600 / 329 ≈ 1.8×`（按观测到的 2.15× 慢机推算）。
与既有 Debug 行（`csr_instructions` 1000 / `core_mmio` 1500）同量级，
`review_by = 2026-12-24` ⇒ 到期未复核即 fail-closed（D4）。

### 接线

`ch_apply_test_budget()` 按 `build_config` 匹配 `CMAKE_BUILD_TYPE`（或 `any`）
⇒ 三个目标各自在其**注册点之后**调用（`add_test` 之前调用会报
`set_tests_properties Can not find test`，本轮踩过一次）：

- `examples/riscv-mini/CMakeLists.txt` 的既有 `foreach(_rb_test ...)`（`stall_integrity`）
- `tests/CMakeLists.txt` 紧跟 `add_catch_test(test_rv32i_mem_backpressure ...)`
- `examples/riscv-full/CMakeLists.txt` 紧跟 `set_tests_properties(test_full_mmio ... TIMEOUT 300)`
  （必须在其**之后**，否则被覆盖回 300）

## 三、runner 22.04 → 24.04

### 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **A. 全量迁到 `ubuntu-24.04`** | **选中** | 与开发机一致（本机 24.04.4 LTS）· 自带 ccache 4.9.1 · 22.04 镜像迟早退役 |
| B. 双矩阵（22.04 + 24.04）| 否 | 每轮 CI **翻倍**（~2×105 min），而 22.04 不再提供额外信息（同一 Linux 家族）|
| C. 留在 22.04 | 否 | 继续背 ccache 4.5.1 的 `-MT` 缺陷 + 镜像退役风险 |
| D. 迁 24.04 但不动 `zlibc` | **不可能** | noble **无此包** ⇒ `apt-get install` 直接失败（已用 `packages.ubuntu.com/noble/zlibc` 确认「No such package」）|

### 改动清单（可审计）

1. `os: [ubuntu-24.04]` + 2 个 `include` 行 + 7 处 `runs-on`（共 8 处 `ubuntu-22.04` → `ubuntu-24.04`）
2. LLVM 源 6 处：`apt.llvm.org/jammy` → `noble`，`llvm-toolchain-jammy-22` → `llvm-toolchain-noble-22`
   （`apt.llvm.org/noble/dists/llvm-toolchain-noble-22/Release` 实测 **200**）
3. `zlibc` 删除（3 处 install 行）—— 它不提供 zlib 头，是历史遗留；noble 无此包
4. g++ fallback `g++-12` → `g++-14`（6 处块 × 3 行）：
   noble main 的默认是 g++-13、另有 g++-14；**g++-12 已不在 noble main** ⇒
   原 fallback 在 PPA 失败时会**装不上**（硬失败，不是降级）
5. ccache cache key 加 `u2404`：`runner.os` 对两版都是 `Linux` ⇒ 不分桶会把
   22.04 编出来的条目恢复进 24.04。ccache 按编译器哈希区分 ⇒ **不会错命中**，
   但白恢复 + 占 10 GB 配额

### 风险与代价

| 风险 | 缓解 |
|---|---|
| Verilator submodule 在 noble 的冷构建未验证（flex/bison/autoconf/libstdc++ 组合）| AC9 要求**手动 dispatch 一次 `nightly-verilator`**（它是唯一覆盖该路径的 job）|
| noble 的 g++-13 来源变化（PPA vs main）| install 步骤先试 PPA（钉版本），失败落 g++-14；两者都在 main|
| 迁移后首轮缓存全冷 | 预期一次 ~16 min 的 `Build`；之后回到 1–2 min |
| 新镜像的默认编译器/告警面变化 | 本轮 CI 的 `Run tests` + 全部护栏就是判据 |

### 回退

把 `ubuntu-24.04` 换回 `ubuntu-22.04` + LLVM 源换回 `jammy` + 恢复 `zlibc` +
fallback 回 `g++-12`（4 组替换，一条 commit 可逆）。
