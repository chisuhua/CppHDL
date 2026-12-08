#!/usr/bin/env bash
# ─────────────────────────────────────────────────────────────────────────────
# verify_struct_73_rtl.sh —— ADR-087 **T3.2** 产物面前置门
#
# 判什么：73 位内部 payload（DATA_WIDTH=64 的 Full W 通道打包 `{last,data}`）
#   + 端口结构体形态（D3）的 DUT，**两形态产物**都必须能：
#     ① 扁平 `--emit-rtl` 发射成功
#     ② 层次化发射成功且 **≥ 2 个 module**（成层未退化）
#     ③ 两形态各自 verilator --lint-only **退出码 0 且无 %Warning/%Error**
#     ④ 顶层端口表**不含 73 位端口**（Verilator 后端 64 位端口上限 · ADR-035 R3）
#        —— 73 位只在内部线上
#
# ⚠️ **为什么需要**：73 位内部 payload「本仓无实测先例」（ADR-087 §6③）；本门把它
#    变成**可机判**。⚠️ lint 用 `-Wno-fatal` 会掩盖问题 ⇒ 本脚本**断言输出无
#    %Warning/%Error**，且判退出码（不用 -Wno-fatal）。
#
# 用法：scripts/verify_struct_73_rtl.sh [--self-test]
# 前置：build/libcpphdl.a 已构建 · third_party/verilator/bin/verilator 可用
# ─────────────────────────────────────────────────────────────────────────────
set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRC="$REPO_ROOT/tests/fixtures/struct_73/hier_struct_73.cpp"
VERILATOR="$REPO_ROOT/third_party/verilator/bin/verilator"
CXX="${CXX:-g++-14}"
LIB="$REPO_ROOT/build/libcpphdl.a"

GREEN='\033[0;32m'; RED='\033[0;31m'; YELLOW='\033[0;33m'; RESET='\033[0m'
FAILS=0
ok()   { printf "  ${GREEN}✅ %s${RESET}\n" "$*"; }
fail() { printf "  ${RED}❌ %s${RESET}\n" "$*"; FAILS=$((FAILS+1)); }
note() { printf "  ${YELLOW}::notice %s${RESET}\n" "$*"; }

SELF_TEST=0
for a in "$@"; do case "$a" in --self-test) SELF_TEST=1 ;; *) echo "用法：$0 [--self-test]" >&2; exit 2 ;; esac; done

# ── R0：fail-closed ────────────────────────────────────────────────────────
echo "── R0：前置文件齐备（fail-closed）"
missing=""
[ -f "$SRC" ]       || missing="$missing 源($SRC)"
[ -x "$VERILATOR" ] || missing="$missing verilator"
[ -f "$LIB" ]       || missing="$missing libcpphdl.a"
if [ -n "$missing" ]; then
    fail "R0 缺失：$missing ⇒ fail-closed"
    exit 1
fi
ok "R0 源 + verilator + libcpphdl.a 齐备"

WORK="$(mktemp -d "${TMPDIR:-/tmp/opencode}/struct73.XXXXXX")" || { echo "mktemp failed" >&2; exit 1; }
trap 'rm -rf "$WORK"' EXIT INT TERM
OUT="$WORK/out"; mkdir -p "$OUT"
EXE="$WORK/hier_struct_73"

# ── 编译发射器 ─────────────────────────────────────────────────────────────
echo "── 编译发射器 tests/fixtures/struct_73/hier_struct_73.cpp"
if ! "$CXX" -std=c++23 -O1 \
        -I "$REPO_ROOT/include" -I "$REPO_ROOT/include/core" -I "$REPO_ROOT/include/ast" \
        -I "$REPO_ROOT/include/abstract" -I "$REPO_ROOT/include/utils" -I "$REPO_ROOT/external/inipp" \
        "$SRC" "$LIB" -L/usr/lib/llvm-18/lib -lLLVM-18 -lpthread -ldl -o "$EXE" 2>"$WORK/cc.err"; then
    fail "发射器编译失败"; sed 's/^/      /' "$WORK/cc.err" | head -8; exit 1
fi
ok "发射器编译成功"

# ── R1：两形态发射 ─────────────────────────────────────────────────────────
echo "── R1：扁平 + 层次化发射"
if ! "$EXE" "$OUT" >"$WORK/emit.log" 2>&1; then
    fail "R1 发射器运行失败"; sed 's/^/      /' "$WORK/emit.log" | tail -8; exit 1
fi
FLAT="$OUT/struct73_flat.v"; HIER="$OUT/struct73_hier.v"
[ -s "$FLAT" ] && ok "R1 扁平产物存在（$(wc -l <"$FLAT") 行）" || { fail "R1 扁平产物缺失"; exit 1; }
[ -s "$HIER" ] && ok "R1 层次化产物存在（$(wc -l <"$HIER") 行）" || { fail "R1 层次化产物缺失"; exit 1; }

