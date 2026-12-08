#!/usr/bin/env bash
# scripts/verify_rst_n_wiring.sh
#
# Guard against the **silent** "permanently reset" breakage:
# an unwired `ch_in<ch_bool> rst_n` reads back as 0, which means
# "permanently in reset". The component compiles, the test binary builds,
# the simulator runs without any error - but every register stays at its
# init value (writes never land, reads return 0).
#
# That is a ZERO-COMPILE-ERROR silent breakage, so it must be caught
# statically. Three complementary rules:
#
#   R1 (per test case): a test case that SIMULATES a component with a
#       mandatory `rst_n` port MUST drive it
#       (`sim.set_input_value(io().rst_n, 1)`), either directly or through
#       a file-scope helper that does (e.g. `gpio_init(sim, io)`).
#       Granularity matters: file level is not enough, because a file that
#       drives rst_n for one DUT would mask another DUT in the same file.
#
#   R2 (per file): a file that wraps a component with a mandatory `rst_n`
#       port in a `ch_module` MUST forward the port
#       (`slave.io().rst_n <<= io().rst_n;`) so an outer testbench can
#       drive it.
#
#   R3 (per file): a file that simulates a mandatory-rst_n component MUST
#       contain at least one rst_n drive somewhere (a coarse safety net
#       for constructs R1 cannot see, e.g. a DUT instantiated in a
#       fixture header).
#
# Opt-out: a file that deliberately exercises the UNWIRED (permanently
# reset) behaviour - i.e. the runtime guard itself - MUST carry the
# marker line
#
#     // rst_n_guard: intentionally-unwired
#
# Such a file is exempted from R1/R3 (it is the thing that proves the
# unwired behaviour is a real, observable state) but it is NOT silent:
# the script prints a NOTE naming every exempted file, so a reviewer sees
# the exemption in the CI log.
#
# The exemption is NARROW: besides the marker, the file name must contain
# "rst_n_guard" (only the runtime guard may claim it). A marker dropped
# into an arbitrary test file does NOT exempt that file.
#
# Exit codes: 0 = all sites wired, 1 = at least one missing.
#
# Usage: scripts/verify_rst_n_wiring.sh
#
# Maintenance: COMPONENTS_W_RST_N is read from the registry
# `.rddf/checks/input-port-required-registry.md` (D2-A, 2026-11-03).
#
# WHY it is read and not hardcoded: the list used to live here AND in the
# registry => two sources that inevitably drift. The registry is the single
# source of truth; `scripts/verify_input_port_required_registry.sh` R5
# fails the build if this file goes back to a hardcoded list.
#
# Only bash + awk are used (portable across the ubuntu-22.04 CI matrix;
# no python dependency - the registry is plain markdown).
#
# KNOWN BOUNDARY (decision-request-input-port-guards-2026-11.md §6 item 3
# requires this to be RECORDED, not fixed, when the component list became
# parameterised): the helper detection is PURE TEXT heuristics and does
# NOT inspect arguments. A file-scope helper counts as "drives rst_n" for
# every test case that CALLS it, regardless of WHICH simulator/port it
# drives. Consequence: a single helper that drives two DUTs masks a test
# case that forgets the second one. Upgrading to symbol-level analysis is
# a separate item; this boundary is accepted deliberately (the alternative
# is per-file false positives, which get suppressed wholesale and lose
# more coverage than they gain).

set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

REGISTRY_PATH=".rddf/checks/input-port-required-registry.md"
if [ ! -f "$REGISTRY_PATH" ]; then
  echo "::error $REGISTRY_PATH is missing - cannot determine the mandatory rst_n set"
  echo "        (FAIL-CLOSED: a missing registry must not silently skip the guard)"
  exit 1
fi

# Components exposing a MANDATORY rst_n port (low active, effective on the
# clock edge). An unwired instance is permanently in reset.
#
# Extraction: every 4-column registry row whose PORT cell is exactly `rst_n`
# (covers both the main table and the known-gap table). The risk-level
# summary table is excluded because its cells are not backticked.
COMPONENTS_W_RST_N="$(
  grep -E '^\|[[:space:]]*`[A-Za-z_][A-Za-z0-9_]*`[[:space:]]*\|[[:space:]]*`rst_n`[[:space:]]*\|' \
    "$REGISTRY_PATH" \
  | sed -E 's/^\|[[:space:]]*`([^`]+)`.*/\1/' \
  | sort -u | tr '\n' ' ' | sed -E 's/[[:space:]]+$//'
)"
if [ -z "$COMPONENTS_W_RST_N" ]; then
  echo "::error no 'rst_n' rows parsed from $REGISTRY_PATH (FAIL-CLOSED)"
  echo "        The registry must list every component that exposes a mandatory rst_n."
  exit 1
