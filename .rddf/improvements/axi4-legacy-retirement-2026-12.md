---
name: axi4-legacy-retirement-2026-12
priority: P1
source: 用户 2026-12-25 裁决（目标 A+B 都要 · 分两条独立 change）+ oracle 架构审查
  ses_d59ec8ed2ffe44CRni7qF6cV1Q（REJECT「三合一 + 整体搬迁」原案）+ 资产矩阵
  .rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md
phase: phase-6
category: architecture
type: refactor
状态: "✅ **已完成并归档**（2026-12-26 归档） · 原记录：approved（brainstorm 5 段已确认 · B1 形态经用户裁决修订为 R1（弃用登记 · 零物理移动）· **metis 第 1 轮 18 条 finding 已逐条处置**（见「## metis 结论」）· **已批准**（2026-12-25 planner 批准 · **ADR-094 §7 G5 已决生效**（Accepted） · 待 builder P0））"
状态依据: 用户 2026-12-25 确认 5 段；同日实测核实推翻原 B1「物理移到 examples/legacy/」（3 头被 capability spec 管辖
  + 6 处库级测试 ⇒ 物理移走连带 spec delta 与计数锚点变动）⇒ 用户裁决 R1；metis 第 1 轮（2026-12-25）18 条已处置（🔴8/🟠5/🟡3）。
created_at: 2026-12-25
evidence: unmeasured
依赖: ADR-094, ADR-092, ADR-088, ADR-090, ADR-099, ADR-054
roadmap_ref:
  project_id: 层次化父侧落点收口 + mem 端口实参跨层支持 + RV32I ISA 缺口 + PortPolicy 三档分化
  phase: phase-6
---

# Improvement: `include/axi4/**` legacy 资产退役路线（R1 批次：弃用登记 + `byte_lane` 中立化）

**主题**: 通用可插拔互连（协议可插拔互连 + 自定义 NoC 接口协议）

- **关联 ADR**: `docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md`（D1 ·「旧 `include/axi4/**` = 既有已签批产品线
  （**冻结，不删不迁**）……**后续是否淘汰旧实现另立 ADR**」）· `docs/adr/ADR-092-generic-interconnect-layering-and-canonical-model.md`
  （D1 三层分层 · protected diff = `include/axi4/**` 为空）· `docs/adr/ADR-088-stream-bus-product-line.md`（legacy full SoC
  golden 冻结 + 并行轨关系）· `docs/adr/ADR-090-stream-full-core-ip-form.md`（D5 · 只裁定**产品 wrapper** 落 examples，
  引擎与适配器仍是库层资产）· `docs/adr/ADR-099-ch-riscv-soc-product-shape-and-onchip-devices.md`（D4/D7 · `ch-dev` 协议无关 /
  SoC 无关边界 · **禁止依赖 `axi4/**`**）
- **关联 capability spec**（本次不动，但决定处置形态）：`openspec/specs/axi-slave-conformance/spec.md`
  （管辖 `AxiLiteSlave` + `AxiToAxiLiteConverter`）· `openspec/specs/axi-interconnect-routing/spec.md`
  （管辖 `AxiLiteMatrix2x2` + `AxiInterconnect4x4`）
- **关联 change**: `openspec/changes/axi4-legacy-retirement-2026-12/`（待 builder P0 由本 improvement 生成）
- **上游依赖**: 无 —— **B 不依赖 A**（资产矩阵 §A5-4）⇒ 可与 `stream-component-library-2026-12` 并行
- **审稿指针**: 无独立 ADR。⚠️ **本 change 含一项已签批 ADR 的修订（ADR-094 D1「冻结，不删不迁」）⇒ 属 architect 产出**
  ⇒ ⇒ **硬前置 = architect 完成该 ADR 修订**（oracle → critic 审），本 change 只消费其结论
- **资产矩阵**: `.rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md`（24 头逐项裁决 · 依赖闭包 · 分批顺序）

---

## metis 结论

