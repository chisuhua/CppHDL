#!/usr/bin/env bash
# scripts/verify_ch_riscv_soc_structure.sh
#
# 护栏：ch-riscv SoC 共享组装层结构判据（ADR-099 V1 · change `ch-riscv-mini-soc-2026-12`）
#
# ## 判据（6 条 + 命名扫描）
#   ① ch-riscv SoC 目录集内 `MemMappedCore<` 命中总数 == 1 且实参为 `<2, 3, ...>`
#   ② 协议薄 wrapper 内无核 / fabric / cache 的直接实例化
#   ③ 共享 core 内不出现任何 L2 adapter 类型名
#   ④ 共享 core 头不 include `ch-cache/**`
#   ⑤ 两个产品顶层头的共享 core 实例化段差异只落「接缝类型实参」白名单；
#      窗口几何（`{base, size}` 字面量）跨产品逐字相同
#   ⑥ `examples/ch-riscv-soc-common/` 无 `src/` 子目录
#   ⑦ 命名扫描：无 InstructionBuffer / StoreBuffer / ICachePrefetch /
#      DCacheWriteBuffer 名号 · 无 shim / passthrough_stub 文件名
#
# ## 纪律
#   · 扫描前剥注释与字符串（避免注释里的类型名造成假阳性 / 假阴性）；
#   · `--self-test` 逐条投毒（每条 MUST 转红）+ 正例对照（MUST 绿）；
#   · 退出码 0 通过 / 1 违规 / 2 用法或环境错误（fail-closed）。
#
# 用法：scripts/verify_ch_riscv_soc_structure.sh [--root DIR] [--self-test]

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROOT="$REPO_ROOT"
SELF_TEST=0

while [ $# -gt 0 ]; do
    case "$1" in
        --root) ROOT="${2:-}"; shift 2 ;;
        --self-test) SELF_TEST=1; shift ;;
        -h|--help) sed -n '2,25p' "$0"; exit 0 ;;
        *) echo "usage: $0 [--root DIR] [--self-test]" >&2; exit 2 ;;
    esac
done

command -v python3 >/dev/null 2>&1 || { echo "::error::python3 不可用（fail-closed）" >&2; exit 2; }

python3 - "$ROOT" "$SELF_TEST" <<'PY'
import pathlib
import re
import sys

root_arg = pathlib.Path(sys.argv[1]).resolve()
self_test = sys.argv[2] == "1"


