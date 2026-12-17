#!/usr/bin/env bash
# verify_interconnect_protocol_isolation.sh —— A1 L1 协议无关性护栏（薄壳）
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PY="$ROOT/scripts/lib/interconnect_protocol_isolation.py"
[ -f "$PY" ] || { echo "❌ 缺逻辑载体 $PY" >&2; exit 2; }
command -v python3 >/dev/null 2>&1 || { echo "❌ 缺 python3" >&2; exit 2; }
case "${1:-}" in
    "")          exec python3 "$PY" --check "$ROOT" ;;
    --self-test) exec python3 "$PY" --self-test ;;
    -h|--help)   echo "Usage: scripts/verify_interconnect_protocol_isolation.sh [--self-test]"; exit 0 ;;
    *)           echo "❌ 未知参数：$1" >&2; exit 2 ;;
esac
