#!/usr/bin/env bash
# scripts/verify_ch_verif_no_forbidden_dep.sh
#
# 护栏：**ch-verif（测试流量库）依赖边界**（ADR-104 · 契约详文 §7 · V10）
#
# ## 为什么有这条护栏
# `include/ch-verif/**` 是**测试侧激励设施**，不是硬件 IP 库 ⇒ 不得依赖任何
# 硬件子系统（cpu / ch-cpu / ch-cache / ch-dev / axi4 / noc / proto / fabric /
# core）⇒ ⇒ 正向**白名单**（不是黑名单：白名单外项目内路径一律违规）。
#
# ## 判据（三条）
#   **C1** 库源码正向白名单：**只扫 `include/ch-verif/**`**（测试 `.cpp` 不纳入）。
#     剥注释后每条**项目内** `#include "..."` MUST 命中白名单前缀
#     （`interconnect/canonical/` · `core/` · `utils/` · `ch-verif/`）或精确文件
#     （`interconnect/window_desc.h` · `simulator.h`）；禁 `..` 穿越；
#     **标准库头 `#include <...>` 一律豁免**（`<vector>` / `<stdexcept>` / …）。
#   **C2** 生产面反向禁令：`include/**`（除 `include/ch-verif/` 自身）+ `src/**`
#     剥注释后 MUST NOT include `ch-verif/`。
#   **C3** 纯库 `.d` 闭包：专设纯库编译目标 `ch_verif_pure_lib` 的 `.d`
#     （**按构建目录路径段 `CMakeFiles/ch_verif_pure_lib.dir/` 精确匹配**，
#     不是按 `.d` 文件名子串 ⇒ 避免误扫别的目标）MUST NOT 含
#     `include/{cpu,ch-cpu,ch-cache,ch-dev,axi4,noc}/` ·
#     `include/interconnect/{proto,fabric,core}/` · `include/interconnect.h`。
#     `.d` 缺失 ⇒ 不判（构建未发生；CI 的 C3 step 在 build 之后并断言 `.d` 非空）。
#
# ## 纪律
#   · 只判违规，不自动改文件；
#   · `--self-test` 在临时合成树里构造正例（库头合法标准库头不误报 ·
#     examples 测试同时 include ch-verif 与 ch-dev/ch-cache 不误报 ·
#     `.d` 含 `ast/`/`jit/`/`window_desc.h` 不误报）+ 负例（C1 白名单外项目路径 ·
#     C1 `..` 穿越 · C2 生产面反向 include · C3 `.d` 闭包含禁项）⇒ 断言判别力；
#   · 退出码：0 通过 / 1 违规 / 2 用法或环境错误（fail-closed）。
#
# 用法：scripts/verify_ch_verif_no_forbidden_dep.sh [--root DIR] [--self-test]

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$REPO_ROOT"
SELF_TEST=0

while [ $# -gt 0 ]; do
    case "$1" in
        --root) ROOT="${2:-}"; shift 2 ;;
        --self-test) SELF_TEST=1; shift ;;
        -h|--help) sed -n '2,43p' "$0"; exit 0 ;;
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

CODE_SUFFIXES = (".h", ".hpp", ".tpp", ".inc", ".cpp", ".cc")

ALLOWED_PREFIXES = (
    "interconnect/canonical/",
    "core/",
    "utils/",
    "ch-verif/",
)
ALLOWED_EXACT = {
    "interconnect/window_desc.h",
    "simulator.h",
}

INCLUDE_QUOTE_RE = re.compile(r'^\s*#\s*include\s*"([^"]+)"')
INCLUDE_ANY_RE = re.compile(r'^\s*#\s*include\s*[<"]')
CH_VERIF_RX = re.compile(r'(?:^|[<"/])ch-verif/')

TARGET_SEG = "/CMakeFiles/ch_verif_pure_lib.dir/"
DEP_FORBIDDEN = (
    "/include/cpu/",
    "/include/ch-cpu/",
    "/include/ch-cache/",
    "/include/ch-dev/",
    "/include/axi4/",
    "/include/noc/",
    "/include/interconnect/proto/",
    "/include/interconnect/fabric/",
    "/include/interconnect/core/",
    "/include/interconnect.h",
)


