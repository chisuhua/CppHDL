#!/usr/bin/env bash
# scripts/verify_ch_stream_no_forbidden_dep.sh
#
# 护栏：**ch-stream（stream 视图层）零禁止依赖 + 行为调用白名单**（ADR-100 D2 / D5 / V1）
#
# ## 为什么有条护栏
# ADR-100 D5 表 1（denylist-primary）：`include/ch-stream/**`（及 `tests/test_ch_stream*.cpp` /
# `tests/compile_fail/ch_stream_*.cpp`）**MUST NOT** include
#   `axi4/` · `interconnect/`（含 `interconnect.h`）· `cpu/` · `ch-cpu/` · `ch-cache/` · `ch-dev/`。
# 表 2（反向同守）：`chlib/**` · `core/**` · `bundle/**` · `utils/**` · `ast/**` · `lnode/**` ·
#   `ch-cache/**` · `ch-cpu/**` · `ch-dev/**` · `axi4/**` · `interconnect/**` · `cpu/**`
#   MUST NOT include `ch-stream/**`。
# ADR-100 D2 ②（零算法的主约束）：剥注释后，本库对 `chlib` 的**行为调用符号只允许**
#   `stream_mux` ⇒ 显式禁止 `stream_fork` / `stream_demux` / `stream_arbiter` /
#   `stream_mux_with_select` / `mux<`（直接算法符号）与就地归约。
#
# ## 判据（四条）
#   **C1** 源码侧正向：剥注释后的 `#include` 行里，路径锚定到**路径边界**的
#     `cpu/`（豁免 `ch-cpu/`）· `ch-cpu/` · `ch-cache/` · `axi4/` · `interconnect/` ·
#     `interconnect.h` · `ch-dev/` ⇒ 违规。
#     扫描面 = `include/ch-stream/**` ∪ `tests/test_ch_stream*.cpp`
#              ∪ `tests/compile_fail/ch_stream_*.cpp`
#   **C2** 源码侧反向：表 2 所列库（`chlib` · `core` · `bundle` · `utils` · `ast` · `lnode` ·
#     `ch-cache` · `ch-cpu` · `ch-dev` · `axi4` · `interconnect` · `cpu`）剥注释后
#     `#include` 不得命中 `ch-stream/`。
#   **C3** 依赖闭包侧：ch-stream 目标（`test_ch_stream_mux`）的编译器 `.d` 依赖闭包
#     MUST NOT 含 `include/cpu/` · `include/ch-cpu/` · `include/ch-cache/` ·
#     `include/axi4/` · `include/interconnect/` · `include/ch-dev/`
#     （`-I` 间接包含 / 宏展开出来的路径 C1 看不全 ⇒ `.d` 兜底）。
#     `.d` 缺失 ⇒ **不判**（构建未发生；CI 里该 step 在 build 之后）。
#   **C4** 行为调用白名单：剥注释后，`include/ch-stream/**` 里不得出现
#     `stream_fork` / `stream_demux` / `stream_arbiter` / `stream_mux_with_select` /
#     `\bmux\s*<`（直接算法符号）⇒ 违规。
#
# ## 纪律
#   · **只判违规**，不自动改文件；
#   · `--self-test` 在临时合成树里构造**正例**（ch-stream include core/chlib 不误报 ·
#     注释里的 `axi4/` 不算 · 只调 `stream_mux` 不误报）+ **负例**（ch-stream include
#     ch-cache / ch-cpu / cpu/ / axi4/ / interconnect/ / ch-dev/ ⇒ 必红 ·
#     chlib include ch-stream ⇒ 必红 · `.d` 闭包含 include/axi4/ ⇒ 必红 ·
#     调 `stream_demux` / `mux<` ⇒ C4 必红）⇒ 断言判别力；
#   · 退出码：0 通过 / 1 违规 / 2 用法或环境错误（fail-closed）。
#
# 用法：scripts/verify_ch_stream_no_forbidden_dep.sh [--root DIR] [--self-test]

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$REPO_ROOT"
SELF_TEST=0

while [ $# -gt 0 ]; do
    case "$1" in
        --root) ROOT="${2:-}"; shift 2 ;;
        --self-test) SELF_TEST=1; shift ;;
        -h|--help) sed -n '2,48p' "$0"; exit 0 ;;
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
INTERCONNECT_PATH_RE = re.compile(r'(?:^|[<"/])interconnect/')
INTERCONNECT_AGG_RE = re.compile(r'(?:^|[<"/])interconnect\.h(?:[">]|$)')
CH_DEV_PATH_RE = re.compile(r'(?:^|[<"/])ch-dev/')
CH_STREAM_PATH_RE = re.compile(r'(?:^|[<"/])ch-stream/')

