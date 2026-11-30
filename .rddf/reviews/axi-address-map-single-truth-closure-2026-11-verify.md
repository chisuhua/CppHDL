# 验收报告 · `axi-address-map-single-truth-closure-2026-11`

> **角色**：verifier（`role-switch.sh verifier --by user` · 2026-11-30）
> **判据来源（按优先级）**：
> ① 用户本次口令 =「切 verifier」（无附加 AC）
> ② `openspec/changes/axi-address-map-single-truth-closure-2026-11/proposal.md` 的
>    `## 验收标准` 段（**AC1–AC8** · 8 条 checkbox）
> ③ 本 change 自己声明的行为（commit / diff 承诺）
> ④ **ADR-083**（Accepted rev. 2026-11-30）的 Verification 章（**V1–V10**）
> **结论**：✅ **PASS（8/8 条 AC 全过 · V1–V10 全过）** ⇒ ⇒ 可归档（**前置**：T-A 的 ADR 收口）
> **已用轮次**：**1 / 3**（`RDDF_VERIFIER_MAX_LOOPS=3`）

---

## 0. 分流判定（`rdd-verifier` skill 是否适用）

```
$ rddf rdd-verify --dry-run
[dry-run] would migrate legacy verifier state → .rddf/state/verifier/.ac-verification.jsonl
No eligible changes to verify (empty queue).
   ↳ no change has all tasks checked (2 change(s) incomplete:
      axi-address-map-single-truth-closure-2026-11, rv32i-full-fetch-bus-2026-11)
```

⇒ **`rdd-verifier` skill 的 canonical 前置不成立** ⇒ ⇒ 走 **本地验收**
（`verifier` 产出契约 1–5 步）。⇒ **未调用 skill**，**未**写 `.rddf/state/verifier/*`
（那是 skill 的 owns 面）。

⚠️ **skill 路径对本 change 结构性不可达（如实登记）**：discovery 的判据是
「`tasks.md` 的 checkbox **全勾**」⇒ ⇒ 而本 change 的 `tasks.md` §9 含 **「验收」「归档」**
两个**后置** checkbox ⇒ ⇒ 它们在验收发生时尚未勾选 ⇒ ⇒ **无论何时都不可能「全勾」**
⇒ ⇒ ⇒ **本地验收是唯一路径**（与 C-A1 同型；C-A1 的 `tasks.md` 无这两个后置 checkbox ⇒
它能进「task-complete but status ∉ {in_worktree, completed}」那一档）。

⚠️ **本地验收的额外门（`iteration.json` 的 `tasks_done == tasks_total > 0`）不可评估**：
本 change 在 `.rddf/state/iteration.json` 中**无条目**（该文件由 `rddf archive-sync` 在
**归档时**写入）⇒ ⇒ **替代证据**：`tasks.md` 的**实施类**任务 **T0–T5.5 全部完成**
（唯 T5.4 的 `ctest` 勾选属 builder 的写集面 ⇒ 本报告 §2② 已给出其绿证据）
⇒ ⇒ 「任务没做完 ⇒ 不判通过」这一意图**已满足**。

---

## 1. 判据逐条判定

### AC1 —— 登记表 + P1 + P1-b ✅

