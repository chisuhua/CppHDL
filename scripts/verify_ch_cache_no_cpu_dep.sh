#!/usr/bin/env bash
# scripts/verify_ch_cache_no_cpu_dep.sh
#
# 护栏：**ch-cache（stream-native cache）零禁止依赖**（ADR-098 D1）
#
# ## 为什么有条护栏
# ADR-098 D1 的硬口径：`include/ch-cache/**`（及 `tests/test_ch_cache*.cpp` /
# `tests/compile_fail/ch_cache_*.cpp`）**只可依赖**
#   `include/interconnect/canonical/**` · `include/interconnect/window_desc.h` ·
#   `include/core/**` · `include/chlib/**` · `include/bundle/**` · `include/utils/**`；
# **MUST NOT** include `cpu/**` · `ch-cpu/**` · `interconnect/proto/**` ·
# `include/interconnect.h` 聚合头（含传递闭包）。
# 旧 `include/cpu/cache/**` 已冻结 ⇒ 一旦有人 include 它，新 cache 立刻退化成
# 「旧 cache 套壳」；反向同守：`include/ch-cpu/**` MUST NOT include `ch-cache/**`
# （反向扫描**只**扫 `include/ch-cpu/**`，不误伤 SoC / 示例同时 include 两者）。
#
# ## 判据（三条）
#   **C1** 源码侧正向：剥注释后的 `#include` 行里，路径锚定到**路径边界**的
#     `cpu/`（`(^|[<"/])cpu/`，豁免 `ch-cpu/`）· `ch-cpu/` ·
#     `interconnect/proto/` · `interconnect.h` ⇒ 违规。
#     扫描面 = `include/ch-cache/**` ∪ `tests/test_ch_cache*.cpp`
#              ∪ `tests/compile_fail/ch_cache_*.cpp`
#   **C2** 源码侧反向：`include/ch-cpu/**` 剥注释后 `#include` 不得命中 `ch-cache/`。
#   **C3** 依赖闭包侧：ch-cache 目标（`test_ch_cache`）的编译器 `.d` 依赖闭包
#     MUST NOT 含 `include/cpu/` · `include/ch-cpu/` · `include/interconnect/proto/` ·
#     `include/interconnect.h`（`-I` 间接包含 / 宏展开出来的路径 C1 看不全 ⇒ `.d` 兜底）。
#     `.d` 缺失 ⇒ **不判**（构建未发生；CI 里该 step 在 build 之后）。
#
# ## 纪律
#   · **只判违规**，不自动改文件；
#   · `--self-test` 在临时合成树里构造**正例**（ch-cache include canonical / core 不误报 ·
#     注释里的 `cpu/` 不算 · SoC 同时 include 两者不误报）+
#     **负例**（ch-cache include ch-cpu / cpu/ / proto / interconnect.h ⇒ 必红 ·
#     ch-cpu include ch-cache ⇒ 必红 · `.d` 闭包含 include/cpu/ ⇒ 必红）⇒ 断言判别力；
#   · 退出码：0 通过 / 1 违规 / 2 用法或环境错误（fail-closed）。
#
# 用法：scripts/verify_ch_cache_no_cpu_dep.sh [--root DIR] [--self-test]

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$REPO_ROOT"
SELF_TEST=0

while [ $# -gt 0 ]; do
    case "$1" in
        --root) ROOT="${2:-}"; shift 2 ;;
        --self-test) SELF_TEST=1; shift ;;
        -h|--help) sed -n '2,42p' "$0"; exit 0 ;;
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

# 锚定到**路径边界**的禁止目录/头（`ch-cpu/` 里的 `cpu/` 前是 `-` ⇒ `CPU_PATH_RE` 不匹配）
CPU_PATH_RE = re.compile(r'(?:^|[<"/])cpu/')
CH_CPU_PATH_RE = re.compile(r'(?:^|[<"/])ch-cpu/')
PROTO_PATH_RE = re.compile(r'interconnect/proto/')
INTERCONNECT_AGG_RE = re.compile(r'(?:^|[<"/])interconnect\.h(?:[">]|$)')
CH_CACHE_PATH_RE = re.compile(r'(?:^|[<"/])ch-cache/')