# C4：行为调用白名单（直接算法符号）
FORBIDDEN_CALL_RE = re.compile(
    r'\b(?:stream_fork|stream_demux|stream_arbiter|stream_mux_with_select)\b'
    r'|(?<![A-Za-z0-9_])mux\s*<'
)


def strip_comments(text: str) -> str:
    """剥注释（// 与 /* */）——保守：字符串里的 `//` 罕见，本仓无。"""
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    text = re.sub(r'//[^\n]*', ' ', text)
    return text


def ch_stream_targets(base: pathlib.Path) -> list[pathlib.Path]:
    """C1 扫描面：include/ch-stream/** ∪ tests/test_ch_stream*.cpp ∪ compile_fail/ch_stream_*.cpp。"""
    targets: list[pathlib.Path] = []
    d = base / "include" / "ch-stream"
    if d.is_dir():
        for pat in ("*.h", "*.hpp", "*.tpp", "*.inc", "*.cpp", "*.cc"):
            targets.extend(sorted(d.rglob(pat)))
    tdir = base / "tests"
    if tdir.is_dir():
        targets.extend(sorted(tdir.glob("test_ch_stream*.cpp")))
        cf = tdir / "compile_fail"
        if cf.is_dir():
            targets.extend(sorted(cf.glob("ch_stream_*.cpp")))
    return targets


def scan_forward(base: pathlib.Path) -> list[str]:
    """C1：ch-stream 侧禁止 include cpu/ · ch-cpu/ · ch-cache/ · axi4/ · interconnect/ · ch-dev/。"""
    violations: list[str] = []
    for f in ch_stream_targets(base):
        code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
        for i, line in enumerate(code.splitlines(), 1):
            if "#include" not in line:
                continue
            for rx, lbl in (
                (CPU_PATH_RE, "include/cpu/**"),
                (CH_CPU_PATH_RE, "include/ch-cpu/**"),
                (CH_CACHE_PATH_RE, "include/ch-cache/**"),
                (AXI4_PATH_RE, "include/axi4/**"),
                (INTERCONNECT_PATH_RE, "include/interconnect/**"),
                (INTERCONNECT_AGG_RE, "interconnect.h 聚合头"),
                (CH_DEV_PATH_RE, "include/ch-dev/**"),
            ):
                if rx.search(line):
                    violations.append(
                        f"C1 {f.relative_to(base)}:{i} 违规 #include 了 {lbl}：{line.strip()}"
                    )
    return violations


def scan_reverse(base: pathlib.Path) -> list[str]:
    """C2：表 2 所列库不得 include ch-stream/**。"""
    violations: list[str] = []
    for sub in ("chlib", "core", "bundle", "utils", "ast", "lnode",
                "ch-cache", "ch-cpu", "ch-dev", "axi4", "interconnect", "cpu"):
        d = base / "include" / sub
        if not d.is_dir():
            continue
        for f in sorted(d.rglob("*")):
            if f.suffix not in (".h", ".hpp", ".tpp", ".inc", ".cpp", ".cc"):
                continue
            code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
            for i, line in enumerate(code.splitlines(), 1):
                if "#include" in line and CH_STREAM_PATH_RE.search(line):
                    violations.append(
                        f"C2 {f.relative_to(base)}:{i} 违规 #include 了 ch-stream/**：{line.strip()}"
                    )
    return violations


def scan_depfiles(base: pathlib.Path) -> list[str]:
    """C3：ch-stream 目标的 `.d` 依赖闭包不含禁止路径（`.d` 不存在 ⇒ 跳过）。"""
    violations: list[str] = []
    build = base / "build"
    if not build.is_dir():
        return violations
    for d in build.rglob("*.d"):
        name = d.name.lower()
        if "test_ch_stream" not in name and "ch_stream" not in name:
            continue
        raw = d.read_text(encoding="utf-8", errors="ignore")
        for token in raw.split():
            if ("/include/cpu/" in token or "/include/ch-cpu/" in token or
                    "/include/ch-cache/" in token or "/include/axi4/" in token or
                    "/include/interconnect/" in token or "/include/ch-dev/" in token):
                violations.append(
                    f"C3 {d.relative_to(base)} 依赖闭包含禁止路径：{token}"
                )
                break
    return violations


def scan_call_whitelist(base: pathlib.Path) -> list[str]:
    """C4：行为调用白名单 —— 只允许 `stream_mux`，禁直接算法符号。"""
    violations: list[str] = []
    d = base / "include" / "ch-stream"
    if not d.is_dir():
        return violations
    for f in sorted(d.rglob("*")):
        if f.suffix not in (".h", ".hpp", ".tpp", ".inc", ".cpp", ".cc"):
            continue
        code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
        for i, line in enumerate(code.splitlines(), 1):
            m = FORBIDDEN_CALL_RE.search(line)
            if m:
                violations.append(
                    f"C4 {f.relative_to(base)}:{i} 违规直接算法符号 `{m.group(0)}`：{line.strip()}"
                )
    return violations


