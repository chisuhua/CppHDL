---
id: decision-request-axilite-matrix-removal-2026-12
日期: 2026-12-29
提出者: builder（build 会话 · 物理移除前置）
状态: **待裁决**（architect / 用户）
关联:
  - docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md（§7.1 G5-D1 原子退役单元 · §7.3 V8–V11）
  - docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md（D4 继任者 · V6 等价判据）
  - include/axi4/axi4_lite_matrix.h（拟移除的头）
  - tests/test_interconnect_fabric.cpp（V6 legacy golden 载体）
  - tests/test_axi_lite_matrix_2x2.cpp（专门单测 · 17 个 DUAL_BACKEND_TEST_PAIR）
  - openspec/specs/axi-interconnect-routing/spec.md（matrix 相关条款）
  - .rddf/checks/public-api-surface.md（弃用行 · 移除表 · 探针）
evidence: probe:include/axi4/axi4_lite_matrix.h
---

# 决策请求单：是否拆分 `AxiLiteMatrix2x2` 的「4 符号同生共死」原子退役单元
（物理移除前置裁决）

> **文档性质**：**决策前材料**（builder 起草 ⇒ 事实 / 选项 / 影响面 / 建议）。
> **提请对象**：architect（决策）+ 用户（修订已签批 ADR §7.1 的决策内容需明示批准）。
> **本文件不是 ADR、不是决策记录，也不授权任何实现改动。** 裁决前 builder 不删头、不动 spec。

---

## 0. 一句话

`AxiLiteMatrix2x2` 如今已有 fabric 继任者（ADR-101 D4）+ V6 等价证据（`test_interconnect_fabric`）
+ 产品消费端迁移（片 1，commit `b01dbff2`）；但 **ADR-094 §7.1 把 4 个符号钉成「同生共死」的原子退役单元**，
另 3 个符号（`AxiLiteSlave` / `AxiToAxiLiteConverter` / `AxiLiteToAxiAdapter`）都没有继任者
⇒ 按现行 §7.1 **谁都不能删**。需裁决是否拆分原子单元，让 matrix 单独可退。

---

## 1. 裁决问题（精确表述）

| # | 问题 | 可选项（详见 §3） |
|---|---|---|
| **Q1** | 是否**拆分** ADR-094 §7.1 的「4 符号作为一个原子退役单元」⇒ 允许 `AxiLiteMatrix2x2` **单独**走物理移除，其余 3 符号继续「已弃用（无继任者 / 冻结）」？ | **1（建议）**：拆分（逐符号就绪/可退）；**2**：不拆分（等 4 符号一起就绪）；**3**：拆分但**暂不删头**（仅登记就绪）；**4**：拆分并把 #1–#3 一并另行处置（另案，本单不裁） |
| **Q2** | 若拆分，matrix 的「就绪矩阵」以什么为准？ | 继任者 = ADR-101 D4 的 fabric MemMapped crossbar 形态（已实现）；等价证据 = ADR-101 V6（已归档 change `fabric-assembly-layer` + `tests/test_interconnect_fabric.cpp`）；消费者 = 片 1 已迁（`examples/axi4/axi_soc_example_top.h`）+ 移除 change 内清掉剩余库级/夹具/文档引用。请 architect 确认这是否足够，还是需要补「下游窗口届满」判定（§7.1 的 2027-06-30 目标日 + 流程触发点） |
| **Q3** | `tests/test_interconnect_fabric.cpp` 的 **legacy golden 对照**（`LegacyLite = axi4::AxiLiteMatrix2x2<32,32>` 同 TEST_CASE 双跑）怎么处置？删头后该 TU 无法编译 ⇒ V6 证据载体消失 | **(a)** 把 legacy matrix 冻结为 **test-only golden**（移到 `tests/support/`，非公开 API、不进 `include/`）；**(b)** 判定「V6 证据随归档 change 一次性固定，不再重跑」，改用独立手推判据；**(c)** 推迟删头直到 V6 判据换载体 |
| **Q4** | 若批准物理移除，`openspec/specs/axi-interconnect-routing/spec.md` 的 matrix 条款如何撤（同批 spec delta）？ | 见 §2.4 与 §4：3 条 Requirement 提到 matrix（全 (m,s) 对 / `rst_n` / 专门单元测试）+ Purpose 对象清单；另 `rv32i-mmio-channel/spec.md` 有一句「与 `AxiLiteMatrix2x2` 的 `m0_*` 同型」的端口同型表述 |

---

## 2. 事实（全部可取证 · 2026-12-29）

