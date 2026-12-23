#!/usr/bin/env python3
"""interconnect_field_contracts.py —— 通用互连两张登记表的 schema / 交叉引用 / 捕获测试判据。

判据：
  R0 fail-closed：两表存在 + front-matter `evidence:` 存在且合法
  R1 规范字段表：schema 列齐备；必填规范字段行存在（opcode/resp/burst/last 等）；width 与编码一致
  R2 适配器字段契约表：schema 列齐备；处置枚举合法；每条 tie/转接等行捕获测试名非空
  R3 捕获测试存在（收紧）：每行捕获测试名 MUST 是 `tests/test_interconnect_*.cpp`
     或 `tests/test_ch_cpu*.cpp`（ADR-096 D2）或 `tests/test_ch_cache*.cpp`（ADR-098 D1）
     或 `tests/test_ch_dev*.cpp`（ADR-099 D4）
     中真实 Catch2 `TEST_CASE("...")` 名字的子串（示例 TB 名不算；`DUAL_BACKEND_TEST_PAIR`
     / `DUAL_BACKEND_TEST` 展开为两条 TEST_CASE，NAME 实参同样计入）
  R4 交叉引用：协议专属字段名不得与规范字段表同名（仅作信息/后续隔离扫描源）
  R5 PacketChannel opcode 命名空间表（ADR-094 §6.1 G1）：表头 schema、width=4、
     `(profile, channel)` 内 canonical_opcode / protocol_opcode 不重复、必填通道齐全

用法：
  python3 scripts/lib/interconnect_field_contracts.py --check <root>
  python3 scripts/lib/interconnect_field_contracts.py --self-test
"""
import argparse
import pathlib
import re
import sys
import tempfile

CANON = ".rddf/checks/interconnect-canonical-fields.md"
ADAPTER = ".rddf/checks/interconnect-adapter-field-contracts.md"

CANON_COLS = ["profile", "stream", "field", "width", "required", "encoding/reserved", "note"]
ADAPTER_COLS = ["适配器/组件", "协议", "端口字段", "方向", "处置", "值", "原因",
                "错处置后果", "捕获测试名", "失效条件"]
DISPOSITIONS = {"转接", "tie", "生成", "拒收", "扩展头", "丢弃"}

# R5：PacketChannel opcode 命名空间表（G1）
PC_COLS = ["profile", "channel", "canonical_opcode", "width", "protocol_opcode", "协议语义", "状态"]
REQUIRED_PC_CHANNELS = {
    ("TL-C", "A"), ("TL-C", "B"), ("TL-C", "C"), ("TL-C", "D"), ("TL-C", "E"),
    ("CHI", "REQ"), ("CHI", "RSP"), ("CHI", "SNP"), ("CHI", "DAT"),
}

REQUIRED_CANON = {
    ("MemMapped", "rd_req", "opcode"): "4",
    ("MemMapped", "wr_addr", "opcode"): "4",
    ("MemMapped", "rd_beat", "resp"): "3",
    ("MemMapped", "wr_resp", "resp"): "3",
    ("MemMapped", "rd_req", "burst"): "2",
    ("MemMapped", "wr_addr", "burst"): "2",
    ("MemMapped", "rd_beat", "last"): "1",
    ("MemMapped", "wr_beat", "last"): "1",
    ("StreamLink", "link", "last"): "1",
    ("PacketChannel", "channel", "dst"): "",
    ("PacketChannel", "channel", "opcode"): "4",
    ("PacketChannel", "channel", "last"): "1",
}


def read_frontmatter(text: str) -> dict:
    lines = text.splitlines()
    if not lines or lines[0].strip() != "---":
        return {}
    fm = {}
    for line in lines[1:]:
        if line.strip() == "---":
            return fm
        if ":" in line:
            k, _, v = line.partition(":")
            fm[k.strip()] = v.strip()
    return {}


def parse_table(text: str, header_cols: list[str]):
    """返回 (rows, errors)。表头必须精确包含 header_cols（按顺序）。"""
    lines = text.splitlines()
    for idx, line in enumerate(lines):
        s = line.strip()
        if not s.startswith("|"):
            continue
        cells = [c.strip() for c in s.strip("|").split("|")]
        if cells == header_cols:
            rows = []
            errors = []
            if idx + 1 >= len(lines):
                return [], ["表头后缺分隔行"]
            for r in lines[idx + 2:]:
                rs = r.strip()
                if not rs.startswith("|"):
                    break
                rcells = [c.strip() for c in rs.strip("|").split("|")]
                if len(rcells) != len(header_cols):
                    errors.append(f"列数不符（{len(rcells)} != {len(header_cols)}）：{rs}")
                    continue
                if all(set(c) <= set("-: ") for c in rcells):
                    continue
                rows.append(dict(zip(header_cols, rcells)))
            return rows, errors
    return [], [f"缺表头列：{header_cols}"]


