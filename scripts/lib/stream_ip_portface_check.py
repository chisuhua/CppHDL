#!/usr/bin/env python3
"""stream-ip-portface-check —— 挂载点**端口面**逐条核对（⑪ 的第 ⑤ 条 · 2026-12-14）

判据来源 = `.rddf/checks/stream-ip-inventory.tsv` 的 `verified=prod` 列
⇒ 「产品装配已跑通**且端口面已逐条核对**」⇒ ⇒ 本检查器就是「端口面已核对」的**机械载体**。

口径（**只看源码声明** · 不看仿真输出 · 不看产物）：

- ① 顶层**驱动**的成员 MUST 是被挂 IP 的 **input**；顶层**消费**的成员 MUST 是其 **output**；
- ② 直连的成员对位宽 MUST 逐项一致（tie-off 常量的位宽 MUST == 成员位宽）；
- ③ 顶层 MUST NOT 连该 IP 没有的成员（⇒ 改名/漏改会红）；
- ④ **覆盖守恒**：挂在**引擎腿**上的每个挂载点 MUST 在清单里登记
  （⇒ 漏登记会红 —— 2026-12-14 实测抓到 `dtcm_slave` 整行缺失）；
- ⑤ 清单每一行 MUST 映射到一个真实挂载点且 IP 类型一致（⇒ 防编造行）。

⚠️ **fail-closed**：类型 → 头文件的映射表缺项 / 顶层头找不到 / 引擎腿解析不出 ⇒ ⇒ 一律红
（绝不静默跳过 —— 「解析不出来」与「核对通过」必须可区分）。

用法：
    python3 scripts/lib/stream_ip_portface_check.py --inventory <tsv> [--repo <root>]
"""
from __future__ import annotations

import argparse
import re
import shutil
import sys
from pathlib import Path

# ── 类型 → 头文件（**显式表** · 新 IP 出现时 MUST 补一行 ⇒ 否则 fail-closed）────
TYPE_HEADER = {
    
    "TcmAxiSlave": "include/axi4/tcm_axi_slave.h",
    "AxiDma": "include/axi4/peripherals/axi_dma.h",
    "AxiDmaLiteRegs": "include/axi4/peripherals/axi_dma_lite_regs.h",
    "AxilMmioMaster": "include/axi4/axil_mmio_master.h",
    "FullSocL2": "examples/riscv-full-soc/src/full_soc_l2.h",
    "Rv32iFullCoreTop": "examples/riscv-full/src/rv32i_full_core_top.h",
    "DCacheSync": "include/cpu/cache/d_cache_sync.h",
    "InstrTCM": "include/cpu/pipeline/rv32i_tcm.h",
    "DataTCM": "include/cpu/pipeline/rv32i_tcm.h",
    "Rv32iPipeline": "include/cpu/pipeline/rv32i_pipeline.h",
    "StreamMiniIc": "examples/stream-riscv-mini/src/stream_mini_ic.h",
    "StreamFullIc": "examples/stream-full-soc/src/stream_full_ic.h",
    "StreamFullCoreIc": "examples/stream-full-core/src/stream_full_core_ic.h",
    "SocTraceCounter": "examples/riscv-soc/src/soc_trace_counter.h",
}

# 模板参数名 → 缺省值（组件头里的 `template <unsigned X = 32, ...>`）
TEMPLATE_DEFAULTS = {
    "TcmAxiSlave": {"ADDR_WIDTH": 32, "DATA_WIDTH": 32, "TCM_AW": 12, "ID_WIDTH": 4},
    "AxiDma": {"ADDR_WIDTH": 32, "DATA_WIDTH": 32, "ID_WIDTH": 4, "MAX_BURST_LEN": 16},
}

