#!/usr/bin/env bash
# scripts/verify_ch_verif_oracle_whitelist.sh
#
# 护栏：**期望来源 / 观测点双白名单 + 库内无业务魔数**（ADR-104 · 契约详文 §5/§7 ·
# improvement V6/V9）
#
# ## 判据（三条）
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
#
# ## 纪律
#   · 只判违规，不自动改文件；
#   · `--self-test` 在临时合成树里构造正例（合法 `0`/`SW`/`DW` 常量 + 完整
#     登记注释集 + `DUAL_BACKEND_TEST_PAIR` 体内标记 + 非期望变量赋
#     `get_port_value(`）与负例（缺 `@expect-source:` / 缺 `@observe:` /
#     期望赋值右值含 `get_port_value(` / 注入 `0x8000_1234` / 注入 `ch_dev`
#     符号 / 注入 `__io(`）⇒ 断言判别力；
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
    files: list[pathlib.Path] = []
    tdir = base / "tests"
    if tdir.is_dir():
        files.extend(sorted(tdir.glob("test_ch_verif_*.cpp")))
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

    print("verify_ch_verif_oracle_whitelist.sh --self-test:",
          "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)

violations = (
    scan_markers(root) + scan_expected_rhs(root) + scan_business_magic(root)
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
