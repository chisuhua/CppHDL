#!/usr/bin/env bash
# scripts/select_integration_gates.sh —— **成本闸门的机械分类器**
#
# 用途（提案 `stream-soc-integration-gate-2026-12` 的 AC ⑧ / What Changes 3）：
#   按**一次改动**决定「必跑哪些门」⇒ ⇒ **门太贵 ⇒ 被绕过**是这类制度的头号死法 ⇒ ⇒
#   触发条件 MUST 是**机器可判**的 ⇒ ⇒ 不交给人判。
#
# ⚠️ **两条通道**（`--name-only` **结构性看不见内容级判据**⇒ ⇒ 只做路径通道 = 判据失效）：
#   · **通道 A · PATH**：改了什么**路径**（`.rddf/checks/stream-soc-integration-gates.md` 的 RULE 表）
#   · **通道 B · CONTENT**：diff 里**新增/删除**了 `ch_in` / `ch_out` /
#     `CH_HIERARCHY_LAYER` / `ch_mem` ⇒ ⇒ **跨层连接形态**变了（同上文件的 RULE 表）
#
# ⚠️ **fail-closed**：**未命中任何规则** ⇒ ⇒ **全量**（G1 G2 G3a G3b G4）。
# ⚠️ **文档面豁免**：**只**改文档 ⇒ ⇒ **无门**（⇒ 否则门第一天就对本提案自己的提交要求全量
#    ⇒ ⇒ 噪音 ⇒ ⇒ 被绕过）。
#
# 用法：
#   scripts/select_integration_gates.sh --diff-base <ref>
#       ⇒ stdout：必跑门集合（每行一个门 + 其命令）+ 一行摘要
#   scripts/select_integration_gates.sh --diff-base <ref> --json
#       ⇒ stdout：JSON（{"gates": [...], "changed": N, "rules": [...]}）
#   scripts/select_integration_gates.sh --self-test
#       ⇒ 分类器自身的判别力自检（合成输入 ⇒ 不需要 git）

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
GATES_DEF="$REPO_ROOT/.rddf/checks/stream-soc-integration-gates.md"

# ── 门定义（从 GATE 行读 ⇒ ⇒ 单一真相）────────────────────────────────
declare -a GATE_NAMES=()
declare -A GATE_CMD=()
load_gates() {
    GATE_NAMES=()
    GATE_CMD=()
    local line name cmd
    while IFS= read -r line; do
        case "$line" in
        "# GATE:"*)
            name="${line#\# GATE:}"
            name="${name# }"          # ⚠️ 去掉前缀后的**前导空格**（否则门名带空格 ⇒ 与 RULE 里的门名对不上）
            name="${name%%$'\t'*}"    # ⚠️ 只取**第一个字段**（门名）⇒ 命令在后面
            cmd="${line#*$'\t'}"
            GATE_NAMES+=("$name")
            GATE_CMD["$name"]="$cmd"
            ;;
        esac
    done <"$GATES_DEF"
}

# ── 规则表（RULE 行 ⇒ ⇒ 与门定义同源）────────────────────────────────
# ⇒ 形态：RULE:<kind>\t<pattern>[\t<pattern>…]\t<gate>[\t<gate>…]
declare -a RULE_LINES=()
load_rules() {
    RULE_LINES=()
    local line
    while IFS= read -r line; do
        case "$line" in
        "# RULE:"*) RULE_LINES+=("${line#\# RULE:}") ;;
        esac
    done <"$GATES_DEF"
}

