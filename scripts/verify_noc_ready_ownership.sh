#!/usr/bin/env bash
# scripts/verify_noc_ready_ownership.sh
#
# 护栏：**noc 层 ready 接线所有权**（ADR-102 D4 · change A12 相关 · ready 绑定）
#
# ## 为什么有条护栏
# 既有 `scripts/verify_stream_ready_ownership.sh` 的扫描面不含 `include/noc/**`
# ⇒ ⇒ noc 里的 `stream_fifo` 若漏调 `stream_fifo_connect_ready`（沿用恒就绪旧语义）
# 或自行 `<<=` 写 fifo 的 ready（与 connect_ready 冲突 ⇒ 静默 last-wins）
# ⇒ ⇒ noc 专属护栏兜底。
#
# ## 判据（三条）
#   **C1** 凡 `include/noc/**` 出现 `stream_fifo<` / `stream_queue<` 构造的文件，
#     MUST 出现 `stream_fifo_connect_ready(`（至少 1 次）—— 不允许「只建 FIFO 不接 ready」。
#   **C2** 禁止直接写 fifo 的 ready：剥注释/字符串后不得出现
#     `pop_stream.ready <<= ...` / `pop_stream.ready = ...`（`==` 不算）。
#   **C3** 恰一次：per-file `stream_fifo_connect_ready(` 调用次数 MUST NOT 超过
#     `stream_fifo<` / `stream_queue<` 构造点次数（同一 FIFO 二次调用 ⇒ 多驱动抛异常）。
#
# ## 纪律
#   · 只判违规，不自动改文件；
#   · `--self-test` 构造正例（一 fifo + 一 connect_ready）+ 负例（漏 connect_ready ⇒ C1 红 ·
#     直接写 pop_stream.ready ⇒ C2 红 · connect_ready 调两次 ⇒ C3 红）⇒ 断言判别力；
#   · 退出码：0 通过 / 1 违规 / 2 用法或环境错误（fail-closed）。
#
# 用法：scripts/verify_noc_ready_ownership.sh [--root DIR] [--self-test]

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$REPO_ROOT"
SELF_TEST=0

while [ $# -gt 0 ]; do
    case "$1" in
        --root) ROOT="${2:-}"; shift 2 ;;
        --self-test) SELF_TEST=1; shift ;;
        -h|--help) sed -n '2,27p' "$0"; exit 0 ;;
        *) echo "usage: $0 [--root DIR] [--self-test]" >&2; exit 2 ;;
    esac
done

command -v python3 >/dev/null 2>&1 || { echo "::error::python3 不可用（fail-closed）" >&2; exit 2; }

python3 - "$ROOT" "$SELF_TEST" <<'PY'
import pathlib
import re
import sys

root = pathlib.Path(sys.argv[1]).resolve()
self_test = sys.argv[2] == "1"

FIFO_CTOR_RE = re.compile(r'\bstream_(?:fifo|queue)\s*<')
CONNECT_READY_RE = re.compile(r'\bstream_fifo_connect_ready\s*\(')
DIRECT_READY_WRITE_RE = re.compile(r'pop_stream\s*\.\s*ready\s*(?:<<=|=)(?!=)')


def strip_comments_and_strings(text: str) -> str:
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    text = re.sub(r'//[^\n]*', ' ', text)
    text = re.sub(r'"(?:\\.|[^"\\])*"', '""', text)
    text = re.sub(r"'(?:\\.|[^'\\])*'", "''", text)
    return text


def noc_targets(base: pathlib.Path) -> list[pathlib.Path]:
    targets: list[pathlib.Path] = []
    d = base / "include" / "noc"
    if d.is_dir():
        for pat in ("*.h", "*.hpp", "*.tpp", "*.inc", "*.cpp", "*.cc"):
            targets.extend(sorted(d.rglob(pat)))
    agg = base / "include" / "noc.h"
    if agg.is_file():
        targets.append(agg)
    return targets


def scan(base: pathlib.Path) -> list[str]:
    violations: list[str] = []
    for f in noc_targets(base):
        code = strip_comments_and_strings(f.read_text(encoding="utf-8", errors="ignore"))
        n_fifo = len(FIFO_CTOR_RE.findall(code))
        n_connect = len(CONNECT_READY_RE.findall(code))
        if n_fifo > 0 and n_connect == 0:
            violations.append(
                f"C1 {f.relative_to(base)} 有 {n_fifo} 个 stream_fifo 构造但未调 stream_fifo_connect_ready"
            )
        if n_connect > n_fifo:
            violations.append(
                f"C3 {f.relative_to(base)} stream_fifo_connect_ready 调用 {n_connect} 次 > "
                f"stream_fifo 构造点 {n_fifo} 次（同一 FIFO 恰一次）"
            )
        # C2：直接写 pop_stream.ready（与 connect_ready 冲突 ⇒ 静默 last-wins）
        for i, line in enumerate(code.splitlines(), 1):
            if DIRECT_READY_WRITE_RE.search(line):
                violations.append(
                    f"C2 {f.relative_to(base)}:{i} 直接写 pop_stream.ready：{line.strip()}"
                )
    return violations


if self_test:
    import tempfile
    ok = True
    # 正例：一 fifo + 一 connect_ready（含注释里的 stream_fifo 不算）
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "noc").mkdir(parents=True)
        (tmp / "include" / "noc" / "ok.h").write_text(
            'auto r = chlib::stream_fifo<ch_uint<8>, 2>(in, flush);\n'
            'chlib::stream_fifo_connect_ready(r, consumer_ready);\n'
            '// stream_fifo<ch_uint<8>, 2>\n')
        v = scan(tmp)
        if v:
            print("SELF-TEST FAIL: 正例被误报:", v, file=sys.stderr)
            ok = False
    # 负例 1：漏 connect_ready ⇒ C1 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "noc").mkdir(parents=True)
        (tmp / "include" / "noc" / "bad1.h").write_text(
            'auto r = chlib::stream_fifo<ch_uint<8>, 2>(in, flush);\n')
        v = scan(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（漏 connect_ready）未被抓到", file=sys.stderr)
            ok = False
    # 负例 2：直接写 pop_stream.ready ⇒ C2 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "noc").mkdir(parents=True)
        (tmp / "include" / "noc" / "bad2.h").write_text(
            'auto r = chlib::stream_fifo<ch_uint<8>, 2>(in, flush);\n'
            'chlib::stream_fifo_connect_ready(r, x);\n'
            'r.pop_stream.ready <<= x;\n')
        v = scan(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（直接写 pop_stream.ready）未被抓到", file=sys.stderr)
            ok = False
    # 负例 3：connect_ready 调两次 ⇒ C3 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "noc").mkdir(parents=True)
        (tmp / "include" / "noc" / "bad3.h").write_text(
            'auto r = chlib::stream_fifo<ch_uint<8>, 2>(in, flush);\n'
            'chlib::stream_fifo_connect_ready(r, x);\n'
            'chlib::stream_fifo_connect_ready(r, y);\n')
        v = scan(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（connect_ready 调两次）未被抓到", file=sys.stderr)
            ok = False
    print("verify_noc_ready_ownership.sh --self-test:", "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)

violations = scan(root)
if violations:
    for v in violations:
        print(f"VIOLATION {v}", file=sys.stderr)
    print(f"verify_noc_ready_ownership: {len(violations)} violation(s)", file=sys.stderr)
    sys.exit(1)
print("verify_noc_ready_ownership: OK")
sys.exit(0)
PY
