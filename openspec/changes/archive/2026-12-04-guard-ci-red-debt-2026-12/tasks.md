# Tasks: 预存红 / 空转护栏 / CI 全红的收口

> **立项**：2026-12-03 · 母 improvement = `.rddf/improvements/rv32i-soc-platform-2026-11.md`
> · roadmap = `.rddf/roadmap/soc-bus-changes-2026-11.md`（护栏面另立行）
> **前置**：无

## 0. 开工前

- [x] T0.1 **Q3 = 用户裁决（2026-12-03）= ② 优化用例** ⇒ ⇒ 口径载体 = **ADR-085**（Accepted ·
      **D1–D5**）⇒ ⇒ **不再阻塞** ⇒ ⇒ 本批 MUST 与 ADR-085 逐条对齐
- [x] T0.2 Q1 / Q2 定案（认得的锚点形态范围 · 命名债走改名还是登记）
      ⇒ ⇒ **Q1 = 分组形态**（可比较量 = 各组之和，与 `verify_test_counts.sh` 的锚点「和」判据 +
      `verify_example_test_wiring.sh` 的 C2 **同一口径**；标量 `- <KEY>: <N>` 作为退化的兼容形态）
      ⇒ 落地见 **T1.1**
      ⇒ ⇒ **Q2 = 用户裁决「登记」**（不做改名）⇒ 债的根因 / 失效条件 / 退出条件 =
      `.rddf/checks/port-naming-debt.md` ⇒ 落地见 **§6 ①**（g3 批）
      ⇒ ⇒ ⚠️ 两问在各自批次内**已实际定案**，本行此前未勾 = **账面遗漏** ⇒ 归档时补记（不是新做的决策）

## 1. g1 —— ④ 锚点护栏 fail-closed

- [x] T1.1 `scripts/update_test_count_anchors.sh` 支持**分组形态**锚点（`lib=…, riscv-…=…`）
      ⇒ ⇒ **可比较的量 = 各组之和**（与 `verify_test_counts.sh` 的锚点「和」判据 +
      `verify_example_test_wiring.sh` 的 C2 **同一口径** ⇒ ⇒ 不另立第二套实现）
      ⇒ ⇒ 旧形态（标量 `- <KEY>: <N>`）**仍兼容**（= 分组的退化情形）
- [x] T1.2 解析不到锚点 ⇒ ⇒ MUST **判红**（MUST NOT 「跳过」而绿）
      ⇒ ⇒ 三条 fail-closed 路径：① 锚点行**不存在** ② 锚点行存在但**分组串非法**
      ③ **取不到实际值**（工具挂了 ⇒ ⇒ 无法判定 ⇒ ⇒ 判红）⇒ ⇒ `--check` 的退出码 = **2**
- [x] T1.3 **投毒自证**：改一个锚点 ⇒ ⇒ 必红 ⇒ ⇒ 还原 ⇒ 复绿（自证形态 MUST 可重复）
      ⇒ ⇒ 新增 `--self-test`（三份投毒：① **分组**锚点 `lib` 组 +1 ② 锚点行**整行删掉**
      ③ 分组串**非法**（`lib=abc`）⇒ ⇒ 各自必红 + 基线绿）⇒ ⇒ **自证形态可重复**（每次运行重跑）
- [x] T1.4 既有用法兼容（`--check` / `--dry-run` / `apply`）⇒ ⇒ 三种模式保留 + 新增 `--agents <path>`
      （自证用）⇒ ⇒ ⚠️ **apply 模式对分组锚点 MUST 保持分组结构** ⇒ ⇒ 逐组重写（**不是**把总数
      塞进第一组 ⇒ 那会破坏 `verify_test_counts.sh` 的逐组判据）⇒ ⇒ `CTEST_TOTAL` /
      `VERILATOR_E2E_TOTAL` 的逐组值由 `scripts/lib/product_lines.py --counts` 派生
      （= `verify_test_counts.sh` 同源 ⇒ ⇒ 漂移会**护栏红**而非静默分叉）
      ⇒ ⇒ 其余三个锚点的**逐组归属不可从工具推导** ⇒ ⇒ 差额落第一桶（= 仓内既有约定：
      `DUAL_BACKEND_PARITY_*` 的第一桶是历史遗留桶 · lib 级测试也计在那一桶）

### 1.1 g1 批进度记录（2026-12-03 · builder）

**旧实现的空转机理（实测复现）**：锚点行是 `- CTEST_TOTAL: lib=289, riscv-mini=2, riscv-full=6`
⇒ ⇒ 旧实现的 `grep -oE "^[-*] ${key}: [0-9]+"` **匹配不到**（分组形态不是标量）
⇒ ⇒ `documented` 为空 ⇒ ⇒ 五个锚点全走「AGENTS.md 里没有该锚点 ⇒ 跳过」分支
⇒ ⇒ `drift` 恒 0 ⇒ ⇒ **以绿退出** ⇒ ⇒ **假绿** ⇒ ⇒ 而它被多份验收报告当**证据**引用。

**本版的处置**：① 分组形态**真比较**（各组之和 vs 实测总数）⇒ ⇒ 漂移能被发现；
② 解析不到 / 取不到 ⇒ ⇒ **判红**（exit 2）⇒ ⇒ 「判不了」≠「绿」；
③ `--self-test` 三份投毒各自必红 + 基线绿。

⚠️ **实测纠正立项时的描述**：立项（`proposal.md` 的 Why 表 ④）写「五锚点全报**没有该锚点 ⇒ 跳过**」
⇒ ⇒ **逐字属实**（实测复现）⇒ ⇒ 但**「空转」的另一半**是「取不到实际值 ⇒ 跳过」
⇒ ⇒ 本版把它也改成 fail-closed（**同一类假绿** ⇒ ⇒ 一并收）。


## 2. g2 —— ② 分析器对 raw string 稳健

- [x] T2.1 `scripts/lib/assertion_quality.sh` 的逐用例扫描 MUST 跳过 raw string 区段**且计入**
      ⇒ ⇒ 实现 = `inrs` / `rsend`（**跨行**状态机 · `R"<delim>( ... )<delim>"` ⇒ 内容不计数、
      **所在用例照常计入**）⇒ ⇒ ⚠️ **同时修了实测的**真实**根因**（见 §2.1）
- [x] T2.2 `test_rv32i_soc_dual_parity` MUST 报「逐用例计数 == 分析器字面用例数」
      ⇒ ⇒ **15 == 15**（修前 14 ≠ 15）
- [x] T2.3 fixture MUST 覆盖「文件含 raw string」形态 ⇒ ⇒ `verify_assertion_quality_fixtures.sh` 绿
      ⇒ ⇒ 新增 **2** 个 fixture：`raw_string.cpp` + `digit_separator.cpp`（各自带判别力证据）
- [x] T2.4 ⚠️ 覆盖扩大后**暴露的新违规 MUST 逐条处置**（MUST NOT 靠缩面消解）
      ⇒ ⇒ 实测：**无新违规**（32 个源里只有 1 个计数变化 ⇒ 见 §2.1 的 Δ 表）

### 2.1 g2 批进度记录（2026-12-03 · builder）

