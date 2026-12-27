#!/usr/bin/env python3
"""interconnect_protocol_isolation.py —— L1 协议无关性扫描（ADR-092 D3 / ADR-094 D4）。

判据：
  R0 fail-closed：两张登记表存在；core/** 或 canonical/** 扫描面非空
  R1 词表派生：黑名单 = adapter-field-contracts 的「端口字段」列标识符 + 已登记协议名
      − canonical-fields 的 field/stream/width 集合与规范流控名（`<stream>_valid|_ready`）
      − 显式规范豁免 + 显式协议词表
      （黑名单非空 ⇒ 非空计数断言）
  R2 扫描：`include/interconnect/core/**` + `canonical/**` 剥注释/字符串后，
      精确词边界命中黑名单 ⇒ 红（L2 `proto/**` 豁免；注释/字符串里的协议词不得红）
  R2b L1 禁止项：路由算法 / 一致性状态机 / VC / credit / QoS / 多跳 fabric
  R3 协议目录契约派生（ADR-094 D4）：`proto/` 下目录集合 MUST == 已登记字段契约
      表的协议集合，且每个目录 MUST 含实质 `<proto>_adapter.h` + `<proto>_ports.h`
      ⇒ 四形态投毒：空占位目录 / 有目录无 adapter / 有 adapter 无表行 / 有表行无目录
      ⚠️ **core 级 master 端口面类别（ADR-096 D2）**：字段契约表「协议」列写成
      `core:<name>` ⇒ 该协议是 **core 级 master**（CPU 等）⇒ **不要求**且**禁止**
      `proto/<name>/` 目录（不得建空目录迎合护栏）；投毒：core 级协议建目录 ⇒ 红。
  R4 旧 AXI4 引擎 / 旧方言禁令：`proto/axi4_{full,lite}/**` 与 `examples/interconnect/**`
      MUST NOT 引用旧 `include/axi4/**` 引擎（EngineMS / FullAdapter / LiteAdapter）；
      反向自证 = 注入必红。
  R5 反向自证（--self-test）：注入协议 token 必红；注释/规范字段名/字符串必绿。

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
    "kMaxBeats", "NONSEQ", "SINGLE", "Denied", "TL", "WB", "CHI",
    "sel",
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
# A8：L1 静态译码白名单（core/canonical 只允许这些源文件）
L1_CORE_ALLOWED = {"mem_mapped_core.h", "packet_channel_core.h"}
L1_CANON_ALLOWED = {"fields.h", "mem_mapped.h", "packet_channel.h", "stream_link.h"}

# R4：旧 AXI4 引擎符号（含 include 路径）
OLD_AXI4_ENGINE_TOKENS = ["EngineMS", "FullAdapter", "LiteAdapter"]
OLD_AXI4_INCLUDE_RE = re.compile(r'#\s*include\s*[<"]axi4/')
R4_SCAN_DIRS = [
    "include/interconnect/proto/axi4_full",
    "include/interconnect/proto/axi4_lite",
    "examples/interconnect",
]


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
        # 宽度参数（DW / IDW / SW ...）是规范词表的一部分，不是协议专属字段
        for tok in re.findall(r"[A-Za-z_][A-Za-z0-9_]*", r.get("width", "")):
            canonical.add(tok)
    canonical -= {"", "-"}
    return canonical, arows


def derive_proto_allowed(arows: list) -> set:
    """已登记契约的协议集合（字段契约表「协议」列）。"""
    protos = set()
    for r in arows:
        p = (r.get("协议") or "").strip()
        if p:
            protos.add(p)
    return protos


def derive_blacklist(canonical: set, arows: list, protos: set) -> set:
    tokens = set()
    for r in arows:
        raw = r.get("端口字段", "")
        # 去掉括号注释与端口侧前缀（up./down.）后取标识符
        raw = re.sub(r"（.*?）|\(.*?\)", " ", raw)
        raw = re.sub(r"\b(?:up|down)\.", "", raw)
        # 花括号速记（`prefix_{a,b,c}`）展开为 `prefix_a` / `prefix_b` / ...
        # ⇒ 成员名（`valid` / `count` 等）不当作裸协议专属字段
        def _expand_brace(m):
            prefix, members = m.group(1), m.group(2)
            return " ".join(prefix + "_" + x.strip()
                            for x in members.split(",") if x.strip())
        raw = re.sub(r"([A-Za-z_][A-Za-z0-9_]*)_\{([^{}]*)\}", _expand_brace, raw)
        for tok in re.findall(r"[A-Za-z_][A-Za-z0-9_]*", raw):
            if len(tok) < 2 or tok in canonical or tok in ALLOW:
                continue
            # 规范流控信号 `<canonical stream>_valid / _ready` 属规范词表
            if tok.endswith(("_valid", "_ready")) and tok.rsplit("_", 1)[0] in canonical:
                continue
            tokens.add(tok)
    for tok in EXPLICIT:
        if tok not in canonical and tok not in ALLOW:
            tokens.add(tok)
    for p in protos:
        name = p.split(":", 1)[1] if p.startswith("core:") else p
        if name not in canonical and name not in ALLOW:
            tokens.add(name)
    return tokens


def _r4_scan(root: pathlib.Path) -> list:
    errors = []
    for rel in R4_SCAN_DIRS:
        d = root / rel
        if not d.is_dir():
            continue
        for f in sorted(d.rglob("*")):
            if not f.is_file() or f.suffix not in (".h", ".hpp", ".cpp", ".cc"):
                continue
            raw = f.read_text(encoding="utf-8")
            if OLD_AXI4_INCLUDE_RE.search(raw):
                errors.append(f"R4 {f.relative_to(root)} 引用旧 include/axi4/** 引擎（旧面冻结）")
            code = strip_comments_and_strings(raw)
            for tok in OLD_AXI4_ENGINE_TOKENS:
                m = re.search(r"\b" + re.escape(tok) + r"\b", code)
                if m:
                    line = code[:m.start()].count("\n") + 1
                    errors.append(
                        f"R4 {f.relative_to(root)}:{line} 出现旧 AXI4 引擎符号 '{tok}'")
    return errors


def scan(root: pathlib.Path) -> tuple[int, list[str], list[str]]:
    errors: list[str] = []
    notices: list[str] = []
    root = pathlib.Path(root)
    for rel in (CANON, ADAPTER):
        if not (root / rel).is_file():
            print(f"::error::R0 缺登记表 {rel}", file=sys.stderr)
            return 2, errors, notices
    canonical, arows = parse_tables(root)
    protos = derive_proto_allowed(arows)
    banned = derive_blacklist(canonical, arows, protos)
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

    # R3：L1 静态译码白名单 + 协议目录契约派生（四形态）
    for sub, allowed in (("core", L1_CORE_ALLOWED), ("canonical", L1_CANON_ALLOWED)):
        d = root / "include" / "interconnect" / sub
        if d.is_dir():
            unexpected = sorted(p.name for p in d.glob("*.h") if p.name not in allowed)
            if unexpected:
                errors.append(f"R3 include/interconnect/{sub} 出现白名单外源文件："
                              f"{', '.join(unexpected)}")
    proto_dir = root / "include" / "interconnect" / "proto"
    # ADR-096 D2：core 级 master 类别（`core:<name>`）—— 无 proto/ 目录且禁止建目录
    core_masters = {p.split(":", 1)[1] for p in protos if p.startswith("core:")}
    proto_dirs_expected = {p for p in protos if not p.startswith("core:")}
    dirs = []
    if proto_dir.is_dir():
        dirs = sorted(p.name for p in proto_dir.iterdir() if p.is_dir())
        for dname in dirs:
            if dname in core_masters:
                errors.append(
                    f"R3 core 级 master 不得建 proto/ 目录（ADR-096 D1）：{dname}")
                continue
            if dname not in proto_dirs_expected:
                errors.append(f"R3 协议目录无字段契约表行（有 adapter 无表行）：{dname}")
                continue
            d = proto_dir / dname
            if not (d / f"{dname}_adapter.h").is_file() or not (d / f"{dname}_ports.h").is_file():
                errors.append(
                    f"R3 协议目录缺实质适配器（空占位/缺 {dname}_adapter.h/{dname}_ports.h）：{dname}")
        for p in sorted(proto_dirs_expected):
            if p not in dirs:
                errors.append(f"R3 字段契约表登记了协议但无目录（有表行无目录）：{p}")

    # R4：旧 AXI4 引擎 / 旧方言禁令扫描
    errors.extend(_r4_scan(root))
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
| MemMapped | rd_req | addr | DW | yes | - | x |
| MemMapped | rd_beat | data | DW | yes | - | x |
"""
    adapter = """---
scope: t
rule: t
evidence: probe:scripts/verify_interconnect_protocol_isolation.sh
---
| 适配器/组件 | 协议 | 端口字段 | 方向 | 处置 | 值 | 原因 | 错处置后果 | 捕获测试名 | 失效条件 |
|---|---|---|---|---|---|---|---|---|---|
| A | p | `bogus_proto_field` | in | tie | 0 | x | x | t | - |
| A | p | `wr_obs_{valid,addr,data}` | out | tie | 0 | x | x | t | - |
"""
    with tempfile.TemporaryDirectory() as td:
        root = pathlib.Path(td)
        (root / ".rddf/checks").mkdir(parents=True)
        (root / "include/interconnect/core").mkdir(parents=True)
        (root / CANON).write_text(canon, encoding="utf-8")
        (root / ADAPTER).write_text(adapter, encoding="utf-8")
        # fixture 协议目录 p（实质 adapter/ports）
        pdir = root / "include/interconnect/proto/p"
        pdir.mkdir(parents=True)
        (pdir / "p_adapter.h").write_text("// stub\n", encoding="utf-8")
        (pdir / "p_ports.h").write_text("// stub\n", encoding="utf-8")
        core = root / "include/interconnect/core/mem_mapped_core.h"
        core.write_text("int ok = addr + DW + rd_beat_ready + valid;"
                        " // 规范宽度/流控名与花括号速记成员不误报\n"
                        "// bogus_proto_field 注释里不红\n"
                        "// state_machine routing 注释里不红\n"
                        "const char* s = \"bogus_proto_field\";\n", encoding="utf-8")
        rc, errs, _ = scan(root)
        if rc != 0:
            print("  ❌ self-test: 注释/字符串/规范字段/速记成员被误报", errs)
            fails += 1
        else:
            print("  ✅ self-test: 注释/字符串/规范字段/速记成员不误报")
        core.write_text("int bad = wr_obs_valid;\n", encoding="utf-8")
        rc, _, _ = scan(root)
        if rc == 0:
            print("  ❌ self-test: 花括号速记展开后的协议字段未转红")
            fails += 1
        else:
            print("  ✅ self-test: 花括号速记展开后的协议字段 ⇒ 转红")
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

        # 形态 1：未登记契约的目录（有 adapter 无表行）
        bogus_proto = root / "include/interconnect/proto/bogus_proto"
        bogus_proto.mkdir(parents=True)
        rc, _, _ = scan(root)
        if rc == 0:
            print("  ❌ self-test: 未登记协议目录未转红")
            fails += 1
        else:
            print("  ✅ self-test: 未登记协议目录 ⇒ 转红")
        bogus_proto.rmdir()

        # 形态 2：空占位目录（表内协议 + 目录存在但无 adapter/ports）
        (pdir / "p_adapter.h").unlink()
        (pdir / "p_ports.h").unlink()
        rc, _, _ = scan(root)
        if rc == 0:
            print("  ❌ self-test: 空占位协议目录未转红")
            fails += 1
        else:
            print("  ✅ self-test: 空占位协议目录 ⇒ 转红")
        (pdir / "p_adapter.h").write_text("// stub\n", encoding="utf-8")
        (pdir / "p_ports.h").write_text("// stub\n", encoding="utf-8")

        # 形态 3：有目录无表行
        saved_adapter = (root / ADAPTER).read_text(encoding="utf-8")
        (root / ADAPTER).write_text(
            saved_adapter.replace("| A | p |", "| A | q |"), encoding="utf-8")
        rc, _, _ = scan(root)
        if rc == 0:
            print("  ❌ self-test: 有目录无表行未转红")
            fails += 1
        else:
            print("  ✅ self-test: 有目录无表行 ⇒ 转红")
        (root / ADAPTER).write_text(saved_adapter, encoding="utf-8")

        # 形态 4：有表行无目录
        for f in list(pdir.iterdir()):
            f.unlink()
        pdir.rmdir()
        rc, _, _ = scan(root)
        if rc == 0:
            print("  ❌ self-test: 有表行无目录未转红")
            fails += 1
        else:
            print("  ✅ self-test: 有表行无目录 ⇒ 转红")
        pdir.mkdir(parents=True)
        (pdir / "p_adapter.h").write_text("// stub\n", encoding="utf-8")
        (pdir / "p_ports.h").write_text("// stub\n", encoding="utf-8")

        # R4：旧 AXI4 引擎引用必红（含反向自证）
        axfull = root / "include/interconnect/proto/axi4_full"
        axfull.mkdir(parents=True)
        (axfull / "axi4_full_ports.h").write_text("// stub\n", encoding="utf-8")
        # 先登记表行，使目录检查不干扰 R4 断言
        rows_add = ("| A | axi4_full | awaddr | in | 转接 | - | - | - | t | - |\n")
        (root / ADAPTER).write_text(saved_adapter + rows_add, encoding="utf-8")
        axf = axfull / "axi4_full_adapter.h"
        axf.write_text('#include "axi4/full.h"\n')
        rc, _, _ = scan(root)
        if rc == 0:
            print("  ❌ self-test: 旧 include/axi4/** 引用未转红")
            fails += 1
        else:
            print("  ✅ self-test: 旧 include/axi4/** 引用 ⇒ 转红")
        axf.write_text("struct FullAdapter {};\n")
        rc, _, _ = scan(root)
        if rc == 0:
            print("  ❌ self-test: 旧 AXI4 引擎符号未转红")
            fails += 1
        else:
            print("  ✅ self-test: 旧 AXI4 引擎符号 ⇒ 转红")
        axf.write_text("// 不引用 include/axi4/** 也不提 FullAdapter\n")
        rc, _, _ = scan(root)
        if rc != 0:
            print("  ❌ self-test: R4 还原后未复绿", _)
            fails += 1
        else:
            print("  ✅ self-test: R4 还原后复绿")

        # ADR-096 D2：core 级 master 类别（`core:<name>`）
        #   ① 登记 core 级协议表行、且无 proto/<name>/ 目录 ⇒ 必须复绿
        core_row = ("| CpuCore | core:ch_cpu | addr | in | 转接 | - | - | - | t | - |\n")
        base_adapter = (root / ADAPTER).read_text(encoding="utf-8")
        (root / ADAPTER).write_text(base_adapter + core_row, encoding="utf-8")
        rc, errs, _ = scan(root)
        if rc != 0:
            print("  ❌ self-test: core 级 master（无 proto 目录）未通过:", errs)
            fails += 1
        else:
            print("  ✅ self-test: core 级 master（无 proto 目录）通过")
        #   ② 反向：core 级协议建 proto/<name>/ 目录 ⇒ 必须转红（禁建空目录迎合护栏）
        core_dir = root / "include/interconnect/proto/ch_cpu"
        core_dir.mkdir(parents=True)
        (core_dir / "ch_cpu_adapter.h").write_text("// stub\n", encoding="utf-8")
        (core_dir / "ch_cpu_ports.h").write_text("// stub\n", encoding="utf-8")
        rc, _, _ = scan(root)
        if rc == 0:
            print("  ❌ self-test: core 级 master 建 proto 目录未转红")
            fails += 1
        else:
            print("  ✅ self-test: core 级 master 建 proto 目录 ⇒ 转红")
        for f in list(core_dir.iterdir()):
            f.unlink()
        core_dir.rmdir()
        (root / ADAPTER).write_text(base_adapter, encoding="utf-8")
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
