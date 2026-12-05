# 验收报告：`ci-runtime-u2404-2026-12`

- **验收对象**：`main` @ **`c56145d9`**（工作树干净，`git status --porcelain` = 0 行）
- **验收角色**：verifier（`role-switch.sh verifier --by user`）
- **验收时间**：2026-12-05
- **已用轮次**：**第 1 轮**（本 change 首次验收，无前序失败轮）

## 分流判定（`rdd-verifier` skill 三条件）

| 条件 | 结果 |
|---|---|
| ① change 存在且有 `## 验收标准` 段 | ✅ `openspec/changes/ci-runtime-u2404-2026-12/proposal.md` |
| ② rdd-builder P3 archive gate 已触发 | ❌ `rddf rdd-verify --dry-run` ⇒ `No eligible changes to verify`（该 change 由**内置流程**立项，不在 `iteration.json` 里）|
| ③ `skill` 可加载 `rdd-verifier` | ✅ `rdd-skills.sh --json` 的 `available[]` 含 `rdd-verifier` |

⇒ ② 不成立 ⇒ **未走 skill**，按「verifier 产出契约」的**本地验收 1–5 步**执行，判据取 proposal 的 AC1–AC10。

## 判据来源（按优先级）

1. **用户本次明确要求**：只改「跑什么」，不改「怎么判」；预算调整走 ADR-085 的
   `raise-with-registration` + 复核期，**不静默放宽**
2. `proposal.md` 的 `## 验收标准`（**AC1–AC10**）
3. 本次变更自己声明的行为（commit `5bbed36e` / `178fd430` / `84d2a773` / `c56145d9`）
4. ADR-085 的预算语义（`budget_s > measured_s`、例外行复核期 fail-closed）

## 逐条判定

| AC | 判定 | 关键证据（命令 / 输出 / run） |
|---|---|---|
| AC1 | **PASS** | Debug 日志 `1/194 Test` ⇒ **194 条**，且 `grep -cE 'Test +#?[0-9]+: test_rv32i_official_suite'` = **0**；Release 日志 `13/198 Test` ⇒ **198 条**，g1/g2/g3/g4 全 `Passed`（148.48 / 153.19 / 181.27 / 146.95 s，run `47460461140`）|
| AC2 | **PASS** | 复刻 CI 选择器（`ctest -N -LE 'perf\|verilator_e2e'`）：无 `-E` **199** → Release **198** → Debug **194**；额外排除恰 4 条，逐名 = `test_rv32i_official_suite_g1..g4`，且全仓名含该前缀的 ctest **恰好 4 个** |
| AC3 | **PASS** | `git show --name-only` 无任何 `.cpp/.cc/.h/.hpp`；新增行无 `SKIP(`/`DISABLED`/裸 `return`；Release 的 `-E` 取值与 `7c88733c` **逐字相同**（`test_mem_port_arg_cross_layer_values`）；6 个 job 的 step 数逐一不变（115/5/6/8/53/12）|
| AC4 | **PASS** | `verify_test_counts` / `verify_guard_reachability` / `verify_roadmap_fragments` / `verify_docs_links` / `verify_agents_size` 全 **rc=0**；`verify_openspec_delta` 4/4；`openspec validate --strict` rc=0 |
| AC5 | **PASS** | 基线（run `47293835928` · 22.04 · g++-13 · 快机）Debug `Run tests` **32.5 min**（09:20:27→09:52:59）。同速机对照（run `47460461140`）**13.8 min**（−57.5%）；慢机轮（run `47478822875`，各测试同比 **1.72–2.05×**）**24.6 min**。三轮的 run 均 **success** |
| AC6 | **PASS** | 代价已登记：`docs/CHANGELOG.md` B 块「代价（已登记）：RV32I 一致性测试不再以 `-O0` 跑；Release `-O2` 仍全量执行同一套」+ proposal AC6 |
| AC7 | **PASS** | `verify_runtime_budget_registry.sh --check --build-dir {build,build-debug}` 均 **rc=0**；`ctest --show-only=json-v1` 实测 Debug 三条 **TIMEOUT=600.0**、Release 保持 300/300/未设置；Debug 实跑全部 Passed（175.50 / 144.01 / 131.38 s @快机；312.54 / 287.02 / 225.39 s @慢机）|
| AC8 | **PASS** | `matrix.os=['ubuntu-24.04']`；`runs-on` 集合 = `{${{ matrix.os }}, ubuntu-24.04}`；`grep -c`：`ubuntu-22.04`=0 · `jammy`=0 · `zlibc`=0；YAML 可解析；step 数不变 |
| AC9 | **PASS** | **手动 dispatch** run `47478822875`（`workflow_dispatch` · `c56145d9`）**整轮 success**（04:28:21→05:49:16 = 80.9 min）。其中 `nightly-verilator`：`Build verilator` ✅ 4.0 min · `Verify flat RTL emit products`(+self-test) ✅ · `Run tests (including perf/verilator)` ✅ **`100% tests passed, 0 tests failed out of 297`**（3321.41 s）· `Verify official riscv-tests on RTL products (full)` ✅ 7.6 min |
| AC10 | **PASS** | 日志 `g++ (Ubuntu 14.2.0-4ubuntu2~24.04.1) 14.2.0`；`-- The C compiler identification is GNU 14.2.0` / `-- The CXX compiler identification is GNU 14.2.0`；`add-apt-repository` / `software-properties-common` / `GCC_BIN` / `GXX_BIN` 在 `ci.yml` 均 **0 次**；6 处 `Install g++` 均含 `g++-14 gcc-14` + `gcc`/`g++`/`cc` 三个符号链接 |

