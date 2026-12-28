#!/usr/bin/env python3
"""地址映射「单一真相」登记表的护栏**分析器**。

判据来源 = ADR-083（`docs/adr/ADR-083-axi-address-map-single-truth-closure.md` · D1-a / D5）
· V1–V10 · 本 change 的 `design.md` §1。

七条独立判定：
  * **schema** —— 登记表自身的形状（kind 枚举 / 期望值列纯整数 / 第 5 列条件必填 / 表头禁生成器）
  * **P1**     —— 登记项的**站点取值** MUST 等于其登记的**期望值**（基准 = 手写期望值，不是表值）
  * **P1-b**   —— 登记项的**期望值** MUST 等于**对应库层表表达式**的取值
  * **P2′**    —— 库层地址符号的**引用扫描**（符号集是显式清单，MUST NOT 用 glob）
  * **P3**     —— 按 `kind` 判**站点文本**（真判据，不是格式校验）
  * **R-a**    —— 登记集 == P2′ 命中集（**双向 1:1**）
  * **R-b**    —— 每条登记行指向的**站点 MUST 存在**（陈旧行 ⇒ 红）

⚠️ **排除只经登记表的 `kind` 列**（`definition` / `guard`）⇒ ⇒ 本分析器**不提供**任何
   `--exclude` 之类的手写排除参数（与 ADR-083 D5 纪律 4 冲突）。
⚠️ **fail-closed**：登记表缺失 / 为空 / `kind` 列缺失 / 表值来源缺失 ⇒ **红 + 明确消息**。
"""

from __future__ import annotations

import argparse
import json
import pathlib
import re
import sys

# ── 库层地址符号的**显式清单**（ADR-083 D1-a §1.3 · MUST NOT 用 glob）────────────────
SEGMENTS = ("kClint", "kUart", "kGpio", "kSpi", "kI2c", "kPwm", "kDma", "kTimer")
CONSTANTS = ("kMmioBase", "kMmioBytes", "kMmioSegmentBytes")
PREDICATES = ("in_mmio",)
# ADR-099 D7 ⑩ / ADR-083 G-8 dated：`ch::ch_cpu::` 命名空间下的地址常量（**显式枚举** ·
# 归一后键**不带** `ch::ch_cpu::` 前缀 —— 与 `anchor`/`table_values` 的键同口径）。
CH_CPU_CONSTANTS = ("kToHostAddr",)
# 别名 = `address_decoder.h` 里**由 MMIO 段派生**的那些（**显式枚举** · 不是 glob）
ALIAS_BASE = ("ADDR_CLINT_BASE", "ADDR_UART_BASE", "ADDR_GPIO_BASE", "ADDR_SPI_BASE",
              "ADDR_I2C_BASE", "ADDR_PWM_BASE", "ADDR_DMA_BASE", "ADDR_TIMER_BASE")
ALIAS_SIZE = ("ADDR_CLINT_SIZE", "ADDR_UART_SIZE", "ADDR_GPIO_SIZE", "ADDR_SPI_SIZE",
              "ADDR_I2C_SIZE", "ADDR_PWM_SIZE", "ADDR_DMA_SIZE", "ADDR_TIMER_SIZE")
ALIASES = ALIAS_BASE + ALIAS_SIZE
# **非 MMIO** 的例外（MUST NOT 入清单）—— ADR-083 D1-a §1.3
NON_MMIO_ALIASES = ("ADDR_NULL_BASE", "ADDR_ITCM_BASE", "ADDR_DTCM_BASE",
                    "ADDR_ITCM_SIZE", "ADDR_DTCM_SIZE",
                    "ADDR_ITCM_END", "ADDR_DTCM_END")

# 符号宇宙（按语义分三类 —— 决定 `kind` 的合法取值域）
ADDRESS_SYMBOLS = frozenset({"kMmioBase"} |
                             {f"{s}.base" for s in SEGMENTS} |
                             set(ALIAS_BASE) |
                             set(CH_CPU_CONSTANTS))
SIZE_SYMBOLS = frozenset({"kMmioBytes", "kMmioSegmentBytes"} |
                          {f"{s}.size" for s in SEGMENTS} |
                          set(ALIAS_SIZE))