- **第 1 轮（2026-12-25 · 18 条 finding）已逐条处置**（🔴 8 / 🟠 5 / 🟡 3）：

  1. 🔴 **`byte_lane` 漏了第三个符号** —— 实测 `include/axi4/byte_lane.h` 导出 **3 个**（`byte_lane_mask`(:39) ·
     `byte_lane_valid_mask`(:72) · `byte_lane_apply`(:98)）⇒ ⇒ 已补进 In Scope / What Changes / 技术约束 / AC-2
     （转发头 MUST 覆盖**全部 3 个** + 显式模板实参调用探针）。
  2. 🔴 **移除窗口是占位（「待 architect 钉死」）** ⇒ ⇒ **已由 architect 钉死**（ADR-094 §7 G5，见「In Scope · B1'」）
     ⇒ ⇒ 本稿不再留占位。
  3. 🔴 **「弃用登记」无机器可判信号** ⇒ ⇒ AC-1 改为**活账章内 awk 断言**（按 **4 个精确符号**各匹配一行 + 章内数据行
     总数 == 6（既有 2 + 新增 4）+ 每行 5 列非空 + 关键字逐字）+ **负向断言**（`public-api-removals.tsv` 与
     `EXPECTED_PROBES` **不变**）；并如实登记「**已弃用章无永久机械护栏**（`verify_public_api_visibility.sh` R1–R6
     不读该章）⇒ 永久护栏 = **独立 follow-up**（新增 guard 需连带改 `guard-reachability.md` + `ci.yml` + 根
     `AGENTS.md` 护栏索引 ⇒ **不在本 change**）」。
  4. 🔴 **`grep -c` 无判别力**（`AxiLiteMatrix2x2` 在活账 `:129` 已命中 1 次 ⇒ 改动前即非 0）⇒ ⇒ AC-1 改为**章内**
     断言（见 3）。
  5. 🔴 **AC 标签与批次号撞名**（`B3` 同时表示「零物理移动」与「外设重实现」）⇒ ⇒ AC 标签统一改 **`AC-1`…`AC-8`**；
     批次号只保留在 Out Scope / Impact（`B3`/`B4`/`B5` = 后续批次）。
  6. 🔴 **归档 / 治理连带义务缺失** ⇒ ⇒ 新增进 AC-8：① change 归档文件 MUST 带**非空** `## 用户可见变更` 段
     （`verify_public_api_visibility.sh` R1）② proposal.md MUST 带 **`<!-- touched-components: -->`**（**空**标记：
     `byte_lane` **非** chlib 组件 ⇒ 无组件须登记；`scripts/lib/chlib_naming_honesty.py:190-215` R3 取「最近的、proposal
     提到 `include/chlib/` 的归档 change」）③ `docs/CHANGELOG.md` 新增 `## 2026-12-25` 段（**不得**改动 R4 的
     `## 2026-11-09` 段与 4 个 token）④ **ctest 前 MUST 全量重建**（`AGENTS.md` 明写「ctest 不自动重新构建」⇒
     旧二进制假绿）⑤ `run_all_ported_tests.sh` 前 MUST `cmake --build build --target all-examples`。
  7. 🔴 **硬前置「architect 修订 ADR-094」无可核验交接物** ⇒ ⇒ AC-2 增**前置 gate**：ADR-094 §7 G5 **已落盘且已过
     oracle → critic**（审稿记录落 `.rddf/reviews/ADR-094-real-protocol-adapters-and-axi4-family.md`）+ §7 的
     **Status 已转已决** ⇒ ⇒ 未满足则本 change **不启动**。
  8. 🔴 **ADR 修订范围写窄了**（D1 `:33-34` 的「不修改 `include/axi4/**`」+ `:41-43` 共享面枚举未覆盖）⇒ ⇒ 已由
     architect 在 ADR-094 §7.2 **收窄澄清**（「后续 change 必须声明自己的 protected diff；本节既不继承原禁令，也不
     授予新例外」）⇒ ⇒ 本稿回填该口径。
  9. 🟠 **必须新增「MUST NOT 粗体 token」约束** ⇒ ⇒ 已补：`verify_public_api_visibility.sh` R2 的行数正则
     （区间**覆盖**「已弃用」章 + `^\|.*\|[[:space:]]*\*\*(移除|改名|物理删除)\*\*` + 锚点 `EXPECTED_REMOVAL_ROWS=37`）
     ⇒ ⇒ 活账新增的 4 行**不得**出现这三个粗体 token ⇒ 否则 37→38 转红。
  10. 🟠 **命名空间写死**（`include/chlib/AGENTS.md:92` 写 `ch::chlib`，而实现是**顶层 `::chlib`**
      （`include/chlib/stream.h:32`）⇒ ⇒ 新头 MUST 位于**顶层 `::chlib::detail`** ⇒ 且**不得**照 AGENTS.md 的过时表述。
  11. 🟠 **PHASE GATES 冲突**（`include/chlib/AGENTS.md:138`：「New component → `chlib.h` aggregator update +
      `tests/chlib/test_*.cpp` test file」）⇒ ⇒ 显式裁定：`byte_lane` 是**协议无关工具、非 chlib 组件** ⇒ ⇒ **不**新建
      `tests/chlib/test_*.cpp` ⇒ ⇒ 行为由既有 `tests/test_axi_byte_lane.cpp` 经转发头**间接**覆盖 ⇒ ⇒ 此为对
      `include/AGENTS.md` PHASE GATES「usage example」的**显式豁免**（已写入技术约束 + AC-3）。
  12. 🟠 **basename 歧义**（`verify_example_only_headers.sh:102-105` 按 basename 归并 ⇒ 同名 ⇒ 判 ambiguous ⇒
      **两个都不判** ⇒ 覆盖面静默缩水）⇒ ⇒ 新头命名 MUST 避开与 `include/axi4/byte_lane.h` 同名 ⇒ ⇒ **定为
      `include/chlib/byte_lane_mask.h`**。
  13. 🟠 **`include/axi4/AGENTS.md` 会与实现漂移**（`:230,248-250` 写 byte_lane 的实现位置）⇒ ⇒ **裁决 (a)**：允许改
      该 AGENTS.md 的**对应行注释** ⇒ ⇒ AC-1 的「零物理移动」放宽为「`include/axi4/**` diff **仅** `byte_lane.h`
      **与** `include/axi4/AGENTS.md` 两个文件」。
  14. 🟠 **Evidence 不可复算 / 措辞失实** ⇒ ⇒ 全部 AC 的 Evidence 改为**逐条可跑命令**；`git diff --stat` 改
      `git diff <base>..HEAD -- <path>`（须**空**）⇒ 证明「逐字未变」；`verify_public_api_visibility.sh` 的描述由
      「不触发 tsv 探针」改为**诚实**措辞（「**不覆盖**已弃用章；R2/R5/R6 只看移除章与 tsv」）；补
      `verify_hierarchical_p8.sh`（应绿 · 不需登记）与 `verify_chlib_naming_honesty.sh`（归档后须满足 R3 标记）；
      补「新头 3 个函数保留 `inline`」断言（`grep -c "^inline "` ≥ 3）⇒ 免 ODR 风险。
  15. 🟠 **与姊妹 change 的「并行」被高估** ⇒ ⇒ 改为「**无写点交集，但有断言交集**」：`stream-component-library-2026-12`
      的 A7 断言 `include/chlib/**` 零 diff ⇒ ⇒ **约定 A 先合并**；或 B 合并前 A **rebase 并提升 `<base>`** ⇒ ⇒
      不得让 B 的 `include/chlib/*` 提交落入 A 的 `<base>..HEAD` 区间。
  16. 🟡 **AC-8「资产矩阵留档一致」不可判** ⇒ ⇒ 改为**可机判**：矩阵文件里 **3 个头名 + 4 个符号名** MUST 与本稿
      **逐字**出现（`grep -c` 断言）⇒ ⇒ 矩阵仍留档，但一致性不再靠人工复核。
  17. 🟡 **迁移指引「如实」不可判** ⇒ ⇒ 并入 AC-1 的 awk 关键字断言（逐字含「不建议新设计采用」与「暂无可执行替换
      路径」）。
  18. 🟡 **`[[deprecated]]` 取舍未言明** ⇒ ⇒ 已言明：本 change **不加**（依据 ADR-036:28-29 的仓内先例：「先加属性、
      后迁调用点」曾产生 **315** `-Wdeprecated-declarations`（20 个文件）并**被迫回滚**）⇒ ⇒ 下游**无编译期信号**，
      只能经活账 / CHANGELOG 得知 ⇒ ⇒ 「**R1 的完成不构成退役进度**」（目录级退役在 B4）。

## 架构依据

1. **旧 AXI4 家族退役的条款已存在，只是尚未激活**：ADR-094 D1 明文「`include/axi4/**` = 既有已签批产品线（**冻结，
   不删不迁**）……两者不得复用对方内部引擎/信号结构；共享面仅 `chlib` stream 组合子、bundle 与端口基础设施。
   **后续是否淘汰旧实现另立 ADR。**」⇒ ⇒ 本 change 就是那句「另立 ADR」的启动。
   ⚠️ **精确化**：ADR-092 D1 的「既有 AXI4/Lite 接入新层非既定承诺（若做须另立 ADR/change）」**已被 ADR-094 承接并解除**
   （ADR-094 D1 末「**部分取代**：……由本 ADR 承接并解除」）⇒ ⇒ **激活点是 ADR-094 的「后续是否淘汰旧实现另立 ADR」**，
   不是 ADR-092 D1。
2. **退役的真瓶颈不是搬文件，而是「谁继任」**：资产矩阵 §A5-3 实测结论 ——
   · 8 个 AXI 外设**无替代**（`include/ch-dev` 只有 `ChMemMappedRamSlave` + `ChMemMappedRegBlock` 两个组件）；
   · 类 2 的 stream-bus 引擎（`EngineMS` + adapters）**无新层替身**（ADR-092 D1 明文「不迁移、不包装旧引擎」）；
   · 类 3 的 golden crossbar **无新层替身**（ADR-094 独立重实现的是**协议适配器**，不是**crossbar**）；
   ⇒ ⇒ **任何物理移除都会让在役产品线失去落点** ⇒ ⇒ 退役必须与「补齐继任能力」同期，否则不能动。
