# 交接：stream-soc 集成门轨道 —— 续作（2026-12-14 起草）

> **本文件 = 上下文压缩产物** ⇒ ⇒ 下一轮**先读完本文件**，再按 §3 动手。
> **角色**：起草时 = build agent（builder）。多数任务属 builder / planner 混合，按 §3 每项标注切角色。
> **工作树**：干净 · **HEAD = 远端 main = `cae5a339`**（已 push，无本地未推 commit）。

## 0. 一页速览（2026-12-13 → 12-14 已收口）

| 批 | commit | 内容 |
|---|---|---|
| ADR-089 落地 | `78c905d4` … `12da87ad` `f5a947b4` `ff25e25e` `b8c6f33d` | change `hier-delivery-evidence-2026-12` 立项 → P2（R8′ 参数化 4 单元 + 覆盖守恒 + 路由自证）→ 归档（spec Requirement 已并入主 spec · 生效 2026-12-13） |
| 收尾 | `0ac7af1c` `ad65133e` `30b87be4` | tasks sidecar · improvement 终态标记 · **ADR-089 元数据回填**（关联 change + AC 映射 V1–V5 ↔ change V1/V4/V6/V7/V3） |
| 状态面债务 | `41a2c03c` `855eb7e0` | 被 ADR-088 取代的 change 按 superseded 归档（active 1 → 0）· **`.rddf/commit-gate.json` 首次声明** + 三处登记表漂移 |
| 判据常驻化 | `ac6469cb` | **⑪⑤ 端口面核对**（方向/位宽/未接线输入/覆盖守恒/行映射 · 6 投毒）+ **6 行 `verified=todo` 核销** + **补登漏登记 `dtcm_slave`（腿 s1）** |
| 判据常驻化 | `ae61fad8` | **⑪⑥ 主 spec 内联 hier 集合 == tsv `kind=hier` 集合（双向）** · 4 投毒 ⇒ ADR-089 载体从「一次性机判」升级为常驻判据 |
| 判别力缺口 | `cae5a339` | **A1 fixture 第二个根输出**（P3-①）：`dout2 = din - din2`（非交换）⇒ 补上「两条连接**互换**在值上不可判别」的结构性失明 |

## 1. 已验证事实（**不要再论证 / 不要重复做**）

1. **`ctest -L base` 270/270 通过**，耗时 **3980 s（66 min，Unix Makefiles + 4 核）** ⇒ ⇒ 这就是 commit-gate **不**含 C++ 套件的原因（每 commit 跑一次不可行）。
2. **commit-gate 已生效且经过证伪**：故意在 L1 文档里插死链 ⇒ 提交被拒并点名失败命令 + 输出尾部。声明 = `.rddf/commit-gate.json`（10 条纯文本级护栏 · ~35 s · 全为 multi-element argv ⇒ doctor 的「裸入口」面不触发）。
3. **⑪ 现覆盖 ⑥ 条规则**（`stream_ip_inventory_check.py`）：①列守恒 ②n/a 带 reason/return_condition ③todo 带 return_condition ④a1_exposure=yes 的 unit 已登记 **⑤端口面核对** **⑥spec 集合双向**。
   - ⑤ 载体 = `scripts/lib/stream_ip_portface_check.py`（`--self-test` 6 投毒）
   - ⑥ 4 投毒（spec 多一个名 / 少一个名 / tsv 多一行 / Requirement 被删）
   - 两者都经 `stream_ip_inventory_check.py --self-test` 单点调度；`verify_examples_rtl_sim.sh --self-test` 已接线（158 s）
4. **R8′ 覆盖 4 个 `kind=hier` 单元**（`registry` 锚点 `REGISTERED_HIER: 4`），`verify_hierarchical_rtl.sh` 25 s、`--self-test` 16 投毒。
5. **stream 挂载点清单**（`.rddf/checks/stream-ip-inventory.tsv`）：10 行、全部 `verified=prod`；`leg` 列口径已订正（依附的引擎腿/端口面族，或不经腿时的实例名；实例名在 `reason`）。
6. **A1 逐拍 fixture 的判别力已实证**：互换两条连接 ⇒ 旧 DUT **恒绿**（15 断言）、新 DUT **红**；拆驱动 ⇒ 发射侧红；「根 `dout2` 未驱动」⇒ 红（只判「有 assign」不够：发射器会发 RHS 指向根占位网的 assign）。
7. **`openspec` 1.14.3 无 abandon/supersede 子命令**；仓内先例 = 未落地的 change 也进 `archive/` + proposal 头写原因；`archive --skip-specs` 会**丢弃 `.openspec.yaml`** ⇒ 需手工补回。
8. **`rddf status` 现在可信**：`Active changes: 0`；`iteration.json` 的 `stream-interface-hw-and-soc-2026-12` 已由产品 API 修为 `archived 6/6`。