PREDICATE_SYMBOLS = frozenset(PREDICATES)
NO_EXPR_SYMBOLS = frozenset({"ADDR_NULL_BASE"})
SYMBOL_UNIVERSE = ADDRESS_SYMBOLS | SIZE_SYMBOLS | PREDICATE_SYMBOLS | NO_EXPR_SYMBOLS
# 「P2′ 会命中的」符号宇宙 —— `none` 里的 `ADDR_NULL_BASE` **按设计**不在扫描命中集内
# （它无库层表达式 ⇒ 不是符号引用）⇒ ⇒ R-a② MUST NOT 对它判红。
SCAN_UNIVERSE = ADDRESS_SYMBOLS | SIZE_SYMBOLS | PREDICATE_SYMBOLS

# 第 5 列允许「库层表表达式」或「库层表表达式 + 显式偏移」（`riscv::kGpio.base + 0x4`）
# ⇒ ⇒ 偏移 MUST 是**登记里显式写出**的（不是自动推的）⇒ ⇒ P1-b 仍是非空判据。
_EXPR_OFFSET_RE = re.compile(r"^(?P<expr>[A-Za-z_][A-Za-z0-9_:.]*)\s*\+\s*"
                              r"(?P<offset>0[xX][0-9a-fA-F]+|[0-9]+)$")

KINDS = ("derived", "literal", "size_exempt", "none", "definition", "guard")
# 需要参与「P2′ 命中集 ⇔ 登记集」双向 1:1 的 kind（definition/guard 是**派生排除** ⇒ 不参与）
P2_KINDS = ("derived", "size_exempt", "none")

SCAN_PREFIXES = ("include/", "src/", "examples/", "tests/")
SCAN_SUFFIXES = {".h", ".hpp", ".cpp", ".cc", ".cxx"}

MEM_MAP = "include/cpu/riscv/rv32i_mem_map.h"
ADDR_DECODER = "include/cpu/riscv/address_decoder.h"
INT_RE = re.compile(r"^(?:0[xX][0-9a-fA-F]+|[0-9]+)$")

_SEG_ALT = "|".join(SEGMENTS)
_CONST_ALT = "|".join(CONSTANTS)
_PRED_ALT = "|".join(PREDICATES)
_ALIAS_ALT = "|".join(ALIASES)
_CH_CPU_ALT = "|".join(CH_CPU_CONSTANTS)

# 表达式扫描（**归一化到符号相对形式**：`riscv::kClint.base` → `kClint.base`）
# ⚠️ 不限定的形式 MUST 带 `(?<!:)` 前视 ⇒ 否则 `riscv::kClint.base` 里的
#    `kClint.base` 子串会被**重复**命中（实测 ⇒ 登记表翻倍）。
_RX = (
    re.compile(r"\briscv::(?P<sym>" + _SEG_ALT + r")\.(?P<field>base|size)\b"),
    re.compile(r"\briscv::(?P<sym>" + _CONST_ALT + r")\b"),
    re.compile(r"\briscv::(?P<sym>" + _PRED_ALT + r")\b"),
    re.compile(r"(?<!:)\b(?P<sym>" + _SEG_ALT + r")\.(?P<field>base|size)\b"),
    re.compile(r"(?<!:)\b(?P<sym>" + _CONST_ALT + r")\b"),
    re.compile(r"(?<!:)\b(?P<sym>" + _PRED_ALT + r")\b"),
    re.compile(r"\b(?P<sym>" + _ALIAS_ALT + r")\b"),
    # `ch::ch_cpu::` 命名空间限定名（显式枚举 · 保留 `(?<!:)` 约定 ⇒ 不吞非限定子串）
    re.compile(r"(?<!:)\bch::ch_cpu::(?P<sym>" + _CH_CPU_ALT + r")\b"),
)

_ALIAS_DEF_RE = re.compile(
    r"constexpr\s+uint32_t\s+(ADDR_[A-Z0-9_]+)\s*=\s*"
    r"static_cast<uint32_t>\((riscv::[A-Za-z0-9_]+\.[A-Za-z0-9_]+)\)\s*;")


