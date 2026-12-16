#!/usr/bin/env bash
# scripts/verify_stream_ic_compile_guards.sh
#
# **N==S 编译期守卫的判别力护栏**（ADR-088 D3/V8 · change `stream-interface-hw-and-soc-2026-12` A8；
# **产品表驱动双产品**扩展 · change `stream-full-core-ip-form-2026-12` · ADR-090 V2）
#
# 判据（逐产品 · 缺一不绿）：
#   G1 正例：产品 map 头经薄 TU 编译**必须成功**（表 N == 引擎 kS · 派生断言 / ERR 档守卫全过）；
#   G2 反例①：`compile_fail/<lt>` 编译**必须失败**，且 stderr 含专属 token（任意编译错误不算 ——
#            token 缺失即红，防「环境坏了也算守卫生效」）；
#   G3 反例②：`compile_fail/<gt>` 同理，含专属 token。
#
# 产品表（**单一驱动** · 不得复制粘贴第二段）：
#   id | cf_dir | map_include | positive_expr | token_lt | token_gt | fn_lt | fn_gt | p1_from
#   · positive_expr 为 G1 正例 TU 中 main() 的布尔表达式（逐产品派生，不写第二份判据）
#   · p1_from 为反例①中可替换为 `1 == 1` 的条件文本（P1 投毒）
#
# 反向判据：只拦「反例没红」不拦「正例被误删」的护栏，会为让判据绿而删能力 ⇒
#   G1 堵这一格（正例必须存在且编译过）。
#
# 判别力自证（--self-test · 逐产品各 2 条投毒，源文件零触碰——全部在 TMP 副本上操作）：
#   P1 把反例①的断言条件改成恒真 ⇒ 该 TU 编译成功 ⇒ 护栏 MUST 报红（期望失败未失败）；
#   P2 把反例②的 token 抹成 `zzz-absent`（断言仍恒假）⇒ 编译仍失败但无 token ⇒ 护栏 MUST 报红。
#
# 不进 ctest（无测试二进制）⇒ 由 ci.yml 直接调用 · CTEST_TOTAL 不动。
# 退出码：0 = 全绿 · 1 = 违规 · 2 = 用法/环境错误（fail-closed）。
#
# ⚠️ **适用范围 dated 记录（2026-12-16）**：本脚本产品表 = **双产品**（stream-full-soc /
#   stream-full-core）。`stream-riscv-mini` **不纳入** compile_fail 负例产品表 —— 其
#   `StreamMiniMap`/`StreamMiniDesc` 内嵌在 `examples/stream-riscv-mini/src/stream_mini_ic.h`
#   （无独立 map 头 · 正向 `static_assert(N == EngineMS::kS)` 在同头 :35 仍生效），A8 写于
#   mini 后置批之前、A9 未点名 compile_fail；如需把主 spec `stream-bus-product-line` 的
#   「N<S/N>S 反例必红」通用条款扩到 mini：先裁决 map 头归属（禁止复制地址真相），再补
#   两反例 TU + 专属 token + 正例 + 本表行 + `--self-test`（按 ADR-090 V2 同规格）。
set -uo pipefail

ROOT="$(git rev-parse --show-toplevel)"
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
checked=0

# 产品表（新增产品 = 加一行 + 对应 map/反例资产；判定循环共用）
PRODUCTS=(
    "stream-full-soc|examples/stream-full-soc/compile_fail|stream-full-soc/src/stream_full_soc_map.h|stream_full_soc::StreamFullSocDesc::N == stream_full_soc::StreamFullSocEngine::kS|stream-ic-guard-n-lt-s|stream-ic-guard-n-gt-s|stream_ic_n_lt_s.cpp|stream_ic_n_gt_s.cpp|DescNLess::N == EngS4::kS"
    "stream-full-core|examples/stream-full-core/compile_fail|stream-full-core/src/stream_full_core_map.h|stream_full_core::StreamFullCoreDesc::N == stream_full_core::StreamFullCoreEngine::kS|stream-full-core-ic-guard-n-lt-s|stream-full-core-ic-guard-n-gt-s|stream_full_core_ic_n_lt_s.cpp|stream_full_core_ic_n_gt_s.cpp|DescNLess::N == EngS2::kS"
)

# expect_pass <file> —— G1（返回 0=成立）
expect_pass() {
    local src="$1"
    if ! "$CXX" -std=c++23 "${INC[@]}" -fsyntax-only "$src" 2>"$TMP/pass.err"; then
        echo "FAIL G1 正例编译失败（或被判据误伤）：$src" >&2
        sed -n '1,8p' "$TMP/pass.err" >&2
        return 1
    fi
    return 0
}