# ── 分类核心（**可单测**：输入 = 路径列表 + diff 内容 ⇒ 输出 CLASS_GATES / CLASS_RULES）
# $1 = 路径列表（每行一个）· $2 = diff 内容（整段）
classify() {
    local paths="$1" diff_body="$2"
    local -a hit_gates=()
    local -a hit_rules=()
    local line kind rest
    local -a pats=()
    local -a gates=()
    local p

    while IFS= read -r line; do
        [ -z "$line" ] && continue
        kind="${line%%$'\t'*}"
        kind="${kind# }"            # ⚠️ 同上：去掉前导空格
        rest="${line#*$'\t'}"
        # 末尾的若干列是门名 ⇒ ⇒ 从右往左数不清 ⇒ ⇒ 约定：门名以 `G` 开头且
        #   只含大写字母 / 数字 ⇒ ⇒ 用「连续的大写门名段」切出来。
        local -a tail_gates=()
        local fields=()
        IFS=$'\t' read -r -a fields <<<"$rest"
        local i
        for ((i = ${#fields[@]} - 1; i >= 0; i--)); do
            case "${fields[$i]}" in
            G[0-9]* | "-" | "—" | "") ;;
            *) break ;;
            esac
            tail_gates=("${fields[$i]}" "${tail_gates[@]}")
        done
        local n_gate=${#tail_gates[@]}
        local n_pat=$(( ${#fields[@]} - n_gate ))
        pats=()
        for ((i = 0; i < n_pat; i++)); do pats+=("${fields[$i]}"); done
        gates=("${tail_gates[@]}")

        case "$kind" in
        PATH)
            for p in $paths; do
                for ((i = 0; i < n_pat; i++)); do
                    # shellcheck disable=SC2254
                    case "$p" in
                    ${pats[$i]}*)
                        # ⚠️ 去重：同一规则命中多个文件时只记一次（否则摘要里刷屏）
                        case " ${hit_rules[*]} " in
                        *" PATH ${pats[$i]} "*) ;;
                        *) hit_rules+=("PATH ${pats[$i]}") ;;
                        esac
                        hit_gates+=("${gates[@]}")
                        ;;
                    esac
                done
            done
            ;;
        DOCS)
            local all_docs=1
            for p in $paths; do
                local is_doc=0
                for ((i = 0; i < n_pat; i++)); do
                    # shellcheck disable=SC2254
                    case "$p" in
                    ${pats[$i]}) is_doc=1 ;;
                    esac
                done
                [ "$is_doc" -eq 0 ] && all_docs=0
            done
            if [ "$all_docs" -eq 1 ] && [ -n "$paths" ]; then
                hit_rules+=("DOCS 文档面豁免")
            fi
            ;;
        CONTENT)
            local hit=0
            for ((i = 0; i < n_pat; i++)); do
                if printf '%s' "$diff_body" | grep -qE "^[+-].*${pats[$i]}"; then
                    hit=1
                fi
            done
            if [ "$hit" -eq 1 ]; then
                hit_rules+=("CONTENT ${pats[*]}")
                hit_gates+=("${gates[@]}")
            fi
            ;;
        esac
    done < <(printf '%s\n' "${RULE_LINES[@]}")

    # ── fail-closed：未命中任何**产生门**的规则 ⇒ 全量 ──────────────
    local -a result=()
    local g
    for g in "${hit_gates[@]}"; do
        case "$g" in "-" | "—" | "") continue ;; esac
        case " ${result[*]} " in
        *" $g "*) ;;
        *) result+=("$g") ;;
        esac
    done
    if [ "${#result[@]}" -eq 0 ]; then
        if [ "${#hit_rules[@]}" -gt 0 ]; then
            # 只命中了 DOCS 豁免 ⇒ ⇒ 无门（**不是** fail-closed）
            :
        else
            for g in "${GATE_NAMES[@]}"; do
                result+=("$g")
            done
            hit_rules+=("（未命中任何规则 ⇒ fail-closed ⇒ 全量）")
        fi
    fi
    CLASS_GATES="${result[*]}"
    CLASS_RULES="${hit_rules[*]}"
    CLASS_RULE_ARR=("${hit_rules[@]}")
    return 0
}

has_gate() { # $1 = 门集合（空格分隔）· $2 = 门名
    case " $1 " in
    *" $2 "*) return 0 ;;
    esac
    return 1
}

