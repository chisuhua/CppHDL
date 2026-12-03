#!/usr/bin/env bash
# scripts/verify_runtime_budget_registry.sh
#
# 护栏：**运行时预算登记表**的 schema 与复核期（ADR-085 D2 / D4 / D5）。
#
# 为什么需要它（ADR-085 D4 明文）：
#   「登记抬预算」是**例外** ⇒ 必须有复核期 ⇒ **复核期到期未复核 MUST fail-closed**
#   （视同未登记 ⇒ 判红）。若登记表只写在报告里、没有脚本可读的载体，这条
#   fail-closed **无法机械化** ⇒ 例外会悄悄变成常规路径。
#
# 判据（R1–R4）：
#   R1 schema：每行 10 列（见 `#COLUMNS:`），必填字段非空，枚举值合法；
#   R2 数值：`budget_s` MUST > `measured_s`（预算必须比实测留出余量）；
#   R3 复核期：`action ∈ {raise-with-registration, known-failing}` 的行
#      MUST 有 `review_by`（YYYY-MM-DD）且**不得早于今天**（到期 ⇒ 判红）；
#      其余 action 的 `review_by` MUST 为 `-`；
#   R4 唯一性：`(key, layer, build_config)` MUST 唯一（否则覆盖语义不确定）。
#
# 可选交叉核对（`--build-dir <dir>`）：用 `ctest --show-only=json-v1` 的
# **实际 TIMEOUT 属性**与登记表 `ctest` 行逐条比对 ⇒ 防「改了 CMake 没改登记」
# 或「改了登记没改 CMake」的静默分叉（V11）。
#
# 用法：
#   scripts/verify_runtime_budget_registry.sh [--check] [--build-dir DIR]
#   scripts/verify_runtime_budget_registry.sh --lookup <key> <build_config>
#   scripts/verify_runtime_budget_registry.sh --self-test
#
# Exit codes: 0 = 通过 / lookup 命中；1 = 违规 / lookup 未命中 / 表缺失。
#
# ⚠️ 可移植性：只用 POSIX sh 工具（awk/sed/grep/date）+ python3（JSON）。
#    不用 `declare -A`（macOS 系统 bash 3.2 没有）。

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REGISTRY="${RB_REGISTRY:-$REPO_ROOT/.rddf/checks/runtime-budget-registry.tsv}"
TODAY="$(date -u +%Y-%m-%d)"

RED='\033[0;31m'
GREEN='\033[0;32m'
NC='\033[0m'

violations=0
violation() { printf "${RED}VIOLATION${NC} %s\n" "$1" >&2; violations=$((violations + 1)); }

usage() {
    sed -n '2,40p' "${BASH_SOURCE[0]}" | sed -n 's/^# \{0,1\}//p'
}

# ---------------------------------------------------------------------------
# lookup：返回某 (layer, key, build_config) 的 budget_s。
# 优先级：精确 config > `any`；同层内取第一条命中。
# ---------------------------------------------------------------------------
do_lookup() {
    local want="$1" cfg="$2"
    [ -f "$REGISTRY" ] || return 1
    awk -F'\t' -v k="$want" -v c="$cfg" '
        /^#/ || NF == 0 { next }
        NF != 10 { next }
        $1 == k && ($3 == c || $3 == "any") {
            if ($3 == c) { print $6; found = 1; exit }
            if (!found_any) { any = $6; found_any = 1 }
        }
        END { if (!found && found_any) print any }
    ' "$REGISTRY"
}

