#!/usr/bin/env bash
# 地址映射「单一真相」登记表的护栏（ADR-083 D1-a / D5 · V1–V10）。
#
# 判据来源 = docs/adr/ADR-083-axi-address-map-single-truth-closure.md
#          + openspec/changes/axi-address-map-single-truth-closure-2026-11/design.md §1
#
# 本脚本只做三件事：
#   1. **前置声明 + 实测**（工具存在 ⇒ 缺一即 fail-closed）
#   2. 编译并运行**探针** ⇒ 拿到库层地址表的**实际取值**（编译器是唯一真相源）
#   3. 派发分析器（scripts/lib/address_map_single_truth.py）⇒ 汇总退出码
#
# ⚠️ **不提供任何手写排除参数**（排除只经登记表的 `kind=definition` / `kind=guard` 两行）
#    —— 与 ADR-083 D5 纪律 4 冲突。
# ⚠️ **不依赖**网络 / git 历史 / verilator。
# 用法：scripts/verify_address_map_single_truth.sh [--self-test]

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ANALYZER="$REPO_ROOT/scripts/lib/address_map_single_truth.py"
PROBE_SRC="$REPO_ROOT/scripts/fixtures/address_map_single_truth/table_values.cpp"
FIXTURES="$REPO_ROOT/scripts/fixtures/address_map_single_truth"
REGISTRY="$REPO_ROOT/.rddf/checks/address-map-sites.tsv"

CXX="${CXX:-g++}"
CXXFLAGS="-std=c++23 -O0"

SELF_TEST=0
for arg in "$@"; do
  case "$arg" in
    --self-test) SELF_TEST=1 ;;
    -h|--help)
      echo "用法：scripts/verify_address_map_single_truth.sh [--self-test]"
      exit 0 ;;
    *)
      echo "未知参数：$arg" >&2
      exit 2 ;;
  esac
done

# ── 前置声明（D5：编译器能力 MUST 实测 · 工具名版本化）────────────────────────────
preflight() {
  local missing=0
  if ! command -v python3 >/dev/null 2>&1; then
    echo "FAIL：找不到 python3 ⇒ ⇒ fail-closed（护栏不得静默跳过）" >&2
    missing=1
  fi
  if ! command -v "$CXX" >/dev/null 2>&1; then
    echo "FAIL：找不到 C++ 编译器 '$CXX' ⇒ ⇒ fail-closed" >&2
    missing=1
  fi
  if [ ! -f "$ANALYZER" ]; then
    echo "FAIL：分析器不存在：$ANALYZER" >&2
    missing=1
  fi
  if [ ! -f "$PROBE_SRC" ]; then
    echo "FAIL：探针不存在：$PROBE_SRC" >&2
    missing=1
  fi
  if [ "$SELF_TEST" -eq 0 ] && [ ! -f "$REGISTRY" ]; then
    echo "FAIL：登记表不存在：$REGISTRY ⇒ ⇒ fail-closed" >&2
    missing=1
  fi
  return $missing
}

if ! preflight; then
  echo "❌ verify_address_map_single_truth: FAIL（前置缺失 ⇒ fail-closed）"
  exit 1
fi

TMP_BASE="${RDDF_TMP_BASE:-/tmp/opencode}"
mkdir -p "$TMP_BASE" 2>/dev/null || TMP_BASE="${TMPDIR:-/tmp}"
WORK="$(mktemp -d "$TMP_BASE/address-map-guard.XXXXXX")"
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT

# ── 探针：编译 + 运行 ⇒ 库层表的实际取值 ─────────────────────────────────────────
build_probe() {
  local out="$1" inc="$2"
  "$CXX" $CXXFLAGS -I"$inc" "$PROBE_SRC" -o "$WORK/probe" 2>"$WORK/probe.err" || {
    echo "FAIL：探针编译失败：" >&2
    sed -n '1,40p' "$WORK/probe.err" >&2
    return 1
  }
  "$WORK/probe" > "$out" || {
    echo "FAIL：探针运行失败" >&2
    return 1
  }
  if [ ! -s "$out" ]; then
    echo "FAIL：探针输出为空 ⇒ ⇒ 表值来源缺失 ⇒ fail-closed" >&2
    return 1
  fi
  return 0
}