### 2.1 §7.1 原子单元的现状

| # | 事实 | 证据 |
|---|---|---|
| F1 | ADR-094 §7.1 明文：类 4 三头的 **4 个公开符号**（`AxiLiteSlave` / `AxiToAxiLiteConverter` / `AxiLiteToAxiAdapter` / `AxiLiteMatrix2x2`）**作为一个原子单元**公开弃用，**「4 个符号同生共死：任一未就绪 ⇒ 全部不可移除」** | `docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md:304-315` |
| F2 | 就绪矩阵 4 行（§7.1 表）：#1 `AxiLiteSlave` 无功能等价继任者（capability `axi-slave-conformance`，有测试）；#2 `AxiToAxiLiteConverter` 无协议等价继任者（零库级测试）；#3 `AxiLiteToAxiAdapter` 无继任者且无 capability 管辖（零测试）；#4 `AxiLiteMatrix2x2`（原记「无 crossbar 继任者」） | 同上 `:310-315` |
| F3 | 移除条件（§7.1「退役窗口」）：就绪矩阵 **4 行全部**满足（继任者 + 功能等价性已证 + 等价测试 target 在位 + capability 覆盖无缺口）**且**下游窗口届满 ⇒ 才允许发起**独立移除 change**；判定主体 = architect | 同上 `:321-331` |
| F4 | 下游窗口起点 = 首个含公开弃用公告的 CHANGELOG 日期条目（本仓 `docs/CHANGELOG.md` 日期分节无版本号）；复审目标日 2027-06-30（**目标日，非硬期限**） | `docs/CHANGELOG.md` 的 2026-12-25 弃用公告条目 · ADR-094 §7.1 窗口表 |
| F5 | ADR-094 §7.2 明确：§7 **不授权**物理移除类 4 三头 · 改 `openspec/specs/**` · 改 `tests/**`（这些属独立移除 change） | 同上 `:373-378` |

### 2.2 matrix 已有继任者 + 等价证据 + 消费者迁移

| # | 事实 | 证据 |
|---|---|---|
| F6 | **继任者（ADR-101 D4）**：`AxiLiteMatrix2x2` 的继任者 = **`fabric` 的 MemMapped 家族 crossbar 形态**；已落地实现 = `MemMappedFabric<2,2,32,1,32,4,FabricLite2x2Map,Axi4LiteAdapter<32,32,4>>`（change `fabric-assembly-layer` 已归档） | `docs/adr/ADR-101-interconnect-fabric-and-noc-layers.md` D4 表（首行）· `include/interconnect/fabric/mem_mapped_fabric.h:8-10` |
| F7 | **V6 等价证据**：`tests/test_interconnect_fabric.cpp` 用 `LegacyLite = axi4::AxiLiteMatrix2x2<32,32>`（与 `LegacyFull = AxiInterconnect4x4`）作 golden，同 TEST_CASE 双跑：公共可等价子集逐拍 + 载荷精确（`fabric lite 2x2: golden vs legacy (common equivalent subset)`）+ 非等价行事务级 scoreboard（`prot drop, illegal size => SlaveErr`）+ 多 master 契约判据 | `tests/test_interconnect_fabric.cpp:16`（include）· `:41`（`LegacyLite`）· `:710-730`（golden 用例）· `:1110-1120`（non-equivalent） |
| F8 | **产品消费端迁移（片 1）已落地**（commit `b01dbff2`，本地未 push）：`examples/axi4/axi_soc_example_top.h` 的互连已由 `axi4::AxiLiteMatrix2x2<32,32>` 换成 `MemMappedFabric<2,2,32,1,32,4,FabricLite2x2Map,Axi4LiteAdapter<32,32,4>>`；提交说明记载示例 TB `RESULT: checks=15 fails=0`、产品级 4 项 PASS、顶层端口面 13 根不变、module 名变为 `MemMappedFabric_2_2_32_1_32_4_` | `git show --stat b01dbff2` · `examples/axi4/axi_soc_example_top.h`（当前树仅注释引用旧名） |
| F9 | `tests/test_interconnect_fabric.cpp` 的 V6 判据**强依赖** legacy matrix 头：删 `include/axi4/axi4_lite_matrix.h` ⇒ 该 TU include 失败 ⇒ 需按 Q3 先定处置 | `tests/test_interconnect_fabric.cpp:16,41,714` |

### 2.3 全树 grep：`AxiLiteMatrix2x2` 的剩余落点（移除 change 的工作面）

