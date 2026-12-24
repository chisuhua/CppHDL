#!/usr/bin/env bash
# scripts/verify_ch_cpu_no_cpu_dep.sh
#
# 护栏：**ch-cpu（stream-native RV32I）零 `include/cpu` 依赖**（ADR-096 D1）
#
# ## 为什么有条护栏
# ADR-096 D1 的硬口径：`include/ch-cpu/**`、`examples/ch-riscv-mini/**`、
# `tests/test_ch_cpu*.cpp` **零 `#include` / 零链接符号依赖 `include/cpu/**`**
# （含传递闭包）。这条口径是「第二条独立微架构权威」的**存在理由** ——
# 一旦有人为了省事 `#include "cpu/riscv/rv32i_mem_map.h"`，整条线就退化成
# 「旧核套壳」（用户 2026-12-19 的否决理由）。⇒ 必须**常驻**机判。
#
# ## 判据（三条）
#   **C1** 源码侧：剥注释后的 `#include` 行里，路径锚定到**路径边界**的 `cpu/`
#     （`(^|[<"/])cpu/`）⇒ 违规。**必须豁免 `ch-cpu/`** —— 它是合法自有目录
#     （名字里含 `cpu/` 子串 ⇒ 朴素 `grep "cpu/"` 会误报）。
#     扫描面 = `include/ch-cpu/**` ∪ `examples/ch-riscv-mini/**`
#              ∪ `tests/test_ch_cpu*.cpp` ∪ `tests/ch_cpu_tb.h`
#   **C2** 依赖闭包侧：每个 ch-cpu 目标（`test_ch_cpu` / `test_ch_cpu_official_g*` /
#     `tb_ch_riscv_mini`）的编译器 `.d` 依赖闭包 MUST NOT 含 `include/cpu/`
#     （`-I` 间接包含 / 宏展开出来的路径 C1 看不全 ⇒ 用 `.d` 兜底）。
#     `.d` 缺失 ⇒ **不判**（构建未发生；CI 里该 step 在 build 之后）。
#   **C3** `include/ch-cpu/**` 头文件内禁 `using namespace`（ADR-096 D7 R2；
#     剥注释后按词边界匹配）。
#   **C4** `include/ch-cpu/core/**` 不得 include `ch-cpu/riscv/**`，且剥注释/字符串后
#     不得含 RV32I 专有标识或全局常量定义（ADR-097 D1；允许 `Isa::kPcReset`/
#     `Isa::kCauseW`/`trap_cause`/`ChCpuChannelProfile::kOp*`）。
#
# ## 纪律
#   · **只判违规**，不自动改文件；
#   · `--self-test` 在临时合成树里构造**正例**（`#include "ch-cpu/..."` 不误报）
#     + **负例**（`#include "cpu/riscv/rv32i_mem_map.h"` 必红）⇒ 断言判别力；
#   · 退出码：0 通过 / 1 违规 / 2 用法或环境错误（fail-closed）。
#
# 用法：scripts/verify_ch_cpu_no_cpu_dep.sh [--root DIR] [--self-test]

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$REPO_ROOT"
SELF_TEST=0

while [ $# -gt 0 ]; do
    case "$1" in
        --root) ROOT="${2:-}"; shift 2 ;;
        --self-test) SELF_TEST=1; shift ;;
        -h|--help) sed -n '2,35p' "$0"; exit 0 ;;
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

# 锚定到**路径边界**的 cpu/（`ch-cpu/` 里的 `cpu/` 前面是 `-`，不匹配）
CPU_PATH_RE = re.compile(r'(?:^|[<"/])cpu/')
# 剥注释（// 与 /* */）——保守：字符串里的 `//` 罕见，本仓无
def strip_comments(text: str) -> str:
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    text = re.sub(r'//[^\n]*', ' ', text)
    return text

def scan_source_files(base: pathlib.Path) -> list[str]:
    """返回违规描述列表（C1）。"""
    targets: list[pathlib.Path] = []
    for rel in ("include/ch-cpu", "examples/ch-riscv-mini",
                "examples/ch-riscv-soc-common", "examples/ch-riscv-mini-soc"):
        d = base / rel
        if d.is_dir():
            for pat in ("*.h", "*.hpp", "*.cpp", "*.cc"):
                targets.extend(sorted(d.rglob(pat)))
    tdir = base / "tests"
    if tdir.is_dir():
        targets.extend(sorted(tdir.glob("test_ch_cpu*.cpp")))
        extra = tdir / "ch_cpu_tb.h"
        if extra.is_file():
            targets.append(extra)

    violations: list[str] = []
    for f in targets:
        code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
        for i, line in enumerate(code.splitlines(), 1):
            if "#include" not in line:
                continue
            if CPU_PATH_RE.search(line):
                violations.append(
                    f"C1 {f.relative_to(base)}:{i} 违规 #include 了 include/cpu/**：{line.strip()}"
                )
    return violations