**结论：AC1–AC10 全部 PASS。**

## 验收过程中发现的缺陷（7 条 · 均已修复并复核）

> 全部由本报告作者在验收时发现；修复提交均在 `c56145d9` 之前，最终验收对象已包含修复。

| # | 严重度 | 内容 | 修复 |
|---|---|---|---|
| A | **真缺陷**（本 change 引入）| 6 处 g++ fallback 只改 `GXX_BIN=g++-14`、**漏改 `GCC_BIN`** ⇒ `gcc-12` + `g++-14` 错配（`ln -sf /usr/bin/gcc-12 /usr/local/bin/gcc` 会 shadow 掉可用的 gcc）| `178fd430`（整体改为统一 g++-14，gcc 侧同步）|
| B | 依据不实 | 文档称「noble 上 `g++-12` 已不在 main ⇒ 原 fallback 会装不上」。实测 `packages.ubuntu.com/noble/g++-12` = **12.4.0-2ubuntu1~24.04.1**（**universe**）存在；`g++-14` 同样在 universe ⇒ 换版本不改变 main/universe 处境 | `178fd430`（三份文档校正）|
| C | 登记依据不实（方向相反）| `test_rv32i_mem_backpressure` 改动前**无 TIMEOUT 属性**（`add_catch_test` 只设 LABELS；仓内无 `DART_TESTING_TIMEOUT`/`--timeout`）⇒ 实测 ctest 3.28 对无 TIMEOUT 的测试**不施加超时**（`cmake -E sleep 1600` 跑满 1600.01 s 未被杀）⇒ 该行实为**新增上限（收紧）**，非「300→600 抬预算」| `178fd430`（`action` 改 `baseline`、`review_by=-`、note 与三份文档校正）|
| D | 文档不一致 | `docs/developer_guide/verilator-integration.md` 的 Ubuntu 安装行仍含 `zlibc` ⇒ 迁移后照抄在 noble 会失败 | `178fd430` |
| E | 改名遗留 | `runtime-budget-registry.tsv` 注释头仍写旧 change 名 `debug-leg-hardening-2026-12` | `178fd430` |
| F | **既有缺陷**（非本次引入）| 守卫脚本 `mktemp -d "${TMPDIR:-/tmp/opencode}/..."`：`/tmp/opencode` 是开发机约定，runner 上不存在（`build-and-test` 里靠 `verify_address_map_single_truth.sh` 的 `mkdir -p` 副作用才没炸 ⇒ 隐藏顺序耦合）| `84d2a773`（`ci.yml` 顶层 `TMPDIR: /tmp`）|
| G | **既有缺陷**（非本次引入）| 根 `CMakeLists.txt` 的 `CPPHDL_VERILATOR_{DIR,WRAPPER,BIN}` 赋值在 `add_subdirectory(examples)` **之后** ⇒ example 侧测试的 ctest PATH 注入（`_soc_vl_path_env`）恒为空 ⇒ `test_rv32i_hier_rtl` 报 `sh: 1: verilator: not found` | `c56145d9`（三处赋值前移；`build`（ON）生成的 `CTestTestfile.cmake` 已确认 PATH 末尾带 `verilator-install/bin`，`build-debug`（OFF）仍为 `""`）|