3. **类 4 三个头是「受 capability spec 管辖的库级组件」，不是 example 专属设计**（实测 2026-12-25）：
   · `openspec/specs/axi-slave-conformance/spec.md:4,5,36` ⇒ 管辖 `AxiLiteSlave`（`axi4_lite_slave.h`）与
     `AxiToAxiLiteConverter`（`axi_to_axilite.h`）；
   · `openspec/specs/axi-interconnect-routing/spec.md:15,257,320` ⇒ 管辖 `AxiLiteMatrix2x2`（`axi4_lite_matrix.h`），
     且 **spec:320 明文「MUST 各有专门的单元测试文件」**；
   · `include/axi4/AGENTS.md:166,228` ⇒ 定性为「**通用 AXI slave 规范形态**」/「通用 slave」；
   · 6 处**库级**测试消费（`tests/CMakeLists.txt:1091,1097,1110,1131` 的 4 个 `add_dual_backend_test` + `:140`
     `add_catch_test`）⇒ 带 `verilator_e2e` 标签 ⇒ 计入 `VERILATOR_E2E_TOTAL` lib 桶 + `DUAL_BACKEND_PARITY_*` 锚点；
   · 根 `tests/` **无** include examples 目录头的先例（`tests/CMakeLists.txt:792` 加的是 `include/cpu/pipeline`）；
   ⇒ ⇒ **物理移到 `examples/axi4/legacy/` 会**：破坏 2 个 capability spec 的路径引用 ⇒ 触发 spec delta；且库级测试要么
   跟着迁（改 CTEST 桶归属 + 4 个计数锚点）要么 include examples（**层次倒置**，与 `example-file-boundary-2026-11` 方向相反）
   ⇒ ⇒ **物理移动在本批次不可行**（用户 2026-12-25 裁决 R1）。
4. **「弃用」与「移除」是两套机制，且弃用更轻**（实测 `.rddf/checks/public-api-surface.md` + `public-api-removals.tsv`）：
   · **移除 / 改名** ⇒ 活账「已移除 / 已改名的公开符号」章加一行 **且** `.rddf/checks/public-api-removals.tsv` 加机械探针
     （kind ∈ `removed`/`renamed`/`re`/`nofile`；**56 条 + `EXPECTED_PROBES` 数量锚点**；探针 id MUST 逐字出现在活账章）
     ⇒ ⇒ 活账还要求「登记的符号 MUST **确实不存在**于当前源码」；
   · **已弃用（尚未移除）** ⇒ 活账该章 5 列（符号 / 弃用日 / 依据 / **移除窗口** / 迁移指引）⇒ **无 tsv 绑定、无锚点变动**
     ⇒ ⇒ 正是「**兼容面仍在、但已标记退役**」的正确落点。
5. **`byte_lane.h` 是 `include/axi4/**` 里唯一的协议无关工具**（实测：`include/axi4/byte_lane.h:27-108`，ns = `axi4::detail`，
   符号 = **3 个**：`byte_lane_mask`(:39) · **`byte_lane_valid_mask`**(:72) · `byte_lane_apply`(:98)）⇒ ⇒ 把它清出 AXI4
   家族目录，是「`include/axi4/**` 目录级退役」的**前置清理**（清完后该目录将**纯粹**是 AXI4 专属资产）。
   ⚠️ 但它有**真库侧消费者**：`include/cpu/cache/d_cache_sync.h:64` 与 `include/cpu/pipeline/rv32i_tcm.h:21`（+ 4 处
   `axi4::detail::` 调用 + 1 处注释引用）⇒ ⇒ **不得移动该头**（否则破坏 `include/cpu/**` 且 CPU 反向 include examples 是层次倒置）
   ⇒ ⇒ 本批次采用**转发头**形态：实现落协议无关层，`include/axi4/byte_lane.h` 保留 `using` 转发 ⇒ **全部消费者零改动**。
6. **oracle 架构审查的最小可行正确子集**（ses_d59ec8ed2ffe44CRni7qF6cV1Q）：「可独立推进的最小整理只有：**完整资产清单**，
   以及**带兼容入口的 `byte_lane` 中立化**；其余保持现状。」⇒ ⇒ 本 change 的 R1 批次**正是**该子集（资产矩阵已落盘）。

## 范围

### In Scope

- **B1'（弃用登记 · 零物理移动）**：类 4 三个头的 **4 个**公开符号（`AxiLiteSlave` · `AxiToAxiLiteConverter` ·
  `AxiLiteToAxiAdapter` · `AxiLiteMatrix2x2`）在活账「**已弃用（尚未移除）**」章登记 **4 行**（按符号各一行）⇒
  **移除窗口已由 architect 钉死**（ADR-094 §7 G5 · 2026-12-25）：**就绪矩阵**（4 符号的继任者 / 功能等价性 / 等价测试
  target / capability 覆盖）**全部**满足 **且** 下游窗口届满 ⇒ ⇒ 允许发起**独立移除 change**；**复审目标日 =
  2027-06-30**（⚠️ **非**硬期限 / **非**自动触发 ⇒ 真实触发点 = **流程事件**：新层 AXI4-Lite 从端能力立项/就位 ·
  任何触及 `include/axi4/**` 的 change 启动）⇒ **迁移指引** MUST 写「**不建议新设计采用；继任能力尚未确立；现有下游
  暂无可执行替换路径**」⇒ **并**删去该章**标题**的后缀「—— 下游现在就该迁移」（⇒ 标题 MUST 等于
  `### **已弃用（尚未移除）**`，否则实施后会同时公开两种相反指引）。
- **B1''（ADR 修订 · architect 产出 · 已完成）**：ADR-094 **§7 dated addendum（G5）**已落盘并经 oracle → critic 审
  ⇒ 授权内容 = 活账 4 行 + 活账章标题后缀删 + `docs/CHANGELOG.md` 公开条目 + ADR 修订落盘；**不授权**物理移除 ·
  spec 改动 · tests 改动 · `include/axi4/**` 任何头改动 · `[[deprecated]]` · 新增永久护栏。
  ⚠️ **protected-diff 的收窄口径**（§7.2）：D1 `:33-34` 与 §5 V3 是 **ADR-094 自身关联 change** 的实施/验收范围 ⇒ ⇒
  **后续 change 必须声明自己的 protected diff** ⇒ ⇒ 本 change **既不继承**原禁令，**也不授予**新例外。