def scan_no_using_namespace(base: pathlib.Path) -> list[str]:
    """C3（ADR-096 D7 R2）：include/ch-cpu/** 头文件内禁 `using namespace`。"""
    violations: list[str] = []
    d = base / "include" / "ch-cpu"
    if d.is_dir():
        for f in sorted(d.rglob("*.h")):
            code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
            for i, line in enumerate(code.splitlines(), 1):
                if re.search(r"\busing\s+namespace\b", line):
                    violations.append(
                        f"C3 {f.relative_to(base)}:{i} 头文件内禁止 using namespace：{line.strip()}"
                    )
    return violations

def strip_comments_and_strings(text: str) -> str:
    """Comments + string/char literals removed (for C4 identifier scan)."""
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    text = re.sub(r'//[^\n]*', ' ', text)
    text = re.sub(r'"(?:\\.|[^"\\])*"', '""', text)
    text = re.sub(r"'(?:\\.|[^'\\])*'", "''", text)
    return text

CORE_FORBIDDEN = [
    (r"\b(?:Rv32i|rv32i)[A-Za-z0-9_]*\b", "RV32I 标识"),
    (r"\bChCpu(?:Decoder|Alu|Csr)\b", "RV32I 组件名"),
    (r"\bkAlu[A-Za-z0-9_]*\b", "RV32I ALU 常量"),
    (r"\bkCsr[A-Za-z0-9_]*\b", "RV32I CSR 常量"),
    (r"\bkCause(?:Illegal|Breakpoint|EcallM)\b", "RV32I 原因码常量"),
    (r"\bkMtvecReset[A-Za-z0-9_]*\b", "RV32I mtvec 常量"),
    (r"\bkToHostAddr\b", "RV32I tohost 常量"),
    (r"\bkMstatusReset\b", "RV32I mstatus 常量"),
    (r"(?<!Isa::)\bkPcReset\b", "全局 kPcReset 定义（应经 Isa::kPcReset trait）"),
    (r"\bkChCpuOp[A-Za-z0-9_]*\b", "全局 kChCpuOp* 定义（应经 ChCpuChannelProfile::kOp*）"),
]

def scan_core_isa_independence(base: pathlib.Path) -> list[str]:
    """C4（ADR-097 D1）：core/** 不得依赖 riscv/**，不得含 RV32I 专有标识/全局常量定义。
    允许：Isa::kPcReset / Isa::kCauseW / trap_cause / ChCpuChannelProfile::kOp*。"""
    violations: list[str] = []
    d = base / "include" / "ch-cpu" / "core"
    if not d.is_dir():
        return violations
    for f in sorted(d.rglob("*.h")):
        raw = f.read_text(encoding="utf-8", errors="ignore")
        # include lines checked before stripping (need raw include path text)
        for i, line in enumerate(raw.splitlines(), 1):
            if "#include" in line and re.search(r'[<"](?:ch-cpu/)?riscv/', line):
                violations.append(
                    f"C4 {f.relative_to(base)}:{i} core 头不得 include ch-cpu/riscv/**：{line.strip()}")
        code = strip_comments_and_strings(raw)
        for i, line in enumerate(code.splitlines(), 1):
            for pat, desc in CORE_FORBIDDEN:
                if re.search(pat, line):
                    violations.append(
                        f"C4 {f.relative_to(base)}:{i} core 含{desc}：{line.strip()}")
    return violations

def scan_depfiles(base: pathlib.Path) -> list[str]:
    """C2：`.d` 依赖闭包不含 include/cpu/**（`.d` 不存在 ⇒ 跳过）。"""
    violations: list[str] = []
    build = base / "build"
    if not build.is_dir():
        return violations
    for d in build.rglob("*.d"):
        name = d.name.lower()
        # 只挑 ch-cpu 相关目标的 .d（按目标名/源文件名）
        if not any(k in name for k in ("test_ch_cpu", "tb_ch_riscv_mini",
                                       "test_ch_riscv_soc_protocols", "tb_ch_riscv_mini_soc")):
            continue
        raw = d.read_text(encoding="utf-8", errors="ignore")
        for token in raw.split():
            if CPU_PATH_RE.search(token) and "ch-cpu" not in token:
                violations.append(f"C2 {d.relative_to(base)} 依赖闭包含 include/cpu/**：{token}")
                break
    return violations