def parse_all_tables(text: str, header_cols: list[str]):
    """解析文本中**所有**与 header_cols 精确匹配的表（用于 R5 独立小节）。"""
    lines = text.splitlines()
    out = []
    errors = []
    i = 0
    while i < len(lines):
        s = lines[i].strip()
        if not s.startswith("|"):
            i += 1
            continue
        cells = [c.strip() for c in s.strip("|").split("|")]
        if cells == header_cols:
            i += 1
            if i < len(lines) and re.fullmatch(r"\|?[\s|:-]+\|?", lines[i].strip()):
                i += 1
            rows = []
            while i < len(lines) and lines[i].strip().startswith("|"):
                rs = lines[i].strip()
                rcells = [c.strip() for c in rs.strip("|").split("|")]
                if len(rcells) == len(header_cols):
                    rows.append(dict(zip(header_cols, rcells)))
                else:
                    errors.append(f"R5 列数不符：{rs}")
                i += 1
            out.append(rows)
        else:
            i += 1
    return out, errors


def _string_concat_at(text: str, pos: int):
    """解析从 pos 起（跳过空白）的相邻 C++ 字符串字面量拼接；无字面量返回 None。"""
    parts = []
    n = len(text)
    while True:
        while pos < n and text[pos].isspace():
            pos += 1
        if pos >= n or text[pos] != '"':
            break
        pos += 1
        buf = []
        while pos < n and text[pos] != '"':
            if text[pos] == "\\" and pos + 1 < n:
                buf.append(text[pos:pos + 2])
                pos += 2
            else:
                buf.append(text[pos])
                pos += 1
        if pos >= n:
            return None
        pos += 1
        parts.append("".join(buf))
    return "".join(parts) if parts else None


def _dual_backend_macro_names(text: str) -> list[str]:
    """`DUAL_BACKEND_TEST_PAIR(DUT, NAME, TAGS, BODY)`（及别名 `DUAL_BACKEND_TEST`）
    展开为 `TEST_CASE(NAME " [interpreter]" ...)` 与 `NAME " [verilator]"` 两条，
    NAME 取自第二个实参（可为相邻字符串字面量拼接）。"""
    out = []
    n = len(text)
    for m in re.finditer(r"\bDUAL_BACKEND_TEST(?:_PAIR)?\s*\(", text):
        i = m.end()
        depth = 0
        # 跳过第一个实参（DUT 类型）到顶层逗号
        while i < n:
            ch = text[i]
            if ch == '"':
                i += 1
                while i < n and text[i] != '"':
                    i += 2 if text[i] == "\\" else 1
                i += 1
                continue
            if ch in "([{<":
                depth += 1
            elif ch in ")]}>":
                if ch == ")" and depth == 0:
                    break
                if depth > 0:
                    depth -= 1
            elif ch == "," and depth == 0:
                break
            i += 1
        if i >= n or text[i] != ",":
            continue
        name = _string_concat_at(text, i + 1)
        if name:
            out.append(name + " [interpreter]")
            out.append(name + " [verilator]")
    return out


def parse_test_case_names(root: pathlib.Path) -> list[str]:
    names = []
    tests_dir = root / "tests"
    if not tests_dir.is_dir():
        return names
    files = sorted(tests_dir.glob("test_interconnect_*.cpp")) + sorted(
        tests_dir.glob("test_ch_cpu*.cpp")) + sorted(
        tests_dir.glob("test_ch_cache*.cpp")) + sorted(
        tests_dir.glob("test_ch_dev*.cpp"))
    for p in files:
        try:
            text = p.read_text(encoding="utf-8", errors="ignore")
        except OSError:
            continue
        for m in re.finditer(r'TEST_CASE\s*\(\s*"((?:[^"\\]|\\.)*)"', text):
            names.append(m.group(1))
        names.extend(_dual_backend_macro_names(text))
    return names


def _int_or_none(v: str):
    try:
        return int(v, 0)
    except ValueError:
        return None


