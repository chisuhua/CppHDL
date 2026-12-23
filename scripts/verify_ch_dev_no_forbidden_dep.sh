#!/usr/bin/env bash
# scripts/verify_ch_dev_no_forbidden_dep.sh
#
# 护栏：**ch-dev（片上从端设备库）零禁止依赖**（ADR-099 D4 / D7 ⑥）
#
# ## 为什么有条护栏
# ADR-099 D4 的硬口径：`include/ch-dev/**`（及 `tests/test_ch_dev*.cpp` /
# `tests/compile_fail/ch_dev_*.cpp`）**只可依赖**
#   `include/interconnect/canonical/**` · `include/interconnect/window_desc.h` ·
#   `include/core/**` · `include/chlib/**` · `include/bundle/**` · `include/utils/**`；
# **MUST NOT** include `cpu/**` · `ch-cpu/**` · `ch-cache/**` · `axi4/**` ·
# `interconnect/proto/**` · `include/interconnect.h` 聚合头（含传递闭包）。
# 反向同守（对称两条）：`include/ch-cpu/**` 与 `include/ch-cache/**` MUST NOT include
# `ch-dev/**`（反向扫描只扫这两个目录，不误伤装配层同时 include 两者）。
#
# ## 判据（三条）
#   **C1** 源码侧正向：剥注释后的 `#include` 行里，路径锚定到**路径边界**的
#     `cpu/`（豁免 `ch-cpu/`）· `ch-cpu/` · `ch-cache/` · `axi4/` ·
#     `interconnect/proto/` · `interconnect.h` ⇒ 违规。
#     扫描面 = `include/ch-dev/**` ∪ `tests/test_ch_dev*.cpp`
#              ∪ `tests/compile_fail/ch_dev_*.cpp`
#   **C2** 源码侧反向：`include/ch-cpu/**` 与 `include/ch-cache/**` 剥注释后
#     `#include` 不得命中 `ch-dev/`。
#   **C3** 依赖闭包侧：ch-dev 目标（`test_ch_dev`）的编译器 `.d` 依赖闭包
#     MUST NOT 含 `include/cpu/` · `include/ch-cpu/` · `include/ch-cache/` ·
#     `include/axi4/` · `include/interconnect/proto/` · `include/interconnect.h`
#     （`-I` 间接包含 / 宏展开出来的路径 C1 看不全 ⇒ `.d` 兜底）。
#     `.d` 缺失 ⇒ **不判**（构建未发生；CI 里该 step 在 build 之后）。
#
# ## 纪律
#   · **只判违规**，不自动改文件；
#   · `--self-test` 在临时合成树里构造**正例**（ch-dev include canonical / core 不误报 ·
#     注释里的 `ch-cache/` 不算 · 装配层同时 include ch-dev 与 ch-cpu/ch-cache 不误报）+
#     **负例**（ch-dev include ch-cache / ch-cpu / cpu/ / axi4/ / proto / interconnect.h ⇒ 必红 ·
#     ch-cpu include ch-dev ⇒ 必红 · ch-cache include ch-dev ⇒ 必红 ·
#     `.d` 闭包含 include/axi4/ ⇒ 必红）⇒ 断言判别力；
#   · 退出码：0 通过 / 1 违规 / 2 用法或环境错误（fail-closed）。
#
# 用法：scripts/verify_ch_dev_no_forbidden_dep.sh [--root DIR] [--self-test]

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$REPO_ROOT"
SELF_TEST=0

while [ $# -gt 0 ]; do
    case "$1" in
        --root) ROOT="${2:-}"; shift 2 ;;
        --self-test) SELF_TEST=1; shift ;;
        -h|--help) sed -n '2,44p' "$0"; exit 0 ;;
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

# 锚定到**路径边界**的禁止目录/头（`ch-cpu/` 里的 `cpu/` 前是 `-` ⇒ CPU_PATH_RE 不匹配）
CPU_PATH_RE = re.compile(r'(?:^|[<"/])cpu/')
CH_CPU_PATH_RE = re.compile(r'(?:^|[<"/])ch-cpu/')
CH_CACHE_PATH_RE = re.compile(r'(?:^|[<"/])ch-cache/')
AXI4_PATH_RE = re.compile(r'(?:^|[<"/])axi4/')
PROTO_PATH_RE = re.compile(r'interconnect/proto/')
INTERCONNECT_AGG_RE = re.compile(r'(?:^|[<"/])interconnect\.h(?:[">]|$)')
CH_DEV_PATH_RE = re.compile(r'(?:^|[<"/])ch-dev/')


