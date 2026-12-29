#!/usr/bin/env bash
# verify_interconnect_window_guard.sh —— 窗口共享向量夹具双跑 + 单侧语义变异自检
#
# 判据（ADR-092 D3 / A7）：
#   R1 中立 helper（include/interconnect/window_desc.h）与 axi4 侧 helper
#      （include/axi4/interconnect_common.h）对同一组共享向量（tests/interconnect_window_vectors.h）
#      判定一致（编译期 static_assert 双跑；含合法/相邻/重叠/单窗非法/64 位边界）。
#   R2 --self-test：把中立侧 `window_overlap` 语义变异（< → <=）⇒ 必红；还原后复绿。
#
# 用法：scripts/verify_interconnect_window_guard.sh [--self-test]
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CXX="${CXX:-g++}"
SELF_TEST=0
[ "${1:-}" = "--self-test" ] && SELF_TEST=1

command -v "$CXX" >/dev/null 2>&1 || { echo "❌ 缺 C++ 编译器：$CXX" >&2; exit 2; }
[ -f "$ROOT/include/interconnect/window_desc.h" ] || { echo "❌ 缺 window_desc.h" >&2; exit 2; }
[ -f "$ROOT/tests/interconnect_window_vectors.h" ] || { echo "❌ 缺共享向量夹具" >&2; exit 2; }

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
TU="$TMP/win_guard.cpp"
cat > "$TU" <<'CPP'
#include "interconnect/window_desc.h"
#include "axi4/interconnect_common.h"
#include "interconnect_window_vectors.h"
using namespace ch::interconnect;
using namespace ch_test::interconnect::window_vectors;

static constexpr WindowDesc n_adj[2] = {{kAdjacent[0].base, kAdjacent[0].size},
                                       {kAdjacent[1].base, kAdjacent[1].size}};
static constexpr WindowDesc n_ovl[2] = {{kOverlap[0].base, kOverlap[0].size},
                                       {kOverlap[1].base, kOverlap[1].size}};
static constexpr WindowDesc n_top[2] = {{kTopBoundary[0].base, kTopBoundary[0].size},
                                       {kTopBoundary[1].base, kTopBoundary[1].size}};
static constexpr WindowDesc n_una[1] = {{kUnaligned[0].base, kUnaligned[0].size}};
static constexpr WindowDesc n_zero[1] = {{kZeroSize[0].base, kZeroSize[0].size}};

static constexpr axi4::AxiAddrWindow a_adj[2] = {
    {kAdjacent[0].base, kAdjacent[0].size}, {kAdjacent[1].base, kAdjacent[1].size}};
static constexpr axi4::AxiAddrWindow a_ovl[2] = {
    {kOverlap[0].base, kOverlap[0].size}, {kOverlap[1].base, kOverlap[1].size}};
static constexpr axi4::AxiAddrWindow a_top[2] = {
    {kTopBoundary[0].base, kTopBoundary[0].size}, {kTopBoundary[1].base, kTopBoundary[1].size}};

// 双跑一致（共享向量夹具）
static_assert(windows_non_overlapping(n_adj) == axi4::axi_windows_non_overlapping(a_adj));
static_assert(windows_non_overlapping(n_ovl) == axi4::axi_windows_non_overlapping(a_ovl));
static_assert(windows_non_overlapping(n_top) == axi4::axi_windows_non_overlapping(a_top));
static_assert(window_overlap(n_adj[0], n_adj[1]) ==
              axi4::axi_window_overlap(a_adj[0], a_adj[1]));
static_assert(window_overlap(n_ovl[0], n_ovl[1]) ==
              axi4::axi_window_overlap(a_ovl[0], a_ovl[1]));
// 单窗非法 / 边界
static_assert(!window_is_valid(n_una[0]));
static_assert(!window_is_valid(n_zero[0]));
static_assert(windows_non_overlapping(n_adj));
static_assert(!windows_non_overlapping(n_ovl));
static_assert(window_fits(n_adj[0], 32));

// ADR-103：路由窗口向量组（RoutedWindowDesc ↔ AxiLiteMapWindow）双跑 + kErr 等值断言
static constexpr RoutedWindowDesc r_multi[3] = {
    {0x0000'1000ull, 0x1000ull, 1u},
    {0x0000'2000ull, 0x1000ull, kErr},
    {0x0000'3000ull, 0x1000ull, 0u},
};
static constexpr axi4::AxiLiteMapWindow al_multi[3] = {
    {0x0000'1000ull, 0x1000ull, 1u},
    {0x0000'2000ull, 0x1000ull, axi4::kErr},
    {0x0000'3000ull, 0x1000ull, 0u},
};
static_assert(windows_non_overlapping(r_multi) ==
              axi4::axi_windows_non_overlapping(al_multi));
static_assert(windows_non_overlapping(r_multi));
static_assert(window_overlap(r_multi[0], r_multi[1]) ==
              axi4::axi_window_overlap(al_multi[0], al_multi[1]));
static_assert(!window_overlap(r_multi[0], r_multi[1]));
static_assert(kErr == axi4::kErr);
static_assert(r_multi[1].target == axi4::kErr);

// 不同合法 target 但几何重叠（对齐）
static constexpr RoutedWindowDesc r_ovl[2] = {
    {0x0000'2000ull, 0x2000ull, 0u},
    {0x0000'3000ull, 0x1000ull, 1u},
};
static constexpr axi4::AxiLiteMapWindow al_ovl[2] = {
    {0x0000'2000ull, 0x2000ull, 0u},
    {0x0000'3000ull, 0x1000ull, 1u},
};
static_assert(windows_non_overlapping(r_ovl) ==
              axi4::axi_windows_non_overlapping(al_ovl));
static_assert(!windows_non_overlapping(r_ovl));
CPP

check() {
    "$CXX" -std=c++23 -fsyntax-only -w "$@" \
        -I"$ROOT/tests" -I"$ROOT/include" -I"$ROOT/include/core" \
        -I"$ROOT/include/ast" -I"$ROOT/include/utils" "$TU" 2>"$TMP/cc.err"
}

if check; then
    echo "  ✅ R1 窗口共享向量夹具双跑一致（中立 helper ↔ axi4 helper；语法期 static_assert）"
else
    echo "  ❌ R1 窗口共享向量双跑失败" >&2
    head -10 "$TMP/cc.err" >&2
    exit 1
fi

if [ "$SELF_TEST" = "1" ]; then
    mkdir -p "$TMP/overlay/include/interconnect"
    python3 - "$ROOT/include/interconnect/window_desc.h" "$TMP/overlay/include/interconnect/window_desc.h" <<'PY'
import sys
src = open(sys.argv[1], encoding="utf-8").read()
assert "< a.size" in src, "poison anchor not found"
out = src.replace("< a.size", "<= a.size", 1)
open(sys.argv[2], "w", encoding="utf-8").write(out)
PY
    if check -I"$TMP/overlay/include"; then
        echo "  ❌ R2 单侧语义变异（window_overlap < → <=）未被抓住" >&2
        exit 1
    fi
    echo "  ✅ R2 单侧语义变异（window_overlap < → <=）⇒ 必红（双跑夹具判别力自证）"
    if ! check; then
        echo "  ❌ R2 还原后未复绿" >&2
        exit 1
    fi
    echo "  ✅ R2 还原后复绿"
fi
echo "✅ verify_interconnect_window_guard: PASS"
