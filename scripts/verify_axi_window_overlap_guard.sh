#!/usr/bin/env bash
# ─────────────────────────────────────────────────────────────────────────────
# verify_axi_window_overlap_guard.sh —— AXI 互连**窗口表两两不重叠**的
# 编译期判据是否**真的接上并承重**（change `axi-interconnect-window-overlap-guard-2026-11`）
#
# ⚠️ **为什么必须真编译**（design.md §3.2）：
#   helper 存在但**没接上** ⇒ 所有 TU 照旧编译 ⇒ 任何「测 helper」的用例都**恒绿**
#   ⇒ ⇒ 判别力只能落在「**接线**」上 ⇒ ⇒ 必须真调编译器。
#
# ⚠️ **判据**（G 编号与 design.md §3.2 一一对应）：
#   G1 接线     消费者集合每个组件源码含 `axi_windows_non_overlapping(` **调用点**
#   G2 拒收     重叠窗口 TU（两窗口**均合法**）⇒ **编译失败**且诊断命中 OVERLAP token
#   G3 放行     非重叠窗口 TU ⇒ **编译成功**（exit 0）
#   G4 覆盖面   消费者集合**每个**组件各一条重叠 TU ⇒ 均编译失败且命中 token
#   G5 反向面   消费者集合由 `include/axi4/**` **发现式扫描**（读 `Map::windows`）得出
#               ⇒ ⇒ 与接入清单**双向一致**（新增消费者未登记 ⇒ 红）
#   G7 生效     单窗口非法 TU ⇒ 编译失败且诊断命中 SINGLE token（M8 的唯一 catcher）
#   G8 夹具属性 每个 TU fixture 源码含 `static_assert(sizeof(Dut) > 0, "")`（M9 的 catcher）
#   G6 自检     `--self-test` 投毒（去掉某组件接入 / helper 去 constexpr）
#               ⇒ ⇒ MUST 转红；还原 ⇒ MUST 复绿
#
# ⚠️ **反向判据**（判据不是恒绿）：
#   * `bad_*` 夹具的窗口 **MUST 两窗口均合法**（base 按 size 对齐）—— 否则失败原因是
#     「单窗口非法」⇒ G2 会（正确地）报「原因不符」，但会误导实现者。
#   * 「编译失败」**不唯一** ⇒ G2/G4/G7 同时断言**诊断文本命中 token**
#     （M6「helper 去 constexpr」会让失败原因变样 ⇒ 只查 exit code 会误判为「守卫生效」）。
#   * G1 只断言**调用点存在** ⇒ 「断言真的被求值」由 **G7** 机械化证明
#     （取代不可判的文本位置分析）。
#
# ⚠️ **判别力自证**（`--self-test`，**不修改仓内文件**：投毒走**覆盖 include 目录**）：
#   P1–P3  逐组件把 `axi_windows_non_overlapping(...)` 换成 `true` ⇒ 重叠 TU **编译成功**
#          ⇒ G2/G4 必红
#   P4      helper 去 `constexpr` ⇒ 重叠 TU 仍失败但**诊断不含 token** ⇒ G2 必红
#   还原（去掉覆盖目录）⇒ 全部复绿。
#
# ⚠️ **前提声明**（与 ci.yml 中本 step 的环境对齐）：
#   * C++23 编译器：`$CXX`（默认 `g++`）⇒ **缺失 fail-closed**（红 + 明确消息）
#   * `include/**` 不含 gmp/mpfr 头 ⇒ `-fsyntax-only` **不链接**、秒级
#   * 不依赖网络 / git 历史 / verilator
#
# ⚠️ **消息里 MUST NOT 含反引号**（shell 双引号里的反引号 = 命令替换 ⇒ 消息被吞）。
#
# 用法：scripts/verify_axi_window_overlap_guard.sh [--self-test]
# ─────────────────────────────────────────────────────────────────────────────

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
FIX_DIR="$REPO_ROOT/scripts/fixtures/axi_window_overlap_guard"
CXX="${CXX:-g++}"

OVERLAP_TOKEN="axi-window-overlap-guard"
SINGLE_TOKEN="axi-window-single-guard"

INCLUDES=(
    -I"$REPO_ROOT/include"
    -I"$REPO_ROOT/include/core"
    -I"$REPO_ROOT/include/ast"
    -I"$REPO_ROOT/include/utils"
)