## 2. 剩余任务（按能否机械收口排序）

### T1 · P3-③ 四门**责任矩阵**（上游提案最后一项）

- **内容**：G1 / G2 / G3a+G3b / **G3c** / G4 各自的「谁跑 · 什么时机跑 · 谁签字验收」。
- **所需信息（缺一不可）**：
  1. 门定义与命令 = `.rddf/checks/stream-soc-integration-gates.md`（`# GATE:` / `# RULE:` 行，`select_integration_gates.sh` 直接读）。
  2. 分类器当前规则（哪些改动面命中哪些门）⇒ `bash scripts/select_integration_gates.sh --diff-base <ref>`。
  3. **需要你拍板的三件事**：① 各门的**触发时机**（每 PR / 每 change 归档前 / 每周）② **跑的人**（作者 / verifier / CI）③ 缺证据时**拒收口径**（评审门 vs 机器门）。
- **载体建议**：`stream-soc-integration-gates.md` 加一节人读矩阵（机器可读段不动）⇒ 若要做成机判，给 `select_integration_gates.sh` 加 `--self-test` 断言（成本小）。
- **角色**：planner 起草 + 用户拍板；写入 `.rddf/checks/**` 属 builder 写集。

### T2 · doctor 的 **15 条 `objective-structure`**（CRITICAL）

- **现状**：3 个 objectives 文件的台账表用了非法 `kind`（合法枚举 = `adr-amendment` / `deferral-rationale` / `go-decision` / `scope-change` / `sprint-review`）：
  - `objective-rv32i-e2e.md` —— `revise` × 6（其中 1 条是「SoC 端口契约 15 → 32（ADR-046 D10-rev）」⇒ 更像 `adr-amendment`，其余多为 `scope-change`）
  - `objective-test-coverage-100pct.md` —— `revise` × 4 + `defect-fix` × 3 + `coverage` × 1
  - `objective-cache-stub-retired.md` —— `completion` × 1
- **所需信息**：逐行**语义判定**（改的是范围 / 决策 / 台账复查）⇒ 属 planner 判断；台账 append-only ⇒ **只改 `kind` 字段，不改内容**。
- **判据**：`rddf doctor --category objective-structure` ⇒ 0 findings；`verify_arch_ledger_residuals.sh` 仍绿。
- **风险**：误把「go-decision」写成「scope-change」会让 objective 的 Go 判据语义走样 ⇒ 建议逐文件、逐行过一遍再改。

### T3 · doctor 的 **2 条 `roadmap-feature.iteration-drift`**（CRITICAL）

- **现状**：`iteration.json` 的 `feature_view.features` **只有 `__ungrouped__`**，而 2 个 active feature 片段（`feat-hdl-logical-deprecation`、`feat-hierarchical-rtl-output`）未被覆盖。
- **根因**：`feature_view` 的键由 `derive_feature_name` 派生（① change 条目的 `parent_feature` ② 名字前缀 `feature-<name>-<sub>` ③ 回落到 change 名）；本仓 change 名与片段 id（`feat-*`）**不同源** ⇒ 全部落进 `__ungrouped__`。
- **修法（需先确认口径）**：给相关 change 条目补 `parent_feature: feat-<name>`（写入口 = 产品 API `iteration` store，**不要手改 JSON**）⇒ 再 `rddf feature` 刷新视图。
  - ⚠️ 需先决定**哪些 change 归属哪个 feature**（片段里只有 `phase_refs` / `theme`，没有 change 清单）⇒ planner 判断。
  - ⚠️ 若产品侧认为「片段 id 与派生前缀不同源」本身是缺陷，则该修在 rdd-workflow（跨仓），不在本仓。

### T4 · `.rddf/project.yaml` 缺失（`layout.missing-required` · WARNING）

