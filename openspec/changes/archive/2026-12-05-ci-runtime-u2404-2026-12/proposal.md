# Change: CI 运行时收口 + runner 迁移到 Ubuntu 24.04

> **立项**：2026-12-04（内置流程 · `rdd-builder` 前置不成立：无该 change 的 improvement 草稿）
> **前序**：`guard-ci-red-debt-2026-12`（已归档 · ccache 修好后 Debug `Run tests` 成为唯一关键路径）
> **roadmap**：C-D2 的后续项

## Why

三件事都指向「CI 每轮耗时 + 稳定性」，且互相咬合：

1. **Debug leg 是关键路径**（`guard-ci-red-debt` 收口后实测）：
   Debug `Run tests` **32.5 min**（同轮 Release 同项 **5.9 min**），其中 4 条 RV32I official
   suite 在 `-j4` 下各占 **19–24 min**（g1 18.9 / g2 20.0 / g3 23.8 / g4 20.1）⇒ 它们决定
   并行槽的下界，其余 194 条填不满 ⇒ 32.5 min 基本由这 4 条撑起。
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

**断言覆盖**（`-O0 --coverage` · `g++-13`/`gcov-13` 同版本 —— **测量用**工具链，与 CI 编译器无关 · **无 `NDEBUG`** ⇒ `assert()` 真实 armed）：

| 语料 | 执行到的库内断言 |
|---|---|
| official suite g1 / g2 / g4 | **0 / 55**（这三组 `bitvector.h` 有 26 行、`bv_copy.h` 有 10 行非零，但**不含断言行**）|
| 非官方 10 个 target（含**全部** >64 位使用者）| **5 / 55** |

前提：`include/cpu/**` 与 `src/**` 内**没有任何 `assert()`**，55 条全在 `include/bv/**`。
⇒ **Debug 排除 official suite 的 assert 覆盖损失 = 0**。

**Debug 测试耗时**（run `47293835928` attempt 2 / 慢机 run `47311840577`）：

| 测试 | 快机 | 慢机(2.15×) | 旧预算 | 结论 |
|---|---|---|---|---|
| `test_rv32i_stall_integrity` | 153.3 s | **Timeout 300** | 300（mini helper 显式）| 抬到 600 |
| `test_full_mmio` | 172.7 s | **Timeout 300** | 300（riscv-full 显式）| 抬到 600 |
| `test_rv32i_mem_backpressure` | 124.6 s | 240.2 s ✅ | **无 TIMEOUT**（`add_catch_test` 不设；实测 ctest 3.28 对无 TIMEOUT 测试不施加超时）| **新增** 600 上限 |
| `test_rv32i_csr_instructions` | 335 s | 677 s ✅ | 1000（已登记）| 不动（对照组）|
| `test_rv32i_trap_entry` | 559 s | 1072 s ✅ | 1500（已登记）| 不动（对照组）|

## What Changes

### A. Debug leg 不再跑 RV32I official suite

`.github/workflows/ci.yml` · `build-and-test` · `Run tests`：`-E` 改为按 matrix 分支
—— 仅 Debug 追加 `test_rv32i_official_suite_`；Release 逐字保留原值。判据逻辑一字未改。

### B. 三条边际测试的 Debug 预算登记

`.rddf/checks/runtime-budget-registry.tsv` 增 3 行（`ctest` / `Debug` / `measured`），
并接进 `ch_apply_test_budget()`：
`examples/riscv-mini/CMakeLists.txt`（`stall_integrity`）· `tests/CMakeLists.txt`
（`mem_backpressure`）· `examples/riscv-full/CMakeLists.txt`（`full_mmio`）。

**三条的性质并不相同**（如实登记）：

- `stall_integrity` / `full_mmio`：原 `TIMEOUT 300` 显式存在 ⇒ 300 → 600 = **抬预算**，
  走 ADR-085 D2 的例外路径（`raise-with-registration` + `review_by=2026-12-24`）。
- `mem_backpressure`：原**无 TIMEOUT 属性**（`add_catch_test` 只设 LABELS；仓内未设
  `DART_TESTING_TIMEOUT` / `--timeout`；实测 ctest 3.28 对无 TIMEOUT 的测试**不施加超时**，
  1600 s 跑满未被杀）⇒ 登记 600 s 是**新增上限（收紧）**，按 `baseline` 登记、无复核期。

### C. runner 22.04 → **24.04**