- **B2'（`byte_lane` 中立化 · 转发头形态）**：新增 **`include/chlib/byte_lane_mask.h`**（⚠️ 命名 MUST **避开**与
  `include/axi4/byte_lane.h` **同名** ⇒ 否则 `scripts/verify_example_only_headers.sh:102-105` 的 basename 归并判
  **歧义** ⇒ **两个都不判** ⇒ 护栏覆盖面静默缩水）· ns = **顶层 `::chlib::detail`**（与 `include/chlib/stream.h:32`
  一致 ⇒ ⚠️ **不得**照 `include/chlib/AGENTS.md:92` 的 `ch::chlib` —— 那是**过时表述**，本 change **不改**它）· 持有该头
  **全部 3 个**符号的**实现** ⇒ ⇒ `include/axi4/byte_lane.h` 改为**转发头**（`namespace axi4 { namespace detail {
  using ::chlib::detail::byte_lane_mask; using ::chlib::detail::byte_lane_valid_mask;
  using ::chlib::detail::byte_lane_apply; } }`）⇒ ⇒ **全部消费者零改动**（`include/cpu/**` 2 处 +
  `peripherals/*` 8 头 + 5 处 examples）⇒ ⇒ **行为逐位不变**；**`inline` MUST 保留**（3 个符号）⇒ 否则 `chlib.h` 被多
  TU 包含 ⇒ 链接期 `multiple definition`。同批：`include/chlib.h` 聚合头加一行 · `include/chlib/AGENTS.md`
  STRUCTURE 加一行 · `include/axi4/AGENTS.md:230,248-250` 的实现位置注释同步（**已裁决**：允许改该文件的对应行）。
- **资产矩阵留档**：`.rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md` 与实现逐项一致（资产 / 角色 /
  依赖闭包 / 分批顺序）。
- 登记面：`docs/CHANGELOG.md` 一条（**弃用公告 + 跨仓迁移指引**）。

### Out Scope

- ❌ **任何物理移动**（`include/axi4/**` 目录**保留**）⇒ ⇒ 「退休 `include/axi4` 目录」这一诉求**本批次不达成**，
  在 **B4** 达成（见下）。
- ❌ 类 2（stream-bus 引擎 4 头）· 类 3（golden crossbar 2 + TCM 2 + 核侧主设备 1）· 类 1（共享契约 2）· 类 5（8 外设）·
  `axi4_full.h` —— 全部**不动**。
- ❌ 2 个 capability spec（`axi-slave-conformance` / `axi-interconnect-routing`）的**任何改动** ⇒ ⇒ 不触发 spec delta
  ⇒ ⇒ 不动 `openspec/specs/**`。
- ❌ `include/axi4/byte_lane.h` 的**移除**（保留转发头）⇒ ⇒ `include/cpu/**` 的 include **零改动**（不在本批次解耦）。
- ❌ 6 处库级测试的**迁移 / include 改写** ⇒ ⇒ CTEST 桶归属与 4 个计数锚点**零变动**。
- ❌ 外设的 `ch-dev` 原生重实现（= **B3**，独立 change）· 类 2/3 物理退役（= **B4**，独立 change）· `include/cpu/**`
  对 `axi4/**` 的彻底解耦（= **B5**，依赖 `ch-cpu` 取代 `include/cpu/**`）。
- ❌ 改 `include/interconnect/**` · 改 `include/chlib/**` 的**既有**公开符号或行为语义（只**新增** `::chlib::detail` 工具）。
- ❌ **加 `[[deprecated]]`**（依据 ADR-036:28-29 的仓内先例：「先加属性、后迁调用点」曾产生 **315**
  `-Wdeprecated-declarations`（20 个文件）并**被迫回滚**）⇒ ⇒ 下游**无编译期信号** ⇒ ⇒ 弃用公告是唯一对外通道。
- ❌ **新增永久护栏**（活账「已弃用」章**无**机械护栏：`verify_public_api_visibility.sh` 的 R1–R6 **不读**该章 ⇒
  本 change 由 AC-1 的**章内 awk 断言**守）⇒ ⇒ 永久护栏 = **独立 follow-up**（新增 guard 需连带改
  `guard-reachability.md` + `ci.yml` + 根 `AGENTS.md` 护栏索引）。

### 技术约束（MUST / MUST NOT / SHOULD）

- **MUST**：**零物理移动** ⇒ ⇒ `include/axi4/**` 的头文件**集合**不变 ⇒ ⇒ `git diff <base>..HEAD -- include/axi4`
  **只允许** `byte_lane.h` 一个文件出现（且变化内容**仅为转发**）+ `include/axi4/AGENTS.md`（仅实现位置注释行）。
  ⚠️ **口径归属**：`byte_lane` 批次的判据**在本 improvement**；ADR-094 §7.3 V11 **只覆盖「弃用登记批」**
  （活账 4 行 + 章标题后缀 + CHANGELOG + ADR 修订）⇒ ⇒ 二者**不构成冲突**，各自判据独立成立。
- **MUST NOT**：改动 2 个 capability spec（`axi-slave-conformance` / `axi-interconnect-routing`）⇒ ⇒ **不触发 spec delta**。
- **MUST NOT**：改动任何 `tests/**` 文件或 `tests/CMakeLists.txt` ⇒ ⇒ 计数锚点零变动。
- **MUST NOT**：改动 `include/cpu/**`（含其 include 与 `axi4::detail::` 调用点）⇒ ⇒ 转发头必须保持**旧符号路径可用**
  （`axi4::detail::byte_lane_mask<32>` / **`byte_lane_valid_mask<32,32>`** / `byte_lane_apply<32,32>` 仍可编译）。
- **MUST**：`include/axi4/byte_lane.h` 转发后仍**自含**（`verify_header_self_contained.sh` 绿）⇒ ⇒ 转发头 MUST include
  `chlib/byte_lane_mask.h`。
- **MUST**：新头 MUST 位于**顶层 `::chlib::detail`**（与 `include/chlib/stream.h:32` 一致）⇒ ⚠️ **不得**照
  `include/chlib/AGENTS.md:92` 的 `ch::chlib`（**过时表述**，本 change **不改**它）。
- **MUST**：新头文件名 MUST **避开**与 `include/axi4/byte_lane.h` 同名 ⇒ ⇒ 定为 `include/chlib/byte_lane_mask.h`
  （否则 `verify_example_only_headers.sh:102-105` 的 basename 归并判 **歧义** ⇒ **两个都不判** ⇒ 覆盖面静默缩水）。
- **MUST**：新头的 3 个函数 MUST 保留 `inline`（否则 `chlib.h` 被多 TU 包含 ⇒ 链接期 `multiple definition`）。
- **MUST**：活账「已弃用」章的新增行 MUST 含**移除窗口**与**迁移指引**；且 MUST NOT 出现粗体
  `**移除**` / `**改名**` / `**物理删除**`（⇒ 否则 `verify_public_api_visibility.sh` R2 的行数正则（区间**覆盖**该章）
  误计 ⇒ `EXPECTED_REMOVAL_ROWS=37` → 38 ⇒ 红）⇒ ⇒ 兼容面仍在期间**不得**登记进
  `.rddf/checks/public-api-removals.tsv`（那是「移除 / 改名」章的机械探针，含 `EXPECTED_PROBES` 锚点 ⇒ 动了要同步）。
