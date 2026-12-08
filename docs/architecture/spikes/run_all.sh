#!/usr/bin/env bash
# 一键复现 ADR-087 的全部 spike（docs/architecture/spikes/）。
#
# 用法：bash docs/architecture/spikes/run_all.sh [--keep]
#   --keep  保留编译出的可执行（默认编到临时目录）
#
# 前提：build/libcpphdl.a 已构建（cmake --build build -j）· 解释器后端
# 退出码：0 = 全部 PASS；非 0 = 有失败

set -uo pipefail
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
cd "$REPO_ROOT"

CXX="${CXX:-g++-14}"
OUT="$(mktemp -d "${TMPDIR:-/tmp/opencode}/spikes.XXXXXX")" || { echo "mktemp failed" >&2; exit 1; }
KEEP="${1:-}"
trap '[ "$KEEP" = "--keep" ] || rm -rf "$OUT"' EXIT INT TERM

INC=(-I include -I include/core -I include/ast -I include/abstract -I include/utils
     -I external/inipp -I tests/fixtures/struct_ports)
LIBS=(build/libcpphdl.a -L/usr/lib/llvm-18/lib -lLLVM-18 -lpthread -ldl)

fails=0
run() {  # $1 = 源文件, $2 = 名字
    local src="docs/architecture/spikes/$1" name="$2" bin="$OUT/$2"
    printf '\n════ %s (%s)\n' "$name" "$src"
    if ! "$CXX" -std=c++23 -O1 "${INC[@]}" "$src" "${LIBS[@]}" -o "$bin" 2>"$OUT/$name.err"; then
        echo "  ✗ 编译失败"; sed 's/^/    /' "$OUT/$name.err" | head -8; fails=$((fails+1)); return
    fi
    if "$bin"; then :; else echo "  ✗ 运行失败"; fails=$((fails+1)); fi
}

run live_until_locked_spike.cpp          live_until_locked
run spike_a_packed_payload.cpp           spike_a
run spike_b_struct_ports.cpp             spike_b
run spike_b2_manifest.cpp                spike_b2
run spike_c_route_lock_necessity.cpp     spike_c
run spike_d_param_port_set.cpp           spike_d

printf '\n════════════════════════════════════\n'
if [ "$fails" -eq 0 ]; then
    echo "ALL SPIKES PASS ✓（6 个程序）"
    [ "$KEEP" = "--keep" ] && echo "可执行保留在：$OUT"
    exit 0
fi
echo "FAILED: $fails 个 spike"
exit 1