self_test() {
    local fails=0
    local gates rules
    local body
    # ① 共享发射层 ⇒ G3a G3b G4
    body=""
    CLASS_GATES=""
    CLASS_RULES=""
    classify $'src/hierarchy_verilog.cpp\n' "$body"
    gates="$CLASS_GATES"
    if has_gate "$gates" G3a && has_gate "$gates" G3b && has_gate "$gates" G4; then
        :
    else
        echo "  ❌ 自检 ①（共享发射层 ⇒ G3a+G3b+G4）实际 = $gates"; fails=$((fails + 1))
    fi
    # ② IP 内部逻辑 ⇒ G1 + G2
    CLASS_GATES=""
    CLASS_RULES=""
    classify $'include/axi4/foo.h\n' "$body"
    gates="$CLASS_GATES"
    if has_gate "$gates" G1 && has_gate "$gates" G2; then
        :
    else
        echo "  ❌ 自检 ②（IP 面 ⇒ G1+G2）实际 = $gates"; fails=$((fails + 1))
    fi
    # ③ **内容级**：改 `include/**` 但 diff 里新增了 `ch_in<` ⇒ ⇒ 跨层形态 ⇒ G1 G2 G3a G3b
    CLASS_GATES=""
    CLASS_RULES=""
    body=$'+ ch_in<ch_uint<8>> x;'
    classify $'include/axi4/foo.h\n' "$body"
    gates="$CLASS_GATES"
    if has_gate "$gates" G3a && has_gate "$gates" G3b; then
        :
    else
        echo "  ❌ 自检 ③（内容级 ⇒ 跨层形态 ⇒ 加 G3a+G3b）实际 = $gates"; fails=$((fails + 1))
    fi
    # ④ **文档面豁免**：只改 `.md` ⇒ ⇒ 无门
    CLASS_GATES=""
    CLASS_RULES=""
    body=$'+ 一句文档'
    classify $'docs/foo.md\n' "$body"
    gates="$CLASS_GATES"
    if [ -n "$gates" ]; then
        echo "  ❌ 自检 ④（文档面 ⇒ 无门）实际 = $gates"; fails=$((fails + 1))
    fi
    # ⑤ **fail-closed**：改了一个**未登记**的路径 ⇒ ⇒ 全量
    CLASS_GATES=""
    CLASS_RULES=""
    body=""
    classify $'some/unknown/file.txt\n' "$body"
    gates="$CLASS_GATES"
    if has_gate "$gates" G1 && has_gate "$gates" G2 && has_gate "$gates" G3a &&
       has_gate "$gates" G3b && has_gate "$gates" G4; then
        :
    else
        echo "  ❌ 自检 ⑤（未命中 ⇒ 全量）实际 = $gates"; fails=$((fails + 1))
    fi
    # ⑥ `.rddf/checks/*.tsv` 的数据行 ⇒ ⇒ G3a（登记面变了 ⇒ 列守恒要重判）
    CLASS_GATES=""
    CLASS_RULES=""
    classify $'.rddf/checks/stream-ip-inventory.tsv\n' ""
    gates="$CLASS_GATES"
    if has_gate "$gates" G3a; then
        :
    else
        echo "  ❌ 自检 ⑥（登记面 ⇒ G3a）实际 = $gates"; fails=$((fails + 1))
    fi
    # ⑦ 发射层路径 ⇒ G3b + G3c（G3c = 交付证据义务的第二支护栏）
    CLASS_GATES=""
    CLASS_RULES=""
    classify $'src/hierarchy_verilog.cpp\n' ""
    gates="$CLASS_GATES"
    if has_gate "$gates" G3b && has_gate "$gates" G3c; then
        :
    else
        echo "  ❌ 自检 ⑦（发射层 ⇒ G3b+G3c）实际 = $gates"; fails=$((fails + 1))
    fi
    if [ "$fails" -eq 0 ]; then
        echo "✅ select_integration_gates --self-test: PASS（7 项）"
        return 0
    fi
    echo "❌ select_integration_gates --self-test: $fails 项失败"
    return 1
}

MODE="run"
BASE=""
JSON=0
while [ $# -gt 0 ]; do
    case "$1" in
    --diff-base) BASE="$2"; shift 2 ;;
    --json) JSON=1; shift ;;
    --self-test) MODE="self-test"; shift ;;
    -h | --help)
        sed -n '2,23p' "$0"
        exit 0
        ;;
    *) echo "用法：$0 --diff-base <ref> [--json] | --self-test" >&2; exit 2 ;;
    esac
