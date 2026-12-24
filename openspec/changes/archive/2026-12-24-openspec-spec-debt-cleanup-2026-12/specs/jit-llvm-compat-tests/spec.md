# Capability: jit-llvm-compat-tests

## MODIFIED Requirements

### Requirement: LLVM compatibility tests preserve existing build matrix behavior

The new tests MUST NOT introduce any change to the existing build or CI matrix beyond:
- Adding `tests/jit/test_jit_llvm_version.cpp` source file
- Adding `tests/jit/test_jit_init_succeeds.cpp` source file
- Adding 2 lines to `tests/CMakeLists.txt` (the `add_catch_test` registrations)
- Adding a documentation entry to `docs/adr/ADR-027-llvm-version-detection.md`

The new tests MUST NOT require:
- Changes to `src/jit/jit_compiler.cpp` (current implementation works on LLVM 17-22, empirically verified 2026-09-20)
- Changes to `src/jit/jit_finalize.cpp` (LLJIT API stable across LLVM 16-22)
- Changes to `CMakeLists.txt` (current `find_package(LLVM REQUIRED)` correctly resolves)
- Changes to `.github/workflows/ci.yml` (current `LLVM_DIR` discovery is standard CMake package lookup, not a workaround)
- A re-generated `perf_baseline.json` (current baseline remains valid; LLVM 22 measurably faster than baseline)

#### Scenario: No source code changes required

- **WHEN** 复查 `tests/jit/test_jit_llvm_version.cpp`、`tests/jit/test_jit_init_succeeds.cpp` 与 `tests/CMakeLists.txt` 的 `add_catch_test` 注册
- **THEN** 两个测试源存在且按 flat 注册模式登记；不要求改动 `src/jit/jit_compiler.cpp`、`CMakeLists.txt`、`.github/workflows/ci.yml`、`perf_baseline.json` 的既有行为契约

#### Scenario: Full test suite remains green

- **WHEN** `ctest --test-dir build --output-on-failure` is run
- **THEN** all tests pass — including the new `test_jit_llvm_version` and `test_jit_init_succeeds`
- **AND** `CH_JIT_ENABLE=OFF` 的构建矩阵继续通过这些测试（不因新测试而破坏）