| 子项 | 判定 | 工具证据 |
|---|---|---|
| 登记表存在且 **schema 合规** | ✅ | `.rddf/checks/address-map-sites.tsv` = **195 行**（`derived 112` / `size_exempt 54` / `none 9` / `literal 18` / `definition 1` / `guard 1`）；`bash scripts/verify_address_map_single_truth.sh` → `✅ PASS（登记 195 行 · P2′ 命中 109 个 (文件, 表达式) 对）` |
| `kind` 取值 ⊆ 6 值枚举 | ✅ | 分析器 `check_schema` 的枚举校验；**实测**：把某行锚改成 `*` ⇒ `[schema] 站点锚 '*' 不属于地址符号集`（M3） |
| 期望值列 **纯整数字面量** | ✅ | `awk` 复核：`derived`/`literal` 行中期望值**非** `0x…`/十进制整数的行数 = **0**；实测把期望值改成 `0x80103000`（另一段基址）⇒ **红**（M2） |
| 第 5 列按 `kind` **条件必填** | ✅ | 分析器按 kind 分支校验；实测 `literal` 行第 5 列留空 ⇒ `[schema] 第 5 列（对应库层表表达式）MUST 填`（`--self-test` 的 S2） |
| 表头写明「MUST NOT 由 `--render` 生成」 | ✅ | 登记表第 4–6 行：`⚠️⚠️ **本表 MUST NOT 由 \`--render\` / 任何生成器产出** ⇒ ⇒ 期望值**逐条手写**` |
| **P1**（站点取值 == 期望值）| ✅ | 独立检查（`check_p1`）；M2 ⇒ `[P1] 站点 … 取值 0x80102000 != 登记的期望值 0x80103000` |
| **P1-b**（期望值 == 表值）| ✅ | **独立**检查（`check_p1b`）；M2 ⇒ `[P1-b] 期望值 0x80103000 != 库层表表达式 riscv::kGpio.base 的取值 0x80102000` ⇒ ⇒ **两条检查各自独立命中**（不是同一条） |

### AC2 —— P2′ 发现式 + R-a + R-b ✅

| 子项 | 判定 | 工具证据 |
|---|---|---|
| 新增**未登记**的下游 ⇒ 必红 | ✅ | M1：新增 `examples/riscv-soc/src/tmp_unregistered_probe.h`（引用 `riscv::kGpio.base`）⇒ `[R-a] 命中但**未登记**` |
| 已登记但**不再命中** ⇒ 必红 | ✅ | M8：`rv32i_soc_top.h` 的一处 `riscv::kGpio.base` → 字面量 ⇒ `[R-a] 已登记但**不再命中** … 登记表仍有 2 行` |
| 登记行指向的**站点不存在** ⇒ 必红 | ✅ | M6：`test_rv32i_core_mmio.cpp` 的 `0x80102004u` → `0x80103004u` ⇒ `[R-b] 站点 0x80102004 … 已不存在` + `[R-b] 字面量站点 … 登记表 1 行，文件里 0 处` |
| **非地址用途的合法引用 MUST NOT 假红** | ✅ | 真实仓基线**绿**（`size_exempt 54` 行 = 尺寸用途 + `none 9` 行 = 谓词/无表达式 ⇒ 全部豁免正确）⇒ ⇒ 零假红 |
| 符号集是**显式清单**（禁 glob） | ✅ | 分析器 `SEGMENTS/CONSTANTS/PREDICATES/ALIASES` 四个**显式元组**；另加「别名清单 ⇔ `address_decoder.h` 实际定义」**双向 1:1**（新别名未登记 ⇒ 红） |

### AC3 —— P3 真判据（按 `kind` 判站点文本）✅

| 子项 | 判定 | 工具证据 |
|---|---|---|
| `derived` ⇒ 站点锚 MUST 是库层地址表达式（**MUST NOT** 裸字面量）| ✅ | M3（锚 = `*`）⇒ `[schema] 站点锚 '*' 不属于地址符号集` + `[P3]` 分支同判 |
| `literal` ⇒ 站点文本 MUST 含期望值原文 | ✅ | M6 ⇒ `[P3] 站点文本 MUST 含期望值的原文 0x80102004（文件 … 中找不到）` |
| `size_exempt` ⇒ 只允许尺寸符号、**MUST NOT** `.base` | ✅ | 分析器 `check_p3` 的 `size_exempt` 分支 + `check_schema` 的 `.base` 禁令（**双重**） |
| `none` ⇒ 谓词 / 无库层表达式 | ✅ | `none 9` 行（`in_mmio` 8 + `ADDR_NULL_BASE` 1）⇒ 基线绿 |
| 「格式校验」**不算**判据 | ✅ | P3 判的是**站点文本与登记列的一致性**（`code_of(file)` 里找锚点原文），不是列形状 |

### AC4 —— fail-closed + 排除派生 ✅