def strip_comments_and_strings(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    text = re.sub(r"//[^\n]*", " ", text)
    text = re.sub(r'"(?:\\.|[^"\\])*"', '""', text)
    text = re.sub(r"'(?:\\.|[^'\\])*'", "''", text)
    return text


def scan_roots(base: pathlib.Path) -> list[pathlib.Path]:
    out: list[pathlib.Path] = []
    for rel in (
        "examples/ch-riscv-soc-common",
        "examples/ch-riscv-mini-soc",
        "examples/ch-riscv-full-soc",
    ):
        d = base / rel
        if d.is_dir():
            out.append(d)
    return out


def iter_code_files(base: pathlib.Path) -> list[pathlib.Path]:
    files: list[pathlib.Path] = []
    for d in scan_roots(base):
        for pat in ("*.h", "*.hpp", "*.cpp", "*.cc"):
            files.extend(sorted(d.rglob(pat)))
    return files


def read_code(f: pathlib.Path) -> str:
    return strip_comments_and_strings(f.read_text(encoding="utf-8", errors="ignore"))


def parse_template_args(text: str, start: int) -> tuple[list[str], int]:
    """从 text[start]（'<' 之后）解析平衡的模板实参表，返回 (top-level 逗号分割, 结束位置)。"""
    depth = 1
    i = start
    cur: list[str] = []
    buf = []
    while i < len(text) and depth > 0:
        c = text[i]
        if c == "<":
            depth += 1
            buf.append(c)
        elif c == ">":
            depth -= 1
            if depth == 0:
                break
            buf.append(c)
        elif c == "," and depth == 1:
            cur.append("".join(buf).strip())
            buf = []
        else:
            buf.append(c)
        i += 1
    if buf:
        cur.append("".join(buf).strip())
    return cur, i


def core_instantiations(code: str) -> list[list[str]]:
    res: list[list[str]] = []
    for m in re.finditer(r"\bChRiscvSocCore\s*<", code):
        args, _ = parse_template_args(code, m.end())
        res.append(args)
    return res


def check_assertions(base: pathlib.Path) -> list[str]:
    v: list[str] = []

    files = iter_code_files(base)

    # ① MemMappedCore< 命中总数 == 1 且实参 <2, 3, ...>
    hits: list[tuple[pathlib.Path, str]] = []
    for f in files:
        code = read_code(f)
        for m in re.finditer(r"\bMemMappedCore\s*<", code):
            args, _ = parse_template_args(code, m.end())
            hits.append((f, ",".join(args[:2])))
    if len(hits) != 1:
        v.append(f"① MemMappedCore< 命中总数 MUST == 1，实际 {len(hits)}：{[str(x[0]) for x in hits]}")
    else:
        first_two = [a.strip() for a in hits[0][1].split(",") if a.strip()]
        if first_two[:2] != ["2", "3"]:
            v.append(f"① MemMappedCore< 实参 MUST 以 <2, 3 开头，实际 <{hits[0][1]}>（{hits[0][0]}）")

    # ② 协议薄 wrapper 内无核 / fabric / cache 的直接实例化
    wrapper_files = sorted((base / "examples" / "ch-riscv-soc-common").glob("*_wrapper.h"))
    if not wrapper_files:
        v.append("② 未找到协议薄 wrapper（examples/ch-riscv-soc-common/*_wrapper.h）")
    forbidden_wrapper = re.compile(
        r"\b(?:ChCpuCoreT?|MemMappedCore|ChStream(?:I|D)Cache|ChRiscvSocCore)\b"
    )
    for wf in wrapper_files:
        code = read_code(wf)
        for lineno, line in enumerate(code.splitlines(), 1):
            if forbidden_wrapper.search(line):
                v.append(f"② 协议薄 wrapper {wf} 内出现禁止的核/fabric/cache 引用：{line.strip()}")

    # ③ 共享 core 内无 L2 adapter 类型名
    core_h = base / "examples" / "ch-riscv-soc-common" / "ch_riscv_soc_core.h"
    if not core_h.is_file():
        v.append("③ 共享 core 头缺失：examples/ch-riscv-soc-common/ch_riscv_soc_core.h")
    else:
        code = read_code(core_h)
        for lineno, line in enumerate(code.splitlines(), 1):
            for m in re.finditer(r"\b[A-Za-z_][A-Za-z0-9_]*Adapter\b", line):
                v.append(f"③ 共享 core 内出现 L2 adapter 类型名 '{m.group(0)}'")

    # ④ 共享 core 头不 include ch-cache/**
    if core_h.is_file():
        raw = core_h.read_text(encoding="utf-8", errors="ignore")
        for lineno, line in enumerate(raw.splitlines(), 1):
            if re.search(r"^\s*#\s*include\b", line) and "ch-cache/" in line:
                v.append(f"④ 共享 core 头 include 了 ch-cache/**：{line.strip()}")

    # ⑤ 两个产品顶层头的共享 core 实例化段 + 窗口几何
    product_tops = [
        base / "examples" / "ch-riscv-mini-soc" / "ch_riscv_mini_soc_top.h",
        base / "examples" / "ch-riscv-full-soc" / "ch_riscv_full_soc_top.h",
    ]
    mini_top = product_tops[0]
    if not mini_top.is_file():
        v.append("⑤ 产品顶层头缺失：examples/ch-riscv-mini-soc/ch_riscv_mini_soc_top.h")
    top_samples: list[tuple[pathlib.Path, list[list[str]], set[tuple[str, str]]]] = []
    for tf in product_tops:
        if not tf.is_file():
            continue
        code = read_code(tf)
        insts = core_instantiations(code)
        if not insts:
            v.append(f"⑤ 产品顶层头缺少 ChRiscvSocCore<...> 实例化：{tf}")
        # 窗口几何：只收形如 {0x..., 0x...} 的字面量对
        wins = set(
            re.findall(
                r"\{\s*(0x[0-9A-Fa-f']+)[uUlL]*\s*,\s*(0x[0-9A-Fa-f']+)[uUlL]*\s*\}",
                code,
            )
        )
        top_samples.append((tf, insts, wins))
    if len(top_samples) >= 2:
        # 共享 core 实例化段：前两个模板实参 = 接缝类型（白名单可差）；
        # 其余实参（窗口几何 / 片上从端类型）MUST 逐项一致。
        ref_file, ref_insts, ref_wins = top_samples[0]
        for cur_file, cur_insts, cur_wins in top_samples[1:]:
            if len(ref_insts) != len(cur_insts):
                v.append(f"⑤ 产品顶层 core 实例化数量不一致：{ref_file} vs {cur_file}")
                continue
            for a, b in zip(ref_insts, cur_insts):
                if len(a) < 2 or len(b) < 2:
                    v.append(f"⑤ product top core instantiation has < 2 args: {a} vs {b}")
                    continue
                if a[2:] != b[2:]:
                    v.append(
                        f"⑤ 共享 core 实例化段在接缝白名单外的实参不一致：{ref_file}={a[2:]} vs {cur_file}={b[2:]}"
                    )
            if ref_wins != cur_wins:
                v.append(f"⑤ 三窗口 base/size 跨产品不一致：{sorted(ref_wins)} vs {sorted(cur_wins)}")

    # ⑥ common 下无 src/
    common = base / "examples" / "ch-riscv-soc-common"
    if (common / "src").is_dir():
        v.append("⑥ examples/ch-riscv-soc-common/ 下存在 src/ 子目录（禁止）")

    # ⑦ 命名扫描
    naming_bad = re.compile(r"\b(?:InstructionBuffer|StoreBuffer|ICachePrefetch|DCacheWriteBuffer)\b")
    for f in files:
        if re.search(r"(?:shim|passthrough_stub)", f.name, flags=re.I):
            v.append(f"⑦ 出现禁止的直通壳文件名：{f.name}")
        code = read_code(f)
        for line in code.splitlines():
            m = naming_bad.search(line)
            if m:
                v.append(f"⑦ 出现禁止的缓冲/旧 cache 名号 '{m.group(0)}'（{f}）")

    return v


if self_test:
    import tempfile
    ok = True

    def make_tree(td: pathlib.Path, *, dup_core=False, bad_wrapper=False,
                  bad_adapter=False, bad_cache_inc=False, extra_top_arg=False,
                  make_src=False, bad_name=False):
        common = td / "examples" / "ch-riscv-soc-common"
        mini = td / "examples" / "ch-riscv-mini-soc"
        full = td / "examples" / "ch-riscv-full-soc"
        common.mkdir(parents=True)
        mini.mkdir(parents=True)
        full.mkdir(parents=True)
        core = common / "ch_riscv_soc_core.h"
        core_text = "// MemMappedCore<9,9> in comment\n"
        core_text += '#include "interconnect/core/mem_mapped_core.h"\n'
        core_text += (
            "template <typename I, typename D> class ChRiscvSocCore : public ch::Component {\n"
            "  void describe() {\n"
            "    MemMappedCore<2, 3, 32, 1, 32, 4, WinMap>::build(ma, sa, WinMap{}, rst_n);\n"
            "  }\n};\n"
        )
        if dup_core:
            core_text += "// duplicate outside comment:\n"
            core_text += "using Dup = int; // x\n"
            core_text += "/* no */\n"
            core_text += "auto dup = MemMappedCore<1, 1, 32, 1, 32, 4, W>;\n"
        if bad_adapter:
            core_text += "using A = Axi4LiteAdapter<32, 32, 4>;\n"
        if bad_cache_inc:
            core_text += '#include "ch-cache/ch_stream_d_cache.h"\n'
        core.write_text(core_text)

        wf = common / "ch_riscv_soc_axi4_lite_wrapper.h"
        wtext = (
            "// ch_module<ChCpuCoreT<...>> in comment only\n"
            "class Wrapper { void describe() { } };\n"
        )
        if bad_wrapper:
            wtext += "// poison\n"
            wtext += "auto x = ch::ch_module<MemMappedCore<2,3,32,1,32,4,M>>{ \"x\" };\n"
        (common / "ch_riscv_soc_axi4_lite_wrapper.h").write_text(wtext)

        if bad_name:
            (common / "soc_shim.h").write_text("int x;\n")

        (mini / "ch_riscv_mini_soc_top.h").write_text(
            "using CoreT = ch::ch_riscv_soc::ChRiscvSocCore<SeamA, SeamA>;\n"
            "// {0x80000000, 0x20000} in comment\n"
        )
        if extra_top_arg:
            full_text = "using CoreT = ch::ch_riscv_soc::ChRiscvSocCore<SeamB, SeamB, WinB>;\n"
            full_text += "const W w = {0x80000000, 0x40000};\n"
            (full / "ch_riscv_full_soc_top.h").write_text(full_text)
        else:
            (full / "ch_riscv_full_soc_top.h").write_text(
                "using CoreT = ch::ch_riscv_soc::ChRiscvSocCore<SeamB, SeamB>;\n"
            )
        if make_src:
            (common / "src").mkdir()

    with tempfile.TemporaryDirectory() as td:
        tmp = pathlib.Path(td)
        make_tree(tmp)
        v = check_assertions(tmp)
        if v:
            print("SELF-TEST FAIL: 正例被误报:", v, file=sys.stderr)
            ok = False

    poisons = [
        ("① 重复 MemMappedCore<", dict(dup_core=True)),
        ("② wrapper 内直接实例化 MemMappedCore", dict(bad_wrapper=True)),
        ("③ 共享 core 出现 Axi4LiteAdapter", dict(bad_adapter=True)),
        ("④ 共享 core include ch-cache/**", dict(bad_cache_inc=True)),
        ("⑤ 顶层实参白名单外差异 / 窗口几何不一致", dict(extra_top_arg=True)),
        ("⑥ common 下有 src/", dict(make_src=True)),
        ("⑦ 禁止的直通壳文件名", dict(bad_name=True)),
    ]
    for label, kw in poisons:
        with tempfile.TemporaryDirectory() as td:
            tmp = pathlib.Path(td)
            make_tree(tmp, **kw)
            v = check_assertions(tmp)
            if not v:
                print(f"SELF-TEST FAIL: 投毒（{label}）未转红", file=sys.stderr)
                ok = False

    print("verify_ch_riscv_soc_structure.sh --self-test:", "PASS" if ok else "FAIL")
    sys.exit(0 if ok else 1)

violations = check_assertions(root_arg)
if violations:
    for item in violations:
        print(f"VIOLATION {item}", file=sys.stderr)
    print(f"verify_ch_riscv_soc_structure: {len(violations)} violation(s)", file=sys.stderr)
    sys.exit(1)
print("verify_ch_riscv_soc_structure: OK")
sys.exit(0)
PY