fi

# ⚠️ **新的「测试台级驱动」形态**：`.verif` **验证源**（`rtl-verification-single-source`
#   · ADR-074）—— 验证源本身就是新的测试台 ⇒ ⇒ 它对 `rst_n` 的 `SET` **就是**
#   「测试台级驱动」⇒ ⇒ 引用该验证源的文件**算**驱动了该端口。
#   ⚠️ 解析方式：文件里出现的 `.verif` **basename** ⇒ ⇒ 在仓内按 basename 找
#   （验证源路径在测试里常是**运行期拼出来**的 ⇒ ⇒ 只能按 basename 定位）。
verif_drives() { # $1 = 源文件；$2 = 端口名
    local f="$1" port="$2" v base cand
    for v in $(grep -oE '[A-Za-z0-9_.-]+\.verif' "$f" 2>/dev/null | sort -u); do
        base="$v"
        while read -r cand; do
            [ -n "$cand" ] || continue
            if grep -qE "^[[:space:]]*SET[[:space:]]+${port}[[:space:]]" "$cand"; then
                return 0
            fi
        done < <(find "$REPO_ROOT" -name "$base" -type f 2>/dev/null)
    done
    return 1
}

# True if the component set is mentioned anywhere in the file.
comp_mentioned() {
  awk -v comps="$COMPONENTS_W_RST_N" '
    BEGIN { n = split(comps, a, " "); for (i = 1; i <= n; i++) pat = pat (i > 1 ? "|" : "") a[i] }
    $0 ~ pat { found = 1 }
    END { exit(found ? 0 : 1) }
  ' "$1"
}

# Component definitions and non-product trees are excluded from the scan.
scan_files() {
  # NOTE: a test file that only uses DUAL_BACKEND_TEST_PAIR never spells
  # out ch_device (the construction lives inside the macro), so the macro
  # name must be part of the scan filter as well.
  grep -rlnE "ch_device|ch_module|DUAL_BACKEND_TEST" \
    --include='*.cpp' --include='*.h' examples tests src include 2>/dev/null \
  | grep -v "^include/axi4/" \
  | sort -u
}

violations=0

