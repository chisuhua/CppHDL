#!/usr/bin/env python3
"""interconnect_protocol_isolation.py —— L1 协议无关性扫描（ADR-092 D3 / A1）。

判据：
  R0 fail-closed：两张登记表存在；core/** 或 canonical/** 扫描面非空
  R1 词表派生：黑名单 = adapter-field-contracts 的「端口字段」列标识符
      − canonical-fields 的 field/stream 集合 − 显式规范豁免 + 显式协议词表
      （黑名单非空 ⇒ 非空计数断言）
  R2 扫描：`include/interconnect/core/**` + `canonical/**` 剥注释/字符串后，
      精确词边界命中黑名单 ⇒ 红（L2 `proto/**` 豁免；注释/字符串里的协议词不得红）
  R3 反向自证（--self-test）：注入协议 token 必红；注释/规范字段名/字符串必绿。

用法：
  python3 scripts/lib/interconnect_protocol_isolation.py --check <root>
  python3 scripts/lib/interconnect_protocol_isolation.py --self-test
"""
import argparse
import pathlib
import re
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from fsm_wiring import strip_comments_and_strings  # noqa: E402

CANON = ".rddf/checks/interconnect-canonical-fields.md"
ADAPTER = ".rddf/checks/interconnect-adapter-field-contracts.md"

# 显式豁免：canonical profile 自身允许出现的标准类型/参数名（非协议专属字段）
ALLOW = {
    "ExtraHeader", "MemMapped", "StreamLink", "PacketChannel", "INCR", "FIXED",
    "WRAP", "DecErr", "Okay", "Get", "PutFull", "PutPartial", "HAS_KEEP",
    "HAS_STRB", "HAS_USER", "false", "true", "all", "ones", "SW",
}
# 显式协议词表（补充派生；来源 = 三 pilot 协议名/端口前缀）
EXPLICIT = [
    "pilot_mem", "pilot_noc", "axi4_stream", "tdata", "tvalid", "tready",
    "tlast", "tkeep", "tstrb", "tuser", "rd_cmd", "wr_cmd", "rd_rsp", "wr_rsp",
    "wr_dat", "ch0", "ch1", "rev",
]
# A5/A8：L1 禁止项词表（一致性状态机 / 路由算法 / VC / credit / QoS / 多跳 fabric）
L1_FORBIDDEN = [
    "state_machine", "coherence", "coherent", "coherence_engine",
    "router", "routing", "path_calc", "adaptive", "vc_alloc",
    "credit", "qos", "multihop", "flit",
]
# A8：L1 静态译码白名单（core/canonical 只允许这些源文件）+ 未实施协议占位守卫
L1_CORE_ALLOWED = {"mem_mapped_core.h", "packet_channel_core.h"}
L1_CANON_ALLOWED = {"fields.h", "mem_mapped.h", "packet_channel.h", "stream_link.h"}
PROTO_ALLOWED = {"pilot_mem", "axi4_stream", "pilot_noc"}


def parse_tables(root: pathlib.Path):
    canon_text = (root / CANON).read_text(encoding="utf-8")
    adapter_text = (root / ADAPTER).read_text(encoding="utf-8")

    def rows(text, first_header):
        lines = text.splitlines()
        out = []
        for idx, line in enumerate(lines):
            s = line.strip()
            if not s.startswith("|"):
                continue
            cells = [c.strip() for c in s.strip("|").split("|")]
            if cells and cells[0] == first_header:
                header = cells
                for r in lines[idx + 2:]:
                    rs = r.strip()
                    if not rs.startswith("|"):
                        break
                    rc = [c.strip() for c in rs.strip("|").split("|")]
                    if len(rc) == len(header):
                        out.append(dict(zip(header, rc)))
                break
        return out

    crows = rows(canon_text, "profile")
    arows = rows(adapter_text, "适配器/组件")
    canonical = set()
    for r in crows:
        canonical.add(r.get("field", "").strip())
        canonical.add(r.get("stream", "").strip())
    canonical -= {"", "-"}
    return canonical, arows


def derive_blacklist(canonical: set, arows: list) -> set:
    tokens = set()
    for r in arows:
        raw = r.get("端口字段", "")
        # 去掉括号注释后取标识符
        raw = re.sub(r"（.*?）|\(.*?\)", " ", raw)
        for tok in re.findall(r"[A-Za-z_][A-Za-z0-9_]*", raw):
            if tok not in canonical and tok not in ALLOW:
                tokens.add(tok)
    for tok in EXPLICIT:
        if tok not in canonical and tok not in ALLOW:
            tokens.add(tok)
    return tokens