| 子项 | 判定 | 工具证据 |
|---|---|---|
| 编译器缺失 ⇒ 红 | ✅ | `CXX=/nonexistent/g++ bash scripts/verify_address_map_single_truth.sh` ⇒ `FAIL：找不到 C++ 编译器 '/nonexistent/g++' ⇒ ⇒ fail-closed` + exit 1 |
| 登记表**缺失** ⇒ 红 | ✅ | 合成树抽掉登记表 ⇒ `[schema] 登记表不存在：.rddf/checks/address-map-sites.tsv ⇒ ⇒ fail-closed` |
| 登记表**为空** ⇒ 红 | ✅ | 合成树登记表置空 ⇒ `[schema] 登记表**无数据行** ⇒ ⇒ fail-closed` |
| `kind` **列缺失** ⇒ 红 | ✅ | 合成树表头改 4 列 ⇒ `[schema] 登记表表头 MUST 是 5 列 … 实际 4 列` |
| 表值来源缺失 ⇒ 红 | ✅ | `--table-values` 指向不存在文件 ⇒ `❌ 表值来源不存在：…`（exit 1） |
| 排除**只**经登记表的 `kind` 列 | ✅ | 分析器 CLI 仅 `--repo / --table-values / --alias-source / --list-sites` ⇒ **无** `--exclude` 类参数；`definition`/`guard` 两行**派生**地剔除命中集（首跑实测：未剔除时库层表自身的 20 个站点全部报「命中但未登记」⇒ ⇒ 剔除确由登记表驱动） |

### AC5 —— `.sv` 走行为判据（V3）✅

| 子项 | 判定 | 工具证据 |
|---|---|---|
| `.sv` 不进 P1/P2′ | ✅ | 扫描路径集 = `include/ src/ examples/ tests/` 且后缀白名单 `{h,hpp,cpp,cc,cxx}` ⇒ ⇒ `.sv` **零对象**（`tb_riscv_soc.sv` 的 15 处指令字不在命中集内） |
| ⑥ 等式 + A7/A8/A9 绿 | ✅ | `bash scripts/verify_examples_rtl_sim.sh` ⇒ `✅ PASS（18 项 …）`；日志含 `✅ ⑨ 解释器条数相等（checks=16 fails=0）` + `✅ tb_riscv_soc：RESULT: checks=16 fails=0（scenarios=12 · spec_checks=11）` + `✅ ⑧ 四件套：manifest port_table[] == 产物端口表（逐字逐序）` + `✅ ⑧' 层次化形态成立（module 数 17 · 根 = top）` |

### AC6 —— V5：8 条 base/size 断言仍非恒真（M7）✅

| 子项 | 判定 | 工具证据 |
|---|---|---|
| 窗口值改成 ≠ 表值 ⇒ **编译必红** | ✅ | 变异 `rv32i_soc_top.h:57` 的 `riscv::kClint.base` → `riscv::kClint.base + 1` ⇒ `cmake --build build --target tb_riscv_soc` ⇒ **exit 2** ⇒ 诊断 `rv32i_soc_top.h:71:47: error: static assertion failed: 窗口 0 MUST 等于库层表 kClint` ⇒ ⇒ **连带**命中 ADR-081 的 `axi-window-single-guard` + `axi-window-overlap-guard`（`base + 1` 同时破坏 4 KiB 对齐与「两两不重叠」）|
| **不是**「换成同值字面量」 | ✅ | 变异用的是 `+ 1`（≠ 表值）⇒ ⇒ 命中的是「窗口值 ≠ 表值」这一失败模式 |
| 还原 ⇒ 复绿 | ✅ | `git checkout` ⇒ 重建 ⇒ `Built target tb_riscv_soc`；护栏复跑 ⇒ `✅ PASS` |

### AC7 —— D3 处置完成 + 零锚点变动 ✅

