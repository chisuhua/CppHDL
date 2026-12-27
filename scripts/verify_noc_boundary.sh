#!/usr/bin/env bash
# scripts/verify_noc_boundary.sh
#
# 护栏：**noc 多跳路由层依赖边界（正反 + .d 闭包）**（ADR-102 D2 · V2 · change A2）
#
# ## 判据（三条）
#   **C1** 源码侧正向：剥注释后的 `#include` 行里，路径锚定到**路径边界**的
#     `interconnect/proto/` · `interconnect/fabric/` · `interconnect/core/` ·
#     `canonical/mem_mapped.h` · `canonical/stream_link.h` · `bundle/axi*` ·
#     `cpu/`（豁免 `ch-cpu/`）· `ch-cpu/` · `ch-cache/` · `ch-dev/` ·
#     `ch-stream/` · `axi4/` ⇒ 违规。
#     扫描面 = `include/noc/**` ∪ `include/noc.h` ∪ `tests/test_noc_router*.cpp`
#              ∪ `tests/compile_fail/noc_*.cpp`
#   **C2** 源码侧反向：既有库（`include/**`，除 `include/noc/**` 与 `include/noc.h`）
#     剥注释后 `#include` 不得命中 `noc/` 或 `noc.h`。
#   **C3** 依赖闭包侧：noc 目标（`test_noc_router`）的编译器 `.d` 依赖闭包
#     MUST NOT 含 C1 同 deny 列表的仓内 `include/` 路径（`.d` 缺失 ⇒ 不判）。
#
# ## 纪律
#   · **只判违规**，不自动改文件；
#   · `--self-test` 在临时合成树里构造正例（合法 include 不误报 · 注释里的
#     `interconnect/proto/` 不算）+ 负例（noc include proto/fabric/core、
#     canonical/mem_mapped、bundle/axi、cpu、ch-cpu、ch-cache、ch-dev、ch-stream、
#     axi4 ⇒ C1 红 · 既有库 include noc/ ⇒ C2 红 · `.d` 含 include/cpu/ ⇒ C3 红）
#     ⇒ 断言判别力；
#   · 退出码：0 通过 / 1 违规 / 2 用法或环境错误（fail-closed）。
#
# 用法：scripts/verify_noc_boundary.sh [--root DIR] [--self-test]

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$REPO_ROOT"
SELF_TEST=0

while [ $# -gt 0 ]; do
    case "$1" in
        --root) ROOT="${2:-}"; shift 2 ;;
        --self-test) SELF_TEST=1; shift ;;
        -h|--help) sed -n '2,30p' "$0"; exit 0 ;;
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

# 路径边界锚定：`ch-cpu/` 里的 `cpu/` 前是 `-` ⇒ CPU_RE 不匹配
FORWARD_DENY = [
    (re.compile(r'interconnect/proto/'), "interconnect/proto/**"),
    (re.compile(r'interconnect/fabric/'), "interconnect/fabric/**"),
    (re.compile(r'interconnect/core/'), "interconnect/core/**"),
    (re.compile(r'canonical/(?:mem_mapped|stream_link)\.h'), "canonical/mem_mapped.h|stream_link.h"),
    (re.compile(r'(?:^|[<"/])bundle/axi'), "bundle/axi*"),
    (re.compile(r'(?:^|[<"/])cpu/'), "include/cpu/**"),
    (re.compile(r'(?:^|[<"/])ch-cpu/'), "include/ch-cpu/**"),
    (re.compile(r'(?:^|[<"/])ch-cache/'), "include/ch-cache/**"),
    (re.compile(r'(?:^|[<"/])ch-dev/'), "include/ch-dev/**"),
    (re.compile(r'(?:^|[<"/])ch-stream/'), "include/ch-stream/**"),
    (re.compile(r'(?:^|[<"/])axi4/'), "include/axi4/**"),
]
NOC_DIR_RE = re.compile(r'(?:^|[<"/])noc/')
NOC_AGG_RE = re.compile(r'(?:^|[<"/])noc\.h(?:[">]|$)')
DEP_DENY_SUBSTR = [
    "/include/interconnect/proto/",
    "/include/interconnect/fabric/",
    "/include/interconnect/core/",
    "/include/interconnect/canonical/mem_mapped.h",
    "/include/interconnect/canonical/stream_link.h",
    "/include/bundle/axi",
    "/include/cpu/",
    "/include/ch-cpu/",
    "/include/ch-cache/",
    "/include/ch-dev/",
    "/include/ch-stream/",
    "/include/axi4/",
]


def strip_comments(text: str) -> str:
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    text = re.sub(r'//[^\n]*', ' ', text)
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
    tdir = base / "tests"
    if tdir.is_dir():
        targets.extend(sorted(tdir.glob("test_noc_router*.cpp")))
        cf = tdir / "compile_fail"
        if cf.is_dir():
            targets.extend(sorted(cf.glob("noc_*.cpp")))
    return targets


def scan_forward(base: pathlib.Path) -> list[str]:
    violations: list[str] = []
    for f in noc_targets(base):
        code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
        for i, line in enumerate(code.splitlines(), 1):
            if "#include" not in line:
                continue
            for rx, lbl in FORWARD_DENY:
                if rx.search(line):
                    violations.append(
                        f"C1 {f.relative_to(base)}:{i} 违规 #include 了 {lbl}：{line.strip()}"
                    )
                    break
    return violations


