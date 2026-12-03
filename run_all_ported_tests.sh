#!/usr/bin/env bash
# ============================================================
# @file run_all_ported_tests.sh
# @brief 运行所有 SpinalHDL 移植示例的 main() 自测并验证
#
# 用法: ./run_all_ported_tests.sh [build_dir]
#   build_dir: 构建目录，默认为 build
#   --self-test: 判别力自证（构造 fixture ⇒ 断言本护栏的超时/失败/登记语义）
#
# 返回值: 0=全部通过, 非0=有失败
#
# ⚠️ **这是仓库的 PHASE COMPLETION GATE 命令**（见根 AGENTS.md 的
#    「PHASE COMPLETION GATE」表格与 COMMANDS 段）⇒ 它的语义变更会影响
#    每个人的本地验收流程。
#
# ──────────────────────────────────────────────────────────────────────────
# 单一来源（Single source of truth）
# ──────────────────────────────────────────────────────────────────────────
# 被跟踪的 example 集合只有**一处**：`examples/CMakeLists.txt` 的
# `CH_TRACKED_EXAMPLE_TARGETS` ⇒ 它同时驱动
#   ① 构建侧的聚合 target `all-examples`（examples/CMakeLists.txt 末尾）
#   ② 运行侧的本脚本
#
# ⚠️ 为什么要单一来源：曾经本脚本硬编码 28 行 `run_test`、各子目录各自
# `add_executable`、`grep '^int main'` 又给出 32 个源文件 ⇒ **三份清单**。
# 漂移方向不对称：「脚本里有、CMake 里没有」能被「缺失二进制 = 失败」抓到；
# 而「**CMake 里有、脚本里没有**」（新 example 忘了加进护栏）**永远静默**
# ⇒ 那正是本护栏要治的病在护栏自身上的复现。
#
# ──────────────────────────────────────────────────────────────────────────
# 三条守恒规则（与 samples 护栏 scripts/run_all_samples.sh 同构）
# ──────────────────────────────────────────────────────────────────────────
#   C1 (registration consistency): `examples/` 下每个 main() 程序 MUST 要么
#       在 CH_TRACKED_EXAMPLE_TARGETS 里，要么登记在
#       `examples/disabled_examples.txt`（带理由 + 归位条件）。两边都没有
#       ⇒ FAILURE。
#
#   C2 (count conservation): 实际执行的 example 数 MUST 等于跟踪数。
#       不等 ⇒ FAILURE，不是 skip。
#
#   C3 (missing binary): 被跟踪的 example 二进制不存在 ⇒ FAILURE。
#       ⚠️ 缺失**不得中止整轮** —— 中止会让后续 example 从不执行 ⇒
#       受护集合**静默缩面**（比 skip 更坏：skip 至少会出现在汇总里）。
#
# 豁免（KNOWN_FAILING）用于「已知失败」的 example。它们**不被跳过** ——
# 仍被执行，作为 stale 探针：
#   - 它们的失败**不计入**失败总数
#   - 但若被豁免的 example 转绿，则报为 **STALE** 豁免并**计为失败**
#     （豁免不得比它的根因活得更久）
#   - 每条豁免都以 `::notice` 打印 ⇒ 豁免**不是静默的**
#
# 仅使用 bash + sed/grep/find（可移植于 ubuntu-22.04 / macos-14）。
# ============================================================
set -euo pipefail

# `SCRIPT_DIR` = 脚本自身所在目录（helper 脚本从这里找，**不随数据根漂移**）；
# `REPO_ROOT` = 数据根（examples/ + .rddf/）。⚠️ `RB_REPO_ROOT` 只用于**自证
# fixture**（V2：构造必超时用例 ⇒ 护栏必红），正常运行 MUST 不设它。
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="${RB_REPO_ROOT:-$SCRIPT_DIR}"
cd "$REPO_ROOT"

SELF_TEST=0
if [ "${1:-}" = "--self-test" ]; then
    SELF_TEST=1
    shift
fi

BUILD_DIR="${1:-${BUILD_DIR:-build}}"
EXAMPLES_DIR="$REPO_ROOT/examples"
LOG_DIR=""
TIMEOUT_SECONDS="${EXAMPLE_TIMEOUT_SECONDS:-30}"