- **MUST**：`byte_lane` 是**协议无关工具、非 chlib 组件** ⇒ ⇒ **不**按 `include/chlib/AGENTS.md:138` 新建
  `tests/chlib/test_*.cpp` ⇒ ⇒ 行为由既有 `tests/test_axi_byte_lane.cpp` 经转发头**间接**覆盖 ⇒ ⇒ 此为对
  `include/AGENTS.md` PHASE GATES「usage example」的**显式豁免**。
- **MUST**：ADR-094 的 §7 G5 修订由 **architect** 角色执行（builder 不得单方面改已签批 ADR 的决策内容）⇒ ⇒ 本 change
  只消费其结论；**前置 gate** = §7 已落盘 **且** 已过 oracle → critic（审稿记录落
  `.rddf/reviews/ADR-094-real-protocol-adapters-and-axi4-family.md`）**且** §7 Status 已转已决。
- **SHOULD**：迁移指引 MUST 如实写「**不建议新设计采用；继任能力尚未确立；现有下游暂无可执行替换路径**」⇒ ⚠️ **不得**
  承诺「直接替换」⇒ ⚠️ 新层虽有 AXI4-Lite **主/从端口 + 适配器四象限**（`include/interconnect/proto/axi4_lite/`），
  但 `AxiLiteSlave` 是 **4 寄存器简化态机** ⇒ 与标准 AMBA 面**非同一契约** ⇒ ⇒ 缺的是**功能等价性**，不是「方向」。

## Why

- **「冻结，不删不迁」是无限期冻结，不是决策**：ADR-094 D1 留了「后续是否淘汰旧实现另立 ADR」的口子 ⇒ ⇒ 不启动它，
  这条产品线就永远既不能退、又不能被新层取代 ⇒ ⇒ 而新层已经存在（ADR-092 三层 + ADR-094 12 个协议适配器）⇒ ⇒
  长期并存 = 两套语义源。
- **先标记、后移除，是公开面治理的既定节奏**：活账已有「**已弃用（尚未移除）**」机制（弃用日 + 依据 + **移除窗口** +
  迁移指引），先例 `ch_bool` 的 `&&`/`||`（ADR-036，日历锁最早 2027-04-17）与 `ICacheComplete`/`DCacheComplete`
  ⇒ ⇒ 「弃用登记」是仓内**已验证**的公开面收缩路径，零物理风险。
- **退役的收益在「两套语义源并存」而非「目录整洁」**：`include/axi4/**` 的类 4 三头与新层
  `include/interconnect/proto/axi4_lite/` 覆盖**同一协议面** ⇒ ⇒ 长期并存会让下游不知道该用哪套 ⇒ ⇒ 弃用登记 +
  迁移指引是让下游**知道该往哪走**的机制性前提。
  ⚠️ **但本批次不提供可执行替换路径**（4 个符号的**功能等价继任者均未确立**）⇒ ⇒ 实际达成的是「**不建议新设计
  采用**」**而非**「可立即迁移」⇒ ⇒ **R1 的完成不构成退役进度**（目录级退役在 **B4**）。
- **`byte_lane` 是唯一能零风险清出的协议无关工具**：它是 WSTRB 掩码（与 AXI 协议无关）⇒ ⇒ 提前清出 = 让
  `include/axi4/**` 目录**纯粹**化 ⇒ ⇒ 目录级退役（B4）的最后一块绊脚石就此排除。
- **资产矩阵已证明「一刀切」不可行**：24 头里 23 个库侧零消费者 ≠ 23 个都该搬走 —— 依赖闭包（在役资产吃共享契约）、
  capability spec 管辖、库级测试桶归属，三者共同决定了**只有 4 个符号可以零风险标记退役**。

### 关键场景（GIVEN / WHEN / THEN）

- GIVEN 仓外用户 `#include "axi4/axi4_lite_slave.h"` WHEN 阅读仓内 CHANGELOG / 活账 ⇒ THEN 能看到
  `AxiLiteSlave` 的**弃用日 + 依据 + 移除窗口 + 迁移指引**（而不是突然编译失败）。
- GIVEN 仓外用户 WHEN 评估迁移到新层 ⇒ THEN 迁移指引**如实**说明「**继任能力尚未确立**；现有下游**暂无可执行
  替换路径**」⇒ ⇒ **不会**被误导到「直接替换即可」。
  ⚠️ **准确口径**：新层**实有** AXI4-Lite **主/从端口 + 适配器四象限**（`include/interconnect/proto/axi4_lite/`）⇒ ⇒
  缺的不是「方向」，而是**功能等价性**（`AxiLiteSlave` 是 **4 寄存器简化态机** ⇒ 与标准 AMBA 面**非同一契约**）
  ⇒ ⇒ 且**新层无 crossbar 替身**（`AxiLiteMatrix2x2` 无替身）。
- GIVEN 仓内任一消费者（`include/cpu/**` · `include/axi4/peripherals/**` · examples）WHEN 编译 ⇒ THEN **零改动**
  （`include/axi4/byte_lane.h` 转发 ⇒ `axi4::detail::byte_lane_mask` / `byte_lane_apply` 仍可用）⇒ ⇒ 行为**逐位不变**。
- GIVEN 护栏 WHEN 跑 `verify_header_self_contained.sh` / `verify_public_api_visibility.sh` /
  `verify_example_only_headers.sh` / `verify_test_counts.sh` ⇒ THEN 全绿（活账「已弃用」章**不触发** tsv 探针；
  锚点零变动）。
- GIVEN 仓内任一产品线顶层（`riscv-full` / `riscv-mini` / `riscv-soc` / `stream-full-*` / `stream-riscv-mini`）WHEN 编译
  ⇒ THEN **零改动**（本批次不碰任何在役资产）。

## What Changes

- **ADR-094 修订（architect · 硬前置 · 已落盘）**：ADR-094 **§7 dated addendum（G5）** —— D1「新旧关系」条目对类 4
  三头（`axi4_lite_slave.h` / `axi4_lite_matrix.h` / `axi_to_axilite.h`）的 **4 个**公开符号改为「**公开弃用 +
  就绪矩阵 + 独立移除 change + 流程触发的复审**」⇒ 其余类（1/2/3/5）**冻结**表述**不动**。
  ⚠️ 同批须写明：**就绪矩阵**（4 符号逐行的继任者 / 功能等价性 / 等价测试 target / capability 覆盖）**全部**满足
  **且** 下游窗口届满 ⇒ 才允许发起移除；**复审目标日 = 2027-06-30**（⚠️ **非**硬期限 / **非**自动触发 ⇒ 真实触发点 =
  **流程事件**：新层 AXI4-Lite **功能等价**能力立项/就位 · 任何触及 `include/axi4/**` 的 change 启动）；**不授权**：
  物理移除 · spec 改动 · tests 改动 · `include/axi4/**` 任何头改动 · `[[deprecated]]` · 新增永久护栏；
  **protected-diff 收窄**（§7.2）：后续 change 必须声明自己的 protected diff ⇒ 本节**既不继承**原禁令、**也不授予**
  新例外。
