# ADR-092 ~ ADR-102 治理后续批（2026-12-28 · `governance_tasks` 逐项执行）

- **触发**：handoff `ses_d446d1b74ffeEcr68Wxbd4tr3M` 的 4 条 `governance_tasks`（用户口径：「只按 governance_tasks 逐项执行」）
- **上承**：`.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` §7.4（P-1 / P-2）· §8.2 · §9；`.rddf/reviews/adr-092-102-acceptance-recheck-2026-12-28.md` §6.2（(b) noc TU 为临时）/ §8.2
- **性质**：本批 = 判据修订 1 处（ADR-094 V11 · R-4）+ 状态标注 2 处（ADR-100 V2 回写 · ADR-101 V9 载体）+ 长期载体 1 处（R7/R8 + fixture）
- **审稿**：oracle（arch 档 · 本批第 1 轮）= **APPROVE**；critic（arch, plan, build 档 · 本批第 1 轮）= **APPROVE**（`mergeable: yes` · `scope_exceeded: false` · 0 BLOCKER · 0 SHOULD_FIX · 1 NIT）

## 1. 逐项处置（governance_tasks 1–4）

### 1.1 安装树 TU 长期载体（ADR-100 V7 / ADR-102 V1）

- **决策**：**固化进 `tests/fixtures/` + 纳入既有护栏**（不选「只在报告补记命令」）。
- `tests/fixtures/noc_consumer/noc_consumer_tu.cpp`（新）：ADR-102 V1 的 noc 发射 TU（`toVerilogHierarchical` ⇒ `RESULT: PASS`；emit 目录按时间戳隔离）。
- `tests/fixtures/install_tree_consumer/CMakeLists.txt`（新）：单 include 根消费工程（只给 `-I<prefix>/include/cpp-hdl`；`find_package(LLVM)` 链接 `cpphdl` + `LLVM-${LLVM_VERSION_MAJOR}`）。
- `scripts/verify_downstream_consumer.sh`：新增 **R7**（`tests/fixtures/ch_stream_ports/consumer_tu.cpp` · ADR-100 V7）+ **R8**（`tests/fixtures/noc_consumer/noc_consumer_tu.cpp` · ADR-102 V1）—— 仅单一 `-I` 编译 + 链接 `libcpphdl.a` + 运行 ⇒ 断言 `RESULT: PASS`；fixture 存在性 fail-closed；`--self-test` **M3a/M3b**（删安装树副本的 `ch-stream.h` / `noc.h` ⇒ 对应 R7/R8 必红）；`LLVM_DIR` 从 build cache 读取（`sed 's/^LLVM_DIR:[^=]*=//p'`）。
- `tests/fixtures/ch_stream_ports/consumer_tu.cpp` 文件头补**确切编译+链接命令**（`-I<prefix>/include/cpp-hdl` · `-L<prefix>/lib -lcpphdl -lLLVM-<major>`）与长期载体说明。
- 复跑：`bash scripts/verify_downstream_consumer.sh` rc=0（~26s）· `--self-test` rc=0（~31s；M1/M2/M3 全红判别）· ctest `downstream_consumer` TIMEOUT 300 余量充足。

### 1.2 ADR-094 V11 判据修订 R-4（显式例外集）

- `docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md`：新增 `## dated addendum（2026-12-28 · R-4 · V11 口径修订：显式例外集 · architect）`。
  - 固定双端点 `git diff 15e39da6~1 15e39da6`（该 change 的实施提交窗口）；**显式例外集** = `{include/axi4/AGENTS.md, include/axi4/byte_lane.h}`（`byte_lane` 中立化批 · 由 ALR AC-3 / AC-4 承担）；`include/cpu` / `openspec/specs` / `tests` 各自为空。
  - 不能用 `5076d7f2..15e39da6`：该区间含同期 `stream-component-library-2026-12` 的合法改动（`openspec/specs/**` · `tests/**`）⇒ 会误算进本条。
  - V11 改勾 + AC 映射行回填（**AC-3** + AC-4 + AC-5 + AC-6）+ 护栏绿出处合并（`verify_public_api_visibility` 基线红 → 账本 §9.1 修复复跑 rc=0）。
- 实测：`git diff --name-only 15e39da6~1 15e39da6 -- include/axi4 include/cpu openspec/specs tests` = 两个例外文件；`include/cpu` / `openspec/specs` / `tests` 各 0 文件。

### 1.3 ADR-100 V2 探针结论回写

- `docs/adr/ADR-100-ch-stream-component-library.md`：新增 `## dated addendum（2026-12-28 · V2 回写 + V7 载体 · architect）`：
  - 结论：**形态 A（`__io` 内 `std::array<StreamPorts<T>, N>`）不可行 ⇒ 采用形态 B（模板特化 + 显式平铺成员）**（来源：归档 change `2026-12-26-stream-component-library-2026-12` 的 `design.md §1`）；
  - 探针源 `tests/fixtures/ch_stream_ports/ch_stream_ports_probe.h` 退役登记（一次性 task 证据；`git log --all` 无该路径记录 ⇒ 不可复现）；
  - V2 改勾；V7 行尾指针指向 `consumer_tu.cpp` + R7。

### 1.4 ADR-101 V9 顺序门控载体