⚠️ **实测纠正立项时的归因（如实登记）**：立项写的是「分析器对 **raw string** 不稳健」
⇒ ⇒ raw string **确实是**一个真实隐患（旧扫描器只认 `"..."` ⇒ 内容里的裸 `"` 会提前收尾），
**但它不是** `test_rv32i_soc_dual_parity` 的 14≠15 的根因。真因 = **C++14 数字分隔符**：

```
        {1, 0x1234'5000ull},
```
`{` 在撇号**之前**、`}` 在**之后** ⇒ 旧扫描器把撇号当**字符字面量**开头 ⇒ 吞掉 `}` ⇒
brace 深度 **+1/行** ⇒ 最后一个用例（`CsrInstrsCrossBackend`，写回期望表里全是这种形态）
的收尾 `}` 永远等不到 ⇒ **一条 `C` 行都不产出** ⇒ 14 ≠ 15。
`A`（断言总数）不受影响 ⇒ 这解释了「为什么只有逐用例计数红、断言总数不红」。

**修法（两件，同一份分析器）**

| # | 机制 | 判据 |
|---|---|---|
| ① | **数字分隔符**：撇号左侧是数字/十六进制字母 **且** 左侧 token 里含数字 ⇒ 是数值字面量的一部分（`is_digit_sep()`） | 反向对照：字符字面量的撇号左侧是 `(` / 空格 / `,` ⇒ 仍按字面量处理（fixture `digit_separator.cpp` 的 `'t'` 等） |
| ② | **raw string**：`R"<delim>( ... )<delim>"` ⇒ `inrs` / `rsend` 跨行状态机，内容跳过；**所在用例照常计入** | fixture `raw_string.cpp`（内容里带孤立 `}` + 裸 `"` ⇒ 旧扫描器必失衡） |

**判别力证据（同一 fixture，旧 lib vs 新 lib）**

| fixture | HEAD 版 lib | 本版 lib |
|---|---|---|
| `digit_separator.cpp` | `A 2 S 0 E 1` —— **零 `C` 行** ⇒ E 不符 | `A 2 S 0 E 1` + `C 2` ✓ |
| `raw_string.cpp` | `C 0`（内容里的 `}` 提前闭合用例体 ⇒ 4 条断言全落在体外） | `C 2` ✓ |
| 真源 `test_rv32i_soc_dual_parity.cpp` | `C` 行 **14** / `E 15` | `C` 行 **15** / `E 15` ✓ |

**T2.4 的 Δ 扫描（32 个源文件 · 旧 vs 新 · `A`/`C` 行数）**

只有 **1** 个文件变化：`test_rv32i_soc_dual_parity.cpp` 的 `C` **14 → 15**（`A` 恒 208）
⇒ ⇒ **无任何文件的 `A` 变化** ⇒ ⇒ `CH4_ANCHOR` 的 25 条下限**逐字不动**（也不需要动）
⇒ ⇒ 覆盖扩大**没有**暴露新违规（35 个用例全部 ≥ 1 条断言）。

**验证**

| 判据 | 命令 | 结果 |
|---|---|---|
| fixture 自检（C1/C2/C3/C4/C5） | `scripts/verify_assertion_quality_fixtures.sh` | **PASS**（13 个 fixture · 含 2 个新增） |
| 护栏本体（预存红 ② 的收口） | `scripts/verify_example_assertion_quality.sh` | **PASS**（修前 1 处违规 ⇒ 现 0） |
| `test_rv32i_soc_dual_parity` 逐用例 | 同上（C4b 行） | 「**15** 个字面用例，每个都 ≥ 1 条断言」 |


## 3. g3 —— ① 命名债

- [x] T3.1 按 Q2 结论处理 **未登记端口** ⇒ ⇒ ⚠️ **实测 = 78 条**（不是立项写的 5 条 ⇒ ⇒ **scope 变了**：
      `rv32i_full_pipeline.h` **34** · `axi4/peripherals/axi_dma_lite_regs.h` **29** ·
      `stages/full_if_stage.h` **13** · `stages/if_stage.h` **2**）
      ⇒ ⇒ **用户裁决（2026-12-03）= 登记**（不是具名）⇒ ⇒ 已做，见 §3.1
- [x] T3.2 `verify_port_naming.sh` MUST 绿 ⇒ ⇒ **R1 + R2 全绿**（1432 == 1432 · 双向一致）
- [x] T3.3 ⚠️ **测试文件注释里不得提及带 `rst_n` 的组件类名**（`verify_rst_n_wiring` 按**文本提及**判定）
      ⇒ ⇒ 本批**未新增**任何提及（`verify_rst_n_wiring` 绿）

### 3.1 g3 批进度记录（2026-12-03 · builder）

**裁决**：**登记**（用户 2026-12-03）。⚠️ 立项/design §3 Q2 的推荐是在「**5 条**」前提下写的
⇒ ⇒ 实测是 **78 条、跨 4 个文件、含另一条产品线的较新文件**（`axi_dma_lite_regs.h` **29** 条）
⇒ ⇒ **重新确认后**才执行（不按 5 条的旧前提静默处理 15 倍的量）。

**做了什么**

| 载体 | 变化 |
|---|---|
| `.rddf/checks/port-naming-exempt.tsv` | 用 `port_naming.py --write-registry` **整表重生成**（机器面唯一写入口）⇒ ⇒ **+78 行 · 0 行改动/删除**（diff 已核） |
| `scripts/verify_port_naming.sh` | `EXPECTED_EXEMPT_PORTS` **1354 → 1432**（并补齐 c2 的 1358 → 1354 与本次两段来历） |
| `.rddf/checks/port-naming-debt.md` | **新建** = 人读的债登记：判据 / 78 条的分布与根因 / **失效条件** / 退出条件与归属 / 复核命令 |

**失效条件（为什么「登记」不是把债藏起来）**：棘轮身份 = **逐端口的声明文本**
⇒ ⇒ 端口被删 / 改名 / 改类型 / **被具名** ⇒ ⇒ 该行 stale ⇒ **反向判红**
⇒ ⇒ 债只许减不许增；**新增**未具名端口仍立刻红。
⇒ ⇒ **自证**：`--self-test` 的 M3（豁免文件新增未命名端口 ⇒ 正向红）+ M4（登记表少一行 ⇒ 反向红）
在本批之后**仍然各自必红**（还原复绿）⇒ ⇒ 棘轮的判别力**未被 78 行稀释**。

**验证**

| 判据 | 命令 | 结果 |
|---|---|---|
| 护栏本体（预存红 ① 的收口） | `scripts/verify_port_naming.sh` | **PASS**（R1 2174 端口 / 1432 不合规 / 1432 登记 · 逐端口双向一致；R2 锚点 1432） |
| 棘轮判别力 | `scripts/verify_port_naming.sh --self-test` | **PASS**（M1 正向对照 · M2 P1 · M3 正向 · M4 反向 · 还原复绿） |
| rst_n 未新增提及 | `scripts/verify_rst_n_wiring.sh` | PASS |


## 4. g4 —— ③ 运行时预算口径（= **ADR-085 D1–D4**）

