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


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--inventory", required=True)
    ap.add_argument("--expectations", required=True)
    ap.add_argument("--repo", default=None)
    args = ap.parse_args()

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

    if problems or port_problems:
        for p in problems:
            print(f"⑪ {p}", file=sys.stderr)
        return 1
    print(f"⑪ 挂载点清单列守恒（{len(rows)} 行 · {len(cols)} 列 · N/A 与 todo 均带 reason/return_condition"
          f" · a1_exposure=yes 的 unit 均已登记）")
    return 0


if __name__ == "__main__":
    sys.exit(main())