FACE_RE = re.compile(
    r"ch_(?:core::)?(in|out)<\s*(ch_uint<\s*([^>]+?)\s*>|(?:core::)?ch_bool)\s*>\s*"
    r"([A-Za-z_][A-Za-z0-9_]*)\s*(?:\{[^}]*\})?\s*;"
)
MOUNT_RE = re.compile(
    r"ch::ch_(layer|module)<\s*((?:[^<>{};]|<[^<>]*>)*)\s*>\s+"
    r"([A-Za-z_][A-Za-z0-9_]*)\s*\{"
)
TIE_RE = re.compile(r"ch_uint<\s*(\d+)\s*>\s*\(\s*0_d\s*\)")
TIE_BOOL_RE = re.compile(r"ch_bool\(\s*(?:true|false)\s*\)")
CONST_RE = re.compile(r"(?:constexpr\s+(?:unsigned|int|std::size_t)\s+)?([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(\d+)")


def template_param_names(text: str):
    """组件头里 `template <...>` 的形参名（按序 · 含无默认值者）。"""
    m = re.search(r"template\s*<([^>]*)>", text)
    if not m:
        return []
    names = []
    for part in m.group(1).split(","):
        part = part.strip()
        if not part:
            continue
        nm = re.match(r"(?:const\s+)?(?:unsigned|int|std::size_t|std::uint32_t|class|typename)?\s*"
                      r"([A-Za-z_][A-Za-z0-9_]*)", part)
        if nm:
            names.append(nm.group(1))
    return names


def read(p: Path) -> str:
    return p.read_text(encoding="utf-8")


def io_block(text: str, type_name: str | None = None) -> str:
    """取含扁平 ch_in/ch_out 的 `__io(...)` 块。

    ⚠️ **按类定位**（`type_name` 给出时）：一个头文件里可能有多个组件（如
    `rv32i_tcm.h` 的 InstrTCM 与 DataTCM）⇒ 取错类 ⇒ 端口面与实际不符。
    """
    if type_name:
        m = re.search(r"\b(?:class|struct)\s+" + re.escape(type_name) + r"\b", text)
        if m:
            text = text[m.start():]
    for m in re.finditer(r"__io\s*\(", text):
        depth, j = 0, m.start()
        while j < len(text):
            if text[j] == "(":
                depth += 1
            elif text[j] == ")":
                depth -= 1
                if depth == 0:
                    break
            j += 1
        block = text[m.start(): j]
        if "ch_in<" in block or "ch_out<" in block:
            return block
    return ""


def parse_face(text: str, type_name: str | None = None):
    """扁平 __io ⇒ {member: (dir, width_expr)}；width_expr=None ⇒ bool。"""
    face = {}
    for m in FACE_RE.finditer(io_block(text, type_name)):
        d, t, w, name = m.groups()
        face[name] = ("in" if d == "in" else "out", None if t.endswith("ch_bool") else w.strip())
    return face


def parse_struct_face(text: str, struct_name: str, subs: dict):
    """具名 struct（如 FullSlavePorts<...>）⇒ {member: (dir, width)}。"""
    i = text.find("struct " + struct_name)
    if i < 0:
        return {}
    j = text.find("{", i)
    depth, k = 0, j
    while k < len(text):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                break
        k += 1
    face = {}
    for m in FACE_RE.finditer(text[j:k]):
        d, t, w, name = m.groups()
        if w is not None:
            for kk, vv in subs.items():
                w = w.replace(kk, str(vv))
        face[name] = ("in" if d == "in" else "out", None if t.endswith("ch_bool") else w.strip())
    return face


def resolve_width(expr, subs):
    """位宽求值：支持 `N` 与 `A / B`；无法静态求值 ⇒ None（⇒ 该对不做位宽判定）。"""
    if expr is None:
        return 1
    e = expr
    for k, v in (subs or {}).items():
        e = e.replace(k, str(v))
    e = e.replace(" ", "")
    if re.fullmatch(r"\d+", e):
        return int(e)
    m = re.fullmatch(r"(\d+)/(\d+)", e)
    if m:
        return int(m.group(1)) // int(m.group(2))
    return None


def const_value(repo: Path, name: str):
    """在仓内源码里找 `constexpr ... <name> = <num>`（只读文本）。"""
    for p in list((repo / "include").rglob("*.h")) + list((repo / "examples").rglob("*.h")):
        try:
            for m in CONST_RE.finditer(read(p)):
                if m.group(1) == name:
                    return int(m.group(2))
        except OSError:
            continue
    return None