> ### dated（2026-12-03 · builder · **开工前的两条实测事实**）
>
> ⚠️ **事实 ①**：ADR-085 现象⑥ 的 **9 条**（`test_rv32i_core_mmio` · `test_rv32i_csr_instructions`
> · `test_rv32i_trap_entry` · `test_rv32i_official_suite_g1..g4` · `test_dma_boot` ·
> `test_full_line_fetch_divergence`）**全部是 `base` 标签** ⇒ ⇒ **不依赖 verilator**
> ⇒ ⇒ **本地可测 Debug 配置的耗时**（`-DCMAKE_BUILD_TYPE=Debug -DBUILD_VERILATOR=OFF`
> 的独立构建树 `build-debug/` · 已建好）⇒ ⇒ D4 的「按配置分别定值」**可实测**，不必靠猜。
>
> ⚠️ **事实 ②**：`test_rv32i_official_suite_g3` **已经**是 `TIMEOUT 600`
> （`examples/riscv-mini/CMakeLists.txt:155` · 2026-12-01 改的，理由「实测 202–204 s ⇒ 余量仅 ~32%」）
> ⇒ ⇒ 它**没有任何登记** ⇒ ⇒ **正是 ADR-085 V11 要治的形态**（「只改 TIMEOUT 数字而不登记」）
> ⇒ ⇒ g4 MUST 把它纳入新登记载体（或改回有依据的值）⇒ ⇒ **不得当作「既有惯例」放过**。
>
> ⚠️ **口径提醒**：本机 **4 核 · load 常在 8–25** ⇒ ⇒ 计时类证据**不可跨机器比较**
> ⇒ ⇒ 登记 MUST 同时记**机器条件**（核数 / 负载 · ADR-085 D4 明文要求）⇒ ⇒ 且
> 「实测」只作**预算依据**，不作正确性证据（正确性判据只看断言）。
>
> **g4 的落地清单（本会话未做完 · 交接给下一会话）**：
> ① `run_all_ported_tests.sh`：**超时与失败分开计数 + 超时 MUST 报实测耗时 + 超时仍使退出码非零**
> （ADR-085 **D1** + **V2** 的反向判据：把超时改成「不计入失败数」的变异 MUST 转红）；
> ② `scripts/verify_example_test_wiring.sh`：同一条口径（它现在是硬编码 `timeout 300`）；
> ③ **脚本可读的登记载体**（目标 / 实测 / **构建配置** / 预算 / 处置 / **复核期**）+
> **复核期到期 fail-closed**（D4 · 先例 = `run_all_ported_tests.sh` 自带的 known-failing STALE 检查）
> ⇒ ⇒ 落点建议 `.rddf/checks/runtime-budget-registry.tsv`（**脚本可读** ⇒ 否则 fail-closed 无法机械化）；
> ④ `ctest` 的 `TIMEOUT` **按配置分别定值**（含事实② 的 600 ⇒ 登记）；
> ⑤ **spec delta**：capability `example-runtime-coverage` 的主 spec 措辞（「超时**记为失败**」）
> MUST 同步为「**报告类目单列** · **门内仍判红**」（**V12** · MODIFIED MUST **逐字完整重述**）；
> ⑥ V3 / V4：若走「优化用例」路径 ⇒ MUST 保留**变异自证**且**逐条核「判据强度未降」**。


- [x] T4.1 按 **ADR-085 D2** 的顺序实施：**优化用例（首选）** → 登记抬预算（例外）→ known-failing
      ⇒ ⇒ **判据 MUST NOT 被放松**（= D3 的允许/禁止清单）
- [x] T4.2 超时 MUST 与失败**可区分**（护栏输出形态）⇒ ⇒ ⚠️ **但门内仍判红**（退出码非零 = **D1**）
      ⇒ ⇒ **MUST NOT** 做成「不计入失败数 ⇒ exit 0」⇒ ⇒ 反向判据（构造必超时 ⇒ 必红）MUST 有
      （= **V2**）
- [x] T4.3 超时 MUST 报出**实测耗时**（= D1 / **V2**）
- [x] T4.4 `tb_riscv_soc` / `tb_riscv_full_soc` 的 30 s 超时 MUST 有明确结论
- [x] T4.5 **登记载体路径 MUST 在本批点名**（= ADR-085 **V1**：目标 / 实测 / **构建配置** / 预算 /
      处置 / 复核期）⇒ ⇒ 载体 MUST 落在**脚本可读**的位置（= **D4** 的 fail-closed 前置）
- [x] T4.6 预算 MUST 按**构建配置**分别定值（= **D4**）⇒ ⇒ 登记 MUST 同时记**机器条件**
      （核数 / 负载）⇒ ⇒ 「实测」可复算
- [x] T4.7 **ctest 的 `TIMEOUT` 属性**（第 ① 层预算）MUST 走**同一流程**（登记 + CHANGELOG +
      复核期 fail-closed = **D4** / **V11**）⇒ ⇒ 现象 ⑥ 的 9 条 MUST 有结论（**V10 ①**）
- [x] T4.8 capability `example-runtime-coverage` 的主 spec 措辞
      MUST 由本 change 的 **spec delta** 同步（= ADR-085 **V12**）⇒ ⇒ 「超时**记为失败**」改为
      「**报告类目单列** · **门内仍判红**」⇒ ⇒ ⚠️ MODIFIED MUST **逐字完整重述**该 Requirement
      （指南规则 3）

### 4.1 g4 批进度记录（2026-12-03 · builder）

**落地清单（与 §4 dated 段的 ①–⑥ 逐条对应）**

| # | 载体 | 变化 |
|---|---|---|
| ① | `run_all_ported_tests.sh` | 超时 vs 失败**分开计数**（`TIMEOUT` 独立于 `FAIL`）· 超时行报 **实测耗时** · **退出码仍非零**（D1）· 每个 example 的预算从登记表 `guard-example` 行取 |
| ② | `scripts/verify_example_test_wiring.sh` | C3 同口径：预算从登记表 `ctest` 行（按构建配置）取 · 超时单列 + 实测耗时 · 仍判红 |
| ③ | `.rddf/checks/runtime-budget-registry.tsv` + `scripts/verify_runtime_budget_registry.sh` | **脚本可读**的登记载体（schema R1–R4 · 复核期 fail-closed · 可选 `--build-dir` 交叉核对）· 人读说明 = `.rddf/checks/runtime-budget-registry.md` |
| ④ | 根 `CMakeLists.txt` 的 `ch_apply_test_budget()` + 3 个 examples CMakeLists | ctest `TIMEOUT` **按构建配置**从登记表覆盖（Release / Debug 分别定值）· 现象⑥ 的 **9 条全部有结论** |
| ⑤ | `specs/example-runtime-coverage/spec.md` | **ADDED** 补「超时仍使护栏判红」+ **MODIFIED** 完整重述「被跟踪的 example MUST 纳入自动化运行护栏」（`记为失败` → `独立类目 + 实测耗时 + 门内仍判红`）⇒ `verify_openspec_delta.sh` R1–R4 全绿 |
| ⑥ | V3 / V4 | 本批**没有优化任何用例** ⇒ V3/V4 为**空集**；理由见下（不是遗漏） |