def strip_comments(text: str) -> str:
    """剥注释（// 与 /* */）—— 保守：本仓无带 `//` 的字符串字面量。"""
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    text = re.sub(r'//[^\n]*', ' ', text)
    return text


def scan_forward(base: pathlib.Path) -> list[str]:
    """C1：include/ch-verif/** 的项目内 #include 必须命中正向白名单。"""
    violations: list[str] = []
    d = base / "include" / "ch-verif"
    if not d.is_dir():
        return violations
    for f in sorted(d.rglob("*")):
        if not f.is_file() or f.suffix not in CODE_SUFFIXES:
            continue
        rel = f.relative_to(base).as_posix()
        code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
        for i, line in enumerate(code.splitlines(), 1):
            if not INCLUDE_ANY_RE.match(line):
                continue
            m = INCLUDE_QUOTE_RE.match(line)
            if not m:
                # 标准库 / 系统头 `#include <...>` ⇒ 一律豁免
                continue
            path = m.group(1).strip()
            if ".." in path:
                violations.append(
                    f"C1 {rel}:{i} 禁止 .. 穿越：{line.strip()}"
                )
                continue
            allowed = path in ALLOWED_EXACT or any(
                path.startswith(prefix) for prefix in ALLOWED_PREFIXES
            )
            if not allowed:
                violations.append(
                    f"C1 {rel}:{i} #include 命中正向白名单之外的项目内路径：{line.strip()}"
                )
    return violations


def scan_reverse(base: pathlib.Path) -> list[str]:
    """C2：生产面（include/** 除 ch-verif + src/**）不得 include ch-verif/。"""
    violations: list[str] = []
    for top in ("include", "src"):
        t = base / top
        if not t.is_dir():
            continue
        for f in sorted(t.rglob("*")):
            if not f.is_file() or f.suffix not in CODE_SUFFIXES:
                continue
            rel = f.relative_to(base).as_posix()
            if rel.startswith("include/ch-verif/"):
                continue
            code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
            for i, line in enumerate(code.splitlines(), 1):
                if "#include" in line and CH_VERIF_RX.search(line):
                    violations.append(
                        f"C2 {rel}:{i} 生产面违规 #include 了 ch-verif/**：{line.strip()}"
                    )
    return violations


def pure_lib_depfiles(base: pathlib.Path) -> list[pathlib.Path]:
    build = base / "build"
    if not build.is_dir():
        return []
    out: list[pathlib.Path] = []
    for dep in sorted(build.rglob("*.d")):
        if TARGET_SEG in dep.as_posix():
            out.append(dep)
    return out


def scan_depfiles(base: pathlib.Path) -> list[str]:
    """C3：纯库目标 ch_verif_pure_lib 的 `.d` 闭包不得含禁止路径。"""
    violations: list[str] = []
    for dep in pure_lib_depfiles(base):
        raw = dep.read_text(encoding="utf-8", errors="ignore")
        for token in raw.split():
            tok = token.replace("\\", "/")
            for bad in DEP_FORBIDDEN:
                if bad in tok:
                    violations.append(
                        f"C3 {dep.relative_to(base)} 依赖闭包含禁止路径 {bad}：{tok}"
                    )
                    break
    return violations