# ---------------------------------------------------------------------------
# Known-failing examples. Each entry: "<example> <TAB> <root cause> <TAB>
# <related change / issue> <TAB> <invalidation condition>".
#
# The invalidation condition MUST be decidable: whoever fixes the root cause
# MUST remove the line here (the guard will then fail with a STALE exemption
# if the line is left behind after the example goes green).
#
# ℹ️ 2026-10-22: the baseline is 28/28 GREEN (measured on pristine HEAD)
#    ⇒ this list is EMPTY. It is kept as the mechanism, not as data: the
#    moment an example legitimately starts failing, it MUST be registered
#    here (with a root cause and an invalidation condition) rather than
#    silently skipped.
# ---------------------------------------------------------------------------
KNOWN_FAILING=()

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[0;33m'
NC='\033[0m'

# ---------------------------------------------------------------------------
# --self-test：判别力自证（ADR-085 D1 / D4 · V2）
#
# 五条断言（每条都由一个 fixture 触发 ⇒ 期望的退出码 / 报告形态）：
#   ① 必超时的 example ⇒ **门内仍判红**（退出码 ≠ 0）+ 报告类目是 `TIMEOUT`
#      （**不是** `FAIL`）+ MUST 报出实测耗时；
#   ② 正常 example ⇒ 绿（退出码 0）；
#   ③ 非超时的失败 ⇒ 计入 `FAIL`（与 `TIMEOUT` 分开计数）；
#   ④ 登记表缺失 ⇒ **启动即红**（D4 fail-closed）；
#   ⑤ 登记表的例外行过了复核期 ⇒ **启动即红**（D4 fail-closed）。
#
# ⚠️ ① 是 ADR-085 D1 的**禁止形态**的反向判据：若有人把「超时」从最终判红
#    条件里去掉（变成「超时不计数 ⇒ exit 0」）⇒ ① 期望的退出码从 1 变 0
#    ⇒ ⇒ **本自证转红** ⇒ ⇒ D1 的红线从此有机械护栏（不靠人读代码）。
# ⚠️ fixture MUST 提供一张**合法**的登记表（`RB_REGISTRY`）⇒ ⇒ 它同样被校验
#    ⇒ ⇒ 没有「跳过校验」的开关（那正是 D5 禁止的形态）。
# ---------------------------------------------------------------------------
self_test() {
    local fails=0
    # ⚠️ trap 的目标 MUST 是**全局**变量：`local` 变量在函数返回后即出作用域
    #    ⇒ 脚本退出时 EXIT trap 会撞上 `set -u` 的 unbound variable。
    SELF_TEST_TMP="$(mktemp -d)"
    trap 'rm -rf "$SELF_TEST_TMP"' EXIT INT TERM
    local tmp="$SELF_TEST_TMP"

    local HDR='#COLUMNS: key layer build_config measured_s basis budget_s action review_by machine note'

    # 建一个 fixture 仓根：1 个被跟踪的 example + 一张登记表。
    # $1=fixture 目录  $2=example 名  $3=example 脚本正文  $4=登记表数据行（可空）
    mk_fixture() {
        local dir="$1" name="$2" body="$3" row="$4"
        mkdir -p "$dir/examples" "$dir/build/examples"
        printf 'set(CH_TRACKED_EXAMPLE_TARGETS\n    %s\n)\n' "$name" > "$dir/examples/CMakeLists.txt"
        printf '%s\n' "$body" > "$dir/build/examples/$name"
        chmod +x "$dir/build/examples/$name"
        {
            printf '%s\n' "$HDR"
            [ -n "$row" ] && printf '%s\n' "$row"
        } > "$dir/registry.tsv"
    }

    expect() {
        local label="$1" want_rc="$2" want_grep="$3" out="$4" rc="$5" ok=1
        [ "$rc" = "$want_rc" ] || ok=0
        if [ -n "$want_grep" ]; then
            grep -aqE "$want_grep" "$out" || ok=0
        fi
        if [ "$ok" -eq 1 ]; then
            printf "  ${GREEN}PASS${NC}  %s（exit %s）\n" "$label" "$rc"
        else
            printf "  ${RED}FAIL${NC}  %s（exit %s，期望 exit %s / grep '%s'）\n" \
                "$label" "$rc" "$want_rc" "$want_grep"
            fails=$((fails + 1))
        fi
    }

    echo "=== run_all_ported_tests --self-test（ADR-085 D1/D4 判别力）==="

    # ① 必超时 ⇒ 判红 + TIMEOUT 类目 + 报 elapsed
    local d1="$tmp/case1"
    mk_fixture "$d1" selftest_slow '#!/bin/sh
sleep 5' "selftest_slow	guard-example	any	0.5	measured	1	baseline	-	self-test	fixture"
    local out1="$tmp/out1"
    set +e
    RB_REPO_ROOT="$d1" RB_REGISTRY="$d1/registry.tsv" \
        bash "$SCRIPT_DIR/run_all_ported_tests.sh" "$d1/build" > "$out1" 2>&1
    local rc1=$?
    set -e
    expect "timeout ⇒ 门内仍判红" 1 "TIMEOUT \(>1s, elapsed [0-9]+s\)" "$out1" "$rc1"
    expect "timeout ⇒ 独立类目（TIMEOUT: 1 / FAIL: 0）" 1 "TIMEOUT:[[:space:]]+1" "$out1" "$rc1"
    grep -aqE "FAIL:[[:space:]]+0" "$out1" || {
        printf "  ${RED}FAIL${NC}  timeout MUST NOT 被计入 FAIL（类目单列）\n"; fails=$((fails + 1)); }

    # ② 正常 ⇒ 绿
    local d2="$tmp/case2"
    mk_fixture "$d2" selftest_ok '#!/bin/sh
exit 0' "selftest_ok	guard-example	any	0.5	measured	10	baseline	-	self-test	fixture"
    local out2="$tmp/out2"
    set +e
    RB_REPO_ROOT="$d2" RB_REGISTRY="$d2/registry.tsv" \
        bash "$SCRIPT_DIR/run_all_ported_tests.sh" "$d2/build" > "$out2" 2>&1
    local rc2=$?
    set -e
    expect "正常 example ⇒ 绿" 0 "PASS:[[:space:]]+1" "$out2" "$rc2"

    # ③ 非超时的失败 ⇒ 计入 FAIL（与 TIMEOUT 分开）
    local d3="$tmp/case3"
    mk_fixture "$d3" selftest_fail '#!/bin/sh
exit 3' "selftest_fail	guard-example	any	0.5	measured	10	baseline	-	self-test	fixture"
    local out3="$tmp/out3"
    set +e
    RB_REPO_ROOT="$d3" RB_REGISTRY="$d3/registry.tsv" \
        bash "$SCRIPT_DIR/run_all_ported_tests.sh" "$d3/build" > "$out3" 2>&1
    local rc3=$?
    set -e
    expect "非超时失败 ⇒ 判红且计入 FAIL" 1 "FAIL:[[:space:]]+1" "$out3" "$rc3"

    # ④ 登记表缺失 ⇒ 启动即红（D4 fail-closed）
    local out4="$tmp/out4"
    set +e
    RB_REPO_ROOT="$d2" RB_REGISTRY="$tmp/does-not-exist.tsv" \
        bash "$SCRIPT_DIR/run_all_ported_tests.sh" "$d2/build" > "$out4" 2>&1
    local rc4=$?
    set -e
    expect "登记表缺失 ⇒ 启动即红" 1 "runtime budget registry is missing/invalid/stale" "$out4" "$rc4"

    # ⑤ 例外行过了复核期 ⇒ 启动即红（D4 fail-closed）
    local d5="$tmp/case5"
    mk_fixture "$d5" selftest_stale '#!/bin/sh
exit 0' "selftest_stale	guard-example	any	0.5	measured	10	raise-with-registration	2000-01-01	self-test	fixture"
    local out5="$tmp/out5"
    set +e
    RB_REPO_ROOT="$d5" RB_REGISTRY="$d5/registry.tsv" \
        bash "$SCRIPT_DIR/run_all_ported_tests.sh" "$d5/build" > "$out5" 2>&1
    local rc5=$?
    set -e
    expect "例外过复核期 ⇒ 启动即红" 1 "runtime budget registry is missing/invalid/stale" "$out5" "$rc5"

    echo ""
    if [ "$fails" -eq 0 ]; then
        printf "${GREEN}✅ run_all_ported_tests --self-test: PASS（5 条断言全绿）${NC}\n"
        return 0
    fi
    printf "${RED}❌ run_all_ported_tests --self-test: %s 条断言未通过${NC}\n" "$fails" >&2
    return 1
}

if [ "$SELF_TEST" -eq 1 ]; then
    self_test
    exit $?
fi

if [ ! -d "$BUILD_DIR" ]; then
    echo "ERROR: Build directory '$BUILD_DIR' not found"
    echo "Run: cmake -B build && cmake --build build"
    exit 1
fi
BUILD_DIR_ABS="$(cd "$BUILD_DIR" && pwd)"

if [ ! -d "$BUILD_DIR_ABS/examples" ]; then
    echo "ERROR: example binary directory '$BUILD_DIR_ABS/examples' not found"
    echo "Run: cmake -B build && cmake --build build --target all-examples"
    exit 1
fi

LOG_DIR="$BUILD_DIR_ABS/logs/examples"
mkdir -p "$LOG_DIR"

# ---------------------------------------------------------------------------
# ADR-085 D4：预算登记表 MUST 存在、schema 合法、且没有过期未复核的例外
# （fail-closed）。本护栏是它的消费者之一 ⇒ 表坏了 ⇒ 本护栏判红
# （MUST NOT「表读不到 ⇒ 跳过 ⇒ 绿」，那正是 ADR-085 D5 禁止的形态）。
# ⚠️ 没有「跳过校验」的开关：自证 fixture 通过 `RB_REGISTRY=<fixture 表>`
#    提供一张**合法**表（它同样被校验），而不是绕过校验。
# ---------------------------------------------------------------------------
if ! bash "$SCRIPT_DIR/scripts/verify_runtime_budget_registry.sh" --check >/dev/null; then
    printf "${RED}ERROR: runtime budget registry is missing/invalid/stale${NC}\n" >&2
    echo "       ⇒ 先修 .rddf/checks/runtime-budget-registry.tsv（ADR-085 D4 fail-closed）" >&2
    exit 1
fi

# 单条 example 的预算：登记表 `guard-example` 行优先，否则用脚本默认值。
# 登记表不存在 / 无该行 ⇒ 默认值（真实运行已由上面的 fail-closed 检查保证表存在）。
example_budget() {
    local name="$1" b
    b="$(bash "$SCRIPT_DIR/scripts/verify_runtime_budget_registry.sh" --lookup "$name" any 2>/dev/null || true)"
    if [ -n "$b" ]; then
        printf '%s' "$b"
    else
        printf '%s' "$TIMEOUT_SECONDS"
    fi
}

# ⚠️ The examples write their generated Verilog / waveform dumps into the
# **current working directory** (counter.v, 各 example 的 RTL 发射产物, …).
# The script has always run them from the build directory so that those
# artifacts land in build/ and not in the repository root.
# (`.gitignore` covers `*.v` but NOT `*.vcd` ⇒ running from the repo root
# would litter it with untracked waveform files.)
cd "$BUILD_DIR_ABS"

# Portable timeout: GNU `timeout` does not exist on macOS by default
# (coreutils provides `gtimeout` there).
if command -v timeout >/dev/null 2>&1; then
    TIMEOUT_BIN="timeout"
elif command -v gtimeout >/dev/null 2>&1; then
    TIMEOUT_BIN="gtimeout"
else
    echo "ERROR: neither 'timeout' nor 'gtimeout' is available."
    echo "       On macOS: brew install coreutils   (provides gtimeout)."
    echo "       Without a timeout a hanging example would block CI forever."
    exit 1
fi

# ---------------------------------------------------------------------------
# Source of truth: the tracked example set.
#
# Parses `set(CH_TRACKED_EXAMPLE_TARGETS …)` from examples/CMakeLists.txt.
# `# PHASE:` comments inside the block are display-only section markers.
# (Mirrors scripts/run_all_samples.sh:95-99, which parses the same way out
#  of samples/CMakeLists.txt.)
# ---------------------------------------------------------------------------
tracked_examples() {
    sed -n '/set(CH_TRACKED_EXAMPLE_TARGETS/,/^)/p' "$EXAMPLES_DIR/CMakeLists.txt" \
        | sed -n 's/^    # PHASE: \(.*\)$/PHASE|\1/p; s/^    \([A-Za-z0-9_]*\)$/EX|\1/p'
}

# Every example target's binary is named after the target itself
# (CMake's default output name) ⇒ locate it by name under build/examples/.
find_binary() {
    local target="$1" hit
    hit="$(find "$BUILD_DIR_ABS/examples" -type f -name "$target" 2>/dev/null | head -1)"
    if [ -n "$hit" ] && [ -x "$hit" ]; then
        printf '%s' "$hit"
    fi
}

# Every built example program, keyed by its CMake target name (CMake names
# the output after the target ⇒ the binary's basename IS the target name).
#
# ⚠️ Why the *built* set and not the *source* set: the target name and the
# source file name differ in 16 of the 28 tracked examples
# (`counter.cpp` → `counter_example`, `stream_fifo_example.cpp` →
# `fifo_stream_example`, …) ⇒ comparing source names against target names
# would false-positive on every one of them.
built_example_programs() {
    find "$BUILD_DIR_ABS/examples" -type f -perm -u+x 2>/dev/null \
        | while read -r _p; do basename "$_p"; done | sort -u
}

disabled_examples() {
    [ -f "$EXAMPLES_DIR/disabled_examples.txt" ] || return 0
    grep -v '^[[:space:]]*#' "$EXAMPLES_DIR/disabled_examples.txt" \
        | grep -v '^[[:space:]]*$' \
        | cut -f1
}

# 已注册进 CTest 的测试名。
# ⚠️ 2026-10-23 (change `riscv-mini-test-triage-2026-10`): example 内的
# Catch2 测试 target 现在通过 `add_test` 进 CTest => 它们**是构建产物**,
# 但运行覆盖由 **CTest** 提供 (不是本护栏) => 「已构建但未跟踪」检查必须
# 认得 CTest 这个归属, 否则会把已被 CTest 覆盖的测试误判为「无归属」
# (数量随 CTest 变化 ⇒ 刻意不写死数字)。
# 判据用 `ctest -N` (CTest 条目的**唯一真相**), 而不是解析 CMake 源码。
# 一个名字是否仍是**已声明**的 CMake target（跨所有 CMakeLists）。
# ⚠️ 用于区分两种「已构建但无归属」：
#   ① target 仍在 CMake 里但没有任何归属 ⇒ **真问题**（UNTRACKED）；
#   ② target 已从 CMake 里**删除**、只是构建目录残留了旧二进制
#      ⇒ **陈旧产物**（STALE ARTIFACT），不是归属问题（清一下 build 目录即可）。
#    2026-10-23（change `riscv-mini-test-triage-2026-10`）新增该区分：
#    删掉若干个 target 后，本地旧构建目录里的孤儿二进制会让 C1 报一串
#    「无归属」，而其中没有一个是真实问题 ⇒ 报告误导。
# 已声明的 target 集合 —— 优先用**构建系统自己的**列表，它对 CMake 的语法变体免疫：
# 一个**多行**声明 `add_executable(\n  name\n  src)` 用文本正则匹配会漏
# （实测：真实程序被误判成 STALE-ARTIFACT ⇒ **静默掩盖真问题**），
# 而构建系统必然认得它。
#
# ⚠️ 「权威来源」**随生成器而变**（实测，勿过度声明）：
#   - Unix Makefiles：`cmake --build <dir> --target help` 输出 `... <name>` ⇒ 完整；
#   - Ninja：同一个命令**只列 convenience targets**（`all` / `clean` /
#     `edit_cache` / …），**不含**用户 target ⇒ 该来源在 Ninja 下是**空壳**；
#     真正的权威来源是 `ninja -t targets`。
#   ⇒ 两条都试，并集使用；都拿不到时回退文本匹配（回退只会说「declared」
#     ⇒ 最坏把陈旧产物报成 UNTRACKED（吵但安全））。
#
# ⚠️ 缓存 MUST 落到**文件**（而不是 shell 变量）：变量在管道子 shell 里赋值
#    不会回流父 shell（实测 `f | grep -q x` 内赋值后父 shell 仍为空）⇒
#     缓存变空壳 ⇒ 每次调用都跑一次外部进程（O(N) 次）。
DECLARED_TARGETS_FILE=""
declared_targets_init() {
    [ -n "$DECLARED_TARGETS_FILE" ] && return 0
    DECLARED_TARGETS_FILE="$(mktemp)"
    # ⚠️ 临时文件 MUST 清理（否则每次运行在 `$TMPDIR` 泄漏一个文件）。
    trap 'rm -f "$DECLARED_TARGETS_FILE"' EXIT INT TERM
    {
        # Ninja（若该构建目录是 Ninja 生成的）
        if [ -f "$BUILD_DIR_ABS/build.ninja" ] && command -v ninja >/dev/null 2>&1; then
            ( cd "$BUILD_DIR_ABS" && ninja -t targets 2>/dev/null ) \
                | sed -n 's/^\([^:][^:]*\):.*/\1/p'
        fi
        # Makefiles（`... <name>`）；Ninja 下这里只会得到 convenience targets，无害
        cmake --build "$BUILD_DIR_ABS" --target help 2>/dev/null \
            | sed -n -e 's/^\.\.\. //p' -e 's/^\([A-Za-z0-9_.-][A-Za-z0-9_.-]*\): .*/\1/p'
    } | sed -e 's/[[:space:]]*$//' -e '/^$/d' | sort -u > "$DECLARED_TARGETS_FILE"
}

is_declared_target() {
    local want="$1" f
    # ① 构建系统认得（权威）
    declared_targets_init
    if grep -qx -- "$want" "$DECLARED_TARGETS_FILE"; then
        return 0
    fi
    # ② 回退：文本匹配（把整个文件折成一行，多行声明也能匹配）。
    #    ⚠️ 回退只会说「declared」⇒ 最坏把陈旧产物报成 UNTRACKED（吵但安全）。
    # ⚠️ 收窄到 examples/ 域：本护栏是 examples 的护栏，而 CTest 的名字集是**全局**的
    #    ⇒ 若不过滤，一个与根 `tests/` 同名的 example 二进制会被判为「已声明/已注册」
    #    而侥幸通过（跨域同名风险）。
    # ⚠️ 先把「名字」提出来再 `grep -qx` 比对，**不要**把 `$want` 直接插进 ERE
    #    （target 名含 `.` / `+` 等元字符时会过度匹配）。
    for f in $(find "$EXAMPLES_DIR" -name CMakeLists.txt 2>/dev/null); do
        if awk '{printf "%s ", $0}' "$f" 2>/dev/null \
            | grep -oE '[A-Za-z_][A-Za-z0-9_]*[[:space:]]*\([[:space:]]*[A-Za-z_][A-Za-z0-9_]*' \
            | sed -E 's/.*\([[:space:]]*//' \
            | grep -qx -- "$want"; then
            return 0
        fi
    done
    return 1
}

ctest_registered_tests() {
    ctest --test-dir "$BUILD_DIR_ABS" -N 2>/dev/null \
        | sed -n 's/^[[:space:]]*Test[[:space:]]*#[0-9][0-9]*:[[:space:]]*//p' \
        | sort -u
}

exemption_text() {
    local want="$1" line
    for line in "${KNOWN_FAILING[@]}"; do
        if [ "$(printf '%s' "$line" | cut -f1)" = "$want" ]; then
            printf '%s' "$line" | cut -f2-
            return 0
        fi
    done
    return 1
}

is_exempted() {
    local want="$1" line
    for line in "${KNOWN_FAILING[@]}"; do
        if [ "$(printf '%s' "$line" | cut -f1)" = "$want" ]; then
            return 0
        fi
    done
    return 1
}

PASS=0
FAIL=0
TIMEOUT=0
TOTAL=0
EXECUTED=0
MISSING=0
STALE=0
declare -a FAIL_NAMES=()
declare -a TIMEOUT_NAMES=()
declare -a STALE_NAMES=()
declare -a MISSING_NAMES=()

echo "=========================================="
echo " SpinalHDL 移植示例验证（运行护栏）"
echo "=========================================="
echo "Build directory : $BUILD_DIR_ABS"
echo "Timeout         : ${TIMEOUT_SECONDS}s per example"
echo "Logs            : $LOG_DIR"
echo ""

# RTL 发射器（`examples-rtl-sim-coverage` E3/E5 · 方案 3 的 `emit_rtl_*` target）
# ⚠️ 它们**不是** example 程序（不跑 example 语义）⇒ ⇒ 不进 PASS 计数
#   ⇒ ⇒ 但 MUST 有**归属**（否则 C1 会报 UNTRACKED）⇒ ⇒ 归属载体 =
#   `.rddf/checks/examples-rtl-sim-targets.tsv` 的 `emitter` 列（**登记**而非豁免
#   ⇒ ⇒ 双向可查 ⇒ ⇒ 新增 emitter 忘了登记 ⇒ ⇒ C1 照样报 UNTRACKED）。
rtl_emitters() {
    local list="$REPO_ROOT/.rddf/checks/examples-rtl-sim-targets.tsv"
    [ -f "$list" ] || return 0
    # ⚠️ **列号 MUST 从机器可读表头推导**（`#COLUMNS` 行）⇒ ⇒ TSV 增删列时
    #   不会**静默指向别的列**。
    #   ⚠️ 2026-11-12 实测事故：本函数曾硬编码 `$4`（当时 `emitter` 恰在第 4 列）⇒
    #   TSV 插入 `component` 列后 ⇒ `$4` 变成 `component` ⇒ ⇒ 10 个 RTL 发射器
    #   **静默失去归属** ⇒ C1 报「10 个 program 无归属」⇒ ⇒ 根因是**列位置漂移**。
    #   表头形如 `#COLUMNS: target kind ... emitter ...` ⇒ **空格分隔** ⇒
    #   第 i 个名字 = 数据的第 i 列（无偏移 ⇒ 不差列）。
    local col
    col="$(grep -m1 '^#COLUMNS:' "$list" 2>/dev/null |
           awk '{for (i = 2; i <= NF; i++) if ($i == "emitter") { print i - 1; exit }}')"
    if [ -z "$col" ]; then
        echo "${RED}ERROR: $list 缺 \`#COLUMNS\` 机器可读表头 ⇒ 无法推导 emitter 列${NC}" >&2
        return 1
    fi
    grep -vE '^[[:space:]]*(#|$)' "$list" | awk -F'\t' -v c="$col" 'NF >= c { print $c }'
}