# 接入清单（**必须与 G5 的发现式扫描双向一致**）
CONSUMER_HEADERS=(
    "include/axi4/axi_lite_crossbar.h"
    "include/axi4/axi_interconnect_4x4.h"
    "include/axi4/axi4_lite_matrix.h"
    "include/axi4/stream_interconnect.h"
    "include/axi4/stream_interconnect_lite.h"
)
# 与 CONSUMER_HEADERS 逐项对齐的夹具前缀
CONSUMER_FIXTURES=(
    "crossbar"
    "interconnect_4x4"
    "matrix_2x2"
    "stream_full"
    "stream_lite"
)

SELF_TEST=0
for arg in "$@"; do
    case "$arg" in
        --self-test) SELF_TEST=1 ;;
        *) echo "用法：scripts/verify_axi_window_overlap_guard.sh [--self-test]" >&2; exit 2 ;;
    esac
done

GREEN='\033[0;32m'; RED='\033[0;31m'; RESET='\033[0m'
FAILS=0
ok()   { printf "  ${GREEN}✅ %s${RESET}\n" "$*"; }
fail() { printf "  ${RED}❌ %s${RESET}\n" "$*"; FAILS=$((FAILS + 1)); }

# compile <tu> [extra -I...]  ⇒ 诊断写 $TMP/cc.log，返回编译器退出码
cc_out=""
compile() {
    local tu="$1"; shift
    cc_out="$("$CXX" -std=c++23 -fsyntax-only -w "$@" "${INCLUDES[@]}" "$tu" 2>&1)"
    return $?
}

# ── R0：fail-closed ───────────────────────────────────────────────────────
echo "── R0：前提齐备（fail-closed）"
if ! command -v "$CXX" >/dev/null 2>&1; then
    fail "R0 找不到 C++ 编译器（CXX=$CXX）⇒ fail-closed（MUST NOT 静默通过）"
    exit 1
fi
for h in "${CONSUMER_HEADERS[@]}"; do
    [ -f "$REPO_ROOT/$h" ] || { fail "R0 缺少被测头 $h"; exit 1; }
done
for p in "${CONSUMER_FIXTURES[@]}"; do
    for k in ok bad single_bad; do
        [ -f "$FIX_DIR/${k}_${p}.cpp" ] || { fail "R0 缺少夹具 ${k}_${p}.cpp"; exit 1; }
    done
done
ok "R0 编译器 + 被测头 + 夹具齐备"

# ── G8：夹具属性（M9 的 catcher）─────────────────────────────────────────
echo "── G8：每个 TU fixture 含 static_assert(sizeof(Dut) > 0, \"\")"
g8_bad=0
while IFS= read -r f; do
    if ! grep -Fq 'static_assert(sizeof(Dut) > 0, "")' "$f"; then
        fail "G8 $(basename "$f") 缺少强制实例化断言 ⇒ 类作用域断言不会被求值"
        g8_bad=1
    fi
done < <(find "$FIX_DIR" -maxdepth 1 -name '*.cpp' | sort)
[ "$g8_bad" -eq 0 ] && ok "G8 全部夹具含强制实例化断言"

# ── G1：接线（调用点存在）────────────────────────────────────────────────
echo "── G1：消费者组件含 axi_windows_non_overlapping 调用点"
g1_bad=0
for h in "${CONSUMER_HEADERS[@]}"; do
    if ! grep -Fq 'axi_windows_non_overlapping(' "$REPO_ROOT/$h"; then
        fail "G1 ${h} 未接上重叠守卫（无调用点）"
        g1_bad=1
    fi
done
[ "$g1_bad" -eq 0 ] && ok "G1 ${#CONSUMER_HEADERS[@]} 个组件均含调用点"

# ── G5：反向面（发现式扫描 ⇔ 接入清单，双向）────────────────────────────
echo "── G5：消费者集合（读 Map::windows 的互连组件）与接入清单双向一致"
# ADR-092 D3：G5 发现根扩至 include/interconnect/**；扫的是**接上 axi4 侧守卫
# helper 调用点** (`axi_windows_non_overlapping(`) 的消费者 —— 中立层
# (`include/interconnect/window_desc.h`) 走中立 helper（由
# `verify_interconnect_window_guard.sh` 共享向量双跑守），不依赖 axi4。
derived="$(grep -rl 'axi_windows_non_overlapping(' \
             "$REPO_ROOT/include/axi4" "$REPO_ROOT/include/interconnect" \
             --include='*.h' 2>/dev/null \
           | xargs -r grep -l 'Map::windows' 2>/dev/null \
           | sed "s|^$REPO_ROOT/||" | sort)"
