#!/usr/bin/env bash
# ─────────────────────────────────────────────────────────────────────────────
# run_all.sh —— P3 引擎切片的一键回归入口（不进构建）
#
# 依次编译 + 运行 7 个切片 fixture，全部 MUST PASS：
#   S1  1×1 直通 · S2 1×2 路由 · S3 2×1 仲裁 · S4 2×1 写侧完整
#   S5  2×1 完整（写+读+完成转指针）· S6 M×S 通用 · V16 与 AxiInterconnect4x4 逐拍等价
# （dut_only_4x4 / main 是定位辅助，不纳入回归门。）
#
# 用法：bash tests/fixtures/full_ic_skeleton/run_all.sh
# 前置：build/libcpphdl.a 已构建；解释器后端。退出码 0 = 全 PASS。
# ─────────────────────────────────────────────────────────────────────────────
set -uo pipefail
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
cd "$REPO_ROOT"

CXX="${CXX:-g++-14}"
OUT="$(mktemp -d "${TMPDIR:-/tmp/opencode}/p3slices.XXXXXX")" || { echo "mktemp failed" >&2; exit 1; }
trap 'rm -rf "$OUT"' EXIT INT TERM
INC=(-I include -I include/core -I include/ast -I include/abstract -I include/utils -I external/inipp -I tests/fixtures/full_ic_skeleton)
LIBS=(build/libcpphdl.a -L/usr/lib/llvm-18/lib -lLLVM-18 -lpthread -ldl)

FAIL=0
run() {  # $1 = 源文件, $2 = 名字
    local src="tests/fixtures/full_ic_skeleton/$1" name="$2" bin="$OUT/$2"
    printf '\n════ %s\n' "$name"
    if ! "$CXX" -std=c++23 -O1 "${INC[@]}" "$src" "${LIBS[@]}" -o "$bin" 2>"$OUT/$name.err"; then
        echo "  ✗ 编译失败"; sed 's/^/    /' "$OUT/$name.err" | head -8; FAIL=$((FAIL+1)); return
    fi
    if ! "$bin"; then echo "  ✗ 运行失败"; FAIL=$((FAIL+1)); fi
}

run s1_pass_through.cpp      S1_pass_through
run s2_route_1x2.cpp         S2_route_1x2
run s3_arb_2x1.cpp           S3_arb_2x1
run s4_write_2x1.cpp         S4_write_2x1
run s5_full_2x1.cpp          S5_full_2x1
run s6_generic_2x2.cpp       S6_generic_2x2
run l1_lite_1x1.cpp          L1_lite_1x1
run l2_lite_2x2.cpp          L2_lite_2x2
run l3_lite_2x7.cpp          L3_lite_2x7
run v16_equiv_4x4.cpp        V16_equiv_4x4
run v1a_equiv_lite.cpp       V1a_equiv_lite
run v1b_lite_contention.cpp  V1b_lite_reverse
run b1_live_lock.cpp         B1_live_lock
run b2_idle_payload.cpp      B2_idle_payload
run b4_lite_prot.cpp         B4_lite_prot
run err_lite.cpp             ERR_lite
run err_full.cpp             ERR_full
run err_isolation.cpp        ERR_isolation
run b2_reset.cpp             B2_reset

printf '\n════════════════════════════════════\n'
if [ "$FAIL" -eq 0 ]; then echo "ALL SLICES PASS ✓（19 个切片：S1–S6 + L1/L2/L3 + V16 + V1a + V1b″ + B1 + B2 + B4 + ERR(lite/full/iso) + B2_reset）"; exit 0; fi
echo "FAILED: $FAIL 个切片"; exit 1
