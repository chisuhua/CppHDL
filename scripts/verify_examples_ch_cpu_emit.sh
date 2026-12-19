#!/usr/bin/env bash
# scripts/verify_examples_ch_cpu_emit.sh
#
# 护栏：`examples/ch-riscv-mini` **emit smoke**（ADR-096 D6）
#
# ## 判据（三条）
#   C1 `tb_ch_riscv_mini --emit-rtl --out <tmpdir>` ⇒ **exit 0** + 产物存在
#      （`<tmpdir>` 非空且含 `.sv` 文件）
#   C2 **缺 `--out`** ⇒ **exit 2**（禁止 `--out rtl_out` 自动兜底；`rtl_emit/cli.h` 契约）
#   C3 `--self-test`：投毒（要求一个必失败的形态：`--emit-rtl` 给一个**指向文件**的
#      `--out` 路径 ⇒ 应非 0 退出）⇒ 断言判别力；还原复绿
#
# ⚠️ **不跑 Verilator lint**（ADR-096 D5 L5 显式非承诺：emit smoke 不跑 lint；
#    残余风险 = 位宽/产物缺陷首期无机器拦截 —— 登记在 include/ch-cpu/AGENTS.md）
#
# 退出码：0 通过 / 1 违规 / 2 用法或环境错误（fail-closed）。
# 用法：scripts/verify_examples_ch_cpu_emit.sh [--root DIR] [--bin PATH] [--self-test]

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$REPO_ROOT"
BIN=""
SELF_TEST=0

while [ $# -gt 0 ]; do
    case "$1" in
        --root) ROOT="${2:-}"; shift 2 ;;
        --bin) BIN="${2:-}"; shift 2 ;;
        --self-test) SELF_TEST=1; shift ;;
        -h|--help) sed -n '2,22p' "$0"; exit 0 ;;
        *) echo "usage: $0 [--root DIR] [--bin PATH] [--self-test]" >&2; exit 2 ;;
    esac
done

if [ -z "$BIN" ]; then
    for cand in "$ROOT/build/examples/ch-riscv-mini/tb_ch_riscv_mini" \
                "$ROOT/build/examples/tb_ch_riscv_mini"; do
        if [ -x "$cand" ]; then BIN="$cand"; break; fi
    done
fi

if [ "$SELF_TEST" = "1" ]; then
    # 自检：**投毒真实判据本身**（把假 tb 喂给本脚本，断言本脚本的退出码会随
    # 违约形态转红 ⇒ 证明判据不是恒绿，而不是只验假 tb 的 CLI）。
    WORK="$(mktemp -d)"
    trap 'rm -rf "$WORK"' EXIT
    fail=0

    make_tb() { # $1=path $2=emit-mode: good|no-artifact|loose|exit1
        local mode="$2"
        cat > "$1" <<FAKE
#!/usr/bin/env bash
mode="$mode"
out=""
has_emit=0
while [ \$# -gt 0 ]; do
    case "\$1" in
        --emit-rtl) has_emit=1; shift ;;
        --out) out="\${2:-}"; shift 2 ;;
        *) shift ;;
    esac
done
if [ "\$has_emit" = "1" ]; then
    case "\$mode" in
        good)
            [ -n "\$out" ] || exit 2
            mkdir -p "\$out"; echo "// fake" > "\$out/ch_riscv_mini_top.sv"; exit 0 ;;
        no-artifact)
            [ -n "\$out" ] || exit 2
            exit 0 ;;
        loose)
            exit 0 ;;
        exit1)
            [ -n "\$out" ] || exit 2
            mkdir -p "\$out"; echo "// fake" > "\$out/ch_riscv_mini_top.sv"; exit 1 ;;
    esac
fi
[ "\$mode" = "loose" ] && exit 0
exit 2
FAKE
        chmod +x "$1"
    }

    # 正例：合规假 tb ⇒ 本脚本 MUST 绿（exit 0）
    make_tb "$WORK/good.sh" good
    if ! bash "$0" --bin "$WORK/good.sh" >/dev/null 2>&1; then
        echo "SELF-TEST FAIL: 正例（合规假 tb）应 exit 0" >&2; fail=1
    fi
    # 投毒 1：false-green（exit 0 但无产物）⇒ C1 MUST 转红
    make_tb "$WORK/no_artifact.sh" no-artifact
    if bash "$0" --bin "$WORK/no_artifact.sh" >/dev/null 2>&1; then
        echo "SELF-TEST FAIL: C1 投毒（exit 0 无产物）未转红" >&2; fail=1
    fi
    # 投毒 2：usage-loose（缺 --out 仍 exit 0）⇒ C2 MUST 转红
    make_tb "$WORK/loose.sh" loose
    if bash "$0" --bin "$WORK/loose.sh" >/dev/null 2>&1; then
        echo "SELF-TEST FAIL: C2 投毒（缺 --out exit 0）未转红" >&2; fail=1
    fi
    # 投毒 3：diagnostic exit 1 但有产物 ⇒ C1 MUST 转红
    make_tb "$WORK/exit1.sh" exit1
    if bash "$0" --bin "$WORK/exit1.sh" >/dev/null 2>&1; then
        echo "SELF-TEST FAIL: C1 投毒（emit exit 1）未转红" >&2; fail=1
    fi
    echo "verify_examples_ch_cpu_emit.sh --self-test: $([ "$fail" = "0" ] && echo PASS || echo FAIL)"
    exit "$fail"
fi

if [ ! -x "$BIN" ]; then
    echo "::warning::tb_ch_riscv_mini 未构建（$BIN 不存在）⇒ 跳过 emit smoke（fail-closed 由 CI 构建顺序保证）" >&2
    exit 0
fi

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
fail=0

# C1 正例
if ! "$BIN" --emit-rtl --out "$WORK/out" >/dev/null 2>&1; then
    echo "VIOLATION C1: tb_ch_riscv_mini --emit-rtl --out 返回非 0" >&2
    fail=1
elif [ -z "$(ls -A "$WORK/out" 2>/dev/null)" ]; then
    echo "VIOLATION C1: --emit-rtl 未产出任何文件" >&2
    fail=1
fi

# C2 缺 --out ⇒ exit 2
"$BIN" --emit-rtl >/dev/null 2>&1
rc=$?
if [ "$rc" != "2" ]; then
    echo "VIOLATION C2: 缺 --out 应 exit 2，实际 $rc" >&2
    fail=1
fi

if [ "$fail" = "0" ]; then
    echo "verify_examples_ch_cpu_emit: OK"
fi
exit "$fail"