def scan(root: pathlib.Path) -> tuple[int, list[str], list[str]]:
    errors: list[str] = []
    notices: list[str] = []
    root = pathlib.Path(root)
    for rel in (CANON, ADAPTER):
        if not (root / rel).is_file():
            print(f"::error::R0 缺登记表 {rel}", file=sys.stderr)
            return 2, errors, notices
    canonical, arows = parse_tables(root)
    banned = derive_blacklist(canonical, arows)
    if not banned:
        errors.append("R1 黑名单派生为空（⇒ 空转恒绿：非空计数断言失败）")
        return 1, errors, notices
    notices.append(f"R1 黑名单 {len(banned)} 项：{', '.join(sorted(banned)[:12])}...")

    targets = []
    for sub in ("core", "canonical"):
        d = root / "include" / "interconnect" / sub
        if d.is_dir():
            targets.extend(sorted(d.rglob("*.h")))
    if not targets:
        errors.append("R0 include/interconnect/core|canonical 扫描面为空")
        return 1, errors, notices

    pat = re.compile(r"\b(" + "|".join(sorted(map(re.escape, banned))) + r")\b")
    fpat = re.compile(r"\b(" + "|".join(sorted(map(re.escape, L1_FORBIDDEN))) + r")\b")
    for f in targets:
        code = strip_comments_and_strings(f.read_text(encoding="utf-8"))
        m = pat.search(code)
        if m:
            line = code[:m.start()].count("\n") + 1
            errors.append(f"R2 {f.relative_to(root)}:{line} 出现协议专属词 '{m.group(1)}'"
                          "（L1/canonical MUST 协议无关）")
        fm = fpat.search(code)
        if fm:
            line = code[:fm.start()].count("\n") + 1
            errors.append(f"R2b {f.relative_to(root)}:{line} 出现 L1 禁止项 '{fm.group(1)}'"
                          "（L1 MUST NOT 含路由算法/一致性状态机/VC/credit/QoS/多跳 fabric）")

    # R3：L1 静态译码白名单 + 未实施协议占位守卫
    for sub, allowed in (("core", L1_CORE_ALLOWED), ("canonical", L1_CANON_ALLOWED)):
        d = root / "include" / "interconnect" / sub
        if d.is_dir():
            unexpected = sorted(p.name for p in d.glob("*.h") if p.name not in allowed)
            if unexpected:
                errors.append(f"R3 include/interconnect/{sub} 出现白名单外源文件："
                              f"{', '.join(unexpected)}")
    proto_dir = root / "include" / "interconnect" / "proto"
    if proto_dir.is_dir():
        unexpected = sorted(p.name for p in proto_dir.iterdir()
                            if p.is_dir() and p.name not in PROTO_ALLOWED)
        if unexpected:
            errors.append("R3 未实施协议占位适配器目录（禁止）："
                          f"{', '.join(unexpected)}")
    return (1 if errors else 0), errors, notices


def self_test() -> int:
    fails = 0
    canon = """---
scope: t
rule: t
evidence: probe:scripts/verify_interconnect_protocol_isolation.sh
---
| profile | stream | field | width | required | encoding/reserved | note |
|---|---|---|---|---|---|---|
| MemMapped | rd_req | addr | 32 | yes | - | x |
"""
    adapter = """---
scope: t
rule: t
evidence: probe:scripts/verify_interconnect_protocol_isolation.sh
---
| 适配器/组件 | 协议 | 端口字段 | 方向 | 处置 | 值 | 原因 | 错处置后果 | 捕获测试名 | 失效条件 |
|---|---|---|---|---|---|---|---|---|---|
| A | p | `bogus_proto_field` | in | tie | 0 | x | x | t | - |
"""
    with tempfile.TemporaryDirectory() as td:
        root = pathlib.Path(td)
        (root / ".rddf/checks").mkdir(parents=True)
        (root / "include/interconnect/core").mkdir(parents=True)
        (root / CANON).write_text(canon, encoding="utf-8")
        (root / ADAPTER).write_text(adapter, encoding="utf-8")
        core = root / "include/interconnect/core/mem_mapped_core.h"
        core.write_text("int ok = addr; // bogus_proto_field 注释里不红\n"
                        "// state_machine routing 注释里不红\n"
                        "const char* s = \"bogus_proto_field\";\n", encoding="utf-8")
        rc, _, _ = scan(root)
        if rc != 0:
            print("  ❌ self-test: 注释/字符串/规范字段被误报")
            fails += 1
        else:
            print("  ✅ self-test: 注释/字符串/规范字段不误报")
        core.write_text("int bad = bogus_proto_field;\n", encoding="utf-8")
        rc, _, _ = scan(root)
        if rc == 0:
            print("  ❌ self-test: 协议 token 未转红")
            fails += 1
        else:
            print("  ✅ self-test: 协议 token ⇒ 转红")
        core.write_text("int routing_engine = coherence;\n", encoding="utf-8")
        rc, _, _ = scan(root)
        if rc == 0:
            print("  ❌ self-test: L1 禁止项（路由/一致性）未转红")
            fails += 1
        else:
            print("  ✅ self-test: L1 禁止项（路由/一致性）⇒ 转红")
        core.write_text("int ok = addr;\n", encoding="utf-8")
        bogus_proto = root / "include/interconnect/proto/bogus_proto"
        bogus_proto.mkdir(parents=True)
        rc, _, _ = scan(root)
        if rc == 0:
            print("  ❌ self-test: 未实施协议占位目录未转红")
            fails += 1
        else:
            print("  ✅ self-test: 未实施协议占位目录 ⇒ 转红")
        bogus_proto.rmdir()
        rc, _, _ = scan(root)
        if rc != 0:
            print("  ❌ self-test: 还原后未复绿")
            fails += 1
        else:
            print("  ✅ self-test: 还原后复绿")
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
    rc, errors, notices = scan(pathlib.Path(args.check))
    for n in notices:
        print(f"  ℹ️  {n}")
    for e in errors:
        print(f"::error::{e}", file=sys.stderr)
    if rc == 0:
        print("✅ interconnect protocol isolation: PASS")
    return rc


if __name__ == "__main__":
    sys.exit(main())
