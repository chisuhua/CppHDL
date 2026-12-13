# ADR-089 审稿报告 —— 层次化形态的交付证据义务

- **对象**: `docs/adr/ADR-089-hierarchical-two-form-delivery-gate.md`
- **审稿链（architect 行）**: oracle → critic；oracle BLOCKER ⇒ 1 次复审（只验闭合）⇒ critic
- **本文件由 architect 誊写**；审查者只读。

---

## 0. 起草时的意图陈述（供审查者复核）

要解决的问题：A1 缺陷只在层次化产物暴露（扁平 8/0 · 层次化 4/8），却**以 A1 形态被归档**——
归档门 `archive_gate_check` 只读 verifier 的 verdict cache，不跑产物面护栏；capability 也没有「交付 MUST 交两形态证据」的义务。

范围边界（用户已钉死，不再论证）：
1. 作用域 = 产品线交付单元（**不**含测试 DUT 语料）；
2. 载体 = capability Requirement + verifier AC 判据，**不改**归档门机制（跨仓）；
3. 判据集 = G3a 全套（两形态 TB `checks=N fails=0` + 端口表 + 形态非退化 + 零驱动门）。

## 1. oracle 第 1 轮（2026-12-13）

**治理面判定**: 非治理面（`审查域: 其他审查`）
**判定**: **REJECT**（6 项 BLOCKER + V 段 4 条不合格）

### 1.1 finding 与处置

| # | finding（摘要） | 处置 | 落点 |
|---|---|---|---|
| F1 | D1 #2 把 ⑧（manifest vs 产物，**同源**）标成「手推期望」⇒ 事实错误；3 个单元无手推端口表 | ✅ **修**：⑧ 如实降级为「同源一致性检查」；#2 改为真正手推（R8/R8′ 机制 + 扩语料），并把 3 个单元的**欠账显式登记** | §2.1 判据 2 与表格 · §4 负面 · V2 |
| F2 | D3「不判行为」与 D1 #1（`fails=0` 是行为）自相矛盾 ⇒ 字面执行会删掉 A1 证据 | ✅ **修**：边界改成按**期望源**切 —— 本门保 `fails=0` + 产物面；**数值**期望的手推义务归各线期望源 | §2.3 第 1–2 条 |
| F3 | 作用域名「四条产品线」与仓内术语冲突；漏掉 `tb_riscv_soc`（`--emit-rtl --hierarchical`，`kind=soc`） | ✅ **修**：作用域改为机械定义（有独立 `kind=hier` 行）；`riscv-soc` 的**排除条件可判定**（取得独立 hier 行即自动纳入） | §2.1 表 + 紧接的 ⚠️ 条 |
| F4 | 「硬门」无绑定面；只改发射层的 change 恰好绕过 | ✅ **修**：改名「交付**证据**义务（评审门，无机器阻断）」；**D4 补触发面**（触及 `src/hierarchy_*.cpp` / `include/hierarchy_*.h` ⇒ 至少一个单元的两形态证据）；并在 §3-C 如实写明 B 结构上无法阻止「AC 不写」 | 标题 · §2.4 · §3-C · §4 负面 |
| F5 | 「引原文」可复制（无 HEAD 绑定）⇒ V5 不可判定；且与「不新建入口」看似互斥 | ✅ **修**：证据三条绑定（HEAD sha + 退出码 + 日志路径/原文）；审计靠**日志落盘**，不靠新判据 ⇒ 与「不新建入口」不互斥 | §2.2 证据形态 · V3 |
| F6 | ⑩ 用 `-Wno-fatal` 与既有 lint 条款（禁任何 `-Wno-` 规避）字面冲突 | ✅ **修**：Requirement 正文 MUST 写明「⑩ 是独立采集调用，不构成规避」 | §2.5 第 1 条 · V1 |

### 1.2 边界与 V 段（oracle 的判定 → 处置）

| 议题 | oracle | 处置 |
|---|---|---|
| 「存量不追溯」缺载体 | spec 无时间语义 | ✅ 生效日期**写进 Requirement 正文**（§2.2） |
| 「四单元已全绿 ⇒ 无欠账」**不承重** | 用现行判据集 | ✅ 改为**显式欠账**（§2.1 表格 + V2 条目化） |
| 测试语料定义不稳定 | 三套定义并存 | ✅ 统一为**登记桶**（`kind=hier`），不再用目录名（§2.3） |
| V1 口径不严 / `validate --strict` 不是门 | — | ✅ V1 改为可 grep 的 4 名 + 4 数 + 日期；门换 `verify_openspec_delta.sh` |
| V2 是现状快照 | 两边同源 | ✅ **删除原 V2**，改为「3 个欠账闭合」 |
| V3 是已绿实测 + ⑩ 覆盖与服务面不符 | `kind=target` 不跑 ⑩ | ✅ V3 改为逐行标注（N/A 显式） |
| V4 与本决策无关 | 护栏自证 | ✅ 降为「保持」类判据（V5），不与决策绑定 |
| V5 不可判定（抽样） | — | ✅ 改为「证据块含 HEAD」的可判定形态 |