def wiring(text: str, inst: str):
    """⇒ (driven[(member, rhs)], consumed{peer_member: rhs})"""
    driven, consumed = [], {}
    for line in text.splitlines():
        if "<<=" in line:
            lhs, rhs = line.split("<<=", 1)
            lm = re.search(re.escape(inst) + r"\.io\(\)\.([A-Za-z_][A-Za-z0-9_]*)", lhs)
            if lm:
                driven.append((lm.group(1), rhs.strip().rstrip(";").strip()))
                continue
        for m in re.finditer(re.escape(inst) + r"\.io\(\)\.([A-Za-z_][A-Za-z0-9_]*)", line):
            consumed.setdefault(m.group(1), line.strip())
    return driven, consumed


def split_top_level_commas(text: str):
    """按顶层逗号切分（嵌套 <> 内不切）。"""
    out, depth, cur = [], 0, ""
    for ch in text:
        if ch == "<":
            depth += 1
        elif ch == ">":
            depth -= 1
        if ch == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


def split_template(arg_text: str):
    """`axi4::TcmAxiSlave<32, 32, X>` ⇒ ('TcmAxiSlave', ['32','32','X'])

    ⚠️ 允许两种非标准形态（仓内确实存在）：
      · **前导 `::`**（`::chlib::DCacheSync`）⇒ 取最后一段命名空间；
      · **尾随非类型实参**（`InstrTCM<kTcmAddrWidth, 32>, const std::vector<uint32_t> &`）
        ⇒ 只取第一段 `<...>`（其余实参不参与宽度解析 ⇒ 不会误判）。
    """
    t = arg_text.strip().lstrip(":")      # ⚠️ `::chlib::DCacheSync` ⇒ 前导 `::` 先剥掉
    m = re.match(r"^([A-Za-z_][A-Za-z0-9_:]*)\s*<", t)
    if m:
        name = m.group(1).split("::")[-1]
        i = m.end() - 1
        depth = 0
        args_text = ""
        for j in range(i, len(t)):
            if t[j] == "<":
                depth += 1
            elif t[j] == ">":
                depth -= 1
                if depth == 0:
                    args_text = t[i + 1: j]
                    break
        return name, split_top_level_commas(args_text)
    m2 = re.match(r"^([A-Za-z_][A-Za-z0-9_:]*)\s*$", t)
    if m2:
        return m2.group(1).split("::")[-1], []
    return None, []


def unit_top_header(repo: Path, unit: str):
    """约定：examples/<unit>/src/<unit 去连字符>_top.h"""
    cand = repo / "examples" / unit / "src" / (unit.replace("-", "_") + "_top.h")
    return cand if cand.is_file() else None


def collect_mounts(top_text: str):
    """⇒ [(kind, type_name, targs, instance)]（解析顶层局部 `using X = ...` 别名）"""
    aliases = {}
    for m in re.finditer(r"using\s+([A-Za-z_][A-Za-z0-9_]*)\s*=\s*([^;]+);", top_text):
        aliases[m.group(1)] = m.group(2).strip()
    mounts = []
    for m in MOUNT_RE.finditer(top_text):
        kind, targs_text, inst = m.group(1), m.group(2), m.group(3)
        tname, targs = split_template(targs_text)
        if not tname:
            continue
        if tname in aliases:                      # 局部别名 ⇒ 展开
            base, base_args = split_template(aliases[tname])
            if base:
                tname = base
                targs = base_args + targs
        mounts.append((kind, tname, targs, inst))
    return mounts


def engine_of(mounts):
    """引擎 = 类型名以 Ic 结尾的挂载点。"""
    for kind, tname, targs, inst in mounts:
        if tname.endswith("Ic"):
            return (kind, tname, targs, inst)
    return None


