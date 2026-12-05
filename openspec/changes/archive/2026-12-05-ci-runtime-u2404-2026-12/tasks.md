# Tasks: CI 运行时收口 + runner 迁移到 Ubuntu 24.04

## 1. 实施

- [x] T1.1 `Run tests` step 加 `env.CTEST_EXCLUDE`（Debug 分支含 `test_rv32i_official_suite_`）；
      `run` 改用 `-E "$CTEST_EXCLUDE"`
- [x] T1.2 Release 分支取值**逐字等于**改动前（`test_mem_port_arg_cross_layer_values`）
- [x] T1.3 登记表加 3 行（`ctest`/`Debug`/`measured`/600）—— 前两条 `raise-with-registration`
      + `review_by=2026-12-24`，`mem_backpressure` 按 `baseline`（原无 TIMEOUT ⇒ 新增上限）
- [x] T1.4 `ch_apply_test_budget()` 接进三条的**注册点之后**：
      mini 的 `foreach`（`stall_integrity`）· `tests/CMakeLists.txt`（`mem_backpressure`）·
      `riscv-full`（`full_mmio`，必须在 `set_tests_properties(... TIMEOUT 300)` **之后**）
- [x] T1.5 runner 迁移：8 处 `ubuntu-22.04`→`ubuntu-24.04` · 6 处 LLVM 源 jammy→noble ·
      删 `zlibc`（3 处）· ccache key 加 `u2404`（2 处）
- [x] T1.6 验收轮发现的修复（2026-12-05）：`GCC_BIN` 与 `GXX_BIN` 的错配（先修成
      `gcc-14`，随后由 T1.7 整体取代）· `docs/developer_guide/verilator-integration.md`
      删 `zlibc` · 三份文档的预算依据（`mem_backpressure` 实为「新增上限」）/ `g++-12`
      可装性（universe）/ change 改名残留，逐一校正
- [x] T1.7 编译器统一 `g++-14`：6 处 `Install g++` 删 `software-properties-common` +
      `add-apt-repository` + `GCC_BIN`/`GXX_BIN` if-else ⇒ `apt-get install -y g++-14 gcc-14`；
      符号链接固定 `gcc`/`g++` + **新增 `cc`**（CMake 的 C 语言候选名只有 `cc`）
- [x] T1.8 既有缺陷修复（AC9 暴露）：`ci.yml` 顶层 `env` 加 `TMPDIR: /tmp` ——
      守卫脚本的 `${TMPDIR:-/tmp/opencode}` 在 runner 上会 `mktemp` 失败
      （`/tmp/opencode` 是开发机约定；`build-and-test` 里靠
      `verify_address_map_single_truth.sh` 的 `mkdir -p` 副作用才没炸）
- [x] T1.9 既有缺陷修复（AC9 暴露）：`CPPHDL_VERILATOR_*` 三处赋值**前移**到
      `add_subdirectory(examples)` 之前 —— example 侧测试的 ctest PATH 注入
      （`_soc_vl_path_env`）此前**恒为空** ⇒ `test_rv32i_hier_rtl` 的 lint 门
      报 `sh: 1: verilator: not found`

## 2. 本地验证

- [x] T2.1 差集 == 4（`ctest -N`：198 → 194，逐名为 4 个 official suite，无副作用）
- [x] T2.2 全仓匹配 `test_rv32i_official_suite_` 的 ctest 名**恰好 4 个**
- [x] T2.3 `verify_runtime_budget_registry --check` 在 `build` / `build-debug` **都绿**；
      Debug 配置日志逐条显示 `TIMEOUT=600`（3 条）
- [x] T2.4 OS 迁移静态检查：`grep -c ubuntu-22.04` == 0 · `grep -c jammy` == 0 ·
      `grep -c zlibc` == 0 · YAML 可解析（`os: ['ubuntu-24.04']` · runs-on 全 24.04）
- [x] T2.5 `openspec validate --strict` 通过（`skip_specs: true` ⇒ 无 delta）
- [x] T2.6 护栏：`verify_openspec_delta` / `verify_test_counts` / `verify_guard_reachability` /
      `verify_roadmap_fragments` / `verify_docs_links`
- [x] T2.7 编译器统一静态检查：`grep -c add-apt-repository` == 0 · `software-properties-common`
      == 0 · `GCC_BIN`/`GXX_BIN` == 0 · 6 处 `Install g++` 均含 `g++-14 gcc-14` 与三个符号链接 ·
      YAML 可解析且 step 数不变（115 / 5 / 6 / 8 / 53 / 12）

## 3. CI 证据

- [x] T3.1 push → 该轮 run **绿**：run `47460461140`（push · `178fd430`）整轮 success
- [x] T3.2 Debug leg 的 `Run tests` 时长（基线 32.5 min）：**13.8 min**（同速机 · run `47460461140`）
      / **24.6 min**（慢机 ≈1.8× · run `47478822875`）
- [x] T3.3 Release leg 日志里 4 条 `test_rv32i_official_suite_g*` 被执行：
      g1 148.48 / g2 153.19 / g3 181.27 / g4 146.95 s，全 Passed（run `47460461140`）
- [x] T3.4 **手动 dispatch 一次**（AC9）：run `47478822875`（`workflow_dispatch` · `c56145d9`）
      整轮 success；`nightly-verilator` = `Build verilator` ✅ 4.0 min ·
      `Run tests (including perf/verilator)` ✅ `100% tests passed, 0 tests failed out of 297`
      （3321.41 s）· `Verify official riscv-tests on RTL products (full)` ✅ 7.6 min
- [x] T3.5 该轮日志的 `g++ --version` 显示 **14.x**：`g++ (Ubuntu 14.2.0-4ubuntu2~24.04.1) 14.2.0`；
      且 `-- The C compiler identification is GNU 14.2.0` / `-- The CXX compiler identification
      is GNU 14.2.0`（AC10）
- [x] T3.6 push 后再 dispatch：`TMPDIR: /tmp`（`84d2a773`）生效 ——
      `Verify flat RTL emit products`（+ self-test）在 `47478822875` 上 ✅；
      `CPPHDL_VERILATOR_*` 前移（`c56145d9`）使 `test_rv32i_hier_rtl` 由红转绿（204/297 ✅）

## 4. 收口

- [x] T4.1 verifier 出验收报告（AC1–AC10 逐条 + 工具证据）→
      `.rddf/reviews/ci-runtime-u2404-2026-12-verify.md`（**AC1–AC10 全 PASS** · 第 1 轮）
- [x] T4.2 归档（`openspec archive -y` · `skip_specs: true`）+
      回填登记面（runtime-budget-registry 的慢机实测 note · roadmap C-D2 的后续指针）
