# hier-delivery-evidence-2026-12 Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 把 ADR-089 的交付证据义务落成可执行物：spec Requirement 已由 P0 生成；本 plan 交付 **R8′ 参数化 + 覆盖守恒 + 4 个单元的手推 tuple + 证据块载体 + 期望源订正**。

**Architecture:** 判据只在既有两支护栏里扩，不新建入口。`verify_hierarchical_rtl.sh` 的 R8′ 从「单 emitter + 单 tuple」改为「以 tsv 为单源的 (emitter, tuple) 表」，并加**双向覆盖守恒**（缺 tuple ⇒ 红，多余 ⇒ 红）与**路由自证**（每单元一条判定行）。数据（3 个新 tuple）按单元分任务，每单元自带推导指针与投毒。

**Tech Stack:** bash + python3（stdlib）+ verilator `--json-only` + 仓内提取器 `scripts/lib/hier_port_*`（既有）。

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `scripts/verify_hierarchical_rtl.sh` | R8′ 参数化 + 覆盖守恒 + 路由自证 + 单元 tuple 表 + 自检投毒 |
| `.rddf/checks/stream-soc-integration-gates.md` | 新增 `GATE: G3c` 与 `EVIDENCE:` 行（机器可读） |
| `scripts/select_integration_gates.sh` | self-test 增加一条「发射层路径 ⇒ G3b + G3c」 |
| `docs/developer_guide/patterns/HIERARCHICAL-DELIVERY-EVIDENCE.md` | 证据块人读模板（唯一一处） |
| `.rddf/checks/examples-rtl-expectations.md` | full-soc 权威列订正 + stream-mini 表口径声明 |

### Tests

| File | Responsibility |
|---|---|
| `scripts/verify_hierarchical_rtl.sh --self-test` | 覆盖守恒 / 路由 / 每单元 tuple 的判别力（既有自检扩条） |
| `openspec/changes/hier-delivery-evidence-2026-12/evidence.md` | 本 change 自我适用的证据块（7 项，含成本实测） |

---

### Task 1: 覆盖守恒 + 路由自证（机制骨架）

**Files:**
- Modify: `scripts/verify_hierarchical_rtl.sh`（`r8p_rv32i_port_set` 之后新增函数；`run_all` 的 R8′ 段改为循环）
- Test: 同文件 `--self-test`（先临时用 `--only-r8p` 调试钩子验证失败路径，最终由自检固化）

- [ ] **Step 1: 写失败的判据（先让它在当前树上红）**

在 `r8p_rv32i_port_set` 之后加：

```bash
# ── R8′ 覆盖守恒：tuple 表键集合 MUST == tsv 的 kind=hier 集合（双向）──
R8P_TARGETS_TSV="$REPO_ROOT/.rddf/checks/examples-rtl-sim-targets.tsv"
r8p_registered_targets() {   # stdout：每行一个 target（kind=hier）
    python3 - "$R8P_TARGETS_TSV" <<'PY'
import sys
cols=None
for raw in open(sys.argv[1], encoding="utf-8"):
    line=raw.rstrip("\n")
    if not line.strip(): continue
    if line.startswith("#COLUMNS:"):
        cols=[c.strip() for c in line.split(":",1)[1].split()]; continue
    if line.lstrip().startswith("#"): continue
    if cols is None: sys.exit("tsv 缺 #COLUMNS")
    f=line.split("\t")
    if len(f)!=len(cols): sys.exit(f"tsv 列数不符：{len(f)} != {len(cols)}")
    d=dict(zip(cols,f))
    if d.get("kind")=="hier": print(d["target"])
PY
}

r8p_check_coverage() {       # $@ = 已实现的 tuple 键
    local -a impl=("$@") want=() missing=() extra=()
    mapfile -t want < <(r8p_registered_targets)
    [ "${#want[@]}" -gt 0 ] || { fail "R8′ tsv 里没有 kind=hier 行（fail-closed）"; return 1; }
    local t
    for t in "${want[@]}"; do
        case " ${impl[*]} " in *" $t "*) ;; *) missing+=("$t") ;; esac
    done
    for t in "${impl[@]}"; do
        case " ${want[*]} " in *" $t "*) ;; *) extra+=("$t") ;; esac
    done
    if [ "${#missing[@]}" -gt 0 ] || [ "${#extra[@]}" -gt 0 ]; then
        fail "R8′ 覆盖不守恒：缺 tuple=[${missing[*]:-}] 多余=[${extra[*]:-}]"
        return 1
    fi
    ok "R8′ 覆盖守恒（${#want[@]} 个 kind=hier 单元，双向相等）"
}
```

- [ ] **Step 2: 跑它，确认当前必红**