# ---------------------------------------------------------------------------
# schema + freshness：逐行校验
# ---------------------------------------------------------------------------
check_registry() {
    local build_dir="${1:-}"

    if [ ! -f "$REGISTRY" ]; then
        violation "登记表不存在：$REGISTRY（ADR-085 D4 ⇒ fail-closed）"
        return
    fi

    # `#COLUMNS:` 表头 = 列序的唯一真相（与本脚本的字段顺序 MUST 一致）。
    local cols
    cols="$(sed -n 's/^#COLUMNS:[[:space:]]*//p' "$REGISTRY" | head -1)"
    if [ "$cols" != "key layer build_config measured_s basis budget_s action review_by machine note" ]; then
        violation "#COLUMNS 表头与脚本期望不一致（实际：'$cols'）"
        return
    fi

    local line_no=0 key layer cfg meas basis bud act rev mach note extra
    while IFS=$'\t' read -r key layer cfg meas basis bud act rev mach note extra; do
        line_no=$((line_no + 1))
        case "$key" in ''|'#'*) continue ;; esac

        if [ -n "${extra:-}" ]; then
            violation "第 $line_no 行字段过多（>10）⇒ 行内可能含未转义的 tab"
            continue
        fi
        if [ -z "$key" ] || [ -z "$layer" ] || [ -z "$cfg" ] || [ -z "$meas" ] \
           || [ -z "$basis" ] || [ -z "$bud" ] || [ -z "$act" ] || [ -z "$rev" ] \
           || [ -z "$mach" ] || [ -z "$note" ]; then
            violation "第 $line_no 行有空的必填字段（key='$key'）"
            continue
        fi
        case "$layer" in ctest|guard-example|guard-default) ;; *)
            violation "第 $line_no 行 layer 非法：'$layer'（允许 ctest/guard-example/guard-default）" ;;
        esac
        case "$cfg" in Release|Debug|any) ;; *)
            violation "第 $line_no 行 build_config 非法：'$cfg'（允许 Release/Debug/any）" ;;
        esac
        case "$basis" in measured|derived|lower-bound) ;; *)
            violation "第 $line_no 行 basis 非法：'$basis'（允许 measured/derived/lower-bound）" ;;
        esac
        case "$act" in baseline|optimize|raise-with-registration|known-failing) ;; *)
            violation "第 $line_no 行 action 非法：'$act'" ;;
        esac
        if ! printf '%s' "$meas" | grep -qE '^[0-9]+(\.[0-9]+)?$'; then
            violation "第 $line_no 行 measured_s 非数值：'$meas'"
        fi
        if ! printf '%s' "$bud" | grep -qE '^[0-9]+$'; then
            violation "第 $line_no 行 budget_s 非整数：'$bud'"
        elif printf '%s' "$meas" | grep -qE '^[0-9]+(\.[0-9]+)?$'; then
            if ! awk -v b="$bud" -v m="$meas" 'BEGIN { exit !(b + 0 > m + 0) }'; then
                violation "第 $line_no 行 budget_s ($bud) MUST > measured_s ($meas)"
            fi
        fi

        if [ "$act" = "raise-with-registration" ] || [ "$act" = "known-failing" ]; then
            if ! printf '%s' "$rev" | grep -qE '^[0-9]{4}-[0-9]{2}-[0-9]{2}$'; then
                violation "第 $line_no 行 review_by 非法（例外行 MUST 有 YYYY-MM-DD）：'$rev'"
            elif [[ "$rev" < "$TODAY" ]]; then
                violation "第 $line_no 行 **复核期已过**（review_by=$rev < today=$TODAY）⇒ 登记失效 ⇒ 视同未登记（ADR-085 D4 fail-closed）"
            fi
        elif [ "$rev" != "-" ]; then
            violation "第 $line_no 行 action='$act' 的 review_by MUST 为 '-'（实际：'$rev'）"
        fi
    done < "$REGISTRY"

    # R4 唯一性
    local dups
    dups="$(grep -v '^#' "$REGISTRY" | awk -F'\t' 'NF == 10 { print $1 "\t" $2 "\t" $3 }' \
            | sort | uniq -d)"
    if [ -n "$dups" ]; then
        while IFS= read -r d; do
            [ -n "$d" ] && violation "重复登记 (key/layer/build_config)：$d"
        done <<< "$dups"
    fi

    # 可选：与构建目录的实际 ctest TIMEOUT 交叉核对
    if [ -n "$build_dir" ]; then
        if [ ! -f "$build_dir/CMakeCache.txt" ]; then
            violation "--build-dir '$build_dir' 不是已 configure 的构建目录"
        else
            local build_cfg json_tmp
            build_cfg="$(sed -n 's/^CMAKE_BUILD_TYPE:STRING=//p' "$build_dir/CMakeCache.txt" | head -1)"
            [ -n "$build_cfg" ] || build_cfg="Release"
            json_tmp="$(mktemp)"
            if ! ctest --test-dir "$build_dir" --show-only=json-v1 > "$json_tmp" 2>/dev/null; then
                violation "ctest --show-only=json-v1 在 '$build_dir' 失败 ⇒ 无法交叉核对"
            else
                python3 - "$REGISTRY" "$json_tmp" "$build_cfg" <<'PY' || violations=$((violations + 1))
import csv, json, sys
reg, js, cfg = sys.argv[1], sys.argv[2], sys.argv[3]
tests = {}
for t in json.load(open(js)).get("tests", []):
    props = {p.get("name"): p.get("value") for p in t.get("properties", [])}
    tests[t.get("name")] = props.get("TIMEOUT")
bad = 0
for row in csv.reader(open(reg), delimiter="\t"):
    if not row or row[0].startswith("#") or len(row) != 10:
        continue
    key, layer, rcfg, _meas, _basis, bud, _act, _rev, _mach, _note = row
    if layer != "ctest" or rcfg not in (cfg, "any"):
        continue
    if key not in tests:
        print(f"VIOLATION ctest 行 '{key}' 在登记表里，但构建目录（{cfg}）没有该 test", file=sys.stderr)
        bad += 1
        continue
    actual = tests[key]
    # ctest 的 JSON 把 TIMEOUT 写成浮点串（如 "300.0"）⇒ 必须按数值比较。
    if actual is None or float(actual) != float(bud):
        print(f"VIOLATION '{key}'（{cfg}）的 ctest TIMEOUT={actual} ≠ 登记 budget={bud}", file=sys.stderr)
        bad += 1