| 子项 | 判定 | 工具证据 |
|---|---|---|
| ① `address_decoder.h` **仍在**（未退役）| ✅ | `test -f include/cpu/riscv/address_decoder.h` ⇒ 存在；`git diff --name-only f25b622..HEAD` ⇒ **零** `include/` 改动 |
| ② 「新增公开符号」章**或**「状态标注」章存在该行 | ✅ | `.rddf/checks/public-api-surface.md:174` = `| \`riscv::AddressDecoder\` | \`include/cpu/riscv/address_decoder.h\` | **仅测试使用**（test-only）| ADR-083 **D3** … |`（**新开的「状态标注」章**）|
| ②′ **MUST NOT** 在「已移除/已改名」章 | ✅ | 该行落在 `## ⚠️ **状态标注**` 章（`public-api-surface.md:164` 起）⇒ ⇒ 不在 R5 的校验面 |
| ②″ **MUST NOT** 含三个粗体 token | ✅ | 该行**不含** `**移除**` / `**改名**` / `**物理删除**` ⇒ ⇒ **实测** R2 计数 = **34**（**未变**）⇒ ⇒ 锚点**不需要**动 |
| ③ **零锚点变动** | ✅ | `bash scripts/verify_test_counts.sh` ⇒ PASS（**不新增 ctest target** ⇒ `CTEST_TOTAL` 不变）；`git diff --name-only f25b622..HEAD` 的 15 个文件**全部**落在允许集内 ⇒ ⇒ `include/ src/ examples/ tests/` 下**零改动** |
| ④ `docs/CHANGELOG.md` **无**退役条目 | ✅ | `git diff --name-only f25b622..HEAD -- docs/CHANGELOG.md` ⇒ **0** |

### AC8 —— 护栏可达性 + 自检（V7）✅

| 子项 | 判定 | 工具证据 |
|---|---|---|
| `ci.yml` 与 `guard-reachability.md` **双向 1:1** | ✅ | `bash scripts/verify_guard_reachability.sh` ⇒ `✅ PASS（R0 fail-closed · R1 引用存在+可执行位+gate 对齐 · 登记表派生一致）`；登记表新增行 = `scripts/verify_address_map_single_truth.sh`（**由 `--render` 整表替换**，禁手改）|
| **CI 里真 executed**（skipped 不算）| ✅ | `ci.yml` 的两个 step **无 `if:` 条件**（实测 `grep -c 'if:'` = **0**）⇒ ⇒ 恒执行 |
| `--self-test` 投毒 ⇒ 转红 · 还原 ⇒ 复绿 | ✅ | `bash scripts/verify_address_map_single_truth.sh --self-test` ⇒ `✅ PASS（表 A 5 项投毒全红 + 基线/还原全绿）`：M1 未登记下游 / M3 通配 / M4 删登记项 / S1 表头缺列 / S2 literal 行第 5 列缺失 —— **逐条红**；基线与**还原后** **绿** |
| **不依赖**网络 / `HEAD~1` / verilator | ✅ | 脚本只调 `python3` + `$CXX` + `mktemp` + `cp` ⇒ ⇒ 无网络 / 无 git 历史 / 无 verilator 调用 |

### 附：ADR-083 的 V1–V10 逐条（判据来源 ④）

| V | 判定 | 承载证据 |
|---|---|---|
| **V1**（P1 + P1-b）| ✅ | AC1（P1 与 P1-b **各自独立**命中） |
| **V2**（P2′ 零假红 · M1 必红）| ✅ | AC2（M1 红 + 54 条 `size_exempt` 零假红） |
| **V3**（`.sv` 走行为判据）| ✅ | AC5（⑥ + A7/A8/A9 绿） |
| **V4**（P3 真判据）| ✅ | AC3 |
| **V5**（8 条断言非恒真）| ✅ | AC6（M7 编译必红） |
| **V6**（D3 处置）| ✅ | AC7 |
| **V7**（D5 交付义务）| ✅ | AC8 |
| **V8**（零运行期行为变化）| ✅ | §2② `ctest -LE perf` **276/276 绿** + §2① 全量构建 exit 0 + AC5 + **零产品代码 diff** |
| **V9**（顺序：ADR-081 已落地）| ✅ | `grep -c 'axi_windows_non_overlapping('` 在 4 个头各 **1** 处；`guard-reachability.md` 有 ADR-081 的护栏行；`verify_guard_reachability.sh` 绿 ⇒ ⇒ 三段可执行判据逐条成立 |
| **V10**（R-a + R-b）| ✅ | AC2（M1/M4 ⇒ R-a① · M8 ⇒ R-a② · M6 ⇒ R-b）|

