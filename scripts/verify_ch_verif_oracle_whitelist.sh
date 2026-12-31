#!/usr/bin/env bash
# scripts/verify_ch_verif_oracle_whitelist.sh
#
# 护栏：**期望来源 / 观测点双白名单 + 库内无业务魔数**（ADR-104 · 契约详文 §5/§7 ·
# improvement V6/V9）
#
# ## 判据（四条）
#   **① 登记注释集**：`tests/test_ch_verif_*.cpp` 与
#     `examples/**/tests/test_ch_verif_*.cpp` 里每个测试块
#     （`TEST_CASE(` / `TEST_CASE_METHOD(` / `DUAL_BACKEND_TEST_PAIR(` /
#     `DUAL_BACKEND_TEST(`）内 MUST 各至少含 1 条：
#       `// @expect-source: hand-derived | preloaded-pattern | protocol-invariant`
#       `// @observe: <DUT 观测端口名>`
#   **② 期望赋值右值禁 `get_port_value(`**：剥注释后，赋值给「期望命名」变量
#     （标识符以 `exp` / `oracle` 开头）的右值 MUST NOT 含 `get_port_value(`。
#     （观测值赋给 `actual` 等不判 —— 观测本身是允许的；禁的是把 BFM 自己驱动的
#      `ch_in` 读回当期望。）
#   **③ 业务魔数（库内无业务语义）**：只扫 `include/ch-verif/**` 剥注释后：
#     · 十六进制 ≥ 16 位地址字面量（`0x` 后 ≥ 4 个 hex 数字）
#     · 黑名单符号 `ch_dev` / `RamSlave` / `RegBlock`（含 `ch-dev/` 路径）
#     · 硬件形态符号 `__io(` / `ch_reg<` / `ch_mem<` / `ch_module<` /
#       `public ch::Component`
#   **⑤ 库内词法禁项（ADR-105 V3② / V8③ / V12①）**：只扫 `include/ch-verif/**`：
#     · include 类（**只剥注释、保留字符串**）禁命中 `ch-stream/` · `bundle/` · `ch-cpu/`
#     · 符号类（剥注释与字符串）禁 `.select` 成员访问 ·
#       禁 `ChCpu` / `PacketChannelPayload` / `ChStreamMux` / `ChCpuMemBridge` / `RamSlave`
#     · RNG 类 禁 `<random>` / `mt19937` / `uniform_int_distribution` / `std::rand` /
#       词边界 `rand\s*\(`
#     · AXI-Lite 类 禁词边界
#       `\b(awvalid|awready|wvalid|wready|bvalid|bready|arvalid|arready)\b` / `axi4_lite`
#     · 测试侧 codec 支持头 禁 `ch_verif_stream_codec`（文件名与导出符号）
#     ⇒ 每条各有 `--self-test` 投毒负例（缺宿主 = 判据空转 = 恒绿 ⇒ 禁）。
#   **④ 扫描面逃逸防线（依赖触发 · ADR-105 D6）**：扫描面 = ① `tests/**/test_ch_verif_*.cpp`
#     （**递归** ⇒ 含 `tests/odr/` 的 ODR 双 TU 链接判据）+ ② `examples/**/tests/test_ch_verif_*.cpp`
#     （**不**引入 `test_*_scenario.cpp` 新命名族、**不**按文件名全量判红
#      —— 那会把无关存量 examples 测试整批误红）；改为**依赖触发**：
#     凡**含 Catch2 用例宏**、但**不在 ①② 之内**的 `.cpp`
#     （豁免 `tests/compile_fail/**` · `tests/ch_verif_pure_lib_tu.cpp`），若其代码
#     （**只剥注释、保留字符串** —— 引号 include 的路径是字符串字面量）出现
#     ch-verif 依赖（`ch-verif/` · `ch_verif` · `ch::ch_verif`）⇒ **报红**
#     （ch-verif 测试逃出扫描面 ⇒ 期望/观测登记与魔数判据对它**完全失效**）。
#     ⇒ **豁免 ≠ 免检**：豁免文件**必须含 0 个** Catch2 用例宏
#       （防把测试用例藏进豁免文件）。
#     ⇒ **不含** ch-verif 依赖的普通 examples 测试 **一律绿**（防误杀存量）。
#
# ## 纪律
#   · 只判违规，不自动改文件；
#   · `--self-test` 在临时合成树里构造正例（合法 `0`/`SW`/`DW` 常量 + 完整
#     登记注释集 + `DUAL_BACKEND_TEST_PAIR` 体内标记 + 非期望变量赋
#     `get_port_value(` + **无 ch-verif 依赖的普通 examples 测试**）与负例
#     （缺 `@expect-source:` / 缺 `@observe:` / 期望赋值右值含 `get_port_value(` /
#     注入 `0x8000_1234` / 注入 `ch_dev` 符号 / 注入 `__io(` /
#     **ch-verif 测试逃出扫描面**）⇒ 断言判别力；
#   · 退出码：0 通过 / 1 违规 / 2 用法或环境错误（fail-closed）。
#
# 用法：scripts/verify_ch_verif_oracle_whitelist.sh [--root DIR] [--self-test]

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$REPO_ROOT"
SELF_TEST=0