def check(root: pathlib.Path) -> tuple[int, list[str], list[str]]:
    """返回 (rc, errors, notices)。rc: 0 pass / 1 violation / 2 fail-closed."""
    errors: list[str] = []
    notices: list[str] = []
    root = pathlib.Path(root)
    canon_path = root / CANON
    adapter_path = root / ADAPTER
    for p, label in ((canon_path, CANON), (adapter_path, ADAPTER)):
        if not p.is_file():
            print(f"::error::R0 缺登记表 {label}", file=sys.stderr)
            return 2, errors, notices
        fm = read_frontmatter(p.read_text(encoding="utf-8"))
        if not fm.get("evidence", "").startswith(("probe:", "test:")):
            errors.append(f"R0 {label} front-matter 缺合法 evidence:")
    if errors:
        return 1, errors, notices

    canon_text = canon_path.read_text(encoding="utf-8")
    adapter_text = adapter_path.read_text(encoding="utf-8")
    canon_rows, cerr = parse_table(canon_text, CANON_COLS)
    errors.extend(f"R1 规范字段表：{e}" for e in cerr)
    if not canon_rows:
        errors.append("R1 规范字段表无数据行")
    seen = set()
    for r in canon_rows:
        key = (r["profile"], r["stream"], r["field"])
        if key in seen:
            errors.append(f"R1 规范字段重复：{key}")
        seen.add(key)
        if not r["width"] or not r["required"]:
            errors.append(f"R1 规范字段缺 width/required：{key}")
    for key, width in REQUIRED_CANON.items():
        if key not in seen:
            errors.append(f"R1 规范字段缺失必填行：{key}")
        elif width:
            row = next(r for r in canon_rows if (r["profile"], r["stream"], r["field"]) == key)
            if row["width"] != width:
                errors.append(f"R1 {key} width={row['width']} != {width}")

    # R5：PacketChannel opcode 命名空间表（G1）
    pc_tables, pc_err = parse_all_tables(canon_text, PC_COLS)
    errors.extend(pc_err)
    if not pc_tables:
        errors.append("R5 缺 PacketChannel opcode 命名空间表（表头不符或缺失）")
    else:
        pc_rows = [r for t in pc_tables for r in t]
        if not pc_rows:
            errors.append("R5 PacketChannel opcode 命名空间表无数据行")
        seen_canon = set()
        seen_proto = set()
        seen_channel = set()
        for r in pc_rows:
            prof, ch = r["profile"].strip(), r["channel"].strip()
            seen_channel.add((prof, ch))
            if r["width"] != "4":
                errors.append(f"R5 {prof}/{ch} width={r['width']} != 4")
            c = _int_or_none(r["canonical_opcode"])
            if c is None or not (0 <= c <= 15):
                errors.append(f"R5 {prof}/{ch} canonical_opcode 非法：{r['canonical_opcode']}")
            else:
                if (prof, ch, c) in seen_canon:
                    errors.append(f"R5 {prof}/{ch} canonical_opcode 重复：{r['canonical_opcode']}")
                seen_canon.add((prof, ch, c))
            pv = r["protocol_opcode"].strip()
            if pv not in ("-", "—", ""):
                p = _int_or_none(pv)
                if p is None:
                    errors.append(f"R5 {prof}/{ch} protocol_opcode 非法：{pv}")
                else:
                    if (prof, ch, p) in seen_proto:
                        errors.append(f"R5 {prof}/{ch} protocol_opcode 重复：{pv}")
                    seen_proto.add((prof, ch, p))
        for rc in sorted(REQUIRED_PC_CHANNELS):
            if rc not in seen_channel:
                errors.append(f"R5 缺必填通道行：{rc[0]}/{rc[1]}")

    adapter_rows, aerr = parse_table(adapter_text, ADAPTER_COLS)
    errors.extend(f"R2 适配器字段契约表：{e}" for e in aerr)
    capture_names = parse_test_case_names(root)
    for i, r in enumerate(adapter_rows, 1):
        if not all(r[c] for c in ADAPTER_COLS if c != "值"):
            errors.append(f"R2 第 {i} 行有空字段")
        if r["处置"] not in DISPOSITIONS:
            errors.append(f"R2 第 {i} 行处置非法：{r['处置']}")
        cap = r["捕获测试名"]
        if cap and not any(cap in nm for nm in capture_names):
            errors.append(
                f"R3 第 {i} 行捕获测试不在 tests/test_interconnect_*.cpp 或 "
                f"tests/test_ch_cpu*.cpp 或 tests/test_ch_cache*.cpp 或 "
                f"tests/test_ch_dev*.cpp 的真实 TEST_CASE 中：{cap}")
    if not adapter_rows:
        notices.append("R2 适配器字段契约表暂无行（按实施子批逐协议登记）")
    return (1 if errors else 0), errors, notices


