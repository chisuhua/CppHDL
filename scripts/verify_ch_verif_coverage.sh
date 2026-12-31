#!/usr/bin/env bash
# scripts/verify_ch_verif_coverage.sh
#
# 护栏：**ch-verif 覆盖面台账**（ADR-105 · V9 / V10 · 契约详文 §10.4）
#
# ## 判据（静态集合核对；**实跑**在 ci.yml 的 build 之后）
#   **K1 台账格式**：`.rddf/checks/ch-verif-coverage.tsv` 表头 = 设计 §9 的 10 列。
#   **K2 清点集 == 登记集（双向精确相等）**：
#     清点集 = `include/ch-*/**`（除 `include/ch-verif/**`）中每个带 `__io(` 的类
#              的 (类, 顶层端口组) 对集合；组名 = `__io` 块顶层成员名，已知 bundle 展开：
#                · `ChStreamMuxPorts<N,T>` ⇒ `in{i}_*` / `out_*` / `select`
#                · `ChCpuBridgeDwPort<..., PDW>` ⇒ `<成员>.dw_in`（`false` 特化 ⇒ 空组）
#                · `StreamInPorts` / `StreamOutPorts` / `MemMapped*Ports` / 标量 ⇒ 成员名
#              类名归一：去模板实参；`ChStreamICache` → `ChStreamDCache`（别名不重复计）
#     登记集 = 台账所有非 global 行的 (device, channel_group 集合展开) 对集合。
#     ⇒ 缺登记（新类 / 新端口组）或台账多余行 ⇒ 红。
#   **K3 表 B（kind=covered）行集 == ADR-105 D1 表 B（5 行 · 精确集合相等）**。
#   **K4 载体真实**：covered / baseline 行 —— `carrier_cpp` 存在；`carrier_case` 非空、
#     不含通配 `*`、不含「同上」、且该具名用例**真实存在**于 carrier 文件
#     （空白与 C++ 字符串拼接归一后做子串匹配）。
#   **K5 排除项完整**（kind=excluded）：`exclusion_class` 在允许集内；
#     `reopen_predicate` 非空且**不是** `-` / `—` 占位；`baseline_snapshot` 非空。
#   **K6 C2 重开谓词（机判）**：`include/**`（除 `include/ch-verif/**`）剥注释后
#     出现 `ch_flow<...>` 的**端口 / 成员类型实例化**（`ch_flow<...> name{` 或
#     `__io` 块内 `ch_flow<`）⇒ 命中即**强制触发重开评审** ⇒ 报红（台账 global
#     `ch-flow-family` 行的 `reopen_predicate = ch-flow-instantiation-scan`）。
#
# ## 纪律
#   · 只判违规，不自动改文件；
#   · `--self-test` 在合成树里做正例（合法台账）与全项投毒（行集多 / 少 · 载体不存在 ·
#     用例不存在 · 通配 · 「同上」· 触发字段空 · 未登记类 · 新增目录 ·
#     C2 谓词投毒放 `include/bundle/` 下）⇒ 各必红；
#   · 退出码：0 通过 / 1 违规 / 2 用法或环境错误（fail-closed）。
#
# 用法：scripts/verify_ch_verif_coverage.sh [--root DIR] [--self-test]

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$REPO_ROOT"
SELF_TEST=0

while [ $# -gt 0 ]; do
    case "$1" in
        --root) ROOT="${2:-}"; shift 2 ;;
        --self-test) SELF_TEST=1; shift ;;
        -h|--help) sed -n '2,36p' "$0"; exit 0 ;;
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

TSV_REL = ".rddf/checks/ch-verif-coverage.tsv"
HEADER = ["device", "face_family", "channel_group", "roles", "carrier_cpp",
          "carrier_case", "kind", "exclusion_class", "reopen_predicate",
          "baseline_snapshot"]
ALLOWED_EXCLUSION = {"internal-stage-token", "ch-flow-family",
                     "non-flow-scalar", "internal-impl"}