**D2 的处置选择（必须留痕）**：11 个超预算条目（9 条 ctest + `tb_riscv_soc` / `tb_riscv_full_soc`）
走 **D2 第 2 步（登记抬预算 · 例外）**，不是第 1 步（优化）。理由：

1. 9 条 ctest 的耗时由 **Debug `-O0` + 解释器**决定；把 3300 s 级压回 300 s 需要**删 ISA 用例**
   或**换后端** ⇒ 分别触犯 D3「删覆盖」与「改判据」；
2. 两个 TB 的耗时由**解释器逐拍成本**决定；减拍（`kFillWords` / `kCycles`）是**产品 TB 行为变更**
   ⇒ 本 change 的 Out of Scope（只动护栏 / 登记面 / CI 配置）；
3. ADR-085 §6 明文：「**构建配置差异 MUST NOT 被当作判据缺陷**」⇒ 先按「预算 + 配置」解释。

**复核期**：全部例外行 `review_by=2026-12-24`，到期未复核 ⇒ `--check` 判红 ⇒ 两个护栏启动即退出 1
（D4 fail-closed）。复核动作与退出条件见 `runtime-budget-registry.md` §4。

**实测来源（不是本机负载下的数字）**：CI run `46867171163` 的 ctest 逐条耗时
（`Passed N sec`）+ 5 条「两配置都跑完」的用例实测 Debug/Release 倍率 ⇒ **6.4**
（`stall_integrity` 6.42 · `pipeline_wrapper` 7.68 · `full_core` 6.27 · `full_soc` 5.10
· `pipeline_debug` 6.31）。本机 load ≈ 20 ⇒ **不计时**（计时类证据不可跨机器比较）。

**V2 反向判据（实跑 · fixture）**

| 场景 | 结果 |
|---|---|
| fixture 里放一个 `sleep 5` 的被跟踪 example，预算 1 s | **exit 1** · `TIMEOUT (>1s, elapsed 1s)` · 汇总 `TIMEOUT: 1`（`FAIL: 0`）|
| 同 fixture 换成 `exit 0` | **exit 0** · `PASS: 1` |
| 变异：把「超时」从最终判红条件里去掉（模拟「不计入失败数 ⇒ exit 0」）| **exit 0**（⇒ 证明真实现的红色**确实**依赖 TIMEOUT；V2 的禁止形态会被这条 fixture 抓出）|
| `verify_example_test_wiring.sh` 的 C3 fixture（`slow_test` 预算 1 s）| `**超时**（>1s, elapsed 1s）` 判违规；`ok_test` 仍 PASS |

**机械交叉核对（V11）**：`verify_runtime_budget_registry.sh --check --build-dir build`
与 `--build-dir build-debug` **均 PASS**（登记表的 `ctest` 行 == `ctest --show-only=json-v1`
的实际 TIMEOUT，Release / Debug 两套配置逐条一致）。`verify_example_test_wiring.sh`
的启动检查**已接上**该交叉核对（`--build-dir "$BUILD_DIR"`）⇒ ⇒ 改 CMake 未改登记 /
改登记未改 CMake **都会让它判红**。

**登记表的自证**：`--self-test` = 1 条基线 + 5 条投毒（预算不大于实测 / 复核期已过 / action 非法 /
字段数错 / 重复键）+ 1 条 lookup 优先级 ⇒ 全 PASS。

## 5. g5 —— ⑤ CI 定位 + 收口

- [x] T5.1 `main` 最近失败 run 的**逐 job / step 定位**（`gh run view --log-failed`）⇒ ⇒ **已定位
      三条独立原因**（run `46867171163`）：① Debug job 的 ctest **9 条 `TIMEOUT 300`**（第 ① 层预算 ·
      本地同 TIMEOUT 全绿 ⇒ 差异 = Debug -O0 + CI runner）② Examples Runtime Guard 的 `tb_riscv_soc`
      >30 s（第 ② 层预算）③ Release job 的 `verify_address_map_single_truth` **20 项违规**（真实漂移
      `.verif` 半迁态 + 台账 2≠3 / 3≠2 · **护栏自检输出混入** `ADR-NOPE.md` / `状态非法：'已收囗'`）
      ⇒ ⇒ ⚠️ **③ 不属 ADR-085 决策面**（= **V10 ③**）⇒ ⇒ 只作**登记** ⇒ ⇒ 处置归 **AC5**
- [x] T5.2 每条失败 MUST 被处置或登记（含「早于本 change」的证据）⇒ ⇒ **MUST NOT**「一直红所以不管」
      ⇒ ⇒ **三条逐条给结论**（AC5）：
      · **①**（Debug job · ctest 9 条 `TIMEOUT 300`）⇒ ⇒ **已处置** = g4 批按构建配置登记抬预算
      （`.rddf/checks/runtime-budget-registry.tsv` 的 9 条 `Debug` 行 · 复核期 2026-12-24）
      · **②**（Examples Runtime Guard · `tb_riscv_soc` >30 s）⇒ ⇒ **已处置** = g4 批登记 300 s
      （`guard-example` 行 · 同一复核期）
      · **③**（Release job · `verify_address_map_single_truth`）⇒ ⇒ **已处置**（**用户裁决 = B**）
      ⇒ ⇒ 补登记 full / full-soc 两条新线的 **32 行**（6 个文件）⇒ ⇒ 详见 §5.1「③ 的处置」
- [x] T5.3 本批改动的每个护栏 MUST 跑 `--self-test` ⇒ ⇒ 绿
      ⇒ ⇒ **g5 批补齐**（此前 g4 改过的两个运行时护栏**没有** `--self-test` ⇒ ⇒ 护栏约定
      「每个都支持 `--self-test`」被破）⇒ ⇒ 两个护栏**新增** `--self-test`（判别力自证见 §5.1）
      + 新护栏 `verify_runtime_budget_registry.sh` 的 `--self-test` ⇒ ⇒ **三个都进 CI**
      ⇒ ⇒ AC6 的「若支持 ⇒ MUST 绿」从「不适用」变成「**已跑且绿**」
- [x] T5.4 登记面 / 锚点 / 期望源同批重算且全绿
      ⇒ ⇒ **本批触及的**：`.rddf/checks/guard-reachability.md`（CI 引用集变了 ⇒ 定点更新 3 行）·
      `.rddf/checks/product-lines.md`（预存红 ⑥ 重生成）· 根 `AGENTS.md` 的护栏索引（+1 条）·
      锚点 `CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_*` / `EXAMPLES_TEST_SOURCES`
      **本批不变**（无新增 / 移除测试 target ⇒ ⇒ `verify_test_counts.sh` 绿）
      ⇒ ⇒ ⚠️ **不属本批的**：`address-map-sites.tsv`（③ 的登记面）⇒ ⇒ 见 T5.2 的归属说明
- [x] T5.5 验收报告（逐条 AC + 工具证据 + 遗留清扫 + 已用轮次）
      ⇒ ⇒ **已出**：`.rddf/reviews/guard-ci-red-debt-2026-12-verify.md`（**verifier** · **轮次 2 / 3**）
      ⇒ ⇒ **AC1–AC7 全 PASS**（轮 1 判 AC1–AC4 / AC6–AC7；轮 2 补 AC5 的 CI 证据）
      ⇒ ⇒ 含遗留清扫 7 项复核 · **无返工、重试额度未消耗**
