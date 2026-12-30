#!/usr/bin/env bash
# scripts/verify_interconnect_fabric_boundary.sh
#
# 护栏：**interconnect fabric 装配层边界**（ADR-101 D3 / D6 · V3 / V5 · change A3/A4）
#
# ## 判据（四条）
#   **C1** `core/` helper-only：`include/interconnect/core/**` 剥注释后不得出现
#     `__io(` 或 `public ch::Component`（Component 只允许 `fabric/**`）。
#   **C2** `fabric` 依赖边界（正向，扫描面只含 `include/**`）：`include/interconnect/fabric/**`
#     剥注释后的 `#include` 不得命中 denylist：
#     `ch-stream/` · `axi4/` · `cpu/`（豁免 `ch-cpu/`）· `ch-cpu/` · `ch-cache/` · `ch-dev/` · `noc/` ·
#     `ch-verif/`（ADR-104 · 测试侧设施不得进入硬件装配层）。
#   **C3** 依赖闭包（`.d`）：test_interconnect_fabric 目标的 `.d` 闭包不得命中同 denylist
#     （`-I` 间接包含 C2 看不全 ⇒ `.d` 兜底；`.d` 缺失 ⇒ 不判）。
#     ⚠️ **豁免 = 该 TU 自身 include 链的传递闭包**（change `fabric-assembly-layer` 的 A4
#     「扫描面只含 `include/**`（`tests/**` 双跑 include 豁免）」）：V6 判据必须把 fabric
#     与 legacy golden **同 `TEST_CASE` 双跑** ⇒ TU 直接 include `axi4/**` 两个 golden 头
#     是**设计决定** ⇒ 不得判红；⇒ 但**链外**的禁止路径仍红（判别力不缩水）。
#   **C4** 反向同守：既有库（`include/**` 除 `include/interconnect/fabric/**` 外）不得
#     `#include` `fabric/**`；`include/ch-stream/**` 不得依赖 `interconnect/**`
#     （含 `interconnect.h`；ADR-100 D5）。
#
# ## 纪律
#   · 只判违规，不自动改文件；
#   · `--self-test` 在临时合成树里构造正例（allowed include 不误报）+ 负例
#     （core 塞 `__io(` ⇒ C1 红 · fabric include `ch-stream`/`axi4` ⇒ C2 红 ·
#      `.d` 含 `include/noc/` ⇒ C3 红 · chlib include `fabric/` ⇒ C4 红 ·
#      ch-stream include `interconnect/` ⇒ C4 红）⇒ 断言判别力；
#   · 退出码：0 通过 / 1 违规 / 2 用法或环境错误（fail-closed）。
#
# 用法：scripts/verify_interconnect_fabric_boundary.sh [--root DIR] [--self-test]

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
import tempfile

root = pathlib.Path(sys.argv[1]).resolve()
self_test = sys.argv[2] == "1"

def strip_comments(text: str) -> str:
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    text = re.sub(r'//[^\n]*', ' ', text)
    return text

def _rx(seg: str) -> re.Pattern:
    return re.compile(r'(?:^|[<"/])' + re.escape(seg))

CPU_RE = re.compile(r'(?:^|[<"/])cpu/')
CH_CPU_RE = _rx('ch-cpu/')
CH_CACHE_RE = _rx('ch-cache/')
CH_DEV_RE = _rx('ch-dev/')
CH_VERIF_RE = _rx('ch-verif/')
CH_STREAM_RE = _rx('ch-stream/')
AXI4_RE = _rx('axi4/')
NOC_RE = _rx('noc/')
FABRIC_RE = _rx('fabric/')
INTERCONNECT_RE = _rx('interconnect/')
INTERCONNECT_AGG_RE = re.compile(r'(?:^|[<"/])interconnect\.h(?:[">]|$)')

FABRIC_DENY = [
    ("ch-stream", CH_STREAM_RE),
    ("axi4", AXI4_RE),
    ("cpu", CPU_RE),
    ("ch-cpu", CH_CPU_RE),
    ("ch-cache", CH_CACHE_RE),
    ("ch-dev", CH_DEV_RE),
    ("ch-verif", CH_VERIF_RE),
    ("noc", NOC_RE),
]

def _include_lines(code: str):
    for i, line in enumerate(code.splitlines(), 1):
        if "#include" in line:
            yield i, line

