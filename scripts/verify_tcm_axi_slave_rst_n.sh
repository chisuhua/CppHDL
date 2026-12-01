#!/usr/bin/env bash
# verify_tcm_axi_slave_rst_n.sh —— `TcmAxiSlave` 的**低有效复位**护栏
#
# 判据来源 = capability `axi4-full-slave-burst` 的
#   「AXI4 Full 的存储包装从口（TcmAxiSlave）MUST 提供低有效复位」
#   + `include/axi4/AGENTS.md`「复位」条（低有效 · **在时钟沿生效** ·
#   `select(!io().rst_n, <init>, ...)` pattern · 未接线 = 永久复位）
#   + ADR-084（Accepted 2026-11-30）§2.2「mux 的 `rst_n` MUST 与下游 slave 同窗口复位」
#
# 判什么（**机械**）：
#   R1  `include/axi4/tcm_axi_slave.h` MUST 暴露 `ch_in<ch_bool> rst_n`（低有效）。
#   R2  该头里**每个** `ch_reg` 状态寄存器 MUST 用 `select(!io().rst_n, <init>, ...)` 复位 pattern
#       ⇒ 用「`ch_reg` 声明数 == 复位 pattern 数」判 ⇒ 漏一个 ⇒ 红。
#   R3  `.rddf/checks/input-port-required-registry.md` MUST 有 `TcmAxiSlave` / `rst_n` 行
#       （⇒ `scripts/verify_rst_n_wiring.sh` 才会把它纳入「实例化点 MUST 驱动」的扫描面）。
#   R4  **每个**实例化点 MUST 驱动 `rst_n`（未接线 = 永久复位 = 零编译错误的静默破坏）。
#
# 判别力自证（`--self-test`）：四份**投毒副本** ⇒ **各自必红**；基线 MUST 绿。
#
# 用法：
#   scripts/verify_tcm_axi_slave_rst_n.sh              # R1–R4
#   scripts/verify_tcm_axi_slave_rst_n.sh --self-test  # 投毒 + 基线
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SRC="$ROOT/include/axi4/tcm_axi_slave.h"
REG="$ROOT/.rddf/checks/input-port-required-registry.md"

green() { printf '\033[0;32m%s\033[0m\n' "$*"; }
red()   { printf '\033[1;31m%s\033[0m\n' "$*"; }

# 实例化点：含 `TcmAxiSlave<` 的源文件（排除头文件本体）
instances() {
    grep -rl 'TcmAxiSlave<' --include='*.h' --include='*.cpp' \
        "$ROOT/include" "$ROOT/examples" "$ROOT/tests" 2>/dev/null \
        | grep -v '/tcm_axi_slave\.h$'
}

check() {
    local f="$1" bad=0

    # R1：端口存在
    if ! grep -qE 'ch_in<[[:space:]]*ch_bool[[:space:]]*>[[:space:]]+rst_n;' "$f"; then
        red "❌ R1：缺 \`ch_in<ch_bool> rst_n;\` 端口（低有效复位是必需端口）"
        bad=1
    fi

    # R2：每个 ch_reg 状态寄存器都有复位 pattern
    # ⚠️ MUST 排除注释行 —— 否则头部那行「⚠️ 复位 pattern：`select(!io().rst_n, ...)`」
    #    会被算成 1 个 pattern ⇒ 掩盖 1 个漏复位（`--self-test` 投毒 2 就是靠这条抓住的）
    local regs pats
    regs="$(grep -cE 'ch_reg<' "$f")"
    pats="$(grep -E 'select\(!io\(\)\.rst_n,' "$f" | grep -vE '^[[:space:]]*//' | grep -c .)"
    if [ "$pats" -lt "$regs" ]; then
        red "❌ R2：状态寄存器 ${regs} 个，但只有 ${pats} 个用了 \`select(!io().rst_n, <init>, ...)\` 复位 pattern ⇒ 漏复位"
        bad=1
    fi

    # R3：登记表行
    if ! grep -qE '^\|[[:space:]]*`TcmAxiSlave`[[:space:]]*\|[[:space:]]*`rst_n`' "$REG"; then
        red "❌ R3：登记表缺 \`TcmAxiSlave\` / \`rst_n\` 行 ⇒ \`verify_rst_n_wiring.sh\` 不会扫描它的实例化点"
        bad=1
    fi

    # R4：每个实例化点 MUST 驱动 rst_n
    local inst
    while IFS= read -r inst; do
        [ -f "$inst" ] || continue
        if ! grep -qE '\.rst_n[[:space:]]*<<=' "$inst"; then
            red "❌ R4：实例化点未驱动 \`rst_n\`：${inst#$ROOT/}（未接线 = 永久复位）"
            bad=1
        fi
    done < <(instances)

    return $bad
}

