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
# 用法：scripts/verify_address_map_single_truth.sh [--self-test]

set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ANALYZER="$REPO_ROOT/scripts/lib/address_map_single_truth.py"
PROBE_SRC="$REPO_ROOT/scripts/fixtures/address_map_single_truth/table_values.cpp"
REGISTRY="$REPO_ROOT/.rddf/checks/address-map-sites.tsv"

CXX="${CXX:-g++}"
CXXFLAGS="-std=c++23 -I$REPO_ROOT/include -O0"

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
  if [ ! -f "$REGISTRY" ]; then
    echo "FAIL：登记表不存在：$REGISTRY ⇒ ⇒ fail-closed" >&2
    missing=1
  fi
  return $missing
}

if ! preflight; then
  echo "❌ verify_address_map_single_truth: FAIL（前置缺失 ⇒ fail-closed）"
  exit 1
fi

WORK="$(mktemp -d "${TMPDIR:-/tmp}/address-map-guard.XXXXXX")"
cleanup() { rm -rf "$WORK"; }
trap cleanup EXIT

# ── 探针：编译 + 运行 ⇒ 库层表的实际取值 ─────────────────────────────────────────
build_probe() {
  local out="$1"
  "$CXX" $CXXFLAGS "$PROBE_SRC" -o "$WORK/probe" 2>"$WORK/probe.err" || {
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
  local values="$1"
  build_probe "$values" || return 1
  python3 "$ANALYZER" --repo "$REPO_ROOT" --table-values "$values"
}

if [ "$SELF_TEST" -eq 0 ]; then
  if run_guard "$WORK/values.txt"; then
    exit 0
  fi
  echo "❌ verify_address_map_single_truth: FAIL"
  exit 1
fi

# ── --self-test：投毒 ⇒ MUST 转红 ───────────────────────────────────────────────
# 表 A = 夹具投毒（合成夹具树，不动真仓）；表 B = 一次性真仓变异（在 C2 批实现）。
echo "⚠️  --self-test 尚未实现（表 A / 表 B）" >&2
exit 1
