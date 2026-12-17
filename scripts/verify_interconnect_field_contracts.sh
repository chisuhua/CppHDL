#!/usr/bin/env bash
# verify_interconnect_field_contracts.sh —— 通用互连两张登记表护栏（薄壳）
#
# 判据 = scripts/lib/interconnect_field_contracts.py（schema / 必填规范字段 /
# 处置枚举 / 捕获测试存在）。`--self-test` 用临时 fixture 投毒（不碰真实仓）。
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PY="$ROOT/scripts/lib/interconnect_field_contracts.py"

[ -f "$PY" ] || { echo "❌ 缺逻辑载体 $PY" >&2; exit 2; }
command -v python3 >/dev/null 2>&1 || { echo "❌ 缺 python3" >&2; exit 2; }

case "${1:-}" in
    "")           exec python3 "$PY" --check "$ROOT" ;;
    --self-test)  exec python3 "$PY" --self-test ;;
    -h|--help)    echo "Usage: scripts/verify_interconnect_field_contracts.sh [--self-test]"; exit 0 ;;
    *)            echo "❌ 未知参数：$1" >&2; exit 2 ;;
esac