def strip_comments(text: str) -> str:
    """剥注释（// 与 /* */）——保守：字符串里的 `//` 罕见，本仓无。"""
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    text = re.sub(r'//[^\n]*', ' ', text)
    return text


def ch_dev_targets(base: pathlib.Path) -> list[pathlib.Path]:
    """C1 扫描面：include/ch-dev/** ∪ tests/test_ch_dev*.cpp ∪ compile_fail/ch_dev_*.cpp。"""
    targets: list[pathlib.Path] = []
    d = base / "include" / "ch-dev"
    if d.is_dir():
        for pat in ("*.h", "*.hpp", "*.tpp", "*.inc", "*.cpp", "*.cc"):
            targets.extend(sorted(d.rglob(pat)))
    tdir = base / "tests"
    if tdir.is_dir():
        targets.extend(sorted(tdir.glob("test_ch_dev*.cpp")))
        cf = tdir / "compile_fail"
        if cf.is_dir():
            targets.extend(sorted(cf.glob("ch_dev_*.cpp")))
    return targets


def scan_forward(base: pathlib.Path) -> list[str]:
    """C1：ch-dev 侧禁止 include cpu/ · ch-cpu/ · ch-cache/ · axi4/ · proto · interconnect.h。"""
    violations: list[str] = []
    for f in ch_dev_targets(base):
        code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
        for i, line in enumerate(code.splitlines(), 1):
            if "#include" not in line:
                continue
            for rx, lbl in (
                (CPU_PATH_RE, "include/cpu/**"),
                (CH_CPU_PATH_RE, "include/ch-cpu/**"),
                (CH_CACHE_PATH_RE, "include/ch-cache/**"),
                (AXI4_PATH_RE, "include/axi4/**"),
                (PROTO_PATH_RE, "interconnect/proto/**"),
                (INTERCONNECT_AGG_RE, "interconnect.h 聚合头"),
            ):
                if rx.search(line):
                    violations.append(
                        f"C1 {f.relative_to(base)}:{i} 违规 #include 了 {lbl}：{line.strip()}"
                    )
    return violations


def scan_reverse(base: pathlib.Path) -> list[str]:
    """C2：include/ch-cpu/** 与 include/ch-cache/** 不得 include ch-dev/**。"""
    violations: list[str] = []
    for sub in ("ch-cpu", "ch-cache"):
        d = base / "include" / sub
        if not d.is_dir():
            continue
        for f in sorted(d.rglob("*")):
            if f.suffix not in (".h", ".hpp", ".tpp", ".inc", ".cpp", ".cc"):
                continue
            code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
            for i, line in enumerate(code.splitlines(), 1):
                if "#include" in line and CH_DEV_PATH_RE.search(line):
                    violations.append(
                        f"C2 {f.relative_to(base)}:{i} 违规 #include 了 ch-dev/**：{line.strip()}"
                    )
    return violations


def scan_depfiles(base: pathlib.Path) -> list[str]:
    """C3：ch-dev 目标的 `.d` 依赖闭包不含禁止路径（`.d` 不存在 ⇒ 跳过）。"""
    violations: list[str] = []
    build = base / "build"
    if not build.is_dir():
        return violations
    for d in build.rglob("*.d"):
        name = d.name.lower()
        if "test_ch_dev" not in name and "ch_dev" not in name:
            continue
        raw = d.read_text(encoding="utf-8", errors="ignore")
        for token in raw.split():
            if ("/include/cpu/" in token or "/include/ch-cpu/" in token or
                    "/include/ch-cache/" in token or "/include/axi4/" in token or
                    "/include/interconnect/proto/" in token or
                    "/include/interconnect.h" in token):
                violations.append(
                    f"C3 {d.relative_to(base)} 依赖闭包含禁止路径：{token}"
                )
                break
    return violations