def scan_core_helper_only(base: pathlib.Path) -> list[str]:
    violations: list[str] = []
    core = base / "include" / "interconnect" / "core"
    if not core.is_dir():
        return violations
    for f in sorted(core.rglob("*.h")):
        code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
        for i, line in enumerate(code.splitlines(), 1):
            if re.search(r'\b__io\s*\(', line) or re.search(r'public\s+ch::Component', line):
                violations.append(
                    f"C1 {f.relative_to(base)}:{i} core/ 内禁止组件形态：{line.strip()}"
                )
    return violations

def scan_fabric_forward(base: pathlib.Path) -> list[str]:
    violations: list[str] = []
    fab = base / "include" / "interconnect" / "fabric"
    if not fab.is_dir():
        return violations
    for f in sorted(fab.rglob("*")):
        if not f.is_file() or f.suffix not in (".h", ".hpp"):
            continue
        code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
        for i, line in _include_lines(code):
            for name, rx in FABRIC_DENY:
                if rx.search(line):
                    violations.append(
                        f"C2 {f.relative_to(base)}:{i} fabric 违规 include {name}/**：{line.strip()}"
                    )
                    break
    return violations

def _tu_direct_includes(base: pathlib.Path) -> list[str]:
    """该 TU **自身** 直接 include 的头（相对 `include/` 的路径）"""
    tu = base / "tests" / "test_interconnect_fabric.cpp"
    if not tu.is_file():
        return []
    code = strip_comments(tu.read_text(encoding="utf-8", errors="ignore"))
    return re.findall(r'#\s*include\s+"([^"]+)"', code)


def _include_closure(base: pathlib.Path, roots: list[str],
                      skip_prefixes: tuple[str, ...] = ()) -> set[str]:
    """roots 的**传递** include 闭包（相对 `include/` 的路径）。

    ⚠️ `skip_prefixes` 下的头**不计入闭包、也不继续遍历** ⇒ 用于把某一层
    （如 `interconnect/**`）整体排除在豁免之外。
    """
    inc = base / "include"
    seen: set[str] = set()
    stack = list(roots)
    while stack:
        rel = stack.pop()
        if rel in seen or rel.startswith(skip_prefixes):
            continue
        seen.add(rel)
        f = inc / rel
        if not f.is_file():
            continue
        code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
        stack.extend(re.findall(r'#\s*include\s+"([^"]+)"', code))
    return seen


def _exempt_closure(base: pathlib.Path) -> set[str]:
    """C3 的**豁免集** = 该 TU 自身（**非 interconnect 层**）直接 include 的头的传递闭包。

    ⚠️ ** interconnect 层自己 NOT 豁免** —— 否则 fabric 头拉进来的禁止路径会
    被一并豁免 ⇒ C3 对主要威胁模型失效（2026-12-29 变异自证抓到过这个形态）。
    """
    roots = [r for r in _tu_direct_includes(base)
             if not r.startswith("interconnect/")]
    return _include_closure(base, roots, skip_prefixes=("interconnect/",))


def scan_closure(base: pathlib.Path) -> list[str]:
    violations: list[str] = []
    ddir = base / "build" / "tests" / "CMakeFiles" / "test_interconnect_fabric.dir"
    if not ddir.is_dir():
        return violations
    # ⚠️ **豁免 = 该 TU 自身（非 interconnect 层）include 链的传递闭包**
    #   （change `fabric-assembly-layer` 的 A4：「**扫描面只含 `include/**`
    #   （`tests/**` 双跑 include 豁免）**」）：
    #   V6 判据必须把 fabric 与 legacy golden **同 `TEST_CASE` 双跑** ⇒ TU 直接 include
    #   `axi4/**` 两个 golden 头是**设计决定** ⇒ 不得判红。
    #   ⇒ ⇒ **interconnect 层自身不在豁免内** ⇒ fabric 头若（直接/间接）拉入禁止路径
    #   ⇒ **仍红** ⇒ 判别力不缩水。
    exempt = _exempt_closure(base)
    for dep in sorted(ddir.rglob("*.d")):
        text = dep.read_text(encoding="utf-8", errors="ignore")
        # ⚠️ **逐路径**判定（豁免必须按路径粒度 ⇒ 不能对整段文本做正则搜索）
        rels: set[str] = set()
        for path in re.findall(r'[^\s:\\]+\.(?:h|hpp|ipp|inl)', text):
            rel = path
            i = rel.find("include/")
            if i >= 0:
                rel = rel[i + len("include/"):]
            rels.add(rel)
        for rel in sorted(rels):
            if rel in exempt:
                continue
            for name, rx in FABRIC_DENY:
                if rx.search(rel):
                    violations.append(
                        f"C3 {dep.relative_to(base)} .d 闭包含禁止路径 {name}/**"
                    )
                    break
    return violations