def strip_code(text: str) -> str:
    """去掉 `//` 行注释、`/* */` 块注释、`"..."` / `'...'` 字符串字面量（**保留行数**）。

    ⚠️ 必须去**字符串字面量**：`static_assert(..., "窗口 0 MUST 等于库层表 kClint")`
    的断言消息里含符号名 ⇒ 不去 ⇒ 假红。
    """
    out: list[str] = []
    in_block = False
    for line in text.split("\n"):
        res: list[str] = []
        i = 0
        s = line
        while i < len(s):
            if in_block:
                j = s.find("*/", i)
                if j < 0:
                    i = len(s)
                    break
                in_block = False
                i = j + 2
                continue
            if s.startswith("//", i):
                break
            if s.startswith("/*", i):
                in_block = True
                i += 2
                continue
            if s[i] in "\"'":
                quote = s[i]
                i += 1
                while i < len(s):
                    if s[i] == "\\":
                        i += 2
                        continue
                    if s[i] == quote:
                        i += 1
                        break
                    i += 1
                continue
            res.append(s[i])
            i += 1
        out.append("".join(res))
    return "\n".join(out)


_NAMESPACE_PREFIXES = ("riscv::", "ch::ch_cpu::")


def normalize(expr: str) -> str:
    """`riscv::kClint.base` / `ch::ch_cpu::kToHostAddr` → 符号相对形式。

    ⚠️ 前缀集是**显式枚举**（禁 glob）⇒ 不把任意限定名都当地址符号（防误命中）。
    """
    for prefix in _NAMESPACE_PREFIXES:
        if expr.startswith(prefix):
            return expr[len(prefix):]
    return expr