### 1.3 事实核实（oracle 要求，architect 已独立核对）

| 前提 | 核实方式 | 结果 |
|---|---|---|
| ⑧ 的两边同源 | `scripts/verify_examples_rtl_sim.sh` 中 `manifest.json` 由同一次 `--out` 产生（`:476` / `:556` / `:611`） | ✅ 同源（oracle F1 成立） |
| R8′ 只覆盖 riscv-mini（53 根） | `scripts/verify_hierarchical_rtl.sh` 头注释 + `RV32I_HIER_EMITTER` + 输出行 | ✅ 成立 |
| 归档门只读 verdict cache | `~/.agents/skills/rdd-workflow/skills/rdd-builder/scripts/phase3_archive.sh` 的 `archive_gate_check` + 头注释 ADR-0035 | ✅ 成立（ADR 正文已注明「已核对实现」） |
| `tb_riscv_soc` 是两形态发射但无 hier 行 | `.rddf/checks/examples-rtl-sim-targets.tsv` 该行 `kind=soc` · `emitter_args=--emit-rtl --hierarchical` | ✅ 成立 |

### 1.4 oracle 的替代方案复核（是否采纳）

| 选项 | oracle 意见 | 处置 |
|---|---|---|
| C（改归档门） | 「工具链漂移」理由对 B 同样成立；真正成立的只有**范围约束** | ✅ 已改写 §3-C：明说范围约束 + 保留「诉求升级为不可绕过」的重开条件 |
| D（只钉 stream） | 论据与结论不一致 | ✅ 以 **D4 触发面** 消解（不缩作用域） |
| E（含测试语料） | 拒绝理由成立但要登记代价 | ✅ §3-E 已登记代价（复用机制不复用语料） |
| F（逐拍等价） | 拒绝成立但被不一致使用 | ✅ §3-G 新增「把 ⑧ 当手推」的反例，与 F 同型处理 |

---

## 2. oracle 第 2 轮（2026-12-13 · **只验闭合**）

**判定**: **APPROVE**（`审查域=其他审查`）—— F1–F6 逐条闭合，依据为仓内文件核实（非措辞自证）。

| 项 | 结论 | 依据（oracle 引用） |
|---|---|---|
| F1 | 闭合 | ADR §2.1 判据 2 降级 ⑧；表格 3 个单元标欠账；R8′ 覆盖面与 tsv 四行 `min_checks` 逐个相符 |
| F2 | 闭合 | §2.3 按期望源切分 |
| F3 | 闭合 | 机械定义 + `tb_riscv_soc` 排除条件可判定（tsv `:78` 核实） |
| F4 | 闭合（枚举精度补丁） | 标题/§3-C/D4/V4 齐；**已按建议改 glob**（见下） |
| F5 | 闭合 | §2.2 三条件 + V3 |
| F6 | 闭合 | §2.5-1 + V1；`rtl-hierarchical-output/spec.md:757` 与 `:739/:712` 核实冲突真实 |
| 存量豁免载体 | 消解 | §2.2 生效日期写进 Requirement 正文 |
| V 段快照化 | 消解 | 原 V2 删除；V3 按行类型；V5 降为保持类 |

**oracle 留下的未覆盖证据（本轮已由 architect 闭合）**：

```text
$ git --no-pager show --stat --oneline 82fc96d4
  src/hierarchy_verilog.cpp | 42 ++
  tests/test_hierarchy_equivalence.cpp | 107 ++
  tests/test_hierarchy_verilog.cpp | 167 ++
⇒ A1 的修复落点 = src/hierarchy_verilog.cpp（在 D4 枚举内）
$ ls src/hierarchy_*.h
  src/hierarchy_chain.h · hierarchy_port_check.h · hierarchy_port_set_check.h
  · hierarchy_signal_map_check.h · hierarchy_synth_count.h
⇒ 「只改发射层内部头」的窄口真实存在 ⇒ D4 已改为 glob（src/hierarchy_* / src/codegen_verilog.cpp / include/hierarchy_*.h）
```

**oracle 建议的两处措辞补丁**：① D4 枚举改 glob（已改）；② V3 主语改为「4 个在册 `kind=hier` 单元」（已改）。

## 3. 复核命令（给下一审）

```bash
git --no-pager diff --stat HEAD -- docs/adr/ADR-089-hierarchical-two-form-delivery-gate.md
grep -n "同源\|手推\|欠账\|HEAD\|独立采集\|生效日期" docs/adr/ADR-089-hierarchical-two-form-delivery-gate.md
bash scripts/verify_examples_rtl_sim.sh          # 四行 hier + 对应平级行全绿（成本 ~5.5 min）
bash scripts/verify_hierarchical_rtl.sh          # R1–R9（R8′ 仅 riscv-mini）
```

## 3. 待办