def scan_reverse(base: pathlib.Path) -> list[str]:
    violations: list[str] = []
    inc = base / "include"
    if not inc.is_dir():
        return violations
    for f in sorted(inc.rglob("*")):
        if not f.is_file() or f.suffix not in (".h", ".hpp"):
            continue
        rel = f.relative_to(inc)
        if str(rel).startswith("interconnect/fabric/"):
            continue
        code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
        for i, line in _include_lines(code):
            if FABRIC_RE.search(line):
                violations.append(
                    f"C4 {f.relative_to(base)}:{i} 既有库禁止 include fabric/**：{line.strip()}"
                )
    # ch-stream 禁依赖 interconnect/**（含 interconnect.h）
    cs = inc / "ch-stream"
    if cs.is_dir():
        for f in sorted(cs.rglob("*.h")):
            code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
            for i, line in _include_lines(code):
                if INTERCONNECT_RE.search(line) or INTERCONNECT_AGG_RE.search(line):
                    violations.append(
                        f"C4 {f.relative_to(base)}:{i} ch-stream 禁止 include interconnect/**：{line.strip()}"
                    )
    return violations

def all_violations(base: pathlib.Path) -> list[str]:
    return (scan_core_helper_only(base) + scan_fabric_forward(base) +
            scan_closure(base) + scan_reverse(base))