ALLOWED_KIND = {"covered", "baseline", "excluded"}
# 表 B（ADR-105 D1 · 5 行 · 精确集合相等）
TABLE_B = {
    ("ChCpuMemBridge", "a_in,dw.dw_in,r_out"),
    ("ChCpuCoreT", "i_a,i_r,d_a,d_dw,d_r"),
    ("ChFetchUnitT", "a_out,r_in"),
    ("ChDataUnitT", "a_out,dw_out,r_in"),
    ("ChStreamMux", "in{i}_*,out_*"),
}
PLACEHOLDERS = {"", "-", "—", "–", "同上", "N/A", "n/a"}


def strip_comments(text: str) -> str:
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    text = re.sub(r'//[^\n]*', ' ', text)
    return text


def find_paren(text: str, start: int) -> int:
    depth = 0
    k = text.index('(', start)
    while k < len(text):
        if text[k] == '(':
            depth += 1
        elif text[k] == ')':
            depth -= 1
            if depth == 0:
                return k
        k += 1
    raise ValueError("unbalanced __io(")


def split_top(text: str, sep: str = ';') -> list[str]:
    parts, cur, depth = [], [], 0
    for ch in text:
        if ch in '(<[':
            depth += 1
        elif ch in ')>]':
            depth -= 1
        if ch == sep and depth == 0:
            parts.append(''.join(cur))
            cur = []
        else:
            cur.append(ch)
    parts.append(''.join(cur))
    return parts


def normalize_class(name: str) -> str:
    if name == "ChStreamICache":
        return "ChStreamDCache"
    return name


def enumerate_inventory(base: pathlib.Path) -> dict[str, set[str]]:
    """清点集：(类 → 端口组名集合)。"""
    data: dict[str, set[str]] = {}
    inc = base / "include"
    if not inc.is_dir():
        return data
    for d in sorted(inc.glob("ch-*")):
        if d.name == "ch-verif" or not d.is_dir():
            continue
        for p in sorted(d.rglob("*.h")):
            code = strip_comments(p.read_text(encoding="utf-8", errors="ignore"))
            for m in re.finditer(r'__io\s*\(', code):
                pre = code[:m.start()]
                cm = list(re.finditer(r'\b(?:class|struct)\s+(\w+)[^;{}]*\{', pre))
                if not cm:
                    continue
                cls = normalize_class(cm[-1].group(1))
                blk = code[code.index('(', m.start()) + 1:find_paren(code, m.start())]
                groups = data.setdefault(cls, set())
                for decl in split_top(blk):
                    decl = decl.strip()
                    if not decl:
                        continue
                    nm = re.search(r'(\w+)\s*(?:\{[^}]*\})?\s*$', decl)
                    if not nm:
                        continue
                    name = nm.group(1)
                    ty = decl[:nm.start()].strip()
                    if 'ChStreamMuxPorts' in ty:
                        groups |= {"in{i}_*", "out_*", "select"}
                    elif 'ChCpuBridgeDwPort' in ty:
                        tm = re.search(r'<\s*(\w+)', ty)
                        arg = tm.group(1) if tm else ''
                        if arg != "false":
                            groups.add(f"{name}.dw_in")
                    else:
                        groups.add(name)
    return data


def read_ledger(base: pathlib.Path) -> list[dict[str, str]]:
    p = base / TSV_REL
    if not p.is_file():
        return []
    lines = p.read_text(encoding="utf-8").splitlines()
    if not lines:
        return []
    rows = []
    for ln in lines[1:]:
        if not ln.strip():
            continue
        cells = ln.split('\t')
        if len(cells) != len(HEADER):
            rows.append({"__malformed__": ln})
            continue
        rows.append(dict(zip(HEADER, cells)))
    return rows


def normalize_text(t: str) -> str:
    # C++ 字符串字面量换行拼接：`"...\n" "..."` → 拼起来
    t = re.sub(r'"\s*\n\s*"', '', t)
    return re.sub(r'\s+', ' ', t)


def case_declared(base: pathlib.Path, cpp_rel: str, case_name: str) -> bool:
    f = base / cpp_rel
    if not f.is_file():
        return False
    text = normalize_text(f.read_text(encoding="utf-8", errors="ignore"))
    return normalize_text(case_name) in text