| # | 落点 | 性质 / 数量 |
|---|---|---|
| G1 | `include/axi4/axi4_lite_matrix.h` | 被删的头（公开符号 `AxiLiteMatrix2x2` 定义处） |
| G2 | `tests/test_axi_lite_matrix_2x2.cpp` | 专门单测（**17** 个 `DUAL_BACKEND_TEST_PAIR`；ctest target `test_axi_lite_matrix_2x2`，带 `verilator_e2e` 标签） |
| G3 | `tests/test_interconnect_fabric.cpp` | V6 legacy golden（见 Q3/F9） |
| G4 | `scripts/fixtures/axi_window_overlap_guard/{ok,bad,single_bad}_matrix_2x2.cpp`（3 个夹具） + `scripts/verify_axi_window_overlap_guard.sh` 接入清单（`include/axi4/axi4_lite_matrix.h` 行 + `matrix_2x2` 夹具名） | 窗口重叠护栏的 matrix 夹具 |
| G5 | `openspec/specs/axi-interconnect-routing/spec.md`：由来说明 `:15`；Requirement「全部 (master,slave) 对」`:70`（4 对）+ Scenario `:331`；Requirement「低有效复位」`:257`；Requirement「单元测试覆盖」`:318-322`（专门单元测试文件） | 3 条 Requirement + Purpose 对象清单（spec delta） |
| G6 | `openspec/specs/rv32i-mmio-channel/spec.md:18` | 「端口集合 MUST 是 AXI4-Lite 的 m0 面（与 `AxiLiteMatrix2x2` 的 `m0_*` 同型）」——不是代码依赖，但引用了将消失的符号 |
| G7 | `.rddf/checks/example-only-headers.tsv:15`（`include/axi4/axi4_lite_matrix.h` 行） + `scripts/verify_example_only_headers.sh:42` 的 `EXPECTED=70` | 头被删 ⇒ 行删 + 锚点 70 → 69 |
| G8 | `.rddf/checks/public-api-removals.tsv`（探针行新增）+ `scripts/verify_public_api_visibility.sh:73-74` 的 `EXPECTED_PROBES=56` / `EXPECTED_REMOVAL_ROWS=37` + `.rddf/checks/public-api-surface.md`「已弃用（尚未移除）」行（`:150`）→「已移除/已改名」表新增 1 行 | 公开符号移除登记（R2/R5/R6 双向绑定） |
| G9 | `.rddf/checks/port-naming-exempt.tsv` 中 `include/axi4/axi4_lite_matrix.h` 的 **77** 行豁免 + `scripts/verify_port_naming.sh:64` 的 `EXPECTED_EXEMPT_PORTS=1432` | 头删 ⇒ 行删 + 锚点 1432 → 1355 |
| G10 | `.rddf/checks/input-port-required-registry.md:51`（`AxiLiteMatrix2x2` / `rst_n` 行） | 头删 ⇒ 登记行删（双向校验） |
| G11 | 计数锚点（`AGENTS.md` CI anchors）：`CTEST_TOTAL` lib=391 → 390；`VERILATOR_E2E_TOTAL` lib=98 → 97；`DUAL_BACKEND_PARITY_TOTAL` riscv-mini=85 → 84；`DUAL_BACKEND_PARITY_PAIRS` riscv-mini=444 → 427 | 删 G2 的 1 个 dual target（17 个 pair）的支配值 |
| G12 | 文档 / 注释面：`include/axi4/AGENTS.md`（`:103,:127,:158,:316` 等）· `examples/riscv-mini/AGENTS.md:356` · `examples/riscv-soc/src/soc_product_face.h:30`（历史注释）· `.rddf/checks/axi-interconnect-residuals-backlog.md`（残留⑭ 的 component 列含 matrix）· `docs/CHANGELOG.md`（新增移除条目） | 随移除 change 同步（历史档案条目按惯例只记不改或注明） |

> ⚠️ 以上为**当前树实测**；§7.1 的「移除 change 内的原子迁移清单」（6 处库级测试 / 3 个 examples 顶层 /
> 2 份 capability spec / 4 个计数锚点）是当时的口径 —— 如今片 1 已迁 1 个 example，其余落点以本表 grep 为准。

---

## 3. 选项对比（≥3 行 · 逐条含理由）

