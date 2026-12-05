# Verilator Integration

CppHDL can build and link against the Verilator cycle-accurate simulator
through a git submodule, so three-way performance comparisons
(interpreter / JIT / Verilator) run end-to-end with no manual `apt
install verilator` step.

## Quick start

After a fresh clone:

```bash
git submodule update --init --recursive
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc) --target verilator   # 10-30 min cold
cmake --build build -j$(nproc)
./build/tests/benchmark/perf_tests --tc=07 --report=json
```

The Verilator column in the resulting `perf_results.json` will show
`status: "PASS"` rows instead of `UNSUPPORTED`.

If you cloned without submodules, `./scripts/init-submodules.sh` is
a convenience wrapper that runs the init + a sanity check.

## Supported platforms

| Platform | `BUILD_VERILATOR=OFF` | `BUILD_VERILATOR=ON` |
|---|---|---|
| Linux | ✅ | ✅ **verified**（CI `pr-verilator-fast` / `nightly-verilator`）|
| macOS | ⚠️ 可编译，**CI 不覆盖** | ❌ **explicitly excluded** |
| Windows | ⚠️ 可编译，**CI 不覆盖** | ❌ **explicitly excluded** |

⚠️ **CI 的平台范围 = 仅 Ubuntu**（2026-11-03 用户裁决：「CI只做ubuntu系统,
macos/windows不做」）⇒ ⇒ macOS-14 的 leg **已从 `build-and-test` 矩阵移除**，
Windows-2022 不排期 ⇒ ⇒ 上表的 macOS / Windows 两行**没有 CI 证据**，
只是「本仓代码在这些平台上仍可编译（`BUILD_VERILATOR=OFF`）」的陈述。
⇒ ⇒ 想让 CI 覆盖多平台 = **独立立项**。

⚠️ **显式排除是刻意的**（2026-11-03 裁决）：`BUILD_VERILATOR=ON` 在 macOS / Windows
上会在 **configure 期** `FATAL_ERROR`，给出可行动的报错，而不是在编译期或运行期以
难以归属的形式失败。判据是**平台**而不是「有没有 `std::expected`」：

1. 后端假定 POSIX 语义（`dlopen` / `libVtop.so` / fork-exec / `dlsym`）；
2. 公开头 `include/core/verilator_backend.h` 用 C++23 `std::expected`，而它**不是**
   「声称 C++23 就有」—— 例如 `clang++ 18 + libstdc++ 13` 下 `<expected>` 会被
   预处理器**整个跳过**（libstdc++ 的大门是 `__cpp_concepts >= 202002L`，clang 18
   报 `201907L`）。该头现在是**显式** `#error`（带可行方向），而不是
   `use of undeclared identifier 'std'`。

⇒ ⇒ 在 macOS / Windows 上请用 `-DBUILD_VERILATOR=OFF` 构建库与全部非 Verilator
测试。想让 Verilator 后端支持新平台 = **独立 work item**（需先解决 ① 与 ②，并把
`scripts/verify_header_self_contained.sh` 里 `stdlib:expected` 的豁免清掉 —— 那条
豁免在能力可用时会**自动过期转红**，这就是「真的修好了」的机械信号）。

## Host build dependencies

Verilator's build requires the following on the host system:

| Tool    | Required | Why |
|---------|----------|-----|
| `flex`  | YES      | Verilator's CMake uses bison+flex for parser generation |
| `bison` | YES      | Same as flex |
| `perl` ≥ 5.10.0 | YES | The wrapper at `bin/verilator` is a Perl script |
| `g++` ≥ 7      | YES | Compile Verilator's own sources |
| `make`         | YES | (or ninja) |
| `python3` ≥ 3.6 | YES | Verilator's code generation scripts |
| `autoconf`     | optional | Required for some optional features |
| `help2man`     | optional | For man page generation |
| `libsystemd-dev` | optional | For sd_notify support |