TRACKED_RAW="$(tracked_examples)"
TRACKED_NAMES="$(printf '%s\n' "$TRACKED_RAW" | sed -n 's/^EX|//p')"
TRACKED_COUNT="$(printf '%s\n' "$TRACKED_NAMES" | grep -c . || true)"

if [ "$TRACKED_COUNT" -eq 0 ]; then
    echo "${RED}ERROR: no tracked examples parsed from $EXAMPLES_DIR/CMakeLists.txt${NC}"
    echo "       (set(CH_TRACKED_EXAMPLE_TARGETS …) block not found or empty)"
    exit 1
fi

# ---------------------------------------------------------------------------
# C1: registration consistency
# ---------------------------------------------------------------------------
echo "--- C1: 注册一致性（每个已构建的 example 程序必须被跟踪或已登记）---"
CONSISTENCY_FAIL=0
STALE_ARTIFACTS=0
for prog in $(built_example_programs); do
    if printf '%s\n' "$TRACKED_NAMES" | grep -qx "$prog"; then
        continue
    fi
    if disabled_examples | grep -qx "$prog"; then
        continue
    fi
    # 已进 CTest 的测试 target 也有自动化运行归属（CTest）⇒ 不是「无归属」
    # ⚠️ 用 `> /dev/null` 而非 `grep -q`：`grep -q` 提前关管道 ⇒ 上游收
    #    SIGPIPE(141) ⇒ 在 `set -o pipefail` 下整条管道被判失败 ⇒ 误判。
    if ctest_registered_tests | grep -x "$prog" > /dev/null 2>&1; then
        continue
    fi
    # **RTL 发射器**（`emit_rtl_*`）⇒ ⇒ 有归属（登记在 RTL-sim 清单里）
    #   ⇒ ⇒ 但它**不是** example 程序 ⇒ ⇒ 不进 PASS 计数（见上）
    if rtl_emitters | grep -qx "$prog" > /dev/null 2>&1; then
        continue
    fi
    # 已从 CMake 里删除的 target ⇒ 构建目录残留的陈旧二进制（非归属问题）
    if ! is_declared_target "$prog"; then
        STALE_ARTIFACTS=$((STALE_ARTIFACTS + 1))
        printf "${YELLOW}  STALE-ARTIFACT  %s${NC}\n" "$prog"
        echo "      该 target 已从 CMake 中删除（不在任何 CMakeLists 里声明）"
        echo "      => 只是旧构建目录残留的二进制；清理 build 目录后即消失，不是归属问题"
        continue
    fi
    printf "${RED}  UNTRACKED  %s${NC}\n" "$prog"
    echo "      既不在 CH_TRACKED_EXAMPLE_TARGETS 里，也不在 examples/disabled_examples.txt 里"
    echo "      => 处置只有两种：① 可运行 => 补进 CH_TRACKED_EXAMPLE_TARGETS；"
    echo "                   ② 不可运行 => 登记进 examples/disabled_examples.txt"
    CONSISTENCY_FAIL=$((CONSISTENCY_FAIL + 1))