| # | 选项 | 内容 | 优点 | 代价 / 风险 | 改已签批决策？ |
|---|---|---|---|---|---|
| **1（建议）** | **拆分原子单元** | 把 §7.1 的「4 符号同生共死」改为**逐符号就绪**：`AxiLiteMatrix2x2` 以「继任者 + V6 等价证据 + 消费者迁移 + 本 change 清面」为 gate 单独移除；#1–#3 保留「已弃用 / 尚缺继任者 / 冻结」不动 | 兑现 ADR-101 D4 的继任关系：已就绪者立即可清（ZERO-DEBT）；解除「3 个无继任者符号长期拖住已就绪符号」；移除面明确可点数（G1–G12） | 需改已签批 ADR-094 §7.1 的决策内容 ⇒ **architect 起草 dated addendum（用户批准 · oracle→critic）**；须处理同批 spec delta（G5/G6）+ 计数/探针锚点 + V6 golden 处置（Q3）；#2/#3 仍有 spec/零测试缺口（不动） | ✅ 是（修订 §7.1 的原子性条款） |
| **2** | **不拆分** | 维持 §7.1 原样：matrix 等 #1–#3 全部就绪后一起删 | 零 ADR 改动；与 §7.1 字面一致 | #1/#2/#3 **都没有继任者**（F2）⇒ matrix 可能无限期不能删；`axi4_lite_matrix.h` + 17 对测试 + spec 义务 + 3 夹具 + 77 条命名豁免长期滞留（ZERO-DEBT 冲突）；已完成的片 1 迁移无法收口 | ❌ 否 |
| **3** | **拆分但暂不删头** | 在 ADR 里把 matrix 标成「就绪」，但物理移除仍等 | 先行记录就绪状态 | 不减少任何存量（头/测试/spec/锚点全在）；仍需一次 ADR 修改；没有实际收益 | ✅ 是 |
| **4** | **拆分 + 同步处置 #1–#3** | 拆分的同时把另外 3 个也定生死（补继任者/补测试/或也允许删除） | 一次裁清 | 远超本请求范围（#2/#3 需补等价测试与 capability，属独立 work item）⇒ 建议**另案**，不在本单 | ✅ 是 |

**建议 = 选项 1**（附 Q3 建议 (a)）：
1. matrix 的**全部证据已齐**（F6/F7/F8），而 #1–#3 是「无继任者」的结构性未就绪 ⇒ 同生共死只会让 matrix 无限期滞留；
2. 选项 2 的代价是 **spec 义务 + 17 对测试 + 77 条豁免 + 3 夹具长期在案**，与 ZERO-DEBT 冲突；
3. 拆分是**最小 ADR 改动**：只把 §7.1 的「4 个符号同生共死」改成「逐符号独立就绪；已就绪者经独立移除 change 移除」，不触碰 #1–#3 的弃用状态与既有冻结表述；
4. Q3 建议 (a)：把 legacy matrix 源码复制成 `tests/support/` 的**冻结 test-only golden**（不属公开库面、不进 `include/`）⇒ V6 判据继续可重跑；否则删头会静默拆掉 V6 的唯一 golden 对照。
   ⚠️ 若 architect 认为 test-only golden 仍算「保留旧实现」⇒ 改 (b)（固定归档证据 + 手推判据替代）也需明示接受 V6 持续回归面缩水。

---

## 4. 若批准（后续动作与归属）

### 4.1 architect 侧（先决）
- 起草 **ADR-094 dated addendum**（只改 §7.1 原子性一句 → 逐符号就绪；**不反转** D1 对类 1/2/3/5 的冻结、不改 D2/D3/D4、不改 #1–#3 的弃用行）；
- 按 §审查配对走 **oracle → critic**（修订已签批决策内容 ⇒ 需用户明示批准）；
- 裁定 Q2（就绪判据是否要额外「下游窗口届满」判定）与 Q3（V6 golden 处置）；
- 裁定 Q4（spec delta 口径：`axi-interconnect-routing` 的 3 条 Requirement 去掉 matrix 段/改为仅 `AxiInterconnect4x4`；`rv32i-mmio-channel` 的「同型」句改写为端口契约描述）。

### 4.2 builder 侧（裁决后 · 独立移除 change）
按 G1–G12 做**同批**（避免「旧 spec 尚在、旧覆盖已撤」的中间态）：
1. 删 `include/axi4/axi4_lite_matrix.h`；按 Q3 处置 `tests/test_interconnect_fabric.cpp` 的 golden 依赖；
2. 撤 `tests/test_axi_lite_matrix_2x2.cpp` + `tests/CMakeLists.txt` 的 `test_axi_lite_matrix_2x2` target；
3. spec delta：`axi-interconnect-routing`（3 条 Requirement + Purpose 对象清单）+ `rv32i-mmio-channel`（同型句）；走 `scripts/verify_openspec_delta.sh`；
4. 护栏：删 3 个 window-overlap matrix 夹具 + `verify_axi_window_overlap_guard.sh` 接入清单两处；同步 `verify_example_only_headers.sh`（70→69）· `verify_port_naming.sh`（1432→1355）· `verify_public_api_visibility.sh`（探针 +1 / 37→38）· `.rddf/checks/public-api-surface.md`（弃用行→移除行）· `.rddf/checks/input-port-required-registry.md`；检查 `.rddf/checks/axi-interconnect-residuals-backlog.md` 残留⑭ 的引用；
5. 计数锚点（G11）+ `docs/CHANGELOG.md` + `include/axi4/AGENTS.md` / `examples/*/AGENTS.md` 的现行描述；重建 + 全量验证；**不 push**（除非用户确认）。