class Analyzer:
    def __init__(self, repo: pathlib.Path, table_values: dict[str, int] | None,
                 alias_source: str = ""):
        self.repo = repo
        self.table_values = table_values or {}
        # 别名定义源（默认 = <repo>/include/cpu/riscv/address_decoder.h）
        # ⇒ ⇒ `--self-test` 的**合成夹具树**可把它放在**扫描路径集之外**（否则它自己的
        #      16 个别名定义会变成 P2′ 命中 ⇒ 合成树也得登记 16 行 ⇒ 夹具失去可读性）
        self.alias_source = alias_source or (repo / ADDR_DECODER).as_posix()
        self.violations: list[tuple[str, str]] = []   # (检查名, 消息)
        self.alias_map: dict[str, str] = {}          # 别名 → 库层表表达式（归一化）
        self.scan_cache: dict[str, str] = {}

    # ── 基础设施 ────────────────────────────────────────────────────────────────
    def fail(self, check: str, msg: str) -> None:
        self.violations.append((check, msg))

    def read(self, rel: str) -> str | None:
        p = self.repo / rel
        if not p.is_file():
            return None
        return p.read_text(encoding="utf-8", errors="replace")

    def code_of(self, rel: str) -> str | None:
        if rel not in self.scan_cache:
            raw = self.read(rel)
            self.scan_cache[rel] = "" if raw is None else strip_code(raw)
        return self.scan_cache[rel]

    # ── 别名宇宙（显式清单 ⇔ address_decoder.h 的实际定义 · 双向 1:1）────────────
    def load_aliases(self) -> None:
        raw = self.read(self.alias_source)
        if raw is None:
            self.fail("schema", f"别名定义文件不存在：{self.alias_source}")
            return
        found: dict[str, str] = {}
        for m in _ALIAS_DEF_RE.finditer(raw):
            alias, expr = m.group(1), m.group(2)
            if alias in NON_MMIO_ALIASES:
                continue
            found[alias] = normalize(expr)
        self.alias_map = found
        declared = set(ALIASES)
        actual = set(found)
        for miss in sorted(declared - actual):
            self.fail("schema",
                      f"别名清单里的 `{miss}` 在 {ADDR_DECODER} 中**没有** MMIO 派生的 constexpr 定义")
        for extra in sorted(actual - declared):
            self.fail("schema",
                      f"{ADDR_DECODER} 里出现了**未登记**的 MMIO 派生别名 `{extra}` "
                      f"⇒ ⇒ 别名清单 MUST 显式枚举它（禁 glob）")

    # ── 表值解析 ────────────────────────────────────────────────────────────────
    def resolve(self, expr: str) -> int | None:
        """把库层表表达式解析成**实际取值**（来源 = 探针编译结果）。

        支持两种形态：`<库层表达式>` 或 `<库层表达式> + <显式偏移>`。
        """
        if not self.table_values:
            return None
        offset = 0
        m = _EXPR_OFFSET_RE.match(expr.strip())
        if m:
            expr = m.group("expr")
            offset = int(m.group("offset"), 0)
        name = normalize(expr)
        if name in self.alias_map:
            name = self.alias_map[name]
        if name in self.table_values:
            return self.table_values[name] + offset
        return None

    # ── P2′：库层地址符号的引用扫描 ────────────────────────────────────────────
    def scan(self) -> dict[tuple[str, str], list[int]]:
        hits: dict[tuple[str, str], list[int]] = {}
        for p in sorted(self.repo.rglob("*")):
            if not p.is_file():
                continue
            rel = p.relative_to(self.repo).as_posix()
            if not rel.startswith(SCAN_PREFIXES) or p.suffix not in SCAN_SUFFIXES:
                continue
            code = self.code_of(rel)
            if code is None:
                continue
            for lineno, line in enumerate(code.split("\n"), 1):
                for rx in _RX:
                    for m in rx.finditer(line):
                        expr = normalize(m.group(0))
                        hits.setdefault((rel, expr), []).append(lineno)
        return hits

    # ── 登记表 ──────────────────────────────────────────────────────────────────
    @staticmethod
    def parse_registry(text: str) -> list[dict[str, str]]:
        rows: list[dict[str, str]] = []
        header_seen = False
        for raw in text.split("\n"):
            if raw.strip() == "" or raw.lstrip().startswith("#"):
                continue
            cells = raw.split("\t")
            if not header_seen:
                header_seen = True
                continue
            rows.append({
                "kind": cells[0].strip() if len(cells) > 0 else "",
                "file": cells[1].strip() if len(cells) > 1 else "",
                "anchor": cells[2].strip() if len(cells) > 2 else "",
                "expect": cells[3].strip() if len(cells) > 3 else "",
                "expr": cells[4].strip() if len(cells) > 4 else "",
                "raw": raw,
            })
        return rows

    # ── 各条判定 ────────────────────────────────────────────────────────────────
    def check_schema(self, rows: list[dict[str, str]], header: list[str]) -> None:
        if len(header) != 5:
            self.fail("schema", f"登记表表头 MUST 是 5 列（kind/文件/站点锚/期望值/对应库层表表达式），"
                                f"实际 {len(header)} 列")
        if not rows:
            self.fail("schema", "登记表**为空** ⇒ ⇒ fail-closed")
            return
        for i, r in enumerate(rows, 1):
            tag = f"第 {i} 行"
            kind = r["kind"]
            if kind not in KINDS:
                self.fail("schema", f"{tag}：kind `{kind}` 不在枚举 {KINDS} 内")
                continue
            if not r["file"]:
                self.fail("schema", f"{tag}：文件列**不得为空**")
            if kind in ("definition", "guard"):
                # 派生排除行：只登记文件
                if r["expect"] or r["expr"]:
                    self.fail("schema", f"{tag}（kind={kind}）：期望值/第 5 列 MUST 留空"
                                        f"（派生排除行只登记文件）")
                continue
            if not r["anchor"]:
                self.fail("schema", f"{tag}（kind={kind}）：站点锚**不得为空**")
                continue
            if kind in ("derived", "literal"):
                if not INT_RE.match(r["expect"]):
                    self.fail("schema", f"{tag}（kind={kind}）：期望值列 MUST 是**纯整数字面量**"
                                        f"（`0x80102000` 形态），实际 `{r['expect']}`")
                if not r["expr"]:
                    self.fail("schema", f"{tag}（kind={kind}）：第 5 列（对应库层表表达式）MUST 填")
            elif kind in ("size_exempt", "none"):
                if r["expect"]:
                    self.fail("schema", f"{tag}（kind={kind}）：期望值列 MUST 留空"
                                        f"（该 kind 无常量取值可比）")
                if not r["expr"]:
                    self.fail("schema", f"{tag}（kind={kind}）：第 5 列（理由 / 库层表达式）MUST 填")
            # 锚点归属域
            if kind == "derived":
                if r["anchor"] not in ADDRESS_SYMBOLS:
                    self.fail("schema", f"{tag}（kind=derived）：站点锚 `{r['anchor']}` "
                                        f"不属于**地址符号集** {sorted(ADDRESS_SYMBOLS)}")
            elif kind == "size_exempt":
                if r["anchor"] not in SIZE_SYMBOLS:
                    self.fail("schema", f"{tag}（kind=size_exempt）：站点锚 `{r['anchor']}` "
                                        f"不属于**尺寸符号集** {sorted(SIZE_SYMBOLS)}")
                if ".base" in r["anchor"]:
                    self.fail("schema", f"{tag}（kind=size_exempt）：MUST NOT 是 `.base` 引用")
            elif kind == "none":
                if r["anchor"] not in PREDICATE_SYMBOLS | NO_EXPR_SYMBOLS:
                    self.fail("schema", f"{tag}（kind=none）：站点锚 `{r['anchor']}` "
                                        f"既不是谓词也不是无库层表达式的常量")
            elif kind == "literal":
                if not INT_RE.match(r["anchor"]):
                    self.fail("schema", f"{tag}（kind=literal）：站点锚 MUST 是**裸字面量**，"
                                        f"实际 `{r['anchor']}`")

    def check_p1(self, rows: list[dict[str, str]]) -> None:
        """P1：站点取值 == 登记的期望值（基准 = **手写期望值**，不是表值）。"""
        for i, r in enumerate(rows, 1):
            tag = f"第 {i} 行"
            if r["kind"] == "literal":
                if r["anchor"] not in (self.code_of(r["file"]) or ""):
                    self.fail("P1", f"{tag}：站点 `{r['file']}` 中**找不到**字面量原文 "
                                    f"`{r['anchor']}` ⇒ ⇒ 站点已漂移（或被改成别的段地址）")
                    continue
                value = int(r["anchor"], 0) if INT_RE.match(r["anchor"]) else None
            elif r["kind"] == "derived":
                value = self.resolve(r["anchor"])
            else:
                continue
            if value is None:
                self.fail("P1", f"{tag}：站点 `{r['file']}` 的 `{r['anchor']}` "
                                f"**无法解析出取值** ⇒ ⇒ 站点不存在或不是库层表达式")
                continue
            expect = int(r["expect"], 0) if INT_RE.match(r["expect"]) else None
            if expect is None:
                continue
            if value != expect:
                self.fail("P1", f"{tag}：站点 `{r['file']}` 的 `{r['anchor']}` 取值 "
                                f"`0x{value:X}` != 登记的期望值 `0x{expect:X}`")

    def check_p1b(self, rows: list[dict[str, str]]) -> None:
        """P1-b：期望值 == 对应库层表表达式的取值（与 P1 **独立**的一条检查）。"""
        for i, r in enumerate(rows, 1):
            tag = f"第 {i} 行"
            if r["kind"] not in ("derived", "literal"):
                continue
            if not INT_RE.match(r["expect"]):
                continue
            table_value = self.resolve(r["expr"])
            if table_value is None:
                self.fail("P1-b", f"{tag}：第 5 列的库层表表达式 `{r['expr']}` "
                                  f"**无法解析** ⇒ ⇒ 站点与表值的链路断了")
                continue
            expect = int(r["expect"], 0)
            if table_value != expect:
                self.fail("P1-b", f"{tag}：期望值 `0x{expect:X}` != 库层表表达式 `{r['expr']}` "
                                  f"的取值 `0x{table_value:X}`")

    def check_p3(self, rows: list[dict[str, str]]) -> None:
        """P3：按 kind 判**站点文本**（真判据，不是格式校验）。"""
        for i, r in enumerate(rows, 1):
            tag = f"第 {i} 行"
            kind = r["kind"]
            if kind in ("definition", "guard"):
                continue
            code = self.code_of(r["file"])
            if code is None:
                continue
            if kind == "derived":
                # 站点锚 MUST 是库层地址表达式（MUST NOT 是裸字面量）
                if INT_RE.match(r["anchor"]):
                    self.fail("P3", f"{tag}（kind=derived）：站点锚 MUST 是**库层地址表达式**，"
                                    f"不得是裸字面量 `{r['anchor']}`")
                # 第 5 列 MUST 能追溯到一个库层表表达式
                if self.resolve(r["expr"]) is None:
                    self.fail("P3", f"{tag}（kind=derived）：第 5 列 `{r['expr']}` "
                                    f"无法追溯到库层表 ⇒ ⇒ 「站点 == 表值」的链路断了")
            elif kind == "literal":
                # 站点文本 MUST 含该字面量的**原文**
                if r["anchor"] not in code:
                    self.fail("P3", f"{tag}（kind=literal）：站点文本 MUST 含期望值的原文 "
                                    f"`{r['anchor']}`（文件 `{r['file']}` 中找不到）")
            elif kind == "size_exempt":
                # 只允许尺寸符号（MUST NOT `.base`）
                if ".base" in r["anchor"] or r["anchor"] not in SIZE_SYMBOLS:
                    self.fail("P3", f"{tag}（kind=size_exempt）：站点锚 `{r['anchor']}` "
                                    f"不是合法的尺寸符号")
            elif kind == "none":
                if r["anchor"] in PREDICATE_SYMBOLS and r["anchor"] not in code:
                    self.fail("P3", f"{tag}（kind=none）：谓词 `{r['anchor']}` 在文件 "
                                    f"`{r['file']}` 中找不到")

    def check_rb(self, rows: list[dict[str, str]]) -> None:
        """R-b：每条登记行指向的**站点 MUST 存在**（陈旧行 ⇒ 红）。

        ⚠️ **粒度 = 逐处引用**（ADR-083 D1-a「每处引用一行」）⇒ ⇒ 同一 `(文件, 站点锚)`
        在登记表里**可以有多行** ⇒ ⇒ 它们与该文件里的**多处 occurrence 按顺序一一对位**
        ⇒ ⇒ 「登记行数」MUST == 「occurrence 数」⇒ ⇒ 少 ⇒ 未登记（红）· 多 ⇒ 陈旧（红）。
        """
        for i, r in enumerate(rows, 1):
            tag = f"第 {i} 行"
            if not r["file"]:
                continue
            p = self.repo / r["file"]
            if not p.is_file():
                self.fail("R-b", f"{tag}：登记的文件 `{r['file']}` **不存在** ⇒ ⇒ 陈旧行")
                continue
            if r["kind"] in ("definition", "guard"):
                continue
            code = self.code_of(r["file"])
            if code is None:
                continue
            if r["anchor"] not in code:
                self.fail("R-b", f"{tag}：站点 `{r['anchor']}` 在 `{r['file']}` 中**已不存在** "
                                 f"⇒ ⇒ 陈旧行 ⇒ ⇒ 登记表 MUST 同步")

    def check_counts(self, rows: list[dict[str, str]],
                     hits: dict[tuple[str, str], list[int]]) -> None:
        """R-a（双向 1:1）+ R-b（逐处对位）：登记行数 MUST == occurrence 数。

        * **R-a①** 命中但未登记（occurrence 数 > 登记行数）⇒ ⇒ 新增下游无人拦。
        * **R-a②** 已登记但不再命中（登记行数 > occurrence 数）⇒ ⇒ 陈旧登记行。
        * **R-b**  字面量站点（不在 P2′ 命中集内）同样按「逐处对位」判。
        """
        excluded = {r["file"] for r in rows if r["kind"] in ("definition", "guard") and r["file"]}
        hits = {k: v for k, v in hits.items() if k[0] not in excluded}

        reg_symbol: dict[tuple[str, str], int] = {}
        reg_literal: dict[tuple[str, str], int] = {}
        for r in rows:
            if r["kind"] in ("definition", "guard") or not r["anchor"]:
                continue
            key = (r["file"], r["anchor"])
            if r["kind"] == "literal":
                reg_literal[key] = reg_literal.get(key, 0) + 1
            elif r["kind"] in P2_KINDS and r["anchor"] in SCAN_UNIVERSE:
                reg_symbol[key] = reg_symbol.get(key, 0) + 1

        for key in sorted(set(hits) | set(reg_symbol)):
            rel, expr = key
            n_hit = len(hits.get(key, ()))
            n_reg = reg_symbol.get(key, 0)
            if n_hit > n_reg:
                self.fail("R-a", f"命中但**未登记**：`{rel}` 的 `{expr}` 有 {n_hit} 处引用，"
                                 f"登记表只有 {n_reg} 行 ⇒ ⇒ 未登记的下游无人拦")
            elif n_reg > n_hit:
                self.fail("R-a", f"已登记但**不再命中**：`{rel}` 的 `{expr}` 已无引用，"
                                 f"登记表仍有 {n_reg} 行 ⇒ ⇒ 陈旧登记行")

        for key in sorted(reg_literal):
            rel, lit = key
            n_reg = reg_literal[key]
            code = self.code_of(rel) or ""
            n_hit = code.count(lit)
            if n_hit != n_reg:
                self.fail("R-b", f"字面量站点 `{rel}` 的 `{lit}`：登记表 {n_reg} 行，"
                                 f"文件里 {n_hit} 处 ⇒ ⇒ 站点已漂移（或被删）⇒ ⇒ 陈旧行")

    # ── 主流程 ──────────────────────────────────────────────────────────────────
    def run(self) -> int:
        reg_path = self.repo / ".rddf/checks/address-map-sites.tsv"
        if not reg_path.is_file():
            self.fail("schema", f"登记表不存在：{reg_path.relative_to(self.repo)} ⇒ ⇒ fail-closed")
            return self.report()
        text = reg_path.read_text(encoding="utf-8", errors="replace")
        header = next((ln.split("\t") for ln in text.split("\n")
                       if ln.strip() and not ln.lstrip().startswith("#")), [])
        rows = self.parse_registry(text)
        if not rows:
            self.fail("schema", "登记表**无数据行** ⇒ ⇒ fail-closed")
            return self.report()
        if not self.table_values:
            self.fail("schema", "**表值来源缺失**（探针未产出）⇒ ⇒ fail-closed")
            return self.report()
        self.load_aliases()
        self.check_schema(rows, header)
        self.check_p1(rows)
        self.check_p1b(rows)
        self.check_p3(rows)
        self.check_rb(rows)
        hits = self.scan()
        self.check_counts(rows, hits)
        return self.report(hits, rows)

    def report(self, hits=None, rows=None) -> int:
        if self.violations:
            print(f"❌ verify_address_map_single_truth: FAIL（{len(self.violations)} 项违规）")
            for check, msg in self.violations:
                print(f"   - [{check}] {msg}")
            return 1
        if hits is not None and rows is not None:
            print(f"✅ verify_address_map_single_truth: PASS"
                  f"（登记 {len(rows)} 行 · P2′ 命中 {len(hits)} 个 (文件, 表达式) 对）")
        else:
            print("✅ verify_address_map_single_truth: PASS")
        return 0

    # ── 站点列举（**只列站点，不产出期望值** ⇒ 登记表 MUST NOT 由本模式生成）──────
    def list_sites(self) -> int:
        self.load_aliases()
        hits = self.scan()
        print(f"# (文件, 站点锚) 对 = {len(hits)}")
        for (rel, expr), lines in sorted(hits.items()):
            print(f"{rel}\t{expr}\t{len(lines)}\t{','.join(str(x) for x in lines)}")
        return 0


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(description="地址映射「单一真相」登记表的护栏分析器")
    ap.add_argument("--repo", required=True, help="仓库根目录")
    ap.add_argument("--table-values", default="", help="探针输出（`name=value` 每行一条）")
    ap.add_argument("--alias-source", default="",
                    help="别名定义源（默认 = <repo>/include/cpu/riscv/address_decoder.h）")
    ap.add_argument("--list-sites", action="store_true",
                    help="只列站点（**不产出期望值** ⇒ 登记表 MUST NOT 由本模式生成）")
    args = ap.parse_args(argv)

    repo = pathlib.Path(args.repo).resolve()
    values: dict[str, int] = {}
    if args.table_values:
        vp = pathlib.Path(args.table_values)
        if not vp.is_file():
            print(f"❌ 表值来源不存在：{vp}", file=sys.stderr)
            return 1
        for line in vp.read_text(encoding="utf-8").split("\n"):
            if "=" not in line:
                continue
            name, _, val = line.partition("=")
            try:
                values[name.strip()] = int(val.strip(), 0)
            except ValueError:
                continue

    alias_source = args.alias_source
    if alias_source and not pathlib.Path(alias_source).is_absolute():
        alias_source = str(repo / alias_source)
    a = Analyzer(repo, values, alias_source)
    if args.list_sites:
        return a.list_sites()
    rc = a.run()
    if args.table_values:
        pass
    else:
        rc = 1
    return rc


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