| 项 | 改动 |
|---|---|
| matrix + `runs-on` | `ubuntu-22.04` → `ubuntu-24.04`（8 处）|
| LLVM 源 | `apt.llvm.org/jammy` → `noble`（6 处 · noble main 只有 llvm-18）|
| `zlibc` | **删除**（noble **无此包** ⇒ 原 install 行会直接失败；且它不提供 zlib 头）|
| g++ fallback | `g++-12` → **`g++-14`**，且 **`gcc` 侧同步 `gcc-14`**（6 处）。⚠️ `g++-12` 在 noble **仍可装**（universe）⇒ 换 14 的理由是「与 PPA 主路径 `g++-13` 同族 + 与 gcc 侧成对」，**不是**「12 装不上」；漏改 gcc 侧会留下 `gcc-12` + `g++-14` 错配 |
| ccache cache key | 加 `u2404` 段（`runner.os` 两版都是 `Linux` ⇒ 不分桶会白恢复旧镜像的条目）|

### D. CI 编译器统一 `g++-14`（删掉 22.04 时代的 PPA）

**为什么**：change 的目标之一是「减少本地过 / CI 红漂移」，而本机是 **24.04 + g++-14**；
只迁 OS 不迁编译器，漂移仍在（13 vs 14）。同时，`ppa:ubuntu-toolchain-r/test` +
`software-properties-common` + `if g++-13 … else g++-14` 这套是 **22.04 的补丁**
（22.04 档案没有 13）——**24.04 自带 13/14** ⇒ 它已无存在理由，还多一层网络依赖。

| 项 | 改动 |
|---|---|
| `Install g++`（6 处）| 删 `software-properties-common` / `add-apt-repository` / `GCC_BIN`/`GXX_BIN` if-else ⇒ 单行 `apt-get install -y g++-14 gcc-14` |
| 符号链接（6 处）| `gcc` → `/usr/bin/gcc-14` · `g++` → `/usr/bin/g++-14` · **新增 `cc` → `/usr/bin/gcc-14`** |
| `cc` 为何必须补 | CMake 探 **C** 语言时找的是 `cc`（不是 `gcc`）⇒ 漏掉会变成 C=gcc-13 + C++=g++-14 的**混编** |

**代价（如实登记）**：换掉 CI 实际编译器 = 换判定面（告警面 / codegen / clang-tidy 基线）。
本机已证明「库 + 全部测试」在 g++-14 下可编，且仓内**无 `-Werror`**；唯一没有本地证据的是
**vendored Verilator 用 g++-14 冷构建** ⇒ 由 AC9 的 `nightly-verilator` dispatch 覆盖。

### E. 既有缺陷：守卫脚本的 `/tmp/opencode` 默认值（AC9 暴露）

**不是本次引入**，但它挡住 AC9，且修法是 1 行：

- 症状：`nightly-verilator` 在 `Verify flat RTL emit products` 步 `exit 2`，日志
  `::error cannot create temp dir`
- 根因：`scripts/verify_flat_rtl_emit.sh:68` 等脚本写
  `mktemp -d "${TMPDIR:-/tmp/opencode}/..."`，而 `/tmp/opencode` 是**开发机**的
  临时目录约定（`~/.config/opencode/AGENTS.md`），runner 上不存在。
  之所以 `build-and-test` 里没炸，是因为同一 job 里 `verify_address_map_single_truth.sh:72-73`
  会先 `mkdir -p /tmp/opencode` 当副作用 ⇒ **隐藏的顺序耦合**
- 修法：`ci.yml` 顶层 `env` 加 `TMPDIR: /tmp`（1 行）⇒ 所有 `${TMPDIR:-...}` 落到 `/tmp`。
  已审查：仓内**无** `rm -rf ${TMPDIR...}`（不会有误删 `/tmp` 的风险）
- 历史：`nightly-verilator` 自 2026-11-27 起每轮 `schedule` 都失败 —— 原因是
  `E: Unable to locate package zlibc`（22.04 也没有该包）。那个由本 change 的 C 块修掉，
  修完后才暴露到这个第 3 个阻塞项（22.04 时代 install 就红了，根本走不到这里）

### F. 既有缺陷：example 侧测试拿不到 `verilator` 的 PATH（AC9 暴露）

**同样不是本次引入**，但它是 AC9 的最后一个已知阻塞：

- 症状：nightly 的 `Run tests (including perf/verilator)` **296/297** 通过，仅
  `test_rv32i_hier_rtl` 失败 —— `lint log: sh: 1: verilator: not found`（rc=127<<8）