> F/G 是**既有**缺陷：`nightly-verilator` 自 2026-11-27 起每轮 `schedule` 都失败，真因是
> `E: Unable to locate package zlibc`（22.04 也没有该包，由本 change 的 C 块修掉）；
> 修掉后才依次暴露 F、G。AC9 要求「dispatch 一次成功」，故两者在本 change 内修掉，
> 并在 proposal 的 E/F 块如实登记为「既有缺陷 · 由 AC9 暴露」。

## 边界与错误路径（第 4 步）

- **包可用性**：noble 上 `g++-13`/`g++-14`/`gcc-14`/`software-properties-common`/`libfl2`/
  `libfl-dev`/`liblzma-dev`/`libsystemd-dev`/`libgmp-dev`/`help2man`/`autoconf`/`flex`/`bison`
  均存在；`zlibc` **不存在**（已删）；`apt.llvm.org/noble` 的
  `llvm-toolchain-noble-22` 索引里 `llvm-22-dev`/`clang-22`/`clang-tidy-22` 均存在
- **符号链接语义**：`find_program` 的搜索顺序实测为「PATH 目录 → `/usr/local/bin` → `/usr/bin`」
  （`--debug-find` 逐条列出）；`/usr/local/bin` 在 `/usr/bin` 之前 ⇒ `cc` 链接生效。
  CI 日志的 `C compiler identification is GNU 14.2.0` 是最终确证
  （22.04 时代为 **C=11 / C++=13** 的混编 —— 本 change 顺带修好）
- **排除正则不误伤**：全仓名含 `test_rv32i_official_suite_` 的 ctest **恰好 4 个**
- **排除完整性**：仅 `build-and-test` 有 matrix（Release+Debug）；其余 job 全 Release ⇒
  Debug 侧无第二处跑 official suite 的路径；`nightly-verilator` 的
  `ctest --test-dir build`（无 `-E`）与 `pr-verilator-fast` 的 `-L verilator_e2e` 均为 Release
- **不改判定的负面证据**：无 `continue-on-error` / `|| true` / `-Wno-fatal` / `set +e` / `exit 0`
  新增；无 step 被删除

## 遗留清扫结果（第 5 步）

| 项 | 结果 |
|---|---|
| 旧 change 名残留（`debug-leg-hardening-*` / `debug-leg-drop-official-suite-*`）| ✅ 0（全仓，排除 `build/` 与 `.git/`）|
| `zlibc` 残留（`docs/` + `AGENTS.md`，排除 `docs/archive`）| ✅ 只剩**说明性**文字（CHANGELOG 记「已删」、verilator-integration.md 记「已移除」）|
| `diff` 里的 TODO / FIXME / 临时调试输出 | ✅ 0 |
| 被 skip 的测试 / 未替换的 mock | ✅ 无（本次零测试源改动）|
| 注释掉的代码 | ✅ 无 |

## 证据边界（如实登记）

- **断言覆盖「official suite 0/55」未由 verifier 独立复现**：该数据是 builder 用
  `-O0 --coverage` + `gcov` 实测（proposal 的判据依据表）。verifier 只独立复核了**结构前提**
  （55 条 `assert()` 全在 `include/bv/**`，`include/cpu/**` 与 `src/**` 为 0），并确认
  official suite 的 TU **确实**包含 14 个 `include/bv` 头 ⇒ 「0/55」**不是结构性必然**，
  而是依赖实测结论。若要独立复现需重跑全量 coverage 构建 + 官方套件（成本 ≈ 30+ min/组）。
- **AC5 的跨机比较**：基线 32.5 min 与 13.8 min 来自**同速机**；24.6 min 来自**约 1.9× 慢机**
  （各测试同比 1.72–2.05×）。两者都显著低于基线，但「慢机 24.6 min」不能直接与「快机 32.5 min」相减。

## 已用轮次与结论

- **已用轮次**：1 / 3（`RDDF_VERIFIER_MAX_LOOPS` 对齐值 3）
- **结论**：**AC1–AC10 全部 PASS**，无失败项 ⇒ 无需路由回 build
- **建议**：进入归档（`openspec archive -y`，`.openspec.yaml` 已声明 `skip_specs: true`）