---

## 2. 编译 / 测试 / 边界（`verifier` 产出契约 1–5 步）

| 步 | 结果 | 证据 |
|---|---|---|
| ① 编译 / 静态检查 | ✅ | `cmake --build build -j$(nproc)` ⇒ **exit 0**，`error:` 计数 = **0**（全量重建） |
| ② 单元测试 | ✅ | `ctest --test-dir build -LE perf --output-on-failure` ⇒ **exit 0** ⇒ `100% tests passed, 0 tests failed out of 276`（2148 s；含 `verilator_e2e = 82 tests` 全过） |
| ③ 集成 / 端到端（**真跑**）| ✅ | `bash scripts/verify_examples_rtl_sim.sh` ⇒ `PASS（18 项）`（⑥/⑨ 等式 · ⑧ 端口表逐字逐序 · ⑧' 层次化形态 · 产物 lint 与编译 · 跑通）|
| ④ 边界与错误路径 | ✅ | 编译器缺失 / 登记表缺失 / 登记表为空 / `kind` 列缺失 / 表值来源缺失 ⇒ **五条全部 fail-closed**（各见 AC4 表）；变异面 M1–M8 逐条红（§3）；`size_exempt` / `none` / `literal` / `definition` / `guard` **六个 kind 全部有实据**（195 行分布见 AC1）|
| ⑤ 遗留清扫复核 | ✅ | 本 change 范围 `grep -rnE 'TODO\|FIXME\|XXX\|HACK\|临时\|待补'` ⇒ 仅命中**散文**（「变异只在工作树上临时做」+ `mktemp` 路径）；**无** TODO / 半截实现 / 注释掉的代码 / 临时调试日志 / 被 skip 的测试 / 未替换的 mock / 临时 fallback；`git status --porcelain` ⇒ **仅列本报告自身**（除本报告外**零游离改动**）|

### 额外（护栏面，验收顺带核）

| 护栏 | 结果 |
|---|---|
| `verify_address_map_single_truth.sh` / `--self-test` | exit 0 / exit 0 |
| `verify_guard_reachability.sh`（登记表 **62** 脚本双向 1:1）| exit 0 |
| `verify_test_counts.sh`（`CTEST_TOTAL` 一致）| exit 0 |
| `verify_openspec_delta.sh`（4 条全绿）| exit 0 |
| `verify_openspec_purpose.sh`（占位符 0 ⟷ 登记一致）| exit 0 |
| `verify_improvement_status_truth.sh` / `verify_improvement_index.sh` / `verify_roadmap_fragments.sh` | exit 0 / exit 0 / exit 0 |
| `verify_hierarchical_p8.sh`（公共 API 面双向核对）| exit 0 |
| `verify_public_api_visibility.sh` | ⚠️ **R1×4 + R2 锚点 33→34 = 既有红**（**C-D1 事项**；R2 的第 34 行来自 `ba66c70`「I-L1 的 AXI4-full 化」，**非本 change**；本 change 的 `## 用户可见变更` 段齐备 ⇒ **不**在 R1 之列）|
| `verify_docs_links.sh` | ⚠️ **C3 1 处 = 既有红**（`.rddf/state/builder/rv32i-full-fetch-bus-2026-11-handoff.md` 含本机路径 ⇒ **C-D1 事项**，非本 change）|

---

## 3. 判别力自证复核（变异实测 · `design.md §4.1`）

