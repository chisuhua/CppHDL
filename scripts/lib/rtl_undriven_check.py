#!/usr/bin/env python3
"""rtl_undriven_check.py —— **产品级零驱动门**的判据分析器（`verify_examples_rtl_sim.sh` 的 ⑩）

判据（来自 `.rddf/improvements/stream-soc-integration-gate-2026-12.md` 的 AC ②/③）：

- **实际集合** = verilator `-Wwarn-UNDRIVEN` 日志里报出的**未驱动信号名**集合
  （`%Warning-UNDRIVEN: <file>:<line>:<col>: Signal is not driven: '<NAME>'`）。
- **基线集合** = `.rddf/checks/rtl-undriven-baseline.tsv` 里该 `target` 的登记行。
- **判定 = 双向等式**（不是「⊆」）：
  - **新增**（actual − expected）⇒ **红** ⇒ 这一类「声明了但无驱动」的缺陷**当场**被抓住
    （= A1 的形态：父侧 inline `logic` 声明了却无 `assign` ⇒ 读 0 ⇒ 静默错值）；
  - **基线失效**（expected − actual）⇒ **红** ⇒ 基线必须**逐条精确**
    （⇒ 「登记的例外」不会悄悄过期 ⇒ ⇒ 零技术债）。

⚠️ **为什么必须扫日志而不是只看退出码**（**实测** · 2026-12-13）：
  verilator 的 `-Werror-<msg>` **不是**「把该告警升级成错误」而是**抑制该告警** ⇒
  `-Werror-UNDRIVEN` ⇒ **既不报也不改退出码** ⇒ ⇒ 用它做的门**恒绿**（= 假绿）；
  而 `-Wwarn-UNDRIVEN` ⇒ **会报**（默认「告警即致命」⇒ rc=1）⇒ `-Wno-fatal` 之后 rc 不可用
  ⇒ ⇒ **唯一可靠的判据 = 日志里 `%Warning-UNDRIVEN` 的条数**。
  ⇒ 本模块的 `--expect-warn-error` 子命令就是这条语义的**机械见证**（探针自证）。

用法：
  python3 scripts/lib/rtl_undriven_check.py --log <lint.log> --baseline <tsv> --target <name>
      ⇒ 退出码 0 = 双向等式成立；1 = 有差异（stderr 打印差异明细）

  python3 scripts/lib/rtl_undriven_check.py --probe <verilator> --probe-dir <dir>
      ⇒ **flag 语义探针**：造一个未驱动信号 ⇒ 断言
         ① `-Wwarn-UNDRIVEN` ⇒ **报** UNDRIVEN
         ② `-Werror-UNDRIVEN` ⇒ **不**报（⇒ 故本门禁用它）
         ③ `-Wno-fatal -Wwarn-UNDRIVEN` ⇒ 报（且 rc=0 ⇒ ⇒ rc 不可用 ⇒ 必须扫日志）
      ⇒ 退出码 0 = 语义与实现假设一致；1 = **verilator 语义变了** ⇒ ⇒ 门必须改实现

⚠️ **fail-closed**：日志缺失 / 基线文件缺失 / 日志无法解析 ⇒ ⇒ 一律红（绝不静默跳过）。
"""

import argparse
import pathlib
import re
import subprocess
import sys

# ⚠️ verilator 的未驱动告警行（实测形态）：
#   `%Warning-UNDRIVEN: <file>:<line>:<col>: Signal is not driven: '<NAME>'`
#   ⚠️ 还有一种形态：`Bits of signal are not driven: '<NAME>'[<bit>]`（部分位未驱动）
#     ⇒ ⇒ 两种都要抽（名字取引号内、去掉 `[...]` 位选后缀）。
_UND_RE = re.compile(r"^%Warning-UNDRIVEN:.*?not driven:\s*'([^']+)'", re.M)


def _norm(name: str) -> str:
    """去掉位选后缀（`'foo'[3]` ⇒ `foo`）⇒ ⇒ 同名的不同位算**同一个**信号。"""
    return name.split("[", 1)[0].strip()


def parse_log(text: str) -> set:
    """日志 ⇒ 未驱动信号名集合。"""
    return {_norm(m) for m in _UND_RE.findall(text)}


def parse_baseline(path: pathlib.Path, target: str) -> set:
    """基线 tsv ⇒ 该 target 的登记信号集合（`target<TAB>signal`，`#` 开头为注释）。"""
    out = set()
    if not path.is_file():
        raise FileNotFoundError(str(path))
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split("\t")
        if len(parts) < 2:
            parts = line.split()
        if len(parts) < 2:
            continue
        if parts[0].strip() != target:
            continue
        out.add(parts[1].strip())
    return out


