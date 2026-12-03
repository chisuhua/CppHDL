#!/usr/bin/env bash
# scripts/update_test_count_anchors.sh
#
# **计数锚点的单一更新入口**（`examples-rtl-sim-coverage` **E8**）。
#
# ⚠️ **本脚本只做「同步」，不做「推导」**：
#   锚点（root `AGENTS.md` 的 `CTEST_TOTAL:` 等 5 行）本身是**静默缩面**的防线
#   —— 它们必须**留在文件里、可被人 review**。本脚本把「手工改 5 个数」
#   变成「跑一条命令」，但**不**把锚点改成自动推导（那会让缩面再次不可见）。
#
# ⚠️ **计数一律**复用既有脚本的口径（**不重算**）：
#   · CTEST_TOTAL / VERILATOR_E2E_TOTAL ⇒ `ctest -N` / `ctest -N -L verilator_e2e`
#   · DUAL_BACKEND_PARITY_TOTAL / PAIRS ⇒ `scripts/lib/dual_backend_parity.py`
#   · EXAMPLES_TEST_SOURCES ⇒ `scripts/verify_example_test_wiring.sh`（= `example_test_wiring.py`）
#   （重算 = 第二套实现 ⇒ 必然与护栏漂移）
#
# ⚠️ **锚点形态 = 分组**（ADR-078 · S4c-0）：`- <KEY>: <group>=<N>[, <group>=<M>]*`
#   例 `- CTEST_TOTAL: lib=289, riscv-mini=2, riscv-full=6`
#   ⇒ ⇒ **可比较的量 = 各组之和** ⇒ ⇒ 与 `verify_test_counts.sh`（锚点「和」== 实测总数）
#   与 `verify_example_test_wiring.sh`（C2 同口径）**完全一致** ⇒ ⇒ 不另立第二套实现
#   ⇒ ⇒ 旧形态（标量 `- <KEY>: <N>`）**仍兼容**（= 分组的退化情形）
#
# ⚠️ **fail-closed**（2026-12-03 · change `guard-ci-red-debt-2026-12` 的 **g1 批**）：
#   旧实现只认**标量**锚点 ⇒ ⇒ 分组形态下五个锚点全报「AGENTS.md 里没有该锚点 ⇒ 跳过」
#   且**以绿退出** ⇒ ⇒ **假绿** ⇒ ⇒ 而它被多份验收报告当**证据**引用 ⇒ ⇒ 本版：
#   ① **支持分组形态**（真比较 ⇒ 漂移能被发现）；
#   ② **解析不到锚点 / 取不到实际值 ⇒ ⇒ 判红**（MUST NOT「跳过」而绿）；
#   ③ `--self-test`：**投毒一个分组锚点 ⇒ ⇒ 必红 ⇒ ⇒ 还原复绿**（自证形态可重复）。
#
# 用法：
#   scripts/update_test_count_anchors.sh            # 就地更新 + 打印 diff
#   scripts/update_test_count_anchors.sh --check    # 只检查（CI 用）⇒ 不一致则 exit 1
#   scripts/update_test_count_anchors.sh --dry-run  # 只打印将改成什么
#   scripts/update_test_count_anchors.sh --self-test # 投毒自证（分组锚点 ⇒ 必红 ⇒ 还原复绿）
#   scripts/update_test_count_anchors.sh --agents <path>  # 指定锚点文件（自证用）
#
# 依赖：`build/`（ctest 计数）⇒ 不存在时**判红**（fail-closed）。

set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

BUILD_DIR="${BUILD_DIR:-build}"
AGENTS="$REPO_ROOT/AGENTS.md"

MODE="apply"
SELF_TEST=0
while [ $# -gt 0 ]; do
    case "$1" in
    --check)     MODE="check" ;;
    --dry-run)   MODE="dry-run" ;;
    --self-test) SELF_TEST=1 ;;
    --agents)    shift; AGENTS="$1" ;;
    -h|--help)   sed -n '2,45p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *)
        echo "用法：$0 [--check|--dry-run|--self-test] [--agents <path>]" >&2
        exit 2 ;;
    esac
    shift