if self_test:
    import tempfile
    ok = True
    # 正例 1：ch-dev 合法依赖（canonical / window_desc / core）+ 注释里的 ch-cache/ 不算
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-dev").mkdir(parents=True)
        (tmp / "include" / "ch-dev" / "a.h").write_text(
            '#include "interconnect/canonical/fields.h"\n'
            '#include "interconnect/window_desc.h"\n'
            '#include "core/bool.h"\n'
            '// #include "ch-cache/ch_stream_d_cache.h"\n')
        v = scan_forward(tmp)
        if v:
            print("SELF-TEST FAIL: C1 正例（合法依赖 / 注释里的 ch-cache/）被误报:", v, file=sys.stderr)
            ok = False
    # 正例 2：装配层同时 include ch-dev 与 ch-cpu/ch-cache ⇒ 不误报
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-dev").mkdir(parents=True)
        (tmp / "include" / "ch-cpu").mkdir(parents=True)
        (tmp / "include" / "ch-cache").mkdir(parents=True)
        (tmp / "examples" / "soc").mkdir(parents=True)
        (tmp / "examples" / "soc" / "top.h").write_text(
            '#include "ch-dev/ch_mem_mapped_ram_slave.h"\n'
            '#include "ch-cpu/ch_fetch_unit.h"\n'
            '#include "ch-cache/ch_stream_d_cache.h"\n')
        v = scan_forward(tmp) + scan_reverse(tmp)
        if v:
            print("SELF-TEST FAIL: 正例（SoC 同时 include 三者）被误报:", v, file=sys.stderr)
            ok = False
    # 负例 1：ch-dev include ch-cache ⇒ C1 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-dev").mkdir(parents=True)
        (tmp / "include" / "ch-dev" / "bad_cache.h").write_text(
            '#include "ch-cache/ch_stream_d_cache.h"\n')
        v = scan_forward(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（ch-dev include ch-cache）未被抓到", file=sys.stderr)
            ok = False
    # 负例 2：ch-dev include ch-cpu ⇒ C1 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-dev").mkdir(parents=True)
        (tmp / "include" / "ch-dev" / "bad_cpu.h").write_text(
            '#include "ch-cpu/ch_fetch_unit.h"\n')
        v = scan_forward(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（ch-dev include ch-cpu）未被抓到", file=sys.stderr)
            ok = False
    # 负例 3：ch-dev include axi4/** ⇒ C1 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-dev").mkdir(parents=True)
        (tmp / "include" / "ch-dev" / "bad_axi4.h").write_text(
            '#include "axi4/byte_lane.h"\n')
        v = scan_forward(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（ch-dev include axi4/）未被抓到", file=sys.stderr)
            ok = False
    # 负例 4：ch-dev include cpu/** / interconnect/proto/** / interconnect.h ⇒ C1 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-dev").mkdir(parents=True)
        (tmp / "include" / "ch-dev" / "bad2.h").write_text(
            '#include "cpu/cache/d_cache_sync.h"\n'
            '#include "interconnect/proto/apb/apb_adapter.h"\n'
            '#include "interconnect.h"\n')
        v = scan_forward(tmp)
        if len(v) < 3:
            print("SELF-TEST FAIL: 负例（cpu/ · proto · interconnect.h）未被全部抓到:",
                  v, file=sys.stderr)
            ok = False
    # 负例 5：ch-cpu include ch-dev ⇒ C2 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-cpu").mkdir(parents=True)
        (tmp / "include" / "ch-cpu" / "bad.h").write_text(
            '#include "ch-dev/ch_mem_mapped_ram_slave.h"\n')
        v = scan_reverse(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（ch-cpu include ch-dev）未被抓到", file=sys.stderr)
            ok = False
    # 负例 6：ch-cache include ch-dev ⇒ C2 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-cache").mkdir(parents=True)
        (tmp / "include" / "ch-cache" / "bad.h").write_text(
            '#include "ch-dev/ch_mem_mapped_reg_block.h"\n')
        v = scan_reverse(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（ch-cache include ch-dev）未被抓到", file=sys.stderr)
            ok = False
    # 负例 7：.d 依赖闭包含 include/axi4/ ⇒ C3 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "build" / "tests" / "CMakeFiles" / "test_ch_dev.dir").mkdir(parents=True)
        (tmp / "build" / "tests" / "CMakeFiles" / "test_ch_dev.dir" /
         "test_ch_dev.cpp.o.d").write_text(
            "test.o: src.cpp /repo/include/ch-dev/ch_mem_mapped_ram_slave.h "
            "/repo/include/axi4/byte_lane.h\n")
        v = scan_depfiles(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（.d 闭包含 include/axi4/）未被抓到", file=sys.stderr)
            ok = False
    print("verify_ch_dev_no_forbidden_dep.sh --self-test:", "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)

violations = scan_forward(root) + scan_reverse(root) + scan_depfiles(root)
if violations:
    for v in violations:
        print(f"VIOLATION {v}", file=sys.stderr)
    print(f"verify_ch_dev_no_forbidden_dep: {len(violations)} violation(s)", file=sys.stderr)
    sys.exit(1)
print("verify_ch_dev_no_forbidden_dep: OK")
sys.exit(0)
PY