for f in $(scan_files); do
  # ---- R1 + R3 -----------------------------------------------------------
  base=$(basename "$f")
  # ⚠️ 本文件是否通过 `.verif` 验证源驱动 `rst_n`（见 `verif_drives()` 的口径）
  vdrive=0
  if verif_drives "$f" rst_n; then
    vdrive=1
  fi
  out=$(awk -v comps="$COMPONENTS_W_RST_N" -v base="$base" -v vdrive="$vdrive" '
    function has_comp(s,   i, c, n, arr) {
        n = split(comps, arr, " ")
        for (i = 1; i <= n; i++) {
            c = arr[i]
            if (s ~ ("[^A-Za-z0-9_]" c "[^A-Za-z0-9_]")) return 1
        }
        return 0
    }
    # An alias stands for a mandatory-rst_n component, e.g.
    #   using Full32 = axi4::Axi4Slave<32, 32, 4, 16, 16>;
    #   ch::ch_device<Full32> dev;
    function has_comp_or_alias(s,   a) {
        if (has_comp(s)) return 1
        for (a in alias_of) {
            if (s ~ ("[^A-Za-z0-9_]" a "[^A-Za-z0-9_]")) return 1
        }
        return 0
    }
    # A file-scope helper that drives rst_n counts as driving for every
    # test case that calls it (e.g. `gpio_init(sim, io);`).
    function calls_driver(s,   d) {
        for (d in driver) {
            if (s ~ ("[^A-Za-z0-9_]" d "[ \t]*\\(")) return 1
        }
        return 0
    }
    function flush_block(   has_dev, has_sim, has_drive) {
        if (block == "") return
        # a DUAL_BACKEND_TEST_PAIR block always builds a ch_device
        # (the construction lives inside the macro, not in the source)
        has_dev   = (block ~ /ch_device|ch_module/) || (block_is_macro == 1)
        # a test case simulates when it constructs a Simulator, or when it
        # uses the DUAL_BACKEND_TEST_PAIR macro (which builds one)
        has_sim   = (block ~ /Simulator[ \t]+[A-Za-z_][A-Za-z0-9_]*[ \t]*\(/) || (block_is_macro == 1)
        has_drive = (block ~ /set_input_value\([^;]*rst_n/) || calls_driver(block) || (vdrive == 1)
        if (!optout && has_comp_or_alias(block) && has_dev && has_sim && !has_drive) {
            printf("VIOLATION\t%s\t%s\n", FILENAME, tcname)
        }
    }
    { lines[NR] = $0 }
    END {
        # the whole file, and the explicit opt-out marker
        whole = ""
        for (i = 1; i <= NR; i++) whole = whole lines[i] "\n"
        optout = (whole ~ /rst_n_guard: intentionally-unwired/) && (base ~ /rst_n_guard/)
        # pass 1: collect aliases of mandatory-rst_n components
        for (i = 1; i <= NR; i++) {
            if (lines[i] ~ /using[ \t]+[A-Za-z_][A-Za-z0-9_]*[ \t]*=/) {
                l = lines[i]
                sub(/^[ \t]*using[ \t]+/, "", l)
                a = l
                sub(/[ \t=].*$/, "", a)
                if (has_comp(lines[i])) alias_of[a] = 1
            }
        }
        # pass 2: file-scope functions whose body drives rst_n
        i = 1
        while (i <= NR) {
            l = lines[i]
            if (l ~ /^(TEST_CASE|DUAL_BACKEND_TEST)/) { i++; continue }
            if (l ~ /^[A-Za-z_][A-Za-z0-9_:<>,&*[:space:]]*[A-Za-z_][A-Za-z0-9_]*[[:space:]]*\(/) {
                tmp = l
                sub(/[[:space:]]*\([^\(]*$/, "", tmp)
                m = split(tmp, w, /[^A-Za-z0-9_]+/)
                fname = w[m]
                body = ""
                j = i
                while (j <= NR) {
                    body = body lines[j] "\n"
                    if (j > i && lines[j] ~ /^\}/) break
                    j++
                }
                if (body ~ /set_input_value\([^;]*rst_n/) driver[fname] = 1
                i = j + 1
                continue
            }
            i++
        }
        # pass 3: walk the test-case blocks
        for (i = 1; i <= NR; i++) {
            if (lines[i] ~ /^(TEST_CASE|DUAL_BACKEND_TEST_PAIR|DUAL_BACKEND_TEST)[ \t]*\(/) {
                flush_block()
                block_is_macro = (lines[i] ~ /^DUAL_BACKEND_TEST/) ? 1 : 0
                tcname = lines[i]
                sub(/^[ \t]*/, "", tcname)
                if (length(tcname) > 90) tcname = substr(tcname, 1, 90) "..."
                block = lines[i] "\n"
                continue
            }
            if (block != "") block = block lines[i] "\n"
        }
        flush_block()
        # R3: the file as a whole must contain a drive somewhere
        w_comp   = has_comp_or_alias(whole)
        w_dev    = (whole ~ /ch_device|ch_module|DUAL_BACKEND_TEST/)
        w_sim    = (whole ~ /Simulator[ \t]+[A-Za-z_][A-Za-z0-9_]*[ \t]*\(/)
        w_drive  = (whole ~ /set_input_value\([^;]*rst_n/) || (vdrive == 1)
        if (!optout && w_comp && w_dev && w_sim && !w_drive) {
            printf("VIOLATION_FILE\t%s\t-\n", FILENAME)
        }
        if (optout) {
            printf("EXEMPT\t%s\t-\n", FILENAME)
        }
    }
  ' "$f")
  if [ -n "$out" ]; then
    while IFS=$'\t' read -r kind file tc; do
      if [ "$kind" = "EXEMPT" ]; then
        echo "::notice file=$file exempted from the rst_n wiring check"
        echo "        (marker: rst_n_guard: intentionally-unwired - this file exercises the"
        echo "         UNWIRED = permanently-reset behaviour on purpose)"
        continue
      fi
      if [ "$kind" = "VIOLATION_FILE" ]; then
        echo "::error file=$file"
        echo "        This file simulates a component with a mandatory 'rst_n' port but never"
        echo "        drives it anywhere. An unwired ch_in<ch_bool> rst_n reads back as 0 ="
        echo "        PERMANENTLY IN RESET: the design compiles and simulates without any error,"
        echo "        but every register stays at its init value (writes never land, reads"
        echo "        return 0) - the whole file is silently vacuous."
        echo "        Fix: sim.set_input_value(io().rst_n, 1);"
      else
        echo "::error file=$file test_case=$tc"
        echo "        This test case SIMULATES a component with a mandatory 'rst_n' port but never"
        echo "        drives it. An unwired ch_in<ch_bool> rst_n reads back as 0 = PERMANENTLY IN"
        echo "        RESET: the design compiles and simulates without any error, but every register"
        echo "        stays at its init value (writes never land, reads return 0) - the test case"
        echo "        is silently vacuous."
        echo "        Fix: sim.set_input_value(io().rst_n, 1);"
        echo "        NOTE: a mere mention of 'rst_n' in a comment does NOT satisfy this check."
      fi
      violations=$((violations + 1))
    done <<< "$out"
  fi

  # ---- R2: per file, wrapper forwarding ---------------------------------
  if grep -qE "ch_module" "$f" && comp_mentioned "$f" && \
     ! grep -qE "rst_n[ \t]*<<" "$f"; then
    echo "::error file=$f"
    echo "        This file wraps a component with a mandatory 'rst_n' port but never forwards"
    echo "        it. A wrapper MUST pass the port through (slave.io().rst_n <<= io().rst_n;)"
    echo "        so that an outer testbench can drive it - otherwise the inner component is"
    echo "        permanently in reset (unwired ch_in<ch_bool> reads back as 0)."
    violations=$((violations + 1))
  fi
done

if [ "$violations" -gt 0 ]; then
  echo ""
  echo "::error $violations site(s) leave a mandatory 'rst_n' unwired"
  exit 1
fi

# ─────────────────────────────────────────────────────────────────────────────
# --self-test：原地投毒（R1 的 per-test-case 驱动维度 MUST 有判别力）⇒ 必红 ⇒ 还原复绿
#   ⚠️ 需要 trap：自检失败 / 中断都会把真实测试文件留在投毒态。
#   ⚠️ 只在 --self-test 时进入；正常 CI 走上面的 exit 0 早退。
# ─────────────────────────────────────────────────────────────────────────────
if [ "${1:-}" = "--self-test" ]; then
  echo "── 自检：R1（per-test-case 驱动）投毒 ⇒ 必红 ⇒ 还原炼金"
  PROBE="tests/test_axi_gpio.cpp"
  if [ ! -f "$PROBE" ]; then
    echo "::error self-test probe $PROBE missing (fail-closed)"; exit 1
  fi
  WORK="$(mktemp -d "${TMPDIR:-/tmp/opencode}/rst_n_selftest.XXXXXX")" || {
    echo "::error cannot create temp dir"; exit 1; }
  cp "$PROBE" "$WORK/probe.bak"
  poisoned=0
  restore() {
    if [ "$poisoned" = "1" ]; then cp "$WORK/probe.bak" "$PROBE" 2>/dev/null; poisoned=0; fi
    rm -rf "$WORK"; return 0
  }
  trap 'restore' EXIT INT TERM
  run_guard() { bash "$REPO_ROOT/scripts/verify_rst_n_wiring.sh" >/dev/null 2>&1; echo $?; }
  poisoned=1
  # 把该文件**全部** set_input_value(...rst_n...) 行**删除**（不是注释 ——
  # ⚠️ awk 的 has_drive 正则 `set_input_value\([^;]*rst_n` **不锚行首** ⇒
  #    注释掉的行仍会命中 ⇒ 假绿；MUST 物理删除才能证明判别力）
  python3 - "$PROBE" <<'PY'
import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
out, n = [], 0
for ln in s.splitlines(keepends=True):
    if 'set_input_value' in ln and 'rst_n' in ln:
        n += 1
        continue
    out.append(ln)
open(p, 'w', encoding='utf-8').write(''.join(out))
sys.stderr.write(f"removed {n} rst_n drive lines\n")
PY
  rc=$(run_guard)
  if [ "$rc" -eq 0 ]; then
    restore
    echo "::error self-test: 注释掉全部 rst_n 驱动后护栏仍绿 ⇒ R1 无判别力"
    exit 1
  fi
  restore
  rc=$(run_guard)
  if [ "$rc" -ne 0 ]; then
    echo "::error self-test: 还原后护栏仍红 ⇒ 还原不彻底"; exit 1
  fi
  trap - EXIT INT TERM
  echo "✅ self-test: R1 判别力成立（投毒⇒红 / 还原⇒绿）"
fi

echo "rst_n wiring OK (every simulated DUT drives rst_n; every wrapper forwards it) ✓"
exit 0