done

if [ ! -f "$AGENTS" ]; then
    echo "::error::$AGENTS 不存在" >&2
    exit 2
fi

# ── 自证：投毒一个**分组**锚点 ⇒ ⇒ 必红 ⇒ ⇒ 还原复绿 ───────────────────────
# ⚠️ **为什么投毒的是分组形态**：旧实现只认标量 ⇒ ⇒ 分组形态下五个锚点全「跳过」
#    且**以绿退出** ⇒ ⇒ 本条的判别力正是「分组形态下也能红」
if [ "$SELF_TEST" -eq 1 ]; then
    rc=0
    tmp="$(mktemp -d "${TMPDIR:-/tmp}/anchor-selftest.XXXXXX")" || {
        echo "::error::mktemp 失败"; exit 2; }
    trap 'rm -rf "$tmp"' EXIT

    # ⚠️ **实际值缓存**：基线跑一次（慢工具只跑一次）⇒ ⇒ 三份投毒复用它
    #    ⇒ ⇒ 自证在慢机上也可跑（否则 4 次慢工具 ⇒ ⇒ 不可用）
    export ANCHOR_ACTUALS_CACHE="$tmp/actuals.txt"
    : > "$ANCHOR_ACTUALS_CACHE"

    # 基线：真实锚点文件 MUST 绿
    if ! bash "$0" --check --agents "$AGENTS" >"$tmp/base.log" 2>&1; then
        echo "❌ self-test 基线红（真实锚点文件本身已漂移）—— 见 $tmp/base.log"
        rc=1
    else
        echo "✅ self-test 基线绿 ✓"
    fi

    # 投毒 1：**分组**锚点的某一组 +1 ⇒ ⇒ 组和漂移 ⇒ ⇒ MUST 判红
    cp "$AGENTS" "$tmp/poison-grouped.md"
    python3 - "$tmp/poison-grouped.md" <<'PY'
import re, sys, pathlib
p = pathlib.Path(sys.argv[1])
text = p.read_text(encoding="utf-8")
m = re.search(r"^([\t ]*[-*][\t ]*CTEST_TOTAL:[\t ]*lib=)(\d+)(.*)$", text, re.M)
if not m:
    sys.exit("poison: CTEST_TOTAL 的 lib 组未找到")
text = text[:m.start()] + m.group(1) + str(int(m.group(2)) + 1) + m.group(3) + text[m.end():]
p.write_text(text, encoding="utf-8")
PY
    if bash "$0" --check --agents "$tmp/poison-grouped.md" >"$tmp/poison.log" 2>&1; then
        echo "❌ self-test 投毒 1（分组锚点 +1）未转红"
        rc=1
    elif ! grep -q "CTEST_TOTAL" "$tmp/poison.log"; then
        echo "❌ self-test 投毒 1 转红的原因**不是**锚点漂移（见 $tmp/poison.log）"
        rc=1
    else
        echo "✅ self-test 投毒 1（分组锚点 +1）⇒ 必红 ✓"
    fi

    # 投毒 2：锚点行**整行删掉** ⇒ ⇒ MUST 判红（fail-closed ⇒ NOT「跳过而绿」）
    grep -vE '^[[:space:]]*[-*][[:space:]]*DUAL_BACKEND_PARITY_PAIRS:' "$AGENTS" > "$tmp/poison-missing.md"
    if bash "$0" --check --agents "$tmp/poison-missing.md" >"$tmp/poison2.log" 2>&1; then
        echo "❌ self-test 投毒 2（锚点行缺失）未转红"
        rc=1
    else
        echo "✅ self-test 投毒 2（锚点行缺失 ⇒ fail-closed）⇒ 必红 ✓"
    fi

    # 投毒 3：分组串**非法**（`lib=abc`）⇒ ⇒ MUST 判红（解析不出 ⇒ fail-closed）
    sed -E 's/^([-*][[:space:]]*CTEST_TOTAL:[[:space:]]*lib=)[0-9]+/\1abc/' "$AGENTS" > "$tmp/poison-bad.md"
    if bash "$0" --check --agents "$tmp/poison-bad.md" >"$tmp/poison3.log" 2>&1; then
        echo "❌ self-test 投毒 3（分组串非法）未转红"
        rc=1
    else
        echo "✅ self-test 投毒 3（分组串非法 ⇒ fail-closed）⇒ 必红 ✓"
    fi

    if [ "$rc" -eq 0 ]; then
        echo "✅ self-test: 分组锚点真比较 + 解析不到即 fail-closed（三份投毒全部转红 · 基线绿）"
    fi
    exit "$rc"