- 根因：`examples/riscv-mini/CMakeLists.txt` 用 `CPPHDL_VERILATOR_WRAPPER` 构造 ctest 的
  PATH 注入（`_soc_vl_path_env`），而根 `CMakeLists.txt` 里那三个 `CPPHDL_VERILATOR_*`
  路径的赋值在 **`add_subdirectory(examples)` 之后** ⇒ 处理 examples 时变量还是空的
  ⇒ `ENVIRONMENT ""` ⇒ 测试进程 PATH 里没有 `verilator`
- 为什么一直没被发现：该测试带 `verilator_e2e` 标签 ⇒ `build-and-test` 的
  `-LE 'perf|verilator_e2e'` **把它排除**；`pr-verilator-fast` 会跑它但 PR 事件少；
  `nightly-verilator` 此前卡在更早的两个阻塞项
- 修法：把三个 `CPPHDL_VERILATOR_*` 的赋值**前移**到 `add_subdirectory(examples)` 之前
  （`ExternalProject_Add(verilator)` 保持原位，语义不变）
- 本地验证：`build`（`BUILD_VERILATOR=ON`）生成的 `CTestTestfile.cmake` 里
  `test_rv32i_hier_rtl` 的 `ENVIRONMENT` 现在以 `:.../build/verilator-install/bin` 结尾；
  `build-debug`（OFF）仍为 `""`（行为不变）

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
- [ ] **AC10** 编译器统一：`install g++` 的 6 处 MUST 只用 `g++-14`/`gcc-14`，且
      `add-apt-repository` / `software-properties-common` / `GCC_BIN` / `GXX_BIN` 在
      `ci.yml` 中 MUST 为 **0** 次；6 处 MUST 都创建 `gcc` / `g++` / **`cc`** 三个符号链接；
      CI 日志的 `g++ --version` MUST 显示 **14.x**

## Out of Scope

- **「只保留 1 组」的中间档**：4 组并行，单组仍 ~30 min ⇒ 省不到时间（全有或全无）
- **55 条断言里从未执行的 50 条**（12 条无仓内调用点）⇒ 独立 change（Zero-Debt 清算）
- **C3（`Verify example test wiring`）并行化**：Release 侧 ~15 min，另一项
- 任何产品代码 / 测试源改动

## 用户可见变更

> 全部为 **CI / 构建配置面**：**零**产品代码、**零**测试源、**零**判据（断言 / SKIP / 期望值）改动。

| 面 | 变更 | 影响 |
|---|---|---|
| CI 平台 | `ubuntu-22.04` → **`ubuntu-24.04`**（matrix + `runs-on` 共 8 处；LLVM 源 jammy→noble 6 处）| 与开发机同 OS；24.04 自带 ccache 4.9.1 ⇒ 「4.5.1 把 `-MT` 算进哈希」的根因消失 |
| CI 编译器 | 统一 **`g++-14` / `gcc-14`**（删 `ppa:ubuntu-toolchain-r/test` 那套；符号链接 `gcc`/`g++`/**`cc`**）| CI 与开发机同编译器；顺带修好 22.04 时代 **C=gcc-11 / C++=g++-13** 的混编（现两者均 14.2.0）|
| Debug leg 跑什么 | `ctest -E` 按 matrix 分支：**仅 Debug** 追加 `test_rv32i_official_suite_` | Debug `Run tests` **32.5 → 13.8 min**（同速机）；Release 仍全量跑 4 组（`-O2`）|
| 运行时预算 | `test_rv32i_stall_integrity` / `test_full_mmio` Debug **300 → 600 s**（`raise-with-registration` · `review_by=2026-12-24`）；`test_rv32i_mem_backpressure` **新增 600 s 上限**（原无 TIMEOUT · `baseline`）| 慢机不再把「机器慢」伪装成失败（实测 312.5 / 287.0 s 在旧 300 s 下会 Timeout）；**判定未放松** |
| 守卫可运行性（既有缺陷）| ① `ci.yml` 顶层 `TMPDIR: /tmp`（守卫脚本的 `${TMPDIR:-/tmp/opencode}` 在 runner 上会 `mktemp` 失败）② `CPPHDL_VERILATOR_*` 赋值前移（example 侧测试的 ctest PATH 注入此前恒为空）| `nightly-verilator` **首次跑通**（`Build verilator` + 297/297 测试 + official RTL full）；`pr-verilator-fast` 不再被 `test_rv32i_hier_rtl` 卡住 |

**对下游/用户没有可见影响的**：任何库头、API、序列化格式、产物格式 —— 本次一字未改。

