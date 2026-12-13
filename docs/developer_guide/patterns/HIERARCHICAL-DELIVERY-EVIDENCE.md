# 层次化两形态交付：证据块模板（ADR-089）

> **唯一人读载体**。机器可读的字段清单在 `.rddf/checks/stream-soc-integration-gates.md` 的 `# EVIDENCE:` 行
> （`select_integration_gates.sh` 直接读它）——本文件**不复述**门定义，只给交付时怎么粘。

## 何时需要

change 满足任一条即需要（ADR-089 D1/D4）：

- 交付单元 = `.rddf/checks/examples-rtl-sim-targets.tsv` 里**有独立 `kind=hier` 行**（当前 4 个）；
- change 触及发射层（`src/hierarchy_*.cpp` / `src/hierarchy_*.h` / `src/codegen_verilog.cpp` / `include/hierarchy_*.h`）。

## 证据块（8 项 · 逐字粘，别转述）

```markdown
### 交付证据（ADR-089）

- **HEAD**: <git rev-parse HEAD 的输出>
- **工作树**: `git status --porcelain` 为空（否则证据不可归属）
- **verify_examples_rtl_sim.sh**: rc=0
- **verify_hierarchical_rtl.sh**: rc=0
- **两形态 RESULT**（每个交付单元一行）：
  - `<target>`（扁平）: `RESULT: checks=<N> fails=0`
  - `<target>`（层次化）: `RESULT: checks=<N> fails=0`
- **端口表判定**（R8′ · 独立于产物）：`R8′[<target>] 顶层端口表 == 手推期望集（<K> 根）` × 4
- **⑧′**（层次化非退化）：`✅ ⑧' 层次化形态成立（module 数 <M> · 根 = top）`
- **⑩**（产品级零驱动）：`✅ ⑩ 零驱动门（未驱动信号集合 == 基线 …）`
```

## 三条纪律

1. **原文承重**：判定行 MUST 从脚本 stdout 原样复制；写「已确认 / 跑过了」不算证据。
2. **可归属**：`HEAD` 只在工作树干净时有效；证据提交之后**只允许 docs-only 提交**。
3. **日志路径非审计物**：`verify_examples_rtl_sim.sh` 的 work 根是固定路径（重跑会覆盖）⇒ 审计靠**上面这段原文**，
   `$RTL_SIM_WORK` 可指向 change 目录但不要把它当判据。

## 失败怎么读

| 症状 | 含义 | 处置 |
|---|---|---|
| `R8′ 覆盖不守恒：缺 tuple=[…]` | 新加了 `kind=hier` 行但没写手推 tuple | 在 `scripts/lib/hier_r8p_expectations.py` 补 tuple（推导指针必写） |
| `R8′[<t>] 发射器缺失/不可执行` | 该 example 没构建 | 构建该 target（错误信息里给了路径） |
| `R8′[<t>] 第 K 项：期望 … 实际 …` | 端口面变了 | **先查推导源**（`__io` 的声明序 / 宽度），改期望表；改顺序必须先改推导源 |
| `⑩ 产物含 lint_off UNDRIVEN` | 有人在产物里灭门 | 删掉那行（门被自我豁免 = 缺陷） |