- [x] T5.6 归档 + 回填母 improvement + roadmap 行
      ⇒ ⇒ **已归档**：`openspec/changes/archive/2026-12-04-guard-ci-red-debt-2026-12/`
      （`openspec archive -y` · **未**用 `--skip-specs` / `--no-validate` ⇒ 3 个 spec 已合并：
      `example-assertion-quality` +1 · `example-runtime-coverage` +1 ~1 · `roadmap-bookkeeping-consistency` +1）
      ⇒ ⇒ 前置 CI run = **`47278165659`（`82d6fceb`）整轮 `success`**（Release 81.6 min / Debug 88.3 min）
      ⇒ ⇒ 母 improvement + roadmap 的 C-D2 两行**同批回填**
      ⇒ ⇒ ⚠️ 库存余项（`openspec validate --specs` 的 24 项 WARNING 背景噪声）**不属本 change** ⇒ 只记录

### 5.1 g5 批进度记录（2026-12-03 · builder）

**① 两个运行时护栏补齐 `--self-test`（T5.3 的前置）**

此前 g4 改过的两个护栏**没有** `--self-test` ⇒ ⇒ 护栏约定「每个都支持 `--self-test`
（投毒 → 必红 → 还原复绿）」在它们身上是破的 ⇒ ⇒ **g5 批补齐**：

| 护栏 | 自证内容 | 负向对照（已实跑）|
|---|---|---|
| `run_all_ported_tests.sh` | 5 条断言：① 必超时 ⇒ **exit ≠ 0** + 报告类目 `TIMEOUT`（**不是** `FAIL`）+ 报出实测耗时 ② 正常 ⇒ exit 0 ③ 非超时失败 ⇒ 计入 `FAIL` ④ 登记表缺失 ⇒ 启动即红 ⑤ 例外过复核期 ⇒ 启动即红 | **变异「把 `TIMEOUT` 从最终判红条件里去掉」⇒ exit 0 ⇒ 自证转红**（M1）|
| `scripts/verify_example_test_wiring.sh` | 3 条断言（fixture = **最小仓根**：自带 `CMakeLists.txt` / `AGENTS.md` / `examples/` / 登记表 ⇒ 护栏端到端跑）：① 全快 ⇒ 绿 ② 必超时 ⇒ 判红 + 报告形态是「**超时**（>Ns, elapsed Ns）」 ③ 登记表缺失 ⇒ 启动即红 | **M1「超时不算违规」⇒ exit 0 ⇒ 自证转红**；**M2「超时退化成普通失败」⇒ 报告形态消失 ⇒ 自证转红** |

⚠️ fixture **不绕过校验**：自证用的是一张**合法**的登记表（`RB_REGISTRY` / fixture 自带）⇒ ⇒
「表读不到 ⇒ 跳过 ⇒ 绿」（ADR-085 D5 禁止的形态）在自证里也做不到。
⚠️ `verify_example_test_wiring.sh` 为此新增 `RB_REPO_ROOT`（只给自证 fixture 用 · 正常运行不设）
+ `SCRIPT_DIR` / `REPO_ROOT` 分离（helper 脚本从 `SCRIPT_DIR` 找 ⇒ 不随数据根漂移）。

**② CI 接线**

| step | job | 作用 |
|---|---|---|
| `Verify runtime budget registry` | `build-and-test` | 新护栏**第一次有直接门**（此前只被两个运行时护栏**间接**覆盖 ⇒ 表坏了要等那两个红）|
| `Verify runtime budget registry (self-test)` | `build-and-test` | 5 条投毒各自必红 |
| `Verify example test wiring (self-test)` | `build-and-test` + `pr-verilator-fast` | 3 条断言（见上）|
| `Run examples runtime guard (self-test)` | `examples-runtime` | 5 条断言（见上）|

⇒ ⇒ `.rddf/checks/guard-reachability.md` **定点更新 3 行**（新增 1 个脚本 + 3 个调用入口）
⇒ ⇒ `verify_guard_reachability.sh` 绿（66 个被引用脚本 · 双向 1:1）。

**③ 预存红 ⑥ 收口**：`verify_product_lines.sh` 的 C1（`product-lines.md` 的
`DUAL_BACKEND_PARITY_PAIRS` = 338 vs 根 `AGENTS.md` = 339）⇒ ⇒ 用
`python3 scripts/gen_product_lines.py` **重生成**（`--print | diff` 确认**只有那 1 行**差）
⇒ ⇒ `verify_product_lines.sh` 绿 + `--self-test` 绿。

**④ ③ 的处置（`verify_address_map_single_truth` · 23 项违规 · **用户裁决 = B：本批一并修**）**

⚠️ **裁决背景**：AC5 原文允许 ③「只作登记」（不属 ADR-085 决策面）⇒ ⇒ 但**上一轮 CI run 实测**
（`47093895655`）的 Release job 在 `Verify product lines registry`（第 250 行）就**中止**了 ⇒ ⇒
`Verify address map single truth`（第 727 行）**从未跑到** ⇒ ⇒ 修好 ⑥ 之后 ③ 才会**露出来**
⇒ ⇒ 若只登记不修 ⇒ **push 后 CI 仍红**（红点从 3 个减到 1 个，但仍是红的）⇒ ⇒
**用户 2026-12-03 裁决 = B（本批一并修）⇒ ⇒ 目标是 CI 真绿**。

| 项 | 内容 |
|---|---|
| 现象 | `[R-a] 命中但**未登记**` ×23（6 个文件 · 32 处 occurrence）⇒ ⇒ 根因 = full / full-soc 两条**新**产品线的地址表**从未登记**进 `.rddf/checks/address-map-sites.tsv` |
| 登记内容 | **32 行**（逐处 occurrence 一行）——`full_soc_interconnect_map.h`（kMmioBase ×2 · kMmioBytes ×1）· `rv32i_full_soc_top.h`（8 段 × `.base`/`.size` + kDma.base ×2 + kDma.size ×3）· `test_dma_boot.cpp`（kDma.base）· `test_full_interconnect.cpp`（kMmioBase）· `rv32i_full_core_top.h`（kMmioBase ×2 · kMmioBytes ×1）· `test_full_mmio.cpp`（kMmioBase ×5）|
| **期望值怎么来的** | **手推**自库层表 `include/cpu/riscv/rv32i_mem_map.h`：`kMmioBase = 0x80100000` + 段偏移 × `kMmioSegmentBytes = 0x1000`（kClint +0 · kUart +1 · kGpio +2 · kSpi +3 · kI2c +4 · kPwm +5 · kDma +6 · kTimer +7）⇒ ⇒ **与 mini 线既有登记行逐字一致**（同一张库层表）⇒ ⇒ 交叉核对成立 |
| 站点怎么枚举的 | `scripts/lib/address_map_single_truth.py --list-sites`（**只列站点 · 不产期望值** ⇒ ⇒ 登记表仍 MUST 手写）⇒ ⇒ 行数 MUST == occurrence 数（护栏 R-a①/R-a② 双向 1:1 判它）|
| 护栏 kind 的选择 | `.base` 引用 ⇒ `derived`（第 4 列 = 手推期望值 · 第 5 列 = `riscv::<段>.base`）· `.size` / `kMmioBytes` 引用 ⇒ `size_exempt`（第 4 列留空 · 第 5 列 = 尺寸用途理由）⇒ ⇒ 与 mini / riscv-soc 既有行的 kind 形态**同型** |
| 结果 | `verify_address_map_single_truth.sh` ⇒ **绿**（登记 227 行 · P2′ 命中 132 个 (文件, 表达式) 对）· `--self-test` ⇒ **绿**（5 项投毒全红 + 基线/还原全绿）|
| ⚠️ 边界 | **只动登记面**（`.rddf/checks/address-map-sites.tsv`）⇒ ⇒ **零产品代码改动** ⇒ ⇒ 不触 ADR-077 / ADR-078 的决策面；期望值与库层表**同源** ⇒ ⇒ 不会与 mini 线分叉 |