def check_c2(base: pathlib.Path) -> list[str]:
    """K6：C2 重开谓词 —— include/**（除 ch-verif）出现 ch_flow<...> 端口/成员实例化。"""
    violations: list[str] = []
    inc = base / "include"
    if not inc.is_dir():
        return violations
    for p in sorted(inc.rglob("*.h")):
        rel = p.relative_to(base).as_posix()
        if rel.startswith("include/ch-verif/"):
            continue
        code = strip_comments(p.read_text(encoding="utf-8", errors="ignore"))
        # 端口 / 成员类型实例化（`ch_flow<...> name{` 形态）
        for m in re.finditer(r'ch_flow\s*<[^;{}]*>\s+\w+\s*\{', code):
            line = code.count('\n', 0, m.start()) + 1
            violations.append(
                f"K6 {rel}:{line} C2 重开谓词命中（ch_flow 端口/成员类型实例化）"
                f"⇒ 强制触发重开评审")
        # `__io` 块内的 ch_flow<
        for m in re.finditer(r'__io\s*\(', code):
            try:
                end = find_paren(code, m.start())
            except ValueError:
                continue
            blk = code[code.index('(', m.start()) + 1:end]
            if re.search(r'ch_flow\s*<', blk):
                line = code.count('\n', 0, m.start()) + 1
                violations.append(
                    f"K6 {rel}:{line} C2 重开谓词命中（__io 内 ch_flow<）⇒ 触发重开评审")
    return violations