while [ $# -gt 0 ]; do
    case "$1" in
        --root) ROOT="${2:-}"; shift 2 ;;
        --self-test) SELF_TEST=1; shift ;;
        -h|--help) sed -n '2,39p' "$0"; exit 0 ;;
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

ALLOWED_EXPECT_SOURCES = {"hand-derived", "preloaded-pattern", "protocol-invariant"}

MACRO_RE = re.compile(
    r'\b(TEST_CASE_METHOD|TEST_CASE|DUAL_BACKEND_TEST_PAIR|DUAL_BACKEND_TEST)\s*\('
)
EXPECT_MARK_RE = re.compile(r'//\s*@expect-source:\s*([A-Za-z0-9_-]+)')
OBSERVE_MARK_RE = re.compile(r'//\s*@observe:\s*(\S[^\n]*)')
EXPECT_NAME_RE = re.compile(r'^(?:exp|oracle)[A-Za-z0-9_]*$', re.I)
ASSIGN_RE = re.compile(
    r'(?<![=!<>+\-*/%&|^])\b([A-Za-z_]\w*)\s*=(?!=)([^;{}]*);', re.S
)
HEX_LITERAL_RE = re.compile(r'\b0[xX]([0-9A-Fa-f_]+)')
BLACKLIST_SYM_RE = re.compile(r'\b(?:ch_dev|RamSlave|RegBlock)\b|ch-dev/')
FORBIDDEN_FORM_RE = re.compile(
    r'\b__io\s*\(|\bch_reg\s*<|\bch_mem\s*<|\bch_module\s*<|public\s+ch::Component'
)
# ④ 逃逸防线：ch-verif 依赖的**代码**特征（剥注释与字符串后匹配）
CH_VERIF_DEP_RE = re.compile(r'ch-verif/|ch_verif|ch::ch_verif')
# ⑤ 库内词法禁项（不同判定面用不同剥法）
#   include 类：**只剥注释、保留字符串**（引号 include 路径是字符串字面量）
LEX_INCLUDE_FORBIDDEN_RE = re.compile(r'(?:ch-stream/|bundle/|ch-cpu/)')
#   符号类 / RNG / AXI-Lite / codec：剥注释**与**字符串
LEX_SYMBOL_FORBIDDEN_RE = re.compile(
    r'(?:\.|->)\s*select\b'
    r'|\b(?:ChCpu\w*|PacketChannelPayload|ChStreamMux|ChCpuMemBridge|RamSlave)\b')
LEX_RNG_FORBIDDEN_RE = re.compile(
    r'<random>|\bmt19937\b|\buniform_int_distribution\b|std::rand\b|\brand\s*\(')
LEX_AXILITE_FORBIDDEN_RE = re.compile(
    r'\b(?:awvalid|awready|wvalid|wready|bvalid|bready|arvalid|arready)\b|axi4_lite')