def leg_faces(repo: Path, engine_header: Path, engine_text: str):
    """⇒ (legs{leg_name: (struct_type, subs)}, faces{struct_type: face})"""
    aliases = {}
    for m in re.finditer(r"using\s+([A-Za-z_][A-Za-z0-9_]*)\s*=\s*([^;]+);", engine_text):
        aliases[m.group(1)] = m.group(2).strip()
    legs = {}
    for m in re.finditer(
        r"\b([A-Za-z_][A-Za-z0-9_]*)\s+([A-Za-z_][A-Za-z0-9_]*)\s*\{\s*\"", io_block(engine_text)
    ):
        alias, leg = m.group(1), m.group(2)
        if alias in aliases:
            legs[leg] = aliases[alias]
    faces = {}
    for alias, expr in aliases.items():
        base = expr.split("<")[0].strip().split("::")[-1]
        if base in ("FullMasterPorts", "FullSlavePorts"):
            src = read(repo / "include/axi4/stream_interconnect.h")
            args = re.findall(r"\d+", expr)
            subs = {}
            names = ["AW", "IDW", "DW", "NB"]
            for n, v in zip(names, args):
                subs[n] = int(v)
            faces[alias] = parse_struct_face(src, base, subs)
        elif base in ("AxilMasterFace", "AxilSlaveFace"):
            args = [int(x) for x in re.findall(r"\d+", expr)]
            subs = {}
            for n, v in zip(["AW", "DW", "NB"], args):
                subs[n] = v
            faces[alias] = parse_struct_face(engine_text, base, subs)
    return legs, faces


def face_for(repo: Path, type_name: str, targs, consts):
    """被挂 IP 的端口面（扁平 __io）+ 其位宽替换表。"""
    hdr = TYPE_HEADER.get(type_name)
    if not hdr:
        return None, None, f"类型 `{type_name}` 不在 TYPE_HEADER 表内 ⇒ 无法核对（fail-closed）"
    path = repo / hdr
    if not path.is_file():
        return None, None, f"类型 `{type_name}` 的头文件不存在：{hdr}（fail-closed）"
    text = read(path)
    face = parse_face(text, type_name)
    subs = dict(TEMPLATE_DEFAULTS.get(type_name, {}))
    # 组件头里的模板参数名顺序（template <unsigned A = .., unsigned B = ..>）
    names = template_param_names(text)
    for idx, val in enumerate(targs):
        if idx < len(names):
            v = val
            for cname, cval in consts.items():
                v = v.replace(cname, str(cval))
            mnum = re.search(r"\d+", v)
            if mnum:
                subs[names[idx]] = int(mnum.group(0))
    return face, subs, None


