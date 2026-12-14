#!/usr/bin/env python3
"""stream_ip_inventory_check.py —— **挂载点清单的列守恒判据**（`verify_examples_rtl_sim.sh` 的 ⑪）

判据（来自 `.rddf/improvements/stream-soc-integration-gate-2026-12.md` 的 AC ⑨）：

- **① 列声明 == 数据列数**：清单头的 `# 列：a | b | c` 与**每一行数据**的字段数 MUST 一致
  ⇒ ⇒ 否则「声明的契约」与「实际的数据」漂移 ⇒ ⇒ **消费方按名字取列就会读错**。
- **② `conclusion=n/a` 的行 MUST 带 `reason` + `return_condition`**（非占位符 `—` / `-`）
  ⇒ ⇒ N/A 的**回填条件**是机器可判的 ⇒ ⇒ 不靠「谁记得回来改」。
- **③ `verified=todo` 的行 MUST 带 `return_condition`** ⇒ ⇒ 「待核」的**出口条件**同样可判
  ⇒ ⇒ （实测：这张表是「逐 IP 接入人口为零」这一结论的**唯一**依据 ⇒ ⇒ 它可以永远 `todo` 才是真问题）。
- **④ `a1_exposure=yes` 的行 ⇒ 其 `unit` MUST 在期望源清单里有登记行**
  （`.rddf/checks/examples-rtl-sim-targets.tsv` · `kind ∈ {target, hier}`）
  ⇒ ⇒ 「落在 A1 缺陷面上的挂载点」⇒ ⇒ 必有**产品面**的判据载体。

⚠️ **fail-closed**：清单缺失 / 声明缺失 / 期望源清单缺失 ⇒ ⇒ 一律红（绝不静默跳过）。

用法：python3 scripts/lib/stream_ip_inventory_check.py --inventory <tsv> --expectations <tsv>
"""

import argparse
import pathlib
import re
import shutil
import sys

PLACEHOLDERS = {"-", "—", "–", "", "n/a", "N/A"}


def _rows(text: str):
    for raw in text.splitlines():
        line = raw.rstrip("\n")
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        yield line.split("\t")


def _declared_columns(text: str):
    """列名列表（**按声明**取 ⇒ 与数据比较的对象）。

    ⚠️ **两种声明形态**（仓内并存）：
      · `#COLUMNS: a b c`（空格分隔 · 期望源清单用的形态）
      · `# 列：a | b | c`（竖线分隔 · 挂载点清单用的形态）
    ⇒ ⇒ 两种都认 ⇒ ⇒ **消费方按名字取列**才不会被形态差异坑到。
    """
    for raw in text.splitlines():
        s = raw.strip()
        m = re.match(r"^#\s*列[:：]\s*(.+)$", s)
        if m:
            return [c.strip() for c in m.group(1).split("|") if c.strip()]
        m = re.match(r"^#COLUMNS:\s*(.+)$", s)
        if m:
            return [c.strip() for c in m.group(1).split() if c.strip()]
    return []


# ── ⑥ 主 spec 内联的 hier target 集合 ↔ 期望源清单 `kind=hier` 集合（双向）────
SPEC_REL = "openspec/specs/examples-rtl-sim-coverage/spec.md"
HIER_TOKEN_RE = re.compile(r"\b[A-Za-z0-9_.-]*-hier\b")


def hier_names_in_spec(spec_text: str):
    """主 spec 里「交付证据 Requirement」内联的 target 名集合。

    口径 = **该 Requirement 正文**（`kind=hier` 出现处）里形如 `xxx-hier` 的 token
    ⇒ ⇒ 与 tsv **独立**（不靠 tsv 反查）⇒ ⇒ 双向等式才有判别力。
    """
    blocks = re.split(r"(?m)^### Requirement: ", spec_text)
    cands = [b for b in blocks[1:] if "kind=hier" in b]
    if not cands:
        return None, "主 spec 里没有提到 `kind=hier` 的 Requirement ⇒ 交付证据义务缺失（fail-closed）"
    if len(cands) > 1:
        return None, (f"主 spec 里有 {len(cands)} 个提到 `kind=hier` 的 Requirement "
                      f"⇒ 提取口径不唯一（fail-closed）")
    return set(HIER_TOKEN_RE.findall(cands[0])), None


