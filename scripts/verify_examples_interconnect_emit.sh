#!/usr/bin/env bash
# scripts/verify_examples_interconnect_emit.sh
#
# examples/interconnect 协议示例的 **emit-only smoke** 单一载体（ADR-095 V4）。
#
# 判据（fail-closed）：
#   ① 示例源集非空：枚举 examples/interconnect/*/tb_*_example.cpp ⇒ 空集 = 红
#      （防「空转恒绿」）
#   ② 每个示例二进制 MUST 存在；运行 `--emit-rtl --out <tmpdir>` ⇒ exit 0 且
#      `<tmpdir>/manifest.json` 与 `<tmpdir>/top.v` 均存在
#   ③ 用法错误 MUST exit 2：缺 `--out`、未知参数
#   ④ 不污染 CWD：在隔离工作目录中运行，结束后该目录 MUST 仍为空
#   ⑤ `--self-test` 投毒：假绿（exit 0 但无产物）/ 诊断（exit 1）/ 用法错放行（缺 --out
#      仍 exit 0）/ 空源集 四种形态各自必红 ⇒ 还原复绿
#
# 用法：
#   scripts/verify_examples_interconnect_emit.sh
#   scripts/verify_examples_interconnect_emit.sh --self-test
#
# 环境变量覆盖（供 --self-test / CI）：BUILD_DIR（默认 build）、
# INTERCONNECT_EMIT_BIN_DIR、INTERCONNECT_EMIT_SRC_DIR。

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build}"
BIN_DIR="${INTERCONNECT_EMIT_BIN_DIR:-$BUILD_DIR/examples/interconnect}"
SRC_DIR="${INTERCONNECT_EMIT_SRC_DIR:-$REPO_ROOT/examples/interconnect}"

FAILED=0
ok() { echo "  ✅ $*"; }
fail() { echo "  ❌ $*"; FAILED=$((FAILED + 1)); }

# check_emit_set <src_dir> <bin_dir>
check_emit_set() {
    local src="$1" bin_dir="$2"
    local examples=()
    local f
    for f in "$src"/*/tb_*_example.cpp; do
        [ -e "$f" ] || continue
        examples+=("$f")
    done
    if [ "${#examples[@]}" -eq 0 ]; then
        fail "示例源集为空（$src/*/tb_*_example.cpp）⇒ fail-closed（防空转）"
        return 1
    fi
    echo "  ℹ️  示例源数：${#examples[@]}"
    local first_bin=""
    for f in "${examples[@]}"; do
        local proto bin tmpcwd outdir rc
        proto="$(basename "$(dirname "$f")")"
        bin="$bin_dir/tb_ic_${proto}_example"
        if [ ! -x "$bin" ]; then
            fail "缺示例二进制：$bin"
            continue
        fi
        [ -n "$first_bin" ] || first_bin="$bin"
        tmpcwd="$(mktemp -d)"
        outdir="$(mktemp -d)"
        ( cd "$tmpcwd" && "$bin" --emit-rtl --out "$outdir" ) >"$outdir.log" 2>&1
        rc=$?
        if [ "$rc" -ne 0 ]; then
            fail "$proto: --emit-rtl --out 退出码=$rc（期望 0）"
            sed -n '1,5p' "$outdir.log" | sed 's/^/       /'
        elif [ ! -f "$outdir/manifest.json" ] || [ ! -f "$outdir/top.v" ]; then
            fail "$proto: 缺 manifest.json / top.v（假绿）"
        else
            ok "$proto: emit-rtl 产物存在（manifest.json + top.v）"
        fi
        # 不污染 CWD
        if [ -n "$(ls -A "$tmpcwd" 2>/dev/null)" ]; then
            fail "$proto: 污染了 CWD（$tmpcwd 非空）"
        fi
        rm -rf "$tmpcwd" "$outdir" "$outdir.log"
    done

    if [ -n "$first_bin" ]; then
        # 用法错误 MUST exit 2
        local log rc
        log="$(mktemp)"
        "$first_bin" --emit-rtl >"$log" 2>&1
        rc=$?
        if [ "$rc" -ne 2 ]; then
            fail "缺 --out MUST exit 2（实际 $rc）"
        else
            ok "缺 --out ⇒ exit 2"
        fi
        "$first_bin" --emit-rtl --out /tmp/x --bogus-flag >"$log" 2>&1
        rc=$?
        if [ "$rc" -ne 2 ]; then
            fail "未知参数 MUST exit 2（实际 $rc）"
        else
            ok "未知参数 ⇒ exit 2"
        fi
        "$first_bin" --bogus-flag >"$log" 2>&1
        rc=$?
        if [ "$rc" -ne 2 ]; then
            fail "默认模式未知参数 MUST exit 2（实际 $rc）"
        else
            ok "默认模式未知参数 ⇒ exit 2"
        fi
        rm -f "$log"
    fi
    return 0
}