def scan_reverse(base: pathlib.Path) -> list[str]:
    violations: list[str] = []
    inc = base / "include"
    if not inc.is_dir():
        return violations
    for f in sorted(inc.rglob("*")):
        if not f.is_file() or f.suffix not in (".h", ".hpp", ".tpp", ".inc", ".cpp", ".cc"):
            continue
        rel = f.relative_to(inc)
        if str(rel).startswith("noc/") or str(rel) == "noc.h":
            continue
        code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
        for i, line in enumerate(code.splitlines(), 1):
            if "#include" in line and (NOC_DIR_RE.search(line) or NOC_AGG_RE.search(line)):
                violations.append(
                    f"C2 {f.relative_to(base)}:{i} 既有库违规 #include 了 noc/**：{line.strip()}"
                )
    return violations


def scan_depfiles(base: pathlib.Path) -> list[str]:
    violations: list[str] = []
    build = base / "build"
    if not build.is_dir():
        return violations
    for d in build.rglob("*.d"):
        if "noc" not in d.name.lower():
            continue
        raw = d.read_text(encoding="utf-8", errors="ignore")
        for token in raw.split():
            for sub in DEP_DENY_SUBSTR:
                if sub in token:
                    violations.append(
                        f"C3 {d.relative_to(base)} 依赖闭包含禁止路径：{token}"
                    )
                    break
    return violations


if self_test:
    import tempfile
    ok = True
    # 正例：合法 include + 注释里的 proto 不算
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "noc").mkdir(parents=True)
        (tmp / "include" / "noc" / "a.h").write_text(
            '#include "interconnect/canonical/packet_channel.h"\n'
            '#include "core/bool.h"\n'
            '#include "chlib/stream.h"\n'
            '// #include "interconnect/proto/apb/apb_adapter.h"\n'
            '#include "noc/route.h"\n')
        (tmp / "include" / "noc" / "noc.h").write_text('#include "noc/a.h"\n')
        v = scan_forward(tmp) + scan_reverse(tmp)
        if v:
            print("SELF-TEST FAIL: 正例被误报:", v, file=sys.stderr)
            ok = False
    # 负例 1：Interconnect proto / fabric / core 依赖 ⇒ C1 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "noc").mkdir(parents=True)
        (tmp / "include" / "noc" / "bad.h").write_text(
            '#include "interconnect/proto/apb/apb_adapter.h"\n'
            '#include "interconnect/fabric/fabric_top.h"\n'
            '#include "interconnect/core/packet_channel_core.h"\n')
        v = scan_forward(tmp)
        if len(v) < 3:
            print("SELF-TEST FAIL: 负例（proto/fabric/core）未被全部抓到:", v, file=sys.stderr)
            ok = False
    # 负例 2：canonical forbidden / bundle/axi / cpu / ch-* / axi4 ⇒ C1 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "noc").mkdir(parents=True)
        (tmp / "include" / "noc" / "bad2.h").write_text(
            '#include "interconnect/canonical/mem_mapped.h"\n'
            '#include "interconnect/canonical/stream_link.h"\n'
            '#include "bundle/axi_bundle.h"\n'
            '#include "cpu/cache/i_cache_sync.h"\n'
            '#include "ch-cpu/ch_fetch_unit.h"\n'
            '#include "ch-cache/ch_stream_d_cache.h"\n'
            '#include "ch-dev/ch_mem_mapped_ram_slave.h"\n'
            '#include "ch-stream/ch_stream_mux.h"\n'
            '#include "axi4/byte_lane.h"\n')
        v = scan_forward(tmp)
        if len(v) < 9:
            print("SELF-TEST FAIL: 负例（deny 清单）未被全部抓到:", v, file=sys.stderr)
            ok = False
    # 负例 3：既有库 include noc/ ⇒ C2 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "chlib").mkdir(parents=True)
        (tmp / "include" / "chlib" / "bad.h").write_text('#include "noc/route.h"\n')
        v = scan_reverse(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（chlib include noc/）未被抓到", file=sys.stderr)
            ok = False
    # 负例 4：.d 闭包含 include/cpu/ ⇒ C3 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "build" / "tests" / "CMakeFiles" / "test_noc_router.dir").mkdir(parents=True)
        (tmp / "build" / "tests" / "CMakeFiles" / "test_noc_router.dir" /
         "test_noc_router.cpp.o.d").write_text(
            "test.o: src.cpp /repo/include/noc/route.h /repo/include/cpu/cache/i_cache_sync.h\n")
        v = scan_depfiles(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（.d 闭包含 include/cpu/）未被抓到", file=sys.stderr)
            ok = False
    print("verify_noc_boundary.sh --self-test:", "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)

violations = scan_forward(root) + scan_reverse(root) + scan_depfiles(root)
if violations:
    for v in violations:
        print(f"VIOLATION {v}", file=sys.stderr)
    print(f"verify_noc_boundary: {len(violations)} violation(s)", file=sys.stderr)
    sys.exit(1)
print("verify_noc_boundary: OK")
sys.exit(0)
PY