fi

# ── 锚点解析（分组形态 + 标量兼容）────────────────────────────────────────
# ⚠️ **口径**：可比较的量 = **各组之和**（与 `verify_test_counts.sh` /
#    `verify_example_test_wiring.sh` C2 同源 ⇒ ⇒ 不另立第二套实现）
anchor_raw() {   # $1=KEY → 打印锚点行的值部分（分组串或标量）；无锚点则空
    sed -nE "s/^[[:space:]]*[-*][[:space:]]*$1:[[:space:]]*(.+)$/\1/p" "$AGENTS" | head -1
}
anchor_sum() {   # $1=KEY → 各组之和（标量形态 = 该标量）；解析不出则空
    local raw
    raw="$(anchor_raw "$1")"
    [ -z "$raw" ] && return 0
    if printf '%s' "$raw" | grep -qE '^[0-9]+$'; then
        printf '%s' "$raw"
        return 0
    fi
    printf '%s\n' "$raw" | tr ',' '\n' \
        | sed -nE 's/^[[:space:]]*[a-z-]+=([0-9]+)[[:space:]]*$/\1/p' \
        | awk '{ s += $1 } END { if (NR > 0) printf "%d\n", s }'
}

# ── 逐组派生（**只**用于 CTEST_TOTAL / VERILATOR_E2E_TOTAL 的写回）────────
# ⚠️ **口径来源** = `scripts/lib/product_lines.py --counts`（产品线 → ctest target 清单）
#    ⇒ ⇒ 与 `verify_test_counts.sh` 的逐组判据**同源**
#    ⇒ ⇒ ⚠️ 两处若漂移 ⇒ ⇒ **护栏会红**（不是静默分叉）⇒ ⇒ 可接受
pl_line_targets() {  # $1=line → 该线的 ctest target 清单（每行一个）
    python3 scripts/lib/product_lines.py --counts 2>/dev/null \
        | awk -F"$(printf '\t')" -v L="$1" '$1 == L { print $2 }' | sort
}
pl_line_count() {   # $1=line  $2=实测清单文件 → 该线的实际数
    local t
    t="$(mktemp)"
    pl_line_targets "$1" > "$t"
    comm -12 "$t" "$2" | wc -l | tr -d ' '
    rm -f "$t"
}
ctest_target_list() {  # $1=标签（空 = 全部）→ 实测 target 清单
    if [ -n "$1" ]; then
        ctest --test-dir "$BUILD_DIR" -N -L "$1" 2>/dev/null \
            | sed -nE 's/^ *Test +#([0-9]+): +(.+)$/\2/p' | sort
    else
        ctest --test-dir "$BUILD_DIR" -N 2>/dev/null \
            | sed -nE 's/^ *Test +#([0-9]+): +(.+)$/\2/p' | sort
    fi
}

# ── 取实际值（复用既有口径）────────────────────────────────────────────────
# ⚠️ **自证钩子**：`ANCHOR_ACTUALS_CACHE` 指向一个 `KEY=VALUE` 缓存文件 ⇒ ⇒ 命中则
#    **直接取缓存值**（**跳过**慢工具：`verify_example_test_wiring.sh` 在慢机上要数分钟
#    ⇒ ⇒ 自证要跑 4 次 ⇒ ⇒ 不跳过则自证本身不可用）⇒ ⇒ **只由 `--self-test` 使用**
#    ⇒ ⇒ 生产路径（无该环境变量）**逐字不变** ⇒ ⇒ 缓存缺键 ⇒ ⇒ 落回计算（不猜）
actual_ctest=""
actual_ve2e=""
actual_parity_files=""
actual_parity_pairs=""
actual_example_sources=""