if self_test:
    import tempfile
    ok = True

    def issue(msg):
        global ok
        print("SELF-TEST FAIL: " + msg, file=sys.stderr)
        ok = False

    # 正例 1：库头合法依赖 + 标准库头不误报 + 注释里的禁止路径不算
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-verif").mkdir(parents=True)
        (tmp / "include" / "ch-verif" / "a.h").write_text(
            '#include <vector>\n'
            '#include <stdexcept>\n'
            '#include <cstdint>\n'
            '#include "interconnect/canonical/mem_mapped.h"\n'
            '#include "interconnect/window_desc.h"\n'
            '#include "core/bool.h"\n'
            '#include "utils/logger.h"\n'
            '#include "ch-verif/ch_verif.h"\n'
            '#include "simulator.h"\n'
            '// #include "interconnect/core/mem_mapped_core.h"\n')
        v = scan_forward(tmp)
        if v:
            issue("正例（合法白名单 / 标准库头 / 注释）被误报: %s" % v)

    # 正例 2：examples 测试 harness 同时 include ch-verif 与 ch-dev / ch-cache 不误报
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-verif").mkdir(parents=True)
        (tmp / "include" / "ch-dev").mkdir(parents=True)
        (tmp / "include" / "ch-cache").mkdir(parents=True)
        (tmp / "include" / "ch-dev" / "ok.h").write_text('#include "core/bool.h"\n')
        (tmp / "examples" / "soc" / "tests").mkdir(parents=True)
        (tmp / "examples" / "soc" / "tests" / "test_ch_verif_soc.cpp").write_text(
            '#include "ch-verif/ch_verif.h"\n'
            '#include "ch-dev/ch_mem_mapped_ram_slave.h"\n'
            '#include "ch-cache/ch_stream_d_cache.h"\n')
        v = scan_forward(tmp) + scan_reverse(tmp)
        if v:
            issue("正例（examples 测试同时 include 三库）被误报: %s" % v)

    # 负例 1：C1 白名单外的项目内目录 ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-verif").mkdir(parents=True)
        (tmp / "include" / "ch-verif" / "bad.h").write_text(
            '#include "interconnect/core/mem_mapped_core.h"\n')
        if not scan_forward(tmp):
            issue("负例 C1（interconnect/core/）未被抓到")
    # 负例 2：C1 `..` 穿越 ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-verif").mkdir(parents=True)
        (tmp / "include" / "ch-verif" / "bad.h").write_text(
            '#include "../cpu/cache.h"\n')
        if not scan_forward(tmp):
            issue("负例 C1（.. 穿越）未被抓到")
    # 负例 3：C2 生产库反向 include ch-verif ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-cpu").mkdir(parents=True)
        (tmp / "include" / "ch-cpu" / "bad.h").write_text(
            '#include "ch-verif/ch_verif.h"\n')
        if not scan_reverse(tmp):
            issue("负例 C2（include/ch-cpu include ch-verif）未被抓到")
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "src").mkdir(parents=True)
        (tmp / "src" / "bad.cpp").write_text('#include "ch-verif/ch_verif.h"\n')
        if not scan_reverse(tmp):
            issue("负例 C2（src include ch-verif）未被抓到")
    # 负例 4：C3 `.d` 闭包含 include/ch-dev/ ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        dd = tmp / "build" / "tests" / "CMakeFiles" / "ch_verif_pure_lib.dir"
        dd.mkdir(parents=True)
        (dd / "ch_verif_pure_lib_tu.cpp.o.d").write_text(
            "tu.o: src.cpp /repo/include/ch-verif/ch_verif.h "
            "/repo/include/ch-dev/ch_mem_mapped_ram_slave.h\n")
        if not scan_depfiles(tmp):
            issue("负例 C3（.d 闭包含 include/ch-dev/）未被抓到")
    # 正例 3：C3 `.d` 只含 ast/jit/window_desc ⇒ 不误报；
    #         别的 target 目录里的同名 .d 不得被扫（按路径段精确匹配）
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        dd = tmp / "build" / "tests" / "CMakeFiles" / "ch_verif_pure_lib.dir"
        dd.mkdir(parents=True)
        (dd / "ch_verif_pure_lib_tu.cpp.o.d").write_text(
            "tu.o: src.cpp /repo/include/ch-verif/ch_verif.h "
            "/repo/include/ast/x.h /repo/include/jit/y.h "
            "/repo/include/interconnect/window_desc.h\n")
        other = tmp / "build" / "tests" / "CMakeFiles" / "other_target.dir"
        other.mkdir(parents=True)
        (other / "test_ch_verif_pure_lib_extra.cpp.o.d").write_text(
            "tu2.o: src2.cpp /repo/include/cpu/cache.h\n")
        v = scan_depfiles(tmp)
        if v:
            issue("正例 C3（合法 .d 闭包 / 别的 target 目录）被误报: %s" % v)

    print("verify_ch_verif_no_forbidden_dep.sh --self-test:",
          "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)

violations = scan_forward(root) + scan_reverse(root) + scan_depfiles(root)
if violations:
    for v in violations:
        print(f"VIOLATION {v}", file=sys.stderr)
    print(f"verify_ch_verif_no_forbidden_dep: {len(violations)} violation(s)",
          file=sys.stderr)
    sys.exit(1)
print("verify_ch_verif_no_forbidden_dep: OK")
sys.exit(0)
PY