- **活账登记（4 行 · 按符号各一行 · 零物理移动）**：`.rddf/checks/public-api-surface.md` 的「**已弃用（尚未移除）**」章
  新增 4 行（**并**删去该章标题后缀「—— 下游现在就该迁移」⇒ 标题 MUST 等于 `### **已弃用（尚未移除）**` ⇒ 否则实施后
  会同时公开两种相反指引）：
  | 符号 | 弃用日 | 依据 | 移除窗口 | 迁移指引 |
  |---|---|---|---|---|
  | `AxiLiteSlave`（`include/axi4/axi4_lite_slave.h`） | 2026-12-25 | ADR-094 §7 G5 + 本 change | 就绪矩阵全满足 + 下游窗口届满 ⇒ 可发起移除 change；复审目标日 2027-06-30 + 流程触发点 | **不建议新设计采用；继任能力尚未确立；现有下游暂无可执行替换路径**（新层有 AXI4-Lite 主/从端口 + 四象限适配器，但本符号是 **4 寄存器简化态机** ⇒ 与标准 AMBA 面**非同一契约** ⇒ **功能等价性未证**） |
  | `AxiToAxiLiteConverter`（`include/axi4/axi_to_axilite.h`） | 2026-12-25 | 同上 | 同上 | 同上 + ⚠️ **新层不提供** AXI↔AXI4-Lite 转换器；⚠️ **仓内零库级测试** ⇒ 移除前须补等价测试 |
  | `AxiLiteToAxiAdapter`（`include/axi4/axi_to_axilite.h`） | 2026-12-25 | 同上 | 同上 | 同上 + ⚠️ **无 capability 管辖**（`axi-slave-conformance` 仅提及 `AxiToAxiLiteConverter`）⇒ 契约缺口须在移除 change 前补齐 |
  | `AxiLiteMatrix2x2`（`include/axi4/axi4_lite_matrix.h`） | 2026-12-25 | 同上 | 同上 | 同上 + ⚠️ 新层**无 crossbar 替身**（ADR-094 独立重实现的是**协议适配器**，不是 crossbar）⇒ 移除前需 crossbar 替身就位 |
  ⚠️ 新增行 MUST NOT 出现粗体 `**移除**` / `**改名**` / `**物理删除**`（⇒ 否则 `verify_public_api_visibility.sh` R2
  的行数正则（区间**覆盖**该章 + 锚点 `EXPECTED_REMOVAL_ROWS=37`）误计 ⇒ 红）。
- **`byte_lane` 中立化（转发头）**：
  - **新增** `include/chlib/byte_lane_mask.h`（⚠️ 命名避开与 `include/axi4/byte_lane.h` 同名 ⇒ 否则
    `verify_example_only_headers.sh:102-105` 判 **歧义** ⇒ 两个都不判）：持有 **3 个**符号的**实现**
    （`byte_lane_mask` · **`byte_lane_valid_mask`** · `byte_lane_apply`；ns = **顶层 `::chlib::detail`**，与
    `include/chlib/stream.h:32` 一致 ⇒ ⚠️ **不得**照 `include/chlib/AGENTS.md:92` 的 `ch::chlib`（过时表述）），
    **内容自 `include/axi4/byte_lane.h` 迁入**（算法**逐字不变** ⇒ 行为零变化；**`inline` MUST 保留** ⇒ 免 ODR 风险）；
  - **改写** `include/axi4/byte_lane.h` 为**转发头**：`#include "chlib/byte_lane_mask.h"` +
    `namespace axi4 { namespace detail { using ::chlib::detail::byte_lane_mask;
    using ::chlib::detail::byte_lane_valid_mask; using ::chlib::detail::byte_lane_apply; } }`
    ⇒ ⇒ **全部消费者零改动**（`include/cpu/**` 2 处 + `peripherals/*` 8 头 + 5 examples）；
  - `include/chlib.h` 聚合头加 `#include "chlib/byte_lane_mask.h"` · `include/chlib/AGENTS.md` STRUCTURE 加一行 ·
    `include/axi4/AGENTS.md:230,248-250` 的实现位置注释同步（**已裁决**：允许改该文件的对应行）。
- **登记面**：`docs/CHANGELOG.md` 新增 `## 2026-12-25` 段（公开弃用公告 + 跨仓迁移指引）· 活账 4 行 + 章标题（见上）·
  ADR-094 §7 修订指针。
- **不改**：`include/axi4/**`（除 `byte_lane.h` 的转发改写 + `AGENTS.md` 的注释行）· `include/interconnect/**` ·
  `include/cpu/**` · `include/chlib/**` 的既有公开符号与行为语义（只新增 `::chlib::detail` 工具）·
  `openspec/specs/**`（**零 spec delta**）· `tests/**` 与 `tests/CMakeLists.txt`（**零锚点变动**）· `src/**` ·
  `examples/**` · 其余 ADR 正文。

## Acceptance

> 单一权威 = 本节（+ 「## 架构依据」引用的 ADR 条款 + 资产矩阵 §A1–A5）· 每条 MUST 有工具证据（命令 + 输出摘要）·
> 禁止凭 AC 文本推断实现存在。`base` = 本 change 的基线 commit（由派发/立项记录给出，下文 `<base>` 占位）。

- [ ] **AC-1 弃用登记（章内断言 · 可机判）**：活账「已弃用（尚未移除）」章**新增且仅新增** 4 行，分别对应
      `AxiLiteSlave` · `AxiToAxiLiteConverter` · `AxiLiteToAxiAdapter` · `AxiLiteMatrix2x2`；每行 **5 列非空**
      （符号 / 弃用日 / 依据 / 移除窗口 / 迁移指引）；移除窗口文本**逐字含**「2027-06-30」与「流程触发点」；迁移指引
      **逐字含**「不建议新设计采用」与「暂无可执行替换路径」；**章标题等值**于 `### **已弃用（尚未移除）**`
      （⇒ 后缀「—— 下游现在就该迁移」已删）；新增行 MUST NOT 含粗体 `**移除**` / `**改名**` / `**物理删除**`；
      **负向**：`.rddf/checks/public-api-removals.tsv` 与 `EXPECTED_PROBES` **不变**、`EXPECTED_REMOVAL_ROWS=37` 不变。
      **Evidence:** `awk '/已弃用（尚未移除）/,/^## /' .rddf/checks/public-api-surface.md | grep -cE '^\|'`（== **6**：既有 2 + 新增 4）·
      `awk '/已弃用（尚未移除）/,/^## /' .rddf/checks/public-api-surface.md | grep -cE 'AxiLiteSlave|AxiToAxiLiteConverter|AxiLiteToAxiAdapter|AxiLiteMatrix2x2'`（== 4）·
      `grep -c '^### \*\*已弃用（尚未移除）\*\*$' .rddf/checks/public-api-surface.md`（== 1）·
      `awk '/已弃用（尚未移除）/,/^## /' .rddf/checks/public-api-surface.md | grep -cE '不建议新设计采用|暂无可执行替换路径|2027-06-30|流程触发点'`（== 4）·
      `bash scripts/verify_public_api_visibility.sh`