known="$(printf '%s\n' "${CONSUMER_HEADERS[@]}" | sort)"
if [ "$derived" != "$known" ]; then
    fail "G5 发现式扫描与接入清单不一致（新增消费者未登记 ⇒ 未接守卫也会恒绿）"
    printf '    发现式：\n%s\n' "$derived" | sed 's/^/      /'
    printf '    接入清单：\n%s\n' "$known" | sed 's/^/      /'
else
    ok "G5 消费者集合 = 接入清单（${#CONSUMER_HEADERS[@]} 个）"
fi

# ── G3：放行 ─────────────────────────────────────────────────────────────
echo "── G3：非重叠窗口 TU MUST 编译成功"
g3_bad=0
for p in "${CONSUMER_FIXTURES[@]}"; do
    if compile "$FIX_DIR/ok_${p}.cpp"; then
        :
    else
        fail "G3 ok_${p}.cpp 本应编译成功却失败（非重叠窗口被误拒）"
        printf '%s\n' "$cc_out" | sed 's/^/      /' | head -5
        g3_bad=1
    fi
done
[ "$g3_bad" -eq 0 ] && ok "G3 全部放行夹具编译成功"

# ── G2 + G4：拒收（每个组件各一条重叠 TU）───────────────────────────────
echo "── G2/G4：重叠窗口 TU MUST 编译失败且诊断命中 $OVERLAP_TOKEN"
g2_bad=0
for p in "${CONSUMER_FIXTURES[@]}"; do
    if compile "$FIX_DIR/bad_${p}.cpp"; then
        fail "G4 bad_${p}.cpp 本应编译失败却成功 ⇒ ${p} 的重叠守卫未生效（M7）"
        g2_bad=1
        continue
    fi
    if ! printf '%s' "$cc_out" | grep -Fq "$OVERLAP_TOKEN"; then
        fail "G2/G4 bad_${p}.cpp 编译失败但诊断未命中 token ⇒ 失败原因不符（M6）"
        printf '%s\n' "$cc_out" | sed 's/^/      /' | head -5
        g2_bad=1
    fi
done
[ "$g2_bad" -eq 0 ] && ok "G2/G4 ${#CONSUMER_FIXTURES[@]} 个组件均拒收且诊断命中 token"

# ── G7：断言真的生效（单窗口非法 ⇒ SINGLE token）────────────────────────
echo "── G7：单窗口非法 TU MUST 编译失败且诊断命中 $SINGLE_TOKEN"
g7_bad=0
for p in "${CONSUMER_FIXTURES[@]}"; do
    if compile "$FIX_DIR/single_bad_${p}.cpp"; then
        fail "G7 single_bad_${p}.cpp 本应编译失败却成功 ⇒ 单窗口守卫未在类作用域生效（M8）"
        g7_bad=1
        continue
    fi
    if ! printf '%s' "$cc_out" | grep -Fq "$SINGLE_TOKEN"; then
        fail "G7 single_bad_${p}.cpp 失败原因不是单窗口守卫（诊断未命中 token）"
        printf '%s\n' "$cc_out" | sed 's/^/      /' | head -5
        g7_bad=1
    fi
done
[ "$g7_bad" -eq 0 ] && ok "G7 ${#CONSUMER_FIXTURES[@]} 个组件的单窗口守卫均生效"

# ── 汇总 ─────────────────────────────────────────────────────────────────
if [ "$FAILS" -ne 0 ]; then
    printf '\n%s axiom-window-overlap-guard：%d 项失败%s\n' "$RED" "$FAILS" "$RESET"
    exit 1
fi
echo ""

