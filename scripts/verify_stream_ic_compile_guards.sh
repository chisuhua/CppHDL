#!/usr/bin/env bash
# scripts/verify_stream_ic_compile_guards.sh
#
# **N==S 编译期守卫的判别力护栏**（ADR-088 D3/V8 · change `stream-interface-hw-and-soc-2026-12` A8）
#
# 判据（三条，缺一不绿）：
#   G1 正例：`examples/stream-full-soc/src/stream_full_soc_map.h` 经薄 TU 编译**必须成功**
#            （表 4 窗 == 引擎 kS=4 · 派生断言/ERR 档守卫全过）；
#   G2 反例①：`compile_fail/stream_ic_n_lt_s.cpp` 编译**必须失败**，且 stderr 含
#            token `stream-ic-guard-n-lt-s`（任意编译错误不算——token 缺失即红，
#            防「环境坏了也算守卫生效」）；
#   G3 反例②：`compile_fail/stream_ic_n_gt_s.cpp` 同理，token `stream-ic-guard-n-gt-s`。
#
# 反向判据：只拦「反例没红」不拦「正例被误删」的护栏，会为让判据绿而删能力 ⇒
#   G1 堵这一格（正例必须存在且编译过）。
#
# 判别力自证（--self-test · 两条投毒，源文件零触碰——全部在 TMP 副本上操作）：
#   P1 把反例①的断言条件改成恒真 ⇒ 该 TU 编译成功 ⇒ 护栏 MUST 报红（期望失败未失败）；
#   P2 把反例②的 token 抹成 `zzz-absent`（断言仍恒假）⇒ 编译仍失败但无 token ⇒ 护栏 MUST 报红。
#
# 不进 ctest（无测试二进制）⇒ 由 ci.yml 直接调用 · CTEST_TOTAL 不动。
# 退出码：0 = 全绿 · 1 = 违规 · 2 = 用法/环境错误（fail-closed）。
set -uo pipefail

ROOT="$(git rev-parse --show-toplevel)"
CF_DIR="${COMPILE_FAIL_DIR:-$ROOT/examples/stream-full-soc/compile_fail}"
MAP_DIR="$ROOT/examples/stream-full-soc/src"
CXX="${CXX:-g++-14}"
SELF_TEST=0
for a in "$@"; do
    case "$a" in
        --self-test) SELF_TEST=1 ;;
        *) echo "usage: $0 [--self-test]" >&2; exit 2 ;;
    esac
done

INC=(-I "$ROOT/include" -I "$ROOT/include/core" -I "$ROOT/include/ast"
     -I "$ROOT/include/abstract" -I "$ROOT/include/utils" -I "$ROOT/external/inipp"
     -I "$ROOT/examples")

TMP="$(mktemp -d /tmp/opencode/stream-ic-guards.XXXXXX)"
cleanup() { rm -rf "$TMP"; }
trap cleanup EXIT

fails=0

# expect_pass <file> —— G1（返回 0=成立）
expect_pass() {
    local src="$1"
    if ! "$CXX" -std=c++23 "${INC[@]}" -fsyntax-only "$src" 2>"$TMP/pass.err"; then
        echo "FAIL G1 正例编译失败（或被判据误伤）：$src" >&2
        sed -n '1,6p' "$TMP/pass.err" >&2
        return 1
    fi
    return 0
}

# expect_fail_with <file> <token> —— G2/G3（返回 0=按预期失败且含 token）
expect_fail_with() {
    local src="$1" token="$2"
    if "$CXX" -std=c++23 "${INC[@]}" -fsyntax-only "$src" 2>"$TMP/fail.err"; then
        echo "FAIL 反例竟然编译成功（N==S 守卫被绕过）：$src" >&2
        return 1
    fi
    if ! grep -q "$token" "$TMP/fail.err"; then
        echo "FAIL 反例编译失败但**无专属 token**（$token）——任意编译错误不算守卫生效：$src" >&2
        sed -n '1,4p' "$TMP/fail.err" >&2
        return 1
    fi
    return 0
}

POSITIVE="$TMP/stream_ic_map_positive.cpp"
cat > "$POSITIVE" << 'EOF'
#include "stream-full-soc/src/stream_full_soc_map.h"
int main() { return stream_full_soc::StreamFullSocDesc::N ==
                       stream_full_soc::StreamFullSocEngine::kS ? 0 : 1; }
EOF

expect_pass "$POSITIVE" || fails=$((fails + 1))
expect_fail_with "$CF_DIR/stream_ic_n_lt_s.cpp" "stream-ic-guard-n-lt-s" || fails=$((fails + 1))
expect_fail_with "$CF_DIR/stream_ic_n_gt_s.cpp" "stream-ic-guard-n-gt-s" || fails=$((fails + 1))

if [ "$SELF_TEST" = 1 ]; then
    echo "--- self-test：投毒（仅 TMP 副本 · 源文件零触碰）---"
    SELF_BAD=0
    # P1：反例①条件改恒真 ⇒ 编译成功 ⇒ 护栏必须报红
    sed 's/DescNLess::N == EngS4::kS/1 == 1/' "$CF_DIR/stream_ic_n_lt_s.cpp" > "$TMP/p1.cpp"
    if expect_fail_with "$TMP/p1.cpp" "stream-ic-guard-n-lt-s" 2>/dev/null; then
        echo "SELF-TEST FAIL: P1 恒真投毒未被检出" >&2; SELF_BAD=1
    else
        echo "  P1 检出 ✓（恒真投毒 ⇒ 报红）"
    fi
    # P2：反例②token 抹除 ⇒ 编译仍失败但无 token ⇒ 护栏必须报红
    sed 's/stream-ic-guard-n-gt-s/zzz-absent/' "$CF_DIR/stream_ic_n_gt_s.cpp" > "$TMP/p2.cpp"
    if expect_fail_with "$TMP/p2.cpp" "stream-ic-guard-n-gt-s" 2>/dev/null; then
        echo "SELF-TEST FAIL: P2 token 投毒未被检出" >&2; SELF_BAD=1
    else
        echo "  P2 检出 ✓（token 缺失 ⇒ 报红）"
    fi
    if [ "$SELF_BAD" = 1 ]; then exit 1; fi
    if [ "$fails" -ne 0 ]; then
        echo "SELF-TEST FAIL: 常规三段未全绿（$fails）⇒ 自证前提不成立" >&2; exit 1
    fi
    echo "verify_stream_ic_compile_guards --self-test: PASS（2 投毒全被检出）"
    exit 0
fi

if [ "$fails" -ne 0 ]; then
    echo "❌ verify_stream_ic_compile_guards: FAIL（$fails 项）" >&2
    exit 1
fi
echo "✅ verify_stream_ic_compile_guards: PASS（G1 正例 · G2/G3 反例 + token）"
