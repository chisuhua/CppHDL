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

## 二、三条边际测试的 Debug 预算（2 条 300 → 600 s；1 条新增 600 s 上限）

### 三条的性质不同（先分清，再谈处置）

| 测试 | 原预算（Debug） | 现在 | 性质 |
|---|---|---|---|
| `test_rv32i_stall_integrity` | `set_tests_properties(... TIMEOUT 300)`（mini helper）| 600 | 抬预算 |
| `test_full_mmio` | `set_tests_properties(... TIMEOUT 300)`（riscv-full）| 600 | 抬预算 |
| `test_rv32i_mem_backpressure` | **无 TIMEOUT 属性**（`add_catch_test` 只设 LABELS；仓内无 `DART_TESTING_TIMEOUT`/`--timeout`）| 600 | **新增上限（收紧）** |

「无 TIMEOUT ⇒ 默认 300 s」是个**错误前提**：实测（本机 CMake 3.28，`/tmp` 下建的
最小工程，一个 `cmake -E sleep 1600` 的测试、不设 TIMEOUT）⇒ **跑满 1600.01 s 未被杀**，
即 ctest 对无 TIMEOUT 的测试**不施加超时**。所以第三行不是「抬」，而是**首次给它加约束**。

### 为什么是「登记抬预算」而不是「优化用例」

ADR-085 D2 的处置顺序是「先优化，再登记抬预算」。前两条选后者的理由（可点数）：

1. 耗时由**模拟拍数**决定（`-O0` 下 Debug/Release ≈ 6.4×），不是低效算法 ⇒
   优化要减用例覆盖（删 ISA 用例）⇒ 触 D3「不得为了让护栏绿而弱化判据」。
2. 它们**已经在跑**，且 Release 侧都有充足余量 ⇒ 抬的是 **Debug 配置**的预算，
   不影响 Release 的判定。
3. 实证：同一天两轮 CI，同一批二进制，耗时差 **2.15×**（整机差异，不是代码）⇒
   「按快机实测值卡 300 s」本身就不可靠。

### 值为什么是 600

`600 / 153.3 ≈ 3.9×`（快机，`stall_integrity`）· 按观测到的 2.15× 慢机推算仍 ≥ 1.8×。
第三行：快机 124.6 s / 慢机 240.2 s ⇒ 600 是慢机值的 **2.5×**（它原本无上限，
600 是**新增**的 fail-fast 约束，不是放宽）。
前两条与既有 Debug 行（`csr_instructions` 1000 / `core_mmio` 1500）同量级，
`review_by = 2026-12-24` ⇒ 到期未复核即 fail-closed（D4）；第三行按 `baseline` 登记、
无复核期（它不是例外）。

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
4. g++ fallback `g++-12` → `g++-14`，**且 `gcc` 侧同步 `gcc-14`**（6 处块 × 4 行：warning 文案 /
   install 行 / `GCC_BIN` / `GXX_BIN`）：
   - 事实校正：`g++-12` 在 noble **仍可装**（`packages.ubuntu.com/noble/g++-12` =
     12.4.0-2ubuntu1~24.04.1 · **universe**）；`g++-14` 同样在 **universe**（14.2.0-4ubuntu2~24.04.1）
     ⇒ 「12 装不上」不成立，换 14 的理由是「与 PPA 主路径 `g++-13` 同族 + 与 gcc 侧成对」。
   - **本条曾漏改 `GCC_BIN`**（只改 `GXX_BIN` ⇒ 留下 `gcc-12` + `g++-14` 错配；`ln -sf
     /usr/bin/gcc-12 /usr/local/bin/gcc` 会 shadow 掉能用的 gcc）—— 验收时发现并修复（2026-12-05）。
5. ccache cache key 加 `u2404`：`runner.os` 对两版都是 `Linux` ⇒ 不分桶会把
   22.04 编出来的条目恢复进 24.04。ccache 按编译器哈希区分 ⇒ **不会错命中**，
   但白恢复 + 占 10 GB 配额

### 风险与代价

| 风险 | 缓解 |
|---|---|
| Verilator submodule 在 noble 的冷构建未验证（flex/bison/autoconf/libstdc++ 组合）| AC9 要求**手动 dispatch 一次 `nightly-verilator`**（它是唯一覆盖该路径的 job）|
| noble 的 g++-13 来源变化（PPA vs main）| install 步骤先试 PPA（钉版本），失败落 g++-14（noble 有，与 gcc-14 成对）|
| 迁移后首轮缓存全冷 | 预期一次 ~16 min 的 `Build`；之后回到 1–2 min |
| 新镜像的默认编译器/告警面变化 | 本轮 CI 的 `Run tests` + 全部护栏就是判据 |

### 回退

把 `ubuntu-24.04` 换回 `ubuntu-22.04` + LLVM 源换回 `jammy` + 恢复 `zlibc` +
fallback 回 `g++-12`（4 组替换，一条 commit 可逆）。

## 四、CI 编译器统一 g++-14（删 PPA）

### 决策

`Install g++` 的 6 处块从「装 `software-properties-common` → 加 PPA → 试 `g++-13` →
失败落 `g++-14`」改为**单行** `apt-get install -y g++-14 gcc-14` + 三个符号链接
（`gcc` / `g++` / **`cc`**）。

### 选项对比

| 选项 | 结论 | 理由 |
|---|---|---|
| **A. 统一 `g++-14`，删 PPA** | **选中** | 与开发机同编译器（本机 24.04 + g++-14）⇒ 直接消除 13/14 的漂移；少 6 处网络依赖（PPA 是间歇失败源）与 ~70 行维护面 |
| B. 保持 13 主路径 + 14 fallback | 否 | 迁移后 PPA 已无必要（24.04 自带 13），却仍保留网络依赖；且 CI 编译器与开发机差一个主版本 |
| C. 主路径也换 14，但保留 PPA 作 fallback | 否 | 仍留 PPA；而「14 装不上」这个 fallback 要防的情况在 24.04 不存在（`g++-14` 在 archive 里） |
| D. 只改 `GCC_BIN` 配对，不动编译器 | 否 | 修掉错配但不消除漂移 ⇒ change 的目标只达成一半 |

### `cc` 为什么不能漏

CMake 的 C 语言候选编译器名只有 `cc`（`CMakeDetermineCCompiler.cmake`:
`set(CMAKE_C_COMPILER_NAMES cc)`），而 C++ 侧由 `-DCMAKE_CXX_COMPILER=g++` 显式指定。
只链 `gcc`/`g++` 12 而不链 `cc` ⇒ **C = gcc-13（/usr/bin/cc）+ C++ = g++-14** ⇒
正是本 change 先前踩到的「错配」形态，只是换了个位置。

### 风险

| 风险 | 缓解 / 证据 |
|---|---|
| 新编译器的告警面变化 | 仓内**无 `-Werror`**（`grep -rn Werror` 只命中一条注释）⇒ 告警不会翻红 |
| 库 + 测试在 14 下能否编 | 本机 `build` / `build-debug` 的 `CMAKE_CXX_COMPILER` 都是 g++-14.2.0，全部测试已在此下通过 |
| JIT（LLVM-22 预编译）混编 | libstdc++ ABI 在 GCC 13/14 间稳定；风险低，由 CI 的 JIT 测试覆盖 |
| vendored Verilator 用 14 冷构建 | **无本地证据** ⇒ 由 AC9 的 `nightly-verilator` dispatch 覆盖（唯一路径）|
| clang-tidy 分析基线随编译器变 | `code-quality` job 用同一 `compile_commands.json`，一致性不受影响 |