| # | 变异 | 实测 | 判定 |
|---|---|---|---|
| M1 | 新增未登记的下游（引用 `kGpio.base`）| 红 1 项（R-a①）| ✅ 有判别力 |
| M1′ | 新增未登记的下游（裸字面量）| ⚠️ **不保证红** ⇒ **如实登记为盲区**（事实 ⑫：指令字不可分）⇒ 靠 P3 纪律兜 | ✅ 盲区已登记 |
| M2 | 某条 `derived` 行的期望值改成另一段基址 | 红 2 项（**P1 + P1-b**）| ✅ 两条检查各自承重 |
| M3 | 登记项改成通配（锚 = `*`）| 红 3 项（schema + P1 + R-a①）| ✅ |
| M4 | 删掉一条登记项 | 红 1 项（R-a①）| ✅ |
| M5 | 改库层表的 `kMmioBase` | 红 **242** 项（P1 + P1-b 批量）| ✅ 派生式站点随表变 ⇒ 期望值手写未变 ⇒ 必红 |
| M6 | 改一个字面量站点（`0x80102004u` → `0x80103004u`）| 红 4 项（P1 + P3 + R-b×2）| ✅ 字面量站点独有 |
| M7 | 窗口值改成 ≠ 表值 | **编译 exit 2** + 诊断命中「窗口 0 MUST 等于库层表 kClint」| ✅ |
| M8 | 让某条已登记的站点不再命中 | 红 1 项（R-a②）| ✅ |

⇒ 判据**非恒绿**（每条都存在「改了就会红」的证据）；**还原后复跑 = 绿**。

⚠️ **M8 改写了粒度（已在 `design.md §4.1` + `§6` 如实登记）**：在「(文件, 表达式)」粒度下
M8 **恒绿**（同文件第二处引用仍在 ⇒ 命中集不变）⇒ ⇒ 粒度 MUST 是**逐处引用**
（同 `(文件, 站点锚)` 可多行 ⇒ 与 occurrence 逐一对位）⇒ ⇒ **ADR-083 的决策面 D1–D6 一字未改**
（改的是 D1-a schema 的**实现形态**）⇒ ⇒ **不判 `proposal_drift`**。

---

## 4. 结论与路由

- **判定**：✅ **PASS** —— **AC1–AC8 全过** + **ADR-083 的 V1–V10 全过**；无失败项、
  无 `implementation_gap` / `proposal_drift`。
- **失败项路由建议**：无。
- **归档放行**：可执行 `openspec archive axi-address-map-single-truth-closure-2026-11`
  （零 delta ⇒ **主 spec `axi-interconnect-routing` 逐字不变**；归档前门 =
  `verify_openspec_delta.sh` 4 条全绿 + R1 所需的 `## 用户可见变更` 段已在位）。
- ⚠️ **归档前必须先完成的跨角色残余（T-A · owner = architect）**：
  **ADR-083 的 §6.7 收口** —— 把 §1.1 的 14 条事实表 / D1-a 的登记表 schema 表 /
  P2′ 的符号清单表 / D5 的变异表**下沉到本 change 的 `design.md`**（已在
  `design.md §2 / §1.2 / §1.3 / §4` 就位）⇒ ⇒ ADR-083 只留决策摘要 + 指针；
  并顺带订正两处**陈旧引用**（主 spec 行号 `:382-387` → `:383-388`；V6③ 的
  `CTEST_TOTAL 仍 283` → **284**）。
  ⇒ ⇒ **该任务归 architect**（已签批 ADR 的正文修订 ⇒ 走 §审查配对 的 **oracle → critic**）
  ⇒ ⇒ **builder 在归档前须停下交回 architect**（不得单方面改 ADR）。
  ⚠️ **范围提示**：只搬这四处 ⇒ ADR-083 403 → ≈375 行 ⇒ **仍 > 250** ⇒ ⇒
  「≤250 行」需**更深一刀**（把 V1–V10 的可执行命令一并下沉）⇒ ⇒ **是否追加该刀，
  请用户裁定**（本报告**不**代裁）。
- **归档后 follow-up（planner）**：路线文件 `.rddf/roadmap/soc-bus-changes-2026-11.md`
  回填 C-A2 状态 + 母 improvement `axi-address-map-single-truth-closure-2026-11`
  的状态回填（`approved` → 终态词）+ `improvement-suggestions.md` 索引同步。
- **已用轮次**：**1 / 3**。

---

*报告由 verifier 角色产出（只验不改）· 2026-11-30 · 仓内唯一载体 = `.rddf/reviews/`*