- [ ] **AC-2 前置 gate（ADR-094 §7 G5）**：§7 **已落盘**（`docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md`）
      **且** 已过 oracle → critic（审稿记录落 `.rddf/reviews/ADR-094-real-protocol-adapters-and-axi4-family.md`）
      **且** §7 Status **已转已决** ⇒ ⇒ 未满足 ⇒ **本 change 不启动**；⚠️ §7.2 的 protected-diff 口径 = 「后续 change
      必须声明自己的 protected diff；§7 既不继承原禁令，也不授予新例外」⇒ ⇒ 本 change 须在 change 文档中**声明自己的
      protected diff**。
      **Evidence:** `grep -n "G5" docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md`（须命中）·
      `grep -n "G5\|§7" .rddf/reviews/ADR-094-real-protocol-adapters-and-axi4-family.md`（须命中）·
      `grep -n "Status" docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md`（须含「已决」状态）
- [ ] **AC-3 `byte_lane` 中立化（三符号全量 + 编译探针）**：`include/chlib/byte_lane_mask.h` 存在且持有 **3 个**符号的
      实现；`include/axi4/byte_lane.h` 为转发头；**旧符号路径全量可用**（`axi4::detail::byte_lane_mask<32>` /
      **`axi4::detail::byte_lane_valid_mask<32,32>`** / `axi4::detail::byte_lane_apply<32,32>`，含**显式模板实参**
      调用）⇒ ⇒ **`include/cpu/**` 的 include 与 4 处 `axi4::detail::` 调用点零改动** ⇒ ⇒ 行为逐位不变；
      ⚠️ 命名 MUST 避开 `include/axi4/byte_lane.h` 同名（否则 `verify_example_only_headers.sh` 判歧义 ⇒ 两个都不判）·
      ns MUST 为顶层 `::chlib::detail` · 3 个函数 MUST 保留 `inline`（免 ODR 风险）。
      **Evidence:** `git diff <base>..HEAD -- include/cpu`（须**空**）·
      `grep -n "byte_lane_mask\|byte_lane_valid_mask\|byte_lane_apply" include/cpu/cache/d_cache_sync.h include/cpu/pipeline/rv32i_tcm.h`（须仍是 `axi4::detail::`）·
      `grep -c "^inline " include/chlib/byte_lane_mask.h`（≥ 3）·
      编译探针：`printf '#include "axi4/byte_lane.h"\nusing M1 = decltype(axi4::detail::byte_lane_mask<32>);\nusing M2 = decltype(axi4::detail::byte_lane_valid_mask<32,32>);\nusing M3 = decltype(axi4::detail::byte_lane_apply<32,32>);\n' > /tmp/opencode/bl_probe.cpp && c++ -std=c++23 -fsyntax-only -Iinclude /tmp/opencode/bl_probe.cpp`（须 0）·
      `bash scripts/verify_header_self_contained.sh`
- [ ] **AC-4 零物理移动**：`include/axi4/**` 的头文件**集合**不变 ⇒ `git diff <base>..HEAD -- include/axi4` **只允许**
      `byte_lane.h`（转发改写）+ `include/axi4/AGENTS.md`（仅实现位置注释行）⇒ ⇒ 类 4 另 2 个头
      （`axi4_lite_slave.h` / `axi4_lite_matrix.h` / `axi_to_axilite.h`）**逐字未变** ⇒ ⇒ 「不删不迁」对类 1/2/3/5
      **逐字保持**。
      **Evidence:** `git diff <base>..HEAD -- include/axi4/axi4_lite_slave.h include/axi4/axi4_lite_matrix.h include/axi4/axi_to_axilite.h`（须**空**）·
      `git diff --name-only <base>..HEAD -- include/axi4`（须 ⊆ {`include/axi4/byte_lane.h`, `include/axi4/AGENTS.md`}）
- [ ] **AC-5 零 spec delta / 零测试变动**：`openspec/specs/**` 与 `tests/**` 零 diff ⇒ ⇒ 不触发 spec delta、不改 CTEST
      桶归属。
      **Evidence:** `git diff <base>..HEAD -- openspec/specs tests`（须**空**）· `git diff <base>..HEAD -- tests/CMakeLists.txt`（须**空**）
- [ ] **AC-6 计数锚点零变动 + 既有护栏全绿**：`CTEST_TOTAL` · `VERILATOR_E2E_TOTAL` · `DUAL_BACKEND_PARITY_TOTAL` ·
      `DUAL_BACKEND_PARITY_PAIRS` 四锚点**逐字未变**（本 change 不动 `tests/**`）⇒ ⇒ 护栏全绿：
      `verify_header_self_contained.sh` · `verify_header_odr.sh` · `verify_public_api_visibility.sh`（⚠️ **不覆盖**「已弃用」
      章；R2/R5/R6 只看移除章与 tsv ⇒ 由 AC-1 的章内断言守）· `verify_example_only_headers.sh`（tsv 与锚点
      `EXPECTED=69` **不变**）· `verify_test_counts.sh` · `verify_axi_window_overlap_guard.sh`（扫
      `include/axi4/axi4_lite_matrix.h` ⇒ 本批次**零改动**）· `verify_hierarchical_p8.sh`（应绿 · 不需登记）·
      `verify_chlib_naming_honesty.sh`（归档后须满足 R3 标记，见 AC-8）。
      **Evidence:** 上述 8 条命令逐条 + `git diff <base>..HEAD -- AGENTS.md`（须**空** ⇒ 锚点段逐字未变）+
      `git diff <base>..HEAD -- scripts/verify_axi_window_overlap_guard.sh`（须**空**）
- [ ] **AC-7 回归面零影响（含全量重建）**：**MUST 先全量重建**（`AGENTS.md` 明写「ctest 不自动重新重建」⇒ 旧二进制
      假绿）⇒ ⇒ 仓内测试绿 + `./run_all_ported_tests.sh`（**须先** `cmake --build build --target all-examples`）+
      `bash scripts/run_all_samples.sh` ⇒ ⇒ 在役产品线（`riscv-full` / `riscv-mini` / `riscv-soc` / `stream-full-*` /
      `stream-riscv-mini`）**零改动**。
      **Evidence:** `cmake --build build -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` ·
      `cmake --build build --target all-examples -j"$($HOME/.config/opencode/scripts/build-budget.sh)"` ·
      `ctest --test-dir build --output-on-failure` · `./run_all_ported_tests.sh` · `bash scripts/run_all_samples.sh` ·
      `git diff <base>..HEAD -- examples`（须**空**）