CMake's `find_program(... REQUIRED)` aborts the configure step at
the first missing tool with a clear error message. To skip the
Verilator build entirely (e.g. on a constrained CI runner), pass
`-DBUILD_VERILATOR=OFF`.

### Ubuntu

```bash
sudo apt install flex bison build-essential python3 perl git \
                autoconf help2man ccache \
                libfl2 libfl-dev liblzma-dev libsystemd-dev \
                libgmp-dev
```

> ⚠️ `zlibc` 已从本命令移除（2026-12-05）：Ubuntu 24.04 noble **无此包**，
> 且它不提供 zlib 头 —— 原本就是 22.04 时代的历史遗留。

### macOS

**Status: explicitly excluded**（2026-11-03 裁决 —— 见本文件 §Supported platforms）。

macOS 上 **`BUILD_VERILATOR=ON` 会在 configure 期 `FATAL_ERROR`**，这是刻意的：
后端假定 POSIX `dlopen` / `libVtop.so` 语义，且公开头用 C++23 `std::expected`
（并非所有工具链组合都提供）。

⇒ ⇒ macOS 上请用 `-DBUILD_VERILATOR=OFF`，库与全部非 Verilator 测试照常构建与运行。
⚠️ **CI 不覆盖 macOS**（2026-11-03 裁决：CI 只跑 Ubuntu）⇒ ⇒ 这条路径**没有 CI 证据**。

<details>
<summary>历史记录（2026-11 之前）：尝试过的 brew 依赖清单</summary>

```bash
brew install flex bison python3 gmp readline ccache help2man
```
</details>

## Build recipe

```bash
# Step 1: build Verilator (slow, ~10-30 min cold; seconds warm)
cmake --build build -j$(nproc) --target verilator

# Step 2: build CppHDL (fast)
cmake --build build -j$(nproc)

# Combined: both at once
cmake --build build -j$(nproc) --target verilator && \
    cmake --build build -j$(nproc)
```

`cmake --build build` (no target) only builds CppHDL artifacts —
Verilator is `EXCLUDE_FROM_ALL` for `ExternalProject_Add` and must
be targeted explicitly. This avoids re-walking Verilator's
dependency graph on every incremental build.

## PCH 与「自动 output-split」（**必读** · 工具链缺陷面）

> 关联 change：`verilator-pch-toolchain-fix-2026-11` · 机械判据 =
> `scripts/verify_verilator_pch.sh`（+ `--self-test` 负向对照）。

### 缺陷（2026-11-17 实测 · 已修）

vendored Verilator 走 **CMake** 构建 ⇒ 上游 **autoconf** 的 PCH 选项探测
（`third_party/verilator/configure.ac:704-712`）**没有变量源** ⇒ ⇒ 生成的
`verilated.mk` 里 `CFG_CXXFLAGS_PCH_I` 为**空** ⇒ ⇒ `VK_PCH_I_FAST` 只剩裸文件名 ⇒ ⇒
GCC 按**未知扩展名**把它当 **linker input** ⇒ ⇒
`g++: error: Vtb_xxx__pch.h.fast: linker input file not found`
⇒ ⇒ **任何「自动 output-split」的模型（> 20000 statements）C++ 构建必失败**。

- **触发条件**：Verilator 对大模型**自动** split（默认阈值 **20000 statements**，
  `V3Options.h:336`）⇒ ⇒ `VM_PARALLEL_BUILDS = 1` ⇒ ⇒ 用 PCH ⇒ ⇒ **中等以上模型必中**。
- **与本仓 HDL 无关**：给 **counter**（40 行 Verilog）加 `--output-split 200` 可同型复现。
- **影响面**：`scripts/verify_examples_rtl_sim.sh`（rv32i_soc）**与**
  `src/core/verilator_backend.cpp` 的 `verilator --cc`（**不带** split flag ⇒ 同样暴露）。

### 修复形态（**仓内 CMake 层** · 零 submodule 改动）

`CMakeLists.txt` 的 `ExternalProject_Add(verilator … CMAKE_ARGS …)` **注入两个 configure
变量**（镜像上游 autoconf 的判定，按编译器族属取值）：