done

if [ ! -f "$GATES_DEF" ]; then
    echo "::error::门定义缺失：$GATES_DEF" >&2
    exit 2
fi
load_gates
load_rules

if [ "$MODE" = "self-test" ]; then
    self_test
    exit $?
fi

if [ -z "$BASE" ]; then
    echo "用法：$0 --diff-base <ref> [--json]" >&2
    exit 2
fi

# ── 取改动（基线 ↔ 工作树 · **两点** diff · 含未跟踪文件）─────────────
CHANGED="$(git -C "$REPO_ROOT" diff --name-only "$BASE" 2>/dev/null || true)"
UNTRACKED="$(git -C "$REPO_ROOT" ls-files --others --exclude-standard 2>/dev/null || true)"
PATHS="$(printf '%s\n%s\n' "$CHANGED" "$UNTRACKED" | grep -v '^$' | sort -u || true)"
# ⚠️ **内容级通道的作用面 = 「声明端口的地方」**（`include/**` + `examples/**`）：
#    · **端口面**（`ch_in` / `ch_out` / `CH_HIERARCHY_LAYER` / `ch_mem`）只在这些地方变
#      ⇒ ⇒ 内容级判据**只**扫它们 ⇒ ⇒ 两点好处：
#        ① 「改个测试」/「改个脚本」**不**触发编译级门（⇒ ⇒ 成本闸门才守得住）；
#        ② **不扫**门定义文件自身（它**文本里**就写着 `ch_in<` ⇒ ⇒ 否则**自触发**）。
DIFF_BODY=""
for p in $PATHS; do
    case "$p" in
    include/* | examples/*) ;;
    *) continue ;;
    esac
    DIFF_BODY="$DIFF_BODY$(git -C "$REPO_ROOT" diff "$BASE" -- "$p" 2>/dev/null || true)"
done
if [ -n "$UNTRACKED" ]; then
    # ⚠️ 未跟踪文件**不在** `git diff` 里 ⇒ ⇒ 也要进「内容级」通道
    while IFS= read -r f; do
        [ -z "$f" ] && continue
        case "$f" in
        include/* | examples/*) ;;
        *) continue ;;
        esac
        [ -f "$REPO_ROOT/$f" ] || continue
        DIFF_BODY="$DIFF_BODY"$'\n'"$(sed 's/^/+/' "$REPO_ROOT/$f" 2>/dev/null || true)"
    done <<<"$UNTRACKED"
fi

CLASS_GATES=""
CLASS_RULES=""
classify "$PATHS" "$DIFF_BODY"

if [ "$JSON" -eq 1 ]; then
    # ⚠️ rules 的每一项**自身含空格**（`PATH include/axi4/`）⇒ ⇒ MUST 按数组逐项输出
    #    （按词切开 = 把一条规则拆成两个非法项）。
    json_escape() { sed -e 's/\\/\\\\/g' -e 's/"/\\"/g'; }
    printf '{"gates": ['
    first=1
    for g in $CLASS_GATES; do
        [ "$first" -eq 1 ] || printf ', '
        first=0
        printf '"%s"' "$(printf '%s' "$g" | json_escape)"
    done
    printf '], "changed": %s, "rules": [' \
        "$(printf '%s\n' "$PATHS" | grep -c . || true)"
    first=1
    for r in "${CLASS_RULE_ARR[@]}"; do
        [ "$first" -eq 1 ] || printf ', '
        first=0
        printf '"%s"' "$(printf '%s' "$r" | json_escape)"
    done
    printf ']}\n'
    exit 0
fi

for g in $CLASS_GATES; do
    cmd="${GATE_CMD[$g]:-$g}"
    printf '%s\t%s\n' "$g" "$cmd"
done
printf '# 改动 %s 个文件 · 命中规则：%s\n' \
    "$(printf '%s\n' "$PATHS" | grep -c . || true)" "${CLASS_RULES:-（无）}"