if self_test:
    ok = True
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        # 正例：allowed includes + core 无组件 + ch-stream 独立 ⇒ 全绿
        (tmp / "include" / "interconnect" / "core").mkdir(parents=True)
        (tmp / "include" / "interconnect" / "core" / "ok.h").write_text(
            '#include "interconnect/canonical/mem_mapped.h"\n')
        (tmp / "include" / "interconnect" / "fabric").mkdir(parents=True)
        (tmp / "include" / "interconnect" / "fabric" / "ok.h").write_text(
            '#include "interconnect/core/mem_mapped_core.h"\n'
            '#include "interconnect/proto/axi4_lite/axi4_lite_adapter.h"\n'
            '#include "chlib/stream.h"\n'
            '// include "ch-stream/x.h" 注释不算\n')
        (tmp / "include" / "ch-stream").mkdir(parents=True)
        (tmp / "include" / "ch-stream" / "ok.h").write_text('#include "chlib/stream.h"\n')
        if all_violations(tmp):
            print("SELF-TEST FAIL: 正例被误报:", all_violations(tmp), file=sys.stderr)
            ok = False
        # 负例 1：core 内塞 __io( ⇒ C1 红
        (tmp / "include" / "interconnect" / "core" / "bad.h").write_text(
            'struct Bad { __io(ch_in<ch_bool> rst_n;); };\n')
        if not scan_core_helper_only(tmp):
            print("SELF-TEST FAIL: 负例 C1（core 内塞 __io(）未被抓到", file=sys.stderr)
            ok = False
        (tmp / "include" / "interconnect" / "core" / "bad.h").unlink()
        # 负例 2：fabric include ch-stream/** ⇒ C2 红
        (tmp / "include" / "interconnect" / "fabric" / "bad.h").write_text(
            '#include "ch-stream/ch_stream_mux.h"\n')
        if not scan_fabric_forward(tmp):
            print("SELF-TEST FAIL: 负例 C2（fabric include ch-stream）未被抓到", file=sys.stderr)
            ok = False
        (tmp / "include" / "interconnect" / "fabric" / "bad.h").write_text(
            '#include "axi4/byte_lane.h"\n')
        if not scan_fabric_forward(tmp):
            print("SELF-TEST FAIL: 负例 C2（fabric include axi4）未被抓到", file=sys.stderr)
            ok = False
        (tmp / "include" / "interconnect" / "fabric" / "bad.h").write_text(
            '#include "ch-verif/ch_verif.h"\n')
        if not scan_fabric_forward(tmp):
            print("SELF-TEST FAIL: 负例 C2（fabric include ch-verif）未被抓到", file=sys.stderr)
            ok = False
        (tmp / "include" / "interconnect" / "fabric" / "bad.h").unlink()
        # 负例 3：.d 闭包含 include/noc/ ⇒ C3 红
        dd = tmp / "build" / "tests" / "CMakeFiles" / "test_interconnect_fabric.dir"
        dd.mkdir(parents=True)
        (dd / "test_interconnect_fabric.cpp.o.d").write_text(
            "test.o: src.cpp /repo/include/interconnect/fabric/mem_mapped_fabric.h "
            "/repo/include/noc/route.h\n")
        if not scan_closure(tmp):
            print("SELF-TEST FAIL: 负例 C3（.d 闭包含 include/noc/）未被抓到", file=sys.stderr)
            ok = False
        (dd / "test_interconnect_fabric.cpp.o.d").unlink()
        # 负例 3b：C3 的**豁免不得放行 TU 自身 include 链之外**的禁止路径
        #   （豁免只覆盖 TU 直接 include 的头的传递闭包 ⇒ 链外的禁止路径仍红）
        (tmp / "tests").mkdir(parents=True, exist_ok=True)
        (tmp / "include" / "axi4").mkdir(parents=True, exist_ok=True)
        (tmp / "include" / "axi4" / "byte_lane.h").write_text(
            '#include "chlib/byte_lane_mask.h"\n')
        (tmp / "tests" / "test_interconnect_fabric.cpp").write_text(
            '#include "axi4/byte_lane.h"\n')
        (dd / "test_interconnect_fabric.cpp.o.d").write_text(
            "test.o: src.cpp /repo/include/axi4/byte_lane.h "
            "/repo/include/noc/route.h\n")
        if not scan_closure(tmp):
            print("SELF-TEST FAIL: 负例 C3b（豁免链外的 include/noc/ 未被抓到）", file=sys.stderr)
            ok = False
        # 正例 3c：`.d` 里只有**豁免闭包内**的禁止路径 ⇒ MUST 绿（豁免生效）
        (dd / "test_interconnect_fabric.cpp.o.d").write_text(
            "test.o: src.cpp /repo/include/axi4/byte_lane.h\n")
        if scan_closure(tmp):
            print("SELF-TEST FAIL: 正例 C3c（豁免闭包内的路径被误报）:", scan_closure(tmp),
                  file=sys.stderr)
            ok = False
        (dd / "test_interconnect_fabric.cpp.o.d").unlink()
        (tmp / "tests" / "test_interconnect_fabric.cpp").unlink()
        (tmp / "include" / "axi4" / "byte_lane.h").unlink()
        (tmp / "include" / "axi4").rmdir()
        (tmp / "tests").rmdir()
        # 负例 4：chlib include fabric/** ⇒ C4 红
        (tmp / "include" / "chlib").mkdir(parents=True)
        (tmp / "include" / "chlib" / "bad.h").write_text(
            '#include "interconnect/fabric/mem_mapped_fabric.h"\n')
        if not scan_reverse(tmp):
            print("SELF-TEST FAIL: 负例 C4（既有库 include fabric/**）未被抓到", file=sys.stderr)
            ok = False
        (tmp / "include" / "chlib" / "bad.h").unlink()
        # 负例 5：ch-stream include interconnect/** ⇒ C4 红
        (tmp / "include" / "ch-stream" / "bad.h").write_text(
            '#include "interconnect/core/mem_mapped_core.h"\n')
        if not scan_reverse(tmp):
            print("SELF-TEST FAIL: 负例 C4（ch-stream include interconnect/**）未被抓到", file=sys.stderr)
            ok = False
        (tmp / "include" / "ch-stream" / "bad.h").unlink()
    print("verify_interconnect_fabric_boundary.sh --self-test:", "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)

violations = all_violations(root)
if violations:
    for v in violations:
        print(f"VIOLATION {v}", file=sys.stderr)
    print(f"verify_interconnect_fabric_boundary: {len(violations)} violation(s)", file=sys.stderr)
    sys.exit(1)
print("verify_interconnect_fabric_boundary: OK")
sys.exit(0)
PY
