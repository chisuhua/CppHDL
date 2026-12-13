#!/usr/bin/env python3
"""hier_r8p_compare.py —— R8′ 的**比对器**（产物端口 tsv vs 手推期望 tuple）。

用法：python3 scripts/lib/hier_r8p_compare.py <ports.tsv> <target>

判据：
  · `<target>` MUST 在 `hier_r8p_expectations.EXPECTED` 里（未知 target ⇒ fail-closed exit 2）
  · 行序 + 名字 + 方向 + 位宽 **逐项相等**（有序列表相等，不是集合）
  · 差异/条数不符 ⇒ stderr 打印**逐项**差异 + exit 1

⚠️ 期望值**只**来自 `hier_r8p_expectations.py`（手推）——本文件不产出任何期望。
"""
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from hier_r8p_expectations import EXPECTED  # noqa: E402


def main() -> int:
    if len(sys.argv) != 3:
        print("用法：hier_r8p_compare.py <ports.tsv> <target>", file=sys.stderr)
        return 2
    ports_path, target = sys.argv[1], sys.argv[2]
    if target not in EXPECTED:
        print(f"R8′ 未知 target `{target}`（手推表里没有 ⇒ fail-closed）", file=sys.stderr)
        print(f"  已知：{sorted(EXPECTED)}", file=sys.stderr)
        return 2
    expected = EXPECTED[target]
    rows = []
    for line in pathlib.Path(ports_path).read_text(encoding="utf-8").splitlines():
        if not line.strip():
            continue
        parts = line.split("\t")
        if len(parts) != 4:  # 提取器输出：module, name, dir, width
            print(f"R8′ 端口 tsv 行形态异常（{len(parts)} 列）：{line!r}", file=sys.stderr)
            return 1
        rows.append((parts[1], parts[2], int(parts[3])))
    if rows != expected:
        print(f"R8′[{target}] 的顶层端口表与手推期望不一致", file=sys.stderr)
        for i in range(max(len(rows), len(expected))):
            got = rows[i] if i < len(rows) else None
            want = expected[i] if i < len(expected) else None
            if got != want:
                print(f"  第 {i + 1} 项：期望 {want} · 实际 {got}", file=sys.stderr)
        if len(rows) != len(expected):
            print(f"  条数：期望 {len(expected)} · 实际 {len(rows)}", file=sys.stderr)
        return 1
    print(f"R8′[{target}] 顶层端口表 == 手推期望集（{len(expected)} 根）")
    return 0


if __name__ == "__main__":
    sys.exit(main())