LEX_CODEC_FORBIDDEN_RE = re.compile(r'ch_verif_stream_codec')
# 候选逃逸文件 = 含 Catch2 用例宏的 `.cpp`
CATCH2_MACRO_RE = re.compile(
    r'\b(TEST_CASE_METHOD|TEST_CASE|DUAL_BACKEND_TEST_PAIR|DUAL_BACKEND_TEST)\s*\('
)
# ④ 的豁免集（**非测试用例源**）：精确前缀 + 精确路径
ESCAPE_EXEMPT_PREFIX = ("tests/compile_fail/",)
ESCAPE_EXEMPT_EXACT = ("tests/ch_verif_pure_lib_tu.cpp",)


def is_escape_exempt(rel: str) -> bool:
    """④ 豁免判定（rel = 仓库相对 POSIX 路径）。"""
    return rel.startswith(ESCAPE_EXEMPT_PREFIX) or rel in ESCAPE_EXEMPT_EXACT


def blank_comments_and_strings(text: str) -> str:
    """把注释与字符串/字符字面量内容替换成空格（**保持原偏移**，便于回看注释标记）。"""
    out = list(text)
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c == '/' and i + 1 < n and text[i + 1] == '/':
            j = i
            while j < n and text[j] != '\n':
                out[j] = ' '
                j += 1
            i = j
        elif c == '/' and i + 1 < n and text[i + 1] == '*':
            j = i
            while j < n and not (text[j] == '*' and j + 1 < n and text[j + 1] == '/'):
                if text[j] != '\n':
                    out[j] = ' '
                j += 1
            if j < n:
                out[j] = ' '
                out[j + 1] = ' '
                j += 2
            i = j
        elif c in ('"', "'"):
            quote = c
            j = i + 1
            while j < n:
                if text[j] == '\\' and j + 1 < n:
                    out[j] = ' '
                    out[j + 1] = ' '
                    j += 2
                    continue
                if text[j] == quote:
                    break
                if text[j] != '\n':
                    out[j] = ' '
                j += 1
            i = j + 1 if j < n else j
        else:
            i += 1
    return ''.join(out)


def strip_comments(text: str) -> str:
    """只剥注释（保留字符串），用于期望赋值 / 魔数判据。"""
    text = re.sub(r'/\*.*?\*/', lambda m: '\n' * m.group(0).count('\n'),
                  text, flags=re.S)
    text = re.sub(r'//[^\n]*', '', text)
    return text


def test_files(base: pathlib.Path) -> list[pathlib.Path]:
    """① `tests/**/test_ch_verif_*.cpp`（**递归** ⇒ 含 `tests/odr/` 的 ODR 双 TU
    链接判据）+ ② `examples/**/tests/test_ch_verif_*.cpp`。

    ⚠️ ① **递归**是**收紧**（把此前落在扫描面外的 ODR 判据纳入登记检查）
       —— 两个 ODR TU 均已带 `@expect-source:` / `@observe:` 标记。
    """
    files: list[pathlib.Path] = []
    tdir = base / "tests"
    if tdir.is_dir():
        files.extend(sorted(tdir.rglob("test_ch_verif_*.cpp")))
    edir = base / "examples"
    if edir.is_dir():
        for f in sorted(edir.rglob("test_ch_verif_*.cpp")):
            if f.parent.name == "tests":
                files.append(f)
    return files


def match_balanced(s: str, open_idx: int, open_ch: str, close_ch: str) -> int:
    depth = 0
    j = open_idx
    while j < len(s):
        if s[j] == open_ch:
            depth += 1
        elif s[j] == close_ch:
            depth -= 1
            if depth == 0:
                return j
        j += 1
    return -1