if [ -n "${ANCHOR_ACTUALS_CACHE:-}" ] && [ -f "$ANCHOR_ACTUALS_CACHE" ]; then
    actual_ctest="$(sed -nE 's/^CTEST_TOTAL=(.*)$/\1/p' "$ANCHOR_ACTUALS_CACHE" | head -1)"
    actual_ve2e="$(sed -nE 's/^VERILATOR_E2E_TOTAL=(.*)$/\1/p' "$ANCHOR_ACTUALS_CACHE" | head -1)"
    actual_parity_files="$(sed -nE 's/^DUAL_BACKEND_PARITY_TOTAL=(.*)$/\1/p' "$ANCHOR_ACTUALS_CACHE" | head -1)"
    actual_parity_pairs="$(sed -nE 's/^DUAL_BACKEND_PARITY_PAIRS=(.*)$/\1/p' "$ANCHOR_ACTUALS_CACHE" | head -1)"
    actual_example_sources="$(sed -nE 's/^EXAMPLES_TEST_SOURCES=(.*)$/\1/p' "$ANCHOR_ACTUALS_CACHE" | head -1)"
fi

if [ -z "$actual_ctest" ] || [ -z "$actual_ve2e" ]; then
    if [ -f "$BUILD_DIR/CTestTestfile.cmake" ]; then
        actual_ctest="$(ctest --test-dir "$BUILD_DIR" -N 2>/dev/null | tail -1 | grep -oE '[0-9]+' || echo "")"
        actual_ve2e="$(ctest --test-dir "$BUILD_DIR" -N -L verilator_e2e 2>/dev/null | tail -1 | grep -oE '[0-9]+' || echo "")"
    else
        # ⚠️ **fail-closed**（旧实现静默 exit 0 ⇒ 「静默跳过」形态，与仓内
        #   `verify_arch_ledger_residuals.sh` 的「结算 fail-closed」纪律相反）
        if [ "$MODE" = "check" ]; then
            echo "::error::$BUILD_DIR 不存在 ⇒ \`--check\` 无法判定 CTest 锚点 ⇒ fail-closed" >&2
            exit 2
        fi
        echo "::warning::$BUILD_DIR 不存在 ⇒ 跳过 CTest 计数（apply/dry-run 模式允许）" >&2
    fi
fi

if [ -z "$actual_parity_files" ] || [ -z "$actual_parity_pairs" ]; then
    if [ -f "$REPO_ROOT/scripts/lib/dual_backend_parity.py" ]; then
        # 口径由那份库定义（护栏 `verify_dual_backend_parity.sh` 也用它）
        # ⇒ ⇒ 它打印 `PARITY_COUNT=<n>` / `PARITY_PAIRS=<n>`（**不**另立 CLI 选项）
        _parity_out="$(python3 "$REPO_ROOT/scripts/lib/dual_backend_parity.py" 2>/dev/null || true)"
        actual_parity_files="$(printf '%s\n' "$_parity_out" | grep -oE '^PARITY_COUNT=[0-9]+' | cut -d= -f2 || true)"
        actual_parity_pairs="$(printf '%s\n' "$_parity_out" | grep -oE '^PARITY_PAIRS=[0-9]+' | cut -d= -f2 || true)"
    fi
fi

if [ -z "$actual_example_sources" ] && [ -x "$REPO_ROOT/scripts/verify_example_test_wiring.sh" ]; then
    # 口径由那个护栏定义 ⇒ ⇒ 解析它的「examples 测试源文件总数：<n> 个」
    _wiring_out="$(bash "$REPO_ROOT/scripts/verify_example_test_wiring.sh" 2>/dev/null || true)"
    actual_example_sources="$(printf '%s\n' "$_wiring_out" | grep -oE '测试源文件总数：[0-9]+' | head -1 | grep -oE '[0-9]+' || true)"