- [x] oracle 第 1 轮处置
- [x] oracle 第 2 轮复核（APPROVE）
- [ ] critic（arch 档 · 7 字段）
- [ ] Status 转 `Proposed`（BLOCKER 全闭后）
- [ ] 关联 change 立项后回填 AC 映射

## 4. 复核命令（给下一审）

```bash
grep -n "同源\|手推\|欠账\|HEAD\|独立采集\|生效日期\|hierarchy_\*" docs/adr/ADR-089-hierarchical-two-form-delivery-gate.md
git --no-pager show --stat 82fc96d4
bash scripts/verify_examples_rtl_sim.sh     # 4 行 hier + 平级行全绿（~5.5 min）
bash scripts/verify_hierarchical_rtl.sh     # R1–R9（R8′ 仅 riscv-mini）
```

## 5. critic（2026-12-13 · arch 档）

**判定**: **APPROVE_WITH_CONDITIONS** · `mergeable: yes` · `scope_exceeded: false` · **0 BLOCKER**
（另 7 SHOULD_FIX + 2 NIT；按预算规则不返工重审，逐条吸收）

| # | finding | 处置 |
|---|---|---|
| F1 [SF·高] | 判据 2 的取证位缺失：证据块只有「护栏退出码（单数）+ RESULT + ⑧′ + ⑩」，没有端口表判定行；CI 里是**两个** step | ✅ 证据形态扩为**四条**：+ 端口表手推判定行原文 + 该脚本退出码；「护栏的退出码」→「两支护栏各自的退出码」；§2.5-2「同一份脚本」→「既有两支，不新建第三支」 |
| F2 [SF] | V2 的「扩期望语料」低估代价：R8′ 是单 emitter 硬编码块 | ✅ §2.1 载体纪律写明「把单 emitter 块**参数化成 (emitter, tuple) 表**」（参数化 ≠ 第二套实现） |
| F3 [SF] | 内联 `min_checks` 数值 = 第二份可变副本 | ✅ 正文只内联 4 个 target 名；数值以 tsv 为唯一真相；V1 同步去掉「4 个 min_checks」 |
| F4 [SF] | 载体 capability 的 Purpose 不含「交付过程/审计」；delta 改不了 Purpose | ✅ 载体改到 **`examples-rtl-sim-coverage`**（Purpose 已含「登记与自证契约」）；`rtl-hierarchical-output` 只保留被判定性质 |
| F5 [SF] | 排除 `tb_riscv_soc` 的理由引错条款（V5 的 34 口是**子 module**，顶层 10 根且同源） | ✅ 主因改为「无扁平对照行 ⇒ 非两形态交付单元」；并写明 V5 不覆盖顶层 |
| F6 [SF] | 共享实现（`include/chlib/**` 等）在 D4 之外，无触发 | ✅ **不改 D4**（会变成「几乎所有 change」）；在 §4 负面登记为已知残留 + 说明由 CI step 承担 |
| F7 [NIT] | 缺废止/收窄路径 | ✅ §4 增一条：走 ADR 修订 + spec 同步 |
| F8 [NIT] | 「门」措辞与「评审门」并存 | ✅ 统一为「证据义务 / 评审门」 |
| F9 [NIT] | §1 把「断言等式」记在 ⑨ | ✅ 改为「⑥ 断言等式 · ⑨ C++ 侧 `interp_checks`」 |

**critic 的 focus 结论（采信并留档）**：
- focus 1：交付形态与意图**匹配**（绕过路径已被明文写下，不是隐瞒）；
- focus 2：欠账不使门名存实亡，但**建议改为条件义务**（已采纳，见 F2 处置）；
- focus 3：未发现第二套判定标准、未发现与已签批 ADR 冲突（lint 消解成立，依据 ADR-060 §2.5 的禁令挂在「验收调用」上）。

**critic 建议但本轮不采纳**：
- 把 D4 扩到全部共享实现 ⇒ ❌ 等于「几乎所有 change 都要交两形态证据」，成本不成比例（已登记为残留）。
- 把载体改为 `examples-rtl-sim-coverage` 之外再保留 `rtl-hierarchical-output` ⇒ 已采纳载体迁移（F4）。

**结论**：0 BLOCKER + SHOULD_FIX 全部吸收 ⇒ Status 由 Draft 转 **Proposed**。

## 6. 签批（2026-12-13）

- **用户签批**：Status `Proposed` → **`Accepted`**（2026-12-13 · 用户明示）。
- ADR 完成标志 5 条：四要素齐 ✅ · oracle+critic 双审完成且 0 BLOCKER ✅ · Status 已决 ✅ ·
  关联 change = `backlog: stream-soc-integration-gate-2026-12` ✅ · 审稿报告本文件 ✅（AC 映射待立项回填）。
- **生效前提**：本 ADR 是**口径**；capability Requirement 的落地属 openspec change（planner 立项 → builder 交付）。
  在 Requirement 落盘前，本 ADR 不产生任何判据行为。