def test_blocks(raw: str):
    """返回 [(kind, start, end_exclusive)]（[start,end) 覆盖整个测试块）。"""
    clean = blank_comments_and_strings(raw)
    blocks = []
    for m in MACRO_RE.finditer(clean):
        kind = m.group(1)
        paren_open = clean.find('(', m.start())
        if paren_open < 0:
            continue
        close_paren = match_balanced(clean, paren_open, '(', ')')
        if close_paren < 0:
            continue
        if kind in ("TEST_CASE", "TEST_CASE_METHOD"):
            brace_open = clean.find('{', close_paren + 1)
            if brace_open < 0:
                continue
            brace_close = match_balanced(clean, brace_open, '{', '}')
            if brace_close < 0:
                continue
            end = brace_close + 1
        else:
            end = close_paren + 1
        blocks.append((kind, m.start(), end))
    return blocks


def scan_markers(base: pathlib.Path) -> list[str]:
    violations: list[str] = []
    for f in test_files(base):
        rel = f.relative_to(base).as_posix()
        raw = f.read_text(encoding="utf-8", errors="ignore")
        blocks = test_blocks(raw)
        for kind, start, end in blocks:
            region = raw[start:end]
            label = f"{rel}:{raw.count(chr(10), 0, start) + 1}"
            exp_marks = EXPECT_MARK_RE.findall(region)
            if not exp_marks:
                violations.append(
                    f"① {label} {kind} 缺少 `// @expect-source:` 标记"
                )
            for val in exp_marks:
                if val not in ALLOWED_EXPECT_SOURCES:
                    violations.append(
                        f"① {label} @expect-source 取值非法：{val!r}"
                    )
            obs_marks = OBSERVE_MARK_RE.findall(region)
            if not obs_marks or not any(v.strip() for v in obs_marks):
                violations.append(
                    f"① {label} {kind} 缺少 `// @observe:` 标记（须含端口名）"
                )
    return violations


def scan_expected_rhs(base: pathlib.Path) -> list[str]:
    violations: list[str] = []
    for f in test_files(base):
        rel = f.relative_to(base).as_posix()
        code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
        # 期望变量名 + 右值到语句结束（不跨 {}，容忍换行）
        for m in ASSIGN_RE.finditer(code):
            name, rhs = m.group(1), m.group(2)
            if not EXPECT_NAME_RE.match(name):
                continue
            if "get_port_value(" in re.sub(r'\s+', '', rhs):
                line = code.count('\n', 0, m.start()) + 1
                violations.append(
                    f"② {rel}:{line} 期望变量 {name} 的右值含 get_port_value("
                )
    return violations


def scan_business_magic(base: pathlib.Path) -> list[str]:
    violations: list[str] = []
    d = base / "include" / "ch-verif"
    if not d.is_dir():
        return violations
    for f in sorted(d.rglob("*")):
        if not f.is_file() or f.suffix not in (".h", ".hpp", ".tpp", ".inc", ".cpp", ".cc"):
            continue
        rel = f.relative_to(base).as_posix()
        code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
        for m in HEX_LITERAL_RE.finditer(code):
            digits = [c for c in m.group(1) if c in '0123456789abcdefABCDEF']
            if len(digits) >= 4:
                line = code.count('\n', 0, m.start()) + 1
                violations.append(
                    f"③ {rel}:{line} 业务魔数（≥16-bit hex 字面量）：{m.group(0)}"
                )
        for m in BLACKLIST_SYM_RE.finditer(code):
            line = code.count('\n', 0, m.start()) + 1
            violations.append(
                f"③ {rel}:{line} 业务符号黑名单命中：{m.group(0)}"
            )
        for m in FORBIDDEN_FORM_RE.finditer(code):
            line = code.count('\n', 0, m.start()) + 1
            violations.append(
                f"③ {rel}:{line} 硬件形态符号命中：{m.group(0)}"
            )
    return violations