mk_fake_bin() { # <path> <mode: good|falsegreen|diag|usage_loose>
    local p="$1" mode="$2"
    cat > "$p" <<EOF
#!/usr/bin/env bash
mode="$mode"
has_out=0
for a in "\$@"; do [ "\$a" = "--out" ] && has_out=1; done
if [ "\$mode" = "usage_loose" ]; then exit 0; fi
if ! printf '%s\n' "\$@" | grep -q -- '--emit-rtl'; then exit 2; fi
if [ "\$has_out" = "0" ]; then exit 2; fi
if printf '%s\n' "\$@" | grep -q -- '--bogus-flag'; then exit 2; fi
if [ "\$mode" = "diag" ]; then exit 1; fi
if [ "\$mode" = "falsegreen" ]; then exit 0; fi
# good: write manifest + top.v into --out dir
prev=""
for a in "\$@"; do
    if [ "\$prev" = "--out" ]; then mkdir -p "\$a"; echo '{}' > "\$a/manifest.json"; echo 'module top; endmodule' > "\$a/top.v"; fi
    prev="\$a"
done
exit 0
EOF
    chmod +x "$p"
}

self_test() {
    local td; td="$(mktemp -d)"
    local src="$td/src" bin="$td/bin"
    mkdir -p "$src/fakeproto" "$bin"
    : > "$src/fakeproto/tb_fakeproto_example.cpp"

    echo "── self-test: 投毒 1（假绿：exit 0 但无产物）──"
    mk_fake_bin "$bin/tb_ic_fakeproto_example" falsegreen
    FAILED=0
    check_emit_set "$src" "$bin" >/dev/null 2>&1
    if [ "$FAILED" -eq 0 ]; then echo "  ❌ 假绿未被抓"; FAILED=1; else echo "  ✅ 假绿 ⇒ 转红"; fi

    echo "── self-test: 投毒 2（诊断 exit 1）──"
    mk_fake_bin "$bin/tb_ic_fakeproto_example" diag
    FAILED=0
    check_emit_set "$src" "$bin" >/dev/null 2>&1
    if [ "$FAILED" -eq 0 ]; then echo "  ❌ 诊断 exit 1 未被抓"; FAILED=1; else echo "  ✅ 诊断 exit 1 ⇒ 转红"; fi

    echo "── self-test: 投毒 3（缺 --out 仍 exit 0）──"
    mk_fake_bin "$bin/tb_ic_fakeproto_example" usage_loose
    FAILED=0
    check_emit_set "$src" "$bin" >/dev/null 2>&1
    if [ "$FAILED" -eq 0 ]; then echo "  ❌ 用法错放行未被抓"; FAILED=1; else echo "  ✅ 用法错放行 ⇒ 转红"; fi

    echo "── self-test: 投毒 4（空源集 = 派生空转）──"
    mk_fake_bin "$bin/tb_ic_fakeproto_example" good
    FAILED=0
    local empty="$td/empty_src"; mkdir -p "$empty"
    check_emit_set "$empty" "$bin" >/dev/null 2>&1
    if [ "$FAILED" -eq 0 ]; then echo "  ❌ 空源集未被抓"; FAILED=1; else echo "  ✅ 空源集 ⇒ 转红"; fi

    echo "── self-test: 还原（合规假二进制）复绿 ──"
    FAILED=0
    check_emit_set "$src" "$bin" >/dev/null 2>&1
    if [ "$FAILED" -ne 0 ]; then echo "  ❌ 还原后未复绿"; FAILED=1; else echo "  ✅ 还原后复绿"; fi

    # FAILED currently holds self-test verdict (1 = self-test failed)
    rm -rf "$td"
    if [ "$FAILED" -ne 0 ]; then
        echo "❌ interconnect emit smoke self-test: FAIL"
        return 1
    fi
    echo "✅ interconnect emit smoke self-test: PASS"
    return 0
}

case "${1:-}" in
    "") check_emit_set "$SRC_DIR" "$BIN_DIR"; if [ "$FAILED" -ne 0 ]; then echo "❌ interconnect emit smoke: FAIL ($FAILED)"; exit 1; fi; echo "✅ interconnect emit smoke: PASS"; exit 0 ;;
    --self-test) self_test; exit $? ;;
    -h|--help) sed -n '1,25p' "$0"; exit 0 ;;
    *) echo "用法: $0 [--self-test]" >&2; exit 2 ;;
esac