| 编译器族 | `CFG_CXXFLAGS_PCH_I` | `CFG_GCH_IF_CLANG` |
|---|---|---|
| GCC / GNU | `-include`（GCC 自动找 `<hdr>.gch`） | （空） |
| Clang | `-include-pch` | `.gch` |

⇒ ⇒ **零 submodule 改动** ⇒ ⇒ `git -C third_party/verilator status --short` 恒为空 ⇒ ⇒
升级 submodule **不会**丢补丁。
⚠️ **上游修法**（正解）= 给 verilator 上游提 PR（CMake 构建补这两个探测）⇒ ⇒
**升级 submodule 时 MUST 复核**本注入是否仍需要（可删则删）。

### 判据（机械可判）

```bash
bash scripts/verify_verilator_pch.sh            # ① 构建期指纹 + ② 强制 split 编译
bash scripts/verify_verilator_pch.sh --self-test # + ③ 负向对照（副本清空 flag ⇒ 必红）
```

- **① 构建期指纹**：`CFG_CXXFLAGS_PCH_I` 非空 **且** 与 `verilator -getenv CXX` 的族属匹配
  （⇒ ⇒ 「flag 选错族」会**立刻**红，而不是等某个大模型编译时才炸）；
- **② 行为**：现场生成一个**最小设计**（> 200 statements ⇒ 强制 split 后**真的** split）
  ⇒ 编译 rc=0 **且产出 `.gch`** ⇒ ⇒ 证明**真的**走了 PCH 路径（否则「模型太小没 split」也会绿）；
- **③ 负向对照**：把**安装根副本**的 flag 清空 ⇒ 同一编译**必红** ⇒ ⇒ 判据区分对错；
  ⚠️ 用**副本** ⇒ **真实安装产物零改动**。

### ⚠️ 别把绕行加回来

`scripts/verify_examples_rtl_sim.sh` **刻意不加** `--output-split 0` ⇒ ⇒ 护栏**真实覆盖**
「自动 split ⇒ PCH」这条编译路径 ⇒ ⇒ 工具链缺陷一回来就红。
（历史：`rtl-productization-surface-2026-11` 曾用 `--output-split 0` 绕行过该缺陷 ⇒ ⇒
代价 = 大模型退化成单个巨型 `.cpp` + 缺陷重新变成**潜伏 CI 红** ⇒ ⇒ 已由本 change 移除。）

## Where things live

| Path | Purpose |
|---|---|
| `third_party/verilator/` | Pinned submodule source (read-only) |
| `build/verilator-build/` | Verilator's own CMake out-of-tree build dir |
| `build/verilator-install/` | Verilator's install prefix — what we use at runtime |
| `build/verilator-install/bin/verilator` | Perl wrapper (what `--verilator=` points at) |
| `build/verilator-install/bin/verilator_bin` | C++ binary (invoked by the wrapper) |
| `build/verilator-install/include/` | Configured headers + `verilated.mk` (VerilatorRoot) |

`VERILATOR_ROOT` (set automatically by the wrapper from
`$RealBin/..`, AND explicitly injected by the ctest test
properties as belt-and-suspenders) is `${CMAKE_BINARY_DIR}/verilator-install`.

## Skipping Verilator

If you don't want to build Verilator (e.g. quick local iteration,
no time for the 30-min cold build, or missing host tools):

```bash
cmake -B build -DBUILD_VERILATOR=OFF
cmake --build build
./build/tests/benchmark/perf_tests --tc=07
```

## Quick perf regression check (CI-friendly subset)

For a CI-friendly three-way subset that exercises the canonical
Verilator regression surface (TC-07 XOR chain depth=10/100/1000 + TC-08
register chain) without the full `--all` runtime (~15-20 min), use the
dedicated `perf_three_way` ctest entry:

```bash
ctest --test-dir build -L verilator -R perf_three_way --output-on-failure
```