def scan_lexical_forbidden(base: pathlib.Path) -> list[str]:
    """⑤ 库内词法禁项（include 类保留字符串；其余剥注释与字符串）。"""
    violations: list[str] = []
    d = base / "include" / "ch-verif"
    if not d.is_dir():
        return violations
    for f in sorted(d.rglob("*")):
        if not f.is_file() or f.suffix not in (".h", ".hpp", ".tpp", ".inc", ".cpp", ".cc"):
            continue
        rel = f.relative_to(base).as_posix()
        raw = f.read_text(encoding="utf-8", errors="ignore")
        keep_strings = strip_comments(raw)
        for m in LEX_INCLUDE_FORBIDDEN_RE.finditer(keep_strings):
            line = keep_strings.count('\n', 0, m.start()) + 1
            violations.append(
                f"⑤ {rel}:{line} 库内禁 include 类命中：{m.group(0)}")
        no_strings = blank_comments_and_strings(raw)
        for rx, label in (
            (LEX_SYMBOL_FORBIDDEN_RE, "符号类"),
            (LEX_RNG_FORBIDDEN_RE, "RNG 类"),
            (LEX_AXILITE_FORBIDDEN_RE, "AXI-Lite 类"),
            (LEX_CODEC_FORBIDDEN_RE, "测试侧 codec 导出符号"),
        ):
            for m in rx.finditer(no_strings):
                line = no_strings.count('\n', 0, m.start()) + 1
                violations.append(
                    f"⑤ {rel}:{line} 库内禁{label}命中：{m.group(0)}")
    return violations


def escape_candidates(base: pathlib.Path) -> list[pathlib.Path]:
    """④ 的候选集：**含 Catch2 用例宏**但**不在 ①② 扫描面**内的 `.cpp`。

    ⚠️ **候选域 = 全仓**（含 `samples/` 与其它顶层目录；排除 `build/` ·
       `.git/` · `third_party/`）—— 逃进 `samples/` 等目录的 ch-verif 测试
       MUST 同样可见（域过窄 ⇒ 逃逸静默）。
    ⚠️ **豁免**（精确前缀 / 精确路径）：
       · `tests/compile_fail/**`（编译负例 TU —— 非测试用例源）
       · `tests/ch_verif_pure_lib_tu.cpp`（纯库闭包 TU —— 它**合法地**
         include `ch-verif/ch_verif.h` 以产出 C3 的 `.d` 闭包）
       ⇒ 豁免文件**必须含 0 个** Catch2 用例宏（见 `scan_escape` 第二条判据）
       ⇒ 防把测试用例藏进豁免文件。
    ⚠️ **不含** Catch2 用例宏的 TU **不**进候选集（它合法地 include ch-verif 头）。
    """
    in_face = {p.resolve() for p in test_files(base)}
    cands: list[pathlib.Path] = []
    skip_dirs = {"build", ".git", "third_party"}
    for f in sorted(base.rglob("*.cpp")):
        rel = f.relative_to(base).as_posix()
        if rel.split("/")[0] in skip_dirs:
            continue
        if is_escape_exempt(rel):
            continue
        if f.resolve() in in_face:
            continue
        clean = blank_comments_and_strings(
            f.read_text(encoding="utf-8", errors="ignore"))
        if not CATCH2_MACRO_RE.search(clean):
            continue
        cands.append(f)
    return cands


def scan_escape(base: pathlib.Path) -> list[str]:
    """④ ch-verif 测试逃出扫描面（**依赖触发** ⇒ 零误杀普通测试）。

    ⚠️ 依赖检测**只剥注释、保留字符串**（`strip_comments`）—— 因为
       `#include "ch-cpu/core/mem_bridge.h"` 的路径本身就是**字符串字面量**
       ⇒ 若连字符串一起剥掉 ⇒ **引号形式的 include 永远搜不到**（判据自毁）。
    """
    violations: list[str] = []
    for f in escape_candidates(base):
        rel = f.relative_to(base).as_posix()
        code = strip_comments(f.read_text(encoding="utf-8", errors="ignore"))
        m = CH_VERIF_DEP_RE.search(code)
        if not m:
            continue
        line = code.count('\n', 0, m.start()) + 1
        violations.append(
            f"④ {rel}:{line} ch-verif 测试逃出期望白名单扫描面"
            f"（① tests/**/test_ch_verif_*.cpp ∪ ② examples/**/tests/test_ch_verif_*.cpp）"
            f"⇒ 期望/观测登记与魔数判据对它失效 ⇒ 改名到 ①② 之内"
        )
    # 豁免文件里**混入**测试用例 ⇒ 报红（防把测试藏进豁免文件）
    for f in sorted(base.rglob("*.cpp")):
        rel = f.relative_to(base).as_posix()
        if rel.split("/")[0] in {"build", ".git", "third_party"}:
            continue
        if not is_escape_exempt(rel):
            continue
        clean = blank_comments_and_strings(
            f.read_text(encoding="utf-8", errors="ignore"))
        m = CATCH2_MACRO_RE.search(clean)
        if not m:
            continue
        line = clean.count('\n', 0, m.start()) + 1
        violations.append(
            f"④ {rel}:{line} 豁免文件内混入 Catch2 用例宏"
            f"（豁免仅给「非测试用例源」⇒ 豁免文件 MUST 含 0 个测试宏）"
        )
    return violations


