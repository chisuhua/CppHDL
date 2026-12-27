#!/usr/bin/env bash
# scripts/verify_noc_protocol_neutral.sh
#
# 护栏：**noc 多跳路由层协议中立性**（ADR-102 V3① · change A3①）
# 独立 noc profile：**不复用** `interconnect_protocol_isolation.py` 的豁免词 / L1_FORBIDDEN。
#
# ## 判据（两条）
#   **C1** 协议专属词扫描：`include/noc/**` + `include/noc.h` 剥注释与字符串后，
#     精确词边界命中 noc 专属协议词表（三协议族：pilot_mem / pilot_noc / axi4_* 的
#     字段与端口名、TileLink-C / CHI 协议名等）⇒ 违规。
#   **C2** 协议分支/端口前缀扫描：同一扫描面不得出现 `interconnect/proto/` include
#     或协议目录前缀（独立声明，不复用 boundary 脚本的判定逻辑）。
#
# ## 纪律
#   · 只判违规，不自动改文件；
#   · `--self-test` 构造正例（`dst`/`opcode`/`last`/payload/select_port 不误报 ·
#     注释/字符串里的协议词不算）+ 负例（注入 `tvalid` / `awvalid` / `tilelink_c` /
#     `pilot_noc` ⇒ 必红）⇒ 断言判别力；
#   · 退出码：0 通过 / 1 违规 / 2 用法或环境错误（fail-closed）。
#
# 用法：scripts/verify_noc_protocol_neutral.sh [--root DIR] [--self-test]

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$REPO_ROOT"
SELF_TEST=0

while [ $# -gt 0 ]; do
    case "$1" in
        --root) ROOT="${2:-}"; shift 2 ;;
        --self-test) SELF_TEST=1; shift ;;
        -h|--help) sed -n '2,26p' "$0"; exit 0 ;;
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

# 独立 noc 协议词表（不引用 interconnect_protocol_isolation.py 的 ALLOW / EXPLICIT）
NOC_PROTOCOL_TOKENS = [
    # 协议族名
    "pilot_mem", "pilot_noc", "axi4_stream", "axi4_full", "axi4_lite",
    "tilelink_c", "tilelink", "chi", "apb", "ahb_lite", "avalon_mm",
    # AXI4-Stream 字段
    "tdata", "tvalid", "tready", "tlast", "tkeep", "tstrb", "tuser",
    # AXI4 全协议握手信号
    "awvalid", "awready", "arvalid", "arready", "wvalid", "wready",
    "bvalid", "bready", "rvalid", "rready",
    # pilot_mem 通道字段
    "rd_cmd", "wr_cmd", "rd_rsp", "wr_rsp", "wr_dat",
    # pilot_noc 通道名
    "ch0", "ch1",
]
TOKEN_RES = [(tok, re.compile(r'(?<![A-Za-z0-9_])' + re.escape(tok) + r'(?![A-Za-z0-9_])'))
             for tok in NOC_PROTOCOL_TOKENS]
PROTO_INCLUDE_RE = re.compile(r'interconnect/proto/')


def strip_comments_and_strings(text: str) -> str:
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    text = re.sub(r'//[^\n]*', ' ', text)
    text = re.sub(r'"(?:\\.|[^"\\])*"', '""', text)
    text = re.sub(r"'(?:\\.|[^'\\])*'", "''", text)
    return text


def scan_targets(base: pathlib.Path) -> list[pathlib.Path]:
    targets: list[pathlib.Path] = []
    d = base / "include" / "noc"
    if d.is_dir():
        for pat in ("*.h", "*.hpp", "*.tpp", "*.inc", "*.cpp", "*.cc"):
            targets.extend(sorted(d.rglob(pat)))
    agg = base / "include" / "noc.h"
    if agg.is_file():
        targets.append(agg)
    return targets


def scan_tokens(base: pathlib.Path) -> list[str]:
    violations: list[str] = []
    for f in scan_targets(base):
        code = strip_comments_and_strings(f.read_text(encoding="utf-8", errors="ignore"))
        for i, line in enumerate(code.splitlines(), 1):
            for tok, rx in TOKEN_RES:
                if rx.search(line):
                    violations.append(
                        f"C1 {f.relative_to(base)}:{i} 命中协议专属词 `{tok}`：{line.strip()}"
                    )
    return violations


def strip_comments_only(text: str) -> str:
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    text = re.sub(r'//[^\n]*', ' ', text)
    return text


def scan_includes(base: pathlib.Path) -> list[str]:
    violations: list[str] = []
    for f in scan_targets(base):
        code = strip_comments_only(f.read_text(encoding="utf-8", errors="ignore"))
        for i, line in enumerate(code.splitlines(), 1):
            if "#include" in line and PROTO_INCLUDE_RE.search(line):
                violations.append(
                    f"C2 {f.relative_to(base)}:{i} 违规 #include 协议适配层：{line.strip()}"
                )
    return violations


if self_test:
    import tempfile
    ok = True
    # 正例：规范字段与路由接口名不误报 + 注释/字符串里的协议词不算
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "noc").mkdir(parents=True)
        (tmp / "include" / "noc" / "ok.h").write_text(
            'struct Payload { ch_uint<4> dst; ch_uint<4> opcode; ch_bool last; };\n'
            'auto sel = Route::select_port(node_id, in_port, dst);\n'
            '// tvalid awvalid tilelink_c pilot_noc\n'
            'const char *s = "tready awready";\n')
        v = scan_tokens(tmp) + scan_includes(tmp)
        if v:
            print("SELF-TEST FAIL: 正例（规范字段 / 注释 / 字符串）被误报:", v, file=sys.stderr)
            ok = False
    # 负例：注入协议词 ⇒ C1 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "noc").mkdir(parents=True)
        (tmp / "include" / "noc" / "bad.h").write_text(
            'auto v = tvalid & tready;\n'
            'if (awvalid) { bvalid = 1; }\n'
            'using P = tilelink_c::Ports;\n'
            'using Q = pilot_noc::Ports;\n')
        v = scan_tokens(tmp)
        if len(v) < 5:
            print("SELF-TEST FAIL: 负例（协议词）未被全部抓到:", v, file=sys.stderr)
            ok = False
    # 负例：include proto ⇒ C2 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "noc").mkdir(parents=True)
        (tmp / "include" / "noc" / "bad2.h").write_text(
            '#include "interconnect/proto/pilot_noc/pilot_noc_ports.h"\n')
        v = scan_includes(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（include proto）未被抓到", file=sys.stderr)
            ok = False
    print("verify_noc_protocol_neutral.sh --self-test:", "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)

violations = scan_tokens(root) + scan_includes(root)
if violations:
    for v in violations:
        print(f"VIOLATION {v}", file=sys.stderr)
    print(f"verify_noc_protocol_neutral: {len(violations)} violation(s)", file=sys.stderr)
    sys.exit(1)
print("verify_noc_protocol_neutral: OK")
sys.exit(0)
PY