Run: `bash -c 'source <(sed -n "/^r8p_registered_targets/,/^}/p;/^r8p_check_coverage/,/^}/p" scripts/verify_hierarchical_rtl.sh); R8P_TARGETS_TSV=.rddf/checks/examples-rtl-sim-targets.tsv REPO_ROOT=$PWD r8p_check_coverage riscv-mini-rv32i-soc-hier'`
Expected: `FAIL … 缺 tuple=[riscv-full-rv32i-soc-hier stream-mini-rv32i-soc-hier stream-full-rv32i-soc-hier]`

- [ ] **Step 3: 接到 `run_all`（仍未实现 3 个 tuple ⇒ 主路径红）**

```bash
r8p_units=( riscv-mini-rv32i-soc-hier )   # 暂时只有 mini（Task 2–4 逐个补）
r8p_check_coverage "${r8p_units[@]}" || return 1
for u in "${r8p_units[@]}"; do
    info "R8′[$u] 顶层端口表比对"        # 路由自证：每单元一行
    r8p_check_unit "$u" || return 1
done
```

- [ ] **Step 4: 跑主路径，确认红因恰为覆盖不守恒**

Run: `bash scripts/verify_hierarchical_rtl.sh 2>&1 | tail -5`
Expected: `❌ R8′ 覆盖不守恒：缺 tuple=[…3 个]`

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；全部变更在 archive 阶段统一提交。

---

### Task 2: `riscv-full-soc` 的手推 tuple（9 根）

**Files:**
- Modify: `scripts/verify_hierarchical_rtl.sh`（新增 `r8p_expected_riscv_full_soc`）
- Test: 本任务自带投毒（Task 5 固化）；本轮先手工验证

- [ ] **Step 1: 先写期望表（按推导源逐行列出，带指针）**

推导源 = `examples/riscv-full-soc/src/rv32i_full_soc_top.h` 的 `__io`（声明序 = 端口序），规则 `top_<成员名>`，+ 框架 2。
在脚本中写下（**手推，不从产物抄**）：

```bash
# 推导指针：examples/riscv-full-soc/src/rv32i_full_soc_top.h 的 __io 行（7 根自有）
#   ext_rst · prog_we · prog_addr · prog_data · store_count · writeback_count · line_id
r8p_expected_riscv_full_soc() {
    cat <<'EOF'
default_clock	input	1
default_reset	input	1
top_ext_rst	input	1
top_prog_we	input	1
top_prog_addr	input	32
top_prog_data	input	32
top_store_count	output	32
top_writeback_count	output	32
top_line_id	output	8
EOF
}
```

- [ ] **Step 2: 接进单元表并跑**

```bash
r8p_units+=( riscv-full-rv32i-soc-hier )
```

Run: `bash scripts/verify_hierarchical_rtl.sh 2>&1 | grep -E "R8′\[|覆盖守恒"`
Expected: `R8′[riscv-full-rv32i-soc-hier] 顶层端口表比对` 通过（其余单元仍缺 tuple ⇒ 仍红）

- [ ] **Step 3: 若宽度/方向与产物不符，只改期望表，不改产物**

Run: `diff <(…) <(…)` 由脚本 `fail` 输出直接给出差异。
Expected: 差异为空（若不为空 ⇒ 说明推导错，按头文件复核）。

- [ ] **Step 4: 复跑确认该单元绿**

Run: `bash scripts/verify_hierarchical_rtl.sh 2>&1 | tail -3`
Expected: 缺 2 个 tuple（stream 双线）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit。

---

### Task 3: `stream-full-soc` 的手推 tuple（9 根）

**Files:**
- Modify: `scripts/verify_hierarchical_rtl.sh`（`r8p_expected_stream_full_soc`）

- [ ] **Step 1: 写期望表 + 推导指针**

推导源 = `examples/stream-full-soc/src/stream_full_soc_top.h` 的 `__io`；
与 `.rddf/checks/examples-rtl-expectations.md` 的 `stream-full-rv32i-soc`「手推期望集 = 9」节对齐。

```bash
r8p_expected_stream_full_soc() {
    cat <<'EOF'
<按头文件 __io 逐行填写：name<TAB>dir<TAB>width，共 9 行>
EOF
}
```

- [ ] **Step 2: 接进单元表**

```bash
r8p_units+=( stream-full-rv32i-soc-hier )
```

- [ ] **Step 3: 跑并核对差异**

Run: `bash scripts/verify_hierarchical_rtl.sh 2>&1 | grep -A6 "R8′\[stream-full"`

- [ ] **Step 4: 复跑确认只剩 stream-mini**

Run: `bash scripts/verify_hierarchical_rtl.sh 2>&1 | tail -3`
Expected: `缺 tuple=[stream-mini-rv32i-soc-hier]`