- **现状**：文件不存在 ⇒ `archive.sh` 走默认 `openspec_tracked=true`（与本仓实际一致：`openspec/` 整树入库）。
- **已知可用键**（来自产品文档）：`openspec_tracked`（bool）· `openspec.proposed_limit`（int，0=不限）· `doctor.v4_residue.scan_specs`（bool，默认 false）· `git.openspec_tracked`。
- **所需信息**：你要不要开 `openspec.proposed_limit`（当前 0 个 active change）与 v4 残留扫描；不写该键 = 保持现状。
- **判据**：`rddf doctor --category layout` ⇒ 该 finding 消失；`gitignore` 类检查仍绿。

### T5 · 历史 WARNING 批（建议**只登记不修**，除非你要求）

| 类别 | 条数 | 结论建议 |
|---|---|---|
| `deferral-registration` | 57 | 历史提案里「另立」无目标 ⇒ 一次性补目标成本高、易造假 ⇒ 建议**批量标注为历史豁免**或随触碰顺手补 |
| `review-debt.unticketed-marker` | 20 | 全在 `third_party/verilator/`（vendor）⇒ 建议**排除扫描**，不改 vendor |
| `layout.class-mismatch` | 3 | `.gitignore` 缺 `detectors` / `actions` / `issues`（ADR-0026 runtime-only 类）⇒ 需先确认这三个目录在本仓是否存在 |
| `layout.unregistered` | 2 | `.rddf/checks` / `.rddf/handoffs` 不在产品 layout ⇒ **advisory**（用户自有目录） |
| `baseline-freshness` | 1 | `tests/KNOWN_FAILURES.txt` 不存在 ⇒ 需 `bash tests/scripts/refresh_known_failures.sh` 或明确「不启用该基线」 |
| `state` | 2 | sessions/iteration schema 文件在产品侧找不到 ⇒ 产品侧问题，只记录 |
| `ai-context-bootstrap` | 1 | AGENTS.md 无 Layer 0 块 ⇒ 需 `rddf setup ai-context`（会改 AGENTS.md，需用户同意） |

### T6 · 历史小债（代码）

- `tests/test_hierarchy_verilog.cpp:2688` 仍有一个 U+FFFD（`⧫` 变乱码，`① ⚭�`）⇒ 纯注释字符，改一个字即可（**属本仓源码，builder 可做**，注意别改动行号语义）。
- `scripts/verify_examples_rtl_sim.sh` 的自检计数注释已同步为 24 + ⑪ 子套件（已完成）。

### T7 · 跨仓 backlog（**不在本仓做**）

- **ADR-089 §3-C**：让**归档门**读取「交付证据义务」⇒ 改 `~/.agents/skills/rdd-workflow/_lib/verifier/archive_gate.py` ⇒ 属 rdd-workflow 产品侧改进。
- 已在 improvement 里登记为 `另案（backlog：归档门读取交付证据义务）`。

### T8 · P3-② 的**未来义务**（不可提前做）

- 「首次真实 stream 化 IP 接入时」判定四门判据逐条可查 ⇒ 现在**没有**待办；接入时按 `.rddf/checks/stream-ip-inventory.tsv` 加行（新 IP 需补 `TYPE_HEADER` 表项，否则 ⑪⑤ fail-closed）。

## 3. 禁区（已试过或已定性，别重走）

1. **不要把 `ctest -L base` 塞进 commit-gate**（66 min/commit）。产物级护栏同理（无 `build/` 的新检出会红 ⇒ 误挡他人）。
2. **不要手改** `.rddf/state/iteration.json` / `role-claims.json` / `.rddf/improvements/*.md` 的反馈段：各有人单写入口（产品 API / `rddf feedback add`）。
3. **不要指望「两后端一致」当正确性证据**：`cae5a339` 的缺口正是「两侧一致地错」（同源 ⇒ parity 结构性失明）⇒ 期望值必须**手推**。
4. **不要用 `-Werror-UNDRIVEN`**（实测会**抑制** warning ⇒ 门恒绿）；正确形态 `-Wno-fatal -Wwarn-UNDRIVEN` + 扫日志。
5. **`find` 不跟随符号链接**：worktree 里若用 `build` 软链指向主仓，`BUILD_DIR` 必须给**绝对路径**（否则 `verify_examples_rtl_sim.sh` 报「发射器缺失」）。
6. **`archive_change` 要求分支相对 main 有新提交**；若先手工 merge 再归档 ⇒ 报「worktree 分支无新提交」⇒ 正确顺序是让归档流程自己 merge。
7. **verdict cache 的 `codebase_commit` 必须等于分支 tip**：分支再前进（哪怕 docs-only）⇒ 归档门报 `verdict_sha stale` ⇒ 需重跑 `rddf rdd-verify` 或按 docs-only 重锚并写 `re_stamp_note`。