self_test() {
    local tmp rc=0
    tmp="$(mktemp -d "${TMPDIR:-/tmp}/tcm-rstn.XXXXXX")" || { red "❌ mktemp 失败"; return 2; }

    # 基线：真实文件 MUST 绿
    if ! check "$SRC"; then
        red "❌ self-test 基线红（真实文件本身已违规）"
        rc=1
    fi

    # 投毒 1：删 rst_n 端口
    cp "$SRC" "$tmp/p1.h"
    sed -i 's/^[[:space:]]*ch_in<ch_bool>[[:space:]]*rst_n;$/        \/\/ removed/' "$tmp/p1.h"
    if check "$tmp/p1.h"; then red "❌ self-test 投毒 1（删 rst_n 端口）未转红"; rc=1; fi

    # 投毒 2：抽掉一个复位 pattern（b_valid）
    cp "$SRC" "$tmp/p2.h"
    python3 - "$tmp/p2.h" <<'PY'
import sys
p=sys.argv[1]; s=open(p,encoding="utf-8").read()
s=s.replace("""        b_valid->next = select(!io().rst_n, ch_bool(false),
                               select(b_set, ch_bool(true),""",
"""        b_valid->next = select(b_set, ch_bool(true),""")
open(p,"w",encoding="utf-8").write(s)
PY
    if check "$tmp/p2.h"; then red "❌ self-test 投毒 2（抽掉一个复位 pattern）未转红"; rc=1; fi

    # 投毒 3：登记表行删掉
    cp "$REG" "$tmp/reg.md"
    sed -i '/^| `TcmAxiSlave` | `rst_n`/d' "$tmp/reg.md"
    if REG="$tmp/reg.md" check "$SRC"; then red "❌ self-test 投毒 3（登记表缺行）未转红"; rc=1; fi

    # 投毒 4：造一个「实例化点未驱动 rst_n」的副本目录
    local fake="$tmp/fake"
    mkdir -p "$fake/include/axi4" "$fake/examples" "$fake/tests"
    cp "$ROOT/include/axi4/tcm_axi_slave.h" "$fake/include/axi4/"
    cat > "$fake/examples/poison_inst.h" <<'EOF'
#pragma once
#include "tcm_axi_slave.h"
struct PoisonInst { void describe() { ch::ch_module<axi4::TcmAxiSlave<32,32,12>> s{"s"}; } };
EOF
    if ROOT="$fake" check "$fake/include/axi4/tcm_axi_slave.h"; then
        red "❌ self-test 投毒 4（实例化点未驱动）未转红"; rc=1
    fi

    rm -rf "$tmp"
    [ "$rc" -eq 0 ] && green "✅ self-test: R1/R2/R3/R4 各自有判别力（四份投毒全部转红 · 基线绿）"
    return $rc
}

case "${1:-}" in
    "")          check "$SRC" && { green "✅ verify_tcm_axi_slave_rst_n: PASS（R1 端口 · R2 复位 pattern · R3 登记表 · R4 实例化点驱动）"; exit 0; } || { red "❌ verify_tcm_axi_slave_rst_n: FAIL"; exit 1; } ;;
    --self-test) self_test; exit $? ;;
    *)           red "未知参数：$1（允许：--self-test）"; exit 2 ;;
esac