- [ ] **Step 5: Defer commit**

---

### Task 4: `stream-mini` 的 tuple（53 根 · 与 riscv-mini 同集）

**Files:**
- Modify: `scripts/verify_hierarchical_rtl.sh`

- [ ] **Step 1: 先验证「同集」事实，再决定共享**

Run: `grep -n "逐字同集" .rddf/checks/examples-rtl-sim-targets.tsv`
Expected: 命中 `stream-mini-rv32i-soc-hier` 行（若未写 ⇒ 先在本任务补注，再按共享处理）

- [ ] **Step 2: 共享 profile（复制一份字面量，或引用同一函数）**

```bash
r8p_expected_stream_mini() { r8p_expected_riscv_mini; }   # 同集 ⇒ 复用，禁复制第二份
```

- [ ] **Step 3: 加「两侧逐字相等」判据（防共享副本漂移）**

```bash
if ! diff <(r8p_expected_riscv_mini) <(r8p_expected_stream_mini) >/dev/null; then
    fail "R8′ stream-mini 与 riscv-mini 的 tuple 不再逐字相等（共享前提破裂）"
    return 1
fi
```

- [ ] **Step 4: 跑主路径，确认全绿**

Run: `bash scripts/verify_hierarchical_rtl.sh 2>&1 | tail -3`
Expected: `✅ verify_hierarchical_rtl: PASS（R1–R8 + R8′ + R9）`

- [ ] **Step 5: Defer commit**

---

### Task 5: 自检投毒（覆盖守恒 / 路由 / 每单元）

**Files:**
- Modify: `scripts/verify_hierarchical_rtl.sh`（`self_test`）

- [ ] **Step 1: 写三条新投毒（先跑，确认当前会红在期望判据上）**

```bash
# 投毒 12：tsv 删一行 kind=hier ⇒ 覆盖守恒必红
# 投毒 13：把某单元 emitter 路径改成不存在 ⇒ 该单元 fail-closed 并**点名**
# 投毒 14：改 stream-full 一条 tuple 宽度 ⇒ 仅该单元红（路由正确性）
```

- [ ] **Step 2: 跑自检，确认三条都红**

Run: `bash scripts/verify_hierarchical_rtl.sh --self-test`
Expected: 新三行各报 `✓`（expect_red 生效），总数 11 → 14

- [ ] **Step 3: 修正投毒锚点（若产物形态变了导致锚点未命中 ⇒ 显式失败）**

- [ ] **Step 4: 复跑自检全绿**

Run: `bash scripts/verify_hierarchical_rtl.sh --self-test`
Expected: `✅ … PASS（14/14 …）`

- [ ] **Step 5: Defer commit**

---

### Task 6: 门定义 `G3c` + `EVIDENCE:` + 分类器

**Files:**
- Modify: `.rddf/checks/stream-soc-integration-gates.md`
- Modify: `scripts/select_integration_gates.sh`（self-test）

- [ ] **Step 1: 写失败的 self-test**

```bash
# 自检 ⑦：发射层路径 ⇒ 必含 G3b 与 G3c
classify $'src/hierarchy_verilog.cpp\n' ""
has_gate "$CLASS_GATES" G3b && has_gate "$CLASS_GATES" G3c || fail
```

Run: `bash scripts/select_integration_gates.sh --self-test`
Expected: `❌ 自检 ⑦`（G3c 尚未定义）

- [ ] **Step 2: 在门定义文件加两行**

```text
# GATE: G3c	bash scripts/verify_hierarchical_rtl.sh
# EVIDENCE: HEAD sha | verify_examples_rtl_sim.sh rc | verify_hierarchical_rtl.sh rc | 两形态 RESULT | 端口表判定 | ⑧′ | ⑩ | git status --porcelain 为空
```

- [ ] **Step 3: 把 G3c 加进发射层 RULE 行**

```text
# RULE: PATH	src/hierarchy_analysis.cpp	src/hierarchy_verilog.cpp	src/codegen_verilog.cpp	G3a	G3b	G3c	G4
```

- [ ] **Step 4: 复跑分类器 self-test 与实跑**

Run: `bash scripts/select_integration_gates.sh --self-test && bash scripts/select_integration_gates.sh --diff-base HEAD |
      grep -E "G3b|G3c"`
Expected: `PASS（7 项）`；实跑含 G3b 与 G3c

- [ ] **Step 5: Defer commit**

---

### Task 7: spec 内联 target 集合 == tsv 的机判（挂在 ⑪ 旁）

**Files:**
- Modify: `scripts/lib/stream_ip_inventory_check.py`（新增第 ⑤ 条判据）
- Test: 脚本内 `--self-test`（若该 lib 无自检 ⇒ 在 Task 5 的护栏自检里加一条 grep 断言）