if self_test:
    import tempfile
    ok = True
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-cpu").mkdir(parents=True)
        (tmp / "include" / "ch-cpu" / "a.h").write_text(
            '#include "ch-cpu/b.h"\n')
        (tmp / "include" / "ch-cpu" / "b.h").write_text(
            '// #include "cpu/riscv/rv32i_mem_map.h"\n'  # 注释里的不算
            'int x;\n')
        v = scan_source_files(tmp)
        if v:
            print("SELF-TEST FAIL: 正例（ch-cpu 合法 include + 注释里的 cpu/）被误报:", v,
                  file=sys.stderr)
            ok = False
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-cpu").mkdir(parents=True)
        (tmp / "include" / "ch-cpu" / "bad.h").write_text(
            '#include "cpu/riscv/rv32i_mem_map.h"\n')
        v = scan_source_files(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（真 include cpu/）未被抓到", file=sys.stderr)
            ok = False
    # 负例 1b：ch-riscv mini SoC 新目录里 include cpu/ ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "examples" / "ch-riscv-mini-soc").mkdir(parents=True)
        (tmp / "examples" / "ch-riscv-mini-soc" / "bad.h").write_text(
            '#include "cpu/riscv/rv32i_mem_map.h"\n')
        v = scan_source_files(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（examples/ch-riscv-mini-soc include cpu/）未被抓到",
                  file=sys.stderr)
            ok = False
    # 负例 2：tests/test_ch_cpu.cpp 里 include <cpu/foo.h>
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "tests").mkdir(parents=True)
        (tmp / "tests" / "test_ch_cpu.cpp").write_text(
            '#include <cpu/riscv/rv32i_asm_encode.h>\n')
        v = scan_source_files(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（tests/test_ch_cpu.cpp include <cpu/...>）未被抓到",
                  file=sys.stderr)
            ok = False
    # 负例 3：include/ch-cpu 头文件里 using namespace
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-cpu").mkdir(parents=True)
        (tmp / "include" / "ch-cpu" / "u.h").write_text(
            'namespace ch::ch_cpu {\nusing namespace ch::core;\n}\n')
        v = scan_no_using_namespace(tmp)
        if not v:
            print("SELF-TEST FAIL: 负例（include/ch-cpu 头 using namespace）未被抓到",
                  file=sys.stderr)
            ok = False
    # C4 正例：契约标识符（Isa::kPcReset / kCauseW / trap_cause / CH channel profile）不误报
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-cpu" / "core").mkdir(parents=True)
        (tmp / "include" / "ch-cpu" / "core" / "good.h").write_text(
            '// rv32i mention in comment is stripped\n'
            'namespace ch::ch_cpu {\n'
            'struct X { unsigned w = Isa::kCauseW; constexpr auto r = Isa::kPcReset; };\n'
            'inline void f() { auto x = trap_cause; auto y = ChCpuChannelProfile::kOpGet; }\n'
            '}\n')
        v = scan_core_isa_independence(tmp)
        if v:
            print("SELF-TEST FAIL: C4 正例（契约标识符）被误报:", v, file=sys.stderr)
            ok = False
    # C4 负例：core 内混入 RV32I 专有标识/组件名/全局常量定义
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-cpu" / "core").mkdir(parents=True)
        (tmp / "include" / "ch-cpu" / "core" / "bad.h").write_text(
            'namespace ch::ch_cpu {\n'
            'struct Rv32iIsa {}; int kCsrMepc; class ChCpuDecoder {};\n'
            'inline constexpr unsigned kPcReset = 0x80000000u;\n'
            'inline constexpr unsigned kChCpuOpGet = 0;\n'
            '}\n')
        v = scan_core_isa_independence(tmp)
        if len(v) < 4:
            print("SELF-TEST FAIL: C4 负例（kCsrMepc/Rv32iIsa/ChCpuDecoder/全局常量）未被全部抓到:",
                  v, file=sys.stderr)
            ok = False
    # C4 负例：core 头 include ch-cpu/riscv/**
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        (tmp / "include" / "ch-cpu" / "core").mkdir(parents=True)
        (tmp / "include" / "ch-cpu" / "core" / "bad_inc.h").write_text(
            '#include "ch-cpu/riscv/rv32i_isa.h"\n')
        v = scan_core_isa_independence(tmp)
        if not v:
            print("SELF-TEST FAIL: C4 负例（core include ch-cpu/riscv/**）未被抓到",
                  file=sys.stderr)
            ok = False
    print("verify_ch_cpu_no_cpu_dep.sh --self-test:", "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)

violations = (scan_source_files(root) + scan_depfiles(root) +
              scan_no_using_namespace(root) + scan_core_isa_independence(root))
if violations:
    for v in violations:
        print(f"VIOLATION {v}", file=sys.stderr)
    print(f"verify_ch_cpu_no_cpu_dep: {len(violations)} violation(s)", file=sys.stderr)
    sys.exit(1)
print("verify_ch_cpu_no_cpu_dep: OK")
sys.exit(0)
PY