def self_test() -> int:
    canon_ok = """---
scope: test
rule: test
evidence: probe:scripts/verify_interconnect_field_contracts.sh
---

# canon

| profile | stream | field | width | required | encoding/reserved | note |
|---|---|---|---|---|---|---|
| MemMapped | rd_req | addr | 32 | yes | - | addr |
| MemMapped | rd_req | opcode | 4 | yes | 0=Get | op |
| MemMapped | rd_req | size | 3 | yes | - | size |
| MemMapped | rd_req | len | 8 | yes | - | len |
| MemMapped | rd_req | burst | 2 | yes | 0=INCR | burst |
| MemMapped | rd_req | id | 4 | yes | - | id |
| MemMapped | rd_beat | data | 32 | yes | - | data |
| MemMapped | rd_beat | resp | 3 | yes | 0=Okay | resp |
| MemMapped | rd_beat | corrupt | 1 | yes | - | corrupt |
| MemMapped | rd_beat | id | 4 | yes | - | id |
| MemMapped | rd_beat | last | 1 | yes | - | last |
| MemMapped | wr_addr | addr | 32 | yes | - | addr |
| MemMapped | wr_addr | opcode | 4 | yes | 0=Get | op |
| MemMapped | wr_addr | size | 3 | yes | - | size |
| MemMapped | wr_addr | len | 8 | yes | - | len |
| MemMapped | wr_addr | burst | 2 | yes | 0=INCR | burst |
| MemMapped | wr_addr | id | 4 | yes | - | id |
| MemMapped | wr_beat | data | 32 | yes | - | data |
| MemMapped | wr_beat | wstrb | 4 | yes | - | strb |
| MemMapped | wr_beat | last | 1 | yes | - | last |
| MemMapped | wr_resp | resp | 3 | yes | 0=Okay | resp |
| MemMapped | wr_resp | corrupt | 1 | yes | - | corrupt |
| MemMapped | wr_resp | id | 4 | yes | - | id |
| StreamLink | link | payload | 32 | yes | - | payload |
| StreamLink | link | last | 1 | yes | - | last |
| PacketChannel | channel | payload | 32 | yes | - | payload |
| PacketChannel | channel | dst | 4 | yes | - | dst |
| PacketChannel | channel | opcode | 4 | yes | 0=Get | op |
| PacketChannel | channel | last | 1 | yes | - | last |

## PacketChannel opcode 命名空间（按协议/通道）

| profile | channel | canonical_opcode | width | protocol_opcode | 协议语义 | 状态 |
|---|---|---|---|---|---|---|
| TL-C | A | 0 | 4 | 0x0 | PutFullData | 已定义 |
| TL-C | B | 6 | 4 | 0x6 | Probe(Block) | 已定义 |
| TL-C | C | 4 | 4 | 0x4 | ProbeAck | 已定义 |
| TL-C | D | 0 | 4 | 0x0 | AccessAck | 已定义 |
| TL-C | E | 0 | 4 | - | 无 opcode | tie 0 |
| CHI | REQ | 0 | 4 | 0x04 | ReadNoSnp | 已定义 |
| CHI | RSP | 0 | 4 | 0x04 | Comp | 已定义 |
| CHI | SNP | 0 | 4 | 0x01 | SnpShared | 已定义 |
| CHI | DAT | 0 | 4 | 0x04 | CompData | 已定义 |
"""
    adapter_ok = """---
scope: test
rule: test
evidence: probe:scripts/verify_interconnect_field_contracts.sh
---

# adapter

| 适配器/组件 | 协议 | 端口字段 | 方向 | 处置 | 值 | 原因 | 错处置后果 | 捕获测试名 | 失效条件 |
|---|---|---|---|---|---|---|---|---|---|
| PilotMemAdapter | pilot_mem | id | in | tie | 0 | 协议无 ID | 错接 | test_dummy_case | - |
"""
    fails = 0
    with tempfile.TemporaryDirectory() as td:
        root = pathlib.Path(td)
        (root / ".rddf/checks").mkdir(parents=True)
        (root / "tests").mkdir(parents=True)
        (root / "tests/test_interconnect_dummy.cpp").write_text(
            'TEST_CASE("test_dummy_case") {}\n', encoding="utf-8")
        (root / CANON).write_text(canon_ok, encoding="utf-8")
        (root / ADAPTER).write_text(adapter_ok, encoding="utf-8")
        rc, errs, _ = check(root)
        if rc != 0:
            print("  ❌ self-test: 合法 fixture 未通过:", errs)
            fails += 1
        else:
            print("  ✅ self-test: 合法 fixture 通过")

        # 投毒 1：缺 evidence
        (root / CANON).write_text(canon_ok.replace("evidence: probe:scripts/verify_interconnect_field_contracts.sh\n", ""), encoding="utf-8")
        rc, _, _ = check(root)
        if rc == 0:
            print("  ❌ self-test: 缺 evidence 未转红")
            fails += 1
        else:
            print("  ✅ self-test: 缺 evidence ⇒ 转红")
        (root / CANON).write_text(canon_ok, encoding="utf-8")

        # 投毒 2：规范字段行缺失（opcode）
        (root / CANON).write_text(canon_ok.replace("| MemMapped | wr_addr | opcode | 4 | yes | 0=Get | op |\n", ""), encoding="utf-8")
        rc, _, _ = check(root)
        if rc == 0:
            print("  ❌ self-test: 缺必填规范字段未转红")
            fails += 1
        else:
            print("  ✅ self-test: 缺必填规范字段 ⇒ 转红")
        (root / CANON).write_text(canon_ok, encoding="utf-8")

        # 投毒 3：捕获测试不存在
        (root / ADAPTER).write_text(adapter_ok.replace("test_dummy_case", "test_missing_xyz"), encoding="utf-8")
        rc, _, _ = check(root)
        if rc == 0:
            print("  ❌ self-test: 捕获测试不存在未转红")
            fails += 1
        else:
            print("  ✅ self-test: 捕获测试不存在 ⇒ 转红")
        (root / ADAPTER).write_text(adapter_ok, encoding="utf-8")

        # 投毒 4：处置枚举非法
        (root / ADAPTER).write_text(adapter_ok.replace("| tie |", "| bogus |"), encoding="utf-8")
        rc, _, _ = check(root)
        if rc == 0:
            print("  ❌ self-test: 非法处置未转红")
            fails += 1
        else:
            print("  ✅ self-test: 非法处置 ⇒ 转红")
        (root / ADAPTER).write_text(adapter_ok, encoding="utf-8")

        # 投毒 5（R3 收紧）：捕获测试名只存在于非 test_interconnect_*.cpp
        (root / "tests/test_interconnect_dummy.cpp").write_text(
            'TEST_CASE("test_dummy_case") {}\n', encoding="utf-8")
        (root / "tests/other.cpp").write_text(
            'TEST_CASE("only_in_other") {}\n', encoding="utf-8")
        (root / ADAPTER).write_text(adapter_ok.replace("test_dummy_case", "only_in_other"), encoding="utf-8")
        rc, _, _ = check(root)
        if rc == 0:
            print("  ❌ self-test: R3 捕获测试限于 test_interconnect_*.cpp 未生效")
            fails += 1
        else:
            print("  ✅ self-test: R3 捕获测试限于 test_interconnect_*.cpp ⇒ 转红")
        (root / ADAPTER).write_text(adapter_ok, encoding="utf-8")

        # 正例（R3 扩展面 · ADR-096 D2）：tests/test_ch_cpu*.cpp 的 TEST_CASE 可作捕获测试
        (root / "tests/test_ch_cpu_dummy.cpp").write_text(
            'TEST_CASE("test_chcpu_case") {}\n', encoding="utf-8")
        (root / ADAPTER).write_text(
            adapter_ok.replace("test_dummy_case", "test_chcpu_case"), encoding="utf-8")
        rc, errs, _ = check(root)
        if rc != 0:
            print("  ❌ self-test: R3 未覆盖 tests/test_ch_cpu*.cpp:", errs)
            fails += 1
        else:
            print("  ✅ self-test: R3 覆盖 tests/test_ch_cpu*.cpp")
        (root / ADAPTER).write_text(adapter_ok, encoding="utf-8")

        # 正例（R3 扩展面 · ADR-098 D1）：tests/test_ch_cache*.cpp 的 TEST_CASE 可作捕获测试
        (root / "tests/test_ch_cache_dummy.cpp").write_text(
            'TEST_CASE("test_chcache_case") {}\n', encoding="utf-8")
        (root / ADAPTER).write_text(
            adapter_ok.replace("test_dummy_case", "test_chcache_case"), encoding="utf-8")
        rc, errs, _ = check(root)
        if rc != 0:
            print("  ❌ self-test: R3 未覆盖 tests/test_ch_cache*.cpp:", errs)
            fails += 1
        else:
            print("  ✅ self-test: R3 覆盖 tests/test_ch_cache*.cpp")
        (root / ADAPTER).write_text(adapter_ok, encoding="utf-8")

        # 正例（Task 8 · 双后端宏）：DUAL_BACKEND_TEST_PAIR 展开为两条 TEST_CASE，
        # 捕获测试名取自 NAME 实参（含跨行相邻字符串字面量拼接）
        (root / "tests/test_ch_dev_dummy.cpp").write_text(
            'TEST_CASE("test_chdev_case") {}\n', encoding="utf-8")
        (root / ADAPTER).write_text(
            adapter_ok.replace("test_dummy_case", "test_chdev_case"), encoding="utf-8")
        rc, errs, _ = check(root)
        if rc != 0:
            print("  ❌ self-test: R3 未覆盖 tests/test_ch_dev*.cpp:", errs)
            fails += 1
        else:
            print("  ✅ self-test: R3 覆盖 tests/test_ch_dev*.cpp")
        (root / ADAPTER).write_text(adapter_ok, encoding="utf-8")

        (root / "tests/test_ch_cache_dummy.cpp").write_text(
            'DUAL_BACKEND_TEST_PAIR(\n'
            '    Dummy,\n'
            '    "test_chcache_macro "\n'
            '    "case",\n'
            '    "[dual]", [&]() {})\n', encoding="utf-8")
        (root / ADAPTER).write_text(
            adapter_ok.replace("test_dummy_case", "test_chcache_macro case"),
            encoding="utf-8")
        rc, errs, _ = check(root)
        if rc != 0:
            print("  ❌ self-test: R3 未解析 DUAL_BACKEND_TEST_PAIR 的 NAME:", errs)
            fails += 1
        else:
            print("  ✅ self-test: R3 解析 DUAL_BACKEND_TEST_PAIR 的 NAME")
        (root / ADAPTER).write_text(adapter_ok, encoding="utf-8")

        # 投毒 6（R5）：width != 4
        (root / CANON).write_text(canon_ok.replace(
            "| TL-C | A | 0 | 4 | 0x0 | PutFullData | 已定义 |",
            "| TL-C | A | 0 | 5 | 0x0 | PutFullData | 已定义 |"), encoding="utf-8")
        rc, _, _ = check(root)
        if rc == 0:
            print("  ❌ self-test: R5 width!=4 未转红")
            fails += 1
        else:
            print("  ✅ self-test: R5 width!=4 ⇒ 转红")
        (root / CANON).write_text(canon_ok, encoding="utf-8")

        # 投毒 7（R5）：canonical_opcode 重复
        (root / CANON).write_text(canon_ok.replace(
            "| TL-C | B | 6 | 4 | 0x6 | Probe(Block) | 已定义 |",
            "| TL-C | B | 6 | 4 | 0x6 | Probe(Block) | 已定义 |\n| TL-C | B | 6 | 4 | 0x5 | Dup | 已定义 |"),
            encoding="utf-8")
        rc, _, _ = check(root)
        if rc == 0:
            print("  ❌ self-test: R5 canonical_opcode 重复未转红")
            fails += 1
        else:
            print("  ✅ self-test: R5 canonical_opcode 重复 ⇒ 转红")
        (root / CANON).write_text(canon_ok, encoding="utf-8")

        # 投毒 8（R5）：缺必填通道
        (root / CANON).write_text(canon_ok.replace(
            "| CHI | DAT | 0 | 4 | 0x04 | CompData | 已定义 |\n", ""), encoding="utf-8")
        rc, _, _ = check(root)
        if rc == 0:
            print("  ❌ self-test: R5 缺必填通道未转红")
            fails += 1
        else:
            print("  ✅ self-test: R5 缺必填通道 ⇒ 转红")
        (root / CANON).write_text(canon_ok, encoding="utf-8")
    return 1 if fails else 0


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", metavar="ROOT")
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args()
    if args.self_test:
        return self_test()
    if not args.check:
        print("usage: --check <root> | --self-test", file=sys.stderr)
        return 2
    rc, errors, notices = check(pathlib.Path(args.check))
    for n in notices:
        print(f"  ℹ️  {n}")
    for e in errors:
        print(f"::error::{e}", file=sys.stderr)
    if rc == 0:
        print("✅ interconnect field contracts: PASS")
    return rc


if __name__ == "__main__":
    sys.exit(main())