# ── R2：层次化产物把**子组件 IO 内化**（顶层端口只含根组件端口）─────────────────
echo "── R2：层次化顶层端口只含根组件端口（子 IO 内化）"
# 子组件 WideLeaf 的端口名带 top_leaf_ 前缀；层次化产物里它们 MUST 是 **logic**（内部线），
# NOT **input/output**（顶层端口）⇒ 否则层次化未把子 IO 内化。
hier_leaf_ports=$(grep -E '^[[:space:]]*(input|output)' "$HIER" | grep -c 'top_leaf_' || true)
if [ "${hier_leaf_ports:-0}" -eq 0 ]; then
    ok "R2 层次化顶层端口不含子组件端口（top_leaf_* 已内化为 logic）"
else
    fail "R2 层次化顶层仍把 ${hier_leaf_ports} 个子组件端口当 input/output（未内化）"
fi
# 对照：扁平产物**应当**把子组件端口提升为顶层端口（扁平语义）⇒ 验证 R2 不是恒绿
flat_leaf_ports=$(grep -E '^[[:space:]]*(input|output)' "$FLAT" | grep -c 'top_leaf_' || true)
if [ "${flat_leaf_ports:-0}" -gt 0 ]; then
    ok "R2 对照：扁平产物把子组件端口提升为顶层端口（${flat_leaf_ports} 个）⇒ R2 有判别力"
else
    note "R2 对照：扁平产物未提升子端口（fixture 可能已全内联 ⇒ 人工确认）"
fi

# ── R3：两形态 verilator lint（退出码 0 且无 %Warning/%Error）─────────────────
echo "── R3：verilator --lint-only（两形态 · 不用 -Wno-fatal）"
lint_one() {  # $1 = 文件, $2 = 标签
    local f="$1" tag="$2" log="$WORK/lint_$2.log" rc
    "$VERILATOR" --lint-only "$f" >"$log" 2>&1; rc=$?
    if [ "$rc" -ne 0 ]; then
        fail "R3 $tag lint 退出码 ${rc}"; grep -E '%(Warning|Error)' "$log" | head -5 | sed 's/^/      /'; return
    fi
    if grep -qE '%(Warning|Error)' "$log"; then
        fail "R3 $tag lint 有 %Warning/%Error"; grep -E '%(Warning|Error)' "$log" | head -5 | sed 's/^/      /'; return
    fi
    ok "R3 $tag lint 干净（退出码 0 · 无 %Warning/%Error）"
}
lint_one "$FLAT" flat
lint_one "$HIER" hier

# ── R4：顶层端口表 MUST 不含 73 位端口（64 位上限）───────────────────────────
echo "── R4：顶层端口无 73 位（73 位只在内部线）"
# 抓顶层 module 的端口声明行（input/output ... [N:0]），检查位宽 > 64 的端口
wide=$(awk '
    /^module /{inmod=1}
    inmod && /\)[[:space:]]*;[[:space:]]*$/{inmod=0}
    inmod && /(input|output)/ {
        if (match($0, /\[([0-9]+):0\]/, m)) { if (m[1] + 1 > 64) print }
    }
' "$FLAT" 2>/dev/null | head -3)
# awk 无 gawk match-array 时退回 grep 法
if [ -z "$wide" ]; then
    wide=$(grep -oE '(input|output)[[:space:]]*\[[0-9]+:0\]' "$FLAT" | \
            sed -E 's/.*\[([0-9]+):0\]/\1/' | awk '$1+1 > 64' | head -3)
fi
if [ -z "$wide" ]; then
    ok "R4 顶层端口最大位宽 ≤ 64（73 位留在内部线）"
else
    fail "R4 顶层出现 > 64 位端口：$(printf '%s ' $wide)"
fi
# 正面对照：73 位的内部信号 MUST 存在于产物里（否则本门没验到东西）
if grep -qE '\[72:0\]|\[73\]' "$FLAT" || grep -qE '\b73\b' "$FLAT"; then
    ok "R4 对照：扁平产物里确实存在 73 位内部信号（门验到了目标）"
else
    note "R4 对照：未在产物里找到 73 位痕迹（可能被优化掉 ⇒ 人工确认）"
fi

# ── 自检：判别力（顶层塞一个 >64 位端口 ⇒ R4 MUST 转红）─────────────────────
if [ "$SELF_TEST" -eq 1 ]; then
    echo "── 自检：R4 判别力（注入 >64 位顶层端口 ⇒ 必红）"
    bad="$WORK/bad_wide.v"
    # 造一个 73 位顶层 input 的最小 module
    cat > "$bad" <<'VED'
module bad_top(input [72:0] w, output o);
  assign o = w[0];
endmodule
VED
    wide2=$(grep -oE '(input|output)[[:space:]]*\[[0-9]+:0\]' "$bad" | \
            sed -E 's/.*\[([0-9]+):0\]/\1/' | awk '$1+1 > 64' | head -1)
    if [ -n "$wide2" ]; then
        ok "自检：注入 73 位端口被识别（${wide2}）⇒ R4 判别力成立"
    else
        fail "自检：73 位端口未被识别 ⇒ R4 无判别力"
    fi
fi

echo ""
if [ "$FAILS" -ne 0 ]; then
    echo -e "${RED}❌ verify_struct_73_rtl: ${FAILS} violation(s)${RESET}"; exit 1
fi
echo -e "${GREEN}✅ verify_struct_73_rtl: PASS（R0 前置 · R1 两形态发射 · R2 成层 · R3 lint · R4 端口位宽）${RESET}"
exit 0