def hier_names_in_expectations(exp_text: str):
    """期望源清单里 `kind=hier` 的行 ⇒ target 名集合 + 锚点。"""
    cols = _declared_columns(exp_text)
    idx = {name: i for i, name in enumerate(cols)}
    names = set()
    for parts in _rows(exp_text):
        if "kind" not in idx or "target" not in idx:
            continue
        i_kind, i_t = idx["kind"], idx["target"]
        if i_kind >= len(parts) or i_t >= len(parts):
            continue
        if parts[i_kind].strip() == "hier":
            names.add(parts[i_t].strip())
    anchor = None
    m = re.search(r"(?m)^#\s*REGISTERED_HIER:\s*(\d+)", exp_text)
    if m:
        anchor = int(m.group(1))
    return names, anchor


def check_spec_hier_set(repo_root, spec_text: str, exp_text: str):
    """⇒ (problems, notes) —— ⑥ 的判据本体（可被 --self-test 复用）。"""
    problems, notes = [], []
    spec_names, err = hier_names_in_spec(spec_text)
    if err:
        return [err], notes
    tsv_names, anchor = hier_names_in_expectations(exp_text)
    if not tsv_names:
        problems.append("期望源清单里 `kind=hier` 行数为 0 ⇒ 空集 fail-closed（不得判相等）")
    if anchor is not None and anchor != len(tsv_names):
        problems.append(f"期望源清单 `REGISTERED_HIER` 锚点 = {anchor} ≠ 实际 hier 行数 {len(tsv_names)}")
    missing = sorted(tsv_names - spec_names)   # tsv 有、spec 无
    extra = sorted(spec_names - tsv_names)     # spec 有、tsv 无
    if missing:
        problems.append(f"主 spec 未内联 tsv 的 hier target：{missing} ⇒ 双向等式不成立")
    if extra:
        problems.append(f"主 spec 内联的 hier target 不在 tsv 里：{extra} ⇒ 双向等式不成立")
    if not problems:
        notes.append(f"主 spec 内联 hier 集合 == tsv `kind=hier` 集合（{len(tsv_names)} 个 · 双向相等）")
    return problems, notes


# ── --self-test：⑥ 的判别力自证（投毒 ⇒ 必红 ⇒ 还原复绿）────────────────────
MUT_ROOT = pathlib.Path("/tmp/opencode/inv_mut")


def _mut_tree(repo_root, name):
    """投毒副本树（仓内零改动）⇒ **每个用例独立目录**。"""
    tree = MUT_ROOT / name
    if tree.exists():
        shutil.rmtree(tree)
    (tree / ".rddf" / "checks").mkdir(parents=True)
    (tree / "openspec" / "specs" / "examples-rtl-sim-coverage").mkdir(parents=True)
    shutil.copy(repo_root / ".rddf/checks/stream-ip-inventory.tsv",
                tree / ".rddf/checks/stream-ip-inventory.tsv")
    shutil.copy(repo_root / ".rddf/checks/examples-rtl-sim-targets.tsv",
                tree / ".rddf/checks/examples-rtl-sim-targets.tsv")
    shutil.copy(repo_root / SPEC_REL, tree / SPEC_REL)
    return tree


def _run_spec_set(tree):
    spec_text = (tree / SPEC_REL).read_text(encoding="utf-8")
    exp_text = (tree / ".rddf/checks/examples-rtl-sim-targets.tsv").read_text(encoding="utf-8")
    return check_spec_hier_set(tree, spec_text, exp_text)