- 新增 `.rddf/roadmap/objectives/objective-interconnect-sequence-gate.md`（`status: active` · `priority: P1` · `review_by: 2027-03-28`）：
  门控链（`ch-stream` → `fabric` V6 绿 → legacy 移除 change → `noc`）· 逐环状态（ch-stream / fabric / noc router 已勾；legacy 移除 change、noc 集成验收未勾）· Go/No-Go + 2026-12-26 订正映射锚定（router 单元实现仅看 ADR-102 签批；`fabric V6 绿` + `legacy 移除` 仅门控 noc 集成验收）· §10 补 fabric PacketChannel 批次回填候选。
- `.rddf/roadmap.md`：AUTO-INDEX Objectives +1 行（`rddf roadmap refresh-fragments`）。
- ADR-101 V9 改勾（判据正文的 2026-12-26 订正映射保留；判据本体零改动）。

## 2. 审稿（本批 · oracle → critic）

### 2.1 oracle（arch 档 · 本批第 1 轮）

- **判定: APPROVE**
- 要点：R-4 例外集与固定双端点成立、不破坏「§7.2 不授权头改动」；V2 回写如实（结论与 `design.md §1` 逐条一致 · 探针源 `git log --all` 无记录）；V9 objective 逐环事实核实为真；R7/R8 + M3 与 V7/V1 判据一致。
- 7 条 SHOULD_FIX/NIT 处置（同批落地）：① AC 映射补 AC-3（`include/cpu` 归属）；② 护栏绿出处合并；③ objective Go/No-Go 加订正映射锚定 + §10 补候选；④ `LLVM_DIR` sed 改 `[^=]*`；⑤ noc TU emit 目录按时间戳隔离；⑥ ADR-100 补 `[ch-stream][ports]` 标签；⑦ V11 行尾明写「原字面判据由 R-4 取代」。

### 2.2 critic（arch, plan, build 档 · 本批第 1 轮）

- **APPROVE** · `mergeable: yes` · `scope_exceeded: false` · 0 BLOCKER · 0 SHOULD_FIX · 1 NIT
- NIT（记录，不阻断）：`scripts/verify_downstream_consumer.sh:236` 的 R7/R8 失败信息「见 $r_dir/*.log」指向 `$WORK`（EXIT trap 已删）⇒ 事后不可达；stderr `tail -15` 已保留即时信息（与既有 R4/R5 文案同型）。
- **预算**：oracle 1 轮 + critic 1 轮（本批首次）· 0 BLOCKER ⇒ 不触发复审。

## 3. 回勾后终态（11 篇顶格 checkbox）

- 99 行 = 已勾 **93** / 未勾 **6**（原 90 / 9；本批改勾 3：ADR-094 V11 · ADR-100 V2 · ADR-101 V9）
- 剩余 6 条全部为**分期延后**（ADR-098 V4/V5 · ADR-099 V4/V5/V6 · G4-3；等 `ch-riscv-full-soc-2026-12` / `ch-riscv-soc-multiprotocol-2026-12` 进入 builder P0）
- **未实施 0 条**（3 条已分别以 R-4 修订 / dated 回写 / objective 载体闭合）；ADR-083 `G8-x` 4 条保持 4 勾 / 0 未勾

## 4. 本批改动清单

| 文件 | 改动 | 性质 |
|---|---|---|
| `docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md` | R-4 dated addendum + V11 `[x]` + AC 映射行/注释 | 判据修订 + 勾选 |
| `docs/adr/ADR-100-ch-stream-component-library.md` | V2 回写+V7 载体 dated addendum + V2 `[x]` + V7 行尾指针 | 状态标注 + 勾选 |
| `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md` | V9 `[x]` | 勾选 |
| `docs/adr/ADR-102-noc-routing-layer.md` | V1 行尾载体指针 | 状态标注 |
| `scripts/verify_downstream_consumer.sh` | R7/R8 + M3a/M3b + `LLVM_DIR` | 护栏扩展 |
| `tests/fixtures/ch_stream_ports/consumer_tu.cpp` | 文件头编译链接命令 | 载体说明 |
| `tests/fixtures/noc_consumer/noc_consumer_tu.cpp` | 新（ADR-102 V1 载体） | 新 fixture |
| `tests/fixtures/install_tree_consumer/CMakeLists.txt` | 新（单 `-I` 消费工程） | 新 fixture |
| `.rddf/roadmap/objectives/objective-interconnect-sequence-gate.md` | 新（V9 门控载体） | objective |
| `.rddf/roadmap.md` | AUTO-INDEX Objectives +1 行 | 派生索引 |
| 4 份 `.rddf/reviews/ADR-*.md` | 追加本批审稿结论段 | 审稿记录 |
| `.rddf/reviews/adr-092-102-governance-review-2026-12-28.md` | 追加 §10（dated） | 台账追加 |
| `.rddf/reviews/adr-092-102-acceptance-recheck-2026-12-28.md` | 追加 §10（dated） | 报告追加 |

## 5. 未覆盖面 / 残留

- oracle / critic 均**只读**未实跑护栏（实跑由主会话完成并记于上）；critic 建议归档前由 verifier 复跑一次 `bash scripts/verify_downstream_consumer.sh --self-test`。
- critic NIT 1 条（报错路径指向已删 `$WORK`）—— 记录，不阻断。
- 本批未触碰 `.rddf/reviews/ch-riscv-soc-arch-conflict-options-2026-12-23.md`（既有会话遗留未跟踪文件）与 `docs/CHANGELOG.md` / 计数锚点（`CTEST_TOTAL` 等逐字未变）。