- [ ] **Step 1: 写失败判据**

```python
# ⑤ delta 内联的 4 个 target 名 MUST == tsv 的 kind=hier 集合
delta = pathlib.Path("openspec/changes/<change>/specs/examples-rtl-sim-coverage/spec.md")
names_in_text = {t for t in hier_targets if t in delta.read_text(encoding="utf-8")}
if names_in_text != hier_targets: problems.append(...)
```

- [ ] **Step 2: 跑，确认当前通过（因为 P0 已内联 4 名）**

Run: `python3 scripts/lib/stream_ip_inventory_check.py --inventory … --expectations …`
Expected: 绿（若红 ⇒ 说明 delta 少了某个名字）

- [ ] **Step 3: 加反向自证（从 delta 删一个名字 ⇒ 必红）**

- [ ] **Step 4: 复跑正反两向**

- [ ] **Step 5: Defer commit**

---

### Task 8: 证据块（`evidence.md`）+ 成本实测

**Files:**
- Create: `openspec/changes/hier-delivery-evidence-2026-12/evidence.md`
- Create: `docs/developer_guide/patterns/HIERARCHICAL-DELIVERY-EVIDENCE.md`

- [ ] **Step 1: 先跑两支护栏并计时（改后）**

Run: `time bash scripts/verify_examples_rtl_sim.sh > /tmp/opencode/ev-sim.log 2>&1; time bash scripts/verify_hierarchical_rtl.sh > /tmp/opencode/ev-hier.log 2>&1`
Expected: 两退出码 0；记录墙钟

- [ ] **Step 2: 写 evidence.md（7 项，逐字粘判定行）**

```markdown
- HEAD: <git rev-parse HEAD>
- verify_examples_rtl_sim.sh: rc=0
- verify_hierarchical_rtl.sh: rc=0
- RESULT（扁平/层次化）: <原文两行>
- 端口表判定: <R8′[unit] 行 × 4>
- ⑧′: <判定行>
- ⑩: <判定行>
- 工作树干净: git status --porcelain 为空
- 成本：hier guard 改前 <T>s → 改后 <T>s
```

- [ ] **Step 3: 写人读模板（唯一一处），并让 evidence.md 指回它**

- [ ] **Step 4: 复核「块边界」可从 `info <target>` 行切出**

Run: `grep -n "info .*R8′\[" scripts/verify_hierarchical_rtl.sh`
Expected: 每单元一行可与判定行配对

- [ ] **Step 5: Defer commit**

---

### Task 9: 期望源订正

**Files:**
- Modify: `.rddf/checks/examples-rtl-expectations.md`

- [ ] **Step 1: 定位两处**

Run: `grep -n "kFullSocTopPorts\|手推期望集 = 53" .rddf/checks/examples-rtl-expectations.md`
Expected: `:1824`（full-soc 权威）与 `:2042`（stream-mini 折叠表）

- [ ] **Step 2: 订正 full-soc 权威列（删除 manifest）**

```markdown
| 顶层端口 | **9** = 框架 2 + 根自有 **7** | 手推表（本文件 `## 顶层端口表`）+ tuple（`verify_hierarchical_rtl.sh::r8p_expected_riscv_full_soc`） |
```

- [ ] **Step 3: stream-mini 表加口径声明**

```markdown
> ⚠️ 本表为**组视图**；机判权威 = `verify_hierarchical_rtl.sh` 的 tuple（与 riscv-mini 逐字同集）。
```

- [ ] **Step 4: 复核 grep 两处都命中**

Run: `grep -n "tuple（`verify_hierarchical_rtl" .rddf/checks/examples-rtl-expectations.md`
Expected: 两处

- [ ] **Step 5: Defer commit**

---

### Task 10: 上游回填 + 全量收口

**Files:**
- Modify: `.rddf/improvements/stream-soc-integration-gate-2026-12.md`（`残余`）
- Modify: `.rddf/improvements/hier-delivery-evidence-2026-12.md`（状态 → 已交付；残余写明 later）

- [ ] **Step 1: 回填上游 `残余`（P2 → 已收口 + change 名）**

- [ ] **Step 2: 跑收口门**

Run: `bash scripts/verify_hierarchical_rtl.sh && bash scripts/verify_examples_rtl_sim.sh && bash scripts/verify_openspec_delta.sh && bash scripts/verify_docs_links.sh`
Expected: 全 PASS

- [ ] **Step 3: 跑 ctest 增量**

Run: `ctest --test-dir build -R 'test_hierarchy_(verilog|equivalence)' --output-on-failure`
Expected: 全绿

- [ ] **Step 4: 更新 tasks.md 全部勾选 + 交 verifier**

- [ ] **Step 5: Defer commit（archive 阶段统一提交）**