fi

# 写回缓存（仅自证路径会用到）
if [ -n "${ANCHOR_ACTUALS_CACHE:-}" ]; then
    {
        printf 'CTEST_TOTAL=%s\n' "$actual_ctest"
        printf 'VERILATOR_E2E_TOTAL=%s\n' "$actual_ve2e"
        printf 'DUAL_BACKEND_PARITY_TOTAL=%s\n' "$actual_parity_files"
        printf 'DUAL_BACKEND_PARITY_PAIRS=%s\n' "$actual_parity_pairs"
        printf 'EXAMPLES_TEST_SOURCES=%s\n' "$actual_example_sources"
    } > "$ANCHOR_ACTUALS_CACHE"
fi

# ── 逐锚点比较 ─────────────────────────────────────────────────────────────
drift=0
unparsable=0
report=()

# ⚠️ **分组锚点的「写回」**：分组形态下 MUST 保持分组结构 ⇒ ⇒ 逐组重写
#    （**不是**把总数塞进第一组 ⇒ 那会破坏 `verify_test_counts.sh` 的逐组判据）
rewrite_anchor() {  # $1=KEY  $2=actual_total
    local key="$1" actual="$2"
    local groups_csv=""
    case "$key" in
    CTEST_TOTAL)
        groups_csv="$(per_group_values "$key" "$actual" "")" ;;
    VERILATOR_E2E_TOTAL)
        groups_csv="$(per_group_values "$key" "$actual" "verilator_e2e")" ;;
    *)
        # ⚠️ 这三个锚点的**逐组归属不可从工具推导** ⇒ ⇒ 差额落到**第一桶**
        #    （= 仓内既有约定：`DUAL_BACKEND_PARITY_*` 的第一桶是历史遗留桶，
        #      lib 级测试也计在那一桶 ⇒ ⇒ 见根 `AGENTS.md` 的 dated 注记）
        groups_csv="$(delta_to_first_group "$key" "$actual")" ;;
    esac
    python3 - "$AGENTS" "$key" "$groups_csv" <<'PY'
import re, sys, pathlib
path, key, body = sys.argv[1], sys.argv[2], sys.argv[3]
p = pathlib.Path(path)
lines = p.read_text(encoding="utf-8").splitlines(keepends=True)
pat = re.compile(r"^([\t ]*[-*][\t ]*" + re.escape(key) + r":[\t ]*)(.+?)(\s*)$")
for i, line in enumerate(lines):
    m = pat.match(line.rstrip("\n"))
    if not m:
        continue
    lines[i] = f"{m.group(1)}{body}{m.group(3)}\n"
    break
else:
    sys.exit(1)
p.write_text("".join(lines), encoding="utf-8")
PY
}

# 逐组派生：产品线组 = 该线的实际 target 数；`lib` = 余项（总数 − 各线之和）
per_group_values() {  # $1=KEY  $2=total  $3=ctest 标签（空 = 全部）
    local key="$1" total="$2" label="$3"
    local raw names vals list tmp line act sum_lines
    raw="$(anchor_raw "$key")"
    names="$(printf '%s\n' "$raw" | tr ',' '\n' | sed -nE 's/^[[:space:]]*([a-z-]+)=([0-9]+)[[:space:]]*$/\1/p')"
    list="$(mktemp)"
    ctest_target_list "$label" > "$list"
    vals=""
    sum_lines=0
    while IFS= read -r line; do
        [ -n "$line" ] || continue
        if [ "$line" = "lib" ]; then
            vals="${vals:+$vals,}lib=0"
            continue
        fi
        act="$(pl_line_count "$line" "$list")"
        sum_lines=$((sum_lines + act))
        vals="${vals:+$vals,}${line}=${act}"
    done <<< "$names"
    # `lib` = 余项（= 总数 − 各产品线之和）
    local lib_val=$((total - sum_lines))
    vals="$(printf '%s' "$vals" | sed -E "s/(^|,)lib=0/\1lib=${lib_val}/")"
    rm -f "$list"
    printf '%s' "$vals"
}