**⑤ 正常路径未被破坏**：`verify_example_test_wiring.sh`（非自证模式）实测 C0 ✓（`enable_testing()`
第 313 行 < `add_subdirectory(examples)` 第 325 行）· C1 ✓（无违规）· C2 ✓（锚点 32 == 实测 32）
· C3 正常进入并逐条跑 ⇒ ⇒ 冒烟跑到一半被本次会话的 `timeout` 截断（**预期**：C3 要跑全套 ctest）。

**⑥ 第四个 CI 红（修 ①②③⑥ 之后**露出来**的）：`verify_full_fetch_isolation.sh` 的浅克隆假红**

⚠️ **这是同一「被前面 step 挡住」的模式**：`Verify full-line fetch fork isolation`（ci.yml 第 813 行）
排在 `Verify address map single truth`（第 727 行）**之后** ⇒ ⇒ 前三个红修好前它从未跑到。

| 项 | 内容 |
|---|---|
| 现象 | CI run `47122014773` 的两个 matrix leg 都红在 R3：`共享件与 BASELINE（d77c560）有差异：include/cpu/pipeline/stages/if_stage.h` / `…/rv32i_pipeline.h` |
| **本地却绿** | `bash scripts/verify_full_fetch_isolation.sh` ⇒ PASS；且 `git log d77c560..HEAD -- <两文件>` **为空** ⇒ ⇒ **内容一字未改** |
| 真因 | R3 的实现是 `git show "$BASELINE:$path" 2>/dev/null \| diff -q - "$f"` ⇒ ⇒ CI 的 `actions/checkout` 默认 **`fetch-depth: 1`**（浅克隆）⇒ ⇒ `d77c560`（**112 个提交之前**）**取不到** ⇒ ⇒ `git show` 的左岸是**空** ⇒ ⇒ `diff` 判「有差异」⇒ ⇒ **把「无法取证」误判成「内容漂移」** ⇒ ⇒ CI 恒红 / 本地恒绿 |
| 判据修法 | 基线从 **commit 引用** 改成 **内容 blob SHA**：`git hash-object --stdin < file`（**不查历史** ⇒ 浅克隆可判）· 期望值 = `git rev-parse d77c560:<path>` 的 blob ⇒ ⇒ `SHARED_IF_BLOB=843e10ae…` / `SHARED_PIPE_BLOB=3c018d0f…`（**手写**，并附重算命令 + 「合法修改共享件 ⇒ MUST 抬基线」纪律）|
| 失败的**信息面**也修了 | 旧消息只有「有差异」（误导）⇒ ⇒ 新消息打印**基线 blob / 实际 blob** + 抬基线的命令 |
| self-test 顺带变**真判别** | 旧 `r3_shared_untouched_with` 对注入副本调 `git show "$BASELINE:/tmp/…"` ⇒ ⇒ **因路径不在仓内而失败** ⇒ ⇒ 投毒 ③ 一直是「红得对了、红得不是理由」⇒ ⇒ 现在与真实判据**共用** `_r3_one` ⇒ ⇒ 投毒 ③ 的红来自**内容哈希不等** |
| 证据 1（浅克隆复现 + 修复有效）| `git clone --depth=1` 到临时目录后：`git show d77c560:…` ⇒ **rc=128**（复现 CI 条件）；`git hash-object --stdin < …/if_stage.h` ⇒ `843e10ae…` ⇒ ⇒ **== 基线 pin ✓** |
| 证据 2（哈希口径独立复核）| git blob 哈希 = `sha1("blob <len>\\0" + content)` ⇒ ⇒ 用 python `hashlib` 重算，与 `git hash-object` **逐字相同** |
| 证据 3 | 改后 `verify_full_fetch_isolation.sh` ⇒ PASS · `--self-test` ⇒ PASS（三份投毒各自转红 · 基线绿）|
| 同类隐患排查 | 其余 `git show` 用法：`verify_input_port_additions.sh:87`（`rev-parse --verify` 失败 ⇒ **硬失败**）· `measure_new_input_ports.sh:45`（取不到 commit ⇒ **fail-closed exit 2**）· `verify_perf_baseline_anchors.sh:360`（CI step **显式 fetch base branch**）⇒ ⇒ **只有本护栏**把「取不到」当「有差异」|
| 补充证据（后面还有没有红）| 把 ci.yml 里第 813 行**之后**的全部 57 个 step/脚本在本地逐个跑 ⇒ ⇒ **0 个失败** ⇒ ⇒ ⚠️ **这条结论已被 ⑦ 证伪**：本地跑的是 `BUILD_VERILATOR=ON` 的构建 ⇒ ⇒ **环境依赖型红**在本地**结构性不可见**（见 ⑦ 的「本地却绿」）|

**⑦ 第五个 CI 红（修 ④ 之后**露出来**的）：`verify_example_test_wiring.sh` 的 C3 在「无 verilator 的构建」里判 verilator-only 条目**

⚠️ **同一「被前面 step 挡住」模式**：`Verify example test wiring`（ci.yml 第 1386 行）排在
`Verify full-line fetch fork isolation`（第 813 行）之后 ⇒ ⇒ ④ 修好前它从未跑到。