sys.exit(1 if bad else 0)
PY
            fi
            rm -f "$json_tmp"
        fi
    fi
}

# ---------------------------------------------------------------------------
# --self-test：fixtures（PASS 基线 + 5 条投毒，各自必红）
# ---------------------------------------------------------------------------
self_test() {
    local tmp rc fails=0
    tmp="$(mktemp -d)"
    trap 'rm -rf "$tmp"' RETURN

    HDR='#COLUMNS: key layer build_config measured_s basis budget_s action review_by machine note'

    write_reg() { printf '%s\n%s\n' "$HDR" "$1" > "$2"; }

    run_case() {
        local name="$1" expect="$2" body="$3"
        write_reg "$body" "$tmp/reg.tsv"
        RB_REGISTRY="$tmp/reg.tsv" RB_SKIP_REGISTRY_CHECK=0 \
            bash "${BASH_SOURCE[0]}" --check >/dev/null 2>&1
        rc=$?
        if { [ "$expect" = "red" ] && [ "$rc" -ne 0 ]; } || \
           { [ "$expect" = "green" ] && [ "$rc" -eq 0 ]; }; then
            printf "  PASS  %s（exit %s，期望 %s）\n" "$name" "$rc" "$expect"
        else
            printf "  ${RED}FAIL${NC}  %s（exit %s，期望 %s）\n" "$name" "$rc" "$expect"
            fails=$((fails + 1))
        fi
    }

    # 基线：一条 baseline（review '-'）+ 一条未到期的例外
    run_case "baseline-green" green \
"t_a	ctest	Release	10	measured	300	baseline	-	ci	note a
t_b	guard-example	any	20	measured	180	raise-with-registration	2099-01-01	ci	note b"
    # 投毒 1：budget <= measured
    run_case "budget-not-above-measured" red \
"t_a	ctest	Release	300	measured	300	baseline	-	ci	note"
    # 投毒 2：例外行复核期已过
    run_case "stale-review-period" red \
"t_b	guard-example	any	20	measured	180	raise-with-registration	2000-01-01	ci	note"
    # 投毒 3：action 非法
    run_case "bad-action" red \
"t_a	ctest	Release	10	measured	300	bogus	-	ci	note"
    # 投毒 4：字段数不足（9 列）
    run_case "wrong-field-count" red \
"t_a	ctest	Release	10	measured	300	baseline	-	ci"
    # 投毒 5：重复 (key, layer, build_config)
    run_case "duplicate-key" red \
"t_a	ctest	Release	10	measured	300	baseline	-	ci	n
t_a	ctest	Release	11	measured	301	baseline	-	ci	n"

    # lookup 语义：精确 config 优先于 any
    write_reg "t_x	ctest	any	10	measured	100	baseline	-	ci	n
t_x	ctest	Debug	50	measured	500	baseline	-	ci	n" "$tmp/reg.tsv"
    local got
    got="$(RB_REGISTRY="$tmp/reg.tsv" bash "${BASH_SOURCE[0]}" --lookup t_x Debug)"
    if [ "$got" = "500" ]; then
        printf "  PASS  lookup-exact-over-any（%s）\n" "$got"
    else
        printf "  ${RED}FAIL${NC}  lookup-exact-over-any（got '%s'，期望 500）\n" "$got"
        fails=$((fails + 1))
    fi

    if [ "$fails" -eq 0 ]; then
        printf "${GREEN}self-test PASS${NC}\n"
        return 0
    fi
    printf "${RED}self-test FAIL（%s 项）${NC}\n" "$fails" >&2
    return 1
}

# ---------------------------------------------------------------------------
# 主入口
# ---------------------------------------------------------------------------
MODE="check"
LOOKUP_KEY=""
LOOKUP_CFG=""
BUILD_DIR=""
while [ "$#" -gt 0 ]; do
    case "$1" in
        --check) MODE="check" ;;
        --lookup) MODE="lookup"; LOOKUP_KEY="${2:-}"; LOOKUP_CFG="${3:-}"; shift 2 ;;
        --build-dir) BUILD_DIR="${2:-}"; shift ;;
        --self-test) MODE="self-test" ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown arg: $1" >&2; usage; exit 2 ;;
    esac
    shift
done

case "$MODE" in
    lookup)
        if [ -z "$LOOKUP_KEY" ] || [ -z "$LOOKUP_CFG" ]; then
            echo "usage: --lookup <key> <build_config>" >&2; exit 2
        fi
        b="$(do_lookup "$LOOKUP_KEY" "$LOOKUP_CFG")"
        [ -n "$b" ] || exit 1
        printf '%s\n' "$b"
        ;;
    self-test)
        self_test
        ;;
    check)
        check_registry "$BUILD_DIR"
        if [ "$violations" -gt 0 ]; then
            printf "${RED}❌ verify_runtime_budget_registry: %s 处违规${NC}\n" "$violations" >&2
            exit 1
        fi
        printf "${GREEN}✅ verify_runtime_budget_registry: PASS${NC}\n"
        ;;
esac