def strip_comments(text: str) -> str:
    """剥注释（// 与 /* */）——保守：字符串里的 `//` 罕见，本仓无。"""
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    text = re.sub(r'//[^\n]*', ' ', text)
    return text


def ch_cache_targets(base: pathlib.Path) -> list[pathlib.Path]:
    """C1 扫描面：include/ch-cache/** ∪ tests/test_ch_cache*.cpp ∪ compile_fail/ch_cache_*.cpp。"""
    targets: list[pathlib.Path] = []
    d = base / "include" / "ch-cache"
    if d.is_dir():
        for pat in ("*.h", "*.hpp", "*.tpp", "*.inc", "*.cpp", "*.cc"):
            targets.extend(sorted(d.rglob(pat)))
    tdir = base / "tests"
    if tdir.is_dir():
        targets.extend(sorted(tdir.glob("test_ch_cache*.cpp")))
        cf = tdir / "compile_fail"
        if cf.is_dir():
            targets.extend(sorted(cf.glob("ch_cache_*.cpp")))
    return targets


def scan_forward(base: pathlib.Path) -> list[str]:
    """C1：ch-cache 侧禁止 include cpu/ · ch-cpu/ · interconnect/proto/ · interconnect.h。"""
    violations: list[str] = []
    for f in ch_cache_targets(base):
        code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
        for i, line in enumerate(code.splitlines(), 1):
            if "#include" not in line:
                continue
            if CPU_PATH_RE.search(line):
                violations.append(
                    f"C1 {f.relative_to(base)}:{i} 违规 #include 了 include/cpu/**：{line.strip()}"
                )
            if CH_CPU_PATH_RE.search(line):
                violations.append(
                    f"C1 {f.relative_to(base)}:{i} 违规 #include 了 include/ch-cpu/**：{line.strip()}"
                )
            if PROTO_PATH_RE.search(line):
                violations.append(
                    f"C1 {f.relative_to(base)}:{i} 违规 #include 了 interconnect/proto/**：{line.strip()}"
                )
            if INTERCONNECT_AGG_RE.search(line):
                violations.append(
                    f"C1 {f.relative_to(base)}:{i} 违规 #include 了 interconnect.h 聚合头：{line.strip()}"
                )
    return violations


def scan_reverse(base: pathlib.Path) -> list[str]:
    """C2：include/ch-cpu/** 不得 include ch-cache/**（反向扫描只扫 include/ch-cpu/**）。"""
    violations: list[str] = []
    d = base / "include" / "ch-cpu"
    if d.is_dir():
        for f in sorted(d.rglob("*")):
            if f.suffix not in (".h", ".hpp", ".tpp", ".inc", ".cpp", ".cc"):
                continue
            code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
            for i, line in enumerate(code.splitlines(), 1):
                if "#include" in line and CH_CACHE_PATH_RE.search(line):
                    violations.append(
                        f"C2 {f.relative_to(base)}:{i} 违规 #include 了 ch-cache/**：{line.strip()}"
                    )
    return violations


def scan_depfiles(base: pathlib.Path) -> list[str]:
    """C3：ch-cache 目标的 `.d` 依赖闭包不含禁止路径（`.d` 不存在 ⇒ 跳过）。"""
    violations: list[str] = []
    build = base / "build"
    if not build.is_dir():
        return violations
    for d in build.rglob("*.d"):
        name = d.name.lower()
        if "test_ch_cache" not in name and "ch_cache" not in name:
            continue
        raw = d.read_text(encoding="utf-8", errors="ignore")
        for token in raw.split():
            # 只看仓内 include/（系统头如 bits/cpu-set.h 不算）
            if "/include/cpu/" in token or "/include/ch-cpu/" in token or \
               "/include/interconnect/proto/" in token or "/include/interconnect.h" in token:
                violations.append(
                    f"C3 {d.relative_to(base)} 依赖闭包含禁止路径：{token}"
                )
                break
    return violations