# 差额落到第一桶（逐组归属不可推导时的唯一诚实做法 ⇒ 组的**和**仍精确）
delta_to_first_group() {  # $1=KEY  $2=actual_total
    local key="$1" actual="$2"
    local raw names vals first delta sum
    raw="$(anchor_raw "$key")"
    names="$(printf '%s\n' "$raw" | tr ',' '\n' | sed -nE 's/^[[:space:]]*([a-z-]+)=([0-9]+)[[:space:]]*$/\1/p')"
    vals="$(printf '%s\n' "$raw" | tr ',' '\n' | sed -nE 's/^[[:space:]]*([a-z-]+)=([0-9]+)[[:space:]]*$/\2/')"
    first="$(printf '%s\n' "$names" | head -1)"
    sum="$(printf '%s\n' "$vals" | awk '{ s += $1 } END { printf "%d\n", s }')"
    delta=$((actual - sum))
    local out="" i=0
    while IFS= read -r v; do
        [ -n "$v" ] || continue
        i=$((i + 1))
        local n
        n="$(printf '%s\n' "$names" | sed -n "${i}p")"
        if [ "$i" -eq 1 ]; then
            v=$((v + delta))
            [ "$v" -lt 0 ] && v=0
        fi
        out="${out:+$out,}${n}=${v}"
    done <<< "$vals"
    printf '%s' "$out"
}

update_one() {
    local key="$1" actual="$2"
    local documented
    documented="$(anchor_sum "$key")"
    if [ -z "$(anchor_raw "$key")" ]; then
        # ⚠️ **fail-closed**：锚点**不存在** ⇒ ⇒ 无法判定缩面 ⇒ ⇒ 判红（MUST NOT 跳过）
        unparsable=1
        report+=("  $key: (AGENTS.md 里没有该锚点 ⇒ fail-closed)")
        return 0
    fi
    if [ -z "$documented" ]; then
        unparsable=1
        report+=("  $key: (锚点存在但**解析不出**（分组串非法）⇒ fail-closed)")
        return 0
    fi
    if [ -z "$actual" ]; then
        # ⚠️ **fail-closed**：取不到实际值 ⇒ ⇒ 无法判定 ⇒ ⇒ 判红（MUST NOT 跳过）
        unparsable=1
        report+=("  $key: (取不到实际值 ⇒ fail-closed)")
        return 0
    fi
    if [ "$documented" = "$actual" ]; then
        report+=("  $key: $documented ✓")
        return 0
    fi
    drift=1
    report+=("  $key: $documented → $actual")
    if [ "$MODE" = "apply" ]; then
        # ⚠️ 只改**那一行**的数字（锚点行格式固定 ⇒ 逐行精确替换，不用全局 sed）
        rewrite_anchor "$key" "$actual"
    fi
}

update_one CTEST_TOTAL "$actual_ctest"
update_one VERILATOR_E2E_TOTAL "$actual_ve2e"
update_one DUAL_BACKEND_PARITY_TOTAL "$actual_parity_files"
update_one DUAL_BACKEND_PARITY_PAIRS "$actual_parity_pairs"
update_one EXAMPLES_TEST_SOURCES "$actual_example_sources"

echo "── 计数锚点（脚本：$0 · 模式：$MODE）"
printf '%s\n' "${report[@]}"

if [ "$unparsable" -ne 0 ]; then
    echo "::error::存在**无法判定**的锚点（解析不到 / 取不到实际值）⇒ ⇒ fail-closed（MUST NOT 以绿退出）" >&2
    exit 2
fi

if [ "$drift" -eq 0 ]; then
    echo "✅ 全部锚点与实际一致"
    exit 0
fi

if [ "$MODE" = "apply" ]; then
    echo "✅ 已更新（请 review diff 后提交）"
    exit 0
fi

if [ "$MODE" = "check" ]; then
    echo "::error::锚点与实际不一致 ⇒ 跑 \`scripts/update_test_count_anchors.sh\` 同步" >&2
    exit 1
fi

echo "(dry-run：未改动任何文件)"
exit 0
