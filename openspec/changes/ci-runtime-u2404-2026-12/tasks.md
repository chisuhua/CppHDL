# Tasks: CI 运行时收口 + runner 迁移到 Ubuntu 24.04

## 1. 实施

- [x] T1.1 `Run tests` step 加 `env.CTEST_EXCLUDE`（Debug 分支含 `test_rv32i_official_suite_`）；
      `run` 改用 `-E "$CTEST_EXCLUDE"`
- [x] T1.2 Release 分支取值**逐字等于**改动前（`test_mem_port_arg_cross_layer_values`）
- [x] T1.3 登记表加 3 行（`ctest`/`Debug`/`measured`/600/`raise-with-registration`/2026-12-24）
- [x] T1.4 `ch_apply_test_budget()` 接进三条的**注册点之后**：
      mini 的 `foreach`（`stall_integrity`）· `tests/CMakeLists.txt`（`mem_backpressure`）·
      `riscv-full`（`full_mmio`，必须在 `set_tests_properties(... TIMEOUT 300)` **之后**）
- [x] T1.5 runner 迁移：8 处 `ubuntu-22.04`→`ubuntu-24.04` · 6 处 LLVM 源 jammy→noble ·
      删 `zlibc`（3 处）· fallback `g++-12`→`g++-14`（6 块）· ccache key 加 `u2404`（2 处）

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

## 3. CI 证据

- [ ] T3.1 push → 该轮 run **绿**
- [ ] T3.2 Debug leg 的 `Run tests` 时长（基线 32.5 min）
- [ ] T3.3 Release leg 日志里 MUST 看到 4 条 `test_rv32i_official_suite_g*` 被执行
- [ ] T3.4 **手动 dispatch `nightly-verilator` 一次**（AC9：noble 上的 Verilator 冷构建）

## 4. 收口

- [ ] T4.1 verifier 出验收报告（AC1–AC9 逐条 + 工具证据）→ `.rddf/reviews/<change>-verify.md`
- [ ] T4.2 归档（`openspec archive -y` · `skip_specs: true`）+ 回填登记面