- [ ] **AC-8 归档 / 治理连带义务 + 资产矩阵留档**：① change 归档文件 MUST 带**非空** `## 用户可见变更` 段
      （`verify_public_api_visibility.sh` R1）② proposal.md MUST 带 **`<!-- touched-components: -->`**（**空**标记：
      `byte_lane` **非** chlib 组件 ⇒ 无组件须登记；`scripts/lib/chlib_naming_honesty.py:190-215` R3 取「最近的、
      proposal 提到 `include/chlib/` 的归档 change」）③ `docs/CHANGELOG.md` 新增 `## 2026-12-25` 段（**不得**改动 R4
      的 `## 2026-11-09` 段与 4 个 token）④ 资产矩阵（`.rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md`）
      与本 change 的 **3 个头名 + 4 个符号名** MUST **逐字**一致（可机判，非人工复核）。
      **Evidence:** `grep -c "AxiLiteSlave\|AxiToAxiLiteConverter\|AxiLiteToAxiAdapter\|AxiLiteMatrix2x2" .rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md` ·
      `grep -c "axi4_lite_slave.h\|axi4_lite_matrix.h\|axi_to_axilite.h" .rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md` ·
      `grep -n "## 2026-12-25" docs/CHANGELOG.md` · `bash scripts/verify_public_api_visibility.sh` ·
      `bash scripts/verify_chlib_naming_honesty.sh`

## Capabilities

- **新增**：无（本批次**零 spec delta** ⇒ 不新增 capability spec）。
- **复用 / 不改**：`axi-slave-conformance`（管辖 `AxiLiteSlave` + `AxiToAxiLiteConverter` · **本批次零改动**）·
  `axi-interconnect-routing`（管辖 `AxiLiteMatrix2x2` + `AxiInterconnect4x4` · **本批次零改动**）·
  `generic-interconnect-contract`（L1/L2 分层口径）· `chlib-stream-semantics` · 既有 `chlib` 公开符号
  （**只新增** `::chlib::detail::byte_lane_mask` / **`byte_lane_valid_mask`** / `byte_lane_apply` · **不改**既有语义）。
- **待补的契约缺口**（登记 ⇒ 移除 change 前必须补齐）：`AxiLiteToAxiAdapter` **无 capability 管辖**
  （`axi-slave-conformance` 仅提及 `AxiToAxiLiteConverter`）· 两个 converter **零库级测试**。
- **ADR 侧**：ADR-094 **§7 G5**（**修订** D1 对类 4 三头的处置）· ADR-092 D1（三层分层 · 不变）· ADR-088 / ADR-090
  （在役资产冻结 · 不变）· ADR-099 D4/D7（`ch-dev` 边界 · 不变）。
- **follow-up（不在本 change）**：① 「已弃用」章的**永久机械护栏**（`verify_public_api_visibility.sh` R1–R6 不读该章 ⇒
  本 change 由 AC-1 的章内断言守 ⇒ 永久护栏需新增 guard + 连带改 `guard-reachability.md` + `ci.yml` + 根 `AGENTS.md`
  护栏索引）② ADR-099:41「无协议从端方向」的**措辞订正**（新层实有四象限；表述易被读成「有方向 ⇒ 有替身」）
  ③ `[[deprecated]]` 属性（待继任者就位 + 仓内告警迁移就绪后另立 change）。

## Impact

- **改动面**：`include/chlib/byte_lane_mask.h`（新）· `include/axi4/byte_lane.h`（改写为转发头）·
  `include/axi4/AGENTS.md`（仅实现位置注释行）· `include/chlib.h` · `include/chlib/AGENTS.md` ·
  `.rddf/checks/public-api-surface.md`（「已弃用」章 **+4 行** + **删标题后缀**）·
  `docs/adr/ADR-094-real-protocol-adapters-and-axi4-family.md`（**architect 产出** · §7 G5）· `docs/CHANGELOG.md`
  （`## 2026-12-25` 段）· `.rddf/improvements/axi4-legacy-retirement-2026-12.md.research.md`（留档）· change 文档。
- **保护面零改动**：`include/axi4/**`（除 `byte_lane.h` 的转发改写 + `AGENTS.md` 的注释行）· `include/interconnect/**` ·
  `include/cpu/**` · `include/ch-cpu/**` · `include/ch-cache/**` · `include/ch-dev/**` · `include/chlib/**` 的既有公开
  符号与行为语义 · `openspec/specs/**` · `tests/**` 与 `tests/CMakeLists.txt` · `src/**` · `examples/**` ·
  `.rddf/checks/example-only-headers.tsv` 与其锚点 · `.rddf/checks/public-api-removals.tsv` 与其锚点 ·
  根 `AGENTS.md` 计数锚点 · ADR-088 / ADR-090 / ADR-092 / ADR-099 正文。
- **风险**：① ADR 修订越界（误改类 1/2/3/5 的冻结表述）⇒ AC-2 + 保护面清单；② 转发头破坏旧符号路径 ⇒ AC-3 要求
  **3 个符号全量** + 编译探针 + `include/cpu/**` 零 diff；③ 迁移指引**过度承诺**（暗示新层可直接替换）⇒ AC-1 要求逐字
  含「不建议新设计采用」与「暂无可执行替换路径」；④ 弃用登记被误当作移除登记 ⇒ 技术约束明文「兼容面仍在期间不得
  登记进 `public-api-removals.tsv`」+ AC-1 负向断言；⑤ 资产矩阵与实现漂移 ⇒ AC-8 的**可机判**逐字一致性断言；
  ⑥ **无编译器可见信号**（不加 `[[deprecated]]` ⇒ 依据 ADR-036:28-29 的 315 告警回滚先例）⇒ 下游只能经活账 /
  CHANGELOG 得知 ⇒ 「**R1 的完成不构成退役进度**」；⑦ **无到期红色信号**（2027-06-30 是**复审目标日**、非硬期限）⇒
  真实触发点 = 流程事件 ⇒ 漏触发则退化为无限期冻结（**明确接受**）；⑧ 活账章**标题后缀**被删 ⇒ 既有 2 条弃用行的
  「现在就该迁移」提示**弱化**（但其各自「迁移指引」列**已含具体替换物** ⇒ 不丢可行动信息）。
- **依赖**：ADR-094 **§7 G5**（退役条款 · **硬前置**）· ADR-092 D1（分层）· ADR-088 / ADR-090（在役资产冻结）·
  ADR-099（`ch-dev` 边界）· `axi-slave-conformance` / `axi-interconnect-routing`（spec 管辖面 · 本批次零改动）。
- **并行性**：与 `stream-component-library-2026-12`（目标 A）**无写点交集，但有断言交集** —— A 的 A7 断言
  `include/chlib/**` 零 diff ⇒ ⇒ **约定 A 先合并**；或 B 合并前 A **rebase 并提升 `<base>`** ⇒ ⇒ 不得让 B 的
  `include/chlib/*` 提交落入 A 的 `<base>..HEAD` 区间。
- **并行性**：与 `stream-component-library-2026-12`（目标 A）**零写点交集** ⇒ 可并行推进。
- **后续批次（本 change 不含）**：**B3** = 8 个 AXI 外设的 `ch-dev` 原生重实现（DMA 需独立设计 · 主端数据面）·
  **B4** = 类 1 拆解 + 类 2/3 物理退役 + 类 4 三头的最终移除 + `include/axi4/**` 目录级退役（依赖 B3 + 新层替身 +
  跨仓窗口届满）· **B5** = `include/cpu/**` 对 `axi4/**` 的彻底解耦（依赖 `ch-cpu` 取代 `include/cpu/**`）。
