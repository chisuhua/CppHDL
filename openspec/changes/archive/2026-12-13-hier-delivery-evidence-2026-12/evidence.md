# 交付证据（ADR-089 · 本 change 自我适用）

> ⚠️ 性质：**自我适用**——本文件证明「证据块可产出」，**不**宣称对未来 change 有机器强制（ADR-089 §3-C）。
> 字段清单的机器可读源 = `.rddf/checks/stream-soc-integration-gates.md` 的 `# EVIDENCE:` 行。
> 人读模板 = `docs/developer_guide/patterns/HIERARCHICAL-DELIVERY-EVIDENCE.md`（唯一一处）。

## 1. 归属

- **HEAD**: `f5a947b4a00983b2158425509985de4dba7e8aea`
- **工作树**: `git status --porcelain` **为空**（证据产出时；此后仅允许 docs-only 提交）

## 2. 两支护栏退出码

| 护栏 | rc | 墙钟 |
|---|---|---|
| `scripts/verify_examples_rtl_sim.sh` | **0** | 450 s |
| `scripts/verify_hierarchical_rtl.sh` | **0** | 25 s |
| `scripts/verify_hierarchical_rtl.sh --self-test` | **0** | 10 s |

**成本（改前 → 改后 · `verify_hierarchical_rtl.sh`）**：**14 s → 25 s**（R8′ 从 1 个 emitter 扩到 4 个）。
`verify_examples_rtl_sim.sh` 的 450 s 是**既有**开销（每个 PR 都跑），不是本 change 的增量。

## 3. 两形态 RESULT（4 个交付单元）

| 单元 | 扁平 | 层次化 |
|---|---|---|
| `riscv-mini` | `tb_rv32i_soc`: `RESULT: checks=24 fails=0` | `riscv-mini-rv32i-soc-hier`: `RESULT: checks=24 fails=0` |
| `riscv-full-soc` | `tb_riscv_full_soc`: `RESULT: checks=8 fails=0` | `riscv-full-rv32i-soc-hier`: `RESULT: checks=8 fails=0` |
| `stream-mini` | `tb_stream_riscv_mini`: `RESULT: checks=8 fails=0` | `stream-mini-rv32i-soc-hier`: `RESULT: checks=8 fails=0` |
| `stream-full-soc` | `tb_stream_full_soc`: `RESULT: checks=8 fails=0` | `stream-full-rv32i-soc-hier`: `RESULT: checks=8 fails=0` |

## 4. 端口表判定（R8′ · 独立于产物）

```text
✅ R8′ 覆盖守恒（4 个 kind=hier 单元 · 双向相等 · 锚点=4）
✅ R8′[riscv-mini-rv32i-soc-hier] 顶层端口表 == 手推期望集（独立于产物）
✅ R8′[riscv-full-rv32i-soc-hier] 顶层端口表 == 手推期望集（独立于产物）
✅ R8′[stream-full-rv32i-soc-hier] 顶层端口表 == 手推期望集（独立于产物）
✅ R8′[stream-mini-rv32i-soc-hier] 顶层端口表 == 手推期望集（独立于产物）
✅ R8′ 路由自证（4/4 个单元各判定一次）
```

## 5. ⑧′（层次化非退化）与 ⑩（零驱动门）

```text
✅ ⑧' 层次化形态成立（module 数 8 · 根 = top）    # riscv-mini
✅ ⑧' 层次化形态成立（module 数 18 · 根 = top）   # riscv-full-soc
✅ ⑧' 层次化形态成立（module 数 9 · 根 = top）    # stream-mini
✅ ⑧' 层次化形态成立（module 数 17 · 根 = top）   # stream-full-soc

✅ ⑩ 零驱动门（未驱动信号集合 == 基线）           # × 4（日志见 $RTL_SIM_WORK/<unit>/undriven_lint.log）
```

## 6. spec 作用域守恒（V1 · 一次性机判）

```text
tsv kind=hier:  ['riscv-full-rv32i-soc-hier', 'riscv-mini-rv32i-soc-hier',
                 'stream-full-rv32i-soc-hier', 'stream-mini-rv32i-soc-hier']
delta 内联:     同上（逐个 substring 命中）
双向相等: True
```

复算命令（change 目录内）：

```bash
python3 - <<'PY'
import pathlib
tsv = pathlib.Path(".rddf/checks/examples-rtl-sim-targets.tsv").read_text(encoding="utf-8")
want = {l.split("\t")[0] for l in tsv.splitlines() if l.strip() and not l.startswith("#") and l.split("\t")[1] == "hier"}
delta = pathlib.Path("openspec/changes/hier-delivery-evidence-2026-12/specs/examples-rtl-sim-coverage/spec.md").read_text(encoding="utf-8")
assert {t for t in want if t in delta} == want, "delta 内联的 target 集合 ≠ tsv"
print("OK", sorted(want))
PY
```

⚠️ **归档后置检查（owner = planner/architect）**：`openspec archive` 合并后，主 spec
`openspec/specs/examples-rtl-sim-coverage/spec.md` MUST 含同 4 名 + 生效日期 + 「⑩ 是独立采集调用」句。
（delta 不写入 `## Purpose`；主 spec 的 Purpose 无需改动——本 Requirement 属该 capability 的自然边界内。）

## 7. 自检（判别力）

```text
✅ verify_hierarchical_rtl --self-test PASS（16/16 条投毒对照全部生效）
   · 投毒 12：tsv 删一行 kind=hier ⇒ 覆盖守恒红
   · 投毒 13：发射器缺失 ⇒ fail-closed 且诊断点名单元
   · 投毒 14：stream-full 单端口宽度被改 ⇒ 仅该单元红（路由正确性）
```

## 8. 与本 change 的 AC 对应

| AC | 证据位置 |
|---|---|
| V1 | §6（delta 路径 + 作用域守恒）+ `verify_openspec_delta.sh` R1–R4 |
| V2 | §4（覆盖守恒 + 路由自证 + 锚点等值） |
| V3 | §7（自检 16/16，含 12/13/14） |
| V4 | §4（4 个 tuple 均已比对；推导指针在 `scripts/lib/hier_r8p_expectations.py`） |
| V5 | `.rddf/checks/examples-rtl-expectations.md`（full-soc 权威列 + stream-mini 表口径） |
| V6 | 本文件（7 项齐备 + HEAD 可归属） |
| V7 | `.rddf/checks/stream-soc-integration-gates.md`（`GATE: G3c` / `EVIDENCE:`）+ 分类器 self-test 7/7 |
| V8 | `.rddf/improvements/stream-soc-integration-gate-2026-12.md`（残余 P2 → 已收口） |

⚠️ **实施偏差（如实登记）**：plan 的 Task 7 原写「把 spec 集合判据挂进 `stream_ip_inventory_check.py`」，
实做为**一次性机判 + 复算命令存档**（§6）。理由：delta 是 change-local 文件，归档后路径消失 ⇒
常驻 guard 只能判主 spec，而那要等 archive 之后 ⇒ 会把「未归档」判成红（假的阻塞）。
⇒ 该项由 verifier 按 V1 用 §6 的命令复核；其**永久化**已于 **2026-12-14** 落地：
  `scripts/lib/stream_ip_inventory_check.py` 的 **⑥ 规则**（主 spec 内联的 hier target 集合
  == `.rddf/checks/examples-rtl-sim-targets.tsv` 的 `kind=hier` 集合 · **双向**）⇒ 挂在既有护栏
  `verify_examples_rtl_sim.sh` 的 ⑪ 内 ⇒ 判别力自证 4 条投毒（`--self-test`）。
