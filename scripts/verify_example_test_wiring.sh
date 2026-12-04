#!/usr/bin/env bash
# scripts/verify_example_test_wiring.sh
#
# 护栏：**examples 内的测试 MUST 有运行覆盖归属**。
#
# 背景（2026-10-23 实测）：`examples/riscv-mini/CMakeLists.txt` 注册的 Catch2
# 测试 target 此前**每次 CI 都在编译、却从未被执行过**。机制性根因：根
# `CMakeLists.txt` 的 `enable_testing()` 排在 `add_subdirectory(examples)`
# **之后** ⇒ examples 子目录不生成 `CTestTestfile.cmake` ⇒ 其中的 `add_test()`
# 是**空操作**。
#
# ═══════════════════════════════════════════════════════════════════════════
# ⚠️ **本护栏的域：`.cpp`/`.cc`/`.cxx`/`.C` 的测试源**（2026-11-12 登记）——
#    ⇒ **`.sv` 的独立 Verilog TB 不在本护栏域**（`examples-rtl-sim-coverage` **E3**）
#    ⇒ ⇒ 那些 TB 由 `scripts/verify_examples_rtl_sim.sh`（E5）管
#    ⇒ ⇒ 且它们**故意**放在 `examples/<x>/`（**不是** `examples/**/tests/`）——
#       因为本护栏的 C1 语义是「源文件 MUST 被某个**已进 CTest** 的 target 编译」
#       ⇒ ⇒ `.sv` 放进来会让它**永远不被执行**（⇒ ⇒ 那是「看起来在守、其实恒绿」）。
#    ⇒ ⇒ 判定口径的单一来源 = `.rddf/checks/examples-rtl-sim-targets.tsv`（E4 名单）。
#
# ⚠️ 本护栏经**第 1–7 轮**对抗审稿（均 REJECT）后重写（拆分后为第 7 轮）。
# 以下约束**勿退化**：
#
# ① 判据是 **`ctest -N`（CTest 条目的唯一真相）**，不是解析 CMake 源码。
# ② 基准是**文件系统上的测试源文件集合**（外部事实），不是「CMake 里声明了什么」
#    —— 否则删一条声明会让「声明集」与「覆盖集」同步缩小 ⇒ 数量守恒恒等
#    ⇒ 对缩面**无判别力**。
# ③ 源文件 → target 的映射 MUST 用**精确路径**，不得用 basename
#    —— 否则 example 侧的 `test_rv32i_pipeline.cpp` 会被根 `tests/` 的同名文件顶替。
# ④ 源文件的枚举 MUST 按**内容/目录**，不得按文件名约定（`test_*.cpp`）
#    —— 否则一个叫 `pipeline_check.cpp` 的测试源对护栏完全不可见（静默腐坏）。
# ⑤ 源文件总数 MUST 与 root `AGENTS.md` 的 `EXAMPLES_TEST_SOURCES` 锚点一致
#    —— 否则「源文件与其声明**一起**删除」不会被发现（静默缩面）。
#    锚点机制与 `CTEST_TOTAL` 同型：任何增减 MUST 显式更新锚点（可审计的行为）。
# ⑥ 删除留痕 MUST NOT 与「豁免」混在一个文件里
#    —— 见 `examples/removed_examples.txt` 的头部注释（按名字的永久自动豁免是个坑）。
# ⑦ 「跑起来」还不够：MUST 同时要求**退出码 0** 与**日志无 error/fatal**
#    —— 否则「跑但报错」会被判成 OK。
# ⑧ C3 有一条**显式例外**（2026-12-04 · change `guard-ci-red-debt-2026-12` g5 ⑦）：
#    带 `verilator_e2e` 标签的条目，在**本构建未提供 verilator** 时 **不判**
#    （依据 = 主 spec `example-runtime-coverage`「既有例外 MUST 走**显式 allowlist**
#    （带根因 + 归位条件 + stale 检查）」）。详见 C3 段上方的注释块。
#    ⚠️ **不判 ≠ 通过**：MUST 显式列出 + 计数 + 打印它**实际**的结果（退出码 /
#    超时 / error 条数）；`BUILD_VERILATOR=ON` 的构建里 **MUST 零例外**。
#
# ⚠️ **「测试 MUST 真的断言」不在本护栏** ⇒ 已拆到
#    `scripts/verify_example_assertion_quality.sh`
#    （change `example-assertion-quality-2026-10`）——
#    那一条依赖自研静态分析器，**不可能被完全闭合**（第 4/5/6 轮的**全部**
#    BLOCKER 都出在它身上）⇒ 两条约束分开演进、分开承担风险。
#
# 检查：
#   C0  源码级：`enable_testing()` MUST 排在 `add_subdirectory(examples)` 之前
#                （陈旧构建目录会掩盖这个问题 ⇒ 不能只靠 `ctest -N`）。
#   C1  源文件归属守恒：每个 examples 测试源 MUST 被某个「**已进 CTest**」的
#                       target 编译；否则 MUST 登记在
#                       `examples/disabled_examples.txt`（带理由 + 归位条件）。
#                       ⚠️ 判据**只认 CTest** ——「被 example 运行护栏跟踪」**不算**
#                       （delta 明令「MUST NOT 仅依赖 run_all_ported_tests.sh 的
#                       跟踪集合来获得运行覆盖」⇒ 判据 MUST 与 delta 逐字一致）。
#   C2  数量守恒：源文件总数 == root `AGENTS.md` 的 `EXAMPLES_TEST_SOURCES` 锚点。
#   C3  运行期：examples 的每个 CTest 条目 MUST 跑出**退出码 0** 且
#              日志**无 error/fatal**（既有例外走显式 allowlist，带 stale 检查）。
#
# Exit codes: 0 = 全部通过, 1 = 至少一处违规。
#
# Usage: bash scripts/verify_example_test_wiring.sh [build-dir]
#
# ⚠️ 可移植性：只用 POSIX sh 语法 + awk/grep/sed/find。
#    **不用** `declare -A` / `mapfile`（bash 4 专有；CI 的 macos-14 跑系统 bash 3.2）。

set -uo pipefail