def check_tree(base: pathlib.Path) -> list[str]:
    v: list[str] = []
    ledger_file = base / TSV_REL
    if not ledger_file.is_file():
        return [f"K1 台账缺失：{TSV_REL}"]
    header = ledger_file.read_text(encoding="utf-8").splitlines()[0].split('\t')
    if header != HEADER:
        return [f"K1 台账表头不符：{header}"]
    rows = read_ledger(base)
    for r in rows:
        if "__malformed__" in r:
            v.append(f"K1 台账行列数不符：{r['__malformed__']}")
    rows = [r for r in rows if "__malformed__" not in r]

    inv = enumerate_inventory(base)
    inventory_pairs: set[tuple[str, str]] = set()
    for cls, groups in inv.items():
        for g in groups:
            inventory_pairs.add((cls, g))

    registered_pairs: set[tuple[str, str]] = set()
    covered_rows = []
    for r in rows:
        dev = r["device"]
        kind = r["kind"]
        groups = [g for g in r["channel_group"].split(',') if g]
        if kind not in ALLOWED_KIND:
            v.append(f"K1 kind 非法：{kind}")
            continue
        if dev == "-":
            # global 行（ch-flow-family）不参与 (类, 组) 集合相等
            if r["exclusion_class"] != "ch-flow-family":
                v.append(f"K1 非 ch-flow-family 的 global 行非法：{r}")
            continue
        for g in groups:
            registered_pairs.add((dev, g))
        # K4 / K5 逐行
        if kind in ("covered", "baseline"):
            cpp = r["carrier_cpp"]
            case = r["carrier_case"]
            if cpp in PLACEHOLDERS or "*" in cpp or "同上" in cpp or any(c.isspace() for c in cpp):
                v.append(f"K4 {dev} carrier_cpp 非法（禁通配 / 禁「同上」/ 禁空）：{cpp!r}")
            elif not (base / cpp).is_file():
                v.append(f"K4 {dev} carrier_cpp 不存在：{cpp}")
            if case in PLACEHOLDERS or "*" in case or "同上" in case:
                v.append(f"K4 {dev} carrier_case 非法（禁通配 / 禁「同上」/ 禁空）：{case!r}")
            elif "*" not in cpp and (base / cpp).is_file() and not case_declared(base, cpp, case):
                v.append(f"K4 {dev} 具名用例不存在于 {cpp}：{case!r}")
            if kind == "covered":
                covered_rows.append((dev, r["channel_group"]))
        else:  # excluded
            if r["exclusion_class"] not in ALLOWED_EXCLUSION:
                v.append(f"K5 {dev} exclusion_class 非法：{r['exclusion_class']!r}")
            if r["reopen_predicate"] in PLACEHOLDERS:
                v.append(f"K5 {dev} reopen_predicate 为空/占位（禁 `-` / `—`）")
            if r["baseline_snapshot"] in PLACEHOLDERS:
                v.append(f"K5 {dev} baseline_snapshot 为空/占位")

    # K2 双向精确集合相等
    missing = inventory_pairs - registered_pairs
    extra = registered_pairs - inventory_pairs
    for cls, g in sorted(missing):
        v.append(f"K2 未登记：({cls}, {g})（清点集有、台账无）")
    for cls, g in sorted(extra):
        v.append(f"K2 台账多余：({cls}, {g})（台账有、清点集无）")

    # K3 表 B 行集精确相等
    if set(covered_rows) != TABLE_B:
        for x in sorted(set(covered_rows) - TABLE_B):
            v.append(f"K3 表 B 多余行：{x}")
        for x in sorted(TABLE_B - set(covered_rows)):
            v.append(f"K3 表 B 缺行：{x}")

    # K6 C2 谓词
    v.extend(check_c2(base))

    # global ch-flow-family 行必须存在且谓词为机判扫描
    if not any(r.get("exclusion_class") == "ch-flow-family"
               and r.get("reopen_predicate") == "ch-flow-instantiation-scan"
               for r in rows):
        v.append("K5 缺少 C2 global 行（exclusion_class=ch-flow-family · "
                 "reopen_predicate=ch-flow-instantiation-scan）")
    return v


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

    SAMPLE_HDR = '\t'.join(HEADER)

    def sample_tree(tmp: pathlib.Path):
        """最小合法树：1 个 covered 类 + 1 个 excluded 类 + global C2 行。"""
        write(tmp, "include/ch-stream/ch_stream_mux.h",
              'template <unsigned N, typename T>\n'
              'class ChStreamMux : public ch::Component {\n'
              'public:\n'
              '    __io(ChStreamMuxPorts<N, T> ports;);\n'
              '};\n')
        write(tmp, "include/ch-cpu/core/thing.h",
              'class ChThing : public ch::Component {\n'
              'public:\n'
              '    __io(ch_in<ch_bool> rst_n{"rst_n"};);\n'
              '};\n')
        write(tmp, "tests/test_ch_verif_stream_mux.cpp",
              'DUAL_BACKEND_TEST_PAIR(\n'
              '    Mux2, "mux sample case name", "[x]", [&]() {});\n')
        write(tmp, TSV_REL, "\n".join([
            SAMPLE_HDR,
            "ChStreamMux\tready-valid\tin{i}_*,out_*\tStreamProducer,StreamConsumer\t"
            "tests/test_ch_verif_stream_mux.cpp\tmux sample case name\tcovered\t-\t-\t-",
            "ChStreamMux\t-\tselect\t-\t-\t-\texcluded\tnon-flow-scalar\t"
            "group-set-changed\tselect",
            "ChThing\t-\trst_n\t-\t-\t-\texcluded\tinternal-impl\t"
            "group-set-changed\trst_n",
            "-\t-\tch_flow\t-\t-\t-\texcluded\tch-flow-family\t"
            "ch-flow-instantiation-scan\tzero-uses@2026-12-31",
        ]) + "\n")

    # 正例：合法树 ⇒ 无违规
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        sample_tree(tmp)
        v = check_tree(tmp)
        # 表 B 5 行精确相等在该小树不成立（只有 1 行）⇒ 这里只检查其余项：
        v = [x for x in v if not x.startswith("K3 ")]
        if v:
            issue("正例（最小合法树）被误报: %s" % v)

    # K2 负例 a：台账少一行（缺登记）⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        sample_tree(tmp)
        p = tmp / TSV_REL
        lines = p.read_text().splitlines()
        p.write_text("\n".join(l for l in lines if not l.startswith("ChThing")) + "\n")
        if not any(x.startswith("K2 ") for x in check_tree(tmp)):
            issue("K2 负例（台账少一行 / 未登记类）未被抓到")

    # K2 负例 b：台账多一行（台账户存在、清点集无）⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        sample_tree(tmp)
        p = tmp / TSV_REL
        p.write_text(p.read_text() +
                     "ChGhost\t-\trst_n\t-\t-\t-\texcluded\tinternal-impl\t"
                     "group-set-changed\trst_n\n")
        if not any(x.startswith("K2 ") for x in check_tree(tmp)):
            issue("K2 负例（台账多一行）未被抓到")

    # K2 负例 c：新增 include/ch-* 目录（新未登记类）⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        sample_tree(tmp)
        write(tmp, "include/ch-newlib/thing.h",
              'class ChNewThing : public ch::Component {\n'
              'public:\n'
              '    __io(ch_in<ch_bool> rst_n{"rst_n"};);\n'
              '};\n')
        if not any(x.startswith("K2 ") for x in check_tree(tmp)):
            issue("K2 负例（新增 ch-* 目录 / 未登记类）未被抓到")

    # K4 负例 a：载体路径不存在 ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        sample_tree(tmp)
        p = tmp / TSV_REL
        p.write_text(p.read_text().replace(
            "tests/test_ch_verif_stream_mux.cpp", "tests/no_such_file.cpp"))
        if not any(x.startswith("K4 ") for x in check_tree(tmp)):
            issue("K4 负例（载体路径不存在）未被抓到")

    # K4 负例 b：具名用例不存在 ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        sample_tree(tmp)
        p = tmp / TSV_REL
        p.write_text(p.read_text().replace(
            "mux sample case name", "a case that does not exist"))
        if not any(x.startswith("K4 ") for x in check_tree(tmp)):
            issue("K4 负例（具名用例不存在）未被抓到")

    # K4 负例 c：通配 carrier ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        sample_tree(tmp)
        p = tmp / TSV_REL
        p.write_text(p.read_text().replace(
            "tests/test_ch_verif_stream_mux.cpp", "tests/test_ch_verif_stream_*.cpp"))
        if not any(x.startswith("K4 ") for x in check_tree(tmp)):
            issue("K4 负例（通配 carrier）未被抓到")

    # K4 负例 d：「同上」carrier ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        sample_tree(tmp)
        p = tmp / TSV_REL
        p.write_text(p.read_text().replace(
            "mux sample case name", "同上"))
        if not any(x.startswith("K4 ") for x in check_tree(tmp)):
            issue("K4 负例（「同上」carrier_case）未被抓到")

    # K5 负例 a：reopen_predicate 为 `—` 占位 ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        sample_tree(tmp)
        p = tmp / TSV_REL
        p.write_text(p.read_text().replace(
            "group-set-changed\trst_n", "—\trst_n"))
        if not any(x.startswith("K5 ") for x in check_tree(tmp)):
            issue("K5 负例（reopen_predicate = — 占位）未被抓到")

    # K5 负例 b：baseline_snapshot 为空 ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        sample_tree(tmp)
        p = tmp / TSV_REL
        p.write_text(p.read_text().replace("group-set-changed\trst_n",
                                           "group-set-changed\t-"))
        if not any(x.startswith("K5 ") for x in check_tree(tmp)):
            issue("K5 负例（baseline_snapshot 为空）未被抓到")

    # K6 负例 a：C2 谓词投毒放 include/bundle/ 下（端口/成员实例化）⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        sample_tree(tmp)
        write(tmp, "include/bundle/flow_poison.h",
              'class ChPoison : public ch::Component {\n'
              'public:\n'
              '    ch_flow<ch_uint<8>> pipe{"pipe"};\n'
              '};\n')
        if not any(x.startswith("K6 ") for x in check_tree(tmp)):
            issue("K6 负例（C2 谓词投毒放 include/bundle/ 下）未被抓到")

    # K6 负例 b：`__io` 块内 ch_flow< ⇒ 必红
    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        sample_tree(tmp)
        write(tmp, "include/ch-cpu/poison.h",
              'class ChPoison2 : public ch::Component {\n'
              'public:\n'
              '    __io(ch_flow<ch_uint<8>> pipe{"pipe"};);\n'
              '};\n')
        if not any(x.startswith("K6 ") for x in check_tree(tmp)):
            issue("K6 负例（__io 内 ch_flow<）未被抓到")

    print("verify_ch_verif_coverage.sh --self-test:",
          "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)

violations = check_tree(root)
if violations:
    for x in violations:
        print(f"VIOLATION {x}", file=sys.stderr)
    print(f"verify_ch_verif_coverage: {len(violations)} violation(s)", file=sys.stderr)
    sys.exit(1)
print("verify_ch_verif_coverage: OK")
sys.exit(0)
PY