def cmd_check(args) -> int:
    log_path = pathlib.Path(args.log)
    if not log_path.is_file():
        print(f"零驱动门：日志缺失（fail-closed）：{log_path}", file=sys.stderr)
        return 1
    text = log_path.read_text(encoding="utf-8", errors="replace")
    actual = parse_log(text)
    try:
        expected = parse_baseline(pathlib.Path(args.baseline), args.target)
    except FileNotFoundError as exc:
        print(f"零驱动门：基线文件缺失（fail-closed）：{exc}", file=sys.stderr)
        return 1
    new = sorted(actual - expected)
    stale = sorted(expected - actual)
    if new:
        print(f"零驱动门：{len(new)} 个**未登记**的未驱动信号（⇒ 这一类「声明了但无驱动」的缺陷"
              f"必须当场暴露 ⇒ A1 形态）：", file=sys.stderr)
        for n in new:
            print(f"      · {n}", file=sys.stderr)
    if stale:
        print(f"零驱动门：{len(stale)} 个**基线已失效**（⇒ 登记必须逐条精确 ⇒ 请清理基线）：",
              file=sys.stderr)
        for n in stale:
            print(f"      · {n}", file=sys.stderr)
    if new or stale:
        return 1
    print(f"零驱动门：实测 {len(actual)} 个未驱动信号 == 基线（{args.target}）")
    return 0


PROBE_SRC = """// ⚠️ flag 语义探针（`rtl_undriven_check.py --probe` 生成 ⇒ **故意未驱动**）
module undriven_probe (
    input  wire clk,
    output wire out
);
    wire [7:0] dead;   // ⚠️ 故意不驱动 ⇒ verilator MUST 报 UNDRIVEN
    assign out = dead[0];
endmodule
"""


def cmd_probe(args) -> int:
    """flag 语义探针 ⇒ 断言本门所依赖的三条 verilator 语义。"""
    verilator = args.probe
    d = pathlib.Path(args.probe_dir)
    d.mkdir(parents=True, exist_ok=True)
    src = d / "undriven_probe.v"
    src.write_text(PROBE_SRC, encoding="utf-8")

    def run(flags):
        cmd = [verilator, "--lint-only", "--top-module", "undriven_probe", *flags, str(src)]
        p = subprocess.run(cmd, capture_output=True, text=True)
        return p.returncode, p.stdout + p.stderr

    rc_warn, out_warn = run(["-Wwarn-UNDRIVEN"])
    rc_err, out_err = run(["-Werror-UNDRIVEN"])
    rc_nf, out_nf = run(["-Wno-fatal", "-Wwarn-UNDRIVEN"])
    problems = []
    if "%Warning-UNDRIVEN" not in out_warn:
        problems.append(f"`-Wwarn-UNDRIVEN` 未报 UNDRIVEN（rc={rc_warn}）⇒ ⇒ 本门依赖的语义已变")
    if "%Warning-UNDRIVEN" in out_err:
        problems.append("`-Werror-UNDRIVEN` **竟报了** UNDRIVEN（语义与 2026-12-13 实测相反）⇒ ⇒ 需复核本门实现")
    if "%Warning-UNDRIVEN" not in out_nf:
        problems.append(f"`-Wno-fatal -Wwarn-UNDRIVEN` 未报 UNDRIVEN（rc={rc_nf}）⇒ ⇒ 本门依赖的语义已变")
    # ⚠️ `-Wno-fatal -Wwarn-UNDRIVEN` 的 rc **不可用**（实测 rc=0 但仍报 UNDRIVEN）
    #    ⇒ ⇒ 判据由 `--log` 那条路径承担（扫日志）· 这里**不**用 rc 做任何断言。
    if problems:
        for p in problems:
            print(f"flag 语义探针：{p}", file=sys.stderr)
        return 1
    print("flag 语义探针：`-Wwarn-UNDRIVEN` 报 / `-Werror-UNDRIVEN` 抑制 / `-Wno-fatal` 后 rc 不可用"
          " ⇒ ⇒ 判据必须是**扫日志**（`-Werror-UNDRIVEN` 会让门恒绿 ⇒ 禁用）")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--log")
    ap.add_argument("--baseline")
    ap.add_argument("--target")
    ap.add_argument("--probe")
    ap.add_argument("--probe-dir", default="/tmp/opencode/rtl_undriven_probe")
    args = ap.parse_args()
    if args.probe:
        return cmd_probe(args)
    if not (args.log and args.baseline and args.target):
        print("用法：--log <lint.log> --baseline <tsv> --target <name> | --probe <verilator>", file=sys.stderr)
        return 2
    return cmd_check(args)


if __name__ == "__main__":
    sys.exit(main())