# `SCRIPT_DIR` = 本脚本所在目录（helper 脚本从这里找）。
# `REPO_ROOT` = 数据根（CMakeLists.txt / AGENTS.md / examples/）。
# ⚠️ `RB_REPO_ROOT` 只用于**自证 fixture**（--self-test 构造一个最小仓根），
#    正常运行 MUST 不设它。
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="${RB_REPO_ROOT:-$(cd "$SCRIPT_DIR/.." && pwd)}"
cd "$REPO_ROOT"

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[0;33m'
NC='\033[0m'

SELF_TEST=0
if [ "${1:-}" = "--self-test" ]; then
    SELF_TEST=1
    shift
fi

# ---------------------------------------------------------------------------
# --self-test：判别力自证（ADR-085 D1 / D4 · V2 + C3 verilator 例外的双向判据）
#
# 七条断言（每条由一个**最小仓根 fixture** 触发）：
#   ① 全部快 ⇒ 绿（退出码 0）；
#   ② 某个 CTest 条目**必超时** ⇒ 判红 + 报告形态是「**超时**（>Ns, elapsed Ns）」
#      （**不是**「退出码 ≠ 0」的泛化措辞）⇒ ⇒ 超时与失败**可区分**；
#   ③ 登记表缺失 ⇒ **启动即红**（D4 fail-closed）；
#   ④ verilator-only 条目（`verilator_e2e` 标签）+ `BUILD_VERILATOR=OFF` ⇒ **不判**
#      （exit 0）+ 显式列出 + 计数；
#   ⑤ 同一 fixture 切成 `BUILD_VERILATOR=ON`（+ 提供 wrapper）⇒ **照判**（exit 1）
#      + 零例外 ⇒ ⇒ 例外**不是**无条件豁免；
#   ⑥ OFF 构建里**无标签**条目失败 ⇒ 仍判红（例外 MUST NOT 泄漏到无标签条目）；
#   ⑦ `BUILD_VERILATOR=ON` 但 wrapper 为空 ⇒ **照判**（fail-closed：声明了却没提供
#      ⇒ 不得静默不判）。
#
# ⚠️ ② 是 ADR-085 D1 的**禁止形态**的反向判据：若有人把超时退化成普通失败
#    （或反过来，把「超时」从判红条件里去掉）⇒ ② 的退出码 / 报告形态期望
#    立刻对不上 ⇒ ⇒ **本自证转红**。
# ⚠️ ④–⑦ 是 C3 例外的**双向 + fail-closed** 判据（实测变异对照）：
#    删掉例外 ⇒ ④ 转红；把例外改成无条件 ⇒ ⑦ 转红；让例外泄漏到无标签条目 ⇒ ⑥ 转红。
# ⚠️ fixture MUST 提供一张**合法**的登记表 ⇒ ⇒ 它同样被校验（没有跳过开关）。
# ---------------------------------------------------------------------------
self_test() {
    local fails=0
    # ⚠️ trap 的目标 MUST 是**全局**变量：`local` 变量在函数返回后即出作用域。
    SELF_TEST_TMP="$(mktemp -d)"
    trap 'rm -rf "$SELF_TEST_TMP"' EXIT INT TERM
    local fix="$SELF_TEST_TMP/fixture"
    local log="$SELF_TEST_TMP/cmake.log"

    mkdir -p "$fix/examples/riscv-mini/tests" "$fix/.rddf/checks" "$fix/scripts"

    # ① 最小仓根：`enable_testing()` MUST 在 `add_subdirectory(examples)` 之前（C0）
    #    ⚠️ `BUILD_VERILATOR` + `CPPHDL_VERILATOR_WRAPPER` 是 C3 verilator 例外的输入：
    #    fixture 默认 OFF ⇒ 例外生效；④/⑤ 会切到 ON 验证「ON 构建 MUST 零例外」。
    cat > "$fix/CMakeLists.txt" <<'EOF'
cmake_minimum_required(VERSION 3.14)
project(wiring_self_test CXX)
# C3 verilator 例外的两个输入：由 --self-test **显式** `-D` 驱动（不靠默认值推断）
option(BUILD_VERILATOR "fixture: 本构建是否提供 verilator" OFF)
set(CPPHDL_VERILATOR_WRAPPER "" CACHE PATH "fixture wrapper（--self-test 显式 -D 覆盖）")
enable_testing()
add_subdirectory(examples)
EOF

    # ② examples/CMakeLists.txt：被跟踪集合（护栏的 note 面）
    cat > "$fix/examples/CMakeLists.txt" <<'EOF'
set(CH_TRACKED_EXAMPLE_TARGETS
    ok_test
    slow_test
)
add_subdirectory(riscv-mini)
EOF

    # ③ 子目录：`ok_test` 由真实 C++ 源编译并进 CTest（C1 的归属面）；
    #    `slow_test` 只注册名字 ⇒ 二进制由 fixture 直接放进去 ⇒ 便于切换
    #    「快 / 必超时」两种形态而无需重新构建；
    #    `vl_test` = **verilator-only 条目**（带 `verilator_e2e` 标签 ⇒ C3 例外的载体）。
    cat > "$fix/examples/riscv-mini/CMakeLists.txt" <<'EOF'
add_executable(ok_test tests/test_ok.cpp)
set_target_properties(ok_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/examples)
add_test(NAME ok_test COMMAND ok_test)

add_test(NAME slow_test COMMAND slow_test)
set_tests_properties(slow_test PROPERTIES TIMEOUT 1)

add_test(NAME vl_test COMMAND vl_test)
set_tests_properties(vl_test PROPERTIES LABELS "base;verilator_e2e" TIMEOUT 5)
EOF

    # ④ 测试源（含 `TEST_CASE(` ⇒ 计入 C2 的源文件基数）
    cat > "$fix/examples/riscv-mini/tests/test_ok.cpp" <<'EOF'
#define TEST_CASE(name) int main() { return 0; }
TEST_CASE(fixture_ok)
EOF

    # ⑤ 锚点：测试源文件数 == 1（C2 的守恒面）
    cat > "$fix/AGENTS.md" <<'EOF'
- EXAMPLES_TEST_SOURCES: riscv-mini=1
EOF

    # ⑥ 预算登记表（fixture 的一次性合法表）：`slow_test` 的 ctest TIMEOUT = 1
    {
        printf '#COLUMNS: key layer build_config measured_s basis budget_s action review_by machine note\n'
        printf 'slow_test\tctest\tany\t0.5\tmeasured\t1\tbaseline\t-\tself-test\tfixture\n'
    } > "$fix/.rddf/checks/runtime-budget-registry.tsv"

    # ⑦ helper 脚本：软链到仓内真身 ⇒ fixture 的仓根因此是它的 REPO_ROOT
    ln -s "$SCRIPT_DIR/verify_runtime_budget_registry.sh" \
          "$fix/scripts/verify_runtime_budget_registry.sh"

    if ! cmake -S "$fix" -B "$fix/build" -DCMAKE_BUILD_TYPE=Release \
         -DBUILD_VERILATOR=OFF -DCPPHDL_VERILATOR_WRAPPER= > "$log" 2>&1 \
       || ! cmake --build "$fix/build" -j2 >> "$log" 2>&1; then
        printf "${RED}FAIL${NC}  fixture 构建失败（cmake 日志：%s）\n" "$log" >&2
        return 1
    fi

    # fixture 的假 wrapper（ON 形态用）+ verilator-only 条目的二进制（默认 exit 0）
    mkdir -p "$fix/fake_vl"
    printf '#!/bin/sh\necho "Verilator 0.0 (fixture)"\n' > "$fix/fake_vl/verilator"
    chmod +x "$fix/fake_vl/verilator"
    printf '#!/bin/sh\nexit 0\n' > "$fix/build/examples/vl_test"
    chmod +x "$fix/build/examples/vl_test"

    # 切换 fixture 的构建配置（**显式** `-D`，不靠默认值推断）
    reconfig() {   # $1 = ON|OFF   $2 = wrapper 路径（空串 = 未提供）
        cmake -S "$fix" -B "$fix/build" -DCMAKE_BUILD_TYPE=Release \
              -DBUILD_VERILATOR="$1" -DCPPHDL_VERILATOR_WRAPPER="$2" >> "$log" 2>&1
    }

    # 跑一次护栏 ⇒ 输出落 $1，返回退出码
    run_guard() {
        local out="$1" rc
        RB_REPO_ROOT="$fix" bash "$SCRIPT_DIR/verify_example_test_wiring.sh" \
            "$fix/build" > "$out" 2>&1
        rc=$?
        printf '%s' "$rc"
        return 0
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

    echo "=== verify_example_test_wiring --self-test（ADR-085 D1/D4 判别力）==="

    # ① 全快 ⇒ 绿
    printf '#!/bin/sh\nexit 0\n' > "$fix/build/examples/slow_test"
    chmod +x "$fix/build/examples/slow_test"
    local out1="$SELF_TEST_TMP/out1"
    local rc1; rc1="$(run_guard "$out1")"
    expect "全快 ⇒ 绿" 0 "" "$out1" "$rc1"

    # ② 必超时 ⇒ 判红 + 「超时」类目 + 报实测耗时
    printf '#!/bin/sh\nsleep 5\n' > "$fix/build/examples/slow_test"
    chmod +x "$fix/build/examples/slow_test"
    local out2="$SELF_TEST_TMP/out2"
    local rc2; rc2="$(run_guard "$out2")"
    expect "必超时 ⇒ 门内仍判红" 1 "" "$out2" "$rc2"
    expect "必超时 ⇒ 报告形态是「超时（>Ns, elapsed Ns）」" 1 "超时.*>1s, elapsed [0-9]+s" "$out2" "$rc2"

    # ③ 登记表缺失 ⇒ 启动即红（D4 fail-closed）
    mv "$fix/.rddf/checks/runtime-budget-registry.tsv" "$SELF_TEST_TMP/registry.bak"
    local out3="$SELF_TEST_TMP/out3"
    local rc3; rc3="$(run_guard "$out3")"
    expect "登记表缺失 ⇒ 启动即红" 1 "runtime budget registry missing/invalid/stale" "$out3" "$rc3"
    mv "$SELF_TEST_TMP/registry.bak" "$fix/.rddf/checks/runtime-budget-registry.tsv"

    # ④ verilator-only 条目 + 本构建**未提供** verilator ⇒ **不判**（exit 0）+ 显式列出 + 计数
    #    （C3 例外的正向判据；`slow_test` 先还原成「快」以免与超时类目混淆）
    printf '#!/bin/sh\nexit 0\n' > "$fix/build/examples/slow_test"
    chmod +x "$fix/build/examples/slow_test"
    printf '#!/bin/sh\nexit 1\n' > "$fix/build/examples/vl_test"
    chmod +x "$fix/build/examples/vl_test"
    local out4="$SELF_TEST_TMP/out4"
    local rc4; rc4="$(run_guard "$out4")"
    expect "verilator-only + BUILD_VERILATOR=OFF ⇒ 不判（exit 0）" 0 "" "$out4" "$rc4"
    expect "不判 MUST 显式列出条目名" 0 "NOT-JUDGED.*vl_test" "$out4" "$rc4"
    expect "不判 MUST 计数" 0 "不判 1 条" "$out4" "$rc4"

    # ⑤ 同一 fixture 切成 `BUILD_VERILATOR=ON`（+ 提供 wrapper）⇒ **照判**
    #    （例外**不是**无条件豁免）
    if ! reconfig ON "$fix/fake_vl/verilator"; then
        printf "${RED}FAIL${NC}  fixture 重新 configure（ON）失败（cmake 日志：%s）\n" "$log" >&2
        fails=$((fails + 1))
    fi
    local out5="$SELF_TEST_TMP/out5"
    local rc5; rc5="$(run_guard "$out5")"
    expect "verilator-only + BUILD_VERILATOR=ON ⇒ 照判（exit 1）" 1 "" "$out5" "$rc5"
    expect "ON 构建 MUST 零例外" 1 "不判 0 条" "$out5" "$rc5"
    expect "ON 构建里违规 MUST 仍点名条目" 1 "VIOLATION.*vl_test" "$out5" "$rc5"

    # ⑥ 例外 **MUST NOT 泄漏到无标签条目**：OFF 构建里无标签的 `slow_test` 失败
    #    ⇒ 仍判红（同时 verilator-only 的 `vl_test` 仍不判 ⇒ 「不判 1 条」）
    if ! reconfig OFF ""; then
        printf "${RED}FAIL${NC}  fixture 重新 configure（OFF）失败（cmake 日志：%s）\n" "$log" >&2
        fails=$((fails + 1))
    fi
    printf '#!/bin/sh\nexit 1\n' > "$fix/build/examples/slow_test"
    chmod +x "$fix/build/examples/slow_test"
    local out6="$SELF_TEST_TMP/out6"
    local rc6; rc6="$(run_guard "$out6")"
    expect "无标签条目失败 ⇒ 例外不生效（仍判红）" 1 "" "$out6" "$rc6"
    expect "无标签条目 MUST 被点名" 1 "VIOLATION.*slow_test" "$out6" "$rc6"
    expect "例外只覆盖带标签的那一条" 1 "不判 1 条" "$out6" "$rc6"

    # ⑦ **fail-closed 边界**：`BUILD_VERILATOR=ON` 但 wrapper 为空（声明了却没提供）
    #    ⇒ 例外 MUST **不生效**（否则「坏掉的 ON 构建」会被静默不判）
    printf '#!/bin/sh\nexit 0\n' > "$fix/build/examples/slow_test"
    chmod +x "$fix/build/examples/slow_test"
    if ! reconfig ON ""; then
        printf "${RED}FAIL${NC}  fixture 重新 configure（ON + 空 wrapper）失败（cmake 日志：%s）\n" "$log" >&2
        fails=$((fails + 1))
    fi
    local out7="$SELF_TEST_TMP/out7"
    local rc7; rc7="$(run_guard "$out7")"
    expect "ON 但 wrapper 为空 ⇒ 照判（fail-closed）" 1 "" "$out7" "$rc7"
    expect "ON 但 wrapper 为空 ⇒ 零例外" 1 "不判 0 条" "$out7" "$rc7"

    echo ""
    if [ "$fails" -eq 0 ]; then
        printf "${GREEN}✅ verify_example_test_wiring --self-test: PASS（7 条断言全绿）${NC}\n"
        return 0
    fi
    printf "${RED}❌ verify_example_test_wiring --self-test: %s 条断言未通过${NC}\n" "$fails" >&2
    return 1
}

if [ "$SELF_TEST" -eq 1 ]; then
    self_test
    exit $?
fi

BUILD_DIR="${1:-build}"
if [ ! -d "$BUILD_DIR" ]; then
    echo "ERROR: build dir '$BUILD_DIR' not found — 本护栏需要已 configure 的构建目录" >&2
    echo "       （判据是 'ctest -N'，即 CTest 条目的唯一真相）" >&2
    exit 1
fi


violations=0
note()  { printf "  %s\n" "$1"; }
violation() { printf "${RED}VIOLATION${NC} %s\n" "$1" >&2; violations=$((violations+1)); }


# ---------------------------------------------------------------------------
# ADR-085 D4：预算登记表 MUST 存在/schema 合法/无过期例外（fail-closed）。
# 本护栏也是消费者 ⇒ 表坏了 ⇒ 判红（MUST NOT 跳过而绿）。
# ⚠️ 没有「跳过校验」的开关：自证 fixture 通过 `RB_REGISTRY=<fixture 表>`
#    提供一张**合法**表（它同样被校验），而不是绕过校验。
# ---------------------------------------------------------------------------
# 同时做 V11 交叉核对：登记表的 `ctest` 行 MUST == 本构建目录的实际 TIMEOUT
# （防「改了 CMake 没改登记」或反之的静默分叉）。
if ! bash "$REPO_ROOT/scripts/verify_runtime_budget_registry.sh" --check --build-dir "$BUILD_DIR" >/dev/null; then
    printf "${RED}❌ runtime budget registry missing/invalid/stale or ctest TIMEOUT drift（ADR-085 D4/D5 · V11）${NC}\n" >&2
    exit 1
fi

# 当前构建配置（用于查 ctest 层预算；CTest 的 TIMEOUT 本身也按配置定值）。
BUILD_CFG="$(sed -n 's/^CMAKE_BUILD_TYPE:STRING=//p' "$BUILD_DIR/CMakeCache.txt" 2>/dev/null | head -1)"
[ -n "$BUILD_CFG" ] || BUILD_CFG="Release"

# 某 CTest 条目的预算：登记表 `ctest` 行优先，否则沿用本护栏的历史默认 300 s。
test_budget() {
    local target="$1" b
    b="$(bash "$REPO_ROOT/scripts/verify_runtime_budget_registry.sh" --lookup "$1" "$BUILD_CFG" 2>/dev/null || true)"
    if [ -n "$b" ]; then
        printf '%s' "$b"
    else
        printf '300'
    fi
}

DISABLED_FILE="examples/disabled_examples.txt"
# ⚠️ `examples/removed_examples.txt`（删除留痕）**刻意不被本护栏读取** ——
#    它只是审计记录。把它当豁免用会退化成「按名字的永久自动豁免」（第二轮 B3）。
AGENTS_MD="AGENTS.md"

# ---------------------------------------------------------------------------
# C3 的 allowlist：**已知**会打印 error 级日志的 target。
# 根因 = 已登记的框架缺陷（`ch_module` 作为 `Component` 成员无法绑 parent ⇒
# 子 stage 挂到祖父节点下 ⇒ `<<=` 的 driver 归属检查失败，`include/core/io.h:385`；
# `CHREQUIRE` 只记日志不中止）。**本 change 不修该缺陷** ⇒ 显式豁免 + stale 检查。
# 归位条件：框架缺陷修复后，这些行 MUST 被移除（否则报 STALE）。
# 格式：<target>|<缺陷编号>
# ---------------------------------------------------------------------------
# ⚠️ 2026-10-25（change rv32i-pipeline-commit-path-2026-10）：**豁免表已清空** ——
#    此前 4 个 target 的 error/fatal 全部来自**坏流水线**（commit/valid 通路、
#    观测面、地址单位、ALU/分支操作码……）⇒ 流水线修复后它们**不再打印任何
#    error/fatal** ⇒ 护栏的 stale 检查要求 MUST 移除这些行（豁免不得静默残留）。
#    ⇒ 现在的状态：**没有 target 在「跑但报错」**。
CHERROR_ALLOWLIST=""



echo "=== verify_example_test_wiring: examples 测试归属护栏 ==="

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT INT TERM

# ---------------------------------------------------------------------------
# C0 源码级：enable_testing() 必须排在 add_subdirectory(examples) 之前
#
# ⚠️ 为什么需要这一条（对抗审稿 S1）：`ctest -N` 反映的是**上次 configure**
#    的结果 —— 在陈旧构建目录下，即使把 `enable_testing()` 移回 examples 之后，
#    `ctest -N` 仍会列出旧条目 ⇒ 只靠运行期判据会**假阴性**。
# ---------------------------------------------------------------------------
echo ""
echo "--- C0: enable_testing() MUST 先于 add_subdirectory(examples) ---"
et_line="$(grep -n '^[[:space:]]*enable_testing()' CMakeLists.txt | head -1 | cut -d: -f1)"
ex_n="$(grep -c '^[[:space:]]*add_subdirectory(examples)' CMakeLists.txt || true)"
ex_line="$(grep -n '^[[:space:]]*add_subdirectory(examples)' CMakeLists.txt | head -1 | cut -d: -f1)"
if [ "$ex_n" -ne 1 ]; then
    # 若将来出现第 2 处，`head -1` 的判定就不再代表全部 ⇒ 必须显式报出（而非静默只看第一处）
    violation "根 CMakeLists.txt 里 'add_subdirectory(examples…)' 出现 $ex_n 次（期望恰好 1 次）—— C0 的判定会只覆盖第一处"
fi
if [ -z "$et_line" ] || [ -z "$ex_line" ]; then
    violation "在根 CMakeLists.txt 里找不到 enable_testing()（行 $et_line）或 add_subdirectory(examples)（行 $ex_line）"
elif [ "$et_line" -gt "$ex_line" ]; then
    violation "enable_testing() 在第 $et_line 行，晚于 add_subdirectory(examples) 的第 $ex_line 行 —— examples 子目录的 add_test() 会是**空操作**"
else
    note "OK  enable_testing() 在第 $et_line 行 < add_subdirectory(examples) 第 $ex_line 行"
fi

# ---------------------------------------------------------------------------
# 1) 已注册进 CTest 的测试名（唯一真相）
# ---------------------------------------------------------------------------
CTEST_LIST="$TMP/ctest_list"
if ! ctest --test-dir "$BUILD_DIR" -N > "$TMP/ctest_raw" 2>/dev/null; then
    echo "${RED}❌ ctest -N 在 '$BUILD_DIR' 失败（构建目录未 configure？）${NC}" >&2
    exit 1
fi
sed -n 's/^[[:space:]]*Test[[:space:]]*#[0-9][0-9]*:[[:space:]]*//p' "$TMP/ctest_raw" \
    | sort -u > "$CTEST_LIST"
note "CTest 已注册条目：$(wc -l < "$CTEST_LIST" | tr -d ' ') 个"

# ---------------------------------------------------------------------------
# 2) example 运行护栏的跟踪集合（`CH_TRACKED_EXAMPLE_TARGETS`）
# ---------------------------------------------------------------------------
TRACKED_LIST="$TMP/tracked_list"
sed -n '/set(CH_TRACKED_EXAMPLE_TARGETS/,/^)/p' examples/CMakeLists.txt \
    | sed -n 's/^    \([A-Za-z0-9_]*\)$/\1/p' | sort -u > "$TRACKED_LIST"
note "example 运行护栏跟踪的 target：$(wc -l < "$TRACKED_LIST" | tr -d ' ') 个"

# ---------------------------------------------------------------------------
# 3) disabled 清单（**只含存活项**；删除留痕在 removed_examples.txt）
# ---------------------------------------------------------------------------
DISABLED_LIST="$TMP/disabled_list"
: > "$DISABLED_LIST"
if [ -f "$DISABLED_FILE" ]; then
    sed -n 's/^[[:space:]]*//p' "$DISABLED_FILE" \
        | grep -v '^#' | grep -v '^$' | cut -f1 | sort -u > "$DISABLED_LIST"
fi

# ---------------------------------------------------------------------------
# 4) 源文件 → target 映射（跨**所有** CMakeLists，路径**精确**）
# ---------------------------------------------------------------------------
MAP="$TMP/map.tsv"        # <resolved_src>\t<target>\t<declaring CMakeLists>
: > "$MAP"
ALL_CMAKE="$(find . -name CMakeLists.txt -not -path './build/*' -not -path './.rddf/wt/*' -not -path './third_party/*' | sort)"
for f in $ALL_CMAKE; do
    awk -v out="$MAP" '
    {
        line = $0
        sub(/[[:space:]]*#.*$/, "", line)                       # 剥行尾注释
        if (match(line, /[A-Za-z0-9_]*\(/) == 0) next
        rest = substr(line, RSTART + RLENGTH)
        if (rest !~ /^[A-Za-z0-9_.-]+[[:space:],]/) next        # 排除 ${...} 模板
        n = split(rest, a, /[[:space:],)]+/)
        target = a[1]
        if (target == "") next
        m = split(rest, b, /[[:space:],)]+/)
        src = ""
        for (i = m; i >= 1; i--) {
            if (b[i] ~ /\.cpp$/) { src = b[i]; break }
        }
        if (src == "") next
        # 剥 ${PROJECT_SOURCE_DIR}/ 前缀（用 index() —— ERE 的 \{ 转义不可靠）
        rootrel = 0
        if (index(src, "${PROJECT_SOURCE_DIR}/") == 1) {
            src = substr(src, length("${PROJECT_SOURCE_DIR}/") + 1)
            rootrel = 1
        }
        if (rootrel == 0 && src !~ /^\//) {
            d = FILENAME
            if (sub(/\/[^\/]*$/, "", d) == 0) d = "."
            src = d "/" src
        }
        sub(/^\.\//, "", src)
        print src "\t" target "\t" FILENAME >> out
    }' "$f"
done
sort -u -o "$MAP" "$MAP"

# ---------------------------------------------------------------------------
# 5) 基准集合：examples 下的**测试源文件**（外部事实）
#
# ⚠️ 枚举按**内容/目录**，不按文件名约定：
#    (a) 含 Catch2 `TEST_CASE` 的 `.cpp`（不论文件名、不论目录）
#    (b) `examples/*/tests/*.cpp`（不论内容）
#    (a)∪(b) —— 任一命中即视为「测试源」。
#    只按 `test_*.cpp` 命名枚举会漏掉 `pipeline_check.cpp` 这类源（实测逃逸）。
# ---------------------------------------------------------------------------
SRC_LIST="$TMP/src_list"
# ⚠️ 枚举 MUST 覆盖：
#    ① 任意 C++ 后缀（`.cpp` / `.cc` / `.cxx` / `.C`）—— 只认 `.cpp` 会漏掉
#       `tests/test_x.cc`（实测：`.cc` + TEST_CASE 的源此前完全不可见）；
#    ② Catch2 的**全部**用例宏（不只 `TEST_CASE`）—— `SCENARIO(...)` / 
#       `TEMPLATE_TEST_CASE` 等宏写的测试同样要算；
#    ③ `examples/*/tests/` 下的任意文件（不论内容）—— 兜住「还没写断言」的新测试。
{
    grep -rlE '^[[:space:]]*(TEST_CASE|TEST_CASE_METHOD|TEMPLATE_TEST_CASE|TEMPLATE_PRODUCT_TEST_CASE|SCENARIO)[[:space:]]*\(' \
        examples --include='*.cpp' --include='*.cc' --include='*.cxx' --include='*.C' 2>/dev/null || true
    grep -rl 'CATCH_' examples --include='*.cpp' --include='*.cc' --include='*.cxx' --include='*.C' 2>/dev/null || true
    find examples -path '*/tests/*' -type f \( -name '*.cpp' -o -name '*.cc' -o -name '*.cxx' -o -name '*.C' \) 2>/dev/null
} | sed 's|^\./||' | sort -u > "$SRC_LIST"
n_total=$(wc -l < "$SRC_LIST" | tr -d ' ')
note "examples 测试源文件总数：$n_total 个"

# ---------------------------------------------------------------------------
# C1 源文件归属守恒
# ---------------------------------------------------------------------------
echo ""
echo "--- C1: 源文件归属守恒 ---"
n_covered=0
n_registered=0
while IFS= read -r src; do
    [ -z "$src" ] && continue
    base="$(basename "$src")"

    # 该源文件被哪些 target 声明（精确路径匹配）
    owners=""
    while IFS="$(printf '\t')" read -r msrc mtarget mdecl; do
        [ "$msrc" = "$src" ] && owners="$owners $mtarget"
    done < "$MAP"

    # ⚠️ 判据 MUST 与 delta 的措辞**逐字一致**：「被某个**已进 CTest** 的 target
    #    编译」（delta：example-runtime-coverage §测试源文件 MUST 被编译）。
    #    原先还接受「被 example 运行护栏跟踪」⇒ 那是 delta **明令禁止**的第三态
    #    （「MUST NOT 仅依赖 run_all_ported_tests.sh 的跟踪集合来获得运行覆盖」）
    #    ⇒ 护栏判 OK 而 delta 应为违规 = **MUST 无机制**（第八轮 SHOULD_FIX）。
    #    实测当前 14 个 example 域 CTest 条目**全部**来自 CTEST_LIST，
    #    TRACKED_LIST 的 28 个全是 demo（不编译 examples/**/tests/ 下的源）⇒ 收紧无影响。
    covered=0
    for t in $owners; do
        if grep -qx -- "$t" "$CTEST_LIST"; then
            covered=1
            break
        fi
    done

    if [ "$covered" -eq 1 ]; then
        n_covered=$((n_covered+1))
        note "OK  $src →${owners}"
    elif grep -qx -- "${base%.*}" "$DISABLED_LIST"; then
        n_registered=$((n_registered+1))
        note "OK  $src → 已在 disabled 清单登记（待归位）"
    else
        violation "$src 未被任何已覆盖的 target 编译（静默腐坏：编译了但从不执行）—— MUST 修进 CTest 或登记在 $DISABLED_FILE"
    fi
done < "$SRC_LIST"

# ---------------------------------------------------------------------------
# C2 数量守恒 vs root AGENTS.md 的锚点
# ---------------------------------------------------------------------------
echo ""
echo "--- C2: 源文件总数 vs EXAMPLES_TEST_SOURCES 锚点 ---"
# ⚠️ 锚点**按产品线分组**（ADR-078 · S4c-0）⇒ 校验「和」：
#    `EXAMPLES_TEST_SOURCES: riscv-mini=<N>, riscv-full=<M>` ⇒ 和 == 实测源文件数。
anchor="$(sed -nE 's/^[[:space:]]*-[[:space:]]*EXAMPLES_TEST_SOURCES:[[:space:]]*(.+)$/\1/p' "$AGENTS_MD" | head -1 \
    | tr ',' '\n' | sed -nE 's/^[[:space:]]*[a-z-]+=([0-9]+)[[:space:]]*$/\1/p' \
    | awk '{ s += $1 } END { if (NR > 0) printf "%d\n", s }')"
if [ -z "$anchor" ]; then
    violation "$AGENTS_MD 缺少 'EXAMPLES_TEST_SOURCES: <N>' 锚点（C2 无法判定 ⇒ 缩面不可见）"
else
    note "锚点 EXAMPLES_TEST_SOURCES=$anchor ／ 实测=$n_total"
    if [ "$anchor" -ne "$n_total" ]; then
        violation "examples 测试源文件数（$n_total）≠ 锚点（$anchor）—— 任何增减 MUST 显式更新锚点（防「源文件与其声明一起删除」的静默缩面）"
    else
        note "OK  数量守恒"
    fi
fi

# 声明在 `examples/**/CMakeLists.txt` 里的 target 名（从 $MAP 的 `mdecl` 列派生）。
# 用途：区分「examples 域的 CTest 条目」与「根 `tests/` 等其它域的条目」——
# 前者缺失二进制要报违规，后者不属本护栏职责。
EX_TARGETS="$TMP/ex_targets"
# ⚠️ 两个来源并集，避免只认 `.cpp` 声明行而漏掉非 `.cpp` 源的 target：
#   ① $MAP 的 target 列（精确路径，但只含 `.cpp` 声明）；
#   ② `examples/**/CMakeLists.txt` 的折行文本里「作为任意 `fn(` 首个实参」的名字
#      （覆盖 `.cc`/`.cxx` 源、多行声明）。
{
    awk -F'\t' '$3 ~ /^(\.\/)?examples\// { print $2 }' "$MAP"
    for f in $(find examples -name CMakeLists.txt 2>/dev/null); do
        awk '{printf "%s ", $0}' "$f" \
            | grep -oE '[A-Za-z_][A-Za-z0-9_]*[[:space:]]*\([[:space:]]*[A-Za-z_][A-Za-z0-9_]*' \
            | sed -E 's/.*\([[:space:]]*//' \
            | grep -E '_test$|_demo$|_example$|_smoke$|_prog$|_check$' || true
    done
} | grep -v '^$' | sort -u > "$EX_TARGETS"
is_declared_example_target() {
    grep -qx -- "$1" "$EX_TARGETS"
}

# ---------------------------------------------------------------------------
# C3 的**显式例外**：verilator-only 条目在本构建**未提供 verilator** 时不判
#
# 依据 = 主 spec `example-runtime-coverage`（Requirement「example 内的 Catch2
# 测试 target MUST 注册进 CTest 体系」）：「既有例外 MUST 走**显式 allowlist**
# （带根因 + 归位条件 + stale 检查）」。
#
# · **例外集** = CTest 的 `verilator_e2e` 标签（**唯一真相** · CI 的 ctest 选择
#   `-LE 'perf|verilator_e2e'` 用的就是它）⇒ 不新增第二份名单 ⇒ 不会漂移。
# · **根因** = 该条目的运行前置（`verilator` 可执行文件）在本构建配置下**不成立**：
#   `BUILD_VERILATOR=OFF` ⇒ 根 CMakeLists 跳过 submodule 构建
#   （"Verilator (BUILD_VERILATOR=OFF): skipping submodule build"）⇒
#   `CPPHDL_VERILATOR_WRAPPER` 为空 ⇒ 也没有 ctest 的
#   `ENVIRONMENT "PATH=$ENV{PATH}:<wrapper dir>"` 注入。
#   （实测 2026-12-04：`test_rv32i_hier_rtl` 在这种构建里 exit 4 ⇒
#    `test cases: 4 | 0 passed | 4 failed` · `assertions: 96 | 92 passed | 4 failed`）
# · **归位条件** = 在 `BUILD_VERILATOR=ON` 的构建里该条目 **MUST 照判 exit 0**
#   （本护栏在 ON 构建里 **MUST 零例外** ⇒ `--self-test` ⑤ 覆盖）。
# · **stale 检查 / fail-closed** = 例外**只**在「标签名单查询成功 ∧
#   `BUILD_VERILATOR:BOOL=OFF` 显式声明 ∧ wrapper 为空」时生效；标签查询失败、
#   键缺失、`ON`、wrapper 非空 ⇒ 例外**不生效**（全部照判）。
# · **仍会跑**：条目照跑（`test_rv32i_soc_dual_parity` 等在 OFF 构建里靠
#   `dual_backend_fixture.h` 的 R4 WARN-skip **真能 exit 0**）⇒ **只有「本会判
#   违规」的结果**才走例外 ⇒ 判据不因例外而变宽。
#   ⚠️ 例外覆盖**全部**「本会判违规」的形态（退出码 ≠ 0 / **超时** / 日志含
#   error-fatal / allowlist STALE）—— 因为该条目在本构建**根本跑不起来**，
#   它跑成什么样都不构成对代码的判断。**ADR-085 D1（超时仍判红）对所有被判定
#   的条目不变**（`--self-test` ② 用**无标签**条目覆盖该判据）。
# · ⚠️ 已知边界（**记录 · 本批不修**）：C3 **直接跑二进制**，绕过 ctest 的
#   per-test `ENVIRONMENT` / `RESOURCE_LOCK` ⇒ ON 构建里必须由本护栏自己注入
#   wrapper 目录（下面就是这么做的），否则 ON 构建也会假红。
# ---------------------------------------------------------------------------
VL_LIST="$TMP/verilator_e2e_list"
VL_LABEL_OK=0
if ctest --test-dir "$BUILD_DIR" -N -L verilator_e2e > "$TMP/ve_raw" 2>/dev/null; then
    sed -n 's/^[[:space:]]*Test[[:space:]]*#[0-9][0-9]*:[[:space:]]*//p' "$TMP/ve_raw" \
        | sort -u > "$VL_LIST"
    VL_LABEL_OK=1
fi

VL_OPT=""
VL_WRAPPER=""
if [ -f "$BUILD_DIR/CMakeCache.txt" ]; then
    VL_OPT="$(sed -n 's/^BUILD_VERILATOR:BOOL=//p' "$BUILD_DIR/CMakeCache.txt" 2>/dev/null | head -1)"
    VL_WRAPPER="$(sed -n 's/^CPPHDL_VERILATOR_WRAPPER:PATH=//p' "$BUILD_DIR/CMakeCache.txt" 2>/dev/null | head -1)"
fi

VL_EXCEPTION=0
if [ "$VL_OPT" = "ON" ] && [ -n "$VL_WRAPPER" ]; then
    # 本构建**提供** verilator ⇒ 尊重 ctest 的 per-test
    # `ENVIRONMENT "PATH=$ENV{PATH}:<wrapper dir>"`：护栏直接跑二进制 ⇒ 自己注入，
    # 否则 ON 构建里也找不到 verilator（⇒ 假红 · 见上方「已知边界」）。
    PATH="$PATH:$(dirname "$VL_WRAPPER")"
    export PATH
elif [ "$VL_OPT" = "OFF" ] && [ -z "$VL_WRAPPER" ] && [ "$VL_LABEL_OK" -eq 1 ]; then
    VL_EXCEPTION=1
fi

not_judged=0
NOT_JUDGED_NAMES=""

# **仅** C3 的运行期结果走这里（C0 / C1 / C2 不受影响 ⇒ 它们的违规一律照判）。
violation_or_not_judged() {
    if [ "$VL_EXCEPTION" -eq 1 ] && grep -qx -- "$mtarget" "$VL_LIST"; then
        not_judged=$((not_judged + 1))
        NOT_JUDGED_NAMES="$NOT_JUDGED_NAMES $mtarget"
        printf "  ${YELLOW}NOT-JUDGED${NC} %s（verilator_e2e 标签 · 本构建 BUILD_VERILATOR=OFF）\n" "$mtarget"
        printf "      不判 · 实际结果：%s\n" "$1"
        return 0
    fi
    violation "$1"
}

# ---------------------------------------------------------------------------
# C3 运行期：每个 examples 的 CTest 条目 MUST exit 0 且日志无 error/fatal
# ---------------------------------------------------------------------------
echo ""
echo "--- C3: CTest 条目 MUST 跑出 exit 0 且日志无 error/fatal ---"
# ⚠️ 遍历 **CTest 条目 ∩ `build/examples/` 下的可执行文件**，而**不是**遍历
#    「有 `.cpp` 声明行」的 target —— 否则一个用 `.cc` 源注册进 CTest 的测试
#    永远不被运行期检查（实测：它失败时护栏仍 PASS）。
while IFS= read -r mtarget; do
    [ -z "$mtarget" ] && continue
    bin="$(find "$BUILD_DIR/examples" -type f -name "$mtarget" -perm -u+x 2>/dev/null | head -1)"
    if [ -z "$bin" ]; then
        # ⚠️ 不能一律 `continue`（第四轮对抗审稿 SHOULD_FIX #2）：那会让
        #    「声明了 CTest 条目但**从未构建**」的树**假绿** —— 而「编译了但
        #    从不执行」正是本 change 要治的病，它的孪生形态就是「注册了但
        #    从不构建」。区分两种情形：
        #      ① 该名字声明在 `examples/**/CMakeLists.txt` ⇒ **本护栏的职责**
        #         ⇒ 必须报违规（构建产物缺失）；
        #      ② 否则（根 `tests/` 等其它域）⇒ 不属本护栏职责，跳过。
        if is_declared_example_target "$mtarget"; then
            violation "CTest 条目 $mtarget 声明在 examples/ 域但**找不到可执行文件**（未构建？）—— 注册了却从不执行"
        fi
        continue
    fi
    # ⚠️ 加 timeout：预算 = 登记表 `ctest` 行（按构建配置）或历史默认 300 s。
    #    护栏直接跑二进制时 MUST 有等价的保护，否则挂死的 target 会挂死护栏本身。
    #    （`timeout` 来自 coreutils；macOS 上是 `gtimeout`（homebrew）。）
    budget="$(test_budget "$mtarget")"
    started_at="$(date +%s)"
    if command -v timeout >/dev/null 2>&1; then
        out="$(timeout "$budget" "$bin" 2>&1)"; rc=$?
    elif command -v gtimeout >/dev/null 2>&1; then
        out="$(gtimeout "$budget" "$bin" 2>&1)"; rc=$?
    else
        out="$("$bin" 2>&1)"; rc=$?
    fi
    elapsed=$(( $(date +%s) - started_at ))
    # ⚠️ `|| true`：`grep -c` 在**零匹配**时返回 1 ⇒ 配合 `pipefail` + `set -e`
    #    会让脚本在 `bash -e` 下提前中止（实测 exit 1 而非判违规）。
    errs="$(printf '%s' "$out" | grep -cE '^\[(ERROR|FATAL)\]' || true)"
    # allowlist 记的是**期望条数**（而不是「整条豁免」）—— 否则往一个已豁免的
    # target 里注入任意多条**无关**错误仍会被判 OK（实测踩过）。
    expected="$(printf '%s\n' "$CHERROR_ALLOWLIST" | awk -F'|' -v t="$mtarget" '$1==t {print $3; exit}')"

    if [ "$rc" -eq 124 ] || [ "$rc" -eq 137 ]; then
        # ADR-085 D1：超时独立报告（带实测耗时），但门内仍判红（退出码非零）。
        violation_or_not_judged "CTest 条目 $mtarget **超时**（>${budget}s, elapsed ${elapsed}s）⇒ 超时 ≠ 失败（报告类目单列），但护栏整体仍判红（ADR-085 D1）。输出末尾：$(printf '%s' "$out" | grep -vE '^\[INFO\]' | tail -2 | tr '\n' ' ')"
    elif [ "$rc" -ne 0 ]; then
        violation_or_not_judged "CTest 条目 $mtarget 退出码 $rc（≠ 0, elapsed ${elapsed}s）⇒ CTest 会判红。输出末尾：$(printf '%s' "$out" | grep -vE '^\[INFO\]' | tail -2 | tr '\n' ' ')"
    elif [ "$errs" -eq 0 ]; then
        # 日志干净 ⇒ 若 allowlist 里仍有它 ⇒ STALE 豁免
        if [ -n "$expected" ]; then
            violation_or_not_judged "allowlist 里的 $mtarget 已不再打印 error/fatal ⇒ MUST 从 CHERROR_ALLOWLIST 移除该行（STALE 豁免）"
        else
            note "OK  $mtarget → exit 0，日志干净"
        fi
    elif [ -z "$expected" ]; then
        violation_or_not_judged "CTest 条目 $mtarget 退出码 0 但日志有 $errs 条 error/fatal（「跑但报错」≠ 通过）。首条：$(printf '%s' "$out" | grep -E '^\[(ERROR|FATAL)\]' | head -1)"
    elif [ "$errs" -eq "$expected" ]; then
        note "OK  $mtarget → exit 0（$errs 条 error/fatal = allowlist 期望值：framework-defect-1）"
    else
        violation_or_not_judged "CTest 条目 $mtarget 的 error/fatal 条数（$errs）≠ allowlist 期望值（$expected）—— **变多** = 新增报错 MUST 单独处置（不得躲在豁免里）；**变少** = 缺陷已被部分修复 ⇒ MUST 把期望值下调"
    fi
done < "$CTEST_LIST"

# ---------------------------------------------------------------------------
# C3 汇总：verilator 例外的**可见性**（不判 MUST 显式列出 + 计数）
# ---------------------------------------------------------------------------
echo ""
echo "--- C3 汇总（verilator 例外）---"
if [ "$VL_EXCEPTION" -eq 1 ]; then
    note "例外已启用：带 verilator_e2e 标签的条目在本构建（BUILD_VERILATOR=OFF · 未提供 verilator）**不判**"
    note "  根因 = 运行前置不成立（跳过 submodule 构建 ⇒ 无 wrapper ⇒ 无 ctest ENVIRONMENT 注入）"
    note "  归位条件 = 在 BUILD_VERILATOR=ON 的构建里 MUST 照判 exit 0（ON 构建 MUST 零例外）"
elif [ "$VL_OPT" = "ON" ] && [ -n "$VL_WRAPPER" ]; then
    note "例外未启用：本构建提供 verilator（wrapper=$VL_WRAPPER）⇒ 已注入 PATH ⇒ verilator_e2e 条目**照判**"
else
    note "例外未启用（fail-closed）：BUILD_VERILATOR='$VL_OPT' / wrapper='$VL_WRAPPER' / 标签名单查询 ok=$VL_LABEL_OK ⇒ 全部照判"
fi
note "  不判 $not_judged 条：${NOT_JUDGED_NAMES:-（无）}"

# allowlist 的 stale 检查：条目对应的 target 若已不再打印 error ⇒ MUST 移除该行
echo ""
echo "--- C3b: allowlist stale 检查 ---"
while IFS='|' read -r atarget adefect aexp; do
    [ -z "$atarget" ] && continue
    # ⚠️ 不在 CTest 里的 allowlist 行 MUST 报 STALE（而不是「跳过」）——
    #    否则拼错的名字 / 已失效的豁免行会**永久残留**且无声。
    if ! grep -qx -- "$atarget" "$CTEST_LIST"; then
        printf "${YELLOW}STALE${NC} allowlist 里的 $atarget 不在 CTest 中 ⇒ 该行永不生效，MUST 移除\n"
        violations=$((violations+1))
        continue
    fi
    note "OK  $atarget 在 CTest 中（$adefect，期望 $aexp 条）"
done <<EOF
$CHERROR_ALLOWLIST
EOF

# ---------------------------------------------------------------------------
# 汇总
# ---------------------------------------------------------------------------
echo ""
if [ "$violations" -eq 0 ]; then
    echo "${GREEN}✅ verify_example_test_wiring: PASS${NC}"
    exit 0
fi
echo "${RED}❌ verify_example_test_wiring: $violations 处违规${NC}" >&2
exit 1