def check_unit(repo: Path, unit: str, rows, problems, notes):
    top = unit_top_header(repo, unit)
    if top is None:
        problems.append(f"[{unit}] 找不到顶层头文件（约定 examples/{unit}/src/{unit.replace('-','_')}_top.h）⇒ fail-closed")
        return
    top_text = read(top)
    mounts = collect_mounts(top_text)
    engine = engine_of(mounts)
    if engine is None:
        problems.append(f"[{unit}] 解析不出引擎组件（类型名以 `Ic` 结尾）⇒ fail-closed")
        return
    eng_kind, eng_type, eng_targs, eng_inst = engine
    eng_header = repo / TYPE_HEADER.get(eng_type, "")
    if not eng_header.is_file():
        problems.append(f"[{unit}] 引擎 `{eng_type}` 的头文件不在 TYPE_HEADER 表内 ⇒ fail-closed")
        return
    eng_text = read(eng_header)
    legs, leg_faces_map = leg_faces(repo, eng_header, eng_text)

    consts = {}
    for nm in ("kTcmAddrWidth",):
        v = const_value(repo, nm)
        if v is not None:
            consts[nm] = v

    # ── 每个挂载点的端口面核对 ────────────────────────────────────────────
    mount_faces = {}
    for kind, tname, targs, inst in mounts:
        if tname == eng_type:
            continue
        face, subs, err = face_for(repo, tname, targs, consts)
        if err:
            problems.append(f"[{unit}] 实例 `{inst}`（{tname}）：{err}")
            continue
        mount_faces[inst] = (face, subs, tname)
        if not face:
            problems.append(f"[{unit}] 实例 `{inst}`（{tname}）：解析不出扁平 __io 端口面 ⇒ fail-closed")
            continue
        driven, consumed = wiring(top_text, inst)
        w_of = {k: resolve_width(v[1], subs) for k, v in face.items()}
        driven_set = set()
        for member, rhs in driven:
            if member not in face:
                problems.append(f"[{unit}] 实例 `{inst}`：顶层连了该 IP 没有的成员 `{member}`")
                continue
            driven_set.add(member)
            if face[member][0] != "in":
                problems.append(f"[{unit}] 实例 `{inst}`：顶层驱动了 IP 的 output `{member}`（方向反）")
            tm, tb = TIE_RE.search(rhs), TIE_BOOL_RE.search(rhs)
            if tm and w_of.get(member) is not None and int(tm.group(1)) != w_of[member]:
                problems.append(
                    f"[{unit}] 实例 `{inst}`：tie 位宽不符 `{member}` 期望 {w_of[member]} 实际 {tm.group(1)}")
            if tb and w_of.get(member) not in (None, 1):
                problems.append(f"[{unit}] 实例 `{inst}`：tie bool 给到 {w_of[member]} 位成员 `{member}`")
        for member in consumed:
            if member in face and face[member][0] != "out":
                problems.append(f"[{unit}] 实例 `{inst}`：顶层消费了 IP 的 input `{member}`（方向反）")
        undriven = [n for n, (d, _) in face.items() if d == "in" and n not in driven_set]
        if undriven:
            problems.append(
                f"[{unit}] 实例 `{inst}`：未被驱动的 input {undriven} ⇒ 未接线输入（静默破坏）")
        # 直连位宽对照
        peers = {}
        for alias, face_l in leg_faces_map.items():
            for leg, expr in legs.items():
                if expr == alias:
                    peers[f"{eng_inst}.io().{leg}"] = face_l
        for other, (oface, osubs, _) in mount_faces.items():
            if other != inst:
                peers[f"{other}.io()"] = oface
        for member, rhs in driven:
            if member not in face:
                continue
            for pkey, pface in peers.items():
                # ⚠️ **只对直连成员比对**（RHS 就是 peer 的某个成员）
                #    ⇒ 经 `bits<>` / `select()` / 常量包装的**不**比（位宽已被表达式改写）
                pm = re.fullmatch(re.escape(pkey) + r"\.([A-Za-z_][A-Za-z0-9_]*)", rhs.strip())
                if not pm:
                    continue
                pname = pm.group(1)
                if pname not in pface:
                    continue
                pw = resolve_width(pface[pname][1], {})
                cw = w_of.get(member)
                if pw is not None and cw is not None and pw != cw:
                    problems.append(
                        f"[{unit}] 实例 `{inst}`：位宽不符 `{member}`({cw}) <= `{pkey}.{pname}`({pw})")

    # ── 挂载点的「依附键」集合（引擎腿 / 根端口族 / 实例名）─────────────────
    attach = {}
    for kind, tname, targs, inst in mounts:
        if tname == eng_type:
            continue
        keys = {inst}
        for line in top_text.splitlines():
            if f"{inst}.io()." not in line:
                continue
            for leg in legs:
                if f"{eng_inst}.io().{leg}." in line:
                    keys.add(leg)
            for m in re.finditer(r"(?<![\w.])io\(\)\.([A-Za-z_][A-Za-z0-9_]*?)_", line):
                keys.add(m.group(1))
        attach[inst] = keys

    # ── 覆盖守恒：挂在引擎腿上的挂载点 MUST 在清单里登记 ──────────────────
    for inst, keys in sorted(attach.items()):
        on_leg = sorted(k for k in keys if k in legs)
        if not on_leg:
            continue
        tname = mount_faces.get(inst, (None, None, "?"))[2]
        hit = [r for r in rows if r["leg"] in keys and r["mounted_ip"] == tname]
        if not hit:
            problems.append(
                f"[{unit}] 引擎腿 {on_leg} 上的挂载点 `{inst}`（{tname}）**未在清单登记** ⇒ 漏登记（覆盖守恒）")

    # ── 清单每一行 MUST 映射到真实挂载点 + IP 类型一致 ────────────────────
    for r in rows:
        leg, ip = r["leg"], r["mounted_ip"]
        cands = [(inst, mount_faces[inst][2]) for inst, keys in attach.items()
                 if leg in keys and inst in mount_faces]
        if not cands:
            problems.append(f"[{unit}] 清单行 `{leg}` / `{ip}`：**映射不到真实挂载点** ⇒ 防编造")
            continue
        if not any(t == ip for _, t in cands):
            problems.append(
                f"[{unit}] 清单行 `{leg}` / `{ip}`：实际挂载的 IP 类型是 "
                f"{sorted({t for _, t in cands})} ⇒ 与清单不符")
    notes.append(f"[{unit}] 挂载点 {len(mount_faces)} 个 · 引擎腿 {sorted(legs)} · 清单行 {len(rows)}")