# ── G6：自检（覆盖 include 目录投毒 ⇒ MUST 转红；去掉覆盖 ⇒ MUST 复绿）──
if [ "$SELF_TEST" -eq 1 ]; then
    echo "── G6：自检（投毒 MUST 转红，还原 MUST 复绿）"
    tmp="$(mktemp -d)"
    trap 'rm -rf "$tmp"' EXIT
    st_bad=0

    # 覆盖层：只放被投毒的头；其余头仍从仓内解析
    overlay="$tmp"
    mkdir -p "$overlay/include/axi4"

    poison_component() { # $1 = 头相对路径 ⇒ 覆盖层里的副本
        sed 's/axi_windows_non_overlapping([A-Za-z0-9_]*Map::windows)/true/' \
            "$REPO_ROOT/$1" > "$overlay/$1"
        if grep -Fq 'axi_windows_non_overlapping(' "$overlay/$1"; then
            return 1   # 投毒未生效 ⇒ fail-closed
        fi
        return 0
    }

    # P1–Pn：逐组件去掉接入 ⇒ 重叠 TU 变成「编译成功」⇒ G2/G4 判据被违反
    for i in "${!CONSUMER_HEADERS[@]}"; do
        rm -rf "$overlay/include/axi4"
        mkdir -p "$overlay/include/axi4"
        if ! poison_component "${CONSUMER_HEADERS[$i]}"; then
            fail "G6 投毒未生效（${CONSUMER_HEADERS[$i]}）⇒ 自检不成立"
            st_bad=1
            continue
        fi
        if compile "$FIX_DIR/bad_${CONSUMER_FIXTURES[$i]}.cpp" -I"$overlay/include"; then
            ok "G6 去掉 ${CONSUMER_HEADERS[$i]} 的接入 ⇒ 重叠 TU 编译成功 ⇒ 判据会转红（符合预期）"
        else
            fail "G6 去掉接入后重叠 TU 仍编译失败 ⇒ G2/G4 对该组件无判别力"
            st_bad=1
        fi
    done

    # P_last：helper 去 constexpr ⇒ 重叠 TU 仍失败但**诊断不含 token** ⇒ G2 判据被违反
    rm -rf "$overlay/include/axi4"
    mkdir -p "$overlay/include/axi4"
    sed 's/^constexpr bool axi_window_overlap(/bool axi_window_overlap(/' \
        "$REPO_ROOT/include/axi4/interconnect_common.h" > "$overlay/include/axi4/interconnect_common.h"
    if grep -Fq 'constexpr bool axi_window_overlap(' "$overlay/include/axi4/interconnect_common.h"; then
        fail "G6 投毒未生效（helper 去 constexpr）⇒ 自检不成立"
        st_bad=1
    elif compile "$FIX_DIR/bad_crossbar.cpp" -I"$overlay/include"; then
        fail "G6 helper 去 constexpr 后重叠 TU 竟编译成功 ⇒ 自检不成立"
        st_bad=1
    elif printf '%s' "$cc_out" | grep -Fq "$OVERLAP_TOKEN"; then
        fail "G6 helper 去 constexpr 后诊断仍命中 token ⇒ token 断言无判别力（M6 会逃逸）"
        st_bad=1
    else
        ok "G6 helper 去 constexpr ⇒ 失败原因不含 token ⇒ 仅查 exit code 的判据会误判（符合预期）"
    fi

    # 还原复绿（去掉覆盖目录 ⇒ 用仓内头）
    if [ "$st_bad" -eq 0 ]; then
        rm -rf "$overlay"
        if compile "$FIX_DIR/ok_crossbar.cpp" && \
           ! compile "$FIX_DIR/bad_crossbar.cpp" && \
           printf '%s' "$cc_out" | grep -Fq "$OVERLAP_TOKEN"; then
            ok "G6 还原后复绿（放行 + 拒收 + token 全部恢复）"
        else
            fail "G6 还原后未复绿 ⇒ 自检结论不可信"
            st_bad=1
        fi
    fi

    if [ "$st_bad" -ne 0 ]; then
        fail "G6 自检失败 ⇒ 护栏的判别力不可信"
        exit 1
    fi
    ok "G6 自检通过（投毒全部转红 · 还原复绿）"
fi

if [ "$SELF_TEST" -eq 1 ]; then
    ok "verify_axi_window_overlap_guard: PASS（G1/G2/G3/G4/G5/G7/G8 + G6）"
else
    ok "verify_axi_window_overlap_guard: PASS（G1/G2/G3/G4/G5/G7/G8）"
fi
exit 0