if self_test:
    import tempfile
    ok = True
    # 正例 1：ch-cache 合法依赖（canonical / window_desc / core）+ 注释里的 cpu/ 不算
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-cache").mkdir(parents=True)
        (tmp / "include" / "ch-cache" / "a.h").write_text(
            '#include "interconnect/canonical/fields.h"\n'
            '#include "interconnect/window_desc.h"\n'
            '#include "core/bool.h"\n'
            '// #include "cpu/cache/d_cache_sync.h"\n')
        v = scan_forward(tmp)
        if v:
            print("SELF-TEST FAIL: C1 正例（合法依赖 / 注释里的 cpu/）被误报:", v, file=sys.stderr)
            ok = False
    # 正例 2：SoC 同时 include ch-cache 与 ch-cpu ⇒ 不误报（反向扫描只扫 include/ch-cpu/**）
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-cache").mkdir(parents=True)
        (tmp / "include" / "ch-cpu").mkdir(parents=True)
        (tmp / "examples" / "soc").mkdir(parents=True)
        (tmp / "examples" / "soc" / "top.h").write_text(
            '#include "ch-cache/ch_stream_d_cache.h"\n'
            '#include "ch-cpu/ch_fetch_unit.h"\n')
        v = scan_forward(tmp) + scan_reverse(tmp)
        if v:
            print("SELF-TEST FAIL: 正例（SoC 同时 include 两者）被误报:", v, file=sys.stderr)
            ok = False
    # 负例 1：ch-cache include ch-cpu ⇒ C1 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-cache").mkdir(parents=True)
        (tmp / "include" / "ch-cache" / "bad.h").write_text(
            '#include "ch-cpu/ch_fetch_unit.h"\n')
        v = scan_forward(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（ch-cache include ch-cpu）未被抓到", file=sys.stderr)
            ok = False
    # 负例 2：ch-cache include cpu/** / interconnect/proto/** / interconnect.h ⇒ C1 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-cache").mkdir(parents=True)
        (tmp / "include" / "ch-cache" / "bad2.h").write_text(
            '#include "cpu/cache/d_cache_sync.h"\n'
            '#include "interconnect/proto/apb/apb_adapter.h"\n'
            '#include "interconnect.h"\n')
        v = scan_forward(tmp)
        if len(v) < 3:
            print("SELF-TEST FAIL: 负例（cpu/ · proto · interconnect.h）未被全部抓到:",
                  v, file=sys.stderr)
            ok = False
    # 负例 3：ch-cpu include ch-cache ⇒ C2 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-cpu").mkdir(parents=True)
        (tmp / "include" / "ch-cpu" / "bad.h").write_text(
            '#include "ch-cache/ch_stream_d_cache.h"\n')
        v = scan_reverse(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（ch-cpu include ch-cache）未被抓到", file=sys.stderr)
            ok = False
    # 负例 4：.d 依赖闭包含 include/cpu/ ⇒ C3 红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "build" / "tests" / "CMakeFiles" / "test_ch_cache.dir").mkdir(parents=True)
        (tmp / "build" / "tests" / "CMakeFiles" / "test_ch_cache.dir" /
         "test_ch_cache.cpp.o.d").write_text(
            "test.o: src.cpp /repo/include/ch-cache/ch_stream_d_cache.h "
            "/repo/include/cpu/cache/d_cache_sync.h\n")
        v = scan_depfiles(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（.d 闭包含 include/cpu/）未被抓到", file=sys.stderr)
            ok = False
    print("verify_ch_cache_no_cpu_dep.sh --self-test:", "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)

violations = scan_forward(root) + scan_reverse(root) + scan_depfiles(root)
if violations:
    for v in violations:
        print(f"VIOLATION {v}", file=sys.stderr)
    print(f"verify_ch_cache_no_cpu_dep: {len(violations)} violation(s)", file=sys.stderr)
    sys.exit(1)
print("verify_ch_cache_no_cpu_dep: OK")
sys.exit(0)
PY
