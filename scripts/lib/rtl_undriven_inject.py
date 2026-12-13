#!/usr/bin/env python3
"""rtl_undriven_inject.py —— **零驱动门（⑩）的判别力自证注入器**

用途：`verify_examples_rtl_sim.sh --self-test` 的三条投毒（`undriven_inject` /
`undriven_lint_off` / `drop_inline_input_assign`）⇒ ⇒ 往**产物**里注入 ⇒ ⇒
证明 ⑩ 真的会红（而不是恒绿）。

⚠️ 第三条与另两条**方向相反**：它**删掉**一条「驱动父侧 inline 输入」的 `assign`
⇒ ⇒ 该输入零驱动 ⇒ ⇒ 与 **A1 的缺陷同形态**（声明了却无驱动）⇒ ⇒ 判别力直指 A1。

⚠️ **两条注入都刻意「不动端口表」**（只加内部声明 + 一条实例语句）⇒ ⇒
   ⑧（manifest `port_table[]` vs 产物端口表）**不受影响** ⇒ ⇒ 红因**唯一** ⇒
   ⇒ 判别力自证成立（否则投毒会红在「端口表不一致」这条**别的**判据上）。

用法：python3 scripts/lib/rtl_undriven_inject.py <top.v> <undriven_inject|undriven_lint_off>
"""

import pathlib
import re
import sys

_TOP_RE = re.compile(r"^module top \((.*?)^\);", re.S | re.M)

# ⚠️ **产物级 A1 形态投毒**：删掉一条「驱动**父侧 inline 输入**」的 `assign`
#    ⇒ ⇒ 该输入**零驱动** ⇒ ⇒ 与 A1 的缺陷**同形态**（声明了却无驱动）
#    ⇒ ⇒ 期望：新门（⑩）**必红**（「未登记的未驱动信号」）。
#    ⚠️ 判据 = LHS 含 `unnamed_input`（inline 后代的输入端口在产物里的名字形态）
_ASSIGN_INLINE_INPUT_RE = re.compile(
    r"^[ \t]*assign[ \t]+([A-Za-z_][A-Za-z_0-9]*unnamed_input[A-Za-z_0-9]*)[ \t]*=.*$", re.M)

DEAD_MODULE = """
// ⚠️ self-test 注入（判别力自证）—— 一个**自带未驱动信号**的子 module
module selftest_undriven_mod (
    input  wire clk,
    output wire o
);
    wire [7:0] selftest_dead;   // ⚠️ 故意不驱动 ⇒ MUST 报 UNDRIVEN
    assign o = selftest_dead[0];
endmodule
"""

DEAD_INSTANCE = """
    // ⚠️ self-test 注入（判别力自证）：一个自带未驱动信号的子 module
    selftest_undriven_mod selftest_undriven_inst (
        .clk(default_clock),
        .o()
    );
"""


def main() -> int:
    if len(sys.argv) < 3:
        print("用法：rtl_undriven_inject.py <top.v> "
              "<undriven_inject|undriven_lint_off|drop_inline_input_assign>", file=sys.stderr)
        return 2
    path = pathlib.Path(sys.argv[1])
    kind = sys.argv[2]
    text = path.read_text(encoding="utf-8")
    m = _TOP_RE.search(text)
    if not m:
        print(f"注入失败：产物里没有 `module top (...)`：{path}", file=sys.stderr)
        return 1
    at = m.end()
    if kind == "undriven_inject":
        out = text[:at] + DEAD_INSTANCE + text[at:] + DEAD_MODULE
    elif kind == "undriven_lint_off":
        out = text[:at] + "\n/* verilator lint_off UNDRIVEN */\n" + text[at:]
    elif kind == "drop_inline_input_assign":
        # ⚠️ **产物级 A1 形态**：删掉一条驱动父侧 inline 输入的 `assign`
        m2 = _ASSIGN_INLINE_INPUT_RE.search(text)
        if not m2:
            print("注入失败：产物里找不到「驱动父侧 inline 输入」的 assign"
                  "（⇒ 夹具形态变了 ⇒ 变异会落空 ⇒ 必须立刻暴露）", file=sys.stderr)
            return 1
        out = text[:m2.start()] + text[m2.end():]
    else:
        print(f"注入失败：未知 kind={kind}", file=sys.stderr)
        return 2
    path.write_text(out, encoding="utf-8")
    print(f"已注入：{kind} → {path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