| 项 | 内容 |
|---|---|
| 现象 | CI run `47147195892`（Release leg）红在 C3：`VIOLATION CTest 条目 test_rv32i_hier_rtl 退出码 4（≠ 0, elapsed 0s）` ⇒ 输出末尾 `test cases: 4 / 0 passed / 4 failed` · `assertions: 96 / 92 passed / 4 failed` |
| **本地却绿** | 本机 `build` 是 `BUILD_VERILATOR=ON` ⇒ 直接跑 `test_rv32i_hier_rtl` ⇒ **188 断言全绿** ⇒ ⇒ 上一轮「57 个 step 本地全绿」**漏了它**（环境依赖型红在 ON 构建里**结构性不可见**）|
| 真因 | 该条目**硬依赖 `verilator` 可执行文件**：`:340` lint 块 `std::system("verilator --lint-only …")` + `:451` / `:619` / `:734` 三个 `ch::hier_eq::compare`（VerilatorBackend 用 `popen("verilator --version")` 从 PATH 找）。CI `build-and-test` job 是 `BUILD_VERILATOR=OFF` ⇒ 根 CMakeLists **跳过 submodule 构建**（`CPPHDL_VERILATOR_WRAPPER` 为空 ⇒ 也没有 ctest 的 per-test `ENVIRONMENT` PATH 注入）⇒ verilator 缺席 ⇒ exit 4。**CI 自己的 ctest 用 `-LE 'perf\|verilator_e2e'` 排除了它** ⇒ ⇒ 只有护栏 C3（**直接跑二进制**、绕过 ctest 的 `ENVIRONMENT`）判红 |
| 逐字复现 | 本机 `build-debug`（OFF）+ 纯净 PATH + 冷 `HOME`（= CI 条件）⇒ `rc=4` · `test cases: 4 / 0 passed / 4 failed` · `assertions: 96 / 92 passed / 4 failed` ⇒ ⇒ **与 CI 日志逐字相同**；失败点 = 每个 TEST_CASE 一处（`:340` / `:451` / `:619` / `:734`）|
| 同域另两条 | `riscv_mini_cache_smoke` ⇒ exit 0；`test_rv32i_soc_dual_parity` ⇒ CI 里 exit 0（34 s，靠 `dual_backend_fixture.h` 的 R4「verilator 不在 PATH ⇒ WARN + 提前返回」）⇒ ⇒ **只有 `test_rv32i_hier_rtl` 硬失败** |
| 处置（**用户裁决 = A**）| 护栏 C3 加**显式例外**：条目带 `verilator_e2e` 标签 ∧ 本构建 `BUILD_VERILATOR:BOOL=OFF` ∧ `CPPHDL_VERILATOR_WRAPPER` 为空 ⇒ 该条目**本会判违规**时**不判**，但 MUST 显式列出 + 计数 + 打印实际结果；`BUILD_VERILATOR=ON` 的构建 **MUST 零例外**（且护栏自己把 wrapper 目录注入 PATH ⇒ ON 构建里**真跑**）|
| 依据 | ① 主 spec `example-runtime-coverage`：「既有例外 MUST 走**显式 allowlist**（带根因 + 归位条件 + stale 检查）」⇒ 例外集 = CTest 的 `verilator_e2e` 标签（**唯一真相** · CI 的 ctest 选择也用它 ⇒ 不新增第二份名单）· 根因 = 运行前置不成立 · 归位条件 = ON 构建里 MUST 照判 exit 0 · stale 检查 = ON 构建 MUST 零例外 ⇒ ⇒ **无需 spec delta**（不改判据本身，只落既有例外条款）② ci.yml 同处原文：「**不**用「让全跳过算绿」来修 … 正解是**不跑它**，由 verilator 专用 job 跑」⇒ ⇒ 路线 B（改测试优雅降级）与该明文相邻，**未采用** |
| 判据强度 | **未放松**：条目**照跑**（能 exit 0 的仍判 OK）· 只有「本会判违规」的结果走例外 · C0 / C1 / C2 不受影响 · 标签查询失败 / 键缺失 / `ON` / wrapper 非空 ⇒ 例外**不生效**（fail-closed）|
| 自证 | `--self-test` 从 3 条扩到 **7 条**（15 项检查）：④ OFF⇒不判+列出+计数 · ⑤ ON⇒照判+零例外 · ⑥ 无标签条目失败⇒仍判红 · ⑦ ON 但 wrapper 为空⇒照判（fail-closed）|
| 变异对照（实跑）| **M1** 删例外 ⇒ ④+⑥ 转红（4 项）· **M2** 例外改无条件 ⇒ ⑦ 转红（2 项）· **M3** 例外泄漏到无标签条目 ⇒ ②+⑥ 转红（5 项）；真身复绿。⚠️ **M2 起初恒绿**（ON + wrapper 非空时第一个 `if` 分支先命中 ⇒ `elif` 不执行）⇒ ⇒ 补 ⑥/⑦ 后才被抓住 ⇒ ⇒ **如实登记**（起初的 5 条自证对该变异**无判别力**）|
| 顺带修好的**第六个**红 | `pr-verilator-fast`（`BUILD_VERILATOR=ON`）也跑本护栏（ci.yml:2449），但该 job **不把 verilator 放进 `GITHUB_PATH`**（`verilator-install` 只出现在 cache path 第 1956 行）⇒ ⇒ 护栏直接跑二进制同样找不到 verilator ⇒ ⇒ **该 job 在 PR 事件上今天也是红的**（本次 push 全程 skipped ⇒ 未暴露）⇒ ⇒ 处置 = 护栏在 ON 构建里自己注入 wrapper 目录（尊重 ctest 的 `ENVIRONMENT`）|
| 已知遗留（**记录 · 本批不修**）| C3 **直接跑二进制**，绕过 ctest 的 per-test `ENVIRONMENT` / `RESOURCE_LOCK` ⇒ 本批只补了 PATH 注入；「C3 改走 `ctest -R`」= 独立 work item |

**⑧ 第七个红（本地 ON 配置暴露 · **CI 尚未暴露**）：C3 的「预算上限」比 ctest 更严 ⇒ 慢条目假超时**

⚠️ **与 ⑦ 同型**（C3 **直接跑二进制** ⇒ 绕过 ctest 的 per-test 配置 ⇒ C3 比 ctest 更严）
—— 只是这次暴露的不是「运行前置」而是「**时间上限**」。