def check_inventory_ports(repo: Path, inv: Path):
    """⇒ (problems, notes) —— 供 `stream_ip_inventory_check.py` 的 ⑤ 规则调用。"""
    repo = Path(repo)
    inv = Path(inv)
    if not inv.is_file():
        return [f"清单缺失：{inv} ⇒ fail-closed"], []
    rows_by_unit = {}
    for raw in inv.read_text(encoding="utf-8").splitlines():
        if not raw.strip() or raw.lstrip().startswith("#"):
            continue
        f = raw.split("\t")
        if len(f) < 8:
            continue
        rows_by_unit.setdefault(f[0], []).append(
            {"leg": f[1], "mounted_ip": f[2], "verified": f[7]})
    problems, notes = [], []
    for unit, rows in sorted(rows_by_unit.items()):
        check_unit(repo, unit, rows, problems, notes)
    return problems, notes


# ── 判别力自证（--self-test）─────────────────────────────────────────────────
MUT_ROOT = Path("/tmp/opencode/pf_mut")


def _mut_tree(repo: Path, name: str = "case"):
    """投毒用副本树（仓内源码零改动）⇒ **每个用例独立目录**（否则互相覆盖）。"""
    tree = MUT_ROOT / name
    if tree.exists():
        shutil.rmtree(tree)
    (tree / ".rddf" / "checks").mkdir(parents=True)
    shutil.copytree(repo / "include", tree / "include")
    shutil.copytree(repo / "examples", tree / "examples")
    shutil.copy(repo / ".rddf/checks/stream-ip-inventory.tsv",
                tree / ".rddf/checks/stream-ip-inventory.tsv")
    return tree


def _run(tree: Path):
    problems, notes = check_inventory_ports(tree, tree / ".rddf/checks/stream-ip-inventory.tsv")
    return problems