# ── 主判定 ─────────────────────────────────────────────────────────────────────
run_guard() {
  local repo="$1" values="$2" alias_src="$3"
  build_probe "$values" "$repo/include" || return 1
  python3 "$ANALYZER" --repo "$repo" --alias-source "$alias_src" --table-values "$values"
}

# ══════════════════════════════════════════════════════════════════════════════
# --self-test：表 A = **夹具投毒**（合成夹具树 ⇒ **不动真仓**）
#   M1  新增一个**未登记**的下游（引用 `kGpio.base`）      ⇒ MUST 红（R-a①）
#   M3  把某条登记项改成**放行一切**（锚 = `*`）           ⇒ MUST 红（schema）
#   M4  删掉一条登记项                                     ⇒ MUST 红（R-a①）
#   S1  schema 正反例：登记表表头**缺列**                 ⇒ MUST 红（schema）
#   S2  schema 正反例：`literal` 行**第 5 列缺失**         ⇒ MUST 红（schema）
#   ⇒ ⇒ 全部还原后 MUST 复绿（证明判据不是恒绿、也不是恒红）。
# ══════════════════════════════════════════════════════════════════════════════
selftest() {
  local syn="$FIXTURES/synthetic"
  if [ ! -d "$syn" ]; then
    echo "FAIL：合成夹具树不存在：$syn" >&2
    return 1
  fi
  local repo="$WORK/repo"
  local reg="$repo/.rddf/checks/address-map-sites.tsv"
  local alias_src="$repo/fixtures/address_decoder.h"
  local values="$WORK/values.txt"
  local fails=0

  reset_tree() {
    rm -rf "$repo"
    mkdir -p "$repo"
    cp -a "$syn/." "$repo/"
    mkdir -p "$repo/include/cpu/riscv" "$repo/include/ch-cpu/riscv"
    cp "$REPO_ROOT/include/cpu/riscv/rv32i_mem_map.h" \
       "$repo/include/cpu/riscv/rv32i_mem_map.h"
    cp "$REPO_ROOT/include/ch-cpu/riscv/rv32i_mem_map.h" \
       "$repo/include/ch-cpu/riscv/rv32i_mem_map.h"
  }

  expect() {
    # expect <期望: pass|fail> <用例名>
    local want="$1" name="$2" out rc
    out="$(run_guard "$repo" "$values" "$alias_src" 2>&1)"
    rc=$?
    if [ "$want" = "pass" ]; then
      if [ "$rc" -ne 0 ]; then
        echo "  ❌ self-test: $name —— 期望绿，实测红（exit=$rc）"
        echo "$out" | sed -n '1,6p' | sed 's/^/      /'
        fails=$((fails + 1))
        return 1
      fi
      echo "  ✅ self-test: $name —— 绿（exit=0）"
    else
      if [ "$rc" -eq 0 ]; then
        echo "  ❌ self-test: $name —— 期望红，实测**绿** ⇒ ⇒ 判据是恒绿（不可接受）"
        fails=$((fails + 1))
        return 1
      fi
      echo "  ✅ self-test: $name —— 红（exit=$rc）"
    fi
    return 0
  }

  echo "== 表 A：夹具投毒（合成夹具树 ⇒ 不动真仓）=="
  reset_tree
  build_probe "$values" "$repo/include" || return 1
  expect pass "基线（合成树未投毒）"

  # M1 —— 新增一个未登记的下游
  reset_tree
  printf '#include "cpu/riscv/rv32i_mem_map.h"\nstatic constexpr uint64_t kExtra = riscv::kGpio.base;\n' \
    > "$repo/examples/soc/src/extra.h"
  expect fail "M1 未登记的派生式下游"

  # M3 —— 把登记项改成放行一切（通配）
  reset_tree
  python3 - "$reg" <<'PY'
import sys
p = sys.argv[1]
rows = open(p).read().split("\n")
for i, l in enumerate(rows):
    if l.startswith("derived\texamples/soc/src/top.h\tkGpio.base\t"):
        c = l.split("\t")
        c[2] = "*"
        rows[i] = "\t".join(c)
        break
open(p, "w").write("\n".join(rows))
PY
  expect fail "M3 登记项改成通配"

  # M4 —— 删掉一条登记项
  reset_tree
  python3 - "$reg" <<'PY'
import sys
p = sys.argv[1]
rows = [l for l in open(p).read().split("\n")
        if not l.startswith("derived\texamples/soc/src/top.h\tkGpio.base\t")]
open(p, "w").write("\n".join(rows))
PY
  expect fail "M4 删掉一条登记项"

  # S1 —— schema 正反例：表头缺列
  reset_tree
  python3 - "$reg" <<'PY'
import sys
p = sys.argv[1]
rows = open(p).read().split("\n")
for i, l in enumerate(rows):
    if l.startswith("kind\t"):
        rows[i] = "kind\t文件\t站点锚\t期望值"
        break
open(p, "w").write("\n".join(rows))
PY
  expect fail "S1 表头缺列"

  # S2 —— schema 正反例：literal 行的第 5 列缺失
  reset_tree
  python3 - "$reg" <<'PY'
import sys
p = sys.argv[1]
rows = open(p).read().split("\n")
rows.append("literal\texamples/soc/src/top.h\t0x80102000\t0x80102000\t")
open(p, "w").write("\n".join(rows))
PY
  expect fail "S2 literal 行第 5 列缺失"

  # M5 —— 新符号：改 `kToHostAddr` 定义值 ⇒ P1 / P1-b 双红
  reset_tree
  sed -i 's/kToHostAddr = 0x80010000u;/kToHostAddr = 0x80010001u;/' \
    "$repo/include/ch-cpu/riscv/rv32i_mem_map.h"
  expect fail "M5 改 kToHostAddr 定义值"

  # M6 —— 新符号：删除引用 ⇒ R-a②（已登记但不再命中）红
  reset_tree
  python3 - "$repo/examples/soc/src/top.h" <<'PY'
import sys
p = sys.argv[1]
rows = [l for l in open(p).read().split("\n") if "kToHostAddrRef" not in l]
open(p, "w").write("\n".join(rows))
PY
  expect fail "M6 删除 kToHostAddr 引用"

  # M7 —— 新符号：换成未登记符号 ⇒ R-a② 红（登记行不再命中）
  reset_tree
  sed -i 's/ch::ch_cpu::kToHostAddr/ch::ch_cpu::kNotRegistered/' \
    "$repo/examples/soc/src/top.h"
  expect fail "M7 换成未登记符号"

  # M8 —— 新符号：新增未登记下游（同一符号）⇒ R-a① 红
  reset_tree
  printf '#include "ch-cpu/riscv/rv32i_mem_map.h"\nstatic constexpr uint64_t kExtraToHost = ch::ch_cpu::kToHostAddr;\n' \
    > "$repo/examples/soc/src/extra_tohost.h"
  expect fail "M8 新符号未登记下游"

  # 还原 ⇒ MUST 复绿
  reset_tree
  expect pass "还原后复跑"

  if [ "$fails" -ne 0 ]; then
    echo "❌ verify_address_map_single_truth --self-test: FAIL（$fails 项）"
    return 1
  fi
  echo "✅ verify_address_map_single_truth --self-test: PASS（表 A 9 项投毒全红 + 基线/还原全绿）"
  return 0
}

if [ "$SELF_TEST" -eq 0 ]; then
  if run_guard "$REPO_ROOT" "$WORK/values.txt" ""; then
    exit 0
  fi
  echo "❌ verify_address_map_single_truth: FAIL"
  exit 1
fi

selftest
exit $?