done
# 反向：被跟踪集合里若有一个**已登记为禁用** ⇒ 双重登记 ⇒ stale ⇒ 失败
for prog in $(disabled_examples); do
    if printf '%s\n' "$TRACKED_NAMES" | grep -qx "$prog"; then
        printf "${RED}  DOUBLE-REGISTERED  %s${NC}\n" "$prog"
        echo "      它同时出现在 CH_TRACKED_EXAMPLE_TARGETS 与 disabled_examples.txt 里"
        echo "      => MUST 从 disabled_examples.txt 移除该行"
        CONSISTENCY_FAIL=$((CONSISTENCY_FAIL + 1))
    fi
done
if [ "$STALE_ARTIFACTS" -gt 0 ]; then
    echo "  ℹ️  $STALE_ARTIFACTS 个陈旧二进制（target 已删，仅构建目录残留）"
fi
if [ "$CONSISTENCY_FAIL" -eq 0 ]; then
    echo "  OK：全部已构建的 example 程序都有归属（被跟踪 $TRACKED_COUNT）"
else
    FAIL=$((FAIL + CONSISTENCY_FAIL))
    FAIL_NAMES+=("C1-registration-consistency ($CONSISTENCY_FAIL 个 program 无归属)")
fi
echo ""

# ---------------------------------------------------------------------------
# Exemptions are announced, never silent.
# ---------------------------------------------------------------------------
if [ ${#KNOWN_FAILING[@]} -gt 0 ]; then
    echo "--- 豁免清单（豁免项**仍会被执行**，只影响失败计数）---"
    for line in "${KNOWN_FAILING[@]}"; do
        name=$(printf '%s' "$line" | cut -f1)
        echo "::notice example=$name exempted from the examples regression guard"
        printf '%s' "$line" | cut -f2- | tr '\t' '\n' | while read -r part; do
            [ -n "$part" ] && echo "        $part"
        done
    done
    echo ""
fi

# ---------------------------------------------------------------------------
# C2/C3: execute every tracked example
# ---------------------------------------------------------------------------
echo "--- C2/C3: 逐个执行（缺失二进制 = 失败，且**不中止**整轮）---"
while IFS='|' read -r kind value; do
    [ -n "$kind" ] || continue
    if [ "$kind" = "PHASE" ]; then
        echo ""
        echo "  -- $value --"
        continue
    fi
    [ "$kind" = "EX" ] || continue

    name="$value"
    TOTAL=$((TOTAL + 1))
    printf "  %-40s " "$name"

    exe="$(find_binary "$name")"
    if [ -z "$exe" ]; then
        # ⚠️ MUST NOT abort the whole run and MUST NOT `return` non-zero:
        #    under `set -e` a non-zero return from a top-level function call
        #    terminates the script ⇒ the remaining examples would never run
        #    ⇒ the guarded set would shrink SILENTLY (worse than a skip:
        #    a skip at least shows up in the summary).
        printf "${RED}FAILED (binary not found)${NC}\n"
        echo "      找不到二进制 '$name' ⇒ 它**从未被执行** ⇒ 这是构建问题，不是可忽略项"
        echo "      => 请先完整构建： cmake --build build --target all-examples"
        MISSING=$((MISSING + 1))
        FAIL=$((FAIL + 1))
        MISSING_NAMES+=("$name")
        continue
    fi

    EXECUTED=$((EXECUTED + 1))
    budget="$(example_budget "$name")"
    # ADR-085 D1：超时 MUST 报**实测耗时**（秒粒度即可 ⇒ `SECONDS` 跨 GNU/BSD bash 一致）。
    started_at=$SECONDS
    set +e
    # The brace group (not a subshell) keeps bash's own "Segmentation fault"
    # job message out of the report: the message is printed by THIS shell to
    # its stderr, so it has to be redirected around the same command.
    { "$TIMEOUT_BIN" "$budget" "$exe" > "$LOG_DIR/$name.log" 2>&1; } 2>/dev/null
    rc=$?
    set -e
    elapsed=$((SECONDS - started_at))

    if [ "$rc" -eq 0 ]; then
        if is_exempted "$name"; then
            printf "${YELLOW}STALE EXEMPTION (已转绿)${NC}\n"
            echo "      豁免已失效（根因已修复）=> MUST 从脚本的 KNOWN_FAILING 里移除该行"
            STALE=$((STALE + 1))
            FAIL=$((FAIL + 1))
            STALE_NAMES+=("$name")
            FAIL_NAMES+=("$name (stale exemption)")
        else
            printf "${GREEN}PASS${NC}\n"
            PASS=$((PASS + 1))
        fi
    else
        is_timeout=0
        if [ "$rc" -eq 124 ] || [ "$rc" -eq 137 ]; then
            # ADR-085 D1：超时是**独立报告类目**（不是「断言失败」），且 MUST 报实测耗时。
            is_timeout=1
            reason="TIMEOUT (>${budget}s, elapsed ${elapsed}s)"
        elif [ "$rc" -eq 139 ]; then
            reason="SEGFAULT (exit 139, elapsed ${elapsed}s)"
        else
            reason="FAILED (exit code: $rc, elapsed ${elapsed}s)"
        fi
        if is_exempted "$name"; then
            printf "${YELLOW}EXEMPTED (${reason})${NC}\n"
            echo "      已豁免：失败不计入失败数；但豁免项**仍被执行**（stale 探针）"
        elif [ "$is_timeout" -eq 1 ]; then
            # ⚠️ 门内仍判红（ADR-085 D1）：单独计数 ≠ 放过。
            printf "${RED}%s${NC}\n" "$reason"
            echo "      日志： $LOG_DIR/$name.log"
            echo "      => 超时 ≠ 失败（报告类目单列），但护栏**整体仍判红**（ADR-085 D1）"
            TIMEOUT=$((TIMEOUT + 1))
            TIMEOUT_NAMES+=("$name (timeout >${budget}s, elapsed ${elapsed}s)")
        else
            printf "${RED}%s${NC}\n" "$reason"
            echo "      日志： $LOG_DIR/$name.log"
            FAIL=$((FAIL + 1))
            FAIL_NAMES+=("$name (exit $rc, elapsed ${elapsed}s)")
        fi
    fi
done <<< "$TRACKED_RAW"

echo ""

# ---------------------------------------------------------------------------
# C2: count conservation
# ---------------------------------------------------------------------------
echo "--- C2: 数量守恒（实际执行数 == 跟踪数）---"
if [ "$EXECUTED" -ne "$TRACKED_COUNT" ]; then
    printf "${RED}  MISMATCH: 跟踪 %d，实际执行 %d（缺失二进制 %d）${NC}\n" \
        "$TRACKED_COUNT" "$EXECUTED" "$MISSING"
    FAIL=$((FAIL + 1))
    FAIL_NAMES+=("C2-count-conservation (tracked=$TRACKED_COUNT executed=$EXECUTED)")
else
    echo "  OK：跟踪 $TRACKED_COUNT == 实际执行 $EXECUTED"
fi
echo ""

echo "=========================================="
# ADR-085 D1：`TIMEOUT` 是独立类目（与 `FAIL` 分开计数），但**两者都使护栏判红**。
printf "  ${GREEN}PASS: %-4d${NC} ${RED}FAIL: %-4d${NC} ${RED}TIMEOUT: %-4d${NC} ${YELLOW}STALE: %-4d${NC} ${YELLOW}MISSING: %-4d${NC} ${YELLOW}STALE-ARTIFACT: %-4d${NC}\n" \
    "$PASS" "$FAIL" "$TIMEOUT" "$STALE" "$MISSING" "${STALE_ARTIFACTS:-0}"
echo "=========================================="

if [ ${#FAIL_NAMES[@]} -gt 0 ] || [ "$TIMEOUT" -gt 0 ]; then
    echo ""
    if [ ${#FAIL_NAMES[@]} -gt 0 ]; then
        echo "Failed examples:"
        for name in "${FAIL_NAMES[@]}"; do
            echo "  - $name"
        done
    fi
    if [ "$TIMEOUT" -gt 0 ]; then
        echo "Timed out examples (超时 ≠ 失败，但门内仍判红 · ADR-085 D1):"
        for name in "${TIMEOUT_NAMES[@]}"; do
            echo "  - $name"
        done
    fi
    exit 1
fi

exit 0