---

## 5. 后果 / 代价（裁决前中立评估）

- **正面**：已就绪的 `AxiLiteMatrix2x2` 可真正退役（ZERO-DEBT 收口）；V6 等价证据的对照物若按 Q3(a) 保留为 test-only golden ⇒ 回归保护不断；其余 3 符号维持明确「已弃用 + 未就绪」状态，与 §7.1 的对外公告不冲突（公告已写「现有下游暂无可执行替换路径」）。
- **负面**：需一次 ADR 修订（用户批准 + oracle→critic）+ spec delta + 大批锚点同步（G1–G12）；`AxiLiteCrossbar` 仍引用 `AxiLiteMapWindow` 等（不受 matrix 删除影响，`interconnect_common.h` 保留）。
- **风险**：① 拆分后其他 3 符号可能长期滞留（本来如此 ⇒ 不因不拆而变好）；② 漏改某个锚点 ⇒ 护栏转红（缓解：G1–G12 清单 + 全量 ctest/护栏）；③ 误把 test-only golden 当作「公开 API 仍存在」⇒ 探针 scope 仅 `include` ⇒ 不会假红，但需在 change 评审里明示其性质；④ 若选选项 2（不拆分）⇒ `AxiLiteMatrix2x2` 长期滞留（缓解：登记 backlog 触发点）。

---

## 6. Verification（前瞻可勾选 · 裁决通过后适用）

- [ ] **ADR 修订**：ADR-094 §7.1 的原子性条款改写为逐符号就绪（含 dated addendum 指针）；#1–#3 弃用行与冻结表述逐字不变。
- [ ] **物理移除**：`include/axi4/axi4_lite_matrix.h` 不存在；`grep -rn "AxiLiteMatrix2x2" include/ src/ examples/` 命中 0（注释/文档历史条目按 change 裁定处理）；`tests/test_axi_lite_matrix_2x2.cpp` + ctest target 不存在。
- [ ] **V6 保持**：`tests/test_interconnect_fabric.cpp` 继续编译且 V6 golden 判据全绿（按 Q3 所选处置：golden 冻结副本 / 替换判据）；`test_interconnect_fabric` 双后端绿。
- [ ] **spec delta**：`openspec/specs/axi-interconnect-routing/spec.md` 不再要求 `AxiLiteMatrix2x2` 的专门单测/4 对/rst_n；`rv32i-mmio-channel/spec.md` 的同型句已改；`scripts/verify_openspec_delta.sh` 绿。
- [ ] **登记与锚点**：`public-api-surface.md` 移除行 + `public-api-removals.tsv` 探针 + `EXPECTED_PROBES` / `EXPECTED_REMOVAL_ROWS` 同步；`example-only-headers` 70→69；`port-naming-exempt` 1432→1355；`input-port-required-registry` 行删除；`CTEST_TOTAL` / `VERILATOR_E2E_TOTAL` / `DUAL_BACKEND_PARITY_TOTAL` / `DUAL_BACKEND_PARITY_PAIRS` 同步（G11）。
- [ ] **护栏**：`verify_public_api_visibility.sh` · `verify_example_only_headers.sh` · `verify_port_naming.sh` · `verify_axi_window_overlap_guard.sh`（含 `--self-test`）· `verify_input_port_required_registry.sh` · `verify_test_counts.sh` · `verify_openspec_delta.sh` 全绿；`ctest -LE perf` 零回归。

---

## 7. 变更记录

| 日期 | 变更 | 依据 |
|---|---|---|
| 2026-12-29 | 创建（物理移除 `AxiLiteMatrix2x2` 前置裁决：是否拆分 §7.1 原子单元 + V6 golden 处置 + spec delta 口径） | builder 起草 · 事实取自 ADR-094 §7 / ADR-101 D4/V6 / 片 1 commit b01dbff2 / 全树 grep（G1–G12） |