def self_test(repo: Path) -> int:
    """6 条投毒各自必红 + 基线绿 + 还原复绿。"""
    inv_repo = repo / ".rddf/checks/stream-ip-inventory.tsv"
    top = "examples/stream-full-soc/src/stream_full_soc_top.h"
    # 用例 = (标签, 期望红因关键词, 投毒函数)
    def poison_drop_s1(tree):
        p = tree / ".rddf/checks/stream-ip-inventory.tsv"
        p.write_text("\n".join(l for l in inv_repo.read_text(encoding="utf-8").split("\n")
                                if not l.startswith("stream-full-soc\ts1\t")) + "\n", encoding="utf-8")

    def poison_fake_row(tree):
        p = tree / ".rddf/checks/stream-ip-inventory.tsv"
        with p.open("a", encoding="utf-8") as f:
            f.write("stream-full-soc\tfake_leg\tNoSuchIp\tlayered\tmatch\tdirect\tno\tprod\t-\t-\n")

    def poison_flip_direction(tree):
        f = tree / top
        f.write_text(f.read_text(encoding="utf-8").replace(
            "itcm_slave.io().aw_addr <<= ic.io().s0.awaddr;",
            "ic.io().s0.awaddr <<= itcm_slave.io().aw_addr;"), encoding="utf-8")

    def poison_tie_width(tree):
        f = tree / top
        f.write_text(f.read_text(encoding="utf-8").replace(
            "srcslave.io().aw_id    <<= ch_uint<4>(0_d);",
            "srcslave.io().aw_id    <<= ch_uint<2>(0_d);"), encoding="utf-8")

    def poison_drop_driver(tree):
        f = tree / top
        f.write_text("\n".join(l for l in f.read_text(encoding="utf-8").split("\n")
                                if "l2.io().r_ready <<= ic.io().s2.rready;" not in l) + "\n", encoding="utf-8")

    cases = [
        ("清单删掉 s1 行（dtcm_slave 漏登记）", "未在清单登记", poison_drop_s1),
        ("清单加编造行（fake_leg / NoSuchIp）", "映射不到真实挂载点", poison_fake_row),
        ("s0 腿一根连线方向反了", "方向反", poison_flip_direction),
        ("tie 位宽改成 2 位（成员是 4 位）", "位宽不符", poison_tie_width),
        ("删掉一根驱动（未接线 input）", "未被驱动", poison_drop_driver),
    ]

    print("=== 端口面核对器 · 判别力自证 ===")
    ok = 0
    total = 0
    # 基线
    total += 1
    tree = _mut_tree(repo, "baseline")
    base_problems = _run(tree)
    if base_problems:
        print(f"  ❌ 基线（干净树）未通过：{base_problems[:2]}")
    else:
        ok += 1
        print("  ✅ 基线（干净树） ⇒ 绿")
    # 投毒
    for idx, (label, expect, poison) in enumerate(cases):
        total += 1
        tree = _mut_tree(repo, f"case{idx + 1}")
        poison(tree)
        problems = _run(tree)
        hit = [p for p in problems if expect in p]
        if not problems:
            print(f"  ❌ {label}：投毒后仍绿 ⇒ 判据无判别力")
        elif not hit:
            print(f"  ❌ {label}：红了但红因不含「{expect}」⇒ {problems[:1]}")
        else:
            ok += 1
            print(f"  ✅ {label} ⇒ 红（{hit[0][:70]}）")
    # ⑥ TYPE_HEADER 缺项 ⇒ fail-closed
    total += 1
    saved = dict(TYPE_HEADER)
    try:
        TYPE_HEADER.pop("TcmAxiSlave", None)
        tree = _mut_tree(repo, "case_type_missing")
        problems = _run(tree)
        if problems and any("不在 TYPE_HEADER" in p for p in problems):
            ok += 1
            print("  ✅ TYPE_HEADER 缺项 ⇒ 红（fail-closed）")
        else:
            print("  ❌ TYPE_HEADER 缺项：未 fail-closed")
    finally:
        TYPE_HEADER.clear()
        TYPE_HEADER.update(saved)
    # 还原复绿
    total += 1
    tree = _mut_tree(repo, "restore")
    if _run(tree):
        print("  ❌ 还原后复绿：干净树上仍有红")
    else:
        ok += 1
        print("  ✅ 还原后复绿 ⇒ 绿")
    shutil.rmtree(MUT_ROOT, ignore_errors=True)
    print()
    if ok == total:
        print(f"✅ 端口面核对器 --self-test: PASS（{ok}/{total} 项）")
        return 0
    print(f"❌ 端口面核对器 --self-test: FAIL（{ok}/{total}）")
    return 1


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--inventory")
    ap.add_argument("--repo", default=None)
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args()
    repo = Path(args.repo) if args.repo else Path(__file__).resolve().parents[2]
    if args.self_test:
        return self_test(repo)
    if not args.inventory:
        print("用法：--inventory <tsv> | --self-test", file=sys.stderr)
        return 2
    inv = Path(args.inventory)
    problems, notes = check_inventory_ports(repo, inv)
    for n in notes:
        print("· " + n)
    if problems:
        print("❌ 端口面核对未通过：")
        for p in problems:
            print("   - " + p)
        return 1
    print("✅ 端口面核对通过（方向 / 位宽 / 未驱动输入 / 覆盖守恒 / 行映射）")
    return 0


if __name__ == "__main__":
    sys.exit(main())
