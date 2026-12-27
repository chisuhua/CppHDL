#!/usr/bin/env bash
# scripts/verify_noc_single_hop_guard.sh
#
# 护栏：**noc 层不重复单跳交换 Component**（ADR-102 D8 · V4 · change A4）
#
# ## 判据（两条 + 反向证明）
#   **C1** 公开 Component 白名单：`include/noc/**` 剥注释与字符串后，任何
#     `class/struct X : public ch::Component` 的类名 MUST 在首期白名单
#     {`NocRouter`, `NocMesh2D`} 内；`__io(` 只能出现在定义了白名单组件的文件里。
#     新增公开单跳 M×S 交换 Component ⇒ 必红。
#   **C2** 反向证明（多跳路由在位）：`include/noc/**` 必须同时出现 `route_port`
#     与 `select_port` 的定义（Route 双模型 · 多跳路由策略在场）；要被洁癖式
#     「删能力凑绿」抓得住。
#
# ## 纪律
#   · 只判违规，不自动改文件；
#   · `--self-test` 正例（白名单内组件 + 多跳策略在位 ⇒ 绿）+ 负例（新增公开
#     单跳交换类 ⇒ C1 红）；断言判别力；
#   · 退出码：0 通过 / 1 违规 / 2 用法或环境错误（fail-closed）。
#
# 用法：scripts/verify_noc_single_hop_guard.sh [--root DIR] [--self-test]

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$REPO_ROOT"
SELF_TEST=0

while [ $# -gt 0 ]; do
    case "$1" in
        --root) ROOT="${2:-}"; shift 2 ;;
        --self-test) SELF_TEST=1; shift ;;
        -h|--help) sed -n '2,25p' "$0"; exit 0 ;;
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

WHITELIST = {"NocRouter", "NocMesh2D"}
COMPONENT_RE = re.compile(
    r'(?:class|struct)\s+(\w+)\s*(?:final\s*)?:\s*public\s+(?:ch::)?Component\b')
IO_RE = re.compile(r'\b__io\s*\(')
ROUTE_PORT_RE = re.compile(r'\broute_port\s*\(')
SELECT_PORT_RE = re.compile(r'\bselect_port\s*\(')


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


def scan_components(base: pathlib.Path) -> list[str]:
    violations: list[str] = []
    for f in noc_targets(base):
        code = strip_comments_and_strings(f.read_text(encoding="utf-8", errors="ignore"))
        names = [m.group(1) for m in COMPONENT_RE.finditer(code)]
        for name in names:
            if name not in WHITELIST:
                violations.append(
                    f"C1 {f.relative_to(base)} 公开 Component `{name}` 不在白名单 "
                    f"{sorted(WHITELIST)}（禁止新增单跳 M×S 交换 Component）"
                )
        if IO_RE.search(code) and not any(n in WHITELIST for n in names):
            violations.append(
                f"C1 {f.relative_to(base)} 出现 `__io(` 但未定义白名单 Component"
            )
    return violations


def scan_multihop_present(base: pathlib.Path) -> list[str]:
    violations: list[str] = []
    text = ""
    for f in noc_targets(base):
        text += strip_comments_and_strings(
            f.read_text(encoding="utf-8", errors="ignore")) + "\n"
    if not ROUTE_PORT_RE.search(text):
        violations.append("C2 反向证明失败：include/noc/** 未见 route_port( 定义（多跳路由策略不在位）")
    if not SELECT_PORT_RE.search(text):
        violations.append("C2 反向证明失败：include/noc/** 未见 select_port( 定义（硬件路由选择不在位）")
    return violations


if self_test:
    import tempfile
    ok = True
    # 正例：白名单组件 + 多跳策略在位
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "noc").mkdir(parents=True)
        (tmp / "include" / "noc" / "router.h").write_text(
            'template <typename P, typename R> class NocRouter : public ch::Component {\n'
            '  __io(ch_in<ch_bool> rst_n{"rst_n"}; R::template Ports<P> ports;)\n'
            '};\n')
        (tmp / "include" / "noc" / "route.h").write_text(
            'struct R { static constexpr unsigned route_port(unsigned, unsigned, uint64_t);\n'
            '  static auto select_port(unsigned, unsigned, unsigned) { return 0; } };\n')
        v = scan_components(tmp) + scan_multihop_present(tmp)
        if v:
            print("SELF-TEST FAIL: 正例被误报:", v, file=sys.stderr)
            ok = False
    # 负例 1：新增公开单跳交换 Component ⇒ C1 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "noc").mkdir(parents=True)
        (tmp / "include" / "noc" / "switch.h").write_text(
            'class PacketSwitchSingleHop : public ch::Component {\n'
            '  __io(ch_in<ch_bool> rst_n{"rst_n"};)\n'
            '};\n')
        v = scan_components(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（新增公开单跳 Component）未被抓到", file=sys.stderr)
            ok = False
    # 负例 2：删除多跳策略 ⇒ C2 红（反向证明）
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "noc").mkdir(parents=True)
        (tmp / "include" / "noc" / "empty.h").write_text('// nothing\n')
        v = scan_multihop_present(tmp)
        if len(v) < 2:
            print("SELF-TEST FAIL: 负例（多跳策略缺失）未被反向证明抓到:", v, file=sys.stderr)
            ok = False
    print("verify_noc_single_hop_guard.sh --self-test:", "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)

violations = scan_components(root) + scan_multihop_present(root)
if violations:
    for v in violations:
        print(f"VIOLATION {v}", file=sys.stderr)
    print(f"verify_noc_single_hop_guard: {len(violations)} violation(s)", file=sys.stderr)
    sys.exit(1)
print("verify_noc_single_hop_guard: OK")
sys.exit(0)
PY
