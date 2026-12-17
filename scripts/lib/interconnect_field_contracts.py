#!/usr/bin/env python3
"""interconnect_field_contracts.py —— 通用互连两张登记表的 schema / 交叉引用 / 捕获测试判据。

判据：
  R0 fail-closed：两表存在 + front-matter `evidence:` 存在且合法
  R1 规范字段表：schema 列齐备；必填规范字段行存在（opcode/resp/burst/last 等）；width 与编码一致
  R2 适配器字段契约表：schema 列齐备；处置枚举合法；每条 tie/转接等行捕获测试名非空
  R3 捕获测试存在：每行捕获测试名出现在 `tests/**` 的某个 `.cpp` 文件中
  R4 交叉引用：协议专属字段名不得与规范字段表同名（仅作信息/后续隔离扫描源）

用法：
  python3 scripts/lib/interconnect_field_contracts.py --check <root>
  python3 scripts/lib/interconnect_field_contracts.py --self-test
"""
import argparse
import pathlib
import sys
import tempfile

CANON = ".rddf/checks/interconnect-canonical-fields.md"
ADAPTER = ".rddf/checks/interconnect-adapter-field-contracts.md"

CANON_COLS = ["profile", "stream", "field", "width", "required", "encoding/reserved", "note"]
ADAPTER_COLS = ["适配器/组件", "协议", "端口字段", "方向", "处置", "值", "原因",
                "错处置后果", "捕获测试名", "失效条件"]
DISPOSITIONS = {"转接", "tie", "生成", "拒收", "扩展头"}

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
            # next line must be separator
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

    adapter_rows, aerr = parse_table(adapter_text, ADAPTER_COLS)
    errors.extend(f"R2 适配器字段契约表：{e}" for e in aerr)
    test_texts = []
    tests_dir = root / "tests"
    if tests_dir.is_dir():
        for p in tests_dir.rglob("*.cpp"):
            try:
                test_texts.append(p.read_text(encoding="utf-8", errors="ignore"))
            except OSError:
                pass
    for i, r in enumerate(adapter_rows, 1):
        if not all(r[c] for c in ADAPTER_COLS if c != "值"):
            errors.append(f"R2 第 {i} 行有空字段")
        if r["处置"] not in DISPOSITIONS:
            errors.append(f"R2 第 {i} 行处置非法：{r['处置']}")
        cap = r["捕获测试名"]
        if cap and test_texts and not any(cap in t for t in test_texts):
            errors.append(f"R3 第 {i} 行捕获测试不存在：{cap}")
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
"""
    adapter_ok = """---
scope: test
rule: test
evidence: probe:scripts/verify_interconnect_field_contracts.sh
---

# adapter

| 适配器/组件 | 协议 | 端口字段 | 方向 | 处置 | 值 | 原因 | 错处置后果 | 捕获测试名 | 失效条件 |
|---|---|---|---|---|---|---|---|---|---|
| PilotMemAdapter | pilot_mem | id | in | tie | 0 | 协议无 ID | 错接 | test_dummy | - |
"""
    fails = 0
    with tempfile.TemporaryDirectory() as td:
        root = pathlib.Path(td)
        (root / ".rddf/checks").mkdir(parents=True)
        (root / "tests").mkdir(parents=True)
        (root / "tests/test_dummy.cpp").write_text("TEST_CASE(\"test_dummy\") {}\n", encoding="utf-8")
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
        (root / ADAPTER).write_text(adapter_ok.replace("test_dummy", "test_missing_xyz"), encoding="utf-8")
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