TIMEOUT 360s (~6 min cold with verilator first build, ~3 min warm).
This is the ctest level that the nightly Verilator job picks up; you do
not need to invoke `perf_tests` directly for a smoke test.

> **verilator-issue-25-fix (2026-09-23)**: `VerilatorBackend::eval_sequential`
> now performs a 2-step clock toggle (`clk=1` → `eval_fn_` → `clk=0` →
> `eval_fn_`) per cycle so Verilator's `VlClockSig`/`__Vclklast__` edge
> detection fires `always_ff @(posedge clk)` blocks. The clock Vtop
> field is written directly via `clock_field_ptr_` (NOT round-tripped
> through `data_map_`); `sync_inputs_to_vtop(exclude_clock=true)` and
> `sync_outputs_from_vtop()` both skip clock/reset (infrastructure).
> Before the fix, `always_ff` blocks never fired and counter-style
> regressions read 0 even though `eval()` was called. After the fix,
> TC-07 depth=1000 verilator runs at ~580 ticks/sec (vs ~34 ticks/sec
> in the broken baseline).

> Note: `perf_three_way` does **not** inject `VERILATOR_ROOT` into the
> spawned process — the verilator wrapper self-sets it from its own
> resolved path, and an injected value that disagrees with the actual
> install location triggers `%Error: Open of ...` in `make`.

The Verilator column in the report will show `UNSUPPORTED` with
`skip_reason: "verilator not found on PATH"`, exactly as it did
before this integration.

## Re-pin to a newer Verilator

```bash
git ls-remote --tags https://github.com/verilator/verilator.git | \
    grep -E 'refs/tags/v[5-9]\.[0-9]+(\.[0-9]+)?$' | \
    awk -F/ '{print $NF}' | sort -V | tail -1
# Update the submodule pointer
cd third_party/verilator
git fetch origin tag <TAG>  # explicit tag refspec
git checkout <TAG>
cd ../..
# Commit
git add third_party/verilator && git commit -m "build: bump verilator to <TAG>"
# Re-build
rm -rf build/verilator-install
cmake --build build -j$(nproc) --target verilator
```

## Troubleshooting

**`cmake --build build --target verilator` fails with "Perl 5.006_001
required":** Your system's perl is too old. Install a newer perl
(Ubuntu: `sudo apt install perl`, macOS: ships with a recent enough
perl by default).

**Build fails with "sh: 1: bison: not found" or "sh: 1: flex: not
found":** Re-run `cmake -B build` after installing the missing
tool — the `find_program(... REQUIRED)` will now pass.

**`perf_tests` shows verilator rows as `UNSUPPORTED` even after a
successful Verilator build:** Check that
`build/verilator-install/bin/verilator` exists and is executable.
Re-run `cmake -B build` to refresh the cached `CPPHDL_VERILATOR_*`
paths.

**Verilator's own build fails with "bison: /usr/share/bison/m4sugar/m4sugar.m4:
cannot open: No such file or directory"** (or any `m4sugar.m4` /
`bisonpre: %Error` message): the `bison` binary has its **data directory
compiled in** (`/usr/share/bison`), and your machine's bison actually
lives in a different prefix. Bison honours **`BISON_PKGDATADIR`**
(not `BISON_PKGDATA`) and `M4` for that:

```bash
export BISON_PKGDATADIR=<prefix>/share/bison
export M4=<prefix>/bin/m4
cmake --build build --target verilator
```

⚠️ CMake's ExternalProject calls bison by its **absolute** path ⇒ a
`bison` wrapper script on `PATH` does **not** help ⇒ the env vars MUST be
exported for the build. Symptom of the missing vars: the `verilator`
target fails while the rest of the project builds fine, and every
`verilator_e2e` ctest entry then fails.

**Generated `obj_dir/Makefile` fails with "verilated.mk: No such
file or directory":** `VERILATOR_ROOT` is not set to the install
prefix (only relevant when `BUILD_VERILATOR=ON`). The ctest test
properties set this automatically; manual invocations need
`VERILATOR_ROOT=<build>/verilator-install`.