| 项 | 内容 |
|---|---|
| 现象 | ⑦ 修完后跑**完整构建**（`build` = ON/Release）的护栏 ⇒ **1 处违规**：`VIOLATION CTest 条目 test_rv32i_soc_dual_parity **超时**（>300s, elapsed 300s）` ⇒ ⚠️ 本地 ON 配置 ⇒ **CI 的 OFF job 上尚未暴露**（该 job 不跑这条的 verilator 路径 ⇒ 34 s 就 exit 0）⇒ ⇒ 但 `pr-verilator-fast`（ON · PR-only）会暴露 ⇒ **该 job 本批实际有两处红**（⑥ verilator 前置 + 本条预算上限）|
| 根因 | C3 的预算 = 登记表 `ctest` 行，**无行则回落历史默认 300 s** ⇒ 而 `test_rv32i_soc_dual_parity` 的 ctest `TIMEOUT` 是 **1500**（调用点带理由：冷缓存需 verilator 编译 + CI runner 慢）⇒ ⇒ **C3 的上限比 ctest 低** ⇒ ctest 能过（rc=0）的条目在 C3 里**超时判红** ⇒ ⇒ **同一类根因的第二处**（⑦ 是「前置」，本条是「上限」）|
| 逐条实测（本机 ctest 单条 · build=ON/Release · verilator v5.048 **暖**缓存 · 4 核 / load 12.3）| `test_rv32i_hier_rtl` **5 s**（rc=0）· `test_rv32i_soc_dual_parity` **478 s**（rc=0）· `riscv_mini_cache_smoke` **3 s**（rc=0）⇒ ⇒ 478 s ≫ 300 s ⇒ 假红确认；另 CMake 注释载 2026-12-02 本机实测 **718 s**（暖缓存 · ctest 路径）|
| 受影响集合 | **恰好 3 条** = 「C3 域内（`build/examples/**` 有二进制）∩ ctest TIMEOUT > 300 ∩ 无登记行」⇒ ⇒ **恰好 = C3 域 ∩ CI ctest 排除集**（那 3 条 `verilator_e2e`）⇒ ⇒ 两处缺口（**运行前置** + **时间上限**）落在**同一组条目**上 |
| 同类隐患排查 | ① C3 域内**无** `perf` 标签条目（CI 的 `-LE 'perf\|verilator_e2e'` 因此不影响 C3 域）② 「需真 verilator 但**刻意不带**标签」的 `test_mem_port_arg_cross_layer_values` 的二进制在 `build/tests/` ⇒ **不在 C3 域内**（CI 按名排除）⇒ ⇒ 除这 3 条外**无同类** |
| 处置（登记面）| 3 条按 schema 登记（`build_config=any` · `measured_s` = 本机实测 + 机器条件 · `budget_s` = **ctest 的既有 TIMEOUT**，V11 要求逐字相等）⇒ 并接进 `examples/riscv-mini/CMakeLists.txt` 的 `ch_apply_test_budget()` foreach（**值逐字相同 ⇒ 零行为变化**，只是把「真相」收到一处）⇒ 登记表 `.md` §5.1 记**范围例外**（说明这不是「回溯登记存量」：这 3 条有实测、且其中一条**本批实际造成假红**）|
| 判据未放松 | 预算**只**从「护栏的 300 s 默认」对齐到「**ctest 的既有 TIMEOUT**」⇒ ctest 的判定**一字未动**；`verify_runtime_budget_registry.sh --check`（V11）在 `build` / `build-debug` 两配置下全绿 · `--self-test` 绿 · `--lookup` 返回 900 / 1500 / 600 |
| **已知遗留（记录 · 本批不做**）| ① **系统性**修法 = 「无登记行时回落 **ctest 的实际 TIMEOUT**」⇒ 本批**不**采用（那会把护栏对挂死条目的保护从 300 s 放宽到 1500 s ⇒ 改的是**保护的强度**，不只是口径）⇒ 独立 work item ② C3 **直接跑二进制**，绕过 ctest 的 per-test `ENVIRONMENT` / `RESOURCE_LOCK` ⇒ 本批只补了 wrapper 目录注入；「C3 改走 `ctest -R`」= 独立 work item |

**⑨ CI 成本收口（2026-12-04 · **用户裁决 = A**）：C3 从 Debug leg 移出（**保留** Debug 的 `Run tests`）**

| 项 | 内容 |
|---|---|
| 现象（**成本**，不是红）| 一轮 CI 里 `ubuntu-22.04 - Debug` 的 `Verify example test wiring` 实测 **~3 h**（同 job 的 `Run tests` 只 51 min）⇒ ⇒ 拖长每轮 CI（也拖长本轮的 AC5 证据）|
| 根因 | C3 **串行**重跑 CTest 里每个 examples 条目，而同一 job 的 `Run tests` 刚刚**并行**（`-j`）跑过它们 ⇒ ⇒ Debug 下（每条慢 ~6.4×：official suite 四条实测 1793–2248 s）那是**纯重复** |
| 为什么**不**整 leg 移除 | Release 定义 `-O2 -DNDEBUG`（`CMakeLists.txt:160`）⇒ **55 个 `assert()` 被编译掉**；Debug（`-g -O0`）才执行它们 ⇒ ⇒ 仓内已记录过「被 NDEBUG 掩盖」的真实缺陷（`include/axi4/axi4_lite_matrix.h:250-254` ⇒ 修复 `63831536`）⇒ ⇒ Debug leg 的 `Run tests` = **真实覆盖**，MUST 保留 |
| 处置 | `.github/workflows/ci.yml`：只给 `build-and-test` 的**主 step** 加 `if: matrix.build_type == 'Release'` ⇒ ⇒ `Run tests`（两端）+ `Verify example test wiring (self-test)`（两端）**保持不变** |
| 判据未放松 | C3 的判定逻辑**一字未改**；Release leg 仍逐条跑（含 error/fatal 日志检查）；Debug 的 exit 码仍由 `Run tests` 覆盖 |
| 代价（已登记）| Debug 下「日志含 error/fatal」不再由 C3 检 ⇒ ⇒ 该类信号只剩 Release leg（`Run tests` 不看日志）|
| 可达性 | `verify_guard_reachability.sh` ⇒ **PASS**（`gate_type = none`：`self-test` 调用点无 gate ⇒ 脚本总体可达 ⇒ 登记表**无需**改）|
| 效果 | 每轮 CI 省 **~3 h**（Debug leg 从 ~4.5 h → ~1.5 h）|

## 6. 预存红（本批要收的项：①–⑥）

| # | 护栏 | 现象 | 收口批次 |
|---|---|---|---|
| ① | `verify_port_naming.sh` | ~~5 条未登记端口~~ ⇒ ⇒ **实测 78 条** ⇒ ⇒ ~~**g3**~~ ⇒ ⇒ **g3 批已收口**（用户裁决 = 登记；债的根因 / 失效条件 / 退出条件 = `.rddf/checks/port-naming-debt.md`；`--self-test` M1–M4 仍各自必红）| g3 ✅ |
| ② | `verify_example_assertion_quality.sh` | 逐用例 14 ≠ 15 ⇒ ~~**g2**~~ ⇒ ⇒ **g2 批已修**（真因 = C++14 **数字分隔符**被误当字符字面量 ⇒ brace 失衡；raw string 同批加固）⇒ ⇒ 现 **15 == 15** · 全绿 | g2 ✅ |
| ③ | `verify_example_test_wiring.sh` / `run_all_ported_tests.sh` | 退出码 124（超时与失败混同）| **g4 批已收口**：超时独立计数 + 实测耗时 + **门内仍判红**（D1/V2）· 预算按配置登记（`.rddf/checks/runtime-budget-registry.tsv` + `ch_apply_test_budget()`）⇒ 9 条 ctest + 2 个 guard example 有结论；⚠️ **CI 是否转绿**归 **g5/V6** | g4 ✅ |
| ④ | `update_test_count_anchors.sh --check` | ~~**空转**（假绿）~~ ⇒ ⇒ **g1 批已修**（分组形态真比较 + 三条 fail-closed + `--self-test` 三份投毒）⇒ ⇒ ⚠️ **它不在 CI**（是**工具**不是**门**）⇒ ⇒ CI 侧的锚点守门仍由 `verify_test_counts.sh` 承担（已在 CI）⇒ ⇒ 「加进 CI」归 **g5 批** | g1 ✅ |
| ⑤ | CI `main` | 最近 5 次 run 全 failure | g5 |
| ⑥ | `verify_product_lines.sh` | **C1 发现集 != 登记集**：`.rddf/checks/product-lines.md` 的 `DUAL_BACKEND_PARITY_PAIRS` = **338**，而根 `AGENTS.md` 已是 **339**（`009014b6` · C-B8 **c1** 重算锚点时**未重生成** product-lines.md）⇒ ⇒ `gen_product_lines.py --check` 报陈旧 | **g5 批已收口**：`python3 scripts/gen_product_lines.py` 重生成（`--print | diff` 确认**只差那 1 行**）⇒ ⇒ `verify_product_lines.sh` 绿 + `--self-test` 绿 | g5 ✅ |