## 4. 命令与成本

```bash
# 提交门（自动，~35 s）：.rddf/commit-gate.json 的 10 条护栏
git commit -F <msg-file>          # ⚠️ 一次 shell 调用只放一条命令；消息含 $( )/反引号 ⇒ 门会拒 ⇒ 用 -F

# 相关护栏
bash scripts/verify_hierarchical_rtl.sh              # 25 s（R1–R9 + R8′ 4 单元）
bash scripts/verify_hierarchical_rtl.sh --self-test  # 10 s（16 投毒）
python3 scripts/lib/stream_ip_inventory_check.py --inventory .rddf/checks/stream-ip-inventory.tsv \
    --expectations .rddf/checks/examples-rtl-sim-targets.tsv          # ⑪ 全 6 条（秒级）
python3 scripts/lib/stream_ip_inventory_check.py --self-test          # ⑤6 + ⑥4 投毒
BUILD_DIR=<repo>/build bash scripts/verify_examples_rtl_sim.sh            # ~290–450 s
BUILD_DIR=<repo>/build bash scripts/verify_examples_rtl_sim.sh --self-test # ~160 s

# C++（改 src/ include/ 后 MUST 全量重建再跑）
cmake --build build -j$(nproc)
ctest --test-dir build -R 'test_hierarchy_(verilog|equivalence)'      # 14 s
ctest --test-dir build -L base                                        # 66 min（仅里程碑跑）

# doctor 分类排查
rddf doctor --category objective-structure
rddf doctor --category roadmap-feature
rddf doctor --category layout
```

## 5. 参考文件

| 用途 | 路径 |
|---|---|
| 门定义（机器可读单一真相） | `.rddf/checks/stream-soc-integration-gates.md` |
| 门分类器 | `scripts/select_integration_gates.sh`（`--self-test` 7 项 · `--diff-base <ref>`） |
| 挂载点清单 | `.rddf/checks/stream-ip-inventory.tsv`（10 列 · 10 行 · 全 prod） |
| 期望源清单 | `.rddf/checks/examples-rtl-sim-targets.tsv`（`REGISTERED_HIER: 4`） |
| 期望源说明 | `.rddf/checks/examples-rtl-expectations.md`（full-soc 权威列 / stream-mini 组视图） |
| R8′ 手推 tuple | `scripts/lib/hier_r8p_expectations.py` + `hier_r8p_compare.py` |
| 端口面核对器 | `scripts/lib/stream_ip_portface_check.py`（`TYPE_HEADER` 表 · `--self-test`） |
| ⑪ 规则本体 | `scripts/lib/stream_ip_inventory_check.py`（⑥ 条规则 + `--self-test`） |
| ADR（决策源） | `docs/adr/ADR-089-hierarchical-two-form-delivery-gate.md`（Accepted · 元数据已回填） |
| 审稿记录 | `.rddf/reviews/ADR-089-hierarchical-two-form-delivery-gate.md` |
| 已归档 change | `openspec/changes/archive/2026-12-13-hier-delivery-evidence-2026-12/`（含 `evidence.md`） |
| 上游提案（残余） | `.rddf/improvements/stream-soc-integration-gate-2026-12.md`（P3-① 已收口；剩 P3-②、P3-③） |
| 证据块模板 | `docs/developer_guide/patterns/HIERARCHICAL-DELIVERY-EVIDENCE.md` |
| 本轮验收报告 | `.rddf/reviews/hier-delivery-evidence-2026-12-verify.md` |

## 6. 建议开工顺序

1. **T3**（feature_view 2 条 CRITICAL）——最机械，但要先做归属判断（planner 30 min）。
2. **T2**（15 条 objective ledger kind）——逐行语义判定，一次改完可消掉 15/17 条 CRITICAL。
3. **T1**（P3-③ 责任矩阵）——需你拍板，拍完 1 小时内可交付。
4. **T4 / T5 / T6**——按需，可与其他任务并批。
5. **T7** 不开（跨仓）。