if self_test:
    import tempfile
    ok = True
    # 正例 1：ch-stream 合法依赖（core / chlib）+ 注释里的 axi4/ 不算 + 只调 stream_mux
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-stream").mkdir(parents=True)
        (tmp / "include" / "ch-stream" / "a.h").write_text(
            '#include "ch.hpp"\n'
            '#include "chlib/stream.h"\n'
            '#include "core/bool.h"\n'
            '// #include "axi4/byte_lane.h"\n'
            'auto m = chlib::stream_mux<4, ch_uint<8>>(inputs, sel);\n')
        v = scan_forward(tmp) + scan_call_whitelist(tmp)
        if v:
            print("SELF-TEST FAIL: C1/C4 正例（合法依赖 / 注释里的 axi4/ / 只调 stream_mux）被误报:", v, file=sys.stderr)
            ok = False
    # 负例 1：ch-stream include ch-cache ⇒ C1 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-stream").mkdir(parents=True)
        (tmp / "include" / "ch-stream" / "bad_cache.h").write_text(
            '#include "ch-cache/ch_stream_d_cache.h"\n')
        v = scan_forward(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（ch-stream include ch-cache）未被抓到", file=sys.stderr)
            ok = False
    # 负例 2：ch-stream include ch-cpu ⇒ C1 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-stream").mkdir(parents=True)
        (tmp / "include" / "ch-stream" / "bad_cpu.h").write_text(
            '#include "ch-cpu/ch_fetch_unit.h"\n')
        v = scan_forward(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（ch-stream include ch-cpu）未被抓到", file=sys.stderr)
            ok = False
    # 负例 3：ch-stream include axi4/ ⇒ C1 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-stream").mkdir(parents=True)
        (tmp / "include" / "ch-stream" / "bad_axi4.h").write_text(
            '#include "axi4/byte_lane.h"\n')
        v = scan_forward(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（ch-stream include axi4/）未被抓到", file=sys.stderr)
            ok = False
    # 负例 4：ch-stream include cpu/** / interconnect/** / interconnect.h / ch-dev/** ⇒ C1 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-stream").mkdir(parents=True)
        (tmp / "include" / "ch-stream" / "bad2.h").write_text(
            '#include "cpu/cache/d_cache_sync.h"\n'
            '#include "interconnect/proto/apb/apb_adapter.h"\n'
            '#include "interconnect.h"\n'
            '#include "ch-dev/ch_mem_mapped_ram_slave.h"\n')
        v = scan_forward(tmp)
        if len(v) < 4:
            print("SELF-TEST FAIL: 负例（cpu/ · interconnect/ · interconnect.h · ch-dev/）未被全部抓到:",
                  v, file=sys.stderr)
            ok = False
    # 负例 5：chlib include ch-stream ⇒ C2 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "chlib").mkdir(parents=True)
        (tmp / "include" / "chlib" / "bad.h").write_text(
            '#include "ch-stream/ch_stream_mux.h"\n')
        v = scan_reverse(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（chlib include ch-stream）未被抓到", file=sys.stderr)
            ok = False
    # 负例 6：.d 依赖闭包含 include/axi4/ ⇒ C3 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "build" / "tests" / "CMakeFiles" / "test_ch_stream_mux.dir").mkdir(parents=True)
        (tmp / "build" / "tests" / "CMakeFiles" / "test_ch_stream_mux.dir" /
         "test_ch_stream_mux.cpp.o.d").write_text(
            "test.o: src.cpp /repo/include/ch-stream/ch_stream_mux.h "
            "/repo/include/axi4/byte_lane.h\n")
        v = scan_depfiles(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（.d 闭包含 include/axi4/）未被抓到", file=sys.stderr)
            ok = False
    # 负例 7：调 stream_demux / mux< ⇒ C4 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-stream").mkdir(parents=True)
        (tmp / "include" / "ch-stream" / "bad_call.h").write_text(
            'auto a = chlib::stream_demux<4, ch_uint<8>>(x, sel);\n'
            'auto b = mux<4>(payloads, sel);\n')
        v = scan_call_whitelist(tmp)
        if len(v) < 2:
            print("SELF-TEST FAIL: 负例（stream_demux / mux<）未被全部抓到:", v, file=sys.stderr)
            ok = False
    print("verify_ch_stream_no_forbidden_dep.sh --self-test:", "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)

violations = scan_forward(root) + scan_reverse(root) + scan_depfiles(root) + scan_call_whitelist(root)
if violations:
    for v in violations:
        print(f"VIOLATION {v}", file=sys.stderr)
    print(f"verify_ch_stream_no_forbidden_dep: {len(violations)} violation(s)", file=sys.stderr)
    sys.exit(1)
print("verify_ch_stream_no_forbidden_dep: OK")
sys.exit(0)
PY
