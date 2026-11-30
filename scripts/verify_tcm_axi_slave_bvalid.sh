#!/usr/bin/env bash
# verify_tcm_axi_slave_bvalid.sh —— `TcmAxiSlave` 的写响应**保持**护栏
#
# 判据来源 = `openspec/specs/axi4-full-slave-burst/spec.md` 的
#   「AXI4 Full 的存储包装从口（TcmAxiSlave）MUST 遵守同一相位分离与响应保持形态」
#   + `include/axi4/AGENTS.md` ANTI-PATTERNS 的「Combinational BVALID/RVALID」禁令
#   + ADR-084 **D3**（本项是 D-4′ 的硬前置）
#
# 判什么（**机械**）：
#   R1  正向：`include/axi4/tcm_axi_slave.h` 的 `bvalid` MUST 由**寄存器**驱动
#       （只允许 `io().bvalid <<= b_valid;`）⇒ 出现任何其它 RHS ⇒ 红。
#   R2  反向：MUST 存在 `ch_reg<ch_bool> ... b_valid{...}`（保持寄存器本体）
#       ⇒ 否则「删掉 bvalid」也能满足 R1 ⇒ 静默缩面。
#   R3  反向：`aw_ready` MUST 带 `!b_valid` 门控（写方向单 outstanding **跨 B 握手**）
#       ⇒ 否则新 AW 会插进未取走的 B ⇒ 响应丢失 / `bid` 中途变化。
#
# 判别力自证（`--self-test`）：把三份**投毒副本**分别写到临时目录 ⇒ **各自必红**；
#   未投毒的基线 MUST 绿。⇒ ⇒ 判据非恒绿。
#
# 用法：
#   scripts/verify_tcm_axi_slave_bvalid.sh              # R1–R3
#   scripts/verify_tcm_axi_slave_bvalid.sh --self-test  # 投毒 + 基线
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRC="$ROOT/include/axi4/tcm_axi_slave.h"

green() { printf '\033[0;32m%s\033[0m\n' "$*"; }
red()   { printf '\033[1;31m%s\033[0m\n' "$*"; }

# ── 判据（接受一个文件路径 ⇒ 返回 0 全绿 / 1 有违规）────────────────────
check() {
    local f="$1" bad=0 line rhs
    [ -f "$f" ] || { red "❌ 缺文件：$f"; return 1; }

    # R1：bvalid 只允许由 b_valid 驱动
    while IFS= read -r line; do
        rhs="$(printf '%s' "$line" | sed -E 's/.*bvalid[[:space:]]*<<=[[:space:]]*//; s/;.*//; s/[[:space:]]+$//')"
        if [ "$rhs" != "b_valid" ]; then
            red "❌ R1：\`io().bvalid\` 的驱动表达式 = 「$rhs」⇒ MUST 只允许 \`b_valid\`（组合脉冲 = AXI 禁形态）"
            bad=1
        fi
    done < <(grep -nE 'io\(\)\.bvalid[[:space:]]*<<=' "$f")
    if ! grep -qE 'io\(\)\.bvalid[[:space:]]*<<=' "$f"; then
        red "❌ R1：找不到 \`io().bvalid <<=\` ⇒ fail-closed"
        bad=1
    fi

    # R2：保持寄存器本体必须存在
    if ! grep -qE 'ch_reg<[[:space:]]*ch_bool[[:space:]]*>[[:space:]]+b_valid\{' "$f"; then
        red "❌ R2：缺保持寄存器 \`ch_reg<ch_bool> b_valid{...}\` ⇒ 只删 bvalid 也能满足 R1（静默缩面）"
        bad=1
    fi

    # R3：aw_ready 必须带 !b_valid 门控
    local aw
    aw="$(grep -nE 'io\(\)\.aw_ready[[:space:]]*<<=' "$f" | head -1)"
    if [ -z "$aw" ]; then
        red "❌ R3：找不到 \`io().aw_ready <<=\` ⇒ fail-closed"
        bad=1
    elif ! printf '%s' "$aw" | grep -q '!b_valid'; then
        red "❌ R3：\`aw_ready\` 缺 \`!b_valid\` 门控 ⇒ 写方向单 outstanding 未跨 B 握手（响应可能丢失 / bid 中途变化）"
        bad=1
    fi

    return $bad
}

# ── self-test：三份投毒副本 + 基线 ──────────────────────────────────────
self_test() {
    local tmp rc=0 t
    tmp="$(mktemp -d "${TMPDIR:-/tmp}/tcm-bvalid.XXXXXX")" || { red "❌ mktemp 失败"; return 2; }

    # 基线：真实文件 MUST 绿
    if ! check "$SRC"; then
        red "❌ self-test 基线红（真实文件本身已违规）"
        rc=1
    fi

    # 投毒 1：bvalid 改组合
    cp "$SRC" "$tmp/poison1.h"
    sed -i 's/io().bvalid <<= b_valid;/io().bvalid <<= w_active \& w_fire \& io().w_last;/' "$tmp/poison1.h"
    if check "$tmp/poison1.h"; then red "❌ self-test 投毒 1（组合 bvalid）未转红"; rc=1; fi

    # 投毒 2：删保持寄存器
    cp "$SRC" "$tmp/poison2.h"
    sed -i 's/^[[:space:]]*ch_reg<ch_bool>[[:space:]]*b_valid{false, "b_valid"};[[:space:]]*$/\/\/ removed/' "$tmp/poison2.h"
    if check "$tmp/poison2.h"; then red "❌ self-test 投毒 2（删保持寄存器）未转红"; rc=1; fi

    # 投毒 3：aw_ready 去掉 !b_valid
    cp "$SRC" "$tmp/poison3.h"
    sed -i 's/!r_active \& !w_active \& !b_valid;/!r_active \& !w_active;/' "$tmp/poison3.h"
    if check "$tmp/poison3.h"; then red "❌ self-test 投毒 3（aw_ready 缺门控）未转红"; rc=1; fi

    rm -rf "$tmp"
    [ "$rc" -eq 0 ] && green "✅ self-test: R1/R2/R3 各自有判别力（三份投毒全部转红 · 基线绿）"
    return $rc
}

case "${1:-}" in
    "")          check "$SRC" && { green "✅ verify_tcm_axi_slave_bvalid: PASS（R1 保持驱动 · R2 寄存器本体 · R3 aw_ready 门控）"; exit 0; } || { red "❌ verify_tcm_axi_slave_bvalid: FAIL"; exit 1; } ;;
    --self-test) self_test; exit $? ;;
    *)           red "未知参数：$1（允许：--self-test）"; exit 2 ;;
esac