# expect_fail_with <file> <token> —— G2/G3（返回 0=按预期失败且含 token）
expect_fail_with() {
    local src="$1" token="$2" tag="${3:-$ROOT}"
    if "$CXX" -std=c++23 "${INC[@]}" -fsyntax-only "$src" 2>"$TMP/fail.err"; then
        echo "FAIL 反例竟然编译成功（N==S 守卫被绕过）：[$tag] $src" >&2
        return 1
    fi
    if ! grep -q "$token" "$TMP/fail.err"; then
        echo "FAIL 反例编译失败但**无专属 token**（$token）——任意编译错误不算守卫生效：[$tag] $src" >&2
        sed -n '1,4p' "$TMP/fail.err" >&2
        return 1
    fi
    return 0
}

for row in "${PRODUCTS[@]}"; do
    IFS='|' read -r id cf_dir map_include positive_expr token_lt token_gt fn_lt fn_gt p1_from <<< "$row"
    checked=$((checked + 1))
    CF="$ROOT/$cf_dir"
    POSITIVE="$TMP/${id}_map_positive.cpp"
    cat > "$POSITIVE" << EOF
#include "$map_include"
int main() { return ($positive_expr) ? 0 : 1; }
EOF
    expect_pass "$POSITIVE" || fails=$((fails + 1))
    expect_fail_with "$CF/$fn_lt" "$token_lt" "$id" || fails=$((fails + 1))
    expect_fail_with "$CF/$fn_gt" "$token_gt" "$id" || fails=$((fails + 1))
done

if [ "$SELF_TEST" = 1 ]; then
    echo "--- self-test：投毒（仅 TMP 副本 · 源文件零触碰）---"
    SELF_BAD=0
    poisons=0
    for row in "${PRODUCTS[@]}"; do
        IFS='|' read -r id cf_dir map_include positive_expr token_lt token_gt fn_lt fn_gt p1_from <<< "$row"
        CF="$ROOT/$cf_dir"
        # P1：反例①条件改恒真 ⇒ 编译成功 ⇒ 护栏必须报红
        if ! python3 - "$CF/$fn_lt" "$TMP/${id}_p1.cpp" "$p1_from" <<'PY'
import sys
src, dst, frm = sys.argv[1], sys.argv[2], sys.argv[3]
text = open(src, encoding="utf-8").read()
assert frm in text, f"P1 anchor missing: {frm}"
open(dst, "w", encoding="utf-8").write(text.replace(frm, "1 == 1"))
PY
        then
            echo "SELF-TEST FAIL: [$id] P1 投毒生成失败" >&2; SELF_BAD=1; continue
        fi
        if expect_fail_with "$TMP/${id}_p1.cpp" "$token_lt" "$id" 2>/dev/null; then
            echo "SELF-TEST FAIL: [$id] P1 恒真投毒未被检出" >&2; SELF_BAD=1
        else
            echo "  [$id] P1 检出 ✓（恒真投毒 ⇒ 报红）"
            poisons=$((poisons + 1))
        fi
        # P2：反例② token 抹除 ⇒ 编译仍失败但无 token ⇒ 护栏必须报红
        if ! python3 - "$CF/$fn_gt" "$TMP/${id}_p2.cpp" "$token_gt" <<'PY'
import sys
src, dst, tok = sys.argv[1], sys.argv[2], sys.argv[3]
text = open(src, encoding="utf-8").read()
assert tok in text, f"P2 token missing: {tok}"
open(dst, "w", encoding="utf-8").write(text.replace(tok, "zzz-absent"))
PY
        then
            echo "SELF-TEST FAIL: [$id] P2 投毒生成失败" >&2; SELF_BAD=1; continue
        fi
        if expect_fail_with "$TMP/${id}_p2.cpp" "$token_gt" "$id" 2>/dev/null; then
            echo "SELF-TEST FAIL: [$id] P2 token 投毒未被检出" >&2; SELF_BAD=1
        else
            echo "  [$id] P2 检出 ✓（token 缺失 ⇒ 报红）"
            poisons=$((poisons + 1))
        fi
    done
    if [ "$SELF_BAD" = 1 ]; then exit 1; fi
    if [ "$fails" -ne 0 ]; then
        echo "SELF-TEST FAIL: 常规三段未全绿（$fails）⇒ 自证前提不成立" >&2; exit 1
    fi
    echo "verify_stream_ic_compile_guards --self-test: PASS（$checked 产品 · $poisons 投毒全被检出）"
    exit 0
fi

if [ "$fails" -ne 0 ]; then
    echo "❌ verify_stream_ic_compile_guards: FAIL（$fails 项 · $checked 产品）" >&2
    exit 1
fi
echo "✅ verify_stream_ic_compile_guards: PASS（G1 正例 · G2/G3 反例 + token · $checked 产品）"