if self_test:
    import tempfile
    ok = True

    def issue(msg):
        global ok
        print("SELF-TEST FAIL: " + msg, file=sys.stderr)
        ok = False

    def write(base: pathlib.Path, rel: str, content: str):
        p = base / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(content)

    # 负例 ①a：TEST_CASE 缺 @expect-source: ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        write(tmp, "tests/test_ch_verif_fx.cpp",
              'TEST_CASE("bad", "[x]") {\n'
              '    // @observe: up.rd_beat_data\n'
              '    REQUIRE(1 == 1);\n'
              '}\n')
        if not scan_markers(tmp):
            issue("负例 ①a（缺 @expect-source:）未被抓到")
    # 负例 ①b：TEST_CASE 缺 @observe: ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        write(tmp, "tests/test_ch_verif_fx.cpp",
              'TEST_CASE("bad", "[x]") {\n'
              '    // @expect-source: hand-derived\n'
              '    REQUIRE(1 == 1);\n'
              '}\n')
        if not scan_markers(tmp):
            issue("负例 ①b（缺 @observe:）未被抓到")
    # 负例 ①c：examples/**/tests 也在扫描面
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        write(tmp, "examples/soc/tests/test_ch_verif_soc.cpp",
              'TEST_CASE("bad", "[x]") {\n    REQUIRE(1 == 1);\n}\n')
        if not scan_markers(tmp):
            issue("负例 ①c（examples 测试缺标记）未被抓到")
    # 负例 ②：期望赋值右值含 get_port_value( ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        write(tmp, "tests/test_ch_verif_fx.cpp",
              'TEST_CASE("bad", "[x]") {\n'
              '    // @expect-source: hand-derived\n'
              '    // @observe: up.rd_beat_data\n'
              '    uint64_t expected = sim.get_port_value(io.up.rd_beat_data);\n'
              '    REQUIRE(expected == 1);\n'
              '}\n')
        if not scan_expected_rhs(tmp):
            issue("负例 ②（期望赋值右值含 get_port_value(）未被抓到")
    # 负例 ③：库内注入 0x8000_1234 / ch_dev 符号 / __io( ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        write(tmp, "include/ch-verif/bad.h",
              '#include <cstdint>\n'
              'constexpr std::uint64_t kSoCAddr = 0x8000_1234ull;\n')
        if not scan_business_magic(tmp):
            issue("负例 ③（0x8000_1234）未被抓到")
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        write(tmp, "include/ch-verif/bad.h", 'struct RamSlave {};\n')
        if not scan_business_magic(tmp):
            issue("负例 ③（ch_dev 黑名单符号 RamSlave）未被抓到")
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        write(tmp, "include/ch-verif/bad.h",
              'struct Bad { __io(ch_in<ch_bool> x;); };\n')
        if not scan_business_magic(tmp):
            issue("负例 ③（硬件形态 __io(）未被抓到")
    # 正例 ④：合法常量 + 完整登记注释集 + DUAL_BACKEND_TEST_PAIR 体内标记 +
    #          非期望变量赋 get_port_value( ⇒ 三条判据均不误报
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        write(tmp, "tests/test_ch_verif_fx.cpp",
              'TEST_CASE("good", "[x]") {\n'
              '    // @expect-source: hand-derived\n'
              '    // @observe: up.rd_beat_data\n'
              '    uint64_t actual = sim.get_port_value(io.up.rd_beat_data);\n'
              '    uint64_t expected = 42;\n'
              '    REQUIRE(actual == expected);\n'
              '}\n'
              'DUAL_BACKEND_TEST_PAIR(Dut, "good dual", "[x]", [&]() {\n'
              '    // @expect-source: preloaded-pattern\n'
              '    // @observe: up.rd_beat_data\n'
              '    REQUIRE(1 == 1);\n'
              '});\n')
        write(tmp, "examples/soc/tests/test_ch_verif_soc.cpp",
              'TEST_CASE("good soc", "[x]") {\n'
              '    // @expect-source: protocol-invariant\n'
              '    // @observe: up.rd_beat_valid\n'
              '    REQUIRE(1 == 1);\n'
              '}\n')
        write(tmp, "include/ch-verif/good.h",
              '// 0x8000_1234 ch_dev 注释里不算\n'
              '#include <cstdint>\n'
              'template <unsigned SW, unsigned DW> struct G {\n'
              '    static_assert(DW == 8 * SW);\n'
              '    static constexpr std::uint64_t kZero = 0;\n'
              '    static constexpr std::uint64_t kMask = 0xFFu;\n'
              '};\n')
        v = (scan_markers(tmp) + scan_expected_rhs(tmp) +
             scan_business_magic(tmp))
        if v:
            issue("正例 ④（合法常量 + 完整标记 + 非期望变量观测）被误报: %s" % v)

    # 负例 ④a：examples 里的 ch-verif 测试**逃出**扫描面（命名不合 ①②）⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        write(tmp, "examples/soc/tests/test_foo.cpp",
              '#include "ch-verif/ch_verif.h"\n'
              'TEST_CASE("escaped", "[x]") {\n    REQUIRE(1 == 1);\n}\n')
        if not scan_escape(tmp):
            issue("负例 ④a（examples ch-verif 测试逃出扫描面）未被抓到")
    # 负例 ④b：tests/ 下的 ch-verif 测试逃出扫描面 ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        write(tmp, "tests/test_foo.cpp",
              'TEST_CASE("escaped", "[x]") {\n'
              '    auto x = ch::ch_verif::MemMappedDriver<32, 4, 32, 4>();\n'
              '    REQUIRE(1 == 1);\n}\n')
        if not scan_escape(tmp):
            issue("负例 ④b（tests ch-verif 测试逃出扫描面）未被抓到")
    # 正例 ④c：**无** ch-verif 依赖的普通 examples 测试 ⇒ 不判红（防误杀存量）
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        write(tmp, "examples/soc/tests/test_plain.cpp",
              '#include "ch.hpp"\n'
              'TEST_CASE("plain", "[x]") {\n    REQUIRE(1 == 1);\n}\n')
        if scan_escape(tmp):
            issue("正例 ④c（无 ch-verif 依赖的普通 examples 测试）被误报")
    # 正例 ④d：纯库闭包 TU（豁免路径）含 ch-verif include 且**无**测试宏 ⇒ 绿
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        write(tmp, "tests/ch_verif_pure_lib_tu.cpp",
              '#include "ch-verif/ch_verif.h"\n'
              'int pure_lib_tu() { return 0; }\n')
        if scan_escape(tmp):
            issue("正例 ④d（纯库闭包 TU 含 ch-verif include 无测试宏）被误报")
    # 负例 ④e：豁免文件里**混入**测试用例 ⇒ 必红（防把测试藏进豁免文件）
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        write(tmp, "tests/ch_verif_pure_lib_tu.cpp",
              '#include "ch-verif/ch_verif.h"\n'
              'TEST_CASE("hidden", "[x]") {\n    REQUIRE(1 == 1);\n}\n')
        if not scan_escape(tmp):
            issue("负例 ④e（豁免文件混入测试用例）未被抓到")
    # 负例 ④f：逃进 `samples/` 的 ch-verif 测试 ⇒ 必红（候选域 = 全仓）
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        write(tmp, "samples/demo.cpp",
              '#include "ch-verif/ch_verif.h"\n'
              'TEST_CASE("escaped", "[x]") {\n    REQUIRE(1 == 1);\n}\n')
        if not scan_escape(tmp):
            issue("负例 ④f（samples/ 内的 ch-verif 测试逃出扫描面）未被抓到")

    # ⑤ 库内词法禁项 · 投毒负例（每条禁项一条）+ 正例（注释 / 合法标识符不误报）
    lex_poisons = [
        ("include 类 · ch-stream/", '#include "ch-stream/ch_stream_mux.h"\n'),
        ("include 类 · bundle/", '#include "bundle/stream_bundle.h"\n'),
        ("include 类 · ch-cpu/", '#include "ch-cpu/core/pipeline_core.h"\n'),
        ("符号类 · .select", 'void f(auto &p) { (void)p.select; }\n'),
        ("符号类 · ChCpu", 'struct ChCpuThing {};\n'),
        ("符号类 · PacketChannelPayload",
         'struct PacketChannelPayload {};\n'),
        ("符号类 · ChStreamMux", 'struct ChStreamMux {};\n'),
        ("符号类 · ChCpuMemBridge", 'struct ChCpuMemBridge {};\n'),
        ("符号类 · RamSlave", 'struct RamSlave {};\n'),
        ("RNG 类 · <random>", '#include <random>\n'),
        ("RNG 类 · mt19937", 'class mt19937 {};\n'),
        ("RNG 类 · uniform_int_distribution",
         'template <typename T> struct uniform_int_distribution {};\n'),
        ("RNG 类 · std::rand", 'int f() { return std::rand() % 3; }\n'),
        ("RNG 类 · rand(", 'int f() { return rand() % 3; }\n'),
        ("AXI-Lite 类 · awvalid", 'struct P { int awvalid; };\n'),
        ("AXI-Lite 类 · arready", 'struct P { int arready; };\n'),
        ("AXI-Lite 类 · axi4_lite", 'struct P { int axi4_lite; };\n'),
        ("codec 导出符号", 'struct ch_verif_stream_codec {};\n'),
    ]
    for label, content in lex_poisons:
        with tempfile.TemporaryDirectory() as td:
            tmp = pathlib.Path(td)
            write(tmp, "include/ch-verif/bad_lex.h", content)
            if not scan_lexical_forbidden(tmp):
                issue("负例 ⑤（%s）未被抓到" % label)
    # 正例 ⑤：注释 / 非禁项标识符不误报（注释被剥 ⇒ 不算；合法名不命中）
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        write(tmp, "include/ch-verif/good_lex.h",
              '// ch-stream/ bundle/ ch-cpu/ .select ChCpu RamSlave <random> '
              'mt19937 awvalid axi4_lite ch_verif_stream_codec\n'
              'struct ThingLikeName { int selector; int m_select; };\n'
              'inline void f() { int x = 1; (void)x; }\n')
        v = scan_lexical_forbidden(tmp)
        if v:
            issue("正例 ⑤（注释 / 合法标识符）被误报: %s" % v)

    print("verify_ch_verif_oracle_whitelist.sh --self-test:",
          "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)

violations = (
    scan_markers(root) + scan_expected_rhs(root) + scan_business_magic(root) +
    scan_escape(root) + scan_lexical_forbidden(root)
)
if violations:
    for v in violations:
        print(f"VIOLATION {v}", file=sys.stderr)
    print(f"verify_ch_verif_oracle_whitelist: {len(violations)} violation(s)",
          file=sys.stderr)
    sys.exit(1)
print("verify_ch_verif_oracle_whitelist: OK")
sys.exit(0)
PY