def self_test(repo_root) -> int:
    repo_root = pathlib.Path(repo_root)
    print("=== 挂载点清单检查器 · 判别力自证（⑥ spec 集合）===")
    ok, total = 0, 0

    # 基线
    total += 1
    tree = _mut_tree(repo_root, "baseline")
    problems, _ = _run_spec_set(tree)
    if problems:
        print(f"  ❌ 基线（干净树）未通过：{problems[:1]}")
    else:
        ok += 1
        print("  ✅ 基线（干净树） ⇒ 绿")

    spec_rel = SPEC_REL

    def poison_spec_add(tree):
        f = tree / spec_rel
        f.write_text(f.read_text(encoding="utf-8").replace(
            "riscv-mini-rv32i-soc-hier、", "riscv-mini-rv32i-soc-hier、fake-extra-hier、", 1),
            encoding="utf-8")

    def poison_spec_drop(tree):
        f = tree / spec_rel
        f.write_text(f.read_text(encoding="utf-8").replace(
            "stream-full-rv32i-soc-hier）", "）", 1), encoding="utf-8")

    def poison_tsv_add(tree):
        f = tree / ".rddf/checks/examples-rtl-sim-targets.tsv"
        text = f.read_text(encoding="utf-8")
        f.write_text(text + "fake-unit-hier\thier\texamples/fake/tb_fake.cpp\tFakeTop\ttb_fake\t--emit-rtl --hierarchical\t-\texamples/fake/tb_fake.sv\tverified\tno\t1\t1\t1\tfake\n",
                      encoding="utf-8")

    def poison_spec_requirement_gone(tree):
        f = tree / spec_rel
        text = f.read_text(encoding="utf-8")
        blocks = re.split(r"(?m)(^### Requirement: )", text)
        out = []
        for i in range(1, len(blocks), 2):
            body = blocks[i + 1]
            out.append(blocks[i] + ("" if "kind=hier" in body else body))
        f.write_text("".join(out), encoding="utf-8")

    cases = [
        ("主 spec 多内联一个不存在的 hier 名", "不在 tsv 里", poison_spec_add),
        ("主 spec 少内联一个 hier 名", "未内联 tsv 的 hier target", poison_spec_drop),
        ("tsv 多一行 kind=hier（主 spec 未跟）", "未内联 tsv 的 hier target", poison_tsv_add),
        ("主 spec 的交付证据 Requirement 被删", "交付证据义务缺失", poison_spec_requirement_gone),
    ]
    for idx, (label, expect, poison) in enumerate(cases):
        total += 1
        tree = _mut_tree(repo_root, f"case{idx + 1}")
        poison(tree)
        problems, _ = _run_spec_set(tree)
        hit = [x for x in problems if expect in x]
        if not problems:
            print(f"  ❌ {label}：投毒后仍绿 ⇒ 判据无判别力")
        elif not hit:
            print(f"  ❌ {label}：红了但红因不含「{expect}」⇒ {problems[:1]}")
        else:
            ok += 1
            print(f"  ✅ {label} ⇒ 红（{hit[0][:70]}）")

    # 还原复绿
    total += 1
    tree = _mut_tree(repo_root, "restore")
    problems, _ = _run_spec_set(tree)
    if problems:
        print(f"  ❌ 还原后复绿：{problems[:1]}")
    else:
        ok += 1
        print("  ✅ 还原后复绿 ⇒ 绿")
    shutil.rmtree(MUT_ROOT, ignore_errors=True)
    print()
    if ok != total:
        print(f"❌ ⑪ --self-test: FAIL（{ok}/{total}）")
        return 1
    print(f"✅ ⑪ --self-test: PASS（{ok}/{total} 项）")

    # ⑤ 子套件（端口面核对器自带自检 ⇒ 直接委托）
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
    from stream_ip_portface_check import self_test as portface_self_test
    return portface_self_test(repo_root)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--inventory")
    ap.add_argument("--expectations")
    ap.add_argument("--repo", default=None)
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args()

    repo_root_default = pathlib.Path(args.repo) if args.repo else pathlib.Path(__file__).resolve().parents[2]
    if args.self_test:
        return self_test(repo_root_default)
    if not args.inventory or not args.expectations:
        print("用法：--inventory <tsv> --expectations <tsv> | --self-test", file=sys.stderr)
        return 2
    inv_path = pathlib.Path(args.inventory)
    exp_path = pathlib.Path(args.expectations)
    # 仓根（端口面核对器要按仓内源码解析）⇒ 默认 = 本文件的上上级
    repo_root = pathlib.Path(args.repo) if args.repo else pathlib.Path(__file__).resolve().parents[2]
    problems = []

    if not inv_path.is_file():
        print(f"⑪ 挂载点清单缺失（fail-closed）：{inv_path}", file=sys.stderr)
        return 1
    if not exp_path.is_file():
        print(f"⑪ 期望源清单缺失（fail-closed）：{exp_path}", file=sys.stderr)
        return 1

    inv_text = inv_path.read_text(encoding="utf-8")
    exp_text = exp_path.read_text(encoding="utf-8")

    cols = _declared_columns(inv_text)
    if not cols:
        print("⑪ 挂载点清单缺 `# 列：` 声明（fail-closed）", file=sys.stderr)
        return 1
    idx = {name: i for i, name in enumerate(cols)}
    for need in ("unit", "leg", "conclusion", "a1_exposure", "verified", "reason", "return_condition"):
        if need not in idx:
            print(f"⑪ 挂载点清单的列声明缺 `{need}`（实际：{cols}）", file=sys.stderr)
            return 1

    # ① 列声明 == 数据列数
    rows = list(_rows(inv_text))
    for i, parts in enumerate(rows, start=1):
        if len(parts) != len(cols):
            problems.append(f"挂载点清单第 {i} 行的字段数 {len(parts)} ≠ 列声明 {len(cols)}"
                            f"（声明：{cols}）")

    def cell(parts, name, index_map=None):
        im = index_map if index_map is not None else idx
        i = im.get(name, -1)
        return parts[i].strip() if 0 <= i < len(parts) else ""

    # 期望源清单里登记过的 unit（`kind ∈ {target, hier}`）
    # ⚠️ **不写死 unit 名**：unit 与 examples 子目录**同名**（`stream-riscv-mini`
    #    ⇔ `examples/stream-riscv-mini/`）⇒ ⇒ 从 `source` 列的**目录名**派生
    #    ⇒ ⇒ 新 unit 自动被覆盖（写死清单会让「新增 unit」**恒判未登记**）。
    exp_cols = _declared_columns(exp_text)
    exp_idx = {name: i for i, name in enumerate(exp_cols)}
    registered_units = set()
    for parts in _rows(exp_text):
        kind = cell(parts, "kind", exp_idx) if "kind" in exp_idx else ""
        if kind not in ("target", "hier"):
            continue
        src = cell(parts, "source", exp_idx) if "source" in exp_idx else ""
        parent = pathlib.PurePosixPath(src).parent.name
        if parent:
            registered_units.add(parent)

    # ② / ③ / ④
    for parts in rows:
        unit = cell(parts, "unit")
        leg = cell(parts, "leg")
        conclusion = cell(parts, "conclusion")
        exposure = cell(parts, "a1_exposure")
        verified = cell(parts, "verified")
        reason = cell(parts, "reason")
        ret = cell(parts, "return_condition")
        tag = f"{unit}/{leg}"
        if conclusion == "n/a":
            if reason in PLACEHOLDERS:
                problems.append(f"{tag}：`conclusion=n/a` 但 `reason` 是占位符（{reason!r}）")
            if ret in PLACEHOLDERS:
                problems.append(f"{tag}：`conclusion=n/a` 但 `return_condition` 是占位符（{ret!r}）")
        if verified == "todo" and ret in PLACEHOLDERS:
            problems.append(f"{tag}：`verified=todo` 但 `return_condition` 是占位符（{ret!r}）"
                            f" ⇒ ⇒ 「待核」没有出口条件 ⇒ 这张表可以永远 todo")
        if exposure == "yes" and unit not in registered_units:
            problems.append(f"{tag}：`a1_exposure=yes` 但 unit `{unit}` 在期望源清单里没有登记行"
                            f" ⇒ ⇒ 落在 A1 缺陷面上的挂载点没有产品面判据")

    # ⑤ 端口面核对（2026-12-14 · 引入）⇒ 「verified=prod」必须有**源码级**核对支撑
    #   口径 = 方向 / 位宽 / 未接线输入 / 覆盖守恒（引擎腿挂载点 MUST 登记）/ 行映射
    #   ⇒ 载体 = `scripts/lib/stream_ip_portface_check.py`（判别力自证 = 同名 `_selftest.sh`）
    try:
        sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
        from stream_ip_portface_check import check_inventory_ports
        port_problems, port_notes = check_inventory_ports(pathlib.Path(repo_root), pathlib.Path(inv_path))
    except Exception as exc:  # noqa: BLE001 —— fail-closed：判据跑不起来 ⇒ 视作红
        port_problems = [f"端口面核对器不可用（{exc}）⇒ fail-closed"]
        port_notes = []
    for n in port_notes:
        print(f"⑪⑤ {n}")
    for p in port_problems:
        print(f"⑪⑤ {p}", file=sys.stderr)

    # ⑥ 主 spec 内联的 hier target 集合 == tsv `kind=hier` 集合（双向 · 2026-12-14）
    spec_path = pathlib.Path(repo_root) / SPEC_REL
    if not spec_path.is_file():
        spec_problems = [f"主 spec 缺失：{SPEC_REL} ⇒ fail-closed"]
    else:
        try:
            spec_problems, spec_notes = check_spec_hier_set(
                repo_root, spec_path.read_text(encoding="utf-8"), exp_text)
        except Exception as exc:  # noqa: BLE001 —— fail-closed
            spec_problems = [f"spec 集合判据不可用（{exc}）⇒ fail-closed"]
            spec_notes = []
    for n in spec_notes:
        print(f"⑪⑥ {n}")
    for p in spec_problems:
        print(f"⑪⑥ {p}", file=sys.stderr)

    if problems or port_problems or spec_problems:
        for p in problems:
            print(f"⑪ {p}", file=sys.stderr)
        return 1
    print(f"⑪ 挂载点清单列守恒（{len(rows)} 行 · {len(cols)} 列 · N/A 与 todo 均带 reason/return_condition"
          f" · a1_exposure=yes 的 unit 均已登记）")
    return 0


if __name__ == "__main__":
    sys.exit(main())
